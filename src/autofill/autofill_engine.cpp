#include "autofill/autofill_engine.h"

#include <sstream>
#include <string>

namespace javan::autofill {

namespace {

std::string EscapeJs(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (char c : input) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\'': out += "\\'"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            default: out += c; break;
        }
    }
    return out;
}

}  // namespace

void AutofillEngine::FillActiveForm(CefRefPtr<CefBrowser> browser,
                                    const javan::db::CustomerProfile& profile) {
    if (!browser || !browser->GetMainFrame()) {
        return;
    }

    std::ostringstream js;
    js << R"JS(
        (function() {
            const data = {
                firstName: ')JS" << EscapeJs(profile.first_name) << R"JS(',
                lastName: ')JS" << EscapeJs(profile.last_name) << R"JS(',
                nationalCode: ')JS" << EscapeJs(profile.national_code) << R"JS(',
                mobile: ')JS" << EscapeJs(profile.mobile) << R"JS(',
                birthDate: ')JS" << EscapeJs(profile.birth_date) << R"JS(',
                address: ')JS" << EscapeJs(profile.address) << R"JS(',
                postalCode: ')JS" << EscapeJs(profile.postal_code) << R"JS('
            };

            const rules = [
                { keys: ['national', 'mellicode', 'codemelli', 'کد ملی', 'کدملی'], val: data.nationalCode },
                { keys: ['mobile', 'phone', 'cell', 'موبایل', 'تلفن همراه'], val: data.mobile },
                { keys: ['postal', 'zipcode', 'کد پستی', 'کدپستی'], val: data.postalCode },
                { keys: ['firstname', 'fname', 'نام'], val: data.firstName },
                { keys: ['lastname', 'lname', 'family', 'نام خانوادگی'], val: data.lastName },
                { keys: ['birth', 'تولد'], val: data.birthDate },
                { keys: ['address', 'نشانی', 'آدرس'], val: data.address }
            ];

            document.querySelectorAll('input, textarea').forEach(el => {
                if (el.type === 'password' || el.type === 'hidden' || el.disabled || el.readOnly) return;
                const hint = ((el.name || '') + ' ' + (el.id || '') + ' ' + (el.placeholder || '')).toLowerCase();
                for (const r of rules) {
                    if (r.val && r.keys.some(k => hint.includes(k))) {
                        el.value = r.val;
                        el.dispatchEvent(new Event('input', { bubbles: true }));
                        el.dispatchEvent(new Event('change', { bubbles: true }));
                        break;
                    }
                }
            });
        })();
    )JS";

    browser->GetMainFrame()->ExecuteJavaScript(js.str(), browser->GetMainFrame()->GetURL(), 0);
}

}  // namespace javan::autofill
