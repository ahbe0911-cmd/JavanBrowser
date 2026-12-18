#pragma once
#include <filesystem>
namespace javan::core {
std::filesystem::path GetExecutableDir();
bool IsPortableMode();
std::filesystem::path GetUserDataDir();
}
