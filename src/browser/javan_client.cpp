#include "include/cef_task.h"
#include "licensing/license_manager.h"
#include "autofill/autofill_engine.h"
#include "core/paths.h"
#include "include/cef_parser.h"
#include <charconv>
#include <chrono>
#include "browser/tab_manager.h"
#include "browser/javan_client.h"
#include "app/javan_app.h"
#include "database/db_manager.h"
#include "profiles/session_manager.h"

#include "include/cef_app.h"
#include "include/cef_values.h"
#include "include/wrapper/cef_helpers.h"

namespace {
using Dict = CefRefPtr<CefDictionaryValue>;

Dict OperatorCommand(const std::string& command, Dict input, CefRefPtr<CefBrowser> active) {
    auto& db = javan::db::DbManager::Instance();
    auto result = CefDictionaryValue::Create();
    auto rows = CefListValue::Create();
    bool ok = false;
    const auto str = [&](const char* key) { return input->GetString(key).ToString(); };
    if (command == "listCustomers") {
        for (const auto& customer : db.ListCustomerProfiles()) {
            auto row = CefDictionaryValue::Create();
            row->SetInt("id", customer.id);
            row->SetString("name", customer.first_name + " " + customer.last_name);
            rows->SetDictionary(rows->GetSize(), row);
        }
        ok = result->SetList("items", rows);
    } else if (command == "saveCustomer") {
        javan::db::CustomerProfile profile;
        profile.first_name = str("firstName");
        profile.last_name = str("lastName");
        profile.national_code = str("nationalCode");
        profile.mobile = str("mobile");
        profile.birth_date = str("birthDate");
        profile.address = str("address");
        profile.postal_code = str("postalCode");
        ok = !profile.first_name.empty() && !profile.last_name.empty() && db.SaveCustomerProfile(profile);
    } else if (command == "deleteCustomer") {
        ok = db.DeleteCustomerProfile(input->GetInt("id"));
    } else if (command == "autofillCustomer") {
        auto profile = db.GetCustomerProfile(input->GetInt("id"));
        ok = profile && active && active->GetMainFrame() &&
             active->GetMainFrame()->GetURL().ToString() == str("url") &&
             javan::autofill::AutofillEngine::FillActiveForm(active, *profile);
    } else if (command == "getFillTarget") {
        if (active && active->GetMainFrame()) {
            const auto url = active->GetMainFrame()->GetURL().ToString();
            ok = url.starts_with("https://") && result->SetString("url", url);
        }
    } else if (command == "listTariffs") {
        for (const auto& tariff : db.ListTariffs()) {
            auto row = CefDictionaryValue::Create();
            row->SetInt("id", tariff.id);
            row->SetString("title", tariff.title);
            row->SetString("category", tariff.category);
            row->SetString("price", std::to_string(tariff.price));
            rows->SetDictionary(rows->GetSize(), row);
        }
        ok = result->SetList("items", rows);
    } else if (command == "saveTariff") {
        const auto price = str("price");
        std::int64_t amount = 0;
        const auto end = price.data() + price.size();
        const auto parsed = std::from_chars(price.data(), end, amount);
        ok = parsed.ec == std::errc{} && parsed.ptr == end && amount <= 999999999999LL &&
             db.SaveTariff({0, str("title"), amount, str("category")});
    } else if (command == "recordTransaction") {
        ok = db.RecordTransaction(str("customer"), input->GetInt("tariffId"));
    } else if (command == "getDailyReport") {
        if (auto report = db.GetDailyReport()) {
            result->SetString("count", std::to_string(report->count));
            ok = result->SetString("total", std::to_string(report->total));
        }
    } else if (command == "getLicenseStatus") {
        const auto license = javan::licensing::GetLicenseStatus();
        result->SetString("state", license.state);
        result->SetString("hardware", license.hardware);
        result->SetString("cafe", license.cafe);
        result->SetString("expiry", license.expiry);
        result->SetBool("configured", license.configured);
        ok = true;
    } else if (command == "activateLicense") {
        ok = javan::licensing::ActivateLicense(str("token"));
    } else if (command == "backupDatabase") {
        const auto folder = javan::core::GetUserDataDir() / L"Backups";
        std::error_code ec;
        std::filesystem::create_directories(folder, ec);
        const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
        const auto dest = folder / (L"Javan-" + std::to_wstring(stamp) + L".db");
        ok = !ec && db.BackupDatabase(dest);
        if (ok) result->SetString("path", dest.wstring());
    }
    result->SetBool("ok", ok);
    return result;
}
}

