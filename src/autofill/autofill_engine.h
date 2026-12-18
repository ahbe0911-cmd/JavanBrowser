#pragma once

#include "database/db_manager.h"
#include "include/cef_browser.h"

namespace javan::autofill {

class AutofillEngine {
public:
    static bool FillActiveForm(CefRefPtr<CefBrowser> browser,
                               const javan::db::CustomerProfile& profile);
};

}  // namespace javan::autofill
