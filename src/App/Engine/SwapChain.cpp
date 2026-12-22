#include "App/Engine/SwapChain.h"

#include <stdexcept>

#include "App/Common/Defs.h"
#include "App/Common/ThrowIfFailed.h"
#include "App/Engine/Device.h"
#include "App/Engine/CommandQueue.h"
#include "App/Engine/Engine.h"
#include "App/Engine/CommandList.h"

SwapChain::SwapChain(
	Engine& engine,
	HWND hWnd,
	bool vSync
)
	: mEngine(engine)
	, mCurrentBBIndex(UNINITALIZED_UINT32)
	, mFenceValues{ UNINITALIZED_UINT64 }
	//, mHwnd(hWnd)
	, mClientW(UNINITALIZED_UINT32)
	, mClientH(UNINITALIZED_UINT32)
	, mVSync(vSync)
	, mTearing(false)
	//, mFullscreen(false)
	//, mWindowRect{}
{
	if (!hWnd)
		throw std::runtime_error{"nullptr"};

	UINT DXGI_factory_flags = 0;
#if defined(_DEBUG)
	DXGI_factory_flags = DXGI_CREATE_FACTORY_DEBUG;
#endif

	Microsoft::WRL::ComPtr<IDXGIFactory5> factory;
	ThrowIfFailed(
		::CreateDXGIFactory2(DXGI_factory_flags, IID_PPV_ARGS(&factory))
	);

	BOOL allow_tearing = FALSE;
	if (SUCCEEDED(factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,&allow_tearing, sizeof(BOOL)))) {
		mTearing = (allow_tearing == TRUE);
	}

	RECT window_rect;
	::GetClientRect(hWnd, &window_rect);

	mClientW = window_rect.right - window_rect.left;
	mClientH = window_rect.bottom - window_rect.top;

	DXGI_SWAP_CHAIN_DESC1 swap_chain_desc{};
	swap_chain_desc.Width = mClientW;
	swap_chain_desc.Height = mClientH;
	swap_chain_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swap_chain_desc.Stereo = FALSE;
	swap_chain_desc.SampleDesc = { 1,0 };
	swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swap_chain_desc.BufferCount = BACK_BUFFER_COUNT;
	swap_chain_desc.Scaling = DXGI_SCALING_STRETCH;
	swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	swap_chain_desc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
	swap_chain_desc.Flags = mTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

	auto* id3d12queue = mEngine.GetCommandQueue(D3D12_COMMAND_LIST_TYPE_DIRECT).GetID3D12CommandQueue();
	if (!id3d12queue)
		throw std::runtime_error{ "nullptr" };

	Microsoft::WRL::ComPtr<IDXGISwapChain1> swapchain1;
	ThrowIfFailed(
		factory->CreateSwapChainForHwnd(
			id3d12queue,
			hWnd,
			&swap_chain_desc,
			nullptr,
			nullptr,
			&swapchain1
		)
	);

	ThrowIfFailed(
		swapchain1.As(&mDXGISwapChain)
	);

	// no alt enter
	ThrowIfFailed(
		factory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER)
	);

	mCurrentBBIndex = mDXGISwapChain->GetCurrentBackBufferIndex();

	for (uint32_t i = 0; i < BACK_BUFFER_COUNT; ++i)
		mFenceValues[i] = 0;

	// request range
	mRenderTargetDescRange = mEngine.RequestCPUVisibleDescriptors(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, BACK_BUFFER_COUNT);

	// set descriptor handles, cache back buffers and descriptors locally for quick access
	UpdateRTV();
}

SwapChain::~SwapChain()
{
	mEngine.Flush();
}

uint64_t SwapChain::Present()
{
	auto& queue = mEngine.GetCommandQueue(D3D12_COMMAND_LIST_TYPE_DIRECT);

	auto list = queue.GetCommandList();
	
	queue.SubmitCommandList(std::move(list));

	mFenceValues[mCurrentBBIndex] = queue.Execute(mEngine.GetCentralResourceStateTracker());

	// determine sync interval and flags
	UINT syncInterval = mVSync ? 1 : 0;
	UINT presentFlags = (mTearing && !mVSync) ? DXGI_PRESENT_ALLOW_TEARING : 0;

	// present the current buffer. swap chain will internally change the current writable buffer index
	ThrowIfFailed(
		mDXGISwapChain->Present(syncInterval, presentFlags)
	);

	// update the new back buffer index
	mCurrentBBIndex = mDXGISwapChain->GetCurrentBackBufferIndex();

	// return the value of the signal of the newly set back buffer. it may not be done presenting from the frame before, so the system may need to stall the CPU
	return mFenceValues[mCurrentBBIndex];
}

