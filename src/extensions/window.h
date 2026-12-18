#pragma once
#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include "include/views/cef_browser_view.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"
#include "browser/javan_client.h"

namespace extension_space {
inline constexpr char manager[] = "chrome://extensions/";

class ViewDelegate final : public CefBrowserViewDelegate {
public:
    cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }
    cef_chrome_toolbar_type_t GetChromeToolbarType(CefRefPtr<CefBrowserView>) override {
        return CEF_CTT_NORMAL;
    }
private:
    IMPLEMENT_REFCOUNTING(ViewDelegate);
};

// This window lives only in the separate sandboxed browser process.
class Window final : public CefWindowDelegate, public CefButtonDelegate {
public:
    Window(CefRefPtr<CefBrowserView> view, CefRefPtr<JavanClient> client)
        : view_(view), client_(client) {}
    cef_runtime_style_t GetWindowRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }
    CefRect GetInitialBounds(CefRefPtr<CefWindow>) override { return CefRect(80, 60, 1120, 760); }
    void OnWindowCreated(CefRefPtr<CefWindow> window) override {
        client_->title_changed = [this](CefRefPtr<CefBrowser> browser, const CefString& title) {
            auto current = view_ ? view_->GetBrowser() : nullptr;
            if (!current || !current->IsSame(browser) || !view_->GetWindow()) return;
            const bool managing = browser->GetMainFrame() && browser->GetMainFrame()->GetURL() == manager;
            const std::string prefix_text = managing ? "Javan Extensions | " : "Javan Browser | ";
            view_->GetWindow()->SetTitle(prefix_text + title.ToString() + " • پروفایل موقت");
        };
        CefBoxLayoutSettings column;
        column.horizontal = 0;
        auto layout = window->SetToBoxLayout(column);
        auto bar = CefPanel::CreatePanel(nullptr);
        CefBoxLayoutSettings row;
        row.horizontal = 1;
        row.between_child_spacing = 6;
        bar->SetToBoxLayout(row);
        bar->SetBackgroundColor(0xFF10213B);
        const char* labels[] = {"مدیریت افزونه‌ها", "فروشگاه Chrome", "پوشهٔ نمونه", "راهنمای نصب"};
        for (int i = 0; i < 4; ++i) {
            auto button = CefLabelButton::CreateLabelButton(this, labels[i]);
            button->SetID(100 + i);
            button->SetMinimumSize(CefSize(150, 38));
            button->SetFontList("Vazirmatn, Segoe UI, 14px");
            button->SetBackgroundColor(i == 0 ? 0xFF166563 : 0xFF243B59);
            bar->AddChildView(button);
        }
        window->AddChildView(bar);
        window->AddChildView(view_);
        layout->SetFlexForView(view_, 1);
        if (auto toolbar = view_->GetChromeToolbar()) window->AddChildViewAt(toolbar, 1);
        window->SetTitle("Javan Browser | افزونه‌ها • پروفایل موقت");
        window->SetAccelerator(100, 'E', true, true, false, true);
        window->Show();
        view_->RequestFocus();
    }
    void OnButtonPressed(CefRefPtr<CefButton> button) override { Navigate(button->GetID()); }
    bool OnAccelerator(CefRefPtr<CefWindow>, int id) override {
        Navigate(id);
        return true;
    }
    bool CanClose(CefRefPtr<CefWindow>) override {
        auto browser = view_ ? view_->GetBrowser() : nullptr;
        return !browser || browser->GetHost()->TryCloseBrowser();
    }
    void OnWindowDestroyed(CefRefPtr<CefWindow>) override {
        client_->title_changed = {};
        view_ = nullptr;
        client_ = nullptr;
    }

private:
    void Navigate(int id) {
        auto browser = view_ ? view_->GetBrowser() : nullptr;
        if (!browser || !browser->GetMainFrame()) return;
        auto owner = browser->GetHost()->GetWindowHandle();
        if (id == 100) browser->GetMainFrame()->LoadURL(manager);
        if (id == 101) browser->GetMainFrame()->LoadURL("https://chromewebstore.google.com/");
        if (id == 102) {
            wchar_t path[MAX_PATH]{};
            GetModuleFileNameW(nullptr, path, MAX_PATH);
            const auto dir = std::filesystem::path(path).parent_path() / L"ui" / L"extensions";
            ShellExecuteW(owner, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
        if (id == 103) {
            MessageBoxW(owner,
                L"۱. در مدیریت افزونه‌ها Developer mode را روشن کنید.\n"
                L"۲. Load unpacked را بزنید و پوشهٔ دارای manifest.json را انتخاب کنید.\n"
                L"۳. برای آزمایش، مسیر «پوشهٔ نمونه» را باز کنید و JavanTools را انتخاب کنید.\n"
                L"۴. از منوی افزونه‌ها Javan Tools را باز کنید. برای حذف از Remove استفاده کنید.\n\n"
                L"این پنجره موقت است. نصب مستقیم فروشگاه به پشتیبانی موتور بستگی دارد.",
                L"راهنمای افزونه‌ها", MB_OK | MB_RTLREADING);
        }
    }
    CefRefPtr<CefBrowserView> view_;
    CefRefPtr<JavanClient> client_;
    IMPLEMENT_REFCOUNTING(Window);
};

inline void OpenWindow() {
    auto context = CefRequestContext::GetGlobalContext();
    if (!context || context->GetCachePath().empty()) {
        CefQuitMessageLoop();
        return;
    }
    CefBrowserSettings settings;
    CefRefPtr<JavanClient> client = new JavanClient();
    auto view = CefBrowserView::CreateBrowserView(client, manager, settings,
                                                  nullptr, context, new ViewDelegate());
    if (!view) {
        CefQuitMessageLoop();
        return;
    }
    CefWindow::CreateTopLevelWindow(new Window(view, client));
}
}
