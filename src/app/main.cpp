#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <filesystem>

#include "app/javan_app.h"
#include "extensions/launcher.h"
#include "include/cef_sandbox_win.h"
#include "include/cef_app.h"

namespace {

std::filesystem::path GetUserDataDir() {
    PWSTR local_app_data = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr,
                                       &local_app_data)) && local_app_data) {
        std::filesystem::path result(local_app_data);
        CoTaskMemFree(local_app_data);
        return result / L"JavanBrowser" / L"UserData";
    }
    return std::filesystem::temp_directory_path() / L"JavanBrowser" / L"UserData";
}

std::filesystem::path GetExecutableDir() {
    wchar_t buffer[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(buffer).parent_path();
}

}  // namespace

CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE hInstance, LPWSTR lpCmdLine,
                                    int nCmdShow, void* sandbox_info,
                                    cef_version_info_t* /*version_info*/) {
    if (!sandbox_info) return 1;
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(nCmdShow);

    CefMainArgs main_args(hInstance);
    CefRefPtr<JavanApp> app(new JavanApp());
    const int exit_code = CefExecuteProcess(main_args, app.get(), sandbox_info);
    if (exit_code >= 0) return exit_code;

    const std::filesystem::path font_path =
        GetExecutableDir() / L"ui" / L"assets" / L"fonts" / L"Vazirmatn-Regular.ttf";
    const bool native_font_loaded =
        std::filesystem::exists(font_path) &&
        AddFontResourceExW(font_path.c_str(), FR_PRIVATE, nullptr) > 0;

    CefSettings settings;
    settings.no_sandbox = false;
    settings.command_line_args_disabled = true;
    settings.multi_threaded_message_loop = false;
    settings.persist_session_cookies = false;

    std::filesystem::path user_data_dir = GetUserDataDir();
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const auto id = (argv && argc == 2) ? extension_space::ParseId(argv[1]) : std::wstring{};
    if (argv) LocalFree(argv);
    if (!id.empty()) {
        const auto root = extension_space::Root(id);
        if (root.empty() || !legacy_cleanup::Plain(root)) return 1;
        user_data_dir = root / L"Profile";
        // Only a brand-new directory may be used, never a previous customer's profile.
        if (!CreateDirectoryW(user_data_dir.c_str(), nullptr)) return 1;
        CefString(&settings.cache_path).FromWString(user_data_dir.wstring());
        app->extension_window = true;
    }
    std::filesystem::create_directories(user_data_dir);
    CefString(&settings.root_cache_path).FromWString(user_data_dir.wstring());
    settings.log_severity = LOGSEVERITY_DISABLE;

    if (!CefInitialize(main_args, settings, app.get(), sandbox_info)) {
        if (native_font_loaded) RemoveFontResourceExW(font_path.c_str(), FR_PRIVATE, nullptr);
        return 1;
    }

    CefRunMessageLoop();
    CefShutdown();
    if (!id.empty() && legacy_cleanup::Plain(user_data_dir.parent_path()))
        legacy_cleanup::RemoveTree(user_data_dir);

    if (native_font_loaded) RemoveFontResourceExW(font_path.c_str(), FR_PRIVATE, nullptr);
    return 0;
}
