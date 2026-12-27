#include "browser/extension_window.h"
#include "profiles/session_manager.h"
#include <windows.h>
#include <objbase.h>
#include <filesystem>
#include <string>
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_browser_view_delegate.h"
#include "include/views/cef_window_delegate.h"

namespace javan {
namespace {
constexpr wchar_t kPrefix[] = L"JavanExt-";

class ChromeView final : public CefBrowserViewDelegate {
public:
    cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }
    cef_chrome_toolbar_type_t GetChromeToolbarType(CefRefPtr<CefBrowserView>) override {
        return CEF_CTT_NORMAL;
    }
private:
    IMPLEMENT_REFCOUNTING(ChromeView);
};

class ExtensionWindow final : public CefWindowDelegate {
public:
    explicit ExtensionWindow(CefRefPtr<CefBrowserView> view) : view_(view) {}
    cef_runtime_style_t GetWindowRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }
    CefRect GetInitialBounds(CefRefPtr<CefWindow>) override { return CefRect(50, 50, 1100, 780); }
    void OnWindowCreated(CefRefPtr<CefWindow> window) override {
        CefBoxLayoutSettings column;
        column.horizontal = 0;
        column.default_flex = 0;
        auto layout = window->SetToBoxLayout(column);
        window->SetTitle("Javan Browser  |  پنجره افزونه‌های این نشست");
        window->AddChildView(view_);
        layout->SetFlexForView(view_, 1);
        // GetChromeToolbar is available only after the view is attached.
        if (auto toolbar = view_->GetChromeToolbar()) window->AddChildViewAt(toolbar, 0);
        window->Layout();
        window->Show();
        view_->RequestFocus();
    }
    bool CanClose(CefRefPtr<CefWindow>) override {
        auto b = view_ ? view_->GetBrowser() : nullptr;
        return !b || b->GetHost()->TryCloseBrowser();
    }
    void OnWindowDestroyed(CefRefPtr<CefWindow>) override { view_ = nullptr; }
private:
    CefRefPtr<CefBrowserView> view_;
    IMPLEMENT_REFCOUNTING(ExtensionWindow);
};
}  // namespace

// Regular Chromium profile is required for chrome://extensions. Never reuse
// the office context, the private customer context, or a previous customer's directory.
CefRefPtr<CefRequestContext> NewExtensionContext() {
    GUID id{};
    wchar_t guid[40] = {};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, guid, 40)) return nullptr;
    auto root = SessionManager::Instance().GetSessionsRootDir().parent_path();
    const auto path = root / (std::wstring(kPrefix) + guid);
    CefRequestContextSettings cfg;
    CefString(&cfg.cache_path).FromWString(path.wstring());
    cfg.persist_session_cookies = false;
    auto context = CefRequestContext::CreateContext(cfg, nullptr);
    if (!context || context->IsGlobal()) return nullptr;
    return context;
}

void PurgeOldExtensionProfiles() {
    // Only on startup (after CEF's process lock) or after the last browser shuts down.
    const auto root = SessionManager::Instance().GetSessionsRootDir().parent_path();
    std::error_code ec;
    for (std::filesystem::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        const auto path = it->path();
        const auto name = path.filename().wstring();
        if (!name.starts_with(kPrefix) || name.size() != std::size(kPrefix)-1 + 38) continue;
        GUID id{};
        if (FAILED(CLSIDFromString(name.c_str() + std::size(kPrefix)-1, &id))) continue;
        DWORD attr = GetFileAttributesW(path.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
}

CefRefPtr<CefWindow> ShowExtensions(CefRefPtr<CefClient> client, CefRefPtr<CefRequestContext> context) {
    if (!context || context->IsGlobal()) return nullptr;
    CefBrowserSettings settings;
    auto view = CefBrowserView::CreateBrowserView(client, "chrome://extensions/", settings,
                                                  nullptr, context, new ChromeView());
    if (!view) return nullptr;
    return CefWindow::CreateTopLevelWindow(new ExtensionWindow(view));
}
}  // namespace javan
