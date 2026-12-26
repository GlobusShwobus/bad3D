#include "Graphics/Resource/GPUResource.h"

#include <stdexcept>

#include "Common/Defs.h"
#include "Graphics/Resource/CentralResourceStateTracker.h"

GPUResource::GPUResource(
    CentralResourceStateTracker& tracker,
    Microsoft::WRL::ComPtr<ID3D12Resource> resource,
    D3D12_RESOURCE_STATES initial_state
)
    : mTracker(&tracker)
    , mResource(std::move(resource))
{
    if (!mResource)
        throw std::invalid_argument("nullptr");

    mTracker->AddTracker(mResource.Get(), initial_state);
}

void GPUResource::Reset() noexcept {
    if (mResource) {
        mTracker->RemoveTracker(mResource.Get()); // untrack first
        mResource.Reset();                        // then release
    }
}