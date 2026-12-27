#include "Graphics/Engine/CommandList.h"

#include <assert.h>
#include <unordered_map>
#include <queue>
#include <functional>
#include <stdexcept>

#include "Graphics/Pipeline/RootSignature.h"
#include "Graphics/Resource/ResourceState.h"
#include "Graphics/Resource/GPUResource.h"
#include "Graphics/Resource/DSVResource.h"
#include "Graphics/Resource/DynamicUploadBuffer.h"

#include "Graphics/Resource/CentralResourceStateTracker.h"

#include "Common/ThrowIfFailed.h"
#include "Common/ViewPtr.h"
#include "Common/Defs.h"


class ResourceStateTracker
{
public:
	ResourceStateTracker() = default;

	//push a resource barrier to the resource state tracker
	void PushResourceBarrier(const D3D12_RESOURCE_BARRIER& barrier) {
		// non transition barriers don't require state tracking
		if (barrier.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION) {
			mResourceBarriers.push_back(barrier);
			return;
		}

		const D3D12_RESOURCE_TRANSITION_BARRIER& transition = barrier.Transition;
		const auto it = mLocalResourceMap.find(transition.pResource);

		// if the resource is already tracked locally, meaning this is a second insertion, then we know the before state, which is the after state from the last time (also cancer)
		if (it != mLocalResourceMap.end()) {
			const ResourceState& state = it->second;

			// if the new transition applies to all sub resources
			// then a new transition must be pushed for each subresource transition (where after state does not already equal transions after state - slight optimization)
			if (transition.Subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES && !state.IsUniform()) {
				for (const auto& subresource : state) {
					if (transition.StateAfter != subresource.second) {
						D3D12_RESOURCE_BARRIER new_barrier = barrier;
						new_barrier.Transition.Subresource = subresource.first;
						new_barrier.Transition.StateBefore = subresource.second;
						mResourceBarriers.push_back(new_barrier);
					}
				}
			}
			else { // the transition applies to a single specific subresource then push only that
				const D3D12_RESOURCE_STATES before_state_for_subresource = state.GetState(transition.Subresource);
				if (transition.StateAfter != before_state_for_subresource) {
					D3D12_RESOURCE_BARRIER new_barrier = barrier;
					new_barrier.Transition.StateBefore = before_state_for_subresource;
					mResourceBarriers.push_back(new_barrier);
				}
			}
		}
		else { // if the resource is not yet tracked locally, then we do not know the before state. push it to the pending barrier to resolve later
			mPendingResourceBarriers.push_back(barrier);
		}

		// whether the resource has been tracked or not before this call, its final state is pushed, possibly replacing the previously known state of the resource
		mLocalResourceMap[transition.pResource].SetState(transition.Subresource, transition.StateAfter);
	}

	// call this when command list is reset
	void Reset() {
		mPendingResourceBarriers.clear();
		mResourceBarriers.clear();
		mLocalResourceMap.clear();
	}

	void CommitResolvedBarriers(ID3D12GraphicsCommandList* command_list) {
		FlushBarriers(command_list, mResourceBarriers);
	}

	void ResolveAndCommitPendingBarriers(ID3D12GraphicsCommandList* command_list, const CentralResourceStateTracker& central_map) {
		std::vector<D3D12_RESOURCE_BARRIER> resource_barriers;
		resource_barriers.reserve(mPendingResourceBarriers.size());

		for (const D3D12_RESOURCE_BARRIER& barrier : mPendingResourceBarriers)
		{
			// non transitions do not need to be resolved (though this case should not happen to begin with)
			if (barrier.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION)
				continue;

			const D3D12_RESOURCE_TRANSITION_BARRIER& transition = barrier.Transition;
			const auto& it = central_map.Find(transition.pResource);

			// resolve if the central map tracks the resource (which is always should...), otherwise not possible and something will break at somepoint
			if (it != central_map.End()) {
				// if all subresources are being transitioned and there are multiple subresources of the resource that are in different state
				const ResourceState& state = it->second;
				if (transition.Subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES && !state.IsUniform()) {
					// transition all subresources
					for (const auto& subresource : state) {
						if (transition.StateAfter != subresource.second) {
							D3D12_RESOURCE_BARRIER new_barrier = barrier;
							new_barrier.Transition.Subresource = subresource.first;
							new_barrier.Transition.StateBefore = subresource.second;
							resource_barriers.push_back(new_barrier);
						}
					}
				}
				else {
					// no subresources need to be transitioned. just add as single barrier if needed
					D3D12_RESOURCE_STATES state = (it->second).GetState(transition.Subresource);
					if (transition.StateAfter != state) {
						D3D12_RESOURCE_BARRIER new_barrier = barrier;
						new_barrier.Transition.StateBefore = state;
						resource_barriers.push_back(new_barrier);
					}
				}
			}
		}

		FlushBarriers(command_list, resource_barriers);
	}

