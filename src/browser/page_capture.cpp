#include "browser/page_capture.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "include/cef_devtools_message_observer.h"
#include "include/cef_parser.h"
#include "include/cef_registration.h"
#include "include/cef_task.h"

namespace javan {
namespace {
class Job final : public CefTask {
public:
    explicit Job(std::function<void()> callback) : callback_(std::move(callback)) {}
    void Execute() override { callback_(); }
private:
    std::function<void()> callback_;
    IMPLEMENT_REFCOUNTING(Job);
};

void Warn() {
    MessageBoxW(nullptr, L"ذخیرهٔ عکس ممکن نشد. صفحه را بررسی کنید یا از برش تصویر استفاده کنید.",
                L"Javan Browser", MB_ICONWARNING | MB_RTLREADING);
}

bool WriteImage(const std::filesystem::path& path, const std::string& encoded) {
    auto binary = CefBase64Decode(encoded);
    if (!binary || binary->GetSize() < 24 || binary->GetSize() > 96 * 1024 * 1024) return false;
    std::vector<unsigned char> chunk(65536);
    auto tmp = path;
    tmp += L"." + std::to_wstring(GetCurrentProcessId()) + L".part";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    size_t pos = 0;
    while (pos < binary->GetSize()) {
        const auto n = binary->GetData(chunk.data(), chunk.size(), pos);
        if (!n || (pos == 0 && (n < 8 || memcmp(chunk.data(), "\x89PNG\r\n\x1a\n", 8)))) break;
        DWORD written = 0;
        if (!WriteFile(f, chunk.data(), static_cast<DWORD>(n), &written, nullptr) || written != n) break;
        pos += n;
    }
    CloseHandle(f);
    if (pos == binary->GetSize() &&
        MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(tmp.c_str());
    return false;
}

class Capture final : public CefDevToolsMessageObserver, public CefRunFileDialogCallback {
public:
    Capture(CefRefPtr<CefBrowser> browser, bool full, bool test)
        : browser_(browser), full_(full), test_(test),
          url_(browser->GetMainFrame()->GetURL().ToString()) {}

    std::function<void()> captured;
    void OnFileDialogDismissed(const std::vector<CefString>& paths) override {
        if (paths.size() != 1) return;
        auto file = std::filesystem::path(paths.front().ToWString());
        if (_wcsicmp(file.extension().c_str(), L".png") != 0) {
            Warn();
            return;
        }
        Begin(file);
    }

    void Begin(const std::filesystem::path& file) {
        if (!SamePage()) return Fail();
        destination_ = file;
        registration_ = browser_->GetHost()->AddDevToolsMessageObserver(this);
        if (!registration_) return Fail();
        // Drop the observation even when Chromium does not send a reply.
        CefPostDelayedTask(TID_UI, new Job([self = CefRefPtr<Capture>(this)] {
            if (self->registration_) self->Fail();
        }), 30000);
        if (full_) {
            metrics_id_ = browser_->GetHost()->ExecuteDevToolsMethod(0, "Page.getLayoutMetrics", nullptr);
            if (!metrics_id_) Fail();
        } else {
            RequestImage(nullptr);
        }
    }

    void OnDevToolsMethodResult(CefRefPtr<CefBrowser>, int id, bool ok,
                                const void* data, size_t size) override {
        if (!registration_ || !id || (id != metrics_id_ && id != image_id_)) return;
        if (!ok || !SamePage() || !data || size > 128u * 1024 * 1024) return Fail();
        if (id == metrics_id_) {
            metrics_id_ = 0;
            auto json = CefParseJSON(data, size, JSON_PARSER_RFC);
            if (!json || json->GetType() != VTYPE_DICTIONARY) return Fail();
            auto rect = json->GetDictionary()->GetDictionary("cssContentSize");
            if (!rect) return Fail();
            auto dimension = [&](const char* key) -> double {
                return rect->GetType(key) == VTYPE_INT ? rect->GetInt(key) : rect->GetDouble(key);
            };
            const double w = std::ceil(dimension("width"));
            const double h = std::ceil(dimension("height"));
            if (!(w > 0 && h > 0 && w <= 100000 && h <= 100000)) return Fail();
            // Reduce large documents proportionally instead of cutting off the bottom.
            const double scale = (std::min)({1., 15000./w, 15000./h, std::sqrt(24e6/(w*h))});
            auto clip = CefDictionaryValue::Create();
            clip->SetDouble("x", 0);
            clip->SetDouble("y", 0);
            clip->SetDouble("width", w);
            clip->SetDouble("height", h);
            clip->SetDouble("scale", scale);
            RequestImage(clip);
            return;
        }
        // CEF's response buffer is valid only for this callback. Decode and save off UI.
        auto payload = std::make_shared<std::string>(static_cast<const char*>(data), size);
        const auto path = destination_;
        const bool quiet = test_;
        auto done = std::move(captured);
        Reset();
        if (done) done();
        if (!CefPostTask(TID_FILE_USER_BLOCKING, new Job([payload, path, quiet] {
            auto json = CefParseJSON(payload->data(), payload->size(), JSON_PARSER_RFC);
            payload->clear();
            if (!json || json->GetType() != VTYPE_DICTIONARY ||
                !WriteImage(path, json->GetDictionary()->GetString("data").ToString())) {
                if (!quiet) CefPostTask(TID_UI, new Job(Warn));
            }
        })) && !quiet) Warn();
    }
private:
    bool SamePage() const {
        return browser_ && browser_->IsValid() && browser_->GetMainFrame() &&
               browser_->GetMainFrame()->GetURL().ToString() == url_;
    }
    void RequestImage(CefRefPtr<CefDictionaryValue> clip) {
        auto params = CefDictionaryValue::Create();
        params->SetString("format", "png");
        params->SetBool("fromSurface", true);
        params->SetBool("captureBeyondViewport", full_);
        if (clip) params->SetDictionary("clip", clip);
        image_id_ = browser_->GetHost()->ExecuteDevToolsMethod(0, "Page.captureScreenshot", params);
        if (!image_id_) Fail();
    }
    void Reset() {
        captured = {};
        registration_ = nullptr;
        browser_ = nullptr;
    }
    void Fail() {
        Reset();
        if (!test_) Warn();
    }
    CefRefPtr<CefBrowser> browser_;
    CefRefPtr<CefRegistration> registration_;
    bool full_, test_;
    std::string url_;
    std::filesystem::path destination_;
    int metrics_id_ = 0, image_id_ = 0;
    IMPLEMENT_REFCOUNTING(Capture);
};
}  // namespace

void CapturePage(CefRefPtr<CefBrowser> browser, bool full) {
    if (!browser || !browser->GetMainFrame()) return;
    browser->GetHost()->RunFileDialog(FILE_DIALOG_SAVE, "ذخیره تصویر", "Javan.png", {".png"},
                                      new Capture(browser, full, false));
}

void TestHomeCapture(CefRefPtr<CefBrowser> browser, const std::filesystem::path& output,
                     std::function<void()> captured) {
    CefRefPtr<Capture> shot = new Capture(browser, true, true);
    shot->captured = std::move(captured);
    shot->Begin(output);
}
}  // namespace javan
