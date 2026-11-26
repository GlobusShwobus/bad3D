#pragma once

#include <dxgi1_6.h>
#include <wrl/client.h>

#include <Tools/ViewPtr.h>

class GFXFactory
{
public:

	GFXFactory();
	~GFXFactory() = default;
	GFXFactory(const GFXFactory&) = delete;
	GFXFactory& operator=(const GFXFactory&) = delete;
	GFXFactory(GFXFactory&&)noexcept = default;
	GFXFactory& operator=(GFXFactory&&)noexcept = delete;

	ViewPtr<IDXGIFactory5> get() const noexcept {
		return ViewPtr{ mIDXGIFactory5.Get() };
	}

	IDXGIFactory5* operator->() const noexcept {
		return mIDXGIFactory5.Get();
	}

private:
	Microsoft::WRL::ComPtr<IDXGIFactory5> mIDXGIFactory5;
};