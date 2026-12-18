#include "core/paths.h"
#include <windows.h>
#include <shlobj.h>
#include <stdexcept>
#include <vector>
namespace javan::core {
std::filesystem::path GetExecutableDir() {
    std::vector<wchar_t> buffer(512);
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (!n) throw std::runtime_error("Cannot resolve executable path");
        if (n < buffer.size()) return std::filesystem::path(std::wstring(buffer.data(), n)).parent_path();
        if (buffer.size() >= 32768) throw std::runtime_error("Executable path too long");
        buffer.resize(buffer.size() * 2);
    }
}
bool IsPortableMode() {
    return std::filesystem::is_regular_file(GetExecutableDir() / L"portable.flag");
}
std::filesystem::path GetUserDataDir() {
    if (IsPortableMode()) return GetExecutableDir() / L"Data";
    PWSTR raw = nullptr;
    const HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &raw);
    if (FAILED(hr) || !raw) { CoTaskMemFree(raw); throw std::runtime_error("LocalAppData unavailable"); }
    struct Free { PWSTR p; ~Free() { CoTaskMemFree(p); } } guard{raw};
    return std::filesystem::path(raw) / L"JavanBrowser" / L"UserData";
}
}
