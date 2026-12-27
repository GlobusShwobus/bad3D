#pragma once
 
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <Windows.h>
#include <windowsx.h>

#include "Common/ViewPtr.h"
#include "Demo/Events.h"
#include "Demo/IScene.h"

class IWin32Window
{
public:

    IWin32Window() = default;
   
    virtual ~IWin32Window() {
        // detach shlong pointer so events don't run just incase
        if (mHwnd) {
            SetWindowLongPtrW(mHwnd, GWLP_USERDATA, 0);
            ::DestroyWindow(mHwnd);
        }
    }

    IWin32Window(const IWin32Window&) = delete;
    IWin32Window& operator=(const IWin32Window&) = delete;

protected:

    static bool RegisterWindowClass(WNDCLASSEXW info) noexcept
    {
        info.cbSize = sizeof(WNDCLASSEXW);
        info.lpfnWndProc = &IWin32Window::WndProc;

        return RegisterClassExW(&info) != 0
            || ::GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
    }

    bool Create(LPCWSTR className, HINSTANCE instance, LPCWSTR title,
        int x, int y, int window_width, int window_height) noexcept
    {
        if (mHwnd)
        {
            ::SetLastError(ERROR_ALREADY_INITIALIZED);
            return false;
        }

        mHwnd = CreateWindowExW(
            0,
            className,
            title,
            WS_OVERLAPPEDWINDOW,
            x, y, window_width, window_height,
            nullptr,
            nullptr,
            instance,
            this
        );

        return mHwnd != nullptr;
    }

    // destroys window and all context. returns true on success, false on failure. call GetLastError on failure.
    bool Destroy() noexcept {
        // mHwnd is cleared in WM_NCDESTROY

        if (mHwnd) {
            BOOL success = ::DestroyWindow(mHwnd);

            if (success) {
                mHwnd = nullptr;
                return true;
            }
            else {
                return false;
            }
        }

        return true;
    }

    void SetScene(IScene* scene)
    {
        if (mScene.Get() != scene) {
            mScene = ViewPtr{ scene };

            // The first WM_SIZE arrives during Create, so give a late scene the size now
            RECT rect{};
            if (scene && mHwnd && GetClientRect(mHwnd, &rect) && rect.right > 0 && rect.bottom > 0)
            {
                OnResize(rect.right, rect.bottom);
            }
        }
    }

    HWND GetHWND() const noexcept {
        return mHwnd;
    }

    virtual void OnEvent(const Event& event) {
        if (mScene)
            mScene->OnEvent(event);
    }

    virtual void OnResize(uint32_t width, uint32_t height) {
        if (mScene)
            mScene->OnResize(width, height);
    }

private:

    void EmitKey(WPARAM wParam, LPARAM lParam, bool down)
    {
        const Key key = TranslateKey(wParam, lParam);
        if (key == Key::Unknown)
            return;

        Event event{};
        event.type = down ? Event::Type::KEY_DOWN : Event::Type::KEY_UP;
        event.key = { key, down && (HIWORD(lParam) & KF_REPEAT) != 0 };
        OnEvent(event);
    }

    void EmitButton(MouseButton button, bool down, WPARAM wParam, LPARAM lParam)
    {
        // capture so a release outside the window is still delivered
        if (down)
            SetCapture(mHwnd);
        else if (!(wParam & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)))
            ReleaseCapture();

        Event event{};
        event.type = Event::Type::MOUSE_BUTTON;
        event.button = { button, down, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        OnEvent(event);
    }

    static Key Offset(Key first, WPARAM index) noexcept {
        return static_cast<Key>(static_cast<WPARAM>(first) + index);
    }

