#include <fstream>
#include <iterator>
#include "include/cef_image.h"
#include "browser/tab_manager.h"
#include "app/javan_app.h"
#include "browser/javan_client.h"
#include "profiles/session_manager.h"
#include "core/paths.h"

#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <string>

#include "include/cef_parser.h"
#include "include/cef_values.h"
#include "include/cef_v8.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_textfield.h"
#include "include/views/cef_textfield_delegate.h"
#include "include/views/cef_window.h"
#include "include/wrapper/cef_helpers.h"

namespace {

std::string EncodeFilePath(const std::string& input) {
    static const char hex[] = "0123456789ABCDEF";
    std::string output;
    output.reserve(input.size());
    for (unsigned char ch : input) {
        const bool safe = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                          (ch >= '0' && ch <= '9') || ch == '/' || ch == ':' ||
                          ch == '-' || ch == '_' || ch == '.' || ch == '~';
        if (safe) output.push_back(static_cast<char>(ch));
        else {
            output.push_back('%');
            output.push_back(hex[(ch >> 4) & 0x0F]);
            output.push_back(hex[ch & 0x0F]);
        }
    }
    return output;
}

std::string GetLocalUiUrl(const std::filesystem::path& relative_path) {
    const auto local_path = javan::core::GetExecutableDir() / L"ui" / relative_path;
    const auto utf8_path = local_path.u8string();
    const std::string path(reinterpret_cast<const char*>(utf8_path.data()), utf8_path.size());
    std::string normalized = path;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    return "file:///" + EncodeFilePath(normalized);
}

std::string GetDashboardUrl() {
    return GetLocalUiUrl(std::filesystem::path(L"dashboard") / L"index.html");
}

std::string GetSidebarUrl() {
    return GetDashboardUrl() + "?view=sidebar";
}

std::string NormalizeAddress(const std::string& raw) {
    std::string value = raw;
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    value = value.substr(first, last - first + 1);
    if (value.find("://") != std::string::npos ||
        value.rfind("file:", 0) == 0 || value.rfind("about:", 0) == 0) return value;
    const bool has_space = value.find_first_of(" \t\r\n") != std::string::npos;
    const bool looks_like_host = !has_space &&
        (value == "localhost" || value.find('.') != std::string::npos);
    if (looks_like_host) return "https://" + value;
    return "https://www.google.com/search?q=" +
           CefURIEncode(CefString(value), false).ToString();
}

class JavanV8Handler : public CefV8Handler {
public:
    explicit JavanV8Handler(CefRefPtr<CefBrowser> browser) : browser_(browser) {}
    bool Execute(const CefString& name, CefRefPtr<CefV8Value> object,
                 const CefV8ValueList& arguments, CefRefPtr<CefV8Value>& retval,
                 CefString& exception) override {
        if (name == "operatorRequest" && browser_ && arguments.size() == 2 &&
            arguments[0]->IsInt() && arguments[1]->IsString()) {
            auto msg = CefProcessMessage::Create("javan_operator");
            msg->GetArgumentList()->SetInt(0, arguments[0]->GetIntValue());
            msg->GetArgumentList()->SetString(1, arguments[1]->GetStringValue());
            browser_->GetMainFrame()->SendProcessMessage(PID_BROWSER, msg);
            retval = CefV8Value::CreateBool(true);
            return true;
        }
        if (name == "getAppVersion") {
            retval = CefV8Value::CreateString(JAVAN_VERSION);
            return true;
        }
        if (name == "warmSite" && browser_ && arguments.size() == 1 && arguments[0]->IsString()) {
            auto msg = CefProcessMessage::Create("javan_warm_site");
            msg->GetArgumentList()->SetString(0, arguments[0]->GetStringValue());
            browser_->GetMainFrame()->SendProcessMessage(PID_BROWSER, msg);
            retval = CefV8Value::CreateBool(true);
            return true;
        }
        if (name == "idmSetting" && browser_) {
            auto msg = CefProcessMessage::Create("javan_idm");
            if (!arguments.empty()) {
                if (!arguments[0]->IsBool()) return false;
                msg->GetArgumentList()->SetBool(0, arguments[0]->GetBoolValue());
            }
            browser_->GetMainFrame()->SendProcessMessage(PID_BROWSER, msg);
            retval = CefV8Value::CreateBool(true);
            return true;
        }
        if (name == "clearCustomerSession" && browser_) {
            CefRefPtr<CefProcessMessage> message =
                CefProcessMessage::Create("javan_clear_customer_session");
            browser_->GetMainFrame()->SendProcessMessage(PID_BROWSER, message);
            retval = CefV8Value::CreateBool(true);
            return true;
        }
        if (name == "navigateMain" && browser_ && !arguments.empty() &&
            arguments[0] && arguments[0]->IsString()) {
            CefRefPtr<CefProcessMessage> message =
                CefProcessMessage::Create("javan_navigate_main");
            CefRefPtr<CefListValue> message_args = message->GetArgumentList();
            message_args->SetSize(1);
            message_args->SetString(0, arguments[0]->GetStringValue());
            browser_->GetMainFrame()->SendProcessMessage(PID_BROWSER, message);
            retval = CefV8Value::CreateBool(true);
            return true;
        }
        return false;
    }
private:
    CefRefPtr<CefBrowser> browser_;
    IMPLEMENT_REFCOUNTING(JavanV8Handler);
};

class ToolbarButtonHandler : public CefButtonDelegate {
public:
    explicit ToolbarButtonHandler(std::function<void(int)> callback)
        : callback_(std::move(callback)) {}
    void OnButtonPressed(CefRefPtr<CefButton> button) override {
        if (callback_ && button) callback_(button->GetID());
    }
private:
    std::function<void(int)> callback_;
    IMPLEMENT_REFCOUNTING(ToolbarButtonHandler);
};

class AddressTextfieldHandler : public CefTextfieldDelegate {
public:
    explicit AddressTextfieldHandler(std::function<void(const CefString&)> callback)
        : callback_(std::move(callback)) {}
    bool OnKeyEvent(CefRefPtr<CefTextfield> textfield, const CefKeyEvent& event) override {
        if (event.type == KEYEVENT_KEYUP && event.windows_key_code == VK_RETURN) {
            if (callback_ && textfield) callback_(textfield->GetText());
            return true;
        }
        return false;
    }
    CefSize GetPreferredSize(CefRefPtr<CefView> view) override {
        return CefSize(520, 38);
    }
private:
    std::function<void(const CefString&)> callback_;
    IMPLEMENT_REFCOUNTING(AddressTextfieldHandler);
};

class PdfSave final : public CefRunFileDialogCallback, public CefPdfPrintCallback {
public:
    explicit PdfSave(CefRefPtr<CefBrowser> browser) : browser_(browser) {}
    void OnFileDialogDismissed(const std::vector<CefString>& paths) override {
        if (paths.empty() || !browser_->IsValid()) return;
        const auto path = paths.front().ToWString();
        if (_wcsicmp(std::filesystem::path(path).extension().c_str(), L".pdf") != 0) {
            MessageBoxW(nullptr, L"پسوند فایل باید PDF باشد.", L"Javan Browser", MB_ICONWARNING);
            return;
        }
        browser_->GetHost()->PrintToPDF(path, CefPdfPrintSettings(), this);
    }
    void OnPdfPrintFinished(const CefString&, bool ok) override {
        if (!ok) MessageBoxW(nullptr, L"ذخیره فایل PDF انجام نشد.", L"Javan Browser", MB_ICONERROR);
    }
private:
    CefRefPtr<CefBrowser> browser_;
    IMPLEMENT_REFCOUNTING(PdfSave);
};

class JavanBrowserViewDelegate : public CefBrowserViewDelegate {
public:
    explicit JavanBrowserViewDelegate(bool sidebar, std::weak_ptr<TabManager> tabs = {})
        : sidebar_(sidebar), tabs_(tabs) {}
    bool OnPopupBrowserViewCreated(CefRefPtr<CefBrowserView>,
                                   CefRefPtr<CefBrowserView> popup, bool devtools) override {
        if (devtools) return false;
        if (auto tabs = tabs_.lock()) tabs->Add(popup);
        else if (auto browser = popup->GetBrowser()) browser->GetHost()->CloseBrowser(true);
        return true;
    }

