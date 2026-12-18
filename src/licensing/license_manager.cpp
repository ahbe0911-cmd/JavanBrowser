#include "licensing/license_manager.h"
#include "licensing/hwid.h"
#include "database/db_manager.h"
#include "include/cef_parser.h"
#include <windows.h>
#include <bcrypt.h>
#include <charconv>
#include <chrono>
#include <cstring>

namespace javan::licensing {
namespace {
constexpr std::string_view public_key = JAVAN_PUBLIC_KEY;

bool Verify(std::string_view message, CefRefPtr<CefBinaryValue> signature) {
    if (!signature || signature->GetSize() != 64 || public_key.size() != 128) return false;
    struct PublicBlob {
        BCRYPT_ECCKEY_BLOB header;
        unsigned char xy[64];
    } blob{{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32}, {}};
    for (size_t i = 0; i < 64; ++i) {
        const auto first = public_key.data() + i * 2;
        const auto parsed = std::from_chars(first, first + 2, blob.xy[i], 16);
        if (parsed.ec != std::errc{} || parsed.ptr != first + 2) return false;
    }
    auto hash = Sha256(message);
    unsigned char sig[64]{};
    if (!hash || signature->GetData(sig, sizeof(sig), 0) != sizeof(sig)) return false;
    struct Key {
        BCRYPT_KEY_HANDLE handle = nullptr;
        ~Key() { if (handle) BCryptDestroyKey(handle); }
    } key;
    if (BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB,
                            &key.handle, reinterpret_cast<PUCHAR>(&blob), sizeof(blob), 0) < 0)
        return false;
    return BCryptVerifySignature(key.handle, nullptr, hash->data(), static_cast<ULONG>(hash->size()),
                                 sig, sizeof(sig), 0) >= 0;
}

LicenseStatus Check(const std::string& token) {
    LicenseStatus status;
    status.hardware = HardwareId();
    status.configured = public_key.size() == 128;
    const auto dot = token.find('.');
    if (!status.configured || status.hardware.empty() || dot == std::string::npos ||
        token.size() > 4096) return status;
    auto payload = CefBase64Decode(token.substr(0, dot));
    if (!payload || !payload->GetSize()) return status;
    std::string body(payload->GetSize(), 0);
    if (payload->GetData(body.data(), body.size(), 0) != body.size() ||
        !Verify(body, CefBase64Decode(token.substr(dot + 1)))) return status;
    const auto prefix = "JAVAN2|" + status.hardware + "|";
    if (!body.starts_with(prefix) || body.size() <= prefix.size() + 11 ||
        body[prefix.size()+10] != '|') return status;
    const auto date = body.substr(prefix.size(), 10);
    auto number = [&](size_t pos, size_t count) {
        unsigned n = 0;
        const auto begin = date.data() + pos;
        const auto parsed = std::from_chars(begin, begin + count, n);
        return parsed.ec == std::errc{} && parsed.ptr == begin + count ? n : 0U;
    };
    using namespace std::chrono;
    const year_month_day expiry{year{static_cast<int>(number(0,4))}, month{number(5,2)}, day{number(8,2)}};
    if (!expiry.ok() || date[4] != '-' || date[7] != '-') return status;
    status.expiry = date;
    status.cafe = body.substr(prefix.size()+11);
    const auto today = floor<days>(system_clock::now());
    status.state = today <= sys_days(expiry) ? "active" :
                   today <= sys_days(expiry) + days(7) ? "grace" : "expired";
    return status;
}
}
LicenseStatus GetLicenseStatus() {
    return Check(db::DbManager::Instance().Setting("license_v2"));
}
bool ActivateLicense(const std::string& token) {
    const auto status = Check(token);
    return (status.state == "active" || status.state == "grace") &&
           db::DbManager::Instance().SetSetting("license_v2", token);
}
}
