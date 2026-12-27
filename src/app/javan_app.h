#pragma once

#include <string>
#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_request_context.h"
#include "include/views/cef_window.h"
#include "include/cef_browser_process_handler.h"
#include "include/cef_render_process_handler.h"

class JavanApp : public CefApp,
                 public CefBrowserProcessHandler,
                 public CefRenderProcessHandler {
public:
    JavanApp() = default;

    // باز کردن پنجره جدید با پروفایل ایزوله مشتری
    static void OpenNewCustomerWindow();
    static CefRefPtr<CefWindow> OpenMessengerWindow(
        CefRefPtr<CefClient> client, CefRefPtr<CefRequestContext> context,
        const std::string& service);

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