    cef_runtime_style_t GetBrowserRuntimeStyle() override {
        // CEF permits only one Chrome-style view per Chrome window. The
        // long-lived operator panel owns it. Customer tabs and their real
        // popup views must have matching styles and close independently.
        return sidebar_ ? CEF_RUNTIME_STYLE_CHROME : CEF_RUNTIME_STYLE_ALLOY;
    }
    cef_chrome_toolbar_type_t GetChromeToolbarType(CefRefPtr<CefBrowserView> browser_view) override {
        return CEF_CTT_NONE;
    }
    CefSize GetPreferredSize(CefRefPtr<CefView> view) override {
        return sidebar_ ? CefSize(320, 760) : CefSize(1000, 700);
    }
    CefSize GetMinimumSize(CefRefPtr<CefView> view) override {
        return sidebar_ ? CefSize(280, 360) : CefSize(600, 400);
    }

private:
    bool sidebar_;
    std::weak_ptr<TabManager> tabs_;
    IMPLEMENT_REFCOUNTING(JavanBrowserViewDelegate);
};

class JavanWindowDelegate : public CefWindowDelegate {
public:
    JavanWindowDelegate(CefRefPtr<CefBrowserView> sidebar, CefRefPtr<JavanClient> client)
        : sidebar_browser_view_(sidebar), client_(client) {
        button_handler_ = new ToolbarButtonHandler(
            [this](int id) { HandleToolbarButton(id); });
        address_handler_ = new AddressTextfieldHandler(
            [this](const CefString& value) { Navigate(value); });

        root_panel_ = CefPanel::CreatePanel(nullptr);
        workspace_panel_ = CefPanel::CreatePanel(nullptr);
        toolbar_panel_ = CefPanel::CreatePanel(nullptr);
        back_button_ = CreateToolbarButton(1, "‹", "بازگشت");
        forward_button_ = CreateToolbarButton(2, "›", "جلو");
        reload_button_ = CreateToolbarButton(3, "⟳", "بارگذاری مجدد");
        home_button_ = CreateToolbarButton(4, "⌂", "صفحه اصلی");
        go_button_ = CreateToolbarButton(5, "برو", "رفتن به نشانی");

        address_field_ = CefTextfield::CreateTextfield(address_handler_);
        address_field_->SetID(100);
        address_field_->SetPlaceholderText("جستجو یا نشانی وب را وارد کنید");
        address_field_->SetAccessibleName("نوار نشانی Javan Browser");
        address_field_->SetFontList("Vazirmatn, Segoe UI, 16px");
        address_field_->SetBackgroundColor(0xFFF2F7FF);
        address_field_->SetTextColor(0xFF102544);
        address_field_->SetPlaceholderTextColor(0xFF485F7E);
        address_field_->SetSelectionTextColor(0xFFFFFFFF);
        address_field_->SetSelectionBackgroundColor(0xFF1357BC);
    }

