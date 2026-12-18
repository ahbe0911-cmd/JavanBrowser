#include "extensions/profile.h"
#include <cassert>
int main() {
    using namespace extension_space;
    const std::wstring id = L"f10a384c112348329158617ff69121af";
    const std::wstring flag(prefix);
    assert(ParseId(flag + id) == id);
    for (auto value : {L"", L"..", L"../UserData", L"C:\\Temp", L"Default",
                       L"f10a384c112348329158617ff69121a/", L"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaX"})
        assert(ParseId(flag + value).empty());
    assert(ParseId(flag + id + L"0").empty());
    assert(ParseId(id).empty());
}
