#pragma once

#define WIN32_LEAN_AND_MEAN

#include <Windows.h>

class IWin32Window
{
public:

    IWin32Window() = default;
    virtual ~IWin32Window() = default;

protected:

    // class register info. overwrites callback function.
    virtual WNDCLASSEX DefinedClassRegister() const noexcept = 0;

    // on Msg, meant to set events but whatever as well
    virtual LRESULT OnMSG(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) = 0;

    // if nullptr call ::GetLastError
    bool Initialize(LPCWSTR name, int x, int y, int width, int height) noexcept {
        WNDCLASSEX register_info = DefinedClassRegister();
        register_info.lpfnWndProc = IWin32Window::WndProc;

        if (RegisterClassExW(&register_info) == 0)
        {
            if (::GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
                return false;
        }

        HWND hwnd = CreateWindowExW(
            NULL,
            register_info.lpszClassName,
            name,
            WS_OVERLAPPEDWINDOW,
            x,
            y,
            width,
            height,
            NULL,
            NULL,
            register_info.hInstance,
            this
        );

        return hwnd ? true : false;
    }

    // destroys window and all context. returns true on success, false on failure. call GetLastError on failure.
    bool Destroy() noexcept {
        // already destroyed
        if (!mHwnd)
            return true;

        // destruction for some reason my fail (idk why but it's possible) therefor set my handle to nullptr only if it succeeds
        BOOL result = ::DestroyWindow(mHwnd);

        if (result != 0)
            mHwnd = nullptr;

        return result != 0;
    }

    // win32 bullshit. i hate it so bad.
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        IWin32Window* self = nullptr;
        if (uMsg == WM_NCCREATE) {
            CREATESTRUCT* pCreate = (CREATESTRUCT*)lParam;
            self = (IWin32Window*)pCreate->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);
            self->mHwnd = hwnd;
        }
        else {
            self = (IWin32Window*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        }

        if (self)
            return self->OnMSG(hwnd, uMsg, wParam, lParam);

        return DefWindowProcW(hwnd, uMsg, wParam, lParam);
    }

    HWND GetHWND() const noexcept {
        return mHwnd;
    }

private:
    HWND mHwnd = nullptr;
};