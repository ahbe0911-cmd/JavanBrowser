#include "app/javan_app.h"
#include "browser/javan_client.h"
#include "profiles/session_manager.h"

#include <windows.h>
#include <algorithm>
#include <filesystem>

#include "include/cef_v8.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_window.h"
#include "include/wrapper/cef_helpers.h"

namespace {

std::string GetDashboardUrl() {
    wchar_t buffer[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    std::filesystem::path dashboard_path =
        std::filesystem::path(buffer).parent_path() / L"ui" / L"dashboard" / L"index.html";

    const auto utf8_path = dashboard_path.u8string();
    std::string path_str(reinterpret_cast<const char*>(utf8_path.data()), utf8_path.size());
    std::replace(path_str.begin(), path_str.end(), '\\', '/');
    return "file:///" + path_str;
}

class JavanV8Handler : public CefV8Handler {
public:
    explicit JavanV8Handler(CefRefPtr<CefBrowser> browser) : browser_(browser) {}

    bool Execute(const CefString& name,
                 CefRefPtr<CefV8Value> object,
                 const CefV8ValueList& arguments,
                 CefRefPtr<CefV8Value>& retval,
                 CefString& exception) override {
        if (name == "clearCustomerSession" && browser_) {
            CefRefPtr<CefProcessMessage> msg =
                CefProcessMessage::Create("javan_clear_customer_session");
            browser_->GetMainFrame()->SendProcessMessage(PID_BROWSER, msg);
            retval = CefV8Value::CreateBool(true);
            return true;
        }
        return false;
    }

private:
    CefRefPtr<CefBrowser> browser_;
    IMPLEMENT_REFCOUNTING(JavanV8Handler);
};

class JavanBrowserViewDelegate : public CefBrowserViewDelegate {
public:
    cef_runtime_style_t GetBrowserRuntimeStyle() override {
        return CEF_RUNTIME_STYLE_CHROME;
    }

    cef_chrome_toolbar_type_t GetChromeToolbarType(
        CefRefPtr<CefBrowserView> browser_view) override {
        return CEF_CTT_NORMAL;
    }

private:
    IMPLEMENT_REFCOUNTING(JavanBrowserViewDelegate);
};

class JavanWindowDelegate : public CefWindowDelegate {
public:
    explicit JavanWindowDelegate(CefRefPtr<CefBrowserView> browser_view)
        : browser_view_(browser_view) {}

    cef_runtime_style_t GetWindowRuntimeStyle() override {
        return CEF_RUNTIME_STYLE_CHROME;
    }

    void OnWindowCreated(CefRefPtr<CefWindow> window) override {
        window->AddChildView(browser_view_);
        window->SetTitle("Javan Browser — نشست ایزوله مشتری");
        window->Show();
        browser_view_->RequestFocus();
    }

    void OnWindowDestroyed(CefRefPtr<CefWindow> window) override {
        browser_view_ = nullptr;
    }

    bool CanClose(CefRefPtr<CefWindow> window) override {
        CefRefPtr<CefBrowser> browser = browser_view_->GetBrowser();
        return browser ? browser->GetHost()->TryCloseBrowser() : true;
    }

    CefRect GetInitialBounds(CefRefPtr<CefWindow> window) override {
        return CefRect(100, 100, 1280, 800);
    }

private:
    CefRefPtr<CefBrowserView> browser_view_;
    IMPLEMENT_REFCOUNTING(JavanWindowDelegate);
};

}  // namespace

void JavanApp::OpenNewCustomerWindow() {
    CEF_REQUIRE_UI_THREAD();

    std::filesystem::path session_dir;
    CefRefPtr<CefRequestContext> customer_context =
        SessionManager::Instance().CreateCustomerContext(session_dir);

    CefRefPtr<JavanClient> client(new JavanClient(session_dir));
    CefBrowserSettings browser_settings;

    CefRefPtr<CefBrowserView> browser_view = CefBrowserView::CreateBrowserView(
        client,
        GetDashboardUrl(),
        browser_settings,
        nullptr,
        customer_context,
        new JavanBrowserViewDelegate());

    CefWindow::CreateTopLevelWindow(new JavanWindowDelegate(browser_view));
}

void JavanApp::OnContextInitialized() {
    CEF_REQUIRE_UI_THREAD();
    SessionManager::Instance().CleanupStaleSessions();
    OpenNewCustomerWindow();
}

void JavanApp::OnContextCreated(CefRefPtr<CefBrowser> browser,
                                CefRefPtr<CefFrame> frame,
                                CefRefPtr<CefV8Context> context) {
    std::string url = frame->GetURL().ToString();
    if (url.rfind("file:///", 0) != 0) {
        return;
    }

    CefRefPtr<CefV8Value> global = context->GetGlobal();
    CefRefPtr<CefV8Value> bridge = CefV8Value::CreateObject(nullptr, nullptr);
    CefRefPtr<CefV8Handler> handler = new JavanV8Handler(browser);

    CefRefPtr<CefV8Value> clear_fn =
        CefV8Value::CreateFunction("clearCustomerSession", handler);
    bridge->SetValue("clearCustomerSession", clear_fn, V8_PROPERTY_ATTRIBUTE_READONLY);

    global->SetValue("javanBridge", bridge, V8_PROPERTY_ATTRIBUTE_READONLY);
}
