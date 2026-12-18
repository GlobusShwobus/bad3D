#pragma once

#include <d3d12.h>
#include <wrl/client.h>

class GPUResource
{
public:

    ~GPUResource() noexcept = default;

    ID3D12Resource* GetID3D12Resource() const noexcept {
        return mResource.Get(); 
    }

    Microsoft::WRL::ComPtr<ID3D12Resource> GetComPtr() const noexcept {
        return mResource;
    }

    D3D12_GPU_VIRTUAL_ADDRESS GetGPUAddress() const noexcept { 
        return mAddress;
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

protected:

    friend class Device;

    GPUResource() = default;

    GPUResource(
        Microsoft::WRL::ComPtr<ID3D12Resource> resource
    );

private:
    Microsoft::WRL::ComPtr<ID3D12Resource> mResource;
    D3D12_GPU_VIRTUAL_ADDRESS mAddress;
};