#pragma once

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "video.hpp"

#include <chrono>
#include <cstdint>

class Bus;

class Win32Window
{
public:
    explicit Win32Window(Bus &bus);
    ~Win32Window();

    bool create();
    bool is_open() const { return open_; }
    bool process_events();
    void wait_for_vblank();
    void render_vblank_frame();
    uint16_t current_scanline() const;

private:
    static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT handle_message(UINT message, WPARAM wparam, LPARAM lparam);
    void pump_messages();
    void paint(HDC device_context);
    void update_key(WPARAM key, bool pressed);

    Bus &bus_;
    HWND window_ = nullptr;
    bool open_ = false;
    bool unsupported_mode_active_ = false;
    uint16_t pressed_keys_ = 0;
    uint16_t last_unsupported_dispcnt_ = 0;
    Mode3Frame frame_{};
    std::chrono::steady_clock::time_point epoch_{};
};

#endif