    cef_runtime_style_t GetWindowRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }

    void OnWindowCreated(CefRefPtr<CefWindow> window) override {
        CefBoxLayoutSettings root_settings;
        root_settings.horizontal = 0;
        root_settings.default_flex = 1;
        root_settings.between_child_spacing = 0;
        CefRefPtr<CefBoxLayout> root_layout = root_panel_->SetToBoxLayout(root_settings);

        CefBoxLayoutSettings workspace_settings;
        workspace_settings.horizontal = 1;
        workspace_settings.default_flex = 1;
        workspace_settings.between_child_spacing = 0;
        CefRefPtr<CefBoxLayout> workspace_layout =
            workspace_panel_->SetToBoxLayout(workspace_settings);

        CefBoxLayoutSettings toolbar_settings;
        toolbar_settings.horizontal = 1;
        toolbar_settings.default_flex = 0;
        toolbar_settings.between_child_spacing = 4;
        toolbar_settings.inside_border_insets = CefInsets(3, 8, 3, 8);
        toolbar_settings.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
        CefRefPtr<CefBoxLayout> toolbar_layout = toolbar_panel_->SetToBoxLayout(toolbar_settings);

        toolbar_panel_->SetBackgroundColor(0xFFFDFEFF);
        workspace_panel_->SetBackgroundColor(0xFF0B1220);
        root_panel_->SetBackgroundColor(0xFF0B1220);
        toolbar_panel_->AddChildView(back_button_);
        toolbar_panel_->AddChildView(forward_button_);
        toolbar_panel_->AddChildView(reload_button_);
        toolbar_panel_->AddChildView(home_button_);
        toolbar_panel_->AddChildView(address_field_);
        toolbar_panel_->AddChildView(go_button_);
        toolbar_panel_->AddChildView(CreateToolbarButton(6, "چاپ", "چاپ صفحه جاری"));
        toolbar_layout->SetFlexForView(address_field_, 1);

        toolbar_panel_->AddChildView(CreateToolbarButton(7, "PDF", "ذخیره صفحه به صورت PDF"));
        window->SetAccelerator(6, 'P', false, true, false, true);
        auto bar = CefPanel::CreatePanel(nullptr);
        bar->SetBackgroundColor(0xFFE6EEFB);
        bar->SetToBoxLayout(toolbar_settings);
        bar->AddChildView(CreateToolbarButton(8, "+", "برگه جدید"));
        bar->AddChildView(CreateToolbarButton(9, "×", "بستن برگه جاری"));
        root_panel_->AddChildView(bar);
        root_layout->SetFlexForView(bar, 0);
        tabs_ = std::make_shared<TabManager>(workspace_panel_, bar, button_handler_, client_);
        tabs_->SetFactory([](CefRefPtr<JavanClient> client, std::weak_ptr<TabManager> tabs,
                             CefRefPtr<CefRequestContext> context, const std::string& url) {
            return CefBrowserView::CreateBrowserView(client, url.empty() ? GetDashboardUrl() : url,
                CefBrowserSettings(), nullptr, context, new JavanBrowserViewDelegate(false, tabs));
        });
        client_->SetTabs(tabs_);
        workspace_panel_->AddChildView(sidebar_browser_view_);

        workspace_layout->SetFlexForView(sidebar_browser_view_, 0);

        root_panel_->AddChildView(toolbar_panel_);
        root_panel_->AddChildView(workspace_panel_);
        root_layout->SetFlexForView(toolbar_panel_, 0);
        root_layout->SetFlexForView(workspace_panel_, 1);
        window->AddChildView(root_panel_);
        window->SetTitle("Javan Browser");
        client_->SetBrowserChrome(address_field_, window);
        NewTab();
        window->Show();
        window->Maximize();
        if (auto active = tabs_->Active()) active->GetHost()->SetFocus(true);
    }