	void CommitFinalKnownStatesToGlobal(CentralResourceStateTracker& central)
	{
		// commit final resource states to the global resource state map
		for (const auto& resource_state : mLocalResourceMap)
		{
			auto it = central.Find(resource_state.first);
			it->second = resource_state.second;
		}

		mLocalResourceMap.clear();
	}

protected:

	void FlushBarriers(ID3D12GraphicsCommandList* command_list, std::vector<D3D12_RESOURCE_BARRIER>& barreirs) {

		const UINT num_barreirs = static_cast<UINT>(barreirs.size());

		if (num_barreirs > 0)
			command_list->ResourceBarrier(num_barreirs, barreirs.data());

		barreirs.clear();
	}

private:
	// Pending resource transitions are committed before a command list
	// is executed on the command queue. This guarantees that resources will
	// be in the expected state at the beginning of a command list.
	std::vector<D3D12_RESOURCE_BARRIER> mPendingResourceBarriers;

	// Resource barriers that need to be committed to the command list.
	std::vector<D3D12_RESOURCE_BARRIER> mResourceBarriers;

	// The final (last known state) of the resources within a command list.
	// The final resource state is committed to the global resource state when the 
	// command list is closed but before it is executed on the command queue.
	std::unordered_map<ID3D12Resource*, ResourceState> mLocalResourceMap;
};

class GPUDescriptorStager
{
public:

	GPUDescriptorStager(
		Device& device,
		D3D12_DESCRIPTOR_HEAP_TYPE type,
		uint32_t numDescriptorsPerHeap = 1024
	)
		: mDevice(device)
		, mGPUHeapType(type)
		, mGPUHeapSize(numDescriptorsPerHeap)
		, mIncrementSize(UNINITALIZED_UINT32)
		, mRootTableBitMap(UNINITALIZED_UINT32)
		, mStaleTableBitMap(UNINITALIZED_UINT32)
		, mRootParameterCount(UNINITALIZED_UINT32)
		, mRootSignatureParsed(false)
		, mCurrentGPUHandle{ UNINITALIZED_UINT64 }
		, mCurrentCPUHandle{ UNINITALIZED_UINT64 }
		, mCurrentHeapFreeHandles(0)
	{
		// the only two GPU visible type heaps
		if (mGPUHeapType != D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV &&
			mGPUHeapType != D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER) {
			throw std::invalid_argument{ "Invalid heap type for GPU visible heaps" };
		}

		mIncrementSize = mDevice.GetDescriptorHandleIncrementSize(mGPUHeapType);

		mStagedHandles = std::make_unique<D3D12_CPU_DESCRIPTOR_HANDLE[]>(mGPUHeapSize);
	}

