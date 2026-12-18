#include "browser/javan_client.h"
#include "app/javan_app.h"
#include "browser/downloads.h"
#include "include/cef_task.h"

#include "include/cef_app.h"
#include "include/cef_values.h"
#include "include/wrapper/cef_helpers.h"

namespace {
int g_live_browser_count = 0;
class StartCustomer final : public CefTask {
public:
    void Execute() override { JavanApp::OpenNewCustomerWindow(); }
private:
    IMPLEMENT_REFCOUNTING(StartCustomer);
};
}

void JavanClient::OpenExtensions() {
    CEF_REQUIRE_UI_THREAD();
    if (ending_ || confirming_ || !window_) return;
    CefRefPtr<JavanClient> pin(this);
    confirming_ = true;
    const bool ok = extensions_.Open(window_->GetWindowHandle());
    confirming_ = false;
    if (!ok && window_)
        MessageBoxW(window_->GetWindowHandle(), L"پنجرهٔ افزونه‌ها باز نشد.",
                    L"Javan Browser", MB_ICONERROR);
}

void JavanClient::EndSession() {
    CEF_REQUIRE_UI_THREAD();
    if (ending_ || confirming_ || !window_ || browser_list_.empty()) return;
    CefRefPtr<JavanClient> pin(this);
    confirming_ = true;
    const int result = MessageBoxW(window_->GetWindowHandle(),
        L"همهٔ تب‌ها و پنجرهٔ افزونه‌ها بسته شوند و نشست مشتری بعدی شروع شود؟\n"
        L"دانلودهای داخلی در حال انجام لغو می‌شوند. فرم‌های ذخیره‌نشده و ورود به سایت‌ها در نشست جدید در دسترس نیستند.\n"
        L"فایل‌های دانلودشده، کلیپ‌بورد و اطلاعات برنامه‌های دیگر باقی می‌مانند.",
        L"پایان نشست مشتری", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 | MB_RTLREADING);
    confirming_ = false;
    if (result != IDYES || !window_ || browser_list_.empty()) return;
    ending_ = true;
    transfers.CancelActive();
    open_service = {};
    title_changed = {};
    window_->Hide();
    extensions_.Stop();
    const auto closing = browser_list_;
    for (const auto& item : closing)
        if (item->IsValid()) item->GetHost()->CloseBrowser(true);
}

void JavanClient::SetBrowserChrome(CefRefPtr<CefTextfield> address_field,
                                   CefRefPtr<CefWindow> window) {
    CEF_REQUIRE_UI_THREAD();
    address_field_ = address_field;
    window_ = window;
    if (!window) {
        transfers.CancelActive();
        extensions_.Stop();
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
        if (JavanApp::IsDownloads(frame)) {
            address_field_->SetText("chrome://downloads/");
        } else if (JavanApp::IsDashboard(frame)) {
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

    browser_list_.push_back(browser);
    ++g_live_browser_count;
    if (ending_) browser->GetHost()->CloseBrowser(true);
}

void JavanClient::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
    CEF_REQUIRE_UI_THREAD();
    if (main_browser_ && main_browser_->IsSame(browser)) main_browser_ = nullptr;
    for (auto it = browser_list_.begin(); it != browser_list_.end(); ++it) {
        if ((*it)->IsSame(browser)) {
            browser_list_.erase(it);
            break;
        }
    }
    if (g_live_browser_count > 0) --g_live_browser_count;
    if (browser_list_.empty()) {
        address_field_ = nullptr;
        CefRefPtr<CefWindow> closing_window = window_;
        window_ = nullptr;
        if (closing_window) closing_window->Close();
    }
    if (g_live_browser_count == 0) {
        // Leave the close callback before constructing the replacement context.
        if (ending_ && CefPostTask(TID_UI, new StartCustomer())) return;
        CefQuitMessageLoop();
    }
}

void JavanClient::OnDownloadUpdated(CefRefPtr<CefBrowser> browser,
                                     CefRefPtr<CefDownloadItem> item,
                                     CefRefPtr<CefDownloadItemCallback> callback) {
    CEF_REQUIRE_UI_THREAD();
    if (!window_ || !browser) return;
    if (ending_) {
        if (item && item->IsValid() && item->IsInProgress() && callback) callback->Cancel();
        return;
    }
    transfers.Update(browser->GetIdentifier(), item, callback);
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
    if (!window_ || ending_ || source_process != PID_RENDERER) return false;
    if (message->GetName() == "javan_download_command" && JavanApp::IsDownloads(frame)) {
        auto args = message->GetArgumentList();
        if (!args || args->GetSize() != 2 || args->GetType(0) != VTYPE_STRING ||
            args->GetType(1) != VTYPE_DOUBLE) return true;
        const double id = args->GetDouble(1);
        if (!(id >= 0 && id <= UINT32_MAX) || id != static_cast<uint32_t>(id)) return true;
        transfers.Command(args->GetString(0).ToString(), static_cast<uint32_t>(id));
        auto reply = CefProcessMessage::Create("javan_download_rows");
        reply->GetArgumentList()->SetSize(1);
        reply->GetArgumentList()->SetString(0, transfers.Snapshot());
        frame->SendProcessMessage(PID_RENDERER, reply);
        return true;
    }
    if (!JavanApp::IsDashboard(frame)) return false;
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
        EndSession();
        return true;
    }
    return false;
}
