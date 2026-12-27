#pragma once
#include <functional>
#include "include/cef_client.h"
#include "include/cef_request_context.h"
#include "include/views/cef_window.h"

namespace javan {
CefRefPtr<CefWindow> ShowExtensions(CefRefPtr<CefClient> client,
                                  CefRefPtr<CefRequestContext> context);
CefRefPtr<CefRequestContext> NewExtensionContext(std::function<void()> ready);
void PurgeOldExtensionProfiles();
}
