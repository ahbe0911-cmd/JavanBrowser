#pragma once

#include <filesystem>
#include <list>
#include <map>
#include <memory>
class TabManager;
#include <windows.h>
#include "browser/download_manager.h"
#include "include/cef_client.h"
#include "include/cef_request_handler.h"
#include "include/cef_display_handler.h"
#include "include/cef_download_handler.h"
#include "include/cef_life_span_handler.h"
#include "include/views/cef_textfield.h"
#include "include/views/cef_window.h"

class JavanClient : public CefClient,
                    public CefLifeSpanHandler,
                    public CefDisplayHandler,
                    public CefRequestHandler,
                    public CefDownloadHandler {
public:
    explicit JavanClient(std::filesystem::path session_dir, CefRefPtr<CefRequestContext> customer_context);

    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }

    CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
    bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                        CefRefPtr<CefRequest> request, bool, bool) override;
    CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }

    bool OnBeforeDownload(CefRefPtr<CefBrowser> browser,
                          CefRefPtr<CefDownloadItem> download_item,
                          const CefString& suggested_name,
                          CefRefPtr<CefBeforeDownloadCallback> callback) override {
        // Let the user explicitly select a destination; never silently save
        // customer downloads into a temporary session directory.
        if (!callback) return false;
        if (download_item && javan::downloads::TryExternalDownload(download_item->GetURL().ToWString())) {
            // Returning true without continuing cancels the internal transfer.
            return true;
        }
        callback->Continue(CefString(), true);
        return true;
    }

    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                  CefRefPtr<CefFrame> frame,
                                  CefProcessId source_process,
                                  CefRefPtr<CefProcessMessage> message) override;
    void SetActiveBrowser(CefRefPtr<CefBrowser> browser);
    void SetTabs(std::weak_ptr<TabManager> tabs) { tabs_ = tabs; }
    CefRefPtr<CefRequestContext> CustomerContext() const { return customer_context_; }
    CefRefPtr<CefRequestContext> ContextFor(const std::string& url);
    bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>, int,
                       const CefString&, const CefString&, CefLifeSpanHandler::WindowOpenDisposition,
                       bool, const CefPopupFeatures&, CefWindowInfo&,
                       CefRefPtr<CefClient>& client, CefBrowserSettings&,
                       CefRefPtr<CefDictionaryValue>&, bool*) override;
    void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
    bool DoClose(CefRefPtr<CefBrowser> browser) override;
    void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

    void OnAddressChange(CefRefPtr<CefBrowser> browser,
                         CefRefPtr<CefFrame> frame,
                         const CefString& url) override;
    void OnTitleChange(CefRefPtr<CefBrowser> browser,
                       const CefString& title) override;

    void SetBrowserChrome(CefRefPtr<CefTextfield> address_field,
                          CefRefPtr<CefWindow> window);

private:
    CefRefPtr<CefRequestContext> customer_context_;
    std::weak_ptr<TabManager> tabs_;
    std::map<std::string, CefRefPtr<CefRequestContext>> messengers_;
    bool IsMessenger(CefRefPtr<CefRequestContext> context) const;
    std::list<CefRefPtr<CefBrowser>> browser_list_;
    std::filesystem::path session_dir_;
    CefRefPtr<CefTextfield> address_field_;
    CefRefPtr<CefWindow> window_;
    CefRefPtr<CefBrowser> main_browser_;

    IMPLEMENT_REFCOUNTING(JavanClient);
};
