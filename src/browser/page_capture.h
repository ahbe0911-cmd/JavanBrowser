#pragma once
#include <filesystem>
#include <functional>
#include "include/cef_browser.h"

namespace javan {
void CapturePage(CefRefPtr<CefBrowser> browser, bool full_document);
// Smoke test uses the same DevTools path as the toolbar on the bundled home page.
void TestHomeCapture(CefRefPtr<CefBrowser> browser, const std::filesystem::path& output,
                     std::function<void()> captured = {});
}
