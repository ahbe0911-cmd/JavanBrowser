#pragma once
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <filesystem>
#include <string>
#include "include/cef_parser.h"

namespace downloads {
enum Destination : UINT { Internal = 1, WindowsBrowser, Chrome, Edge, Firefox, Idm, Ask };
inline constexpr wchar_t key[] = L"Software\\JavanBrowser";

struct Application {
    UINT id;
    const wchar_t* name;
    const wchar_t* path;
};
inline constexpr Application apps[] = {
    {Chrome, L"Google Chrome", LR"(Google\Chrome\Application\chrome.exe)"},
    {Edge, L"Microsoft Edge", LR"(Microsoft\Edge\Application\msedge.exe)"},
    {Firefox, L"Mozilla Firefox", LR"(Mozilla Firefox\firefox.exe)"},
    {Idm, L"Internet Download Manager", LR"(Internet Download Manager\IDMan.exe)"}
};

// Only offer machine-wide installations in known Windows locations.
inline std::wstring Find(const Application& app) {
    for (const auto* folder : {&FOLDERID_ProgramFiles, &FOLDERID_ProgramFilesX86}) {
        PWSTR root = nullptr;
        const HRESULT hr = SHGetKnownFolderPath(*folder, 0, nullptr, &root);
        std::filesystem::path path;
        if (SUCCEEDED(hr) && root) path = std::filesystem::path(root) / app.path;
        CoTaskMemFree(root);
        std::error_code error;
        if (!path.empty() && std::filesystem::is_regular_file(path, error))
            return path.wstring();
    }
    return {};
}

inline UINT Preference() {
    DWORD value = 0;
    DWORD size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, key, L"DownloadTarget", RRF_RT_REG_DWORD,
                     nullptr, &value, &size) != ERROR_SUCCESS ||
        value < Internal || value > Ask) return Internal;
    return value;
}

inline UINT Select(HWND owner, bool save = true) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return 0;
    AppendMenuW(menu, MF_STRING, Internal, L"دانلود در مرورگر جوان");
    AppendMenuW(menu, MF_STRING, WindowsBrowser, L"مرورگر پیش‌فرض ویندوز (با تأیید)");
    for (const auto& app : apps)
        AppendMenuW(menu, MF_STRING | (Find(app).empty() ? MF_GRAYED : MF_ENABLED),
                    app.id, app.name);
    if (save) AppendMenuW(menu, MF_STRING, Ask, L"هر بار بپرس");
    CheckMenuRadioItem(menu, Internal, Ask, Preference(), MF_BYCOMMAND);
    POINT point{};
    GetCursorPos(&point);
    const UINT result = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY |
        TPM_RIGHTALIGN | TPM_LAYOUTRTL, point.x, point.y, 0, owner, nullptr);
    DestroyMenu(menu);
    if (!save) return result;
    if (result >= Internal && result <= Ask &&
        RegSetKeyValueW(HKEY_CURRENT_USER, key, L"DownloadTarget", REG_DWORD,
                        &result, sizeof(result)) != ERROR_SUCCESS) {
        MessageBoxW(owner, L"ذخیره تنظیم دانلود ممکن نشد.", L"Javan Browser", MB_ICONERROR);
    }
    return result;
}

// CanDownload runs for user-initiated downloads. Preserve the original request
// for POST, generated files and URLs carrying credentials or query parameters.
inline bool KeepInBrowser(HWND owner, const CefString& url, const CefString& method) {
    UINT target = Preference();
    if (target == Internal || method != "GET") return true;
    CefURLParts parts;
    if (!CefParseURL(url, parts) || CefString(&parts.scheme) != "https" ||
        !parts.host.length || parts.username.length || parts.password.length ||
        parts.query.length || parts.fragment.length) return true;
    const std::wstring address = url.ToWString();
    if (address.find_first_of(L"\"\r\n") != std::wstring::npos) return true;
    if (target == Ask) target = Select(owner, false);
    if (!target || target == Internal) return target == Internal;
    std::wstring destination = L"مرورگر پیش‌فرض ویندوز";
    std::wstring executable;
    for (const auto& app : apps) {
        if (target != app.id) continue;
        destination = app.name;
        executable = Find(app);
        if (executable.empty()) {
            MessageBoxW(owner, L"برنامه پیدا نشد. دانلود در جوان ادامه می‌یابد.",
                        L"Javan Browser", MB_ICONWARNING);
            return true;
        }
    }
    const std::wstring prompt = L"لینک به " + destination + L" ارسال شود؟" +
        L"\n\n" + CefString(&parts.host).ToWString() +
        L"\n\nلینک ممکن است در برنامه دیگر بماند. ورود شما منتقل نمی‌شود."
        L"\nبرای فایل شخصی یا نیازمند ورود، «خیر» را بزنید تا دانلود در جوان ادامه یابد.";
    const int choice = MessageBoxW(owner, prompt.c_str(), L"Javan Browser",
        MB_YESNOCANCEL | MB_DEFBUTTON2 | MB_RTLREADING | MB_RIGHT | MB_ICONQUESTION);
    if (choice != IDYES) return choice == IDNO;
    const std::wstring args = (target == Idm ? L"/d \"" : L"\"") + address + L"\"";
    const auto result = ShellExecuteW(owner, L"open",
        executable.empty() ? address.c_str() : executable.c_str(),
        executable.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) > 32)
        return false;
    MessageBoxW(owner, L"برنامه باز نشد. دانلود در جوان ادامه می‌یابد.",
                L"Javan Browser", MB_ICONWARNING);
    return true;
}
}  // namespace downloads
