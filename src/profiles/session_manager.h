#pragma once
#include "include/cef_request_context.h"

class SessionManager {
public:
    static CefRefPtr<CefRequestContext> CreateCustomerContext();
    static void CleanupStaleSessions();
};
