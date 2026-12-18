#pragma once

#include <filesystem>
#include <list>
#include "include/cef_client.h"
#include "include/cef_display_handler.h"
#include "include/cef_download_handler.h"
#include "include/cef_life_span_handler.h"
#include "include/views/cef_textfield.h"
#include "include/views/cef_window.h"

class JavanClient : public CefClient,
                    public CefLifeSpanHandler,
                    public CefDisplayHandler,
                    public CefDownloadHandler {
public:
    explicit JavanClient(std::filesystem::path session_dir = {});

    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }

    CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }

    bool OnBeforeDownload(CefRefPtr<CefBrowser> browser,
                          CefRefPtr<CefDownloadItem> download_item,
                          const CefString& suggested_name,
                          CefRefPtr<CefBeforeDownloadCallback> callback) override {
        // Let the user explicitly select a destination; never silently save
        // customer downloads into a temporary session directory.
        if (!callback) return false;
        callback->Continue(CefString(), true);
        return true;
    }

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

    void SetBrowserChrome(CefRefPtr<CefTextfield> address_field,
                          CefRefPtr<CefWindow> window);

private:
    std::list<CefRefPtr<CefBrowser>> browser_list_;
    std::filesystem::path session_dir_;
    CefRefPtr<CefTextfield> address_field_;
    CefRefPtr<CefWindow> window_;
    CefRefPtr<CefBrowser> main_browser_;

    IMPLEMENT_REFCOUNTING(JavanClient);
};