	void StageDescriptors(uint32_t root_table_index, uint32_t offset_in_table, uint32_t num_descriptors, const D3D12_CPU_DESCRIPTOR_HANDLE srcDesc)
	{
		if (!mRootSignatureParsed)
			throw std::runtime_error{ "operations without parsing a root signature are invalid" };

		if (root_table_index >= mRootParameterCount ||
			!(mRootTableBitMap & (1u << root_table_index)))
			throw std::out_of_range{ "root_table_index is not a valid table in the root signature" };

		RootParameter& rootparameter = mRootParams[root_table_index];

		if ((offset_in_table + num_descriptors) > rootparameter.size)
			throw std::length_error{ "number of descriptors exeeds the number expected by the tabelerino" };

		// keep in mind since the table cache is mapped to the handle cache, the handle cache is written here as well
		D3D12_CPU_DESCRIPTOR_HANDLE* dstDescriptor = (rootparameter.begin + offset_in_table);
		for (uint32_t i = 0; i < num_descriptors; ++i)
			dstDescriptor[i].ptr = srcDesc.ptr + (SIZE_T(i) * mIncrementSize);

		// Set the root parameter index bit to make sure the descriptor table at that index is bound to the command list.
		mStaleTableBitMap |= (1 << root_table_index);
	}

	void CommitForDraw(CommandList& commandList) {
		CommitStagedDescriptors(commandList, &ID3D12GraphicsCommandList2::SetGraphicsRootDescriptorTable);
	}
	void CommitForDispatch(CommandList& commandList) {
		CommitStagedDescriptors(commandList, &ID3D12GraphicsCommandList2::SetComputeRootDescriptorTable);
	}

	D3D12_GPU_DESCRIPTOR_HANDLE CopyDescriptor(CommandList& commandList, D3D12_CPU_DESCRIPTOR_HANDLE cpu_descriptor) {
		if (!mRootSignatureParsed)
			throw std::runtime_error{ "operations without parsing a root signature are invalid" };

		if (!mCurrentHeap || mCurrentHeapFreeHandles < 1)
		{
			mCurrentHeap = RequestDescriptorHeap();
			mCurrentCPUHandle = mCurrentHeap->GetCPUDescriptorHandleForHeapStart();
			mCurrentGPUHandle = mCurrentHeap->GetGPUDescriptorHandleForHeapStart();
			mCurrentHeapFreeHandles = mGPUHeapSize;

			commandList.SetDescriptorHeap(mGPUHeapType, mCurrentHeap.Get());

			// When updating the descriptor heap on the command list, all descriptor
			// tables must be (re)recopied to the new descriptor heap (not just
			// the stale descriptor tables).
			mStaleTableBitMap = mRootTableBitMap;
		}

		D3D12_GPU_DESCRIPTOR_HANDLE hGPU = mCurrentGPUHandle;
		mDevice->CopyDescriptorsSimple(
			1,
			mCurrentCPUHandle,
			cpu_descriptor,
			mGPUHeapType
		);

		mCurrentCPUHandle.ptr = mCurrentCPUHandle.ptr + (1ull * mIncrementSize);
		mCurrentGPUHandle.ptr = mCurrentGPUHandle.ptr + (1ull * mIncrementSize);
		mCurrentHeapFreeHandles -= 1;

		return hGPU;
	}

	void ParseRootSignature(const RootSignature& rootsig) {
		// clean out the previous layout

		//for (RootParameter& param : mRootParams)
		//	param.Reset();
		//
		//std::fill_n(mStagedHandles.get(), mGPUHeapSize, D3D12_CPU_DESCRIPTOR_HANDLE{ 0 });

		mStaleTableBitMap = 0;

		mRootTableBitMap = (mGPUHeapType == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)
			? rootsig.GetDescriptorTableBitMap()
			: rootsig.GetSamplerTableBitMap();

		mRootParameterCount = rootsig.GetParameterCount();

		uint32_t offset = 0;
		for (uint32_t bits = mRootTableBitMap; bits != 0; bits &= bits - 1) { // brian kernighan's bit manip trick
			DWORD index;
			_BitScanForward(&index, bits);

			const UINT num_descriptors = rootsig.GetNumDescriptorsForTable(index);

			if (num_descriptors > mGPUHeapSize - offset)
				throw std::length_error{ "past the end" };

			mRootParams[index].size = num_descriptors;
			mRootParams[index].begin = mStagedHandles.get() + offset;
			offset += num_descriptors;
		}

		mRootSignatureParsed = true;
	}

