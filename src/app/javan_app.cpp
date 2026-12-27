#include "app/javan_app.h"
#include "browser/javan_client.h"
#include "browser/page_capture.h"
#include "browser/extension_window.h"
#include "include/cef_id_mappers.h"
#include "include/cef_command_line.h"
#include "profiles/session_manager.h"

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
#include "include/views/cef_display.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_panel_delegate.h"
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
    wchar_t buffer[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    const std::filesystem::path local_path =
        std::filesystem::path(buffer).parent_path() / L"ui" / relative_path;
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
        if (name == "clearCustomerSession" && browser_) {
            CefRefPtr<CefProcessMessage> message =
                CefProcessMessage::Create("javan_clear_customer_session");
            browser_->GetMainFrame()->SendProcessMessage(PID_BROWSER, message);
            retval = CefV8Value::CreateBool(true);
            return true;
        }
        if ((name == "navigateMain" || name == "openMessenger") && browser_ && !arguments.empty() &&
            arguments[0] && arguments[0]->IsString()) {
            CefRefPtr<CefProcessMessage> message =
                CefProcessMessage::Create(name == "openMessenger" ? "javan_open_messenger" : "javan_navigate_main");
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

class JavanBrowserViewDelegate : public CefBrowserViewDelegate {
public:
    explicit JavanBrowserViewDelegate(bool sidebar = false) : sidebar_(sidebar) {}

    // CEF permits only one Chrome-style view in a Chrome window.
    cef_runtime_style_t GetBrowserRuntimeStyle() override {
        return sidebar_ ? CEF_RUNTIME_STYLE_ALLOY : CEF_RUNTIME_STYLE_CHROME;
    }
    cef_chrome_toolbar_type_t GetChromeToolbarType(CefRefPtr<CefBrowserView> browser_view) override {
        return CEF_CTT_NONE;
    }
    CefSize GetPreferredSize(CefRefPtr<CefView> view) override {
        return sidebar_ ? CefSize(344, 760) : CefSize(1000, 700);
    }
    CefSize GetMinimumSize(CefRefPtr<CefView> view) override {
        return sidebar_ ? CefSize(280, 360) : CefSize(360, 320);
    }

private:
    bool sidebar_;
    IMPLEMENT_REFCOUNTING(JavanBrowserViewDelegate);
};

// A native, resizable phone-inspired window. The web app remains a real
// top-level Chromium document, not an iframe or a simulated login form.
class MessengerViewDelegate : public CefBrowserViewDelegate {
public:
    cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }
    cef_chrome_toolbar_type_t GetChromeToolbarType(CefRefPtr<CefBrowserView>) override {
        return CEF_CTT_NONE;
    }
    CefSize GetPreferredSize(CefRefPtr<CefView>) override { return CefSize(390, 700); }
    CefSize GetMinimumSize(CefRefPtr<CefView>) override { return CefSize(260, 260); }
private:
    IMPLEMENT_REFCOUNTING(MessengerViewDelegate);
};

class MobileFooterDelegate : public CefPanelDelegate {
public:
    CefSize GetPreferredSize(CefRefPtr<CefView>) override { return CefSize(1, 12); }
private:
    IMPLEMENT_REFCOUNTING(MobileFooterDelegate);
};

class MessengerWindowDelegate : public CefWindowDelegate {
public:
    MessengerWindowDelegate(CefRefPtr<CefBrowserView> view, std::string name)
        : view_(view), name_(std::move(name)) {}
    cef_runtime_style_t GetWindowRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }
    CefRect GetInitialBounds(CefRefPtr<CefWindow>) override {
        auto display = CefDisplay::GetPrimaryDisplay();
        if (!display) return CefRect(40, 40, 420, 650);
        const auto area = display->GetWorkArea();
        const int width = (std::min)(430, area.width);
        const int height = (std::min)(880, area.height);
        return CefRect(area.x + (area.width - width) / 2,
                       area.y + (area.height - height) / 2, width, height);
    }
    void OnWindowCreated(CefRefPtr<CefWindow> window) override {
        CefBoxLayoutSettings settings;
        settings.horizontal = 0;
        settings.default_flex = 0;
        settings.between_child_spacing = 6;
        settings.inside_border_horizontal_spacing = 8;
        settings.inside_border_vertical_spacing = 8;
        auto layout = window->SetToBoxLayout(settings);
        window->SetBackgroundColor(0xFF063D33);
        auto controls = CefPanel::CreatePanel(nullptr);
        CefBoxLayoutSettings row;
        row.horizontal = 1;
        row.default_flex = 1;
        row.between_child_spacing = 5;
        controls->SetToBoxLayout(row);
        controls->SetBackgroundColor(0xFF0A5948);
        auto handler = new ToolbarButtonHandler([this](int id) {
            if (!view_) return;
            auto browser = view_->GetBrowser();
            if (!browser) return;
            if (id == 1 && browser->CanGoBack()) browser->GoBack();
            if (id == 2) browser->Reload();
            if (id == 3 && browser->CanGoForward()) browser->GoForward();
        });
        for (int id = 1; id <= 3; ++id) {
            auto button = CefLabelButton::CreateLabelButton(
                handler, id == 1 ? "‹" : (id == 2 ? "⟳" : "›"));
            button->SetID(id);
            button->SetTooltipText(id == 1 ? "Back" : (id == 2 ? "Reload" : "Forward"));
            button->SetMinimumSize(CefSize(45, 34));
            button->SetBackgroundColor(0xFF15765F);
            controls->AddChildView(button);
        }
        auto footer = CefPanel::CreatePanel(new MobileFooterDelegate());
        footer->SetBackgroundColor(0xFF15765F);
        window->AddChildView(controls);
        window->AddChildView(view_);
        layout->SetFlexForView(view_, 1);
        window->AddChildView(footer);
        window->SetTitle(name_ + " — Javan Mobile");
        window->Show();
        view_->RequestFocus();
    }
    bool CanClose(CefRefPtr<CefWindow>) override {
        auto browser = view_ ? view_->GetBrowser() : nullptr;
        return !browser || browser->GetHost()->TryCloseBrowser();
    }
    void OnWindowDestroyed(CefRefPtr<CefWindow>) override { view_ = nullptr; }
private:
    CefRefPtr<CefBrowserView> view_;
    std::string name_;
    IMPLEMENT_REFCOUNTING(MessengerWindowDelegate);
};

int PhotoMenu(HWND owner) {
    auto menu = CreatePopupMenu();
    if (!menu) return 0;
    AppendMenuW(menu, MF_STRING, 20, L"تمام صفحهٔ وب با اسکرول\tCtrl+Shift+S");
    AppendMenuW(menu, MF_STRING, 21, L"بخش قابل مشاهدهٔ سایت");
    AppendMenuW(menu, MF_STRING, 22, L"برش دلخواه از صفحه\tCtrl+Shift+X");
    AppendMenuW(menu, MF_STRING, 23, L"تمام مانیتور");
    POINT at{};
    GetCursorPos(&at);
    const int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTALIGN |
        TPM_LAYOUTRTL, at.x, at.y, 0, owner, nullptr);
    DestroyMenu(menu);
    return choice;
}

void RunTool(HWND owner, const wchar_t* name, const wchar_t* option) {
    wchar_t buffer[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    const auto exe = std::filesystem::path(buffer).parent_path() / name;
    auto args = L"\"" + exe.wstring() + L"\" " + option + L" " +
        std::to_wstring(reinterpret_cast<UINT_PTR>(owner)) + L" " +
        std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), args.data(), nullptr, nullptr, FALSE, 0, nullptr,
                       exe.parent_path().c_str(), &startup, &process)) {
        MessageBoxW(owner, L"ابزار باز نشد. نصب برنامه را بررسی کنید.", L"Javan Browser", MB_ICONERROR);
        return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}

