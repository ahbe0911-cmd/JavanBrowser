#include "autofill/autofill_engine.h"
#include "include/cef_parser.h"
#include "include/cef_values.h"

namespace javan::autofill {

bool AutofillEngine::FillActiveForm(CefRefPtr<CefBrowser> browser,
                                    const javan::db::CustomerProfile& profile) {
    if (!browser || !browser->GetMainFrame()) return false;
    auto frame = browser->GetMainFrame();
    const auto url = frame->GetURL().ToString();
    if (!url.starts_with("https://")) return false;

    auto data = CefDictionaryValue::Create();
    data->SetString("firstName", profile.first_name);
    data->SetString("lastName", profile.last_name);
    data->SetString("nationalCode", profile.national_code);
    data->SetString("mobile", profile.mobile);
    data->SetString("birthDate", profile.birth_date);
    data->SetString("address", profile.address);
    data->SetString("postalCode", profile.postal_code);
    data->SetString("url", url);
    auto value = CefValue::Create();
    value->SetDictionary(data);
    auto json = CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
    if (json.empty()) return false;
    const std::string script = R"JS(
    (data => {
      if (location.href !== data.url) return;
      const rules = [
        ["nationalCode", /national|mellicode|codemelli|کدملی/],
        ["mobile", /mobile|cellphone|تلفنهمراه|موبایل/],
        ["postalCode", /postal|zipcode|کدپستی/],
        ["lastName", /lastname|lname|family|surname|نامخانوادگی|فامیل/],
        ["birthDate", /birth|تولد/],
        ["address", /address|نشانی|آدرس/],
        ["firstName", /firstname|fname|givenname|^نام$|^name$/]
      ];
      function fill(doc) {
        const w = doc.defaultView;
        if (!w) return;
        for (const el of doc.querySelectorAll("input,textarea")) {
          if (el.disabled || el.readOnly || el.value || !el.getClientRects().length ||
              !["text","tel","number","date","textarea"].includes(el.type)) continue;
          const hints = [el.name,el.id,el.placeholder,el.autocomplete,el.getAttribute("aria-label"),
            ...Array.from(el.labels || [], l=>l.textContent)]
            .filter(Boolean).map(s=>s.toLowerCase().replace(/[\s_\u200c-]/g,"").replace(/ي/g,"ی").replace(/ك/g,"ک"));
          if (hints.some(h=>/username|نامکاربری|نامپدر|رمز|otp|captcha/.test(h))) continue;
          const rule = rules.find(([,pattern])=>hints.some(h=>pattern.test(h)));
          if (!rule || !data[rule[0]]) continue;
          const proto = el.tagName === "INPUT" ? w.HTMLInputElement.prototype : w.HTMLTextAreaElement.prototype;
          Object.getOwnPropertyDescriptor(proto,"value").set.call(el,data[rule[0]]);
          for (const type of ["input","change"]) el.dispatchEvent(new w.Event(type,{bubbles:true}));
        }
        for (const child of doc.querySelectorAll("iframe")) {
          try { if (child.contentDocument) fill(child.contentDocument); } catch {}
        }
      }
      fill(document);
    })(
    )JS" + json + ");";
    frame->ExecuteJavaScript(script, url, 0);
    return true;
}
}
