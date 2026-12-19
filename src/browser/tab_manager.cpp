#include "browser/javan_client.h"
#include "browser/tab_manager.h"
#include <algorithm>
#include "include/cef_task.h"

namespace {
class RemoveTabTask final : public CefTask {
public:
    RemoveTabTask(std::weak_ptr<TabManager> tabs, int id) : tabs_(tabs), id_(id) {}
    void Execute() override {
        if (auto tabs = tabs_.lock()) tabs->Closed(id_);
    }
private:
    std::weak_ptr<TabManager> tabs_;
    int id_;
    IMPLEMENT_REFCOUNTING(RemoveTabTask);
};
}

TabManager::TabManager(CefRefPtr<CefPanel> workspace, CefRefPtr<CefPanel> bar,
                       CefRefPtr<CefButtonDelegate> buttons, CefRefPtr<JavanClient> client)
    : workspace_(workspace), bar_(bar), buttons_(buttons), client_(client) {}

void TabManager::Add(CefRefPtr<CefBrowserView> view) {
    if (!view) return;
    workspace_->AddChildViewAt(view, 0);
    auto browser = view->GetBrowser();
    if (!browser) {
        workspace_->RemoveChildView(view);
        return;
    }
    const int id = browser->GetIdentifier();
    auto button = CefLabelButton::CreateLabelButton(buttons_, "برگه جدید");
    button->SetID(1000 + id);
    button->SetMinimumSize(CefSize(48, 32));
    button->SetFontList("Vazirmatn, Segoe UI, 14px");
    bar_->AddChildView(button);
    tabs_.push_back({id, view, button});
    Select(id);
}

CefRefPtr<CefBrowser> TabManager::Active() const {
    for (const auto& tab : tabs_)
        if (tab.browser_id == active_) return tab.view->GetBrowser();
    return nullptr;
}

void TabManager::Select(int id) {
    auto it = std::find_if(tabs_.begin(), tabs_.end(),
                           [id](const Tab& t) { return t.browser_id == id; });
    if (it == tabs_.end()) return;
    active_ = id;
    for (const auto& tab : tabs_) {
        const bool current = tab.browser_id == id;
        tab.view->SetVisible(current);
        tab.button->SetBackgroundColor(current ? 0xFFCAEAFF : 0xFFE6EEFB);
        tab.button->SetEnabledTextColors(current ? 0xFF0046A4 : 0xFF334868);
        tab.button->SetFontList(current ? "Vazirmatn, Segoe UI, Bold 14px" :
                                         "Vazirmatn, Segoe UI, 14px");
    }
    workspace_->Layout();
    bar_->Layout();
    client_->SetActiveBrowser(Active());
    it->view->RequestFocus();
}

void TabManager::Title(int browser_id, const CefString& title) {
    for (const auto& tab : tabs_) {
        if (tab.browser_id != browser_id || title.empty()) continue;
        tab.button->SetTooltipText(title);
        auto label = title.ToWString();
        if (label.size() > 18) {
            label.resize(IS_HIGH_SURROGATE(label[17]) ? 17 : 18);
            label += L"…";
        }
        tab.button->SetText(label);
        bar_->Layout();
    }
}

void TabManager::CloseActive() {
    if (auto browser = Active()) browser->GetHost()->CloseBrowser(false);
}

bool TabManager::CloseSingleTab(int browser_id) {
    // Alloy's default DoClose closes the entire host window. Drop the
    // individual view after the current CEF CloseContents callback returns.
    if (closing_window_ || tabs_.size() < 2) return false;
    for (const auto& tab : tabs_) {
        if (tab.browser_id == browser_id)
            return CefPostTask(TID_UI, new RemoveTabTask(weak_from_this(), browser_id));
    }
    return false;
}

void TabManager::Closed(int browser_id) {
    if (closing_window_) return;
    for (auto it = tabs_.begin(); it != tabs_.end(); ++it) {
        if (it->browser_id != browser_id) continue;
        auto tab = *it;
        tabs_.erase(it);
        bar_->RemoveChildView(tab.button);
        if (tab.view->GetParentView()) workspace_->RemoveChildView(tab.view);
        if (tabs_.empty()) {
            active_ = -1;
            client_->SetActiveBrowser(nullptr);
            if (auto window = workspace_->GetWindow()) window->Close();
        } else if (active_ == browser_id) {
            Select(tabs_.back().browser_id);
        }
        return;
    }
}

bool TabManager::CanClose() {
    closing_window_ = true;
    auto snapshot = tabs_;
    for (const auto& tab : snapshot) {
        auto browser = tab.view->GetBrowser();
        if (browser && !browser->GetHost()->TryCloseBrowser()) return false;
    }
    return true;
}

bool TabManager::Open(const std::string& url, CefRefPtr<CefRequestContext> context) {
    if (closing_window_ || !factory_ || !context) return false;
    auto before = tabs_.size();
    Add(factory_(client_, weak_from_this(), context, url));
    return tabs_.size() > before;
}

void TabManager::Navigate(const std::string& url) {
    auto target = client_->ContextFor(url);
    if (!target || closing_window_) return;
    const bool messenger = !target->IsSame(client_->CustomerContext());
    if (messenger) {
        for (const auto& tab : tabs_) {
            auto existing = tab.view->GetBrowser();
            if (existing && existing->GetHost()->GetRequestContext()->IsSame(target)) {
                Select(tab.browser_id);
                if (url.find('/', 8) + 1 != url.size() && existing->GetMainFrame())
                    existing->GetMainFrame()->LoadURL(url);
                return;
            }
        }
    }
    auto active = Active();
    if (!messenger && active && active->GetHost()->GetRequestContext()->IsSame(target) &&
        active->GetMainFrame()) {
        active->GetHost()->SetFocus(true);
        active->GetMainFrame()->LoadURL(url);
    } else {
        Open(url, target);
    }
}

void TabManager::CloseContext(CefRefPtr<CefRequestContext> context) {
    std::vector<int> ids;
    for (const auto& tab : tabs_) {
        auto browser = tab.view->GetBrowser();
        if (browser && browser->GetHost()->GetRequestContext()->IsSame(context)) {
            browser->StopLoad();
            ids.push_back(tab.browser_id);
        }
    }
    for (int id : ids) Closed(id);
    bar_->Layout();
}
