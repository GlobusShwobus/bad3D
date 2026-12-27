#pragma once

#include <cstdint>
#include <memory>
#include <vector>
#include <set>
#include <mutex>

#include <d3d12.h>

class Device;
class CPUDescriptorRange;
class CPUDescriptorBiMap;

class CPUDescriptorAllocator
{
public:

	CPUDescriptorAllocator(
		D3D12_DESCRIPTOR_HEAP_TYPE type, uint32_t size, uint32_t heap_increment_stride
	);

	~CPUDescriptorAllocator();

	// tries to allocate a CPU visible descriptor range, returns a null range on failure.
	// locks the class for all allocation purposes but allows for freeing descriptors as it uses a different lock.
	CPUDescriptorRange Allocate(const Device& device, uint32_t requested_size);

	// modifies stale queue and nothing else, locks the stale queue
	void Free(uint32_t page_index, uint32_t offset_in_page, uint32_t num_descriptors);

	// modifies both the stale queue and page pool and locks both but not at the same time
	void ReleaseStaleDescriptors();

protected:

	// creates a new page to allocate descriptors to
	// returns the index in the page pool container
	// does not lock the thread
	uint32_t CreatePage(const Device& device, uint32_t size);

private:

	struct StaleDescriptor
	{
		StaleDescriptor(uint32_t page_index, uint32_t offset_in_page, uint32_t num_descriptors)
			: page_index(page_index)
			, offset_in_page(offset_in_page)
			, num_descriptors(num_descriptors)
		{
		}
		uint32_t page_index;
		uint32_t offset_in_page;
		uint32_t num_descriptors;
	};

	D3D12_DESCRIPTOR_HEAP_TYPE mHeapType;
	uint32_t                   mHeapSize;
	uint32_t                   mHeapIncrementStride;

	std::vector<std::unique_ptr<CPUDescriptorBiMap>> mPagePool;
	std::set<uint32_t>           mFreePages;
	std::vector<StaleDescriptor> mStaleDescriptors;

	std::mutex                  mAllocLock;
	std::mutex                  mStaleLock;
};
