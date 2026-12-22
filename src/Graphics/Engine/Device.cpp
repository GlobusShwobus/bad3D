#include "Graphics/Engine/Device.h"

#include <dxgi1_6.h>
#include "Graphics/Resource/GPUResource.h"
#include "Graphics/Common/ThrowIfFailed.h"

Device::Device(bool WARP)
{
	// create DXGI factory
	UINT DXGI_factory_flags = 0;
#if defined(_DEBUG)
	DXGI_factory_flags = DXGI_CREATE_FACTORY_DEBUG;
#endif

	Microsoft::WRL::ComPtr<IDXGIFactory4> factory;

	ThrowIfFailed(
		::CreateDXGIFactory2(DXGI_factory_flags, IID_PPV_ARGS(&factory))
	);

	// create adapter
	Microsoft::WRL::ComPtr<IDXGIAdapter4> adapter;

	if (WARP) {
		ThrowIfFailed(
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
		ThrowIfFailed(
			factory->EnumAdapterByLuid(best_luid, IID_PPV_ARGS(&adapter))
		);
	}

	// create device
	ThrowIfFailed(
		D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&mDevice))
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
	if (SUCCEEDED(mDevice.As(&infoQueue)))
	{
		// set break point for types
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, TRUE);

		// ignore messages 
		// MAYBE DO A FAILED CHECK IDK
		ThrowIfFailed(
			infoQueue->PushStorageFilter(&info_queue_deny_filter)
		);
	}
#endif
}

Microsoft::WRL::ComPtr<ID3D12CommandQueue> Device::CreateCommandQueue(D3D12_COMMAND_LIST_TYPE type, int priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL, D3D12_COMMAND_QUEUE_FLAGS flags = D3D12_COMMAND_QUEUE_FLAG_NONE, uint32_t node_mask = 0u) const {
	D3D12_COMMAND_QUEUE_DESC desc{};
	desc.Type = type;
	desc.Priority = priority;
	desc.Flags = flags;
	desc.NodeMask = node_mask;

	Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue;

	ThrowIfFailed(
		mDevice->CreateCommandQueue(&desc, IID_PPV_ARGS(&queue))
	);

	return queue;
}

Microsoft::WRL::ComPtr<ID3D12Fence> Device::CreateFence(uint64_t initial_value = 0ll, D3D12_FENCE_FLAGS flags = D3D12_FENCE_FLAG_NONE) const {
	Microsoft::WRL::ComPtr<ID3D12Fence> fence;

	ThrowIfFailed(
		mDevice->CreateFence(initial_value, flags, IID_PPV_ARGS(&fence))
	);

	return fence;
}

Microsoft::WRL::ComPtr<ID3D12CommandAllocator> Device::CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE type) const {
	Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator;

	ThrowIfFailed(
		mDevice->CreateCommandAllocator(type, IID_PPV_ARGS(&allocator))
	);

	return allocator;
}

Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList1> Device::CreateGraphicsCommandList(D3D12_COMMAND_LIST_TYPE type, D3D12_COMMAND_LIST_FLAGS flags = D3D12_COMMAND_LIST_FLAG_NONE, uint32_t node_mask = 0u) const {
	Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList1> command_list;

	ThrowIfFailed(
		mDevice->CreateCommandList1(node_mask, type, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&command_list))
	);

	return command_list;
}

Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> Device::CreateDescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE type, uint32_t num_descriptors, bool shader_visible, uint32_t node_mask = 0u) const {
	D3D12_DESCRIPTOR_HEAP_DESC desc{};
	desc.Type = type;
	desc.NumDescriptors = num_descriptors;
	desc.Flags = shader_visible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
	desc.NodeMask = node_mask;

	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> dh;

	ThrowIfFailed(
		mDevice->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&dh))
	);

	return dh;
}

GPUResource Device::CreateCommitedResource(const D3D12_HEAP_PROPERTIES& heap_property, D3D12_HEAP_FLAGS heap_flags, const D3D12_RESOURCE_DESC& resource_desc, D3D12_RESOURCE_STATES initial_state, const D3D12_CLEAR_VALUE* clear_value = nullptr) const {

	Microsoft::WRL::ComPtr<ID3D12Resource> resource;

	ThrowIfFailed(
		mDevice->CreateCommittedResource(
			&heap_property,
			D3D12_HEAP_FLAG_NONE,
			&resource_desc,
			D3D12_RESOURCE_STATE_GENERIC_READ,
			nullptr,
			IID_PPV_ARGS(&resource)
		)
	);

	return GPUResource{ resource, D3D12_RESOURCE_STATE_GENERIC_READ };
}