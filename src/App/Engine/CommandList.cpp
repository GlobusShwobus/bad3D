#include "App/Engine/CommandList.h"

#include "App/Descriptor/GPUDescriptorStager.h"
#include "App/Resource/DynamicUploadBuffer.h"
#include "App/Resource/GPUResourceAlloc.h"
#include "App/Resource/ResourceStateTracker.h"
#include "App/Resource/GPUResource.h"

void CommandList::TransitionBarrier(const GPUResource& resource, D3D12_RESOURCE_STATES state_after, uint32_t subResource, bool flush_barriers) {
	TransitionBarrier(resource.GetID3D12Resource(), state_after, subResource, flush_barriers);
}

void CommandList::TransitionBarrier(ID3D12Resource* resource, D3D12_RESOURCE_STATES state_after, uint32_t subResource, bool flush_barriers) {
	if (resource) {
		D3D12_RESOURCE_BARRIER barrier{};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;

		// the before state does not matter as it will be resolved with the resource state tracker
		barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
		barrier.Transition.StateAfter = state_after;
		barrier.Transition.pResource = resource;
		barrier.Transition.Subresource = subResource;

		mResourceTracker->ResourceBarrier(barrier);
	}

	if (flush_barriers) {
		FlushResourceBarriers();
	}
}

void CommandList::CopyResource(GPUResource& dstRes, const GPUResource& srcRes)
{
	TransitionBarrier(dstRes, D3D12_RESOURCE_STATE_COPY_DEST);
	TransitionBarrier(srcRes, D3D12_RESOURCE_STATE_COPY_SOURCE);

	FlushResourceBarriers();

	mID3D12CommandList->CopyResource(dstRes.GetID3D12Resource(), srcRes.GetID3D12Resource());

	TrackResource(dstRes.GetComPtr());
	TrackResource(srcRes.GetComPtr());
}

void CommandList::SetGraphicsDynamicConstantBuffer(uint32_t root_index, uint64_t size_in_bytes, const void* data)
{
	// constant buffers must be 256 byte aligned
	auto heap_allocation = mUploadBuffer->Allocate(size_in_bytes, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);

	memcpy(heap_allocation.MappedCPUAddress(), data, size_in_bytes);

	mID3D12CommandList->SetGraphicsRootConstantBufferView(root_index, heap_allocation.GPUVirtualAddress());
}

void CommandList::SetShaderResourceView(
	uint32_t root_table_index,
	uint32_t offset_in_root_table,
	const GPUResource& resource,
	D3D12_CPU_DESCRIPTOR_HANDLE CPUHandle,
	D3D12_RESOURCE_STATES state_after,
	UINT first_subresource,
	UINT num_subresources
)
{
	if (num_subresources < D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES) {
		for (uint32_t i = 0; i < num_subresources; ++i)
			TransitionBarrier(resource, state_after, first_subresource + i);
	}
	else {
		TransitionBarrier(resource, state_after);
	}

	mGPUDescriptorSagers[D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV]->StageDescriptors(root_table_index, offset_in_root_table, 1, CPUHandle);
}

void CommandList::Draw(uint32_t vertex_count, uint32_t instance_count, uint32_t start_vertex, uint32_t start_instance)
{
	FlushResourceBarriers();

	for (int i = 0; i < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES; ++i)
		mGPUDescriptorSagers[i]->CommitForDraw();

	mID3D12CommandList->DrawInstanced(vertex_count,instance_count, start_vertex, start_instance);
}

void CommandList::FlushResourceBarriers()
{
	auto& barriers = mResourceTracker->mResourceBarriers;

	UINT num_barreirs = static_cast<UINT>(barriers.size());

	if (num_barreirs > 0)
		mID3D12CommandList->ResourceBarrier(num_barreirs, barriers.data());

	barriers.clear();
}

void CommandList::TrackResource(Microsoft::WRL::ComPtr<ID3D12Object> object)
{
	mTrackedObjects.push_back(object);
}


