#pragma once

#include <cstdint>
#include <memory>
#include <vector>
#include <d3d12.h>
#include <wrl/client.h>

#include <Graphics/Engine/Device.h>

// TODO:: the pipeline shit is not super good. I like the way D3D12 calls the steps, RS, OM, etc etc. I want that reflected as it is a lot simpler.

class RootSignature;
class GPUDescriptorStager;
class DynamicUploadBuffer;
class ResourceStateTracker;
class CentralResourceStateTracker;
class GPUResource;
class DSVResource;

class CommandList
{
public:

	void Reset();

	D3D12_COMMAND_LIST_TYPE GetCommandListType() const {
		return mType;
	}

	ID3D12GraphicsCommandList2* GetID3D12GraphicsCommandList() const {
		return mID3D12CommandList.Get();
	}

	// Transition a resource to some state. The before state does not have to be known because there might be many
	// command lists in different threads wishing to transition a resource. The before states should be resolved before
	// the command queue executes the commands.
	void TransitionBarrier(ID3D12Resource* resource, D3D12_RESOURCE_STATES state_after, uint32_t subResource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, bool flush_barriers = false);	
	
	// Add a UAV barrier to ensure that any writes to a resource have completed before reading from the resource
	void UAVBarrier(ID3D12Resource* resource = nullptr, bool flush_barriers = false);
	
	// Add an aliasing barrier to indicate a transition between usages of two different resources that occupy the same space in a heap
	void AliasingBarrier(ID3D12Resource* before = nullptr, ID3D12Resource* after = nullptr, bool flush_barriers = false);

	void FlushResourceBarriers();


	void CopyResource(ID3D12Resource* dstRes, ID3D12Resource* srcRes);

	void CopyBuffer(ID3D12Resource* dest, UINT64 dest_offset,
		const void* data, UINT64 size);

	void SetGraphicsDynamicConstantBuffer(uint32_t root_index, uint64_t size_in_bytes, const void* data);

	void SetGraphicsRootSignature(const RootSignature& rootSignature);
	void SetPipelineState(ID3D12PipelineState* pipelineState);
	void SetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY primitiveTopology);
	void SetViewports(const std::vector<D3D12_VIEWPORT>& viewports);
	void SetScissorRects(const std::vector<D3D12_RECT>& scissorRects);
	void SetGraphics32BitConstants(uint32_t rootParameterIndex, uint32_t numConstants, const void* constants);
	
	// in the future should work with a resoruce type? so it would also transition the resource and track it
	void SetIndexBuffer(D3D12_INDEX_BUFFER_VIEW view);
	// in the future should work with a resoruce type? so it would also transition the resource and track it, also per all resources
	void SetVertexBuffer(uint32_t startSlot, D3D12_VERTEX_BUFFER_VIEW view);


	// function assumes RTV state has already changed, as i currently do in main window + application. idk what to make of it in the future
	void SetRenderTarget(ID3D12Resource* rt, D3D12_CPU_DESCRIPTOR_HANDLE rtv, ID3D12Resource* ds, D3D12_CPU_DESCRIPTOR_HANDLE dsv);

	void SetShaderResourceView(
		uint32_t root_table_index,
		uint32_t offset_in_root_table,
		ID3D12Resource* resource,             //these two should be combined prob but don't have shader/texture class
		D3D12_CPU_DESCRIPTOR_HANDLE CPUHandle,//
		D3D12_RESOURCE_STATES stateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
		UINT firstSubresource = 0,
		UINT numSubresources = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES);

	void Draw(uint32_t vertex_count, uint32_t instance_count, uint32_t start_vertex, uint32_t start_instance);
	void DrawIndexed(uint32_t indexCount, uint32_t instanceCount, uint32_t startIndex, int32_t baseVertex, uint32_t startInstance);



	void ClearDSV(const DSVResource& dsv, D3D12_CLEAR_FLAGS clearFlags, float depth = 1.0f, uint8_t stencil = 0);
	void ClearRTV(ID3D12Resource* rt, D3D12_CPU_DESCRIPTOR_HANDLE rtv, const float clear_color[4]);

	void SetDescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE type, ID3D12DescriptorHeap* heap) {
		if (mDescriptorHeaps[type] != heap) {
			mDescriptorHeaps[type] = heap;
			BindDescriptorHeaps();
		}
	}

	void Close();
	void CloseAndResolve(ID3D12GraphicsCommandList* pending_command_list, CentralResourceStateTracker& global_state_map);

	~CommandList();

protected:

	friend class CommandQueue;

	CommandList(Device& device, D3D12_COMMAND_LIST_TYPE type);

	void TrackResource(ID3D12Object* object);

	void BindDescriptorHeaps() const {
		uint32_t numHeaps = 0;
		ID3D12DescriptorHeap* heaps[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES] = {};

		for (uint32_t i = 0; i < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES; ++i)
		{
			ID3D12DescriptorHeap* descriptorHeap = mDescriptorHeaps[i];
			if (descriptorHeap)
				heaps[numHeaps++] = descriptorHeap;
		}

		mID3D12CommandList->SetDescriptorHeaps(numHeaps, heaps);
	}

	void ReleaseTrackedObjects();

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
	std::unique_ptr<ResourceStateTracker> mResourceStateTracker;

	// The GPU descriptor stager allows for CPU visible descriptors to be staged for the GPU
	static constexpr uint32_t STAGER_COUNT = 2u;
	std::unique_ptr<GPUDescriptorStager> mGPUDescriptorSagers[STAGER_COUNT];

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