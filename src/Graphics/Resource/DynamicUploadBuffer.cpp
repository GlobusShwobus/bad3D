#include "Graphics/Resource/DynamicUploadBuffer.h"

#include <new>
#include <stdexcept>

#include "Common/ThrowIfFailed.h"
#include "Common/Align.h"

class GPUResourcePage
{
public:

	GPUResourcePage(Device& device, uint64_t size_in_bytes)
		: mSizeInBytes(size_in_bytes)
		, mCurrentOffset(0)

	{
		D3D12_HEAP_PROPERTIES heap_property{};
		heap_property.Type = D3D12_HEAP_TYPE_UPLOAD;
		heap_property.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
		heap_property.CreationNodeMask = 1u;
		heap_property.VisibleNodeMask = 1u;
		heap_property.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;

		D3D12_HEAP_FLAGS flags = D3D12_HEAP_FLAG_NONE;

		D3D12_RESOURCE_DESC resource_desc{};
		resource_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
		resource_desc.Alignment = 0ull;
		resource_desc.Width = mSizeInBytes;
		resource_desc.Height = 1u;
		resource_desc.DepthOrArraySize = 1;
		resource_desc.MipLevels = 1;
		resource_desc.Format = DXGI_FORMAT_UNKNOWN;
		resource_desc.SampleDesc = { 1,0 };
		resource_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
		resource_desc.Flags = D3D12_RESOURCE_FLAG_NONE;

		mResource = device.CreateCommitedResource(
			heap_property,
			D3D12_HEAP_FLAG_NONE,
			resource_desc,
			D3D12_RESOURCE_STATE_GENERIC_READ); 


		mGPUPtr = mResource->GetGPUVirtualAddress();
		mResource->Map(0, nullptr, &mCPUPtr);
	}

	~GPUResourcePage() {
		mResource->Unmap(0, nullptr);

		mCPUPtr = nullptr;
		mGPUPtr = D3D12_GPU_VIRTUAL_ADDRESS(NULL);
	}

	bool HasSpace(uint64_t size_in_byes, uint64_t alignment) const noexcept {
		// add alignment to obj
		const std::size_t aligned_size = AlignUp(size_in_byes, alignment);
		// bump the offset to the correct position (the start pos must also be aligned)
		const std::size_t aligned_offset = AlignUp(mCurrentOffset, alignment);

		return aligned_offset + aligned_size <= mSizeInBytes;
	}

	GPUResourceAlloc Allocate(uint64_t size_in_bytes, uint64_t alignment) {
		if (!HasSpace(size_in_bytes, alignment))
			throw std::bad_alloc();    // Can't allocate space from page.

		// first align the size and offset positions
		std::size_t aligned_size = AlignUp(size_in_bytes, alignment);
		mCurrentOffset = AlignUp(mCurrentOffset, alignment);

		// create allocation
		GPUResourceAlloc allocation(
			mResource.Get(),
			mCurrentOffset,
			size_in_bytes,
			static_cast<uint8_t*>(mCPUPtr) + mCurrentOffset,
			mGPUPtr + mCurrentOffset
		);

		// bump offset 
		mCurrentOffset += aligned_size;

		return allocation;
	}

	// reset the page for reuse
	void Reset() noexcept {
		mCurrentOffset = 0;
	}

private:
	Microsoft::WRL::ComPtr<ID3D12Resource> mResource;

	uint64_t mSizeInBytes;
	uint64_t mCurrentOffset;

	//base ptr
	void* mCPUPtr;
	D3D12_GPU_VIRTUAL_ADDRESS mGPUPtr;
};


DynamicUploadBuffer::DynamicUploadBuffer(Device& device, PageSize page_size)
	:mDevice(device), mPageSize(static_cast<UINT64>(page_size)), mCurrentPage(nullptr)
{
	if (mDevice.IsNull())
		throw std::runtime_error{ "nullptr" };
}

DynamicUploadBuffer::~DynamicUploadBuffer() = default;

GPUResourcePage* DynamicUploadBuffer::RequestPage()
{
	if (!mFreePages.empty()) {
		GPUResourcePage* page = mFreePages.front();
		mFreePages.pop_front();
		return page;
	}

	auto newPage = std::make_unique<GPUResourcePage>(
		mDevice,
		mPageSize
	);

	GPUResourcePage* page = newPage.get();      // observe first
	mAllPages.push_back(std::move(newPage));    // then hand over ownership
	return page;
}

GPUResourceAlloc DynamicUploadBuffer::Allocate(std::size_t size_in_bytes, std::size_t alignment)
{
	// if requested size does not fit even a new page, then it's a bad request
	if (size_in_bytes > mPageSize)
		throw std::bad_alloc();

	// If there is no current page, or the requested allocation exceeds the
	// remaining space in the current page, request a new page.
	if (!mCurrentPage || !mCurrentPage->HasSpace(size_in_bytes, alignment))
		mCurrentPage = RequestPage();

	// bump offset
	return mCurrentPage->Allocate(size_in_bytes, alignment);
}

void DynamicUploadBuffer::Reset()
{
	mCurrentPage = nullptr;

	// reset all available pages (copy because mPagePool should retain its list of pages)
	mFreePages.clear();

	for (auto& page : mAllPages) {
		page->Reset();
		mFreePages.push_back(page.get());
	}
}