void SwapChain::Resize(uint32_t w, uint32_t h)
{
	if (mClientW != w || mClientH != h) {

		// before resizing and updating the back buffers and back buffer info, flush the queue for any residual references to the data
		mEngine.Flush();
	
		mClientW = 1 > w ? 1 : w;
		mClientH = 1 > h ? 1 : h;

		// swap chain will throw if the refcount for back buffers > 1, since the originals are in the swap chain and renderwindow just stores references to them
		for (uint32_t i = 0; i < BACK_BUFFER_COUNT; i++)
		{
			mEngine.RemoveCentralResourceStateTracker(mRenderTargets[i].Get());
			mRenderTargets[i].Reset();
			mFenceValues[i] = mFenceValues[mCurrentBBIndex];
		}

		// get the current desc of the back buffer for format and flags
		DXGI_SWAP_CHAIN_DESC scDesc = {};
		ThrowIfFailed(
			mDXGISwapChain->GetDesc(&scDesc)
		);

		ThrowIfFailed(
			mDXGISwapChain->ResizeBuffers(
				BACK_BUFFER_COUNT,
				mClientW,
				mClientH,
				scDesc.BufferDesc.Format,
				scDesc.Flags
			));


		// after resizing back buffers, need to update the current index because idk what swap chain does internally
		mCurrentBBIndex = mDXGISwapChain->GetCurrentBackBufferIndex();

		// update back buffer handles
		UpdateRTV();
	}
}

//void SwapChain::ToggleFullscreen()
//{
//	if (!mFullscreen)
//	{
//		// cache windowed size
//		::GetWindowRect(mHwnd, &mWindowRect);
//
//		// change the window style attribute of the window to none, removing all decoration
//		::SetWindowLongPtrW(mHwnd, GWL_STYLE, 0ull);
//
//		// query the name of the nearest display monitor and set fullscreen to the dominant one (if multi monitor)
//		HMONITOR hMonitor = ::MonitorFromWindow(mHwnd, MONITOR_DEFAULTTONEAREST);
//		MONITORINFOEX monitorinfo = {};
//		monitorinfo.cbSize = sizeof(MONITORINFOEX);
//		::GetMonitorInfo(hMonitor, &monitorinfo);
//
//		// set the position of the window and make the window top-most
//		RECT& monitor_rect = monitorinfo.rcMonitor;
//
//		int x, y, w, h;
//		x = static_cast<int>(monitor_rect.left);
//		y = static_cast<int>(monitor_rect.top);
//		w = static_cast<int>(monitor_rect.right - monitor_rect.left);
//		h = static_cast<int>(monitor_rect.bottom - monitor_rect.top);
//		::SetWindowPos(mHwnd, HWND_TOP, x, y, w, h, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);
//
//		mFullscreen = true;
//	}
//	else
//	{
//		// turn back on all the decor
//		::SetWindowLongPtrW(mHwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW);
//
//		// set the pos of the window to old pos
//		int x, y, w, h;
//		x = static_cast<int>(mWindowRect.left);
//		y = static_cast<int>(mWindowRect.top);
//		w = static_cast<int>(mWindowRect.right - mWindowRect.left);
//		h = static_cast<int>(mWindowRect.bottom - mWindowRect.top);
//		::SetWindowPos(mHwnd, HWND_NOTOPMOST, x, y, w, h, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);
//
//		// set bool windowed
//		mFullscreen = false;
//	}
//}

void SwapChain::UpdateRTV()
{
	auto* id3d12device = mEngine.GetDevice().GetID3D12Device();

	for (uint32_t i = 0; i < BACK_BUFFER_COUNT; ++i)
	{
		Microsoft::WRL::ComPtr<ID3D12Resource>& back_buffer = mRenderTargets[i];

		mDXGISwapChain->GetBuffer(i, IID_PPV_ARGS(&back_buffer));

		mEngine.AddCentralResourceStateTracker(back_buffer.Get(), D3D12_RESOURCE_STATE_COMMON);

		id3d12device->CreateRenderTargetView(back_buffer.Get(), nullptr, mRenderTargetDescRange.GetHandle(i));
	}
}
