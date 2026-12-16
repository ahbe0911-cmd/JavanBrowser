#include "browser/javan_client.h"
#include "app/javan_app.h"
#include "profiles/session_manager.h"

#include "include/cef_app.h"
#include "include/wrapper/cef_helpers.h"

JavanClient::JavanClient(std::filesystem::path session_dir)
    : session_dir_(std::move(session_dir)) {}

void JavanClient::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
    CEF_REQUIRE_UI_THREAD();
    browser_list_.push_back(browser);
}

void JavanClient::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
    CEF_REQUIRE_UI_THREAD();

    CefRefPtr<CefRequestContext> context = browser->GetHost()->GetRequestContext();

    for (auto it = browser_list_.begin(); it != browser_list_.end(); ++it) {
        if ((*it)->IsSame(browser)) {
            browser_list_.erase(it);
            break;
        }
    }

    if (browser_list_.empty()) {
        SessionManager::Instance().ClearAndScheduleDelete(context, session_dir_);
        CefQuitMessageLoop();
    }
}

bool JavanClient::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                           CefRefPtr<CefFrame> frame,
                                           CefProcessId source_process,
                                           CefRefPtr<CefProcessMessage> message) {
    CEF_REQUIRE_UI_THREAD();

    if (message->GetName() == "javan_clear_customer_session") {
        CefRefPtr<CefRequestContext> old_context = browser->GetHost()->GetRequestContext();
        std::filesystem::path old_dir = session_dir_;

        JavanApp::OpenNewCustomerWindow();
        SessionManager::Instance().ClearAndScheduleDelete(old_context, old_dir);
        browser->GetHost()->CloseBrowser(true);
        return true;
    }

    return false;
}
