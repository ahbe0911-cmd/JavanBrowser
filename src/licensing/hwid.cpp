#include "licensing/hwid.h"
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <cwctype>

namespace javan::licensing {
std::optional<Digest> Sha256(std::string_view input) {
    Digest result{};
    if (input.size() > MAXDWORD ||
        BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
                   reinterpret_cast<PUCHAR>(const_cast<char*>(input.data())),
                   static_cast<ULONG>(input.size()), result.data(),
                   static_cast<ULONG>(result.size())) < 0) return std::nullopt;
    return result;
}

std::string HardwareId() {
    wchar_t guid[128]{}, system[MAX_PATH]{}, root[MAX_PATH]{};
    DWORD size = sizeof(guid), serial = 0;
    const UINT length = GetSystemDirectoryW(system, MAX_PATH);
    if (!length || length >= MAX_PATH ||
        RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid",
                     RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, guid, &size) != ERROR_SUCCESS ||
        !guid[0] || !GetVolumePathNameW(system, root, MAX_PATH) ||
        !GetVolumeInformationW(root, nullptr, 0, &serial, nullptr, nullptr, nullptr, 0)) return {};
    std::string source;
    for (const wchar_t* c = guid; *c; ++c) source += static_cast<char>(std::towlower(*c));
    auto hash = Sha256(source + "|" + std::to_string(serial));
    if (!hash) return {};
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    for (auto byte : *hash) {
        result += hex[byte >> 4];
        result += hex[byte & 15];
    }
    return result;
}
}
