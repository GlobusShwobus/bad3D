#include "App/RenderWindow.h"

#include <stdexcept>

#include "D3D12/EasyDirectX.h"
#include "D3D12/EasyDirectXUtils.h"

#include "App/CommandQueue.h"
#include "App/GraphicsDevice.h"

//#include "D3D12/CommandList.h"

using namespace Config;

RenderWindow::RenderWindow(
	Events& events,
	RenderWindowInitSettings desc
)
	:mTearing(false)
	, mVSync(false)
	, mTranslateEvents(false)
	, mWindowRect{ UNKNOWN_LONG,UNKNOWN_LONG,UNKNOWN_LONG,UNKNOWN_LONG }
	, mWindowStyle(UNKNOWN_LONG)
	, mWindowFullscreen(false)
	, mWindowEvents(events)
	, mRTVHandles{ UNKNOWN_INT32 }
	, mRTVStride(UNKNOWN_INT32)
	, mBackBufferSignal{ UNKNOWN_INT64 }
	, mBackBufferIndex(UNKNOWN_INT32)
	, mBackBufferWidth(UNKNOWN_INT32)
	, mBackBufferHeight(UNKNOWN_INT32)
{
	// check the desc
	if (desc.register_name.empty() || desc.window_name.empty() || desc.hInstance == nullptr || desc.cWidth < 1u || desc.cHeight < 1u)
		throw std::invalid_argument("invalid window args");

	// check for graphics device
	auto device = GFX::get_device();
	if (!device)
		throw std::runtime_error{ "nullptr" };

	// check for command queue
	auto command_queue_view = GFX::get_direct_queue();
	if (!command_queue_view)
		throw std::runtime_error{ "nullptr" };

	// create descriptor heap for RTV, and set stride
	D3D12_DESCRIPTOR_HEAP_DESC descriptor_heap_desc = easy::descriptor_heap_RTV(WINDOW_RTV_COUNT);
	execute_and_test_hresult(
		device->CreateDescriptorHeap(&descriptor_heap_desc, IID_PPV_ARGS(&mRTVHeap))
	);
	mRTVStride = device->GetDescriptorHandleIncrementSize(descriptor_heap_desc.Type);

	// create DXGI factory for swap chain creation
	UINT DXGI_factory_flags = 0;
#if defined(_DEBUG)
	DXGI_factory_flags = DXGI_CREATE_FACTORY_DEBUG;
#endif

	Microsoft::WRL::ComPtr<IDXGIFactory4> factory;
	execute_and_test_hresult(
		::CreateDXGIFactory2(DXGI_factory_flags, IID_PPV_ARGS(&factory))
	);

	// register and create the window
	WNDCLASSEX WNDCLASSEX_DESC = {};
	WNDCLASSEX_DESC.cbSize = sizeof(WNDCLASSEX);
	WNDCLASSEX_DESC.lpszClassName = desc.register_name.c_str();
	WNDCLASSEX_DESC.lpfnWndProc = RenderWindow::wnd_proc;
	WNDCLASSEX_DESC.hInstance = desc.hInstance;
	WNDCLASSEX_DESC.style = CS_HREDRAW | CS_VREDRAW;
	WNDCLASSEX_DESC.hIcon = desc.hIcon;
	WNDCLASSEX_DESC.hIconSm = desc.hIconSm;
	WNDCLASSEX_DESC.hCursor = desc.hCursor;
	WNDCLASSEX_DESC.hbrBackground = nullptr;
	WNDCLASSEX_DESC.lpszMenuName = nullptr;
	WNDCLASSEX_DESC.cbClsExtra = 0;
	WNDCLASSEX_DESC.cbWndExtra = 0;

	::RegisterClassExW(&WNDCLASSEX_DESC);

	RECT window_rect{
		desc.cX,
		desc.cY,
		desc.cX + desc.cWidth,
		desc.cY + desc.cHeight
	};

	::AdjustWindowRect(&window_rect, desc.window_style, FALSE);
	const int win_x = static_cast<int>(std::max<LONG>(window_rect.left, 0));
	const int win_y = static_cast<int>(std::max<LONG>(window_rect.top, 0));
	const int win_w = static_cast<int>(window_rect.right - window_rect.left);
	const int win_h = static_cast<int>(window_rect.bottom - window_rect.top);

	mWindow.reset(
		CreateWindowExW(
			NULL,
			desc.register_name.c_str(),
			desc.window_name.c_str(),
			desc.window_style,
			win_x,
			win_y,
			win_w,
			win_h,
			NULL,
			NULL,
			desc.hInstance,
			this
		)
	);

	if (!mWindow)
		throw std::runtime_error("nullptr");
	// set window rect, window fullscreen/windowed mode, clear color
	mWindowRect = window_rect;
	mWindowStyle = desc.window_style;
	mWindowFullscreen = false;

	// check if tearing is supported, and set vsync
	mTearing = check_feature_support(factory.Get(), DXGI_FEATURE_PRESENT_ALLOW_TEARING);
	mVSync = desc.vSync;

	// create the swap chain desc (back buffers require client size not window size), and swap chain
	RECT client_rect;
	::GetClientRect(mWindow.get(), &client_rect);

	DXGI_SWAP_CHAIN_DESC1 swap_chain_desc{};
	swap_chain_desc.Width = static_cast<UINT>(client_rect.right - client_rect.left);
	swap_chain_desc.Height = static_cast<UINT>(client_rect.bottom - client_rect.top);
	swap_chain_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swap_chain_desc.Stereo = FALSE;
	swap_chain_desc.SampleDesc = { 1,0 };
	swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swap_chain_desc.BufferCount = WINDOW_RTV_COUNT;
	swap_chain_desc.Scaling = DXGI_SCALING_STRETCH;
	swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	swap_chain_desc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
	swap_chain_desc.Flags = mTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

	Microsoft::WRL::ComPtr<IDXGISwapChain1> swapchain1;
	execute_and_test_hresult(
		factory->CreateSwapChainForHwnd(
			command_queue_view->get_queue(),
			mWindow.get(),
			&swap_chain_desc,
			nullptr,
			nullptr,
			&swapchain1
		)
	);
	execute_and_test_hresult(
		swapchain1.As(&mSwapChain)
	);

	// set width, height, back buffer index and signal values
	mBackBufferWidth = swap_chain_desc.Width;
	mBackBufferHeight = swap_chain_desc.Height;
	mBackBufferIndex = mSwapChain->GetCurrentBackBufferIndex();
	for (uint32_t i = 0; i < WINDOW_RTV_COUNT; ++i)
		mBackBufferSignal[i] = 0;

	// set descriptor handles, cache back buffers and descriptors locally for quick access
	update_back_buffers();

	mTranslateEvents = true;
	::ShowWindow(mWindow.get(), SW_SHOW);
}

