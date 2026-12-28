// Started without a disc image, as an app is: the player chooses it once and it is remembered (docs/dev/MAC.md).
#pragma once

#include <filesystem>
#include <string>

namespace txrd2r {

// Where the system lets an app keep its own files, made if it isn't there; empty when there is none.
std::filesystem::path app_folder();

// The disc image of the last time; empty when none was kept.
std::filesystem::path kept_disc(const std::filesystem::path& folder);
void keep_disc(const std::filesystem::path& folder, const std::filesystem::path& disc);

// Tells `reason` and asks for a disc image with the system's file dialog. Empty: the player would rather quit. SDL's video must be on.
std::filesystem::path pick_disc(const std::string& reason);

} // namespace txrd2r