	// reset used descriptors. This should only be done only when the command queue is not referencing any descs.
	void Reset() {
		mReusableHeaps = mAllHeaps;
		mCurrentHeap.Reset();
		mCurrentCPUHandle = { UNINITALIZED_UINT64 };
		mCurrentGPUHandle = { UNINITALIZED_UINT64 };
		mCurrentHeapFreeHandles = 0;
		mRootTableBitMap = 0;
		mStaleTableBitMap = 0;
		mRootSignatureParsed = false;
		
		// reset the table cache (whole thing, not just param count)
		for (int i = 0; i < ROOT_SIGNATURE_ROOT_PARAMETER_COUNT_MAX; i++)
			mRootParams[i].Reset();
	}

private:

	void CommitStagedDescriptors(CommandList& commandList, std::function<void(ID3D12GraphicsCommandList2*, UINT, D3D12_GPU_DESCRIPTOR_HANDLE)> setfunc)
	{
		if (!mRootSignatureParsed)
			throw std::runtime_error{ "operations without parsing a root signature are invalid" };

		// Compute the number of descriptors that need to be copied 
		uint32_t numDescriptorsToCommit = ComputeStaleDescriptorCount();

		// if nothing to do
		if (numDescriptorsToCommit == 0)
			return;

		// if the current heap is null or not enough space in it, request a new one and importantly (re)set the descriptor heap
		if (!mCurrentHeap || mCurrentHeapFreeHandles < numDescriptorsToCommit)
		{
			mCurrentHeap = RequestDescriptorHeap();
			mCurrentCPUHandle = mCurrentHeap->GetCPUDescriptorHandleForHeapStart();
			mCurrentGPUHandle = mCurrentHeap->GetGPUDescriptorHandleForHeapStart();
			mCurrentHeapFreeHandles = mGPUHeapSize;

			commandList.SetDescriptorHeap(mGPUHeapType, mCurrentHeap.Get());

			// when changing the heap, all descriptors must be copied over, obviously because the new heap is new
			mStaleTableBitMap = mRootTableBitMap;
		}

		// copy staged descriptors to the shader visible heap and set the graphics/compute root descriptor table
		for (uint32_t bits = mStaleTableBitMap; bits != 0; bits &= bits - 1) {
			DWORD index;
			_BitScanForward(&index, bits);

			const uint32_t srcSize = mRootParams[index].size;
			D3D12_CPU_DESCRIPTOR_HANDLE* srcHandle = mRootParams[index].begin;

			uint32_t destSizes[] = { srcSize };
			D3D12_CPU_DESCRIPTOR_HANDLE destHandles[] = { mCurrentCPUHandle };

			mDevice->CopyDescriptors(
				1,             // how many destinations
				destHandles,   // destinations
				destSizes,     // sizes of all destinations, here this number must be == how many destinations
				srcSize,       // source size
				srcHandle,	   // source source
				nullptr,       // if many sources then sizes of sources
				mGPUHeapType   // type
			);

			setfunc(commandList.GetID3D12GraphicsCommandList(), static_cast<UINT>(index), mCurrentGPUHandle);
			mCurrentCPUHandle.ptr = mCurrentCPUHandle.ptr + (static_cast<uint64_t>(srcSize) * mIncrementSize);
			mCurrentGPUHandle.ptr = mCurrentGPUHandle.ptr + (static_cast<uint64_t>(srcSize) * mIncrementSize);
			mCurrentHeapFreeHandles -= srcSize;
		}

		// everything is commited
		mStaleTableBitMap = 0;
	}

	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> RequestDescriptorHeap() {
		Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> descriptorHeap;

		if (!mReusableHeaps.empty())
		{
			descriptorHeap = mReusableHeaps.front();
			mReusableHeaps.pop();
		}
		else {
			descriptorHeap = mDevice.CreateDescriptorHeap(mGPUHeapType, mGPUHeapSize, true);
			mAllHeaps.push(descriptorHeap);
		}

		return descriptorHeap;
	}

