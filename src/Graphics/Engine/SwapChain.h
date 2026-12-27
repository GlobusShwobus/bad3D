#pragma once

#include <dxgi1_6.h> 
#include <d3d12.h>
#include <wrl/client.h>

#include "Graphics/Descriptor/CPUDescriptorRange.h"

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

	// resets render target
	void Clear(const float clear_color[4]);

	// presents render target to the screen
	uint64_t Present();

	// returns true if resized, and if it did resize it flushes the command queue. Returns false if it did not resize
	bool Resize(uint32_t width, uint32_t height);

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
