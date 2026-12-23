// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "plugins/VPXPlugin.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cwchar>

namespace {
using Clock = std::chrono::steady_clock;
constexpr wchar_t windowClass[] = L"VPXPlungerIndicatorOverlay";
constexpr wchar_t windowTitle[] = L"VPX Plunger Indicator";
constexpr std::uint16_t plungerPositionMask = 1;

MSGPI_INT_VAL_SETTING(horizontal, "X", "Horizontal position (%)", "0 is left and 100 is right", true, 0, 100, 96);
MSGPI_INT_VAL_SETTING(vertical, "Y", "Vertical position (%)", "0 is top and 100 is bottom", true, 0, 100, 88);
MSGPI_INT_VAL_SETTING(length, "Size", "Bar length (%)", "Percentage of the shorter edge of the playfield window", true, 3, 30, 11);
MSGPI_BOOL_VAL_SETTING(preview, "Preview", "Preview position", "Hold the bar at 65% while adjusting its position", true, false);

BOOL CALLBACK FindPlayfield(HWND window, LPARAM result) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(window))
        return TRUE;
    wchar_t title[128]{};
    GetWindowTextW(window, title, static_cast<int>(std::size(title)));
    constexpr wchar_t playerTitle[] = L"Visual Pinball Player";
    if (std::wcsncmp(title, playerTitle, std::size(playerTitle) - 1) != 0)
        return TRUE;
    *reinterpret_cast<HWND*>(result) = window;
    return FALSE;
}

LRESULT CALLBACK OverlayWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_MOUSEACTIVATE)
        return MA_NOACTIVATE;
    if (message == WM_NCHITTEST)
        return HTTRANSPARENT;
    return DefWindowProcW(window, message, wParam, lParam);
}

struct Meter {
    int x, y, width, height, fill;
    bool operator==(const Meter&) const = default;
};

int TrackInset(int width) {
    return std::max(2, width / 7);
}

void DrawMeter(const Meter& meter, std::uint32_t* pixels) {
    const int inset = TrackInset(meter.width);
    const int trackHeight = meter.height - 2 * inset;
    const int radius = std::max(2, meter.width / 4);
    for (int y = 0; y < meter.height; ++y) {
        for (int x = 0; x < meter.width; ++x) {
            // Mirror the corner mask across the bar so the outline stays symmetric.
            const int dx = std::max(0, radius - std::min(x, meter.width - 1 - x));
            const int dy = std::max(0, radius - std::min(y, meter.height - 1 - y));
            std::uint32_t color = 0;
            if (dx * dx + dy * dy <= radius * radius + 1) {
                color = 0xff78858d;
                if (x >= inset && x < meter.width - inset && y >= inset && y < meter.height - inset) {
                    const int fromBottom = meter.height - inset - 1 - y;
                    const bool filled = fromBottom < meter.fill;
                    const bool tick = fromBottom == trackHeight / 4 || fromBottom == trackHeight / 2 ||
                        fromBottom == 3 * trackHeight / 4;
                    color = filled ? (tick ? 0xffb2f9ff : 0xff60dfef) : (tick ? 0xff4a565e : 0xff141c24);
                } else if (dx * dx + dy * dy < (radius - 1) * (radius - 1) &&
                    x > 0 && x < meter.width - 1 && y > 0 && y < meter.height - 1) {
                    color = 0xff0a0e12;
                }
            }
            *pixels++ = color;
        }
    }
}

class Overlay {
public:
    void Show(float position) {
        if (!IsWindow(playfield_)) {
            playfield_ = nullptr;
            EnumWindows(FindPlayfield, reinterpret_cast<LPARAM>(&playfield_));
        }
        RECT client{};
        POINT origin{};
        if (!playfield_ || !IsWindowVisible(playfield_) || IsIconic(playfield_) ||
            !GetClientRect(playfield_, &client) || !ClientToScreen(playfield_, &origin) ||
            client.right < 32 || client.bottom < 32) {
            Hide();
            return;
        }

        const int clientWidth = client.right;
        const int clientHeight = client.bottom;
        const int shortEdge = std::min(clientWidth, clientHeight);
        const int height = std::max(24, shortEdge * std::clamp(length_Val, 3, 30) / 100);
        const int width = std::clamp(height / 8, 10, 48);
        const int x = clientWidth * std::clamp(horizontal_Val, 0, 100) / 100 - width / 2;
        const int y = clientHeight * std::clamp(vertical_Val, 0, 100) / 100 - height / 2;
        const int trackHeight = height - 2 * TrackInset(width);
        const Meter meter{
            origin.x + std::clamp(x, 0, clientWidth - width),
            origin.y + std::clamp(y, 0, clientHeight - height),
            width, height, static_cast<int>(std::lround(position * trackHeight))
        };

        if (!IsWindow(window_) && !Open())
            return;
        if (meter != lastMeter_) {
            if (!Paint(meter))
                return;
            lastMeter_ = meter;
        }
        if (!visible_)
            visible_ = SetWindowPos(window_, nullptr, 0, 0, 0, 0,
                SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW) != FALSE;
    }

