#pragma once
#include <string>
#include <string_view>

namespace javan::downloads {
constexpr bool IsEligibleUrl(std::wstring_view url) {
    // Only canonical HTTP(S) URLs from CEF. Do not forward embedded credentials.
    const size_t start = url.starts_with(L"https://") ? 8 : url.starts_with(L"http://") ? 7 : 0;
    if (!start || url.size() <= start || url.size() > 30000) return false;
    for (wchar_t ch : url)
        if (ch <= 32 || ch == L'"' || ch == L'\\' || ch == 127) return false;
    const auto end = url.find_first_of(L"/?#", start);
    return end != start && url.find(L'@', start) >= end;
}
bool TryExternalDownload(const std::wstring& url);
}
