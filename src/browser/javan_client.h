#pragma once

#include <filesystem>
#include <list>
#include "include/cef_client.h"
#include "include/cef_life_span_handler.h"

class JavanClient : public CefClient,
                    public CefLifeSpanHandler {
public:
    explicit JavanClient(std::filesystem::path session_dir = {});

    // CefClient
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                  CefRefPtr<CefFrame> frame,
                                  CefProcessId source_process,
                                  CefRefPtr<CefProcessMessage> message) override;

    // CefLifeSpanHandler
    void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
    void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

private:
    std::list<CefRefPtr<CefBrowser>> browser_list_;
    std::filesystem::path session_dir_;

    IMPLEMENT_REFCOUNTING(JavanClient);
};
