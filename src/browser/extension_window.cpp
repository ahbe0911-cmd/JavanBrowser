#include "browser/extension_window.h"
#include "profiles/session_manager.h"
#include <windows.h>
#include <objbase.h>
#include <filesystem>
#include <string>
#include "include/cef_task.h"
#include "include/cef_request_context_handler.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_browser_view_delegate.h"
#include "include/views/cef_window_delegate.h"

namespace javan {
namespace {
constexpr wchar_t kPrefix[] = L"JavanExt-";

class RemoveProfile final : public CefTask {
public:
    explicit RemoveProfile(std::filesystem::path path) : path_(std::move(path)) {}
    void Execute() override {
        const auto attr = GetFileAttributesW(path_.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_REPARSE_POINT)) return;
        std::error_code ignored;
        std::filesystem::remove_all(path_,ignored);
    }
private:
    const std::filesystem::path path_;
    IMPLEMENT_REFCOUNTING(RemoveProfile);
};

class ProfileReady final : public CefRequestContextHandler {
public:
    explicit ProfileReady(std::function<void()> callback) : ready_(std::move(callback)) {}
    void OnRequestContextInitialized(CefRefPtr<CefRequestContext>) override {
        // Release the callback (and its retained client) after a single invocation.
        auto run = std::move(ready_);
        if (run) run();
    }
private:
    std::function<void()> ready_;
    IMPLEMENT_REFCOUNTING(ProfileReady);
};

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
CefRefPtr<CefRequestContext> NewExtensionContext(std::function<void()> ready) {
    GUID id{};
    wchar_t guid[40] = {};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, guid, 40)) return nullptr;
    auto root = SessionManager::Instance().GetSessionsRootDir().parent_path();
    const auto path = root / (std::wstring(kPrefix) + guid);
    CefRequestContextSettings cfg;
    CefString(&cfg.cache_path).FromWString(path.wstring());
    cfg.persist_session_cookies = false;
    auto context = CefRequestContext::CreateContext(cfg, new ProfileReady(std::move(ready)));
    if (!context || context->IsGlobal()) return nullptr;
    return context;
}

void PurgeOldExtensionProfiles() {
    // Snapshot only old GUIDs after acquiring the process lock, before any new
    // session can start. Do recursive filesystem work away from the UI thread.
    const auto root = SessionManager::Instance().GetSessionsRootDir().parent_path();
    std::error_code ec;
    for (std::filesystem::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        const auto path = it->path();
        const auto name = path.filename().wstring();
        if (!name.starts_with(kPrefix) || name.size() != std::size(kPrefix)-1 + 38) continue;
        GUID id{};
        if (FAILED(CLSIDFromString(name.c_str() + std::size(kPrefix)-1, &id))) continue;
        CefPostTask(TID_FILE_BACKGROUND, new RemoveProfile(path));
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
