#pragma once

#include <unordered_map>
#include <vector>

#include <d3d12.h>

#include "App/Resource/ResourceState.h"

class GPUResource;

class ResourceStateTracker
{
public:
	ResourceStateTracker() = default;

	//push a resource barrier to the resource state tracker
	void ResourceBarrier(const D3D12_RESOURCE_BARRIER& barrier);

	// push a transition resource barrier
	void TransitionBarrier(
		ID3D12Resource* resource, 
		D3D12_RESOURCE_STATES stateAfter, 
		UINT subResource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES
	);

	void TransitionBarrier(
		const GPUResource& resource, 
		D3D12_RESOURCE_STATES stateAfter,
		UINT subResource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES
	);

	// push UAV resource barrier for the given resource
	// non-null == for this specific resource
	// null == for any UAV resource
	// but since im an asshole i don't allow null
	void UAVBarrier(const GPUResource* resource);


	// push an aliasing barrier for the given resource
	// beforeResource == The resource currently occupying the space in the heap.
	// afterResource == The resource that will be occupying the space in the heap.
	// 
	// Either the beforeResource or the afterResource parameters can be NULL which
	// indicates that any placed or reserved resource could cause aliasing.
	void AliasBarrier(const GPUResource* resourceBefore = nullptr, const GPUResource* resourceAfter = nullptr);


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



// THIS METHOD SHOULD BE IN COMMAND LIST
// 
// resolve pending barriers by looking up central map and then attaching the before states
//
// intended use case: resolve any pending barriers before passing the relevant command list to the command queue. 
// new commands can't be in front of the command list so a new command list must be used to resolve the issue
// (currently it seems as the resolve pending barriers must be done with every command list)
std::vector<D3D12_RESOURCE_BARRIER> resolve_pending_barriers(std::vector<D3D12_RESOURCE_BARRIER> pending_barriers, const CentralResourceStateMap& central_map);


// THIS METHOD SHOULD BE IN COMMAND LIST
// 
// sync up command list local state map to the central state map
//
// intended use case: after resolving pending barriers and the relevant command list is closed
void sync_central_resource_tracker_with_local(CentralResourceStateMap& central, LocalResourceStateMap local);