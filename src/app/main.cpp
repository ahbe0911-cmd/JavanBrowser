#include <windows.h>
#include <shlobj.h>
#include <filesystem>

#include "app/javan_app.h"
#include "database/db_manager.h"
#include "include/cef_app.h"
#if defined(CEF_USE_BOOTSTRAP) || defined(JAVAN_USE_SANDBOX)
#include "include/cef_sandbox_win.h"
#include "include/cef_version_info.h"
#endif

#include "core/paths.h"
#include "core/crash_handler.h"
#include <exception>

static int RunJavan(HINSTANCE hInstance, void* sandbox_info) {
    // Dispatch Chromium subprocesses before browser-only filesystem and font work.
    CefMainArgs main_args(hInstance);
    CefRefPtr<JavanApp> app(new JavanApp());
    const int exit_code = CefExecuteProcess(main_args, app.get(), sandbox_info);
    if (exit_code >= 0) return exit_code;

    try {
    const auto user_data_dir = javan::core::GetUserDataDir();
    std::filesystem::create_directories(user_data_dir);
    if (!javan::core::InstallCrashHandler(user_data_dir))
        OutputDebugStringW(L"JavanBrowser: crash handler unavailable.\n");
    const std::filesystem::path font_path =
        javan::core::GetExecutableDir() / L"ui" / L"assets" / L"fonts" / L"Vazirmatn-Regular.ttf";
    const bool native_font_loaded =
        std::filesystem::exists(font_path) &&
        AddFontResourceExW(font_path.c_str(), FR_PRIVATE, nullptr) > 0;

    CefSettings settings;
    settings.no_sandbox = sandbox_info == nullptr;
    if (settings.no_sandbox) OutputDebugStringW(L"JavanBrowser: sandbox disabled by build configuration.\n");
    settings.multi_threaded_message_loop = false;
    settings.persist_session_cookies = true;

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
        MessageBoxW(nullptr, L"Cannot initialize the local database.", L"Javan Browser", MB_OK | MB_ICONERROR);
        CefShutdown();
        if (native_font_loaded) RemoveFontResourceExW(font_path.c_str(), FR_PRIVATE, nullptr);
        return 1;
    }
    CefRunMessageLoop();
    CefShutdown();
    javan::db::DbManager::Instance().Close();

    if (native_font_loaded) RemoveFontResourceExW(font_path.c_str(), FR_PRIVATE, nullptr);
    return 0;
    } catch (const std::exception&) {
        MessageBoxW(nullptr, L"Cannot initialize application data.", L"Javan Browser", MB_OK | MB_ICONERROR);
        return 1;
    }
}

#if defined(CEF_USE_BOOTSTRAP)
CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE instance, LPWSTR, int, void* sandbox_info,
                                    cef_version_info_t*) {
    if (!sandbox_info) return 1;
    return RunJavan(instance, sandbox_info);
}
#else
int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
#ifdef JAVAN_USE_SANDBOX
    CefScopedSandboxInfo scoped;
    if (!scoped.sandbox_info()) return 1;
    return RunJavan(instance, scoped.sandbox_info());
#else
    return RunJavan(instance, nullptr);
#endif
}
#endif
