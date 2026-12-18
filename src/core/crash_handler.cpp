#include "core/crash_handler.h"
#include <windows.h>
#include <dbghelp.h>
#include <cwchar>
namespace {
wchar_t dump_dir[32768]{};
LONG WINAPI WriteDump(EXCEPTION_POINTERS* exception) {
    SYSTEMTIME now{};
    GetSystemTime(&now);
    wchar_t name[32768]{};
    if (swprintf_s(name, L"%ls\\%04u%02u%02u-%02u%02u%02u-%03u-%lu.dmp",
        dump_dir, now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
        now.wSecond, now.wMilliseconds, GetCurrentProcessId()) < 0)
        return EXCEPTION_CONTINUE_SEARCH;
    HANDLE file = CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION info{GetCurrentThreadId(), exception, FALSE};
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file,
            MiniDumpNormal, exception ? &info : nullptr, nullptr, nullptr);
        CloseHandle(file);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
}
namespace javan::core {
bool InstallCrashHandler(const std::filesystem::path& data_dir) {
    std::error_code ec;
    const auto dir = data_dir / L"logs" / L"crashes";
    std::filesystem::create_directories(dir, ec);
    if (ec || dir.native().size() >= 32000) return false;
    if (wcscpy_s(dump_dir, dir.c_str()) != 0) return false;
    SetUnhandledExceptionFilter(WriteDump);
    return true;
}
}