	// Compute the number of stale descriptors that need to be copied
	// to GPU visible descriptor heap.
	uint32_t ComputeStaleDescriptorCount() const {
		// compute the numer of handles that need to be updated
		uint32_t num_stale_descriptors = 0;
		for (uint32_t bits = mStaleTableBitMap; bits != 0; bits &= bits - 1) {
			DWORD index;
			_BitScanForward(&index, bits);
			num_stale_descriptors += mRootParams[index].size;
		}

		return num_stale_descriptors;
	}

	//A structure that represents a descriptor table entry in the root signature.
	struct RootParameter
	{
		RootParameter()
			:size(0), begin(nullptr)
		{
		}

		void Reset() {
			size = 0;
			begin = nullptr;
		}

		uint32_t size;
		D3D12_CPU_DESCRIPTOR_HANDLE* begin;
	};

	Device& mDevice;

	// data for creating new GPU heaps + stride
	D3D12_DESCRIPTOR_HEAP_TYPE mGPUHeapType;
	uint32_t                   mGPUHeapSize;
	uint32_t                   mIncrementSize;

	// staged CPU side descriptor handles
	std::unique_ptr<D3D12_CPU_DESCRIPTOR_HANDLE[]> mStagedHandles;

	// root signature representation
	RootParameter mRootParams[ROOT_SIGNATURE_ROOT_PARAMETER_COUNT_MAX];
	uint32_t mRootTableBitMap;
	uint32_t mStaleTableBitMap;
	uint32_t mRootParameterCount;
	bool mRootSignatureParsed;

	// heaps
	std::queue<Microsoft::WRL::ComPtr<ID3D12DescriptorHeap>> mAllHeaps;
	std::queue<Microsoft::WRL::ComPtr<ID3D12DescriptorHeap>> mReusableHeaps;

	// current
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> mCurrentHeap;
	D3D12_GPU_DESCRIPTOR_HANDLE mCurrentGPUHandle;
	D3D12_CPU_DESCRIPTOR_HANDLE mCurrentCPUHandle;
	uint32_t                    mCurrentHeapFreeHandles;
};


CommandList::CommandList(Device& device, D3D12_COMMAND_LIST_TYPE type)
	: mDevice(device)
	, mType(type)
	, mRootSignature(nullptr)
	, mPipelineState(nullptr)
	, mDescriptorHeaps{nullptr}
{
	mID3D12CommandList = mDevice.CreateGraphicsCommandList(mType);
	mID3D12CommandAllocator = mDevice.CreateCommandAllocator(mType);

	mUploadBuffer = std::make_unique<DynamicUploadBuffer>(device);

	mResourceStateTracker = std::make_unique<ResourceStateTracker>();

	for (int i = 0; i < STAGER_COUNT; ++i)
		mGPUDescriptorSagers[i] =
			std::make_unique<GPUDescriptorStager>(device, static_cast<D3D12_DESCRIPTOR_HEAP_TYPE>(i));

	mID3D12CommandList->Reset(mID3D12CommandAllocator.Get(), nullptr);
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

		mResourceStateTracker->PushResourceBarrier(barrier);
	}

	if (flush_barriers) {
		FlushResourceBarriers();
	}
}

void CommandList::UAVBarrier(ID3D12Resource* resource, bool flush_barriers) {
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	barrier.UAV.pResource = resource;

	mResourceStateTracker->PushResourceBarrier(barrier);
}

void CommandList::AliasingBarrier(ID3D12Resource* before, ID3D12Resource* after, bool flush_barriers) {
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_ALIASING;
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	barrier.Aliasing.pResourceAfter = after;
	barrier.Aliasing.pResourceBefore = before;

	mResourceStateTracker->PushResourceBarrier(barrier);
}

void CommandList::FlushResourceBarriers() {
	mResourceStateTracker->CommitResolvedBarriers(mID3D12CommandList.Get());
}

