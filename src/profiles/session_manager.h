#pragma once

#include <filesystem>
#include <string>
#include "include/cef_request_context.h"

class SessionManager {
public:
    static SessionManager& Instance();

    CefRefPtr<CefRequestContext> CreateCustomerContext(std::filesystem::path& out_session_dir);
    void ClearAndScheduleDelete(CefRefPtr<CefRequestContext> context,
                                const std::filesystem::path& session_dir);
    void CleanupStaleSessions();
    std::filesystem::path GetSessionsRootDir() const;

private:
    SessionManager() = default;
};
