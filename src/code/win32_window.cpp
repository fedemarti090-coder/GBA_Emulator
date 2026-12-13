#include "win32_window.hpp"

#ifdef _WIN32

#include "bus.hpp"

#include <chrono>
#include <iostream>

namespace
{

    using Clock = std::chrono::steady_clock;

    Clock::duration frame_period()
    {
        return std::chrono::duration_cast<Clock::duration>(
            std::chrono::duration<double>(280896.0 / 16777216.0));
    }

    constexpr int kScale = 4;
    constexpr wchar_t kWindowClass[] = L"GBAEmulatorWindow";

} // namespace

Win32Window::Win32Window(Bus &bus) : bus_(bus)
{
}

Win32Window::~Win32Window()
{
    if (window_ != nullptr)
    {
        DestroyWindow(window_);
    }
}

bool Win32Window::create()
{
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = &Win32Window::window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    window_class.lpszClassName = kWindowClass;

    if (RegisterClassExW(&window_class) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        std::cerr << "[ERR] registrazione classe Win32 fallita\n";
        return false;
    }

    constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT bounds{0, 0,
                static_cast<LONG>(GbaScreenWidth * kScale),
                static_cast<LONG>(GbaScreenHeight * kScale)};
    if (!AdjustWindowRect(&bounds, style, FALSE))
    {
        std::cerr << "[ERR] calcolo dimensioni finestra fallito\n";
        return false;
    }

    window_ = CreateWindowExW(
        0,
        kWindowClass,
        L"GBA Pong",
        style,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        bounds.right - bounds.left,
        bounds.bottom - bounds.top,
        nullptr,
        nullptr,
        instance,
        this);
    if (window_ == nullptr)
    {
        std::cerr << "[ERR] creazione finestra Win32 fallita\n";
        return false;
    }

    epoch_ = Clock::now();
    open_ = true;
    ShowWindow(window_, SW_SHOW);
    UpdateWindow(window_);
    return true;
}

LRESULT CALLBACK Win32Window::window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    Win32Window *self = reinterpret_cast<Win32Window *>(
        GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE)
    {
        const auto *create_data = reinterpret_cast<const CREATESTRUCTW *>(lparam);
        self = static_cast<Win32Window *>(create_data->lpCreateParams);
        self->window_ = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }

    if (self != nullptr)
    {
        return self->handle_message(message, wparam, lparam);
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

LRESULT Win32Window::handle_message(UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
    case WM_KEYDOWN:
        if (wparam == VK_ESCAPE)
        {
            DestroyWindow(window_);
            return 0;
        }
        update_key(wparam, true);
        return 0;
    case WM_KEYUP:
        update_key(wparam, false);
        return 0;
    case WM_KILLFOCUS:
        pressed_keys_ = 0;
        bus_.set_keys(pressed_keys_);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT paint_data{};
        HDC device_context = BeginPaint(window_, &paint_data);
        paint(device_context);
        EndPaint(window_, &paint_data);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(window_);
        return 0;
    case WM_DESTROY:
        open_ = false;
        window_ = nullptr;
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window_, message, wparam, lparam);
    }
}

void Win32Window::update_key(WPARAM key, bool pressed)
{
    uint16_t mask = 0;
    switch (key)
    {
    case VK_UP:
        mask = GbaKeys::Up;
        break;
    case VK_DOWN:
        mask = GbaKeys::Down;
        break;
    case VK_LEFT:
        mask = GbaKeys::Left;
        break;
    case VK_RIGHT:
        mask = GbaKeys::Right;
        break;
    case 'Z':
    case 'J':
        mask = GbaKeys::A;
        break;
    case 'X':
    case 'K':
        mask = GbaKeys::B;
        break;
    case VK_RETURN:
        mask = GbaKeys::Start;
        break;
    case VK_BACK:
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT:
        mask = GbaKeys::Select;
        break;
    default:
        return;
    }

    if (pressed)
    {
        pressed_keys_ |= mask;
    }
    else
    {
        pressed_keys_ &= static_cast<uint16_t>(~mask);
    }
    bus_.set_keys(pressed_keys_);
}

void Win32Window::pump_messages()
{
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
    {
        if (message.message == WM_QUIT)
        {
            open_ = false;
            break;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

bool Win32Window::process_events()
{
    pump_messages();
    return open_;
}

uint16_t Win32Window::current_scanline() const
{
    if (epoch_ == Clock::time_point{})
    {
        return 0;
    }

    const Clock::duration period = frame_period();
    const Clock::duration phase = (Clock::now() - epoch_) % period;
    const auto line = (phase.count() * 228) / period.count();
    return static_cast<uint16_t>(line);
}

void Win32Window::wait_for_vblank()
{
    if (!open_)
    {
        return;
    }

    const Clock::duration period = frame_period();
    const Clock::duration vblank_offset =
        std::chrono::duration_cast<Clock::duration>(period * (160.0 / 228.0));
    const auto now = Clock::now();
    const auto elapsed = now - epoch_;
    const auto frame_index = elapsed / period;
    auto target = epoch_ + period * frame_index + vblank_offset;
    if (target <= now)
    {
        target += period;
    }

    while (open_ && Clock::now() < target)
    {
        process_events();
        bus_.set_vcount(current_scanline());
        if (open_ && Clock::now() < target)
        {
            Sleep(1);
        }
    }
    process_events();
    if (!open_)
    {
        return;
    }

    bus_.set_vcount(160);
}

void Win32Window::render_vblank_frame()
{
    if (!open_)
    {
        return;
    }

    const auto render_started = Clock::now();
    const uint16_t dispcnt = bus_.read16(0x04000000u);
    if (!read_video_frame(bus_, frame_))
    {
        if (!unsupported_mode_active_ || dispcnt != last_unsupported_dispcnt_)
        {
            std::cerr << "[WARN] Modalita' video non supportata (DISPCNT=0x"
                      << std::hex << dispcnt << std::dec
                      << "); la finestra resta aperta, frame nero. Supportati Mode 0 e Mode 3.\n";
            unsupported_mode_active_ = true;
            last_unsupported_dispcnt_ = dispcnt;
            frame_.fill(0);
            InvalidateRect(window_, nullptr, FALSE);
            UpdateWindow(window_);
        }
        epoch_ += Clock::now() - render_started;
        return;
    }

    unsupported_mode_active_ = false;
    InvalidateRect(window_, nullptr, FALSE);
    UpdateWindow(window_);
    epoch_ += Clock::now() - render_started;
}

void Win32Window::paint(HDC device_context)
{
    RECT client{};
    GetClientRect(window_, &client);

    BITMAPINFO bitmap_info{};
    bitmap_info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmap_info.bmiHeader.biWidth = static_cast<LONG>(GbaScreenWidth);
    bitmap_info.bmiHeader.biHeight = -static_cast<LONG>(GbaScreenHeight);
    bitmap_info.bmiHeader.biPlanes = 1;
    bitmap_info.bmiHeader.biBitCount = 32;
    bitmap_info.bmiHeader.biCompression = BI_RGB;

    SetStretchBltMode(device_context, COLORONCOLOR);
    StretchDIBits(
        device_context,
        0,
        0,
        client.right - client.left,
        client.bottom - client.top,
        0,
        0,
        static_cast<int>(GbaScreenWidth),
        static_cast<int>(GbaScreenHeight),
        frame_.data(),
        &bitmap_info,
        DIB_RGB_COLORS,
        SRCCOPY);
}

#endif
