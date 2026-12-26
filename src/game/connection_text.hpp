// The words of CONNECTION NET's pages (docs/specs/connection_net.md §5).
#pragma once

#include "formats/text.hpp"
#include "game/connection_net.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ConnectionText {
public:
    static std::optional<ConnectionText> load(const Vfs& vfs, std::string* error);

    static std::vector<u16> day(const TextBank& bank, int day); // the day's number over its weekday
    static std::vector<u16> news_number(const TextBank& bank, const NewsList::Item& item);
    static std::vector<u16> news_time(const TextBank& bank, const NewsList::Item& item);
    static const std::vector<u16>& news_words(const TextBank& bank, const NewsList::Item& item);

    static const std::vector<u16>& post_subject(const TextBank& bank, int board, int post);
    static const std::vector<u16>& post_words(const TextBank& bank, int board, int post);
    static std::vector<u16> post_writer(const TextBank& bank, const SaveState& save, int board, int post, const MessageBoards::Post& info);

    static const std::vector<u16>& letter_subject(const TextBank& bank, int id);
    static std::vector<u16> letter_sender(const TextBank& bank, int id, const Mailbox::Info& info);
    std::vector<u16> letter_words(const TextBank& bank, const SaveState& save, const Mailbox::Letter& letter, const Mailbox::Info& info) const;

    static int lines(const std::vector<u16>& text);
    static std::vector<u16> from_line(const std::vector<u16>& text, int first, int most);

    // A course's place among the strings of the courses' names, from 713 and from 734 (0x31AFF0).
    static u32 course_order(int course);

private:
    // Entries 3128-3130: what a part of a weekly letter is filled in with
    std::array<std::vector<std::array<int, Mailbox::kArguments>>, Mailbox::kSections> parts_;
};

} // namespace txrd2r
