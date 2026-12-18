#include "browser/tab_manager.h"
#include "browser/javan_client.h"
#include "app/javan_app.h"
#include "database/db_manager.h"
#include "profiles/session_manager.h"

#include "include/cef_app.h"
#include "include/cef_values.h"
#include "include/wrapper/cef_helpers.h"

namespace {
int g_live_browser_count = 0;
bool g_session_restart_pending = false;
}

JavanClient::JavanClient(std::filesystem::path session_dir, CefRefPtr<CefRequestContext> customer_context)
    : customer_context_(customer_context), session_dir_(std::move(session_dir)) {}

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
    if (main_browser_ && browser && browser->IsSame(main_browser_) &&
        frame && frame->IsMain() && address_field_) {
        const std::string address = url.ToString();
        if (address.rfind("file:///", 0) == 0) {
            address_field_->SetText("");
        } else {
            address_field_->SetText(url);
        }
    }
}

void JavanClient::OnTitleChange(CefRefPtr<CefBrowser> browser,
                                const CefString& title) {
    CEF_REQUIRE_UI_THREAD();
    if (auto tabs = tabs_.lock()) tabs->Title(browser->GetIdentifier(), title);
    if (main_browser_ && browser && browser->IsSame(main_browser_) && window_) {
        const std::string page_title = title.ToString();
        if (page_title.empty()) {
            window_->SetTitle("Javan Browser");
        } else if (page_title.rfind("Javan Browser", 0) == 0) {
            window_->SetTitle(page_title);
        } else {
            window_->SetTitle(page_title + " — Javan Browser");
        }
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
    if (main_browser_ && main_browser_->IsSame(browser)) main_browser_ = nullptr;
    if (auto tabs = tabs_.lock()) tabs->Closed(browser->GetIdentifier());
    for (auto it = browser_list_.begin(); it != browser_list_.end(); ++it) {
        if ((*it)->IsSame(browser)) {
            browser_list_.erase(it);
            break;
        }
    }
    if (g_live_browser_count > 0) --g_live_browser_count;
    if (browser_list_.empty()) {
        SessionManager::Instance().ClearAndScheduleDelete(customer_context_, session_dir_);
        customer_context_ = nullptr;
        address_field_ = nullptr;
        CefRefPtr<CefWindow> closing_window = window_;
        window_ = nullptr;
        if (closing_window) closing_window->Close();
    }
    if (g_live_browser_count == 0 && !g_session_restart_pending) CefQuitMessageLoop();
}

bool JavanClient::OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                 CefRefPtr<CefRequest> request, bool, bool) {
    CEF_REQUIRE_UI_THREAD();
    // External links must never navigate the persistent operator profile.
    if (!browser->GetHost()->GetRequestContext()->IsSame(CefRequestContext::GetGlobalContext()))
        return false;
    const auto url = request->GetURL().ToString();
    return !frame->IsMain() || !JavanApp::IsTrustedUiUrl(url) || !url.ends_with("?view=sidebar");
}

bool JavanClient::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                           CefRefPtr<CefFrame> frame,
                                           CefProcessId source_process,
                                           CefRefPtr<CefProcessMessage> message) {
    CEF_REQUIRE_UI_THREAD();
    if (source_process != PID_RENDERER || !browser || !frame ||
        !frame->IsMain() || !message) return false;
    if (!JavanApp::IsTrustedUiUrl(frame->GetURL().ToString())) return false;
    if (session_closing_ || g_session_restart_pending) return true;
    if (message->GetName() == "javan_idm") {
        if (!browser->GetHost()->GetRequestContext()->IsSame(CefRequestContext::GetGlobalContext()) ||
            !frame->GetURL().ToString().ends_with("?view=sidebar")) return true;
        auto& db = javan::db::DbManager::Instance();
        auto args = message->GetArgumentList();
        constexpr auto key = "use_idm_when_available";
        const bool ok = !args->GetSize() || (args->GetSize() == 1 && args->GetType(0) == VTYPE_BOOL &&
                        db.SetSetting(key, args->GetBool(0) ? "1" : "0"));
        const std::string script = std::string("window.onIdmSetting?.(") +
            (db.Setting(key) == "1" ? "true," : "false,") + (ok ? "true)" : "false)");
        frame->ExecuteJavaScript(script, frame->GetURL(), 0);
        return true;
    }
    if (message->GetName() == "javan_navigate_main") {
        CefRefPtr<CefListValue> arguments = message->GetArgumentList();
        if (!arguments || arguments->GetSize() < 1 || arguments->GetType(0) != VTYPE_STRING)
            return true;
        const std::string target = arguments->GetString(0).ToString();
        const bool is_http = target.rfind("https://", 0) == 0 ||
                             target.rfind("http://", 0) == 0;
        if (is_http && main_browser_ && main_browser_->GetMainFrame()) {
            main_browser_->GetHost()->SetFocus(true);
            main_browser_->GetMainFrame()->LoadURL(target);
        }
        return true;
    }
    if (message->GetName() == "javan_clear_customer_session") {
        session_closing_ = true;
        g_session_restart_pending = true;
        JavanApp::OpenNewCustomerWindow();
        const auto closing_browsers = browser_list_;
        for (const auto& open_browser : closing_browsers) {
            if (open_browser) open_browser->GetHost()->CloseBrowser(true);
        }
        return true;
    }
    return false;
}

void JavanClient::SetActiveBrowser(CefRefPtr<CefBrowser> browser) {
    main_browser_ = browser;
    if (!browser) return;
    auto frame = browser->GetMainFrame();
    if (frame) OnAddressChange(browser, frame, frame->GetURL());
    if (window_) window_->SetTitle("Javan Browser");
}

bool JavanClient::OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>, int,
                               const CefString&, const CefString&, WindowOpenDisposition,
                               bool, const CefPopupFeatures&, CefWindowInfo&,
                               CefRefPtr<CefClient>& client, CefBrowserSettings&,
                               CefRefPtr<CefDictionaryValue>&, bool*) {
    CEF_REQUIRE_UI_THREAD();
    if (session_closing_ || tabs_.expired() || !customer_context_ ||
        !browser->GetHost()->GetRequestContext()->IsSame(customer_context_)) return true;
    // Keep Chromium's opener, POST body and JS window handle intact.
    client = this;
    return false;
}
