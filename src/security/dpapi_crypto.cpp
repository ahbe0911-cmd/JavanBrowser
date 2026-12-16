#include "security/dpapi_crypto.h"

#include <windows.h>
#include <wincrypt.h>
#include <vector>

namespace javan::security {

std::optional<std::string> DpapiCrypto::EncryptToBase64(const std::string& plaintext) {
    if (plaintext.empty()) {
        return std::string{};
    }

    DATA_BLOB input_blob{};
    input_blob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(plaintext.data()));
    input_blob.cbData = static_cast<DWORD>(plaintext.size());

    DATA_BLOB output_blob{};
    if (!CryptProtectData(&input_blob, L"JavanBrowserCustomerData", nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &output_blob)) {
        return std::nullopt;
    }

    DWORD base64_len = 0;
    if (!CryptBinaryToStringA(output_blob.pbData, output_blob.cbData,
                              CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &base64_len)) {
        LocalFree(output_blob.pbData);
        return std::nullopt;
    }

    std::string encoded(base64_len, '\0');
    if (!CryptBinaryToStringA(output_blob.pbData, output_blob.cbData,
                              CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, encoded.data(),
                              &base64_len)) {
        LocalFree(output_blob.pbData);
        return std::nullopt;
    }

    LocalFree(output_blob.pbData);
    if (!encoded.empty() && encoded.back() == '\0') {
        encoded.pop_back();
    }
    return encoded;
}

std::optional<std::string> DpapiCrypto::DecryptFromBase64(const std::string& base64_cipher) {
    if (base64_cipher.empty()) {
        return std::string{};
    }

    DWORD binary_len = 0;
    if (!CryptStringToBinaryA(base64_cipher.c_str(), static_cast<DWORD>(base64_cipher.size()),
                              CRYPT_STRING_BASE64, nullptr, &binary_len, nullptr, nullptr)) {
        return std::nullopt;
    }

    std::vector<BYTE> cipher_bytes(binary_len);
    if (!CryptStringToBinaryA(base64_cipher.c_str(), static_cast<DWORD>(base64_cipher.size()),
                              CRYPT_STRING_BASE64, cipher_bytes.data(), &binary_len, nullptr,
                              nullptr)) {
        return std::nullopt;
    }

    DATA_BLOB input_blob{};
    input_blob.pbData = cipher_bytes.data();
    input_blob.cbData = binary_len;

    DATA_BLOB output_blob{};
    if (!CryptUnprotectData(&input_blob, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output_blob)) {
        return std::nullopt;
    }

    std::string plaintext(reinterpret_cast<char*>(output_blob.pbData), output_blob.cbData);
    SecureZeroMemory(output_blob.pbData, output_blob.cbData);
    LocalFree(output_blob.pbData);
    return plaintext;
}

}  // namespace javan::security
