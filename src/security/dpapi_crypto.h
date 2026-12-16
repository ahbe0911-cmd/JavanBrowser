#pragma once

#include <optional>
#include <string>

namespace javan::security {

class DpapiCrypto {
public:
    static std::optional<std::string> EncryptToBase64(const std::string& plaintext);
    static std::optional<std::string> DecryptFromBase64(const std::string& base64_cipher);
};

}  // namespace javan::security