namespace {
int g_live_browser_count = 0;
std::string MessengerDomain(const std::string& url) {
    CefURLParts parts;
    if (!CefParseURL(url, parts) || CefString(&parts.scheme) != "https") return {};
    const auto host = CefString(&parts.host).ToString();
    for (const std::string domain : {"rubika.ir", "eitaa.com", "shad.ir"}) {
        if (host == domain || host.ends_with("." + domain)) return domain;
    }
    return {};
}

class RouteTask final : public CefTask {
public:
    RouteTask(std::weak_ptr<TabManager> tabs, CefRefPtr<CefBrowser> source, std::string url)
        : tabs_(tabs), source_(source), url_(std::move(url)) {}
    void Execute() override {
        auto tabs = tabs_.lock();
        if (tabs && source_->IsValid() && tabs->Active() && tabs->Active()->IsSame(source_))
            tabs->Navigate(url_);
    }
private:
    std::weak_ptr<TabManager> tabs_;
    CefRefPtr<CefBrowser> source_;
    std::string url_;
    IMPLEMENT_REFCOUNTING(RouteTask);
};

class DnsWarmup final : public CefResolveCallback {
public:
    void OnResolveCompleted(cef_errorcode_t, const std::vector<CefString>&) override {
        // Navigation always uses Chromium's normal resolver, including on failure.
    }
private:
    IMPLEMENT_REFCOUNTING(DnsWarmup);
};
}

JavanClient::JavanClient(std::filesystem::path session_dir, CefRefPtr<CefRequestContext> customer_context)
    : customer_context_(customer_context), session_dir_(std::move(session_dir)) {}

void JavanClient::SetBrowserChrome(CefRefPtr<CefTextfield> address_field,
                                   CefRefPtr<CefWindow> window) {
    CEF_REQUIRE_UI_THREAD();
    address_field_ = address_field;
    window_ = window;
}

void JavanClient::OnAddressChange(CefRefPtr<CefBrowser> browser,
                                  CefRefPtr<CefFrame> frame,
                                  const CefString& url) {
    CEF_REQUIRE_UI_THREAD();
    if (main_browser_ && browser && browser->IsSame(main_browser_) &&
        frame && frame->IsMain() && address_field_) {
        const std::string address = url.ToString();
        if (address.rfind("file:///", 0) == 0) {
            address_field_->SetText("");
        } else {
            address_field_->SetText(url);
            address_field_->ApplyTextColor(0xFF102544, CefRange());
        }
    }
}

void JavanClient::OnTitleChange(CefRefPtr<CefBrowser> browser,
                                const CefString& title) {
    CEF_REQUIRE_UI_THREAD();
    if (auto tabs = tabs_.lock()) tabs->Title(browser->GetIdentifier(), title);
    if (main_browser_ && browser && browser->IsSame(main_browser_) && window_) {
        const std::string page_title = title.ToString();
        if (page_title.empty()) {
            window_->SetTitle("Javan Browser");
        } else if (page_title.rfind("Javan Browser", 0) == 0) {
            window_->SetTitle(page_title);
        } else {
            window_->SetTitle(page_title + " — Javan Browser");
        }
    }
}

void JavanClient::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
    CEF_REQUIRE_UI_THREAD();


    browser_list_.push_back(browser);
    ++g_live_browser_count;
}

