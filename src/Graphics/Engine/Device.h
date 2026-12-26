#pragma once

#include <assert.h>
#include <cstdint>
#include <d3d12.h>
#include <wrl/client.h>

class Device {
public:

	explicit Device(bool WARP = false);

	~Device() = default;
	Device(const Device&) = delete;
	Device& operator=(const Device&) = delete;

	ID3D12Device4* GetID3D12Device() const noexcept {
		return mDevice.Get();
	}

	ID3D12Device4* operator->() const {
		assert(mDevice && "kek nullptr");
		return mDevice.Get();
	}

	bool IsNull() const noexcept {
		return mDevice == nullptr;
	}

	uint32_t GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE type) const {
		return mDevice->GetDescriptorHandleIncrementSize(type);
	}

	Microsoft::WRL::ComPtr<ID3D12CommandQueue> CreateCommandQueue(D3D12_COMMAND_LIST_TYPE type, int priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL, D3D12_COMMAND_QUEUE_FLAGS flags = D3D12_COMMAND_QUEUE_FLAG_NONE, uint32_t node_mask = 0u) const;

	Microsoft::WRL::ComPtr<ID3D12Fence> CreateFence(uint64_t initial_value = 0ll, D3D12_FENCE_FLAGS flags = D3D12_FENCE_FLAG_NONE) const;

	Microsoft::WRL::ComPtr<ID3D12CommandAllocator> CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE type) const;

	Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList1> CreateGraphicsCommandList(D3D12_COMMAND_LIST_TYPE type, D3D12_COMMAND_LIST_FLAGS flags = D3D12_COMMAND_LIST_FLAG_NONE, uint32_t node_mask = 0u) const;

	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> CreateDescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE type, uint32_t num_descriptors, bool shader_visible, uint32_t node_mask = 0u) const;

	Microsoft::WRL::ComPtr<ID3D12Resource> CreateCommitedResource(const D3D12_HEAP_PROPERTIES& heap_property, D3D12_HEAP_FLAGS heap_flags, const D3D12_RESOURCE_DESC& resource_desc, D3D12_RESOURCE_STATES initial_state, const D3D12_CLEAR_VALUE* clear_value = nullptr) const;

private:
	Microsoft::WRL::ComPtr<ID3D12Device4> mDevice;
};