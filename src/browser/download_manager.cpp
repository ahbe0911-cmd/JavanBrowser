#include "browser/download_manager.h"
#include "database/db_manager.h"
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <memory>

namespace javan::downloads {
namespace {
namespace fs = std::filesystem;
bool IsIdm(const fs::path& path) {
    std::error_code ec;
    return path.is_absolute() && path.native().size() > 3 && path.native()[1] == L':' &&
           _wcsicmp(path.filename().c_str(), L"IDMan.exe") == 0 &&
           fs::is_regular_file(path, ec);
}

fs::path FindIdm() {
    wchar_t buffer[32768]{};
    DWORD bytes = sizeof(buffer);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\DownloadManager", L"ExePath",
                     RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, buffer, &bytes) == ERROR_SUCCESS &&
        IsIdm(buffer)) return buffer;

    for (const auto& id : {FOLDERID_ProgramFilesX86, FOLDERID_ProgramFiles}) {
        PWSTR raw = nullptr;
        const HRESULT hr = SHGetKnownFolderPath(id, 0, nullptr, &raw);
        std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> folder(raw, CoTaskMemFree);
        if (FAILED(hr) || !folder) continue;
        auto path = fs::path(folder.get()) / L"Internet Download Manager" / L"IDMan.exe";
        if (IsIdm(path)) return path;
    }
    return {};
}
}

static_assert(IsEligibleUrl(L"https://portal.ir/report?id=3&name=a%20b"));
static_assert(!IsEligibleUrl(L"https://user:pass@portal.ir"));
static_assert(!IsEligibleUrl(L"https://portal.ir/a\"b"));
static_assert(!IsEligibleUrl(L"https://portal.ir/a\r\n"));
static_assert(!IsEligibleUrl(std::wstring_view(L"https://a/\0b", 12)));
static_assert(!IsEligibleUrl(L"file:///private"));

bool TryExternalDownload(const std::wstring& url) {
    if (!IsEligibleUrl(url) || db::DbManager::Instance().Setting("use_idm_when_available") != "1")
        return false;
    const auto exe = FindIdm();
    if (exe.empty()) return false;
    std::wstring command = L"\"" + exe.wstring() + L"\" /d \"" + url + L"\"";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (command.size() >= 32767 ||
        !CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE,
                        0, nullptr, nullptr, &startup, &process)) return false;
    using Handle = std::unique_ptr<void, decltype(&CloseHandle)>;
    Handle thread(process.hThread, CloseHandle);
    Handle child(process.hProcess, CloseHandle);
    return true;
}
}
