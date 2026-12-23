#pragma once

#include <cstdint>
#include <d3d12.h>

#include "Graphics/Resource/GPUResource.h"
#include "Common/ViewPtr.h"

class GPUResourceAlloc
{
public:

    GPUResourceAlloc()
        :mResource(nullptr)
        , mOffsetInResource(0ull)
        , mBytesSize(0ull)
        , mCPUAddress(nullptr)
        , mGPUAddress(D3D12_GPU_VIRTUAL_ADDRESS(NULL))
    {
    }

    GPUResourceAlloc(
        ViewPtr<GPUResource> resource,
        uint64_t offset_from_resource_start,
        uint64_t size_in_bytes, void* CPUptr,
        D3D12_GPU_VIRTUAL_ADDRESS GPUptr
    )
        :mResource(resource)
        , mOffsetInResource(offset_from_resource_start)
        , mBytesSize(size_in_bytes)
        , mCPUAddress(CPUptr)
        , mGPUAddress(GPUptr)
    {
    }

    bool IsNull() const noexcept {
        return mResource->IsNull();
    }

    ID3D12Resource* GetID3D12Resource() const {
        return mResource->GetID3D12Resource();
    }

    GPUResource* GetGPUResource() const {
        return mResource.Get();
    }

    uint64_t GetOffsetInResource() const noexcept {
        return mOffsetInResource;
    }

    uint64_t GetBytesSize() const {
        return mBytesSize;
    }

    void* MappedCPUAddress() const {
        return mCPUAddress;
    }

    D3D12_GPU_VIRTUAL_ADDRESS GPUVirtualAddress() const {
        return mGPUAddress;
    }

private:

    ViewPtr<GPUResource> mResource;
    uint64_t mOffsetInResource;                         
    uint64_t mBytesSize;

    void* mCPUAddress;               
    D3D12_GPU_VIRTUAL_ADDRESS mGPUAddress;   
};