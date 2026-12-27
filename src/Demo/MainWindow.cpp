#include "Demo/MainWindow.h"

#include <string>
#include <stdexcept>

#include "Graphics/Engine/SwapChain.h"
#include "Graphics/Engine/GraphicsEngine.h"
#include "Graphics/Engine/FrameContext.h"

MainWindow::MainWindow(GraphicsEngine& gfx, uint32_t client_width, uint32_t client_height)
	:mCWidth(client_width), mCHeight(client_height), mFullscreen(false), mWindowRect{}
{
	static bool sWindowIsRegistered = false;
	static const std::wstring class_name = L"MainWindow";

	// this gets the .exe HINSTANCE. is wrong in case of a DLL but atm it is so. Add a global HINSTANCE later...
	HINSTANCE hInstance = ::GetModuleHandle(NULL);

	if (!sWindowIsRegistered) {
		WNDCLASSEXW wndClass = { 0 };

		wndClass.style = CS_HREDRAW | CS_VREDRAW;
		wndClass.hInstance = hInstance;
		wndClass.hCursor = nullptr;
		wndClass.hIcon = nullptr;
		wndClass.hIconSm = nullptr;
		wndClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
		wndClass.lpszMenuName = nullptr;
		wndClass.lpszClassName = class_name.c_str();

		if (RegisterWindowClass(wndClass))
			sWindowIsRegistered = true;
	}

	// Convert desired client dimensions to outer window dimensions.
	RECT rect{
		0,
		0,
		static_cast<LONG>(client_width),
		static_cast<LONG>(client_height)
	};

	constexpr DWORD window_style = WS_OVERLAPPEDWINDOW;
	constexpr DWORD window_ex_style = 0;

	if (!AdjustWindowRectEx(
		&rect,
		window_style,
		FALSE, // No menu
		window_ex_style))
	{
		throw std::runtime_error{ "AdjustWindowRectEx failed" };
	}

	const int window_width = rect.right - rect.left;
	const int window_height = rect.bottom - rect.top;

	if (!Create(class_name.c_str(), hInstance, L"MainWindowKek", CW_USEDEFAULT, CW_USEDEFAULT, window_width, window_height))
		throw std::runtime_error{ "idk something wrong" };

	mSwapChain = gfx.CreateSwapChain(GetHWND(), true);
}

MainWindow::~MainWindow() {
	Destroy();
}

void MainWindow::ToggleFullscreen()

{
	if (!mFullscreen)
	{
		// cache windowed size
		::GetWindowRect(GetHWND(), &mWindowRect);

		// change the window style attribute of the window to none, removing all decoration
		::SetWindowLongPtrW(GetHWND(), GWL_STYLE, 0ull);

		// query the name of the nearest display monitor and set fullscreen to the dominant one (if multi monitor)
		HMONITOR hMonitor = ::MonitorFromWindow(GetHWND(), MONITOR_DEFAULTTONEAREST);
		MONITORINFOEX monitorinfo = {};
		monitorinfo.cbSize = sizeof(MONITORINFOEX);
		::GetMonitorInfo(hMonitor, &monitorinfo);

		// set the position of the window and make the window top-most
		RECT& monitor_rect = monitorinfo.rcMonitor;

		int x, y, w, h;
		x = static_cast<int>(monitor_rect.left);
		y = static_cast<int>(monitor_rect.top);
		w = static_cast<int>(monitor_rect.right - monitor_rect.left);
		h = static_cast<int>(monitor_rect.bottom - monitor_rect.top);
		::SetWindowPos(GetHWND(), HWND_TOP, x, y, w, h, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);

		mFullscreen = true;
	}
	else
	{
		// turn back on all the decor
		::SetWindowLongPtrW(GetHWND(), GWL_STYLE, WS_OVERLAPPEDWINDOW);

		// set the pos of the window to old pos
		int x, y, w, h;
		x = static_cast<int>(mWindowRect.left);
		y = static_cast<int>(mWindowRect.top);
		w = static_cast<int>(mWindowRect.right - mWindowRect.left);
		h = static_cast<int>(mWindowRect.bottom - mWindowRect.top);
		::SetWindowPos(GetHWND(), HWND_NOTOPMOST, x, y, w, h, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);

		// set bool windowed
		mFullscreen = false;
	}
}

FrameContext MainWindow::GetFrameContext() const {
	return { mSwapChain->GetCurrentBackBuffer(), mSwapChain->GetCurrentRTV() };
}

void MainWindow::Present() {
	mSwapChain->Present();
}

void MainWindow::Clear() const {
	mSwapChain->Clear(mClearColor);
}

void MainWindow::Show()
{
	::ShowWindow(GetHWND(), SW_SHOW);
}

void MainWindow::Hide()
{
	::ShowWindow(GetHWND(), SW_HIDE);
}

void MainWindow::OnResize(uint32_t width, uint32_t height) {

	const uint32_t clamp_w = 1 > width ? 1 : width;
	const uint32_t clamp_h = 1 > height ? 1 : height;

	if (mSwapChain->Resize(clamp_w, clamp_h)) {
		mCWidth = clamp_w;
		mCHeight = clamp_h;

		IWin32Window::OnResize(clamp_w, clamp_h);
	}
}