class JavanWindowDelegate : public CefWindowDelegate {
public:
    JavanWindowDelegate(CefRefPtr<CefBrowserView> browser_view,
                        CefRefPtr<CefBrowserView> sidebar_browser_view,
                        CefRefPtr<JavanClient> client)
        : browser_view_(browser_view),
          sidebar_browser_view_(sidebar_browser_view),
          client_(client) {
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
        address_field_->SetFontList("Vazirmatn, Segoe UI, 14px");
        address_field_->SetBackgroundColor(0xFF102D27);
        address_field_->SetTextColor(0xFFF2FFFA);
        address_field_->SetPlaceholderTextColor(0xFFAECEC4);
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
        toolbar_settings.inside_border_horizontal_spacing = 7;
        toolbar_settings.inside_border_vertical_spacing = 5;
        toolbar_settings.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
        CefRefPtr<CefBoxLayout> toolbar_layout = toolbar_panel_->SetToBoxLayout(toolbar_settings);

        toolbar_panel_->SetBackgroundColor(0xFF0A473B);
        workspace_panel_->SetBackgroundColor(0xFF081E19);
        root_panel_->SetBackgroundColor(0xFF081E19);
        toolbar_panel_->AddChildView(back_button_);
        toolbar_panel_->AddChildView(forward_button_);
        toolbar_panel_->AddChildView(reload_button_);
        toolbar_panel_->AddChildView(home_button_);
        toolbar_panel_->AddChildView(address_field_);
        toolbar_panel_->AddChildView(go_button_);
        toolbar_panel_->AddChildView(CreateToolbarButton(6, "چاپ", "پیش‌نمایش چاپ • Ctrl+P"));
        toolbar_panel_->AddChildView(CreateToolbarButton(7, "عکس", "عکس کامل، بخش نمایان، برش یا تمام مانیتور"));
        toolbar_panel_->AddChildView(CreateToolbarButton(8, "ضبط", "فیلم از مانیتور • Ctrl+Shift+R"));
        toolbar_panel_->AddChildView(CreateToolbarButton(9, "افزونه‌ها", "پنجره جدا برای بارگذاری افزونه از پوشه"));
        toolbar_panel_->AddChildView(CreateToolbarButton(10, "به‌روزرسانی", "بررسی نسخه برنامه و موتور مرورگر"));
        toolbar_panel_->AddChildView(CreateToolbarButton(11, "☰", "نمایش یا بستن پنل خدمات"));
        toolbar_layout->SetFlexForView(address_field_, 1);

        workspace_panel_->AddChildView(browser_view_);
        workspace_panel_->AddChildView(sidebar_browser_view_);
        workspace_layout->SetFlexForView(browser_view_, 1);
        workspace_layout->SetFlexForView(sidebar_browser_view_, 0);

        root_panel_->AddChildView(toolbar_panel_);
        root_panel_->AddChildView(workspace_panel_);
        root_layout->SetFlexForView(toolbar_panel_, 0);
        root_layout->SetFlexForView(workspace_panel_, 1);
        window->AddChildView(root_panel_);
        window->SetTitle("Javan Browser");
        client_->SetBrowserChrome(address_field_, window);
        window->SetAccelerator(6, 'P', false, true, false, true);
        window->SetAccelerator(20, 'S', true, true, false, true);
        window->SetAccelerator(22, 'X', true, true, false, true);
        window->SetAccelerator(8, 'R', true, true, false, true);
        window->SetAccelerator(12, 'L', false, true, false, true);
        window->SetAccelerator(3, VK_F5, false, false, false, true);
        window->Show();
        window->Maximize();
        browser_view_->RequestFocus();
        static bool checked = false;
        if (!checked && !CefCommandLine::GetGlobalCommandLine()->HasSwitch("javan-smoke")) {
            checked = true;
            RunTool(window->GetWindowHandle(), L"JavanUpdate.exe", L"auto");
        }
    }

