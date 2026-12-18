#pragma once

#include <cstdint>
#include <memory>
#include <vector>
#include <d3d12.h>
#include <wrl/client.h>

#include <App/Engine/Device.h>

class DynamicUploadBuffer;
class ResourceStateTracker;
class GPUDescriptorStager;
class GPUResource;

class CommandList
{
public:

	void TransitionBarrier(ID3D12Resource* resource, D3D12_RESOURCE_STATES state_after, uint32_t subResource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, bool flush_barriers = false);
	void TransitionBarrier(const GPUResource& resource, D3D12_RESOURCE_STATES state_after, uint32_t subResource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, bool flush_barriers = false);
	
	void CopyResource(GPUResource& dstRes, const GPUResource& srcRes);


	void SetGraphicsDynamicConstantBuffer(uint32_t root_index, uint64_t size_in_bytes, const void* data);

	void SetShaderResourceView(
		uint32_t root_table_index,
		uint32_t offset_in_root_table,
		const GPUResource& resource,          //these two should be combined prob
		D3D12_CPU_DESCRIPTOR_HANDLE CPUHandle,//
		D3D12_RESOURCE_STATES stateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
		UINT firstSubresource = 0,
		UINT numSubresources = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES);

	void Draw(uint32_t vertex_count, uint32_t instance_count, uint32_t start_vertex, uint32_t start_instance);

protected:

	void FlushResourceBarriers();

	void TrackResource(Microsoft::WRL::ComPtr<ID3D12Object> object);

private:

	Device& mDevice;

	D3D12_COMMAND_LIST_TYPE mType;
	Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList2> mID3D12CommandList;
	Microsoft::WRL::ComPtr<ID3D12CommandAllocator> mID3D12CommandAllocator;

	// keep track of the currently bound root signature to minimize root signature changes
	ID3D12RootSignature* mRootSignature;

	// keep track of the currently bound popeline state object to minimize PSO changes
	ID3D12PipelineState* mPipelineState;

	// Resource created in an upload heap. Useful for drawing of dynamic geometry or
	// for uploading constant buffer data that changes every draw call.
	std::unique_ptr<DynamicUploadBuffer> mUploadBuffer;

	// Resource state tracker is used by the command list to track (per command list)
	// the current state of a resource.
	std::unique_ptr<ResourceStateTracker> mResourceTracker;

	// The GPU descriptor stager allows for CPU visible descriptors to be staged for the GPU
	std::unique_ptr<GPUDescriptorStager> mGPUDescriptorSagers[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES];

	// Keep track of the currently bound descriptor heaps. Only change descriptor heaps if
	// they are different than the currently bound descriptor heaps.
	ID3D12DescriptorHeap* mDescriptorHeaps[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES];

	// objects that are being tracked by the command list that can not be deleted until
	// they're done executing on the command queue. references are released when the command list is reset
	std::vector<Microsoft::WRL::ComPtr<ID3D12Object>> mTrackedObjects;
};

/*
	// For copy queues, it may be necessary to generate mips while loading textures.
	// Mips can't be generated on copy queues but must be generated on compute or
	// direct queues. In this case, a Compute command list is generated and executed
	// after the copy queue is finished uploading the first sub resource.
	
	std::shared_ptr<CommandList> m_ComputeCommandList;


	// Pipeline state object for Mip map generation.
	std::unique_ptr<GenerateMipsPSO> m_GenerateMipsPSO;

	// Pipeline state object for converting panorama (equirectangular) to cubemaps
	std::unique_ptr<PanoToCubemapPSO> m_PanoToCubemapPSO;
*/