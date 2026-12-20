#include "browser/javan_client.h"
#include "app/javan_app.h"
#include "profiles/session_manager.h"

#include <algorithm>
#include <windows.h>
#include "include/cef_app.h"
#include "include/cef_parser.h"
#include "include/views/cef_browser_view.h"
#include "include/cef_values.h"
#include "include/wrapper/cef_helpers.h"

namespace {
int g_live_browser_count = 0;
bool g_session_restart_pending = false;
}

JavanClient::JavanClient(std::filesystem::path session_dir,
    CefRefPtr<CefRequestContext> customer_context, std::string sidebar_url)
    : session_dir_(std::move(session_dir)), customer_context_(customer_context),
      sidebar_url_(std::move(sidebar_url)) {}

bool JavanClient::OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
    CefRefPtr<CefRequest> request, bool user_gesture, bool is_redirect) {
    CEF_REQUIRE_UI_THREAD();
    if (!browser || !request) return true;
    auto context = browser->GetHost()->GetRequestContext();
    // The persistent office profile must never navigate to a customer website.
    if (context && context->IsGlobal())
        return request->GetURL().ToString() != sidebar_url_;
    return false;
}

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
    } else if (browser && frame && frame->IsMain()) {
        auto view = CefBrowserView::GetForBrowser(browser);
        auto phone = view ? view->GetWindow() : nullptr;
        if (phone && window_ && !phone->IsSame(window_)) {
            CefURLParts parts;
            const bool parsed = CefParseURL(url, parts);
            const auto domain = parsed ? CefString(&parts.host).ToString() : std::string();
            const auto scheme = parsed ? CefString(&parts.scheme).ToString() : std::string();
            phone->SetTitle((domain.empty() ? std::string("Local page") :
                scheme + "://" + domain) + " — Javan Mobile");
        }
    }
}

void JavanClient::OnTitleChange(CefRefPtr<CefBrowser> browser,
                                const CefString& title) {
    CEF_REQUIRE_UI_THREAD();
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
    if (!main_browser_ && browser->GetHost()->GetRequestContext()->IsSame(customer_context_))
        main_browser_ = browser;
    browser_list_.push_back(browser);
    ++g_live_browser_count;
}

void JavanClient::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
    CEF_REQUIRE_UI_THREAD();
    const bool closing_main = main_browser_ && main_browser_->IsSame(browser);
    if (closing_main) main_browser_ = nullptr;
    for (auto it = browser_list_.begin(); it != browser_list_.end(); ++it) {
        if ((*it)->IsSame(browser)) {
            browser_list_.erase(it);
            break;
        }
    }
    if (g_live_browser_count > 0) --g_live_browser_count;
    // No auxiliary messenger may outlive its customer session.
    if (closing_main && !browser_list_.empty()) {
        const auto remaining = browser_list_;
        for (const auto& other : remaining) {
            if (other) other->GetHost()->CloseBrowser(true);
        }
        return;
    }
    if (browser_list_.empty()) {
        messenger_windows_.clear();
        SessionManager::Instance().ClearAndScheduleDelete(customer_context_, session_dir_);
        address_field_ = nullptr;
        CefRefPtr<CefWindow> closing_window = window_;
        window_ = nullptr;
        if (closing_window) closing_window->Close();
    }
    if (g_live_browser_count == 0 && !g_session_restart_pending) CefQuitMessageLoop();
}

bool JavanClient::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                           CefRefPtr<CefFrame> frame,
                                           CefProcessId source_process,
                                           CefRefPtr<CefProcessMessage> message) {
    CEF_REQUIRE_UI_THREAD();
    if (source_process != PID_RENDERER || !browser || !frame ||
        !frame->IsMain() || !message) return false;
    // Validate privileged IPC in the browser process, not only in the renderer.
    if (message->GetName() != "javan_navigate_main" &&
        message->GetName() != "javan_clear_customer_session" &&
        message->GetName() != "javan_open_messenger") return false;
    wchar_t executable[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return true;
    const auto local = (std::filesystem::path(executable).parent_path() /
                        L"ui" / L"dashboard" / L"index.html").u8string();
    std::string url = "file:///";
    constexpr char hex[] = "0123456789ABCDEF";
    for (unsigned char ch : local) {
        if (ch == '\\') ch = '/';
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '/' || ch == ':' ||
            ch == '-' || ch == '_' || ch == '.' || ch == '~') {
            url.push_back(static_cast<char>(ch));
        } else {
            url.push_back('%');
            url.push_back(hex[ch >> 4]);
            url.push_back(hex[ch & 15]);
        }
    }
    const auto sender_url = frame->GetURL().ToString();
    if (sender_url != url && sender_url != url + "?view=sidebar") return true;
    if (std::none_of(browser_list_.begin(), browser_list_.end(),
                     [&](const auto& item) { return item && item->IsSame(browser); }))
        return true;
    if (g_session_restart_pending) return true;
    if (message->GetName() == "javan_open_messenger") {
        auto args = message->GetArgumentList();
        if (sender_url != url + "?view=sidebar" || !main_browser_ ||
            !args || args->GetSize() != 1 || args->GetType(0) != VTYPE_STRING)
            return true;
        const auto service = args->GetString(0).ToString();
        if (service != "rubika" && service != "shad" &&
            service != "eitaa" && service != "bale") return true;
        auto found = messenger_windows_.find(service);
        if (found != messenger_windows_.end() && found->second &&
            !found->second->IsClosed()) {
            found->second->Show();
            found->second->Activate();
            return true;
        }
        auto phone = JavanApp::OpenMessengerWindow(
            this, main_browser_->GetHost()->GetRequestContext(), service);
        if (phone) messenger_windows_[service] = phone;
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