    bool OnAccelerator(CefRefPtr<CefWindow>, int id) override {
        HandleToolbarButton(id);
        return true;
    }

    void OnWindowDestroyed(CefRefPtr<CefWindow> window) override {
        if (client_) client_->SetBrowserChrome(nullptr, nullptr);
        address_field_ = nullptr;
        browser_view_ = nullptr;
        sidebar_browser_view_ = nullptr;
        root_panel_ = nullptr;
        workspace_panel_ = nullptr;
        toolbar_panel_ = nullptr;
        client_ = nullptr;
    }

    bool CanClose(CefRefPtr<CefWindow> window) override {
        CefRefPtr<CefBrowser> main_browser =
            browser_view_ ? browser_view_->GetBrowser() : nullptr;
        CefRefPtr<CefBrowser> sidebar_browser =
            sidebar_browser_view_ ? sidebar_browser_view_->GetBrowser() : nullptr;
        const bool main_can_close =
            !main_browser || main_browser->GetHost()->TryCloseBrowser();
        const bool sidebar_can_close =
            !sidebar_browser || sidebar_browser->GetHost()->TryCloseBrowser();
        return main_can_close && sidebar_can_close;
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
        button->SetMinimumSize(CefSize(id < 5 ? 34 : 48, 38));
        button->SetEnabledTextColors(0xFFF3FFF8);
        button->SetBackgroundColor(0xFF17614F);
        return button;
    }

    void HandleToolbarButton(int id) {
        CEF_REQUIRE_UI_THREAD();
        CefRefPtr<CefBrowser> browser = browser_view_ ? browser_view_->GetBrowser() : nullptr;
        if (!browser) return;
        auto window = browser_view_->GetWindow();
        if (!window) return;
        auto native = window->GetWindowHandle();
        switch (id) {
            case 1: if (browser->CanGoBack()) browser->GoBack(); break;
            case 2: if (browser->CanGoForward()) browser->GoForward(); break;
            case 3: browser->Reload(); break;
            case 4: browser->GetMainFrame()->LoadURL(GetDashboardUrl()); break;
            case 5: Navigate(address_field_->GetText()); break;
            case 6: {
                auto host = browser->GetHost();
                const int cmd = cef_id_for_command_id_name("IDC_PRINT");
                if (cmd >= 0 && host->CanExecuteChromeCommand(cmd))
                    host->ExecuteChromeCommand(cmd, CEF_WOD_CURRENT_TAB);
                else host->Print();
                break;
            }
            case 7: {
                const int choice = PhotoMenu(native);
                if (choice && browser_view_) HandleToolbarButton(choice);
                break;
            }
            case 8: RunTool(native, L"JavanCapture.exe", L"record"); break;
            case 9: client_->OpenExtensions(); break;
            case 10: RunTool(native, L"JavanUpdate.exe", L"check"); break;
            case 11:
                sidebar_browser_view_->SetVisible(!sidebar_browser_view_->IsVisible());
                workspace_panel_->Layout();
                break;
            case 12:
                address_field_->RequestFocus();
                address_field_->SelectAll(false);
                break;
            case 20: javan::CapturePage(browser, true); break;
            case 21: javan::CapturePage(browser, false); break;
            case 22: RunTool(native, L"JavanCapture.exe", L"crop"); break;
            case 23: RunTool(native, L"JavanCapture.exe", L"screen"); break;
            default: break;
        }
    }

    void Navigate(const CefString& input) {
        CEF_REQUIRE_UI_THREAD();
        if (!browser_view_ || !address_field_) return;
        const std::string url = NormalizeAddress(input.ToString());
        if (url.empty()) return;
        CefRefPtr<CefBrowser> browser = browser_view_->GetBrowser();
        if (browser && browser->GetMainFrame()) browser->GetMainFrame()->LoadURL(url);
    }

