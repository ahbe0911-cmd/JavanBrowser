#pragma once
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace javan::licensing {
using Digest = std::array<unsigned char, 32>;
std::optional<Digest> Sha256(std::string_view input);
std::string HardwareId();
}