    void OnWindowDestroyed(CefRefPtr<CefWindow> window) override {
        if (client_) client_->SetBrowserChrome(nullptr, nullptr);
        address_field_ = nullptr;
        tabs_.reset();
        sidebar_browser_view_ = nullptr;
        root_panel_ = nullptr;
        workspace_panel_ = nullptr;
        toolbar_panel_ = nullptr;
        client_ = nullptr;
    }

    bool CanClose(CefRefPtr<CefWindow> window) override {
        if (tabs_ && !tabs_->CanClose()) return false;
        auto sidebar = sidebar_browser_view_ ? sidebar_browser_view_->GetBrowser() : nullptr;
        return !sidebar || sidebar->GetHost()->TryCloseBrowser();
    }

    bool OnAccelerator(CefRefPtr<CefWindow>, int command_id) override {
        if (command_id != 6 || !tabs_) return false;
        HandleToolbarButton(command_id);
        return true;
    }

    CefRect GetInitialBounds(CefRefPtr<CefWindow> window) override {
        return CefRect(80, 60, 1360, 860);
    }

private:
    CefRefPtr<CefLabelButton> CreateToolbarButton(int id, const CefString& text,
                                                   const CefString& tooltip) {
        CefRefPtr<CefLabelButton> button =
            CefLabelButton::CreateLabelButton(button_handler_, text);
        button->SetID(id);
        button->SetTooltipText(tooltip);
        button->SetFontList("Vazirmatn, Segoe UI, 15px");
        button->SetAccessibleName(tooltip);
        button->SetMinimumSize(CefSize(44, 40));
        button->SetBackgroundColor(0xFFF4F8FF);
        button->SetEnabledTextColors(0xFF142D54);
        const auto path = javan::core::GetExecutableDir() / L"ui/assets/toolbar" /
                          (std::to_wstring(id) + L".png");
        std::ifstream file(path, std::ios::binary);
        const std::string png((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        auto icon = CefImage::CreateImage();
        if (!png.empty() && icon->AddPNG(2.0f, png.data(), png.size())) {
            button->SetText("");
            button->SetImage(CEF_BUTTON_STATE_NORMAL, icon);
        }
        return button;
    }

    void HandleToolbarButton(int id) {
        CEF_REQUIRE_UI_THREAD();
        if (!tabs_) return;
        if (id >= 1000) { tabs_->Select(id - 1000); return; }
        if (id == 8) { NewTab(); return; }
        if (id == 9) { tabs_->CloseActive(); return; }
        auto browser = tabs_->Active();
        if (!browser) return;
        switch (id) {
            case 1: if (browser->CanGoBack()) browser->GoBack(); break;
            case 2: if (browser->CanGoForward()) browser->GoForward(); break;
            case 3: browser->Reload(); break;
            case 4: tabs_->Navigate(GetDashboardUrl()); break;
            case 5: Navigate(address_field_->GetText()); break;
            case 6: browser->GetHost()->Print(); break;
            case 7:
                browser->GetHost()->RunFileDialog(FILE_DIALOG_SAVE, "ذخیره PDF",
                    "Javan.pdf", {".pdf"}, new PdfSave(browser));
                break;
            default: break;
        }
    }

    void Navigate(const CefString& input) {
        CEF_REQUIRE_UI_THREAD();
        if (!tabs_ || !address_field_) return;
        const std::string url = NormalizeAddress(input.ToString());
        if (url.empty()) return;
        tabs_->Navigate(url);
    }

    void NewTab() {
        tabs_->Open({}, client_->CustomerContext());
    }

    std::shared_ptr<TabManager> tabs_;
    CefRefPtr<CefBrowserView> sidebar_browser_view_;
    CefRefPtr<JavanClient> client_;
    CefRefPtr<CefPanel> root_panel_;
    CefRefPtr<CefPanel> workspace_panel_;
    CefRefPtr<CefPanel> toolbar_panel_;
    CefRefPtr<CefLabelButton> back_button_;
    CefRefPtr<CefLabelButton> forward_button_;
    CefRefPtr<CefLabelButton> reload_button_;
    CefRefPtr<CefLabelButton> home_button_;
    CefRefPtr<CefLabelButton> go_button_;
    CefRefPtr<CefTextfield> address_field_;
    CefRefPtr<ToolbarButtonHandler> button_handler_;
    CefRefPtr<AddressTextfieldHandler> address_handler_;
    IMPLEMENT_REFCOUNTING(JavanWindowDelegate);
};

}  // namespace

bool JavanApp::IsTrustedUiUrl(const std::string& url) {
    return url == GetDashboardUrl() || url == GetSidebarUrl();
}

void JavanApp::OpenNewCustomerWindow() {
    CEF_REQUIRE_UI_THREAD();
    std::filesystem::path session_dir;
    CefRefPtr<CefRequestContext> customer_context =
        SessionManager::Instance().CreateCustomerContext(session_dir);
    CefRefPtr<JavanClient> client(new JavanClient(session_dir, customer_context));
    CefBrowserSettings browser_settings;
    CefRefPtr<JavanBrowserViewDelegate> sidebar_view_delegate =
        new JavanBrowserViewDelegate(true);
    CefRefPtr<CefBrowserView> sidebar_browser_view = CefBrowserView::CreateBrowserView(
        client, GetSidebarUrl(), browser_settings, nullptr, CefRequestContext::GetGlobalContext(),
        sidebar_view_delegate);
    CefWindow::CreateTopLevelWindow(
        new JavanWindowDelegate(sidebar_browser_view, client));
}

void JavanApp::OnContextInitialized() {
    CEF_REQUIRE_UI_THREAD();
    SessionManager::Instance().CleanupStaleSessions();
    OpenNewCustomerWindow();
}

void JavanApp::OnContextCreated(CefRefPtr<CefBrowser> browser,
                                CefRefPtr<CefFrame> frame,
                                CefRefPtr<CefV8Context> context) {
    if (!frame || !frame->IsMain()) return;
    const std::string url = frame->GetURL().ToString();
    // Expose native commands only to the bundled dashboard and sidebar.
    if (!IsTrustedUiUrl(url)) return;
    CefRefPtr<CefV8Value> global = context->GetGlobal();
    CefRefPtr<CefV8Value> bridge = CefV8Value::CreateObject(nullptr, nullptr);
    CefRefPtr<CefV8Handler> handler = new JavanV8Handler(browser);
    CefRefPtr<CefV8Value> clear_fn =
        CefV8Value::CreateFunction("clearCustomerSession", handler);
    CefRefPtr<CefV8Value> navigate_fn =
        CefV8Value::CreateFunction("navigateMain", handler);
    bridge->SetValue("clearCustomerSession", clear_fn, V8_PROPERTY_ATTRIBUTE_READONLY);
    bridge->SetValue("navigateMain", navigate_fn, V8_PROPERTY_ATTRIBUTE_READONLY);
    bridge->SetValue("getAppVersion", CefV8Value::CreateFunction("getAppVersion", handler),
                     V8_PROPERTY_ATTRIBUTE_READONLY);
    if (url == GetSidebarUrl()) {
        bridge->SetValue("operatorRequest", CefV8Value::CreateFunction("operatorRequest", handler),
                         V8_PROPERTY_ATTRIBUTE_READONLY);
        bridge->SetValue("warmSite", CefV8Value::CreateFunction("warmSite", handler),
                         V8_PROPERTY_ATTRIBUTE_READONLY);
        bridge->SetValue("idmSetting", CefV8Value::CreateFunction("idmSetting", handler),
                         V8_PROPERTY_ATTRIBUTE_READONLY);
    }
    global->SetValue("javanBridge", bridge, V8_PROPERTY_ATTRIBUTE_READONLY);
}
