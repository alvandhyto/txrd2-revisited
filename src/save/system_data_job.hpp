// The save job behind page 1 for the system data (docs/specs/frontend.md §8): its status, questions and progress,
// over SystemDataStore's emulated card.
//
// The original job (0x340320) drives Sony's card library through a manager; ours does the same steps on the card
// folder. The statuses, their order, the answers and the display queue are the original's; how many frames the card
// itself takes is not (an emulated card answers at once). PLACEHOLDER: the card is always there, formatted and with
// room, so statuses 8, 9, 14, 21, 22, 28, 29, 31, 35 and the slot list (12) never come up here.
//
// Job 0 is the autoload at boot (frontend.md §8.5): no question when there's nothing to load, LOADING when there is,
// and "start anyway?" questions when it can't.
#pragma once

#include "base/bytes.hpp"
#include "formats/text.hpp"
#include "save/system_data.hpp"

#include <array>
#include <vector>

namespace txrd2r {

class SystemDataJob {
public:
    enum class Job : u8 { Autoload = 0, Load = 1, Save = 2 }; // request +0x00 (memcard.md §4)
    enum class Kind : u8 { None, Progress, Question, Message };

    // frontend.md §8.1: job +0x54.
    static constexpr u8 kDone = 1, kDeciding = 2, kCancelled = 3, kClose = 4, kCheckCard = 5, kListing = 6;
    static constexpr u8 kNotFound = 10, kLoadAsk = 13, kSaveAsk = 15, kOverwriteAsk = 16, kCorruptOverwriteAsk = 17;
    static constexpr u8 kLoading = 18, kLoaded = 19, kSaving = 23, kSaved = 24, kSaveFailed = 25, kCorrupt = 26;
    static constexpr u8 kLoadCorrupt = 27, kNoSpace = 30, kReadFailed = 20;
    // The autoload's questions (frontend.md §8.5): YES starts the game, NO (3) makes page 1 try again.
    static constexpr u8 kStartNoCard = 31, kStartNoSpace = 32, kStartCorrupt = 33, kStartReadFailed = 34;
    static constexpr u8 kStartCorruptNoSave = 35;

    // The buttons of one frame, as the job sees them (frontend.md §8.1).
    struct Buttons {
        bool previous = false; // up or left
        bool next = false;     // down or right
        bool confirm = false;
        bool back = false;
    };

    // `at_boot` is the job's +0x60: page 1 was made with no page before it (frontend.md §8.5).
    SystemDataJob(SystemDataStore& store, SystemConfig& config, Job job, bool at_boot = false);

    // One frame: the job's step (0x340320), then the display queue (0x314D40).
    void step(const Buttons& b);

    Job job() const { return job_; }
    u8 status() const { return status_; }
    // 0x314E40: the status on screen, from the display queue (frontend.md §8.3).
    u8 shown() const;
    int answer() const { return answer_; } // 0 NO, 1 YES
    bool finished() const { return shown() == kDone; }
    bool succeeded() const { return succeeded_; } // job +0x5C: the load or save went through

    static Kind kind_of(u8 status);
    // The message for a status and its arguments (frontend.md §8.1). `name` is the data's name, `word` the kind's
    // short word (1075 "SYSTEM DATA"), used by 1071.
    static u32 message_of(u8 status, Job job);
    static std::vector<TextArg> message_args(u32 message, const std::vector<u16>& name, int card_slot,
                                             const std::vector<u16>& word = {});

    static constexpr u32 kSystemDataName = 1074; // "TXRD2 SYSTEM DATA"
    static constexpr u32 kSystemDataWord = 1075; // "SYSTEM DATA"
    static constexpr int kSystemDataKb = 170;    // the free space 1067-1070 ask for, for SYS (0x36A8D0)
    static constexpr u32 kChunk = 0x2000;        // bytes copied or summed a frame (memcard.md §5.1)

private:
    void decide();
    void start_load();
    void answer_start_question();
    void push_shown();

    SystemDataStore& store_;
    SystemConfig& config_;
    Job job_;
    bool at_boot_ = false;
    u8 status_ = kDeciding;
    int answer_ = 0;
    int phase_ = 0;      // the card check before the decision
    int work_left_ = 0;  // frames of copying / summing left
    bool succeeded_ = false;
    memcard::LoadStatus load_result_ = memcard::LoadStatus::Missing;
    std::vector<u8> loaded_;

    struct Entry {
        u8 status = 0;
        int hold = 0;
    };
    std::array<Entry, 64> queue_{};
    int queue_count_ = 0, queue_head_ = 0;
};

} // namespace txrd2r