void CommandList::CopyResource(ID3D12Resource* dstRes, ID3D12Resource* srcRes) {
	assert(dstRes && srcRes && "nullpointers");

	TransitionBarrier(dstRes, D3D12_RESOURCE_STATE_COPY_DEST);
	TransitionBarrier(srcRes, D3D12_RESOURCE_STATE_COPY_SOURCE);

	FlushResourceBarriers();

	mID3D12CommandList->CopyResource(dstRes, srcRes);

	TrackResource(dstRes);
	TrackResource(srcRes);
}

void CommandList::CopyBuffer(ID3D12Resource* dest, UINT64 dest_offset, const void* data, UINT64 size)
{
	if (size == 0) return;
	if (!dest || !data)
		throw std::invalid_argument{ "CopyBuffer: nullptr argument" };

	// needs to return the CPU pointer AND the page resource + offset
	const auto upload = mUploadBuffer->Allocate(size, 16);
	std::memcpy(upload.MappedCPUAddress(), data, size);

	TransitionBarrier(dest, D3D12_RESOURCE_STATE_COPY_DEST);
	FlushResourceBarriers();

	mID3D12CommandList->CopyBufferRegion(dest, dest_offset, upload.GetID3D12Resource(), upload.GetOffsetInResource(), size);
	TrackResource(dest);
}

void CommandList::SetGraphicsDynamicConstantBuffer(uint32_t root_index, uint64_t size_in_bytes, const void* data)
{
	// constant buffers must be 256 byte aligned
	auto heap_allocation = mUploadBuffer->Allocate(size_in_bytes, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);

	memcpy(heap_allocation.MappedCPUAddress(), data, size_in_bytes);

	mID3D12CommandList->SetGraphicsRootConstantBufferView(root_index, heap_allocation.GPUVirtualAddress());
}

void CommandList::SetGraphicsRootSignature(const RootSignature& rootSignature)
{
	auto id3d12rootsig = rootSignature.GetID3D12RootSignature();

	assert(id3d12rootsig);

	if (mRootSignature != id3d12rootsig) {
		mRootSignature = id3d12rootsig;

		for (int i = 0; i < STAGER_COUNT; ++i)
			mGPUDescriptorSagers[i]->ParseRootSignature(rootSignature);

		mID3D12CommandList->SetGraphicsRootSignature(mRootSignature);

		TrackResource(mRootSignature);
	}
}

void CommandList::SetPipelineState(ID3D12PipelineState* pipelineState)
{
	assert(pipelineState);

	if (mPipelineState != pipelineState)
	{
		mPipelineState = pipelineState;

		mID3D12CommandList->SetPipelineState(mPipelineState);

		TrackResource(mPipelineState);
	}
}

void CommandList::SetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY primitiveTopology)
{
	mID3D12CommandList->IASetPrimitiveTopology(primitiveTopology);
}

void CommandList::SetViewports(const std::vector<D3D12_VIEWPORT>& viewports)
{
	assert(viewports.size() < D3D12_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE);
	mID3D12CommandList->RSSetViewports(static_cast<UINT>(viewports.size()), viewports.data());
}

void CommandList::SetScissorRects(const std::vector<D3D12_RECT>& scissorRects)
{
	assert(scissorRects.size() < D3D12_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE);
	mID3D12CommandList->RSSetScissorRects(static_cast<UINT>(scissorRects.size()), scissorRects.data());
}

void CommandList::SetGraphics32BitConstants(uint32_t rootParameterIndex, uint32_t numConstants, const void* constants)
{
	mID3D12CommandList->SetGraphicsRoot32BitConstants(rootParameterIndex, numConstants, constants, 0);
}

void CommandList::SetIndexBuffer(D3D12_INDEX_BUFFER_VIEW view) {
	mID3D12CommandList->IASetIndexBuffer(&view);
}

void CommandList::SetVertexBuffer(uint32_t startSlot, D3D12_VERTEX_BUFFER_VIEW view) {
	mID3D12CommandList->IASetVertexBuffers(startSlot, 1, &view);
}


