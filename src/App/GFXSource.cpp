#include "App/GFXFactory.h"
#include "App/Device.h"

#include <assert.h>
#include <stdexcept>

#include "App/GFXUtils.h"

GFXFactory::GFXFactory()
{
	UINT DXGI_factory_flags = 0;
#if defined(_DEBUG)
	DXGI_factory_flags = DXGI_CREATE_FACTORY_DEBUG;
#endif

	Microsoft::WRL::ComPtr<IDXGIFactory4> factory;
	execute_and_test_hresult(
		::CreateDXGIFactory2(DXGI_factory_flags, IID_PPV_ARGS(&factory))
	);
}

Device::Device(const GFXFactory& factory, bool WARP_adapter)
{
	// create adapter
	Microsoft::WRL::ComPtr<IDXGIAdapter4> adapter;

	if (WARP_adapter) {
		execute_and_test_hresult(
			factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter))
		);
	}
	else {
		LUID best_luid = {};
		SIZE_T largest_memory_pool = 0;

		for (UINT adapterIndex = 0; ; ++adapterIndex)
		{
			// if reached the end
			Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
			if (factory->EnumAdapters1(adapterIndex, &adapter) == DXGI_ERROR_NOT_FOUND)
				break;

			DXGI_ADAPTER_DESC1 desc1;
			adapter->GetDesc1(&desc1);

			// ignore software adapters
			if ((desc1.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != FALSE)
				continue;

			// check if the call to create device succeeds without instantiating the obj
			if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), nullptr)))
			{
				// if good, store for later
				if (desc1.DedicatedVideoMemory > largest_memory_pool)
				{
					largest_memory_pool = desc1.DedicatedVideoMemory;
					best_luid = desc1.AdapterLuid;
				}
			}
		}
		execute_and_test_hresult(
			factory->EnumAdapterByLuid(best_luid, IID_PPV_ARGS(&adapter))
		);
	}

	// create device
	execute_and_test_hresult(
		D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&mID3D12Device))
	);

	// if debug mode then set some triggers for easier debugging (>easier kek)
#if defined(_DEBUG)

	D3D12_INFO_QUEUE_FILTER info_queue_deny_filter = {};
	{
		// Suppress whole categories of messages
		// D3D12_MESSAGE_CATEGORY Categories[] = {};
		D3D12_MESSAGE_SEVERITY Severities[] =
		{
			D3D12_MESSAGE_SEVERITY_INFO
		};

		// Suppress individual messages by their ID
		D3D12_MESSAGE_ID DenyIds[] = {
			D3D12_MESSAGE_ID_CLEARRENDERTARGETVIEW_MISMATCHINGCLEARVALUE,   // I'm really not sure how to avoid this message.
			D3D12_MESSAGE_ID_MAP_INVALID_NULLRANGE,                         // This warning occurs when using capture frame while graphics debugging.
			D3D12_MESSAGE_ID_UNMAP_INVALID_NULLRANGE,                       // This warning occurs when using capture frame while graphics debugging.
		};

		//info_queue_deny_filter.DenyList.NumCategories = _countof(Categories);
		//info_queue_deny_filter.DenyList.pCategoryList = Categories;
		info_queue_deny_filter.DenyList.NumSeverities = _countof(Severities);
		info_queue_deny_filter.DenyList.pSeverityList = Severities;
		info_queue_deny_filter.DenyList.NumIDs = _countof(DenyIds);
		info_queue_deny_filter.DenyList.pIDList = DenyIds;
	}

	// set device debug info
	Microsoft::WRL::ComPtr<ID3D12InfoQueue> infoQueue;
	if (SUCCEEDED(mID3D12Device.As(&infoQueue)))
	{
		// set break point for types
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, TRUE);

		// ignore messages
		execute_and_test_hresult(
			infoQueue->PushStorageFilter(&info_queue_deny_filter)
		);
	}
#endif
}