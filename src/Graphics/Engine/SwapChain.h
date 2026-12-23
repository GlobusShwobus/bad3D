#pragma once

#include <dxgi1_6.h> 
#include <d3d12.h>
#include <wrl/client.h>

#include "Graphics/Descriptor/CPUDescriptorRange.h"

/*

THE SWAP CHAIN CURRENTLY SETS TO PRESENT STATE AT PRESENT, BUT DOES NOT SET TO RENDER STATE
SO... SOMEONE HAS TO!!!!


void RenderWindow::begin()
{
	auto pre_condition_list = mQueue->get_command_list();

	pre_condition_list->transition(mBackBuffers[mBackBufferIndex].Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
	pre_condition_list->clear_RTV(mRTVHandles[mBackBufferIndex], mWindowColor);

	mQueue->submit(std::move(pre_condition_list));
}
*/

class GraphicsEngine;

class SwapChain final
{
public:

	static constexpr const uint32_t BACK_BUFFER_COUNT = 3u;

	bool IsVSync() const noexcept {
		return mVSync;
	}

	void SetVSync(bool vSync) noexcept {
		mVSync = vSync;
	}

	ID3D12Resource* GetCurrentBackBuffer() {
		return mRenderTargets[mCurrentBBIndex].Get();
	}

	D3D12_CPU_DESCRIPTOR_HANDLE GetCurrentRTV() {
		return mRenderTargetDescRange.GetHandle(mCurrentBBIndex);
	}

	HWND GetHWND() const noexcept {
		return mHwnd;
	}

	uint64_t Present();

	void Resize(uint32_t width, uint32_t hegight);

	~SwapChain();

protected:

	friend class GraphicsEngine;

	SwapChain(
		GraphicsEngine& engine,
		HWND hWnd,
		bool vSync
	);

	void UpdateRTV();

private:

	GraphicsEngine& mEngine;
	HWND mHwnd;

	Microsoft::WRL::ComPtr<IDXGISwapChain4> mDXGISwapChain;
	Microsoft::WRL::ComPtr<ID3D12Resource>  mRenderTargets[BACK_BUFFER_COUNT];
	CPUDescriptorRange mRenderTargetDescRange;

	uint32_t mCurrentBBIndex;
	uint64_t mFenceValues[BACK_BUFFER_COUNT];

	uint32_t     mClientW;
	uint32_t     mClientH;

	bool mVSync;
	bool mTearing;
};
