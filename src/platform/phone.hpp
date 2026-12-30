// What is different on a phone (docs/dev/IOS.md). On other systems nothing here is used.
#pragma once

#include <filesystem>
#include <string>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

struct SDL_Window;

namespace txrd2r {

#if defined(__APPLE__) && TARGET_OS_IOS
inline constexpr bool kPhone = true;

// The app's own folder, which the Files app and a Mac's Finder show: saves, settings, and a disc image if it was put there.
std::filesystem::path phone_folder();
// The disc image of the last time, or one that lies in phone_folder(); empty: the player has to choose.
std::filesystem::path phone_disc();
// Asks for a disc image with the system's file picker, after `reason` (the first time, or what was wrong with the last one).
// Returns once one was chosen. It is read where it lies, not copied; keep_phone_disc() remembers it.
std::filesystem::path pick_phone_disc(SDL_Window* window, const std::string& reason);
void keep_phone_disc();
void forget_phone_disc();

// Gives a picture's file to the phone's Photos, which ask the player the first time; the file goes once it is there. The answer comes later.
enum class PhonePhoto { Waiting, Added, Refused };
void phone_add_photo(const std::filesystem::path& file);
PhonePhoto phone_photo_answer();
#else
inline constexpr bool kPhone = false;
#endif

} // namespace txrd2r
