#pragma once

#include <d3d12.h>
#include <wrl/client.h>
#include "Tools/Viewptr.h"

class GFXFactory;

class Device 
{
public:
	Device(const GFXFactory& factory, bool WARP_adapter);
	~Device() = default;

	Device(const Device&) = delete;
	Device& operator = (const Device&) = delete;

	Device(Device&&) = default;
	Device&operator=(Device&&) = default;

	ViewPtr<ID3D12Device4> get() const noexcept {
		return ViewPtr{ mID3D12Device.Get() };
	}

	void reset() {
		mID3D12Device.Reset();
	}

private:
	Microsoft::WRL::ComPtr<ID3D12Device4> mID3D12Device;
};
