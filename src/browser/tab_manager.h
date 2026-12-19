#pragma once
#include <vector>
#include <functional>
#include <utility>
#include "include/views/cef_browser_view.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_textfield.h"

#include "browser/javan_client.h"

// Owned by one window. All operations run on the CEF UI thread.
class TabManager : public std::enable_shared_from_this<TabManager> {
public:
    TabManager(CefRefPtr<CefPanel> workspace, CefRefPtr<CefPanel> bar,
               CefRefPtr<CefButtonDelegate> buttons, CefRefPtr<JavanClient> client);
    using Factory = std::function<CefRefPtr<CefBrowserView>(CefRefPtr<JavanClient>,
        std::weak_ptr<TabManager>, CefRefPtr<CefRequestContext>, const std::string&)>;
    void SetFactory(Factory factory) { factory_ = std::move(factory); }
    bool Open(const std::string& url, CefRefPtr<CefRequestContext> context);
    void Navigate(const std::string& url);
    void CloseContext(CefRefPtr<CefRequestContext> context);
    void Add(CefRefPtr<CefBrowserView> view);
    void Select(int id);
    void CloseActive();
    bool CloseSingleTab(int browser_id);
    void Closed(int browser_id);
    void Title(int browser_id, const CefString& title);
    bool CanClose();
    CefRefPtr<CefBrowser> Active() const;
private:
    struct Tab {
        int browser_id;
        CefRefPtr<CefBrowserView> view;
        CefRefPtr<CefLabelButton> button;
    };
    CefRefPtr<CefPanel> workspace_, bar_;
    CefRefPtr<CefButtonDelegate> buttons_;
    CefRefPtr<JavanClient> client_;
    std::vector<Tab> tabs_;
    Factory factory_;
    int active_ = -1;
    bool closing_window_ = false;
};
