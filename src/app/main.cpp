#include <windows.h>
#include <filesystem>

#include "app/javan_app.h"
#include "database/db_manager.h"
#include "include/cef_app.h"

namespace {

std::wstring GetExecutableDir() {
    wchar_t buffer[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    std::filesystem::path exe_path(buffer);
    return exe_path.parent_path().wstring();
}

}  // namespace

int APIENTRY wWinMain(HINSTANCE hInstance,
                      HINSTANCE hPrevInstance,
                      LPTSTR lpCmdLine,
                      int nCmdShow) {
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(nCmdShow);

    CefMainArgs main_args(hInstance);
    CefRefPtr<JavanApp> app(new JavanApp());

    // مدیریت پردازش‌های فرعی کرومیوم (Renderer, GPU, Extension Service Worker)
    int exit_code = CefExecuteProcess(main_args, app.get(), nullptr);
    if (exit_code >= 0) {
        return exit_code;
    }

    CefSettings settings;
    settings.no_sandbox = true;

    std::filesystem::path user_data_dir = std::filesystem::path(GetExecutableDir()) / L"UserData";
    std::filesystem::create_directories(user_data_dir);

    // راه‌اندازی پایگاه داده SQLite
    javan::db::DbManager::Instance().Initialize(user_data_dir / L"javan_browser.db");

    CefString(&settings.root_cache_path).FromWString(user_data_dir.wstring());
    CefString(&settings.cache_path).FromWString(user_data_dir.wstring());

    std::filesystem::path log_path = user_data_dir / L"javan_debug.log";
    CefString(&settings.log_file).FromWString(log_path.wstring());
    settings.log_severity = LOGSEVERITY_WARNING;

    if (!CefInitialize(main_args, settings, app.get(), nullptr)) {
        return 1;
    }

    CefRunMessageLoop();
    CefShutdown();
    javan::db::DbManager::Instance().Close();

    return 0;
}
