#include "desktop.h"
#include <commdlg.h>
#include <shellapi.h>
#include <windowsx.h>
#include <objidl.h>
using std::min;
using std::max;
#include <gdiplus.h>
#include <shlobj.h>
#include <filesystem>
#include <memory>

namespace {
void Error(const wchar_t* text) {
    MessageBoxW(nullptr, text, L"Javan Browser", MB_ICONERROR | MB_RTLREADING);
}
struct Selection {
    Frame& still;
    POINT start{};
    RECT rect{};
    bool dragging = false;
    bool accepted = false;
};

LRESULT CALLBACK CutProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto state = reinterpret_cast<Selection*>(GetWindowLongPtrW(wnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        state = static_cast<Selection*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(wnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }
    if (!state) return DefWindowProcW(wnd, msg, wp, lp);
    const LONG x = std::clamp<LONG>(GET_X_LPARAM(lp), 0, state->still.w);
    const LONG y = std::clamp<LONG>(GET_Y_LPARAM(lp), 0, state->still.h);
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        auto dc = BeginPaint(wnd, &ps);
        const auto& r = ps.rcPaint;
        BitBlt(dc, r.left, r.top, r.right-r.left, r.bottom-r.top,
               state->still.dc(), r.left, r.top, SRCCOPY);
        if (state->dragging) {
            auto brush = CreateSolidBrush(RGB(0,225,164));
            auto border = state->rect;
            FrameRect(dc, &border, brush);
            InflateRect(&border, 1, 1);
            FrameRect(dc, &border, brush);
            DeleteObject(brush);
        } else {
            auto font = CreateFontW(-22,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Segoe UI");
            auto prev = SelectObject(dc, font);
            SetBkColor(dc, RGB(7,56,47));
            SetTextColor(dc, RGB(245,255,250));
            const wchar_t* hint = L"   محدوده را با ماوس انتخاب کنید     |     لغو با Esc   ";
            TextOutW(dc, 30, 30, hint, lstrlenW(hint));
            SelectObject(dc, prev);
            DeleteObject(font);
        }
        EndPaint(wnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        state->start = {x, y};
        state->rect = {x,y,x,y};
        state->dragging = true;
        SetCapture(wnd);
        InvalidateRect(wnd, nullptr, FALSE);
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
        if (!state->dragging) return 0;
        state->rect = {std::min(state->start.x,x), std::min(state->start.y,y),
                       std::max(state->start.x,x), std::max(state->start.y,y)};
        if (msg == WM_LBUTTONUP) {
            state->dragging = false;
            ReleaseCapture();
            state->accepted = state->rect.right > state->rect.left && state->rect.bottom > state->rect.top;
            if (state->accepted) DestroyWindow(wnd);
        }
        if (IsWindow(wnd)) InvalidateRect(wnd, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN:
        if (wp != VK_ESCAPE) break;
        [[fallthrough]];
    case WM_RBUTTONDOWN:
    case WM_CLOSE:
        DestroyWindow(wnd);
        return 0;
    case WM_ACTIVATEAPP:
        if (!wp) PostMessageW(wnd, WM_CLOSE, 0, 0);
        return 0;
    }
    return DefWindowProcW(wnd, msg, wp, lp);
}

bool SelectRegion(HWND owner, RECT monitor, Selection& state) {
    WNDCLASSW cls{};
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpfnWndProc = CutProc;
    cls.lpszClassName = L"JavanPhotoCrop";
    cls.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    RegisterClassW(&cls);
    HWND wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, cls.lpszClassName, L"Javan Browser",
        WS_POPUP, monitor.left, monitor.top, state.still.w, state.still.h,
        nullptr, nullptr, cls.hInstance, &state);
    if (!wnd) return false;
    ShowWindow(wnd, SW_SHOW);
    SetForegroundWindow(wnd);
    SetTimer(wnd, 1, 200, nullptr);
    MSG message{};
    while (IsWindow(wnd) && IsWindow(owner) && GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (IsWindow(wnd)) DestroyWindow(wnd);
    return state.accepted;
}

bool SavePng(Frame& image, const std::wstring& path) {
    Gdiplus::GdiplusStartupInput start;
    ULONG_PTR token{};
    if (Gdiplus::GdiplusStartup(&token,&start,nullptr) != Gdiplus::Ok) return false;
    const CLSID png = {0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    bool ok;
    {
        Gdiplus::Bitmap bitmap(image.bitmap(), nullptr);
        ok = bitmap.Save(path.c_str(), &png, nullptr) == Gdiplus::Ok;
    }
    Gdiplus::GdiplusShutdown(token);
    return ok;
}

std::wstring ChooseFile(HWND owner, bool video) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t file[32768] = {};
    const wchar_t* ext = video ? L"mp4" : L"png";
    swprintf_s(file, L"Javan-%04d%02d%02d-%02d%02d%02d.%s",now.wYear,now.wMonth,now.wDay,
               now.wHour,now.wMinute,now.wSecond,ext);
    wchar_t start[MAX_PATH]{};
    SHGetFolderPathW(nullptr, video ? CSIDL_MYVIDEO : CSIDL_MYPICTURES, nullptr, 0, start);
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrTitle = video ? L"ذخیره و شروع ضبط مانیتور بدون صدا" : L"ذخیره عکس";
    dialog.lpstrFile = file;
    dialog.nMaxFile = static_cast<DWORD>(std::size(file));
    dialog.lpstrInitialDir = start;
    dialog.lpstrFilter = video ? L"MP4\0*.mp4\0" : L"PNG\0*.png\0";
    dialog.lpstrDefExt = ext;
    dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&dialog)) return {};
    if (_wcsicmp(std::filesystem::path(file).extension().c_str(), video ? L".mp4" : L".png")) {
        Error(L"پسوند فایل را تغییر ندهید.");
        return {};
    }
    return file;
}

int Run() {
    int argc = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!args) return 2;
    if (argc == 2 && !wcscmp(args[1], L"--self-test")) {
        LocalFree(args);
        Frame sample(320, 240);
        if (!sample.pixels) return 3;
        memset(sample.pixels, 0x71, 320*240*4);
        sample.Deselect();
        return SavePng(sample, L"test-still.png") &&
               RecordMonitor(nullptr, {0,0,320,240}, L"test-video.mp4", true) ? 0 : 4;
    }
    if (argc != 4) { LocalFree(args); return 2; }
    std::wstring mode = args[1];
    HWND owner = reinterpret_cast<HWND>(_wcstoui64(args[2],nullptr,10));
    auto pid = wcstoul(args[3], nullptr, 10);
    LocalFree(args);
    DWORD actual{};
    GetWindowThreadProcessId(owner, &actual);
    if (!pid || actual != pid || !IsWindowVisible(owner)) return 2;
    MONITORINFO m{};
    m.cbSize = sizeof(m);
    if (!GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &m)) return 2;
    const auto rect = m.rcMonitor;
    const bool video = mode == L"record";
    if (!video && mode != L"crop" && mode != L"screen") return 2;
    if (video) {
        auto lock = CreateMutexW(nullptr, FALSE, L"Local\\JavanMonitorRecorder");
        if (!lock || GetLastError() == ERROR_ALREADY_EXISTS) {
            Error(L"ضبط فعال است. برای پایان از دکمه توقف استفاده کنید.");
            return 1;
        }
        if (MessageBoxW(owner, L"همهٔ پنجره‌های قابل مشاهده روی مانیتور مرورگر، بدون صدا ضبط می‌شوند. "
            L"اطلاعات خصوصی را ببندید و رضایت افراد را بگیرید. پس از انتخاب مسیر، ضبط شروع می‌شود.",
            L"Javan Browser  |  ضبط صفحه", MB_OKCANCEL | MB_ICONINFORMATION | MB_RTLREADING |
            MB_DEFBUTTON2) != IDOK) return 0;
    }
    std::unique_ptr<Frame> still;
    if (!video) {
        still = std::make_unique<Frame>(rect.right-rect.left, rect.bottom-rect.top);
        if (!still->Grab(rect, false)) { Error(L"گرفتن تصویر ممکن نشد."); return 1; }
        if (mode == L"crop") {
            Selection choice{*still};
            if (!SelectRegion(owner, rect, choice)) return 0;
            const auto cut = choice.rect;
            auto region = std::make_unique<Frame>(cut.right-cut.left, cut.bottom-cut.top);
            if (!region->pixels || !BitBlt(region->dc(),0,0,region->w,region->h,still->dc(),
                                            cut.left,cut.top,SRCCOPY)) return 1;
            still = std::move(region);
        }
        still->Deselect();
    }
    const auto path = ChooseFile(owner, video);
    if (path.empty() || !IsWindow(owner)) return 0;
    const auto temp = path + L"." + std::to_wstring(GetCurrentProcessId()) + (video ? L".tmp.mp4" : L".tmp.png");
    if (GetFileAttributesW(temp.c_str()) != INVALID_FILE_ATTRIBUTES) return 1;
    if (!(video ? RecordMonitor(owner,rect,temp,false) : SavePng(*still,temp))) {
        DeleteFileW(temp.c_str());
        Error(video ? L"ضبط انجام نشد. فضای دیسک و نصب Media Feature Pack ویندوز را بررسی کنید."
                    : L"ذخیره تصویر ممکن نشد.");
        return 1;
    }
    if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        Error((L"فایل با نام موقت ذخیره شد.\n" + temp).c_str());
        return 1;
    }
    return 0;
}
}  // namespace

int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const auto hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const int result = Run();
    if (SUCCEEDED(hr)) CoUninitialize();
    return result;
}
