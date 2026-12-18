#include "app/javan_app.h"
#include "browser/javan_client.h"
#include "profiles/session_manager.h"

#include <windows.h>
#include "browser/downloads.h"
#include "extensions/window.h"
#include "browser/tab_model.h"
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

std::string DownloadsUrl() {
    return GetLocalUiUrl(std::filesystem::path(L"dashboard") / L"downloads.html");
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
        if (name == "downloadCommand" && browser_ && arguments.size() == 2 &&
            arguments[0]->IsString() && arguments[1]->IsUInt()) {
            auto msg = CefProcessMessage::Create("javan_download_command");
            auto args = msg->GetArgumentList();
            args->SetSize(2);
            args->SetString(0, arguments[0]->GetStringValue());
            args->SetDouble(1, static_cast<double>(arguments[1]->GetUIntValue()));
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

class JavanBrowserViewDelegate : public CefBrowserViewDelegate {
public:
    explicit JavanBrowserViewDelegate(bool sidebar = false) : sidebar_(sidebar) {}

    cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }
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
    IMPLEMENT_REFCOUNTING(JavanBrowserViewDelegate);
};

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
        address_field_->SetBackgroundColor(0xFF111827);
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
        toolbar_settings.between_child_spacing = 7;
        toolbar_settings.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
        CefRefPtr<CefBoxLayout> toolbar_layout = toolbar_panel_->SetToBoxLayout(toolbar_settings);

        toolbar_panel_->SetBackgroundColor(0xFF172033);
        workspace_panel_->SetBackgroundColor(0xFF0B1220);
        root_panel_->SetBackgroundColor(0xFF0B1220);
        toolbar_panel_->AddChildView(back_button_);
        toolbar_panel_->AddChildView(forward_button_);
        toolbar_panel_->AddChildView(reload_button_);
        toolbar_panel_->AddChildView(home_button_);
        toolbar_panel_->AddChildView(address_field_);
        toolbar_panel_->AddChildView(go_button_);
        toolbar_panel_->AddChildView(CreateToolbarButton(14, "↓ دانلودها", "مدیریت دانلودها  Ctrl+J"));
        toolbar_panel_->AddChildView(CreateToolbarButton(6, "▾", "انتخاب برنامهٔ پیش‌فرض دانلود"));
        toolbar_panel_->AddChildView(CreateToolbarButton(13, "افزونه‌ها", "پنجرهٔ جداگانهٔ افزونه‌ها  Ctrl+Shift+E"));
        toolbar_layout->SetFlexForView(address_field_, 1);

        workspace_panel_->AddChildView(browser_view_);
        workspace_panel_->AddChildView(sidebar_browser_view_);
        workspace_layout->SetFlexForView(browser_view_, 1);
        workspace_layout->SetFlexForView(sidebar_browser_view_, 0);

        BuildStrip(window);
        tabs_.append({browser_view_, {}, {}});
        client_->open_service = [this](const std::string& url) { OpenService(url); };
        client_->title_changed = [this](CefRefPtr<CefBrowser> browser, const CefString& title) {
            UpdateTitle(browser, title);
        };
        root_panel_->AddChildView(strip_);
        root_layout->SetFlexForView(strip_, 0);
        root_panel_->AddChildView(toolbar_panel_);
        root_panel_->AddChildView(workspace_panel_);
        root_layout->SetFlexForView(toolbar_panel_, 0);
        root_layout->SetFlexForView(workspace_panel_, 1);
        window->AddChildView(root_panel_);
        window->SetTitle("Javan Browser");
        client_->SetBrowserChrome(address_field_, window);
        ShowTab(0);
        window->Show();
        window->Maximize();
        browser_view_->RequestFocus();
    }

    void OnWindowDestroyed(CefRefPtr<CefWindow> window) override {
        if (client_) client_->SetBrowserChrome(nullptr, nullptr);
        tabs_.clear();
        strip_ = nullptr;
        address_field_ = nullptr;
        browser_view_ = nullptr;
        sidebar_browser_view_ = nullptr;
        root_panel_ = nullptr;
        workspace_panel_ = nullptr;
        toolbar_panel_ = nullptr;
        client_ = nullptr;
    }

    bool CanClose(CefRefPtr<CefWindow> window) override {
        // Ask each content view before closing the persistent sidebar.
        std::vector<CefRefPtr<CefBrowser>> closing;
        for (size_t i = 0; i < tabs_.count(); ++i) {
            auto browser = tabs_[i].view->GetBrowser();
            if (browser) closing.push_back(browser);
        }
        bool ready = true;
        for (const auto& browser : closing)
            if (browser->IsValid() && !browser->GetHost()->TryCloseBrowser()) ready = false;
        if (!ready) return false;
        auto sidebar = sidebar_browser_view_ ? sidebar_browser_view_->GetBrowser() : nullptr;
        return !sidebar || sidebar->GetHost()->TryCloseBrowser();
    }

    bool OnAccelerator(CefRefPtr<CefWindow>, int command_id) override {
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
        button->SetMinimumSize(CefSize(42, 38));
        button->SetBackgroundColor(0xFF26334D);
        return button;
    }

    struct Tab {
        CefRefPtr<CefBrowserView> view;
        CefString title;
        std::string shortcut;
    };

    void BuildStrip(CefRefPtr<CefWindow> window) {
        strip_ = CefPanel::CreatePanel(nullptr);
        CefBoxLayoutSettings settings;
        settings.horizontal = 1;
        settings.between_child_spacing = 4;
        auto layout = strip_->SetToBoxLayout(settings);
        strip_->SetBackgroundColor(0xFF0B1426);
        strip_->AddChildView(CreateToolbarButton(9, "‹", "تب قبلی  Ctrl+Shift+Tab"));
        for (int i = 0; i < 5; ++i) {
            labels_[i] = CreateToolbarButton(20 + i, "تب جدید", "تب جدید");
            closes_[i] = CreateToolbarButton(30 + i, "×", "بستن تب");
            closes_[i]->SetMinimumSize(CefSize(28, 34));
            strip_->AddChildView(labels_[i]);
            layout->SetFlexForView(labels_[i], 1);
            strip_->AddChildView(closes_[i]);
        }
        strip_->AddChildView(CreateToolbarButton(10, "›", "تب بعدی  Ctrl+Tab"));
        strip_->AddChildView(CreateToolbarButton(7, "＋", "تب جدید  Ctrl+T"));
        window->SetAccelerator(7, 'T', false, true, false, true);
        window->SetAccelerator(8, 'W', false, true, false, true);
        window->SetAccelerator(9, VK_TAB, true, true, false, true);
        window->SetAccelerator(10, VK_TAB, false, true, false, true);
        window->SetAccelerator(14, 'J', false, true, false, true);
        window->SetAccelerator(13, 'E', true, true, false, true);
        window->SetAccelerator(12, VK_DELETE, true, true, false, true);
        window->SetAccelerator(11, 'L', false, true, false, true);
        for (int i = 0; i < 9; ++i)
            window->SetAccelerator(40 + i, '1' + i, false, true, false, true);
    }

    void RefreshStrip() {
        for (size_t slot = 0; slot < tabs_.slots; ++slot) {
            const size_t pos = tabs_.first() + slot;
            auto label = labels_[slot];
            auto close = closes_[slot];
            label->SetVisible(pos < tabs_.count());
            close->SetVisible(pos < tabs_.count());
            if (pos >= tabs_.count()) continue;
            const auto& tab = tabs_[pos];
            std::wstring title = tab.title.empty() ? L"تب جدید" : tab.title.ToWString();
            label->SetTooltipText(title);
            close->SetTooltipText(L"بستن " + title);
            if (title.size() > 18) {
                title.resize(17);
                if (title.back() >= 0xD800 && title.back() <= 0xDBFF) title.pop_back();
                title += L"…";
            }
            label->SetText(std::to_wstring(pos + 1) + L"  " + title);
            const auto color = pos == tabs_.active() ? 0xFF245980 : 0xFF182740;
            label->SetBackgroundColor(color);
            close->SetBackgroundColor(color);
        }
        strip_->Layout();
    }

    void ShowTab(size_t index) {
        if (!tabs_.select(index)) return;
        auto& tab = tabs_[index];
        browser_view_ = tab.view;
        for (size_t i = 0; i < tabs_.count(); ++i)
            tabs_[i].view->SetVisible(i == index);
        client_->Activate(browser_view_->GetBrowser(), tab.title);
        RefreshStrip();
        root_panel_->Layout();
        workspace_panel_->Layout();
        browser_view_->RequestFocus();
    }

    void AddTab(const std::string& url) {
        if (!browser_view_ || !browser_view_->GetBrowser()) return;
        auto context = browser_view_->GetBrowser()->GetHost()->GetRequestContext();
        CefBrowserSettings settings;
        auto view = CefBrowserView::CreateBrowserView(client_, url, settings, nullptr,
            context, new JavanBrowserViewDelegate(false));
        if (!view) return;
        tabs_.append({view, {}, url});
        workspace_panel_->AddChildViewAt(view, static_cast<int>(tabs_.count() - 1));
        ShowTab(tabs_.active());
    }

    void ShowDownloads() {
        for (size_t i = 0; i < tabs_.count(); ++i) {
            auto current = tabs_[i].view->GetBrowser();
            if (current && JavanApp::IsDownloads(current->GetMainFrame())) {
                ShowTab(i);
                return;
            }
        }
        AddTab(DownloadsUrl());
    }

    void OpenService(const std::string& url) {
        // A shortcut remains associated only while the tab is on its origin.
        for (size_t i = 0; i < tabs_.count(); ++i) {
            if (tabs_[i].shortcut != url) continue;
            auto browser = tabs_[i].view->GetBrowser();
            if (!browser || !browser->GetMainFrame()) continue;
            const auto current = browser->GetMainFrame()->GetURL().ToString();
            if (current == url || (IsMessenger(url) && current.rfind(url, 0) == 0)) {
                ShowTab(i);
                return;
            }
        }
        auto browser = browser_view_->GetBrowser();
        if (browser && JavanApp::IsDashboard(browser->GetMainFrame())) {
            tabs_[tabs_.active()].shortcut = url;
            browser->GetMainFrame()->LoadURL(url);
            browser_view_->RequestFocus();
        } else {
            AddTab(url);
        }
    }

    static bool IsMessenger(const std::string& url) {
        return url == "https://web.rubika.ir/" || url == "https://web.shad.ir/" ||
               url == "https://web.eitaa.com/";
    }

    void CloseTab(size_t index) {
        if (index >= tabs_.count()) return;
        auto view = tabs_[index].view;
        auto browser = view->GetBrowser();
        if (!browser) return;
        if (tabs_.count() == 1) {
            auto window = root_panel_->GetWindow();
            if (window) window->Close();
            return;
        }
        if (client_->transfers.HasActive(browser->GetIdentifier())) {
            MessageBoxW(browser->GetHost()->GetWindowHandle(),
                L"در این تب دانلود فعال دارید. برای ادامهٔ دانلود، تب را باز بگذارید. برای لغو، به دانلودها بروید.",
                L"دانلود فعال • Ctrl+J", MB_OK | MB_ICONINFORMATION | MB_RTLREADING);
            return;
        }
        if (!JavanApp::IsDashboard(browser->GetMainFrame()) &&
            !JavanApp::IsDownloads(browser->GetMainFrame()) &&
            MessageBoxW(browser->GetHost()->GetWindowHandle(),
                L"تب بسته شود؟ تغییرات ذخیره‌نشده ممکن است از دست برود.",
                L"Javan Browser", MB_YESNO | MB_DEFBUTTON2 | MB_RTLREADING) != IDYES)
            return;
        if (!client_ || index >= tabs_.count() || tabs_[index].view.get() != view.get()) return;
        // Detach first so closing a tab cannot request closing the entire window.
        tabs_.erase(index);
        workspace_panel_->RemoveChildView(view);
        ShowTab(tabs_.active());
        if (browser->IsValid()) browser->GetHost()->CloseBrowser(true);
    }

    void UpdateTitle(CefRefPtr<CefBrowser> browser, const CefString& title) {
        for (size_t i = 0; i < tabs_.count(); ++i) {
            auto candidate = tabs_[i].view->GetBrowser();
            if (!candidate || !candidate->IsSame(browser)) continue;
            tabs_[i].title = JavanApp::IsDashboard(browser->GetMainFrame()) ?
                CefString("تب جدید") : title;
            RefreshStrip();
            return;
        }
    }

    TabModel<Tab> tabs_;
    CefRefPtr<CefPanel> strip_;
    CefRefPtr<CefLabelButton> labels_[5];
    CefRefPtr<CefLabelButton> closes_[5];

    void HandleToolbarButton(int id) {
        CEF_REQUIRE_UI_THREAD();
        CefRefPtr<CefBrowser> browser = browser_view_ ? browser_view_->GetBrowser() : nullptr;
        if (!browser) return;
        if (id >= 20 && id < 25) { ShowTab(tabs_.first() + id - 20); return; }
        if (id >= 30 && id < 35) { CloseTab(tabs_.first() + id - 30); return; }
        if (id >= 40 && id <= 48) {
            ShowTab(id == 48 ? tabs_.count() - 1 : static_cast<size_t>(id - 40));
            return;
        }
        switch (id) {
            case 7: AddTab(GetDashboardUrl()); break;
            case 8: CloseTab(tabs_.active()); break;
            case 9:
            case 10: tabs_.cycle(id == 9); ShowTab(tabs_.active()); break;
            case 14: ShowDownloads(); break;
            case 13: client_->OpenExtensions(); break;
            case 12: client_->EndSession(); break;
            case 11: address_field_->RequestFocus(); address_field_->SelectAll(false); break;
            case 1: if (browser->CanGoBack()) browser->GoBack(); break;
            case 2: if (browser->CanGoForward()) browser->GoForward(); break;
            case 3: browser->Reload(); break;
            case 4: browser->GetMainFrame()->LoadURL(GetDashboardUrl()); break;
            case 6: downloads::Select(browser->GetHost()->GetWindowHandle()); break;
            case 5: Navigate(address_field_->GetText()); break;
            default: break;
        }
    }

    void Navigate(const CefString& input) {
        CEF_REQUIRE_UI_THREAD();
        if (!browser_view_ || !address_field_) return;
        const std::string url = NormalizeAddress(input.ToString());
        if (url.empty()) return;
        if (url == "chrome://downloads" || url == "chrome://downloads/") {
            ShowDownloads();
            return;
        }
        if (url == "chrome://extensions" || url == "chrome://extensions/") {
            client_->OpenExtensions();
            return;
        }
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

void JavanApp::OpenNewCustomerWindow() {
    CEF_REQUIRE_UI_THREAD();
    auto customer_context = SessionManager::CreateCustomerContext();
    if (!customer_context || customer_context->IsGlobal() || !customer_context->GetCachePath().empty()) {
        MessageBoxW(nullptr, L"ایجاد نشست خصوصی ممکن نشد. مرورگر بسته می‌شود.",
                    L"Javan Browser", MB_ICONERROR);
        CefQuitMessageLoop();
        return;
    }
    CefRefPtr<JavanClient> client(new JavanClient());
    CefBrowserSettings browser_settings;
    CefRefPtr<JavanBrowserViewDelegate> main_view_delegate =
        new JavanBrowserViewDelegate(false);
    CefRefPtr<JavanBrowserViewDelegate> sidebar_view_delegate =
        new JavanBrowserViewDelegate(true);
    CefRefPtr<CefBrowserView> browser_view = CefBrowserView::CreateBrowserView(
        client, GetDashboardUrl(), browser_settings, nullptr, customer_context,
        main_view_delegate);
    CefRefPtr<CefBrowserView> sidebar_browser_view = CefBrowserView::CreateBrowserView(
        client, GetSidebarUrl(), browser_settings, nullptr, customer_context,
        sidebar_view_delegate);
    CefWindow::CreateTopLevelWindow(
        new JavanWindowDelegate(browser_view, sidebar_browser_view, client));
}

void JavanApp::OnContextInitialized() {
    CEF_REQUIRE_UI_THREAD();
    if (extension_window) {
        extension_space::OpenWindow();
        return;
    }
    SessionManager::CleanupStaleSessions();
    OpenNewCustomerWindow();
}

bool JavanApp::IsDownloads(CefRefPtr<CefFrame> frame) {
    return frame && frame->IsMain() && frame->GetURL().ToString() == DownloadsUrl();
}

bool JavanApp::OnProcessMessageReceived(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                                        CefProcessId source, CefRefPtr<CefProcessMessage> message) {
    if (source != PID_BROWSER || message->GetName() != "javan_download_rows" ||
        !IsDownloads(frame)) return false;
    auto context = frame->GetV8Context();
    if (context && context->IsValid() && context->Enter()) {
        auto fn = context->GetGlobal()->GetValue("renderDownloads");
        if (fn && fn->IsFunction()) {
            CefV8ValueList args;
            args.push_back(CefV8Value::CreateString(message->GetArgumentList()->GetString(0)));
            fn->ExecuteFunction(nullptr, args);
        }
        context->Exit();
    }
    return true;
}

bool JavanApp::IsDashboard(CefRefPtr<CefFrame> frame) {
    if (!frame || !frame->IsMain()) return false;
    const std::string url = frame->GetURL().ToString();
    return url == GetDashboardUrl() || url == GetSidebarUrl();
}

void JavanApp::OnContextCreated(CefRefPtr<CefBrowser> browser,
                                CefRefPtr<CefFrame> frame,
                                CefRefPtr<CefV8Context> context) {
    if (IsDownloads(frame)) {
        context->GetGlobal()->SetValue("downloadCommand",
            CefV8Value::CreateFunction("downloadCommand", new JavanV8Handler(browser)),
            V8_PROPERTY_ATTRIBUTE_READONLY);
        return;
    }
    if (!IsDashboard(frame)) return;
    CefRefPtr<CefV8Value> global = context->GetGlobal();
    CefRefPtr<CefV8Value> bridge = CefV8Value::CreateObject(nullptr, nullptr);
    CefRefPtr<CefV8Handler> handler = new JavanV8Handler(browser);
    CefRefPtr<CefV8Value> clear_fn =
        CefV8Value::CreateFunction("clearCustomerSession", handler);
    CefRefPtr<CefV8Value> navigate_fn =
        CefV8Value::CreateFunction("navigateMain", handler);
    bridge->SetValue("clearCustomerSession", clear_fn, V8_PROPERTY_ATTRIBUTE_READONLY);
    bridge->SetValue("navigateMain", navigate_fn, V8_PROPERTY_ATTRIBUTE_READONLY);
    global->SetValue("javanBridge", bridge, V8_PROPERTY_ATTRIBUTE_READONLY);
}
