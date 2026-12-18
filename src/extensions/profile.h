#pragma once
#include <string>
#include <string_view>

namespace extension_space {
inline constexpr std::wstring_view prefix = L"--javan-extensions=";

// Accept a single opaque identifier, never a caller-supplied file path.
inline bool ValidId(std::wstring_view id) {
    return id.size() == 32 && id.find_first_not_of(L"0123456789abcdef") == id.npos;
}
inline std::wstring ParseId(std::wstring_view argument) {
    if (!argument.starts_with(prefix)) return {};
    const auto id = argument.substr(prefix.size());
    return ValidId(id) ? std::wstring(id) : std::wstring{};
}
}
