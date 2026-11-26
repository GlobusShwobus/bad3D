#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

// supress warnings that come from windows header itself and include windows
#pragma warning(push, 0)
#include <windows.h>
#pragma warning(pop) 

#include <type_traits> // for remove_pointer_t
#include <memory> // unique ptr for hwnd
#include <string> // for window name (may be dropped for wchar_t?)

#include "App/badWin32.h" // win32 hwnd, lean and mean
#include <wrl/client.h> // ComPtr
#include <d3d12.h>
#include <dxgi1_6.h>

#include "App/SystemStateTypes.h"
#include "App/Config.h"
#include "Tools/ViewPtr.h"

/*
* RenderWindow is not thread safe. And also the events object should be on the same thread as render window, otherwise pumping events has no effect, because 
* internal win32 events happen per thread.
*/

struct RenderWindowInitSettings
{
	std::wstring register_name;               // must be set
	std::wstring window_name;                 // must be set
	HINSTANCE hInstance = nullptr;            // must be set
	LONG cX = Config::UNKNOWN_LONG;           // no check currently
	LONG cY = Config::UNKNOWN_LONG;           // no check currently
	LONG cWidth = 1u;                         // must be > 0u
	LONG cHeight = 1u;                        // must be > 0u
	HICON hIcon = nullptr;		              // no check currently
	HICON hIconSm = nullptr;	              // no check currently
	HCURSOR hCursor = nullptr;	              // no check currently
	bool vSync = true;                        // no check currently
	DWORD window_style = WS_OVERLAPPEDWINDOW; // no check currently
};

struct RenderWindowRTVView 
{
	ID3D12Resource* resourceRTV = nullptr;
	D3D12_CPU_DESCRIPTOR_HANDLE resource_descriptor_handle = { Config::UNKNOWN_INT32 };
	uint32_t resource_width = Config::UNKNOWN_INT32;
	uint32_t resource_height = Config::UNKNOWN_INT32;
};

class RenderWindow final
{
public:

	RenderWindow() = delete;
	RenderWindow(
		RenderWindowInitSettings desc
	);
	~RenderWindow();

	RenderWindow(RenderWindow&&) noexcept = delete;
	RenderWindow& operator=(RenderWindow&&) noexcept = delete;

	uint64_t present(uint64_t signal_value);

	void resize(uint32_t client_width, uint32_t client_height); // resize resolving method

	void toggle_fullscreen(bool fullscreen); // toggles window mode fullscreen on/off

	RenderWindowRTVView get_RTV() const noexcept {
		RenderWindowRTVView rtv;
		rtv.resourceRTV = mBackBuffers[mBackBufferIndex].Get();
		rtv.resource_descriptor_handle = mRTVHandles[mBackBufferIndex];
		rtv.resource_height = mBackBufferHeight;
		rtv.resource_width = mBackBufferWidth;
		return rtv;
	}

	const WindowState& get_window_state() const noexcept {
		return mWindowState;
	}

protected:

	static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
		RenderWindow* self = nullptr;
		if (uMsg == WM_NCCREATE) {
			CREATESTRUCT* pCreate = (CREATESTRUCT*)lParam;
			self = (RenderWindow*)pCreate->lpCreateParams;
			SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);
		}
		else {
			self = (RenderWindow*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
		}

		if (self)
			return self->on_message(hwnd, uMsg, wParam, lParam);

		return DefWindowProcW(hwnd, uMsg, wParam, lParam);
	}

	LRESULT on_message(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

	void update_back_buffers();

private:

	struct HwndDeleter
	{
		void operator()(HWND hwnd) const noexcept {
			if (hwnd && ::IsWindow(hwnd))
				::DestroyWindow(hwnd);
		}
	};

	using UniqueHWND = std::unique_ptr<std::remove_pointer_t<HWND>, HwndDeleter>;

	// swap chain, flags for tearing and vsync and a condom
	Microsoft::WRL::ComPtr<IDXGISwapChain4> mSwapChain;
	bool                   mTearing;
	bool                   mVSync;
	bool                   mTranslateEvents;

	// win32 window, saved rectangle between fullscreen/windowed mode toggle, fullscreen/windowed toggle
	UniqueHWND   mWindow;
	RECT         mWindowRect;
	DWORD        mWindowStyle;
	bool         mWindowFullscreen;
	WindowState  mWindowState;

	// descriptor heap, handles, stride
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> mRTVHeap;
	D3D12_CPU_DESCRIPTOR_HANDLE mRTVHandles[Config::WINDOW_RTV_COUNT];
	uint32_t mRTVStride;

	// back buffer resource ref, signal value, current index, width and height of the resource
	Microsoft::WRL::ComPtr<ID3D12Resource> mBackBuffers[Config::WINDOW_RTV_COUNT];
	uint64_t mBackBufferSignal[Config::WINDOW_RTV_COUNT];
	uint32_t mBackBufferIndex;
	uint32_t mBackBufferWidth;
	uint32_t mBackBufferHeight;
};

/*
TEMPORARY DUMP 
	- the state of the RTV will be handled elsewhere using the command list. RenderWindow provides RTV and relevant data for it (except color)
		state must be handled both at the start of the frame and at the end

void RenderWindow::begin()
{
	auto pre_condition_list = mQueue->get_command_list();

	pre_condition_list->transition(mBackBuffers[mBackBufferIndex].Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
	pre_condition_list->clear_RTV(mRTVHandles[mBackBufferIndex], mWindowColor);

	mQueue->submit(std::move(pre_condition_list));
}

uint64_t before_present(...){
	auto resolution_list = mQueue->get_command_list();

	resolution_list->transition(mBackBuffers[mBackBufferIndex].Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);

	
	// resource state reolutions likely resolved here...
	

	mQueue->submit(std::move(resolution_list));

	// execute and cache the signal value of the current back buffer resoruce
	return mQueue->execute();
}

	- the direct queue must flush before the window is resized

		// before resizing and updating the back buffers and back buffer info, flush the queue for any residual references to the data
	mQueue->flush();

	- the direct queue must stall the CPU if new frame is not done 

		mQueue->wait_until_completion(
		mBackBufferSignal[mBackBufferIndex]
	);
*/