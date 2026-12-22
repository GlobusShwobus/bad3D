#pragma once

#include <memory>
#include <deque>

#include <d3d12.h>

#include "Graphics/Common/Defs.h"
#include "Tools/ViewPtr.h"
#include "Graphics/Engine/Device.h"

class GPUResourceAlloc;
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

    ViewPtr<GPUResourcePage> RequestPage();

    using PageDeque = std::deque<std::unique_ptr<GPUResourcePage>>;

    Device& mDevice;

    // a pool of memory pages
    PageDeque mAllPages;
    PageDeque mFreePages;

    ViewPtr<GPUResourcePage> mCurrentPage;

    uint64_t mPageSize;
};