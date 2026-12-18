#pragma once

#include "include/cef_app.h"
#include "include/cef_browser_process_handler.h"
#include "include/cef_render_process_handler.h"

class JavanApp : public CefApp,
                 public CefBrowserProcessHandler,
                 public CefRenderProcessHandler {
public:
    JavanApp() = default;
    bool extension_window = false;
    static bool IsDownloads(CefRefPtr<CefFrame> frame);
    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                  CefProcessId source, CefRefPtr<CefProcessMessage> message) override;
    static bool IsDashboard(CefRefPtr<CefFrame> frame);

    // باز کردن پنجره جدید با پروفایل ایزوله مشتری
    static void OpenNewCustomerWindow();

    // CefApp
    CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override {
        return this;
    }
    CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override {
        return this;
    }

    // CefBrowserProcessHandler
    void OnContextInitialized() override;

    // CefRenderProcessHandler (تزریق window.javanBridge در محیط JS)
    void OnContextCreated(CefRefPtr<CefBrowser> browser,
                          CefRefPtr<CefFrame> frame,
                          CefRefPtr<CefV8Context> context) override;

private:
    IMPLEMENT_REFCOUNTING(JavanApp);
};
