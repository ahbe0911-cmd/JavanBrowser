#pragma once
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <thread>
#include "extensions/profile.h"
#include "profiles/legacy_cleanup.h"

namespace extension_space {
namespace fs = std::filesystem;

inline fs::path Root(const std::wstring& id) {
    if (!ValidId(id)) return {};
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) || !local)
        return {};
    const auto app = fs::path(local) / L"JavanBrowser";
    CoTaskMemFree(local);
    std::error_code ec;
    fs::create_directories(app, ec);
    if (ec || !legacy_cleanup::Plain(app)) return {};
    return app / (L"Extensions-" + id);
}

inline std::wstring NewId() {
    GUID guid{};
    if (FAILED(CoCreateGuid(&guid))) return {};
    wchar_t buffer[40]{};
    if (!StringFromGUID2(guid, buffer, 40)) return {};
    std::wstring result;
    for (wchar_t c : buffer) {
        if (c >= L'A' && c <= L'F') c += L'a' - L'A';
        if ((c >= L'a' && c <= L'f') || (c >= L'0' && c <= L'9')) result += c;
    }
    return result;
}

class Launcher {
public:
    Launcher() = default;
    Launcher(const Launcher&) = delete;
    Launcher& operator=(const Launcher&) = delete;
    ~Launcher() { Stop(); }

    void Stop() {
        if (job_) CloseHandle(job_); // KILL_ON_JOB_CLOSE also covers subprocesses.
        job_ = nullptr;
        if (cleanup_.joinable()) cleanup_.join();
        if (process_) {
            WaitForSingleObject(process_, 2000);
            CloseHandle(process_);
            process_ = nullptr;
        }
        if (!id_.empty()) {
            auto root = Root(id_);
            if (!root.empty() && legacy_cleanup::Plain(root.parent_path())) legacy_cleanup::RemoveTree(root);
            id_.clear();
        }
    }

    bool Open(HWND owner) {
        if (process_ && WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) {
            EnumWindows(FocusWindow, static_cast<LPARAM>(GetProcessId(process_)));
            return true;
        }
        Stop();
        if (MessageBoxW(owner,
            L"پنجرهٔ افزونه‌ها جدا از تب‌های خصوصی باز می‌شود. افزونه‌ها ممکن است داده‌های این پنجره را بخوانند. فقط افزونهٔ مورد اعتماد را بارگذاری کنید.\n"
            L"پروفایل موقت روی دیسک ساخته می‌شود. با بستن پنجره، افزونه‌ها را باید دوباره بارگذاری کنید.",
            L"افزونه‌های Chrome", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 | MB_RTLREADING) != IDYES)
            return true;
        if (!IsWindow(owner)) return false;
        wchar_t path[MAX_PATH]{};
        const auto length = GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (!length || length >= MAX_PATH) return false;
        return Launch(path);
    }

    // The Windows integration test uses the same job, launcher and cleanup path.
    HANDLE Process() const { return process_; }
    fs::path Directory() const { return Root(id_); }

    bool Launch(const wchar_t* path) {
        if (process_ || job_) return false;
        const auto id = NewId();
        const auto root = Root(id);
        if (root.empty() || !CreateDirectoryW(root.c_str(), nullptr)) return false;
        id_ = id;
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        job_ = CreateJobObjectW(nullptr, nullptr);
        if (!job_ || !SetInformationJobObject(job_, JobObjectExtendedLimitInformation,
                                               &limits, sizeof(limits))) {
            Stop();
            return false;
        }
        std::wstring command = L"\"" + std::wstring(path) + L"\" " + std::wstring(prefix) + id;
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION child{};
        if (!CreateProcessW(path, command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED,
                            nullptr, nullptr, &startup, &child)) {
            Stop();
            return false;
        }
        process_ = child.hProcess;
        const bool ok = AssignProcessToJobObject(job_, process_) &&
                        ResumeThread(child.hThread) != static_cast<DWORD>(-1);
        CloseHandle(child.hThread);
        if (!ok) {
            TerminateProcess(process_, 1);
            Stop();
        }
        if (ok) {
            // Chromium can hold profile files until process teardown, even after CefShutdown.
            cleanup_ = std::thread([handle = process_, root]() {
                if (WaitForSingleObject(handle, INFINITE) != WAIT_OBJECT_0) return;
                for (int attempt = 0; attempt < 12; ++attempt) {
                    if (!legacy_cleanup::Plain(root.parent_path())) return;
                    legacy_cleanup::RemoveTree(root);
                    std::error_code ec;
                    if (!fs::exists(root, ec) && !ec) return;
                    Sleep(150);
                }
            });
        }
        return ok;
    }

private:
    static BOOL CALLBACK FocusWindow(HWND hwnd, LPARAM target) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid != static_cast<DWORD>(target) || !IsWindowVisible(hwnd)) return TRUE;
        if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
        SetForegroundWindow(hwnd);
        return FALSE;
    }
    HANDLE job_ = nullptr;
    HANDLE process_ = nullptr;
    std::wstring id_;
    std::thread cleanup_;
};
}