RenderWindow::~RenderWindow()
{
	auto command_queue_view = GFX::get_direct_queue();
	if (command_queue_view) // not 100% sure. it should never ever happen to begin with but ye c++
		command_queue_view->flush();
}

uint64_t RenderWindow::present(uint64_t signal_value)
{
	mBackBufferSignal[mBackBufferIndex] = signal_value;

	// determine sync interval and flags
	UINT syncInterval = mVSync ? 1 : 0;
	UINT presentFlags = (mTearing && !syncInterval) ? DXGI_PRESENT_ALLOW_TEARING : 0;

	// present the current buffer. swap chain will internally change the current writable buffer index
	execute_and_test_hresult(
		mSwapChain->Present(syncInterval, presentFlags)
	);

	// update the new back buffer index
	mBackBufferIndex = mSwapChain->GetCurrentBackBufferIndex();

	// return the value of the signal of the newly set back buffer. it may not be done presenting from the frame before, so the system may need to stall the CPU
	return mBackBufferSignal[mBackBufferIndex];
}

void RenderWindow::resize(uint32_t client_width, uint32_t client_height)
{
	// before resizing and updating the back buffers and back buffer info, flush the queue for any residual references to the data
	auto command_queue = GFX::get_direct_queue();
	command_queue->flush();

	// swap chain will throw if the refcount for back buffers > 1, since the originals are in the swap chain and renderwindow just stores references to them
	for (uint32_t i = 0; i < WINDOW_RTV_COUNT; i++)
	{
		mBackBuffers[i].Reset();
		mBackBufferSignal[i] = mBackBufferSignal[mBackBufferIndex];
	}

	// get the current desc of the back buffer for format and flags
	DXGI_SWAP_CHAIN_DESC scDesc = {};
	execute_and_test_hresult(
		mSwapChain->GetDesc(&scDesc)
	);

	execute_and_test_hresult(
		mSwapChain->ResizeBuffers(
			WINDOW_RTV_COUNT,
			client_width,
			client_height,
			scDesc.BufferDesc.Format,
			scDesc.Flags
		));

	// set size handles
	mBackBufferWidth = client_width;
	mBackBufferHeight = client_height;

	// after resizing back buffers, need to update the current index because idk what swap chain does internally
	mBackBufferIndex = mSwapChain->GetCurrentBackBufferIndex();

	// update back buffer handles
	update_back_buffers();
}

