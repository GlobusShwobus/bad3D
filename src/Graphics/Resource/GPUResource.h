#pragma once

#include <utility>

#include <d3d12.h>
#include <wrl/client.h>

class CentralResourceStateTracker;

class GPUResource
{
public:

    GPUResource() = default;

    GPUResource(
        CentralResourceStateTracker& tracker,
        Microsoft::WRL::ComPtr<ID3D12Resource> resource,
        D3D12_RESOURCE_STATES initial_state
    );

    ~GPUResource() { Reset(); }

    // no copy
    GPUResource(const GPUResource&) = delete;
    GPUResource& operator=(const GPUResource&) = delete;

    // comptr moves safely
    GPUResource(GPUResource&&) noexcept = default;

    // reset *this first, then move
    GPUResource& operator=(GPUResource&& other) noexcept {
        if (this != &other) {
            Reset();
            mTracker = other.mTracker;
            mResource = std::move(other.mResource);
        }
        return *this;
    }

    void Reset() noexcept;

    ID3D12Resource* GetID3D12Resource() const noexcept {
        return mResource.Get(); 
    }

    D3D12_GPU_VIRTUAL_ADDRESS GetGPUAddress() {
        return mResource->GetGPUVirtualAddress();
    }

    bool IsNull() const noexcept {
        return mResource == nullptr;
    }

    ID3D12Resource* operator->() noexcept {
        return mResource.Get();
    }

    const ID3D12Resource* operator->() const noexcept {
        return mResource.Get();
    }

private:
    CentralResourceStateTracker* mTracker = nullptr;
    Microsoft::WRL::ComPtr<ID3D12Resource> mResource;
};