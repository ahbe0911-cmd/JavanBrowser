#include "browser/javan_client.h"
#include "app/javan_app.h"
#include "browser/downloads.h"
#include "profiles/session_manager.h"

#include "include/cef_app.h"
#include "include/cef_values.h"
#include "include/wrapper/cef_helpers.h"

namespace {
int g_live_browser_count = 0;
bool g_session_restart_pending = false;
}

JavanClient::JavanClient(std::filesystem::path session_dir)
    : session_dir_(std::move(session_dir)) {}

void JavanClient::SetBrowserChrome(CefRefPtr<CefTextfield> address_field,
                                   CefRefPtr<CefWindow> window) {
    CEF_REQUIRE_UI_THREAD();
    address_field_ = address_field;
    window_ = window;
    if (!window) {
        open_service = {};
        title_changed = {};
        main_browser_ = nullptr;
    }
}

void JavanClient::OnAddressChange(CefRefPtr<CefBrowser> browser,
                                  CefRefPtr<CefFrame> frame,
                                  const CefString& url) {
    CEF_REQUIRE_UI_THREAD();
    if (main_browser_ && browser && browser->IsSame(main_browser_) &&
        frame && frame->IsMain() && address_field_) {
        if (JavanApp::IsDashboard(frame)) {
            address_field_->SetText("");
        } else {
            address_field_->SetText(url);
        }
    }
}

void JavanClient::OnTitleChange(CefRefPtr<CefBrowser> browser,
                                const CefString& title) {
    CEF_REQUIRE_UI_THREAD();
    if (title_changed) title_changed(browser, title);
    if (main_browser_ && browser && browser->IsSame(main_browser_) && window_) {
        window_->SetTitle(title.empty() ? "Javan Browser" : title.ToString() + " — Javan Browser");
    }
}

void JavanClient::Activate(CefRefPtr<CefBrowser> browser, const CefString& title) {
    CEF_REQUIRE_UI_THREAD();
    main_browser_ = browser;
    if (address_field_) address_field_->SetText("");
    if (window_) window_->SetTitle(title.empty() ? "Javan Browser" : title.ToString() + " — Javan Browser");
    if (browser) {
        auto frame = browser->GetMainFrame();
        if (frame) OnAddressChange(browser, frame, frame->GetURL());
    }
}

void JavanClient::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
    CEF_REQUIRE_UI_THREAD();
    if (g_session_restart_pending) g_session_restart_pending = false;

    browser_list_.push_back(browser);
    ++g_live_browser_count;
}

void JavanClient::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
    CEF_REQUIRE_UI_THREAD();
    CefRefPtr<CefRequestContext> context = browser->GetHost()->GetRequestContext();
    if (main_browser_ && main_browser_->IsSame(browser)) main_browser_ = nullptr;
    for (auto it = browser_list_.begin(); it != browser_list_.end(); ++it) {
        if ((*it)->IsSame(browser)) {
            browser_list_.erase(it);
            break;
        }
    }
    if (g_live_browser_count > 0) --g_live_browser_count;
    if (browser_list_.empty()) {
        SessionManager::Instance().ClearAndScheduleDelete(context, session_dir_);
        address_field_ = nullptr;
        CefRefPtr<CefWindow> closing_window = window_;
        window_ = nullptr;
        if (closing_window) closing_window->Close();
    }
    if (g_live_browser_count == 0 && !g_session_restart_pending) CefQuitMessageLoop();
}

bool JavanClient::CanDownload(CefRefPtr<CefBrowser> browser, const CefString& url,
                              const CefString& request_method) {
    CEF_REQUIRE_UI_THREAD();
    return downloads::KeepInBrowser(browser->GetHost()->GetWindowHandle(), url, request_method);
}

bool JavanClient::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                           CefRefPtr<CefFrame> frame,
                                           CefProcessId source_process,
                                           CefRefPtr<CefProcessMessage> message) {
    CEF_REQUIRE_UI_THREAD();
    if (source_process != PID_RENDERER || !JavanApp::IsDashboard(frame)) return false;
    if (message->GetName() == "javan_navigate_main") {
        CefRefPtr<CefListValue> arguments = message->GetArgumentList();
        if (!arguments || arguments->GetSize() < 1 || arguments->GetType(0) != VTYPE_STRING)
            return true;
        const std::string target = arguments->GetString(0).ToString();
        const bool is_http = target.rfind("https://", 0) == 0 ||
                             target.rfind("http://", 0) == 0;
        if (is_http && open_service) open_service(target);
        return true;
    }
    if (message->GetName() == "javan_clear_customer_session") {
        CefRefPtr<CefRequestContext> old_context = browser->GetHost()->GetRequestContext();
        const std::filesystem::path old_dir = session_dir_;
        if (!open_service) return true;
        open_service = {};
        title_changed = {};
        g_session_restart_pending = true;
        JavanApp::OpenNewCustomerWindow();
        SessionManager::Instance().ClearAndScheduleDelete(old_context, old_dir);
        const auto closing = browser_list_;
        for (const auto& open_browser : closing) {
            if (open_browser) open_browser->GetHost()->CloseBrowser(true);
        }
        return true;
    }
    return false;
}
