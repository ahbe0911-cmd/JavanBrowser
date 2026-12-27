#include "desktop.h"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <atomic>
#include <chrono>
#include <thread>

namespace {
using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;
constexpr UINT32 kFps = 20;
constexpr LONGLONG kFrameTicks = 10000000 / kFps;
constexpr UINT kFinished = WM_APP + 5;
constexpr int kStop = 88;

struct Recorder {
    HWND owner = nullptr;
    HWND panel = nullptr;
    HWND button = nullptr;
    std::atomic_bool stop{false};
    std::atomic_bool ready{false};
    bool success = false;
    ULONGLONG start = 0;
};

#define CHECK_HR(expr) do { if (FAILED(expr)) return false; } while (false)

bool Configure(IMFMediaType* type, GUID codec, UINT32 w, UINT32 h) {
    CHECK_HR(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
    CHECK_HR(type->SetGUID(MF_MT_SUBTYPE, codec));
    CHECK_HR(type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive));
    CHECK_HR(MFSetAttributeSize(type, MF_MT_FRAME_SIZE, w, h));
    CHECK_HR(MFSetAttributeRatio(type, MF_MT_FRAME_RATE, kFps, 1));
    CHECK_HR(MFSetAttributeRatio(type, MF_MT_PIXEL_ASPECT_RATIO, 1, 1));
    return true;
}

bool SendFrame(IMFSinkWriter* writer, DWORD stream, const Frame& frame, LONGLONG time) {
    ComPtr<IMFMediaBuffer> buffer;
    ComPtr<IMFSample> sample;
    const DWORD bytes = frame.w*frame.h*4;
    CHECK_HR(MFCreateMemoryBuffer(bytes,&buffer));
    BYTE* dest = nullptr;
    CHECK_HR(buffer->Lock(&dest,nullptr,nullptr));
    memcpy(dest,frame.pixels,bytes);
    CHECK_HR(buffer->Unlock());
    CHECK_HR(buffer->SetCurrentLength(bytes));
    CHECK_HR(MFCreateSample(&sample));
    CHECK_HR(sample->AddBuffer(buffer.Get()));
    CHECK_HR(sample->SetSampleTime(time));
    CHECK_HR(sample->SetSampleDuration(kFrameTicks));
    CHECK_HR(writer->WriteSample(stream,sample.Get()));
    return true;
}

bool Encode(Recorder& state, RECT rect, const std::wstring& filename, bool synthetic) {
    const int sw = rect.right-rect.left, sh = rect.bottom-rect.top;
    if (sw <= 0 || sh <= 0) return false;
    const double scale = std::min({1.0,1920.0/sw,1080.0/sh});
    const int w = static_cast<int>(sw*scale) & ~1;
    const int h = static_cast<int>(sh*scale) & ~1;
    Frame frame(w,h);
    if (!frame.pixels) return false;
    ComPtr<IMFAttributes> attrs;
    ComPtr<IMFSinkWriter> writer;
    ComPtr<IMFMediaType> out,in;
    DWORD stream = 0;
    CHECK_HR(MFCreateAttributes(&attrs,1));
    CHECK_HR(attrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS,TRUE));
    CHECK_HR(MFCreateSinkWriterFromURL(filename.c_str(),nullptr,attrs.Get(),&writer));
    CHECK_HR(MFCreateMediaType(&out));
    if (!Configure(out.Get(),MFVideoFormat_H264,w,h)) return false;
    CHECK_HR(out->SetUINT32(MF_MT_AVG_BITRATE,5000000));
    CHECK_HR(writer->AddStream(out.Get(),&stream));
    CHECK_HR(MFCreateMediaType(&in));
    if (!Configure(in.Get(),MFVideoFormat_RGB32,w,h)) return false;
    CHECK_HR(in->SetUINT32(MF_MT_DEFAULT_STRIDE,static_cast<UINT32>(-4*w)));
    CHECK_HR(writer->SetInputMediaType(stream,in.Get(),nullptr));
    CHECK_HR(writer->BeginWriting());
    const auto zero = Clock::now();
    state.ready = true;
    LONGLONG index = 0;
    bool ok = true;
    while (!state.stop && (!synthetic || index < kFps)) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-zero).count()/100;
        // Never queue a backlog if the encoder falls behind.
        if (!synthetic) index = std::max<LONGLONG>(index,elapsed/kFrameTicks);
        if (synthetic) memset(frame.pixels,static_cast<int>(index * 10),w*h*4);
        else if (!IsWindow(state.owner) || state.stop) break;
        else if (!frame.Grab(rect, true)) { ok = false; break; }
        if (!SendFrame(writer.Get(),stream,frame,index*kFrameTicks)) { ok = false; break; }
        ++index;
        if (!synthetic)
            std::this_thread::sleep_until(zero + std::chrono::nanoseconds(index*kFrameTicks*100));
    }
    const HRESULT finalized = writer->Finalize();
    return ok && index > 0 && SUCCEEDED(finalized);
}
#undef CHECK_HR

