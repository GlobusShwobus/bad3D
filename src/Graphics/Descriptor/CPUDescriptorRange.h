#pragma once

#include <cstdint>
#include <d3d12.h>

#include "Tools/ViewPtr.h"
#include "Graphics/Common/Defs.h"

class CPUDescriptorAllocator;

class CPUDescriptorRange
{
public:

	constexpr CPUDescriptorRange() noexcept
		: mHandle{ UNINITALIZED_UINT64 }
		, mSourceHeapOffset(UNINITALIZED_UINT32)
		, mSize(UNINITALIZED_UINT32)
		, mStride(UNINITALIZED_UINT32)
		, mAllocator(nullptr)
		, mPageIndex(UNINITALIZED_UINT32)
	{
	}

	CPUDescriptorRange(
		D3D12_CPU_DESCRIPTOR_HANDLE handle,
		uint32_t source_heap_offset,
		uint32_t size,
		uint32_t stride,
		CPUDescriptorAllocator* allocator,
		uint32_t page_index
	)
		: mSourceHeapOffset(source_heap_offset)
		, mSize(size)
		, mStride(stride)
		, mAllocator(allocator)
		, mPageIndex(page_index)
	{
		mHandle.ptr = handle.ptr + (uint64_t(stride) * source_heap_offset);
	}

	~CPUDescriptorRange();

	CPUDescriptorRange(const CPUDescriptorRange&) = delete;
	CPUDescriptorRange& operator=(const CPUDescriptorRange&) = delete;

	CPUDescriptorRange(CPUDescriptorRange&& rhs) noexcept
		: mHandle(rhs.mHandle)
		, mSourceHeapOffset(rhs.mSourceHeapOffset)
		, mSize(rhs.mSize)
		, mStride(rhs.mStride)
		, mAllocator(rhs.mAllocator)
		, mPageIndex(rhs.mPageIndex)
	{
		rhs.mAllocator = nullptr;
		rhs.mHandle.ptr = UNINITALIZED_UINT64;
	}

	CPUDescriptorRange& operator=(CPUDescriptorRange&& rhs) noexcept;

	bool IsNull() const noexcept {
		return mHandle.ptr == UNINITALIZED_UINT64;
	}

	D3D12_CPU_DESCRIPTOR_HANDLE GetHandle(uint32_t index) const noexcept {
		assert(index < mSize);
		return D3D12_CPU_DESCRIPTOR_HANDLE{ mHandle.ptr + (index * uint64_t(mStride)) };
	}

	uint32_t GetNumDescriptors() const noexcept {
		return mSize;
	}

	uint32_t GetStride() const noexcept {
		return mStride;
	}

private:

	void Free();

	ViewPtr<CPUDescriptorAllocator> mAllocator;
	D3D12_CPU_DESCRIPTOR_HANDLE mHandle;

	uint32_t mPageIndex;
	uint32_t mSourceHeapOffset;
	uint32_t mSize;
	uint32_t mStride;
};