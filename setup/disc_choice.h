#ifndef SMS_SETUP_DISC_CHOICE_H
#define SMS_SETUP_DISC_CHOICE_H

#include <filesystem>
#include <string>

namespace sms_setup {

// Why the game cannot be played from `path`, for the player; empty when it can.
std::string discProblem(const std::filesystem::path& path);

} // namespace sms_setup

#endif