void CommandList::SetRenderTarget(ID3D12Resource* rt, D3D12_CPU_DESCRIPTOR_HANDLE rtv, ID3D12Resource* ds, D3D12_CPU_DESCRIPTOR_HANDLE dsv) 
{
	assert(rt);

	TransitionBarrier(rt, D3D12_RESOURCE_STATE_RENDER_TARGET);
	TrackResource(rt);

	D3D12_CPU_DESCRIPTOR_HANDLE* pDSV = nullptr;
	if (ds) {
		pDSV = &dsv;
		TransitionBarrier(ds, D3D12_RESOURCE_STATE_DEPTH_WRITE);
		TrackResource(ds);
	}
	FlushResourceBarriers();

	mID3D12CommandList->OMSetRenderTargets(1, &rtv, FALSE, pDSV);
}

void CommandList::SetShaderResourceView(
	uint32_t root_table_index,
	uint32_t offset_in_root_table,
	ID3D12Resource* resource,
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

	for (int i = 0; i < STAGER_COUNT; ++i)
		mGPUDescriptorSagers[i]->CommitForDraw(*this);

	mID3D12CommandList->DrawInstanced(vertex_count, instance_count, start_vertex, start_instance);
}

void CommandList::DrawIndexed(uint32_t indexCount, uint32_t instanceCount, uint32_t startIndex, int32_t baseVertex, uint32_t startInstance)
{
	FlushResourceBarriers();

	for (int i = 0; i < STAGER_COUNT; ++i)
		mGPUDescriptorSagers[i]->CommitForDraw(*this);

	mID3D12CommandList->DrawIndexedInstanced(indexCount, instanceCount, startIndex, baseVertex, startInstance);
}

void CommandList::ClearDSV(const DSVResource& dsv, D3D12_CLEAR_FLAGS clearFlags, float depth, uint8_t stencil)
{
	assert(dsv.GetID3D12Resource());

	TransitionBarrier(dsv.GetID3D12Resource(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, true);
	mID3D12CommandList->ClearDepthStencilView(dsv.DSV(), clearFlags, depth, stencil, 0, nullptr);

	TrackResource(dsv.GetID3D12Resource());
}

void CommandList::ClearRTV(ID3D12Resource* rt, D3D12_CPU_DESCRIPTOR_HANDLE rtv, const float clear_color[4]) {
	assert(rt);

	TransitionBarrier(rt, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, true);
	mID3D12CommandList->ClearRenderTargetView(rtv, clear_color, 0, nullptr);

	TrackResource(rt);
}

void CommandList::Close() {
	FlushResourceBarriers();
	ThrowIfFailed(mID3D12CommandList->Close());
}

void CommandList::CloseAndResolve(ID3D12GraphicsCommandList* pending_command_list, CentralResourceStateTracker& global_state_map)
{
	// flush any resolved barriers
	FlushResourceBarriers();

	ThrowIfFailed(mID3D12CommandList->Close());

	// resolve and flush pending barriers
	mResourceStateTracker->ResolveAndCommitPendingBarriers(pending_command_list, global_state_map);

	// commit final states to global
	mResourceStateTracker->CommitFinalKnownStatesToGlobal(global_state_map);
}

CommandList::~CommandList() = default;

void CommandList::TrackResource(ID3D12Object* object) {
	mTrackedObjects.push_back(object);
}

void CommandList::Reset() {
	ThrowIfFailed(mID3D12CommandAllocator->Reset());
	ThrowIfFailed(mID3D12CommandList->Reset(mID3D12CommandAllocator.Get(), nullptr));

	mResourceStateTracker->Reset();
	mUploadBuffer->Reset();

	ReleaseTrackedObjects();

	for (int i = 0; i < STAGER_COUNT; ++i)
		mGPUDescriptorSagers[i]->Reset();

	for (int i = 0; i < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES; ++i)
		mDescriptorHeaps[i] = nullptr;

	mRootSignature = nullptr;
	mPipelineState = nullptr;
	//m_ComputeCommandList = nullptr
}

void CommandList::ReleaseTrackedObjects() {
	mTrackedObjects.clear();
}
