#pragma once

#include <filesystem>
#include <list>
#include <map>
#include <string>
#include <windows.h>
#include <shlobj.h>
#include "include/cef_client.h"
#include "include/cef_display_handler.h"
#include "include/cef_download_handler.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_request_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_request_context.h"
#include "include/views/cef_textfield.h"
#include "include/views/cef_window.h"

class JavanClient : public CefClient,
                    public CefLifeSpanHandler,
                    public CefDisplayHandler,
                    public CefDownloadHandler,
                    public CefRequestHandler,
                    public CefLoadHandler {
public:
    JavanClient(std::filesystem::path session_dir,
                CefRefPtr<CefRequestContext> customer_context,
                std::string sidebar_url);

    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }

    CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
    void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int status) override;
    void OpenExtensions(bool explain = true);
    CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
    bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
        CefRefPtr<CefRequest> request, bool user_gesture, bool is_redirect) override;
    CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }

    bool OnBeforeDownload(CefRefPtr<CefBrowser> browser,
                          CefRefPtr<CefDownloadItem> download_item,
                          const CefString& suggested_name,
                          CefRefPtr<CefBeforeDownloadCallback> callback) override {
        // Let the user explicitly select a destination; never silently save
        // customer downloads into a temporary session directory.
        if (!callback) return false;
        if (download_item && TryExternalDownload(download_item->GetURL().ToWString())) {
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
    static bool TryExternalDownload(const std::wstring& url) {
        if (url.rfind(L"https://", 0) != 0 ||
            url.find_first_of(L"\"\\\r\n\t?#@ ") != std::wstring::npos)
            return false;
        PWSTR folder = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFilesX86, 0, nullptr, &folder)) || !folder)
            return false;
        const auto exe = std::filesystem::path(folder) / L"Internet Download Manager" / L"IDMan.exe";
        CoTaskMemFree(folder);
        std::error_code ec;
        if (!std::filesystem::is_regular_file(exe, ec)) return false;
        const std::wstring prompt = L"Send this public download URL to IDM?\n\n" + url +
            L"\n\nChoose No to use Javan Browser.";
        if (MessageBoxW(nullptr, prompt.c_str(), L"Javan Browser - Download",
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            return false;
        std::wstring command = L"\"" + exe.wstring() + L"\" /d \"" + url + L"\"";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE,
                            0, nullptr, nullptr, &startup, &process))
            return false;
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return true;
    }

    bool loading_extensions_ = false;
    void AttachExtensions(bool explain);
    CefRefPtr<CefWindow> extension_window_;
    CefRefPtr<CefRequestContext> extension_context_;
    std::list<CefRefPtr<CefBrowser>> browser_list_;
    std::filesystem::path session_dir_;
    CefRefPtr<CefRequestContext> customer_context_;
    std::string sidebar_url_;
    CefRefPtr<CefTextfield> address_field_;
    CefRefPtr<CefWindow> window_;
    CefRefPtr<CefBrowser> main_browser_;
    std::map<std::string, CefRefPtr<CefWindow>> messenger_windows_;

    IMPLEMENT_REFCOUNTING(JavanClient);
};
