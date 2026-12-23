#pragma once

#include "Demo/IScene.h"
#include <DirectXMath.h>
#include <vector>
#include <memory>

#include "Demo/IWin32Window.h"
#include "Demo/InputState.h"
#include "Graphics/Engine/GraphicsEngine.h"
#include "Graphics/Engine/SwapChain.h"

class DemoWindow : public IWin32Window {
public:

	DemoWindow(const GraphicsEngine& gfx) {
		Initialize(L"DemoWindow", CW_USEDEFAULT, CW_USEDEFAULT, 1280,720);
		mSwapChain = gfx.CreateSwapChain(GetHWND(), true);
	}

	~DemoWindow() {
		Destroy();
	}

	bool IsFullscreen() const noexcept {
		return mFullscreen;
	}

	void ToggleFullscreen()
	{
		if (!mFullscreen)
		{
			// cache windowed size
			::GetWindowRect(, &mWindowRect);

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

	void Present() {
		mSwapChain->Present();
	}

	void Resize(uint32_t width, uint32_t hegight) {
		mSwapChain->Resize(width, hegight);
	}

protected:



private:
	std::unique_ptr<SwapChain> mSwapChain;
	bool mFullscreen;
	RECT mWindowRect;

	KeyboardState mKb;
	MouseState mMouse;
};

class DemoCube2 final :public IScene
{
	struct VertexPosColor
	{
		DirectX::XMFLOAT3 Position;
		DirectX::XMFLOAT3 Color;
	};

protected:

	std::vector<VertexPosColor> cube_vertex();
	std::vector<WORD> cube_index();


	void PrepareBuffers();

private:
	DemoWindow mWindow;

	// old shit
	D3D12_VIEWPORT mViewport;
	D3D12_RECT mScissorRect;

	float mFOV;
	int camX;
	int camY;
	int camZ;

	DirectX::XMMATRIX mModelMatrix;
	DirectX::XMMATRIX mViewMatrix;
	DirectX::XMMATRIX mProjectionMatrix;
}