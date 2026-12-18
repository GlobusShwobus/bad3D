#pragma once

#include <assert.h>
#include <stdexcept>

#include <d3d12.h>
#include <wrl/client.h>


#include "D3D12/EasyDirectX.h"


// meme class for now

class CommandList
{
public:

	CommandList() = delete;

	CommandList(Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator, Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList2>list)
		:command_allocator(allocator), command_list(list) 
	{
		if (!command_allocator)
			throw std::runtime_error("nullptr allocator");

		if (!command_list)
			throw std::runtime_error("nullptr list");
	}

	Microsoft::WRL::ComPtr<ID3D12CommandAllocator>         command_allocator = nullptr;
	Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList2>     command_list      = nullptr;

	inline void transition(ID3D12Resource* resource, D3D12_RESOURCE_STATES after) const
	{
		assert(resource && "nullptr");
		D3D12_RESOURCE_BARRIER barrier = easy::resource_barrier_transition(resource, before, after);
		command_list->ResourceBarrier(1, &barrier);
	}

	inline void clear_RTV(D3D12_CPU_DESCRIPTOR_HANDLE desc, FLOAT* clear_color) const
	{
		command_list->ClearRenderTargetView(desc, clear_color, 0, nullptr);
	}

	inline void clear_DSV(D3D12_CPU_DESCRIPTOR_HANDLE desc, FLOAT depth) const
	{
		command_list->ClearDepthStencilView(desc, D3D12_CLEAR_FLAG_DEPTH, depth, 0, 0, nullptr);
	}

	// memes from today
	ID3D12GraphicsCommandList2* get_graphics_command_list() const noexcept {
		return command_list.Get();
	}

	void set_descriptor_heap(D3D12_DESCRIPTOR_HEAP_TYPE type, ID3D12DescriptorHeap* heap) {
		if (mDescriptorHeaps[type] != heap) {
			mDescriptorHeaps[type] = heap;
			bind_descriptor_heaps();
		}
	}

	void bind_descriptor_heaps() const {
		uint32_t numHeaps = 0;
		ID3D12DescriptorHeap* heaps[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES] = {};
	
		for (uint32_t i = 0; i < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES; ++i)
		{
			ID3D12DescriptorHeap* descriptorHeap = mDescriptorHeaps[i];
			if (descriptorHeap)
				heaps[numHeaps++] = descriptorHeap;
		}

		command_list->SetDescriptorHeaps(numHeaps, heaps);
	}

	// keep track of the currently bound descriptor heaps.
	// Required because SetDescriptorHeaps will overwrite anything set previously, meaning if a new heap needs binding, all heaps need to be set again.
	ID3D12DescriptorHeap* mDescriptorHeaps[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES];
};
