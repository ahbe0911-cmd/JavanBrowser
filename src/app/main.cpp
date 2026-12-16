#include <windows.h>
#include <shlobj.h>
#include <filesystem>

#include "app/javan_app.h"
#include "database/db_manager.h"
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

}  // namespace

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                      LPTSTR lpCmdLine, int nCmdShow) {
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(nCmdShow);

    CefMainArgs main_args(hInstance);
    CefRefPtr<JavanApp> app(new JavanApp());
    const int exit_code = CefExecuteProcess(main_args, app.get(), nullptr);
    if (exit_code >= 0) return exit_code;

    CefSettings settings;
    settings.no_sandbox = true;

    const std::filesystem::path user_data_dir = GetUserDataDir();
    std::filesystem::create_directories(user_data_dir);
    CefString(&settings.root_cache_path).FromWString(user_data_dir.wstring());
    CefString(&settings.cache_path).FromWString(user_data_dir.wstring());

    const std::filesystem::path log_path = user_data_dir / L"javan_debug.log";
    CefString(&settings.log_file).FromWString(log_path.wstring());
    settings.log_severity = LOGSEVERITY_WARNING;

    if (!CefInitialize(main_args, settings, app.get(), nullptr)) return 1;
    javan::db::DbManager::Instance().Initialize(user_data_dir / L"javan_browser.db");
    CefRunMessageLoop();
    CefShutdown();
    javan::db::DbManager::Instance().Close();
    return 0;
}