    CefRefPtr<CefBrowserView> browser_view_;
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

CefRefPtr<CefWindow> JavanApp::OpenMessengerWindow(
    CefRefPtr<CefClient> client, CefRefPtr<CefRequestContext> context,
    const std::string& service) {
    CEF_REQUIRE_UI_THREAD();
    // Only service IDs are accepted over the native bridge.
    std::string url;
    if (service == "rubika") url = "https://web.rubika.ir/";
    else if (service == "shad") url = "https://web.shad.ir/";
    else if (service == "eitaa") url = "https://web.eitaa.com/";
    else if (service == "bale") url = "https://web.bale.ai/";
    else return nullptr;
    CefBrowserSettings settings;
    auto view = CefBrowserView::CreateBrowserView(
        client, url, settings, nullptr, context, new MessengerViewDelegate());
    if (!view) return nullptr;
    return CefWindow::CreateTopLevelWindow(new MessengerWindowDelegate(view, service));
}

void JavanApp::OpenNewCustomerWindow() {
    CEF_REQUIRE_UI_THREAD();
    std::filesystem::path session_dir;
    CefRefPtr<CefRequestContext> customer_context =
        SessionManager::Instance().CreateCustomerContext(session_dir);
    CefRefPtr<JavanClient> client(new JavanClient(session_dir, customer_context, GetSidebarUrl()));
    CefBrowserSettings browser_settings;
    CefRefPtr<JavanBrowserViewDelegate> main_view_delegate =
        new JavanBrowserViewDelegate(false);
    CefRefPtr<JavanBrowserViewDelegate> sidebar_view_delegate =
        new JavanBrowserViewDelegate(true);
    CefRefPtr<CefBrowserView> browser_view = CefBrowserView::CreateBrowserView(
        client, GetDashboardUrl(), browser_settings, nullptr, customer_context,
        main_view_delegate);
    CefRefPtr<CefBrowserView> sidebar_browser_view = CefBrowserView::CreateBrowserView(
        client, GetSidebarUrl(), browser_settings, nullptr,
        CefRequestContext::GetGlobalContext(),
        sidebar_view_delegate);
    CefWindow::CreateTopLevelWindow(
        new JavanWindowDelegate(browser_view, sidebar_browser_view, client));
}

void JavanApp::OnContextInitialized() {
    CEF_REQUIRE_UI_THREAD();
    SessionManager::Instance().CleanupStaleSessions();
    javan::PurgeOldExtensionProfiles();
    OpenNewCustomerWindow();
}

void JavanApp::OnContextCreated(CefRefPtr<CefBrowser> browser,
                                CefRefPtr<CefFrame> frame,
                                CefRefPtr<CefV8Context> context) {
    if (!frame || !frame->IsMain()) return;
    const std::string url = frame->GetURL().ToString();
    // Expose native commands only to the bundled dashboard and sidebar.
    if (url != GetDashboardUrl() && url != GetSidebarUrl()) return;
    CefRefPtr<CefV8Value> global = context->GetGlobal();
    CefRefPtr<CefV8Value> bridge = CefV8Value::CreateObject(nullptr, nullptr);
    CefRefPtr<CefV8Handler> handler = new JavanV8Handler(browser);
    CefRefPtr<CefV8Value> clear_fn =
        CefV8Value::CreateFunction("clearCustomerSession", handler);
    CefRefPtr<CefV8Value> navigate_fn =
        CefV8Value::CreateFunction("navigateMain", handler);
    bridge->SetValue("clearCustomerSession", clear_fn, V8_PROPERTY_ATTRIBUTE_READONLY);
    bridge->SetValue("navigateMain", navigate_fn, V8_PROPERTY_ATTRIBUTE_READONLY);
    bridge->SetValue("openMessenger", CefV8Value::CreateFunction("openMessenger", handler),
                     V8_PROPERTY_ATTRIBUTE_READONLY);
    global->SetValue("javanBridge", bridge, V8_PROPERTY_ATTRIBUTE_READONLY);
}
