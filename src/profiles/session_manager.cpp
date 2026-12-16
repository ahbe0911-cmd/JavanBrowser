#include "profiles/session_manager.h"

#include <windows.h>
#include <chrono>
#include "include/cef_cookie.h"
#include "include/cef_request_context_handler.h"
#include "include/wrapper/cef_helpers.h"

namespace {

std::filesystem::path GetExecutableDir() {
    wchar_t buffer[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(buffer).parent_path();
}

}  // namespace

SessionManager& SessionManager::Instance() {
    static SessionManager instance;
    return instance;
}

std::filesystem::path SessionManager::GetSessionsRootDir() const {
    return GetExecutableDir() / L"UserData" / L"CustomerSessions";
}

CefRefPtr<CefRequestContext> SessionManager::CreateCustomerContext(
    std::filesystem::path& out_session_dir) {
    CEF_REQUIRE_UI_THREAD();

    auto timestamp = std::chrono::system_clock::now().time_since_epoch().count();
    out_session_dir = GetSessionsRootDir() / (L"customer_" + std::to_wstring(timestamp));
    std::filesystem::create_directories(out_session_dir);

    CefRequestContextSettings settings;
    CefString(&settings.cache_path).FromWString(out_session_dir.wstring());
    settings.persist_session_cookies = false;

    return CefRequestContext::CreateContext(settings, nullptr);
}

void SessionManager::ClearAndScheduleDelete(CefRefPtr<CefRequestContext> context,
                                            const std::filesystem::path& session_dir) {
    CEF_REQUIRE_UI_THREAD();

    if (context) {
        CefRefPtr<CefCookieManager> cookie_manager = context->GetCookieManager(nullptr);
        if (cookie_manager) {
            cookie_manager->DeleteCookies("", "", nullptr);
        }
    }

    if (!session_dir.empty()) {
        std::error_code ec;
        std::filesystem::remove_all(session_dir, ec);
    }
}

void SessionManager::CleanupStaleSessions() {
    std::filesystem::path root = GetSessionsRootDir();
    std::error_code ec;
    if (std::filesystem::exists(root, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
            std::filesystem::remove_all(entry.path(), ec);
        }
    }
}
