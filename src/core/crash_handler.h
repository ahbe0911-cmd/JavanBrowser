#pragma once
#include <filesystem>
namespace javan::core {
bool InstallCrashHandler(const std::filesystem::path& data_dir);
}
