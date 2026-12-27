#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// A selected, bottom-up DIB, suitable for GDI and Media Foundation RGB32.
class Frame {
    HDC dc_ = CreateCompatibleDC(nullptr);
    HBITMAP image_ = nullptr;
    HGDIOBJ old_ = nullptr;
public:
    BYTE* pixels = nullptr;
    int w, h;
    Frame(int width, int height) : w(width), h(height) {
        if (!dc_ || w < 1 || h < 1 || static_cast<long long>(w) * h > 64000000) return;
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* data = nullptr;
        image_ = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &data, nullptr, 0);
        if (!image_) return;
        old_ = SelectObject(dc_, image_);
        if (old_) pixels = static_cast<BYTE*>(data);
        SetStretchBltMode(dc_, COLORONCOLOR);
    }
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;
    ~Frame() {
        if (old_) SelectObject(dc_, old_);
        if (image_) DeleteObject(image_);
        if (dc_) DeleteDC(dc_);
    }
    HDC dc() const { return dc_; }
    void Deselect() { if (old_) { SelectObject(dc_,old_); old_ = nullptr; } }
    HBITMAP bitmap() const { return image_; }
    bool Grab(RECT r, bool cursor) {
        if (!pixels) return false;
        HDC source = GetDC(nullptr);
        if (!source) return false;
        const int sw = r.right-r.left, sh = r.bottom-r.top;
        const BOOL ok = (w == sw && h == sh)
            ? BitBlt(dc_, 0, 0, w, h, source, r.left, r.top, SRCCOPY | CAPTUREBLT)
            : StretchBlt(dc_, 0, 0, w, h, source, r.left, r.top, sw, sh, SRCCOPY);
        ReleaseDC(nullptr, source);
        if (ok && cursor) {
            CURSORINFO c{};
            c.cbSize = sizeof(c);
            if (GetCursorInfo(&c) && c.flags == CURSOR_SHOWING && PtInRect(&r, c.ptScreenPos)) {
                DrawIconEx(dc_, MulDiv(c.ptScreenPos.x-r.left,w,sw),
                    MulDiv(c.ptScreenPos.y-r.top,h,sh), c.hCursor, 0, 0, 0, nullptr, DI_NORMAL);
            }
        }
        GdiFlush();
        return ok != FALSE;
    }
};
bool RecordMonitor(HWND owner, RECT bounds, const std::wstring& filename, bool synthetic);
