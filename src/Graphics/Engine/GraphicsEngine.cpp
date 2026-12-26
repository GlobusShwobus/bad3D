#include "Graphics/Engine/GraphicsEngine.h"

#include <map>
#include "Common/ThrowIfFailed.h"
#include "Graphics/Resource/GPUResource.h"
#include "Graphics/Descriptor/CPUDescriptorRange.h"
#include "Graphics/Descriptor/CPUDescriptorAllocator.h"
#include "Graphics/Engine/SwapChain.h"


// Only the engine can create windows but the engine can not own the windows due to
// the static nature of the wnd proc. This forces handling the windows in the cpp file as statics.

GraphicsEngine::GraphicsEngine(bool WARP_adapter)
	:mDevice(WARP_adapter)
	, mCQDirect(mDevice, mCRST,D3D12_COMMAND_LIST_TYPE_DIRECT)
	, mCQCompute(mDevice, mCRST, D3D12_COMMAND_LIST_TYPE_COMPUTE)
	, mCQCopy(mDevice, mCRST, D3D12_COMMAND_LIST_TYPE_COPY)
{
	// descriptor heaps
	UINT descriptorSizes[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES] = { 256,256,32,8 };
	for (int i = 0; i < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES; ++i) {
		mCPUDescriptorAllocators[i] = std::make_unique<CPUDescriptorAllocator>(
			D3D12_DESCRIPTOR_HEAP_TYPE(i),
			descriptorSizes[i],
			mDevice.GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE(i))
		);
	}

	// central resource state tracker
	// ...
}

GraphicsEngine::~GraphicsEngine()
{
	Flush();
}

CPUDescriptorRange GraphicsEngine::RequestCPUVisibleDescriptors(D3D12_DESCRIPTOR_HEAP_TYPE heap_type, UINT num_descriptors) {
	return mCPUDescriptorAllocators[heap_type]->Allocate(mDevice, num_descriptors);
}

void GraphicsEngine::ReleaseCPUVisibleDescriptors() {
	for (int i = 0; i < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES; ++i) {
		mCPUDescriptorAllocators[i]->ReleaseStaleDescriptors();
	}
}

GPUResource GraphicsEngine::CreateCommitedResource(const D3D12_HEAP_PROPERTIES& heap_property, D3D12_HEAP_FLAGS heap_flags, const D3D12_RESOURCE_DESC& resource_desc, D3D12_RESOURCE_STATES initial_state, const D3D12_CLEAR_VALUE* clear_value)
{
	Microsoft::WRL::ComPtr<ID3D12Resource> resource;

	ThrowIfFailed(
		mDevice->CreateCommittedResource(
			&heap_property,
			heap_flags,
			&resource_desc,
			initial_state,
			clear_value,
			IID_PPV_ARGS(&resource)
		)
	);

	return GPUResource{ mCRST, resource,initial_state };
}

std::unique_ptr<SwapChain> GraphicsEngine::CreateSwapChain(HWND hWnd, bool vSync) 
{
	if (!hWnd)
		throw std::runtime_error{ "HWND handle nullptr" };

	return std::unique_ptr<SwapChain>(new SwapChain(*this, hWnd, vSync));
}


/*

Microsoft::WRL::ComPtr<ID3D12Resource> create_commited_resource(
	ID3D12Device4* device,
	const D3D12_HEAP_PROPERTIES& heap_properties,
	const D3D12_RESOURCE_DESC& resource_desc,
	D3D12_RESOURCE_STATES initial_state,
	D3D12_HEAP_FLAGS flags,
	const D3D12_CLEAR_VALUE* optimized_clear_value
) noexcept
{
	if (!device)
		return nullptr;

	Microsoft::WRL::ComPtr<ID3D12Resource> resource;

	HRESULT hr = device->CreateCommittedResource(
		&heap_properties,
		flags,
		&resource_desc,
		initial_state,
		optimized_clear_value,
		IID_PPV_ARGS(&resource)
	);

	if (FAILED(hr))
		return nullptr;

	return resource;
}

Microsoft::WRL::ComPtr<ID3D12Resource> create_placed_resource(
	ID3D12Device4* device,
	ID3D12Heap* heap,
	UINT64 heap_offset,
	const D3D12_RESOURCE_DESC& resource_desc,
	D3D12_RESOURCE_STATES initial_state,
	D3D12_HEAP_FLAGS flags,
	const D3D12_CLEAR_VALUE* optimized_clear_value
) noexcept
{
	if (!device || !heap)
		return nullptr;

	Microsoft::WRL::ComPtr<ID3D12Resource> resource;

	HRESULT hr = device->CreatePlacedResource(
		heap,
		heap_offset,
		&resource_desc,
		initial_state,
		optimized_clear_value,
		IID_PPV_ARGS(&resource)
	);

	if (FAILED(hr))
		return nullptr;

	return resource;
}


Microsoft::WRL::ComPtr<ID3D12Resource> copy_buffer_to_resource_and_get_intermediary(
	ID3D12Device4* device,
	ID3D12GraphicsCommandList2* command_list,
	ID3D12Resource* dest,
	UINT64 dest_offset_in_bytes,
	const void* data,
	UINT64 data_size_in_bytes
)
{
	if (!device || !command_list || !dest)
		throw std::invalid_argument{"invalid nullptr argument"};

	if (data_size_in_bytes == 0)
		return nullptr;

	if (!data)
		throw std::invalid_argument{ "data is nullptr" };

	const auto desc = dest->GetDesc();
	if (desc.Width < dest_offset_in_bytes + data_size_in_bytes)
		throw std::out_of_range{"out of range location specified"};

	auto intermediary = create_commited_resource(
		device,
		easy::heap_property_upload(),
		easy::resource_desc_buffer(data_size_in_bytes),
		D3D12_RESOURCE_STATE_GENERIC_READ
	);

	if (!intermediary)
		throw std::runtime_error{"something went wrong with creating a commited resource"};//should not happen if gets to this point but still

	void* CPU_local_pointer = nullptr;
	D3D12_RANGE read_range{ 0, 0 };

	// map CPU local pointer to the GPU, (with 0 read range)
	execute_and_test_hresult(
		intermediary->Map(0, &read_range, &CPU_local_pointer)
	);

	// the CPU side pointer and resources internal pointers are mapped together, so now memcpy CPU side mem copies to the resource internal pointer
	memcpy(CPU_local_pointer, data, data_size_in_bytes);

	// unmap the CPU local pointer
	intermediary->Unmap(0, nullptr);

	// issue command
	command_list->CopyBufferRegion(
		dest,
		dest_offset_in_bytes,
		intermediary.Get(),
		0,
		data_size_in_bytes
	);

	return intermediary;
}


bool check_feature_support(IDXGIFactory4* factory, DXGI_FEATURE feature) noexcept
{
	bool allow_tearing = false;
	Microsoft::WRL::ComPtr<IDXGIFactory5> factory5;
	if (SUCCEEDED(factory->QueryInterface(IID_PPV_ARGS(&factory5))))
		if (SUCCEEDED(factory5->CheckFeatureSupport(feature, &allow_tearing, sizeof(allow_tearing))))
			allow_tearing = true;

	return allow_tearing;
}


*/