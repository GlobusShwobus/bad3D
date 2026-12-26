#pragma once

#include <cstdint>
#include <memory>
#include <deque>

#include <d3d12.h>

#include "Common/Defs.h"
#include "Graphics/Engine/Device.h"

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
        ID3D12Resource* resource,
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
        return mResource;
    }

    ID3D12Resource* GetID3D12Resource() const {
        return mResource;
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

    ID3D12Resource* mResource;
    uint64_t mOffsetInResource;
    uint64_t mBytesSize;

    void* mCPUAddress;
    D3D12_GPU_VIRTUAL_ADDRESS mGPUAddress;
};

class GPUResourcePage;

class DynamicUploadBuffer
{
public:

    explicit DynamicUploadBuffer(Device& device, PageSize page_size = _2MB);

    ~DynamicUploadBuffer() = default;

    uint64_t GetPageSizeInBytes() const noexcept {
        return mPageSize;
    }

    GPUResourceAlloc Allocate(uint64_t size_in_bytes, uint64_t alignment);

    void Reset();

private:

    GPUResourcePage* RequestPage();

    Device& mDevice;

    // a pool of memory pages
    std::deque<std::unique_ptr<GPUResourcePage>> mAllPages;
    std::deque<GPUResourcePage*> mFreePages;

    GPUResourcePage* mCurrentPage;

    uint64_t mPageSize;
};