void RenderWindow::toggle_fullscreen(bool mode)
{
	if (mWindowFullscreen == mode)
		return;

	HWND hwnd = mWindow.get();
	if (mode)
	{
		// cache windowed size
		::GetWindowRect(hwnd, &mWindowRect);

		// change the window style attribute of the window to none, removing all decoration
		::SetWindowLongPtrW(hwnd, GWL_STYLE, 0ull);

		// query the name of the nearest display monitor and set fullscreen to the dominant one (if multi monitor)
		HMONITOR hMonitor = ::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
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
		::SetWindowPos(hwnd, HWND_TOP, x, y, w, h, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);

		// set bool fullscreen
		mWindowFullscreen = true;
	}
	else
	{
		// turn back on all the decor
		::SetWindowLongPtrW(hwnd, GWL_STYLE, mWindowStyle);

		// set the pos of the window to old pos
		int x, y, w, h;
		x = static_cast<int>(mWindowRect.left);
		y = static_cast<int>(mWindowRect.top);
		w = static_cast<int>(mWindowRect.right - mWindowRect.left);
		h = static_cast<int>(mWindowRect.bottom - mWindowRect.top);
		::SetWindowPos(hwnd, HWND_NOTOPMOST, x, y, w, h, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);

		// set bool windowed
		mWindowFullscreen = false;
	}
}

LRESULT RenderWindow::on_message(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (mTranslateEvents) {
		switch (uMsg)
		{
		case WM_DESTROY:
			PostQuitMessage(0);
			mWindowEvents.window().close();
			break;

		case WM_SIZE:

			if (wParam != SIZE_MINIMIZED)
			{
				mWindowEvents.window().resize(LOWORD(lParam), HIWORD(lParam));
			}
			break;

		case WM_SYSKEYDOWN:
		case WM_KEYDOWN:
			mWindowEvents.keyboard().set_down(wParam);
			break;

		case WM_SYSKEYUP:
		case WM_KEYUP:
			mWindowEvents.keyboard().set_up(wParam);
			break;

		case WM_LBUTTONDOWN:
			mWindowEvents.mouse().button().set_down(MouseButtonType::Left);
			break;
		case WM_LBUTTONUP:
			mWindowEvents.mouse().button().set_up(MouseButtonType::Left);
			break;
		case WM_RBUTTONDOWN:
			mWindowEvents.mouse().button().set_down(MouseButtonType::Right);
			break;
		case WM_RBUTTONUP:
			mWindowEvents.mouse().button().set_up(MouseButtonType::Right);
			break;
		case WM_MBUTTONDOWN:
			mWindowEvents.mouse().button().set_down(MouseButtonType::Middle);
			break;
		case WM_MBUTTONUP:
			mWindowEvents.mouse().button().set_up(MouseButtonType::Middle);
			break;
			//case WM_XBUTTONDOWN:
			//case WM_XBUTTONUP:
		case WM_MOUSEWHEEL:
			mWindowEvents.mouse().wheel().set(GET_WHEEL_DELTA_WPARAM(wParam), WHEEL_DELTA);
			break;
		case WM_MOUSEMOVE:
		{
			int nx = ((int)(short)LOWORD(lParam));
			int ny = ((int)(short)HIWORD(lParam));
			int cx = mWindowEvents.mouse().position().x();
			int cy = mWindowEvents.mouse().position().y();

			if (nx != cx || ny != cy) // because windows can generate WM_MOUSEMOVE even when mouse seems stationary
				mWindowEvents.mouse().hover().reset();
			mWindowEvents.mouse().position().set(nx, ny);
		}
		break;

		default:
			break; // default breaks switch and goes to DefWindowProc
		}
	}
	return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

void RenderWindow::update_back_buffers()
{
	auto device = GFX::get_device();
	D3D12_CPU_DESCRIPTOR_HANDLE handle = mRTVHandles[0];

	for (uint32_t i = 0; i < WINDOW_RTV_COUNT; ++i)
	{
		Microsoft::WRL::ComPtr<ID3D12Resource>& back_buffer = mBackBuffers[i];

		mSwapChain->GetBuffer(i, IID_PPV_ARGS(&back_buffer));

		device->CreateRenderTargetView(back_buffer.Get(), nullptr, handle);

		mRTVHandles[i] = handle;

		handle.ptr += mRTVStride;
	}
}
