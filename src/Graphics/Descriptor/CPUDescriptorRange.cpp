#include "Graphics/Descriptor/CPUDescriptorRange.h"
#include "Graphics/Descriptor/CPUDescriptorAllocator.h"

CPUDescriptorRange::~CPUDescriptorRange() {
	Free();
}

CPUDescriptorRange& CPUDescriptorRange::operator=(CPUDescriptorRange&& rhs) noexcept
{
	if (this != &rhs)
	{
		// Free this descriptor if it points to anything.
		Free();
		mHandle = rhs.mHandle;
		mSourceHeapOffset = rhs.mSourceHeapOffset;
		mSize = rhs.mSize;
		mStride = rhs.mStride;
		mAllocator = rhs.mAllocator;
		mPageIndex = rhs.mPageIndex;

		rhs.mHandle.ptr = UNINITALIZED_UINT64;
		rhs.mAllocator = nullptr;
	}
	return *this;
}

void CPUDescriptorRange::Free()
{
	if (!IsNull() && mAllocator)
	{
		mAllocator->Free(mPageIndex, mSourceHeapOffset, mSize);

		mHandle.ptr = UNINITALIZED_UINT64;
		mAllocator = nullptr;
	}
}