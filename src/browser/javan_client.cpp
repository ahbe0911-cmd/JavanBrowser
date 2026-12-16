#include "browser/javan_client.h"
#include "app/javan_app.h"
#include "profiles/session_manager.h"

#include "include/cef_app.h"
#include "include/wrapper/cef_helpers.h"

JavanClient::JavanClient(std::filesystem::path session_dir)
    : session_dir_(std::move(session_dir)) {}

void JavanClient::SetBrowserChrome(CefRefPtr<CefTextfield> address_field,
                                   CefRefPtr<CefWindow> window) {
    CEF_REQUIRE_UI_THREAD();
    address_field_ = address_field;
    window_ = window;
}

void JavanClient::OnAddressChange(CefRefPtr<CefBrowser> browser,
                                  CefRefPtr<CefFrame> frame,
                                  const CefString& url) {
    CEF_REQUIRE_UI_THREAD();
    if (frame && frame->IsMain() && address_field_) {
        address_field_->SetText(url);
    }
}

void JavanClient::OnTitleChange(CefRefPtr<CefBrowser> browser,
                                const CefString& title) {
    CEF_REQUIRE_UI_THREAD();
    if (window_) {
        const std::string page_title = title.ToString();
        window_->SetTitle(page_title.empty() ? "Javan Browser" : page_title + " — Javan Browser");
    }
}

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
        address_field_ = nullptr;
        window_ = nullptr;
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
        const std::filesystem::path old_dir = session_dir_;
        JavanApp::OpenNewCustomerWindow();
        SessionManager::Instance().ClearAndScheduleDelete(old_context, old_dir);
        browser->GetHost()->CloseBrowser(true);
        return true;
    }
    return false;
}