bool JavanClient::DoClose(CefRefPtr<CefBrowser> browser) {
    CEF_REQUIRE_UI_THREAD();

    auto tabs = tabs_.lock();
    return tabs && tabs->CloseSingleTab(browser->GetIdentifier());
}

void JavanClient::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
    CEF_REQUIRE_UI_THREAD();
    if (main_browser_ && main_browser_->IsSame(browser)) main_browser_ = nullptr;
    if (auto tabs = tabs_.lock()) tabs->Closed(browser->GetIdentifier());
    for (auto it = browser_list_.begin(); it != browser_list_.end(); ++it) {
        if ((*it)->IsSame(browser)) {
            browser_list_.erase(it);
            break;
        }
    }
    if (g_live_browser_count > 0) --g_live_browser_count;
    if (browser_list_.empty()) {
        SessionManager::Instance().ClearAndScheduleDelete(customer_context_, session_dir_);
        customer_context_ = nullptr;
        address_field_ = nullptr;
        CefRefPtr<CefWindow> closing_window = window_;
        window_ = nullptr;
        if (closing_window) closing_window->Close();
    }
    if (g_live_browser_count == 0) CefQuitMessageLoop();
}

bool JavanClient::OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                 CefRefPtr<CefRequest> request, bool, bool) {
    CEF_REQUIRE_UI_THREAD();
    auto context = browser->GetHost()->GetRequestContext();
    const auto url = request->GetURL().ToString();
    if (context->IsSame(CefRequestContext::GetGlobalContext()))
        return !frame->IsMain() || !JavanApp::IsTrustedUiUrl(url) || !url.ends_with("?view=sidebar");
    if (!frame->IsMain() || !(url.starts_with("https://") || url.starts_with("http://")))
        return false;
    if (!customer_context_ || (!context->IsSame(customer_context_) && !IsMessenger(context)))
        return true;
    const auto domain = MessengerDomain(url);
    const auto it = messengers_.find(domain);
    if ((domain.empty() && context->IsSame(customer_context_)) ||
        (it != messengers_.end() && it->second && context->IsSame(it->second))) return false;
    // Switch storage partitions outside the navigation callback. Never replay POSTs.
    if (request->GetMethod() == "GET" && !request->GetPostData())
        CefPostTask(TID_UI, new RouteTask(tabs_, browser, url));
    return true;
}

bool JavanClient::IsMessenger(CefRefPtr<CefRequestContext> context) const {
    for (const auto& entry : messengers_)
        if (entry.second && context->IsSame(entry.second)) return true;
    return false;
}

CefRefPtr<CefRequestContext> JavanClient::ContextFor(const std::string& url) {
    const auto domain = MessengerDomain(url);
    if (domain.empty()) return customer_context_;
    auto& context = messengers_[domain];
    if (!context) context = CefRequestContext::CreateContext(CefRequestContextSettings(), nullptr);
    return context;
}