    void Hide() {
        if (visible_ && IsWindow(window_))
            ShowWindow(window_, SW_HIDE);
        visible_ = false;
    }

    void Close() {
        if (IsWindow(window_))
            DestroyWindow(window_);
        if (instance_)
            UnregisterClassW(windowClass, instance_);
        *this = {};
    }

private:
    bool Open() {
        if (!instance_) {
            HMODULE module = nullptr;
            if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&windowClass), &module))
                return false;
            WNDCLASSW definition{};
            definition.hInstance = module;
            definition.lpfnWndProc = OverlayWindowProc;
            definition.lpszClassName = windowClass;
            if (!RegisterClassW(&definition))
                return false;
            instance_ = module;
        }
        // Ownership keeps the bar with VPX's playfield in the window stacking order.
        window_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
            windowClass, windowTitle, WS_POPUP, 0, 0, 0, 0, playfield_, nullptr, instance_, nullptr);
        visible_ = false;
        lastMeter_ = {};
        return window_ != nullptr;
    }

    bool Paint(const Meter& meter) const {
        const HDC drawing = CreateCompatibleDC(nullptr);
        if (!drawing)
            return false;
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = meter.width;
        info.bmiHeader.biHeight = -meter.height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* pixels = nullptr;
        const HBITMAP bitmap = CreateDIBSection(drawing, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        bool painted = false;
        if (bitmap) {
            DrawMeter(meter, static_cast<std::uint32_t*>(pixels));
            const HGDIOBJ previous = SelectObject(drawing, bitmap);
            if (previous && previous != HGDI_ERROR) {
                POINT destination{meter.x, meter.y};
                SIZE size{meter.width, meter.height};
                POINT source{};
                BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
                painted = UpdateLayeredWindow(window_, nullptr, &destination, &size, drawing, &source, 0, &blend, ULW_ALPHA) != FALSE;
                SelectObject(drawing, previous);
            }
            DeleteObject(bitmap);
        }
        DeleteDC(drawing);
        return painted;
    }

    HWND playfield_ = nullptr;
    HWND window_ = nullptr;
    HINSTANCE instance_ = nullptr;
    bool visible_ = false;
    Meter lastMeter_{};
};

const MsgPluginAPI* messages = nullptr;
VPXPluginAPI* vpx = nullptr;
bool playing = false;
Clock::time_point nextFrame;
Overlay overlay;

void MSGPIAPI OnGameStart(unsigned, void*, void*) {
    playing = true;
    nextFrame = {};
}

void MSGPIAPI OnGameEnd(unsigned, void*, void*) {
    playing = false;
    overlay.Close();
}

void MSGPIAPI OnFrame(unsigned, void*, void*) {
    const auto now = Clock::now();
    if (!playing || now < nextFrame)
        return;
    nextFrame = now + std::chrono::milliseconds(16);

    VPXInputState input{};
    input.stateMask = plungerPositionMask;
    vpx->GetInputState(&input);
    if (preview_Val) {
        overlay.Show(0.65f);
    } else if ((input.stateMask & plungerPositionMask) && std::isfinite(input.plungerPosition)) {
        overlay.Show(std::clamp(input.plungerPosition, 0.0f, 1.0f));
    } else {
        overlay.Hide();
    }
}

struct Subscription {
    const char* event;
    msgpi_msg_callback callback;
    unsigned id = 0;
};

Subscription subscriptions[]{
    {VPXPI_EVT_ON_GAME_START, OnGameStart},
    {VPXPI_EVT_ON_GAME_END, OnGameEnd},
    {VPXPI_EVT_ON_PREPARE_FRAME, OnFrame},
};
}

MSGPI_EXPORT void MSGPIAPI PlungerIndicatorPluginLoad(unsigned endpoint, const MsgPluginAPI* api) {
    const auto apiId = api->GetMsgID(VPXPI_NAMESPACE, VPXPI_MSG_GET_API);
    api->BroadcastMsg(endpoint, apiId, &vpx);
    api->ReleaseMsgID(apiId);
    if (!vpx || vpx->version != 1 || !vpx->GetInputState)
        return;

    messages = api;
    for (auto* setting : {&horizontal, &vertical, &length, &preview})
        api->RegisterSetting(endpoint, setting);
    for (auto& subscription : subscriptions) {
        subscription.id = api->GetMsgID(VPXPI_NAMESPACE, subscription.event);
        api->SubscribeMsg(endpoint, subscription.id, subscription.callback, nullptr);
    }
}

MSGPI_EXPORT void MSGPIAPI PlungerIndicatorPluginUnload() {
    if (messages) {
        OnGameEnd(0, nullptr, nullptr);
        for (const auto& subscription : subscriptions) {
            messages->UnsubscribeMsg(subscription.id, subscription.callback, nullptr);
            messages->ReleaseMsgID(subscription.id);
        }
    }
    messages = nullptr;
    vpx = nullptr;
}
