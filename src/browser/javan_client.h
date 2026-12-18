#pragma once

#include "extensions/launcher.h"
#include <list>
#include <functional>
#include "include/cef_client.h"
#include "browser/download_tracker.h"
#include "include/cef_display_handler.h"
#include "include/cef_life_span_handler.h"
#include "include/views/cef_textfield.h"
#include "include/views/cef_window.h"

class JavanClient : public CefClient,
                    public CefLifeSpanHandler,
                    public CefDownloadHandler,
                    public CefDisplayHandler {
public:
    JavanClient() = default;
    void EndSession();
    void OpenExtensions();

    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }

    CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
    downloads::Tracker transfers;
    void OnDownloadUpdated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDownloadItem> item,
                           CefRefPtr<CefDownloadItemCallback> callback) override;
    bool CanDownload(CefRefPtr<CefBrowser> browser, const CefString& url,
                     const CefString& request_method) override;

    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                  CefRefPtr<CefFrame> frame,
                                  CefProcessId source_process,
                                  CefRefPtr<CefProcessMessage> message) override;
    void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
    void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

    void OnAddressChange(CefRefPtr<CefBrowser> browser,
                         CefRefPtr<CefFrame> frame,
                         const CefString& url) override;
    void OnTitleChange(CefRefPtr<CefBrowser> browser,
                       const CefString& title) override;

    // Connected only for the lifetime of the owning Views window.
    std::function<void(const std::string&)> open_service;
    std::function<void(CefRefPtr<CefBrowser>, const CefString&)> title_changed;
    void Activate(CefRefPtr<CefBrowser> browser, const CefString& title);
    void SetBrowserChrome(CefRefPtr<CefTextfield> address_field,
                          CefRefPtr<CefWindow> window);

private:
    std::list<CefRefPtr<CefBrowser>> browser_list_;
    extension_space::Launcher extensions_;
    bool ending_ = false;
    bool confirming_ = false;
    CefRefPtr<CefTextfield> address_field_;
    CefRefPtr<CefWindow> window_;
    CefRefPtr<CefBrowser> main_browser_;

    IMPLEMENT_REFCOUNTING(JavanClient);
};