bool JavanClient::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                           CefRefPtr<CefFrame> frame,
                                           CefProcessId source_process,
                                           CefRefPtr<CefProcessMessage> message) {
    CEF_REQUIRE_UI_THREAD();
    if (source_process != PID_RENDERER || !browser || !frame ||
        !frame->IsMain() || !message) return false;
    if (!JavanApp::IsTrustedUiUrl(frame->GetURL().ToString())) return false;

    if (message->GetName() == "javan_idm" || message->GetName() == "javan_operator") {
        if (!browser->GetHost()->GetRequestContext()->IsSame(CefRequestContext::GetGlobalContext()) ||
            !frame->GetURL().ToString().ends_with("?view=sidebar")) return true;
        auto& db = javan::db::DbManager::Instance();
        auto args = message->GetArgumentList();
        if (message->GetName() == "javan_operator") {
            if (args->GetSize() != 2 || args->GetType(0) != VTYPE_INT ||
                args->GetType(1) != VTYPE_STRING || args->GetString(1).length() > 16384) return true;
            auto parsed = CefParseJSON(args->GetString(1), JSON_PARSER_RFC);
            if (!parsed || parsed->GetType() != VTYPE_DICTIONARY) return true;
            auto input = parsed->GetDictionary();
            auto output = CefValue::Create();
            output->SetDictionary(OperatorCommand(input->GetString("command").ToString(), input, main_browser_));
            const auto payload = CefWriteJSON(output, JSON_WRITER_DEFAULT).ToString();
            if (!payload.empty()) {
                const auto script = "window.javanResult?.(" + std::to_string(args->GetInt(0)) +
                                    "," + payload + ");";
                frame->ExecuteJavaScript(script, frame->GetURL(), 0);
            }
            return true;
        }
        constexpr auto key = "use_idm_when_available";
        const bool ok = !args->GetSize() || (args->GetSize() == 1 && args->GetType(0) == VTYPE_BOOL &&
                        db.SetSetting(key, args->GetBool(0) ? "1" : "0"));
        const std::string script = std::string("window.onIdmSetting?.(") +
            (db.Setting(key) == "1" ? "true," : "false,") + (ok ? "true)" : "false)");
        frame->ExecuteJavaScript(script, frame->GetURL(), 0);
        return true;
    }
    auto tabs = tabs_.lock();
    if (!tabs) return true;
    const bool panel = browser->GetHost()->GetRequestContext()->IsSame(CefRequestContext::GetGlobalContext());
    if (message->GetName() == "javan_navigate_main" || message->GetName() == "javan_warm_site") {
        auto args = message->GetArgumentList();
        if (!args || args->GetSize() != 1 || args->GetType(0) != VTYPE_STRING) return true;
        const auto url = args->GetString(0).ToString();
        CefURLParts parts;
        if (!(url.starts_with("https://") || url.starts_with("http://")) ||
            !CefParseURL(url, parts) || !parts.host.length || parts.username.length || parts.password.length)
            return true;
        if (message->GetName() == "javan_navigate_main") {
            tabs->Navigate(url);
        } else if (panel && MessengerDomain(url).empty() && customer_context_) {
            customer_context_->ResolveHost(CefString(&parts.origin), new DnsWarmup());
        }
        return true;
    }
    if (message->GetName() == "javan_clear_customer_session" && panel) {
        auto previous = customer_context_;
        const auto old_dir = session_dir_;
        auto fresh = SessionManager::Instance().CreateCustomerContext(session_dir_);
        if (!fresh) {
            frame->ExecuteJavaScript("window.siteResetDone(false)", frame->GetURL(), 0);
            return true;
        }
        customer_context_ = fresh;
        if (!tabs->Open({}, fresh)) {
            customer_context_ = previous;
            session_dir_ = old_dir;
            frame->ExecuteJavaScript("window.siteResetDone(false)", frame->GetURL(), 0);
            return true;
        }
        tabs->CloseContext(previous);
        SessionManager::Instance().ClearAndScheduleDelete(previous, old_dir);
        frame->ExecuteJavaScript("window.siteResetDone(true)", frame->GetURL(), 0);
        return true;
    }
    return false;
}

void JavanClient::SetActiveBrowser(CefRefPtr<CefBrowser> browser) {
    main_browser_ = browser;
    if (!browser) return;
    auto frame = browser->GetMainFrame();
    if (frame) OnAddressChange(browser, frame, frame->GetURL());
    if (window_) window_->SetTitle("Javan Browser");
}

bool JavanClient::OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>, int,
                               const CefString&, const CefString&, CefLifeSpanHandler::WindowOpenDisposition,
                               bool, const CefPopupFeatures&, CefWindowInfo&,
                               CefRefPtr<CefClient>& client, CefBrowserSettings&,
                               CefRefPtr<CefDictionaryValue>&, bool*) {
    CEF_REQUIRE_UI_THREAD();
    auto source = browser->GetHost()->GetRequestContext();
    if (tabs_.expired() || !customer_context_ ||
        (!source->IsSame(customer_context_) && !IsMessenger(source))) return true;
    // Keep Chromium's opener, POST body and JS window handle intact.
    client = this;
    return false;
}
