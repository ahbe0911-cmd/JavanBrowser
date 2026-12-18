#include "profiles/session_manager.h"
#include "profiles/legacy_cleanup.h"
#include <shlobj.h>
#include "include/cef_request_context_handler.h"
#include "include/wrapper/cef_helpers.h"

CefRefPtr<CefRequestContext> SessionManager::CreateCustomerContext() {
    CEF_REQUIRE_UI_THREAD();
    // A fresh, unshared context with no cache_path is off the record.
    CefRequestContextSettings settings;
    settings.persist_session_cookies = false;
    return CefRequestContext::CreateContext(settings, nullptr);
}

void SessionManager::CleanupStaleSessions() {
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) || !local)
        return;
    const auto app = std::filesystem::path(local) / L"JavanBrowser";
    CoTaskMemFree(local);
    const auto data = app / L"UserData";
    if (legacy_cleanup::Plain(app) && legacy_cleanup::Plain(data))
        legacy_cleanup::Cleanup(data / L"CustomerSessions");
}