    static Key TranslateKey(WPARAM vk, LPARAM lParam) noexcept
    {
        const bool extended = (HIWORD(lParam) & KF_EXTENDED) != 0;

        if (vk >= 'A' && vk <= 'Z')               return Offset(Key::A, vk - 'A');
        if (vk >= '0' && vk <= '9')               return Offset(Key::Num0, vk - '0');
        if (vk >= VK_F1 && vk <= VK_F12)          return Offset(Key::F1, vk - VK_F1);
        if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return Offset(Key::Numpad0, vk - VK_NUMPAD0);

        switch (vk)
        {
        case VK_SPACE:      return Key::Space;
        case VK_RETURN:     return extended ? Key::NumpadEnter : Key::Enter;
        case VK_TAB:        return Key::Tab;
        case VK_BACK:       return Key::Backspace;
        case VK_ESCAPE:     return Key::Escape;
        case VK_DELETE:     return Key::Delete;
        case VK_INSERT:     return Key::Insert;
        case VK_LEFT:       return Key::Left;
        case VK_RIGHT:      return Key::Right;
        case VK_UP:         return Key::Up;
        case VK_DOWN:       return Key::Down;
        case VK_HOME:       return Key::Home;
        case VK_END:        return Key::End;
        case VK_PRIOR:      return Key::PageUp;
        case VK_NEXT:       return Key::PageDown;
        case VK_SHIFT:      // left and right differ only by scancode
            return MapVirtualKeyW((lParam >> 16) & 0xFF, MAPVK_VSC_TO_VK_EX) == VK_RSHIFT
                ? Key::RShift : Key::LShift;
        case VK_CONTROL:    return extended ? Key::RControl : Key::LControl;
        case VK_MENU:       return extended ? Key::RAlt : Key::LAlt;
        case VK_LWIN:       return Key::LSuper;
        case VK_RWIN:       return Key::RSuper;
        case VK_APPS:       return Key::Menu;
        case VK_CAPITAL:    return Key::CapsLock;
        case VK_NUMLOCK:    return Key::NumLock;
        case VK_SCROLL:     return Key::ScrollLock;
        case VK_SNAPSHOT:   return Key::PrintScreen; // Windows only sends the key-up
        case VK_PAUSE:      return Key::Pause;
        case VK_OEM_3:      return Key::Grave;
        case VK_OEM_MINUS:  return Key::Minus;
        case VK_OEM_PLUS:   return Key::Equals;
        case VK_OEM_4:      return Key::LeftBracket;
        case VK_OEM_6:      return Key::RightBracket;
        case VK_OEM_5:      return Key::Backslash;
        case VK_OEM_1:      return Key::Semicolon;
        case VK_OEM_7:      return Key::Apostrophe;
        case VK_OEM_COMMA:  return Key::Comma;
        case VK_OEM_PERIOD: return Key::Period;
        case VK_OEM_2:      return Key::Slash;
        case VK_ADD:        return Key::NumpadAdd;
        case VK_SUBTRACT:   return Key::NumpadSubtract;
        case VK_MULTIPLY:   return Key::NumpadMultiply;
        case VK_DIVIDE:     return Key::NumpadDivide;
        case VK_DECIMAL:    return Key::NumpadDecimal;
        default:            return Key::Unknown;
        }
    }

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        if (msg == WM_NCCREATE)
        {
            auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
            auto* self = static_cast<IWin32Window*>(create->lpCreateParams);
            self->mHwnd = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }

        auto* self = reinterpret_cast<IWin32Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (!self)
            return DefWindowProcW(hwnd, msg, wParam, lParam);

        return self->HandleMessage(hwnd, msg, wParam, lParam);
    }

    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_DESTROY:
        {
            Event event{};
            event.type = Event::Type::WINDOW_DESTROY;
            OnEvent(event);
            return 0;
        }

        case WM_NCDESTROY: // last message this HWND receives
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            mHwnd = nullptr;
            break;

        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED)
                OnResize(LOWORD(lParam), HIWORD(lParam));
            return 0;

        case WM_KILLFOCUS:
        {
            Event event{};
            event.type = Event::Type::FOCUS_LOST;
            OnEvent(event);
            return 0;
        }

        case WM_KEYDOWN:
        case WM_KEYUP:
            EmitKey(wParam, lParam, msg == WM_KEYDOWN);
            return 0;

        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
            EmitKey(wParam, lParam, msg == WM_SYSKEYDOWN);
            break; // DefWindowProcW must see these or Alt+F4 stops working

        case WM_LBUTTONDOWN: EmitButton(MouseButton::MOUSE_BUTTON_LEFT, true, wParam, lParam); return 0;
        case WM_LBUTTONUP:   EmitButton(MouseButton::MOUSE_BUTTON_LEFT, false, wParam, lParam); return 0;
        case WM_RBUTTONDOWN: EmitButton(MouseButton::MOUSE_BUTTON_RIGHT, true, wParam, lParam); return 0;
        case WM_RBUTTONUP:   EmitButton(MouseButton::MOUSE_BUTTON_RIGHT, false, wParam, lParam); return 0;
        case WM_MBUTTONDOWN: EmitButton(MouseButton::MOUSE_BUTTON_MIDDLE, true, wParam, lParam); return 0;
        case WM_MBUTTONUP:   EmitButton(MouseButton::MOUSE_BUTTON_MIDDLE, false, wParam, lParam); return 0;

        case WM_MOUSEMOVE:
        {
            const int x = GET_X_LPARAM(lParam);
            const int y = GET_Y_LPARAM(lParam);

            if (!mTrackingMouse)
            {
                TRACKMOUSEEVENT track{ sizeof(track), TME_LEAVE, hwnd, 0 };
                mTrackingMouse = TrackMouseEvent(&track) != 0;
                mLastX = x; // first move after entering has no delta
                mLastY = y;
            }

            Event event{};
            event.type = Event::Type::MOUSE_MOTION;
            event.motion = { x, y, x - mLastX, y - mLastY };
            mLastX = x;
            mLastY = y;
            OnEvent(event);
            return 0;
        }

        case WM_MOUSELEAVE:
            mTrackingMouse = false;
            return 0;

        case WM_MOUSEWHEEL:
        {
            // unlike other mouse messages, these are screen coordinates
            POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &point);

            Event event{};
            event.type = Event::Type::MOUSE_WHEEL;
            event.wheel = { GET_WHEEL_DELTA_WPARAM(wParam), point.x, point.y };
            OnEvent(event);
            return 0;
        }
        }

        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    
    HWND mHwnd = nullptr;
    ViewPtr<IScene> mScene = nullptr;
    int mLastX = 0;
    int mLastY = 0;
    bool mTrackingMouse = false;
};