bool RunEncoder(Recorder& state, RECT bounds, const std::wstring& path, bool test) {
    if (FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) return false;
    bool success = false;
    if (SUCCEEDED(MFStartup(MF_VERSION))) {
        success = Encode(state,bounds,path,test);
        MFShutdown();
    }
    CoUninitialize();
    return success;
}

LRESULT CALLBACK StopProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto state = reinterpret_cast<Recorder*>(GetWindowLongPtrW(wnd,GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        state = static_cast<Recorder*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(state));
    }
    if (!state) return DefWindowProcW(wnd,msg,wp,lp);
    if (msg == kFinished) {
        DestroyWindow(wnd);
        return 0;
    }
    if (msg == WM_CLOSE || msg == WM_DISPLAYCHANGE || msg == WM_HOTKEY || (msg == WM_COMMAND && LOWORD(wp)==kStop) ||
        (msg == WM_TIMER && !IsWindow(state->owner))) {
        if (!state->stop.exchange(true)) {
            EnableWindow(state->button,FALSE);
            SetWindowTextW(state->button,L"ذخیره فیلم…");
        }
        return 0;
    }
    if (msg == WM_TIMER && state->ready && !state->stop) {
        if (!state->start) state->start = GetTickCount64();
        auto seconds = (GetTickCount64()-state->start)/1000;
        wchar_t label[96]{};
        swprintf_s(label, L"●  توقف ضبط    %02llu:%02llu", seconds/60, seconds%60);
        SetWindowTextW(state->button,label);
        return 0;
    }
    return DefWindowProcW(wnd,msg,wp,lp);
}
}  // namespace

bool RecordMonitor(HWND owner, RECT bounds, const std::wstring& filename, bool synthetic) {
    Recorder state;
    state.owner = owner;
    HFONT font = nullptr;
    HBRUSH red = nullptr;
    if (!synthetic) {
        WNDCLASSW cls{};
        cls.lpfnWndProc = StopProc;
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpszClassName = L"JavanRecordingIndicator";
        cls.hCursor = LoadCursorW(nullptr,IDC_ARROW);
        cls.hbrBackground = red = CreateSolidBrush(RGB(205,24,52));
        RegisterClassW(&cls);
        state.panel = CreateWindowExW(WS_EX_TOPMOST, cls.lpszClassName, L"Javan  |  Ctrl+Shift+F9",
            WS_POPUP | WS_CAPTION | WS_SYSMENU, bounds.left+16,bounds.top+16,265,105,
            nullptr,nullptr,cls.hInstance,&state);
        if (!state.panel) return false;
        const int dpi = static_cast<int>(GetDpiForWindow(state.panel));
        SetWindowPos(state.panel,HWND_TOPMOST,0,0,MulDiv(265,dpi,96),MulDiv(105,dpi,96),SWP_NOMOVE);
        RECT rc{};
        GetClientRect(state.panel,&rc);
        state.button = CreateWindowW(L"BUTTON",L"آماده‌سازی…",WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            5,5,rc.right-10,rc.bottom-10,state.panel,reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kStop)),cls.hInstance,nullptr);
        if (!state.button) { DestroyWindow(state.panel); return false; }
        font = CreateFontW(-MulDiv(19,dpi,96),0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Segoe UI");
        SendMessageW(state.button, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (!RegisterHotKey(state.panel,kStop,MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT,VK_F9))
            SetWindowTextW(state.panel,L"Javan Browser  |  ضبط صفحه");
        SetTimer(state.panel,1,200,nullptr);
        ShowWindow(state.panel,SW_SHOW);
        UpdateWindow(state.panel);
    }
    std::thread worker([&] {
        state.success = RunEncoder(state,bounds,filename,synthetic);
        if (!synthetic) PostMessageW(state.panel,kFinished,0,0);
    });
    if (!synthetic) {
        MSG m{};
        while (IsWindow(state.panel) && GetMessageW(&m,nullptr,0,0)>0) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        state.stop = true;
    }
    worker.join();
    if (font) DeleteObject(font);
    if (red) DeleteObject(red);
    return state.success;
}
