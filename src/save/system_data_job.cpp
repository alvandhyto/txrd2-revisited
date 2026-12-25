#include "save/system_data_job.hpp"

#include <algorithm>

namespace txrd2r {

namespace {

// frontend.md §8.1 (table 0x3E0860): the message of each status; 0 where it depends on the job.
constexpr u32 kMessages[37] = {
    1037, 1038, 1039, 1040, 0,    1043, 1044, 1045, 1046, 1047, 1048, 1048, 814,  1050, 0,    1053, 1054, 1055, 1056,
    1057, 1058, 1059, 1060, 1061, 1062, 1063, 1064, 1065, 1066, 1067, 1068, 1069, 1070, 1071, 1072, 1085, 1086,
};

int frames_for(std::size_t bytes)
{
    return static_cast<int>((bytes + SystemDataJob::kChunk - 1) / SystemDataJob::kChunk);
}

} // namespace

SystemDataJob::SystemDataJob(SystemDataStore& store, SystemConfig& config, Job job, bool at_boot)
    : store_(store), config_(config), job_(job), at_boot_(at_boot)
{
}

SystemDataJob::Kind SystemDataJob::kind_of(u8 s)
{
    // Table 0x3E0770.
    switch (s) {
    case 4: case 13: case 14: case 15: case 16: case 17: case 31: case 32: case 33: case 34: case 35:
        return Kind::Question;
    case 8: case 9: case 10: case 11: case 19: case 20: case 22: case 24: case 25: case 26: case 27: case 28:
    case 29: case 30: case 36:
        return Kind::Message;
    case 5: case 6: case 7: case 12: case 18: case 21: case 23:
        return Kind::Progress;
    default:
        return Kind::None;
    }
}

u32 SystemDataJob::message_of(u8 s, Job job)
{
    if (s == 4) return job == Job::Save ? 1042 : 1041;
    if (s == 14) return 1051; // SYS's own wording; other kinds use 1052
    return s < 37 ? kMessages[s] : 0;
}

std::vector<TextArg> SystemDataJob::message_args(u32 m, const std::vector<u16>& name, int card_slot,
                                                const std::vector<u16>& word)
{
    // Table 0x3E06B0: which arguments each message is given, in placeholder order.
    switch (m) {
    case 1043: case 1044: case 1045: case 1048: case 1050: case 1053: case 1054: case 1055: case 1056: case 1057:
    case 1058: case 1061: case 1062: case 1063: case 1064: case 1086:
        return {TextArg::str(name), TextArg::num(card_slot)};
    case 1046: case 1047: case 1049: case 1051: case 1059: case 1060: case 1085:
        return {TextArg::num(card_slot)};
    case 1052: return {TextArg::num(card_slot), TextArg::str(name)};
    // The sizes are SYS's (frontend.md §8.1); the order is the one for language values 0 and 1.
    case 1067: case 1068: case 1069: case 1070:
        return {TextArg::num(card_slot), TextArg::num(kSystemDataKb), TextArg::str(name)};
    case 1071: return {TextArg::str(name), TextArg::num(card_slot), TextArg::str(word)};
    case 1072: return {TextArg::str(name), TextArg::num(card_slot)};
    case 1066: return {TextArg::num(1)}; // the number of slots of the kind: SYS has one
    case 1065: return {TextArg::str(name), TextArg::num(card_slot), TextArg::str(name)};
    case 1041: case 1042: return {TextArg::str(name)};
    default: return {};
    }
}

u8 SystemDataJob::shown() const
{
    if (queue_count_ == 0) return status_;
    return queue_[static_cast<std::size_t>((queue_head_ + 1) & 63)].status;
}

void SystemDataJob::step(const Buttons& b)
{
    if (status_ == 0) return;
    // A question (0x33E660): up/left and down/right move between NO (0) and YES (1), wrapping; back picks NO.
    const Kind kind = kind_of(status_);
    if (kind == Kind::Question) {
        if (b.previous) answer_ = answer_ > 0 ? answer_ - 1 : 1;
        else if (b.next) answer_ = answer_ < 1 ? answer_ + 1 : 0;
        else if (b.back) answer_ = 0;
    }

    switch (status_) {
    case kDeciding:
        // The card manager checks the card and lists its folders first.
        if (phase_ == 0) status_ = kCheckCard;
        else decide();
        ++phase_;
        break;
    case kCheckCard: status_ = kListing; break;
    case kListing: status_ = kDeciding; break;
    case kLoadAsk:
        if (b.confirm) {
            if (answer_ == 1) start_load();
            else status_ = kClose;
        }
        break;
    case kStartNoCard:
    case kStartNoSpace:
    case kStartCorrupt:
    case kStartReadFailed:
    case kStartCorruptNoSave:
        if (b.confirm) answer_start_question();
        break;
    case kSaveAsk:
    case kOverwriteAsk:
    case kCorruptOverwriteAsk:
        if (b.confirm) {
            if (answer_ == 1) {
                status_ = kSaving;
                // 0x33DC70: copy and CRC 0x2000 bytes a frame, then the files are written.
                work_left_ = frames_for(kSaveStateSize) * 2;
            } else {
                status_ = kClose;
            }
        }
        break;
    case kLoading:
        if (--work_left_ <= 0) {
            if (load_result_ == memcard::LoadStatus::Ok) {
                store_.apply(std::move(loaded_), config_);
                succeeded_ = true;
                status_ = kLoaded;
            } else if (load_result_ == memcard::LoadStatus::Missing) {
                // 0x33EBC0: the read itself failed.
                status_ = job_ == Job::Autoload ? kStartReadFailed : kReadFailed;
                answer_ = 0;
            } else {
                // 0x33ECE0: a load that fails its checks.
                status_ = job_ == Job::Autoload ? kStartCorrupt : kLoadCorrupt;
                answer_ = 0;
            }
            loaded_.clear();
        }
        break;
    case kSaving:
        if (--work_left_ <= 0) {
            std::string error;
            succeeded_ = store_.save(config_, &error);
            status_ = succeeded_ ? kSaved : kSaveFailed;
        }
        break;
    case kLoaded:
        // 0x33ECE0: at boot "finished loading" doesn't wait for OK.
        if (at_boot_ || b.confirm) status_ = kClose;
        break;
    case kClose:
        status_ = kDone; // page 1 skips the "quit?" question (0x340320 with its last argument set)
        break;
    case kDone:
    case kCancelled:
        break;
    default:
        if (kind == Kind::Message && b.confirm) status_ = kClose;
        break;
    }
    push_shown();
}

void SystemDataJob::decide()
{
    answer_ = 0; // every question starts on NO
    const int slot = store_.slot_state();
    if (job_ == Job::Save) {
        // 0x33EE30, one-slot kind.
        if (!store_.can_save()) status_ = kNoSpace;
        else if (slot == 3) status_ = kCorruptOverwriteAsk;
        else if (slot == 4) status_ = kOverwriteAsk;
        else status_ = kSaveAsk;
    } else if (job_ == Job::Autoload) {
        // 0x33F650 (frontend.md §8.5): nothing to load starts the game at once if a save could be written later.
        if (slot == 1) status_ = store_.can_save() ? kClose : kStartNoSpace;
        else if (slot == 3) status_ = kStartCorrupt;
        else start_load();
    } else {
        // 0x33F2D0.
        if (slot == 3) status_ = kCorrupt;
        else if (slot == 4) status_ = kLoadAsk;
        else status_ = kNotFound;
    }
}

void SystemDataJob::start_load()
{
    status_ = kLoading;
    // 0x33E0D0: the file is read, its CRC run 0x2000 bytes a frame, then the data copied the same way.
    load_result_ = store_.read(&loaded_);
    work_left_ = frames_for(kSaveStateSize) * (load_result_ == memcard::LoadStatus::Ok ? 2 : 1);
}

void SystemDataJob::answer_start_question()
{
    // 0x33F650, 0x33FA00, 0x33EBC0, 0x33ECE0: YES starts the game (4), NO gives 3 and page 1 sends the job again.
    if (answer_ != 1) {
        status_ = kCancelled;
        return;
    }
    // After a YES to "corrupt, start without autoloading?" the save is checked again (0x33FBD0).
    if (status_ == kStartCorrupt && !store_.can_save()) {
        status_ = kStartNoSpace;
        answer_ = 0;
        return;
    }
    status_ = kClose;
}

void SystemDataJob::push_shown()
{
    // 0x314D40: a status other than the last queued one joins the queue, held 60 frames for 5 and 1 for the rest;
    // then the head's time runs down and it leaves.
    const u8 s = status_;
    const bool same = queue_count_ > 0 && queue_[static_cast<std::size_t>((queue_head_ + queue_count_) & 63)].status == s;
    if (!same && queue_count_ < 64) {
        ++queue_count_;
        queue_[static_cast<std::size_t>((queue_head_ + queue_count_) & 63)] = {s, s == kCheckCard ? 60 : 1};
    }
    if (queue_count_ > 0) {
        Entry& head = queue_[static_cast<std::size_t>((queue_head_ + 1) & 63)];
        if (--head.hold <= 0) {
            --queue_count_;
            queue_head_ = (queue_head_ + 1) & 63;
        }
    }
}

} // namespace txrd2r
