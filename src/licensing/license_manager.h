#pragma once
#include <string>

namespace javan::licensing {
struct LicenseStatus {
    std::string state = "trial";
    std::string hardware, cafe, expiry;
    bool configured = false;
};
LicenseStatus GetLicenseStatus();
bool ActivateLicense(const std::string& token);
}
