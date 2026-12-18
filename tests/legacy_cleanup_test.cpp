#include "profiles/legacy_cleanup.h"
#include <cassert>
#include <chrono>
#include <fstream>

int main() {
    namespace fs = std::filesystem;
    using legacy_cleanup::IsCustomerFolder;
    assert(IsCustomerFolder(L"customer_123456"));
    for (auto name : {L"customer_", L"customer_admin", L"customer_23.bak", L"../customer_1"})
        assert(!IsCustomerFolder(name));
    auto base = fs::temp_directory_path() /
        ("jb-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    assert(fs::create_directory(base));
    auto root = base / "CustomerSessions";
    fs::create_directories(root / "customer_123" / "store");
    std::ofstream(root / "customer_123" / "store" / "cookies") << "test";
    fs::create_directories(root / "customer_admin");
    std::ofstream(root / "customer_55") << "keep";
    fs::create_directories(base / "outside");
    std::ofstream(base / "outside" / "private") << "keep";
    std::error_code ec;
    fs::create_directory_symlink(base / "outside", root / "customer_77", ec);
    legacy_cleanup::Cleanup(root);
    legacy_cleanup::Cleanup(root);
    assert(!fs::exists(root / "customer_123"));
    assert(fs::exists(root / "customer_admin"));
    assert(fs::exists(root / "customer_55"));
    assert(fs::exists(base / "outside" / "private"));
    if (!ec) assert(fs::is_symlink(root / "customer_77"));
    fs::remove_all(base);
}
