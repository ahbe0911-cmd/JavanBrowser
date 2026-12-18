#include "extensions/launcher.h"
#include <iostream>
struct Search {
    DWORD pid;
    HWND found;
};

static BOOL CALLBACK FindManager(HWND window, LPARAM value) {
    auto& search = *reinterpret_cast<Search*>(value);
    DWORD pid{};
    GetWindowThreadProcessId(window, &pid);
    if (pid != search.pid || !IsWindowVisible(window)) return TRUE;
    wchar_t title[512]{};
    GetWindowTextW(window, title, 512);
    if (!std::wstring_view(title).starts_with(L"Javan Extensions | Extensions")) return TRUE;
    search.found = window;
    return FALSE;
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    extension_space::Launcher launcher;
    std::filesystem::path previous;
    for (int pass = 0; pass < 2; ++pass) {
        if (!launcher.Launch(argv[1])) return 2;
        auto root = launcher.Directory();
        if (root.empty() || root == previous) return 3;
        previous = root;
        Search search{GetProcessId(launcher.Process()), nullptr};
        for (int i = 0; i < 90 && !search.found; ++i) {
            if (WaitForSingleObject(launcher.Process(), 500) != WAIT_TIMEOUT) return 4;
            EnumWindows(FindManager, reinterpret_cast<LPARAM>(&search));
        }
        if (!search.found || !std::filesystem::exists(root / "Profile")) return 5;
        std::cout << "Chrome extensions manager loaded with a fresh profile" << std::endl;
        if (pass == 0) {
            PostMessageW(search.found, WM_CLOSE, 0, 0);
            if (WaitForSingleObject(launcher.Process(), 20000) != WAIT_OBJECT_0) return 6;
            for (int i = 0; i < 70 && std::filesystem::exists(root); ++i) Sleep(100);
            if (std::filesystem::exists(root)) return 7;
        }
        // The second pass simulates ending the customer session with the window open.
        launcher.Stop();
        if (std::filesystem::exists(root)) return 8;
        std::cout << "Profile cleanup verified on pass " << pass + 1 << std::endl;
    }
    return 0;
}
