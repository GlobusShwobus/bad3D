#include "Graphics/Descriptor/CPUDescriptorAllocator.h"

#include <cassert>
#include <stdexcept>
#include <map>
#include <wrl/client.h>

#include "Graphics/Engine/Device.h"
#include "Graphics/Descriptor/CPUDescriptorRange.h"

class CPUDescriptorBiMap
{
public:

	CPUDescriptorBiMap(
		Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> heap,
		uint32_t num_descriptors,
		uint32_t heap_increment_size
	)
		: mHeap(heap)
		, mFreeDescCount(num_descriptors)
	{
		mHeapStart = mHeap->GetCPUDescriptorHandleForHeapStart();

		// if DescriptorHeap constructor didn't throw then we're gucci
		// initalize the free list
		AddNewBlock(0, mFreeDescCount);
	}

	// return: true if successfully created a block
	// offset_out - the offset position from the start in the internal descriptor heap
	bool CreateBlock(uint32_t num_descriptors, uint32_t& offset_out) {
		// if the demand is too big to satisfy, return false
		if (num_descriptors > mFreeDescCount)
			return false;

		// find the first contiguous block that satisfies the size, if no such block exists return false
		const auto sizeIt = mSizeMap.lower_bound(num_descriptors);
		if (sizeIt == mSizeMap.end())
			return false;

		// The fitting block may be larger than the requested amount which means the fitting block must be split. 
		// The fitting block will be removed from the bimap and a resized one reinserted. For this some values need caching.
		const auto erased_block_size = sizeIt->first;
		const auto offset_map_it = sizeIt->second;
		const auto erased_block_offset = offset_map_it->first;

		mSizeMap.erase(sizeIt);
		mOffsetMap.erase(offset_map_it);

		// Compute the resized block offset and size and reinsert it if size is not 0.
		const auto reinserted_block_offset = erased_block_offset + num_descriptors;
		const auto reinserted_block_size = erased_block_size - num_descriptors;

		if (reinserted_block_size > 0)
			AddNewBlock(reinserted_block_offset, reinserted_block_size);

		// decrement free handles counter and return a valid range
		mFreeDescCount -= num_descriptors;

		offset_out = erased_block_offset;

		return true;
	}

	// frees the block at the given offset in the descriptor heap and how many
	void FreeBlock(uint32_t offset, uint32_t num_descriptors) {
		// look for the next free block
		auto next_block = mOffsetMap.upper_bound(offset);

		// look for the previous block
		auto prev_block = next_block != mOffsetMap.begin() ? std::prev(next_block) : mOffsetMap.end();

		auto resized_block_offset = offset;
		auto resized_block_size = num_descriptors;

		// It's not enough to just free a block back to the list. The blocks should be contiguous to keep blocks as large as possible for possible allocations.
		// ALL POSSIBILITIES:
		// 
		// PrevBlock.Offset           Freed Offset         NextBlock.Offset 
		// |                          |                    |
		// |<-----PrevBlock.Size----->|<------Size-------->|<-----NextBlock.Size----->|

		// CASE 1: is prev block immediately before freed block
		if (prev_block != mOffsetMap.end() && (resized_block_offset == prev_block->first + prev_block->second.num_descriptors))
		{
			// increase the block size by merging previous block (set offset to prev block offset and add previous block size on top)
			resized_block_offset = prev_block->first;
			resized_block_size += prev_block->second.num_descriptors;

			// remove the previous block from the free list
			mSizeMap.erase(prev_block->second.size_map_iterator);
			mOffsetMap.erase(prev_block);
		}

		// CASE 2: is next block immediately after freed block
		if (next_block != mOffsetMap.end() && (resized_block_offset + resized_block_size == next_block->first))
		{
			// increase the block size by the size of the next block (no offset)
			resized_block_size += next_block->second.num_descriptors;

			// remove the next block from the free list
			mSizeMap.erase(next_block->second.size_map_iterator);
			mOffsetMap.erase(next_block);
		}

		// add the size of the original free block back to the count
		mFreeDescCount += num_descriptors;

		// add the freed and resized block into the free list
		AddNewBlock(resized_block_offset, resized_block_size);
	}

	// returns the number of free descriptors, not neccessarily contiguous
	uint32_t GetFreeCount() const noexcept {
		return mFreeDescCount;
	}

	D3D12_CPU_DESCRIPTOR_HANDLE GetHeapStart() const noexcept {
		return mHeapStart;
	}

protected:

