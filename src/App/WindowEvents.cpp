#include "App/WindowEvents.h"

#include "App/badWin32.h"

void Win32EventPump::pump_events() noexcept
{
    double delta = mTimer.delta();
    reset_logical_events(delta);

    MSG msg = {};
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
    {
        if (msg.message == WM_QUIT)
        {
            mEvents.window().close();
            break;
        }
        DispatchMessage(&msg);
    }
}