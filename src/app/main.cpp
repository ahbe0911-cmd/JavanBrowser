#include <windows.h>
#include <shlobj.h>
#include <filesystem>

#include "app/javan_app.h"
#include "database/db_manager.h"
#include "include/cef_app.h"
#include "include/cef_sandbox_win.h"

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

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                      LPTSTR lpCmdLine, int nCmdShow) {
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(nCmdShow);

    // Dispatch Chromium subprocesses before browser-only filesystem and font work.
    CefMainArgs main_args(hInstance);
    CefRefPtr<JavanApp> app(new JavanApp());
    CefScopedSandboxInfo scoped_sandbox;
    void* sandbox_info = scoped_sandbox.sandbox_info();
    const int exit_code = CefExecuteProcess(main_args, app.get(), sandbox_info);
    if (exit_code >= 0) return exit_code;

    const std::filesystem::path font_path =
        GetExecutableDir() / L"ui" / L"assets" / L"fonts" / L"Vazirmatn-Regular.ttf";
    const bool native_font_loaded =
        std::filesystem::exists(font_path) &&
        AddFontResourceExW(font_path.c_str(), FR_PRIVATE, nullptr) > 0;

    CefSettings settings;
    settings.no_sandbox = false;
    settings.multi_threaded_message_loop = false;
    settings.persist_session_cookies = false;

    const std::filesystem::path user_data_dir = GetUserDataDir();
    const std::filesystem::path browser_cache_dir = user_data_dir / L"BrowserCache";
    std::filesystem::create_directories(user_data_dir);
    std::filesystem::create_directories(browser_cache_dir);
    CefString(&settings.root_cache_path).FromWString(user_data_dir.wstring());
    CefString(&settings.cache_path).FromWString(browser_cache_dir.wstring());

    const std::filesystem::path log_path = user_data_dir / L"javan_debug.log";
    CefString(&settings.log_file).FromWString(log_path.wstring());
    settings.log_severity = LOGSEVERITY_WARNING;

    if (!CefInitialize(main_args, settings, app.get(), sandbox_info)) {
        if (native_font_loaded) RemoveFontResourceExW(font_path.c_str(), FR_PRIVATE, nullptr);
        return 1;
    }

    if (!javan::db::DbManager::Instance().Initialize(user_data_dir / L"javan_browser.db")) {
        MessageBoxW(nullptr, L"Unable to initialize the Javan Browser database.",
                    L"Javan Browser", MB_OK | MB_ICONERROR);
        // CEF may already have created windows; run its normal close lifecycle.
        // Do not call CefShutdown while live browser instances remain.
    }
    CefRunMessageLoop();
    CefShutdown();
    javan::db::DbManager::Instance().Close();

    if (native_font_loaded) RemoveFontResourceExW(font_path.c_str(), FR_PRIVATE, nullptr);
    return 0;
}