	// modifies maps but does not lock
	void AddNewBlock(uint32_t offset, uint32_t num_descriptors) {
		// make a bidirectional view
		auto offsetIt = mOffsetMap.emplace(offset, num_descriptors);
		auto sizeIt = mSizeMap.emplace(num_descriptors, offsetIt.first);
		offsetIt.first->second.size_map_iterator = sizeIt;
	}

private:

	struct FreeBlockInfo;
	using OffsetMap = std::map<uint32_t, FreeBlockInfo>;
	using SizeMap = std::multimap<uint32_t, OffsetMap::iterator>;

	struct FreeBlockInfo
	{
		FreeBlockInfo(uint32_t num_descriptors)
			: num_descriptors(num_descriptors)
		{
		}

		uint32_t num_descriptors;
		SizeMap::iterator size_map_iterator;
	};

	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> mHeap;
	D3D12_CPU_DESCRIPTOR_HANDLE                  mHeapStart;
	uint32_t                                     mFreeDescCount;

	OffsetMap      mOffsetMap;
	SizeMap        mSizeMap;
};

CPUDescriptorAllocator::CPUDescriptorAllocator(
	D3D12_DESCRIPTOR_HEAP_TYPE type, uint32_t size, uint32_t heap_increment_stride)
	:mHeapType(type)
	, mHeapSize(size)
	, mHeapIncrementStride(heap_increment_stride)
{
	assert(size >= 1 && "poop");
}

CPUDescriptorAllocator::~CPUDescriptorAllocator() = default;


CPUDescriptorRange CPUDescriptorAllocator::Allocate(const Device& device, uint32_t requested_size)
{
	assert(requested_size > 0);

	std::lock_guard<std::mutex> lock(mAllocLock);

	for (auto iter = mFreePages.begin(); iter != mFreePages.end();)
	{
		CPUDescriptorBiMap* page = mPagePool[*iter].get();

		// try to create a desc block, if success break away from the loop
		uint32_t offset = 0;
		if (page->CreateBlock(requested_size, offset))
			return CPUDescriptorRange(
				page->GetHeapStart(),
				offset, 
				requested_size, 
				mHeapIncrementStride,
				this,
				*iter
			);

		if (page->GetFreeCount() == 0)
			iter = mFreePages.erase(iter);
		else
			++iter;
	}

	// if the loop did not return a desc, alternative is invoked
	const uint32_t index =
		CreatePage(device, mHeapSize > requested_size ? mHeapSize : requested_size);

	CPUDescriptorBiMap& page = *mPagePool[index];

	uint32_t offset = 0;
	if (page.CreateBlock(requested_size, offset))
		return CPUDescriptorRange(page.GetHeapStart(), offset, requested_size, mHeapIncrementStride, this, index);

	// null desc if all else failed
	return CPUDescriptorRange{};
}

void CPUDescriptorAllocator::Free(uint32_t page_index, uint32_t offset_in_page, uint32_t num_descriptors)
{
	std::lock_guard lock(mStaleLock);

	mStaleDescriptors.emplace_back(
		page_index,
		offset_in_page,
		num_descriptors
	);
}

void CPUDescriptorAllocator::ReleaseStaleDescriptors()
{
	// pahse 1: copy out the stale descriptors out of the queue
	//			no more stales may be inserted during this op, BUT allocs can be
	std::vector<StaleDescriptor> ready;
	{
		std::lock_guard lock(mStaleLock);
		ready.swap(mStaleDescriptors);
	}

	// no op
	if (ready.empty())
		return;

	//phase 2: free blocks in all pages, locking the page before doing it. 
	//		   at this point more stales may be inserted but no allocs may be made
	std::lock_guard lock(mAllocLock);

	for (const auto& s : ready)
	{
		assert(s.page_index < mPagePool.size());
		mPagePool[s.page_index]->FreeBlock(s.offset_in_page, s.num_descriptors);
		mFreePages.insert(s.page_index);
	}
}

uint32_t CPUDescriptorAllocator::CreatePage(const Device& device, uint32_t size)
{
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> heap = device.CreateDescriptorHeap(mHeapType, size, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0u);

	mPagePool.emplace_back(
		std::make_unique<CPUDescriptorBiMap>(heap, size, device.GetDescriptorHandleIncrementSize(mHeapType))
	);

	uint32_t index = static_cast<uint32_t>(mPagePool.size() - 1);
	mFreePages.insert(index);

	return index;
}
