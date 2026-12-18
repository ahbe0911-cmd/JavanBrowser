#include "profiles/session_manager.h"

#include <windows.h>
#include <shlobj.h>
#include "include/cef_cookie.h"
#include "include/cef_request_context_handler.h"
#include "include/wrapper/cef_helpers.h"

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

SessionManager& SessionManager::Instance() {
    static SessionManager instance;
    return instance;
}

std::filesystem::path SessionManager::GetSessionsRootDir() const {
    return GetUserDataDir() / L"CustomerSessions";
}

CefRefPtr<CefRequestContext> SessionManager::CreateCustomerContext(
    std::filesystem::path& out_session_dir) {
    CEF_REQUIRE_UI_THREAD();
    // A fresh, non-persistent request context for every customer.
    // Never share the global profile or create a customer cache on disk.
    out_session_dir.clear();
    CefRequestContextSettings settings;
    settings.persist_session_cookies = false;
    return CefRequestContext::CreateContext(settings, nullptr);
}

void SessionManager::ClearAndScheduleDelete(CefRefPtr<CefRequestContext> context,
                                            const std::filesystem::path& session_dir) {
    CEF_REQUIRE_UI_THREAD();
    if (context) {
        CefRefPtr<CefCookieManager> cookie_manager = context->GetCookieManager(nullptr);
        if (cookie_manager) cookie_manager->DeleteCookies("", "", nullptr);
    }
    // New sessions have no disk directory. Legacy directories are handled
    // at startup, not while Chromium may still hold open files.
    (void)session_dir;
}

void SessionManager::CleanupStaleSessions() {
    const std::filesystem::path root = GetSessionsRootDir();
    std::error_code ec;
    if (std::filesystem::exists(root, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
            std::error_code entry_error;
            if (entry.path().filename().wstring().rfind(L"customer_", 0) != 0 ||
                !entry.is_directory(entry_error) || entry.is_symlink(entry_error) || entry_error)
                continue;
            std::filesystem::remove_all(entry.path(), entry_error);
            if (entry_error) OutputDebugStringW(L"JavanBrowser: legacy session cleanup failed.\n");
        }
    }
}
