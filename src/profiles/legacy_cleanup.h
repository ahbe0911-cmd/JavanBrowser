#pragma once
#include <filesystem>
#include <string>
#ifdef _WIN32
#include <windows.h>
#endif

namespace legacy_cleanup {
namespace fs = std::filesystem;

inline bool IsCustomerFolder(const std::wstring& name) {
    constexpr size_t prefix = 9;
    return name.starts_with(L"customer_") && name.size() > prefix &&
           name.size() <= prefix + 20 &&
           name.find_first_not_of(L"0123456789", prefix) == std::wstring::npos;
}

inline bool Plain(const fs::path& path) {
#ifdef _WIN32
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
           !(attributes & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    std::error_code ec;
    return !fs::is_symlink(fs::symlink_status(path, ec)) && !ec;
#endif
}

// Never follow junctions, mount points or symbolic links in a legacy profile.
inline void RemoveTree(const fs::path& path, unsigned depth = 0) {
    if (depth > 64 || !Plain(path)) return;
    std::error_code ec;
    if (fs::is_directory(path, ec)) {
        for (fs::directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec))
            RemoveTree(it->path(), depth + 1);
    }
    if (!ec) fs::remove(path, ec);
}

inline void Cleanup(const fs::path& root) {
    std::error_code ec;
    if (!Plain(root) || !fs::is_directory(root, ec)) return;
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code status;
        if (IsCustomerFolder(it->path().filename().wstring()) && Plain(it->path()) &&
            it->is_directory(status)) RemoveTree(it->path());
    }
}
}  // namespace legacy_cleanup
