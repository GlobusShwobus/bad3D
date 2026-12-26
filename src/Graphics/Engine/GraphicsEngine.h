#pragma once

#include <memory>

#include "Graphics/Engine/Device.h"
#include "Graphics/Engine/CommandQueue.h"
#include "Graphics/Resource/CentralResourceStateTracker.h"

class SwapChain;
class CPUDescriptorAllocator;
class CPUDescriptorRange;
class GPUResource;

class GraphicsEngine
{
public:

	GraphicsEngine(bool WARP_adapter);
	~GraphicsEngine();

	Device& GetDevice() {
		return mDevice;
	}

	CommandQueue& GetCommandQueue(D3D12_COMMAND_LIST_TYPE type) {
		CommandQueue* queue = nullptr;

		switch (type)
		{
		case D3D12_COMMAND_LIST_TYPE_DIRECT:
			queue = &mCQDirect;
			break;
		case D3D12_COMMAND_LIST_TYPE_COMPUTE:
			queue = &mCQCompute;
			break;
		case D3D12_COMMAND_LIST_TYPE_COPY:
			queue = &mCQCopy;
			break;
		default:
			assert(false && "Invalid command queue type.");
		}

		return *queue;
	}

	void AddCentralResourceStateTracker(ID3D12Resource* resource, D3D12_RESOURCE_STATES initial_state) {
		mCRST.AddTracker(resource, initial_state);
	}

	void RemoveCentralResourceStateTracker(ID3D12Resource* resource) {
		mCRST.RemoveTracker(resource);
	}

	CentralResourceStateTracker& GetCentralResourceStateTracker() {
		return mCRST;
	}

	CPUDescriptorRange RequestCPUVisibleDescriptors(D3D12_DESCRIPTOR_HEAP_TYPE heap_type, UINT num_descriptors);

	void ReleaseCPUVisibleDescriptors();


	GPUResource CreateCommitedResource(const D3D12_HEAP_PROPERTIES& heap_property, D3D12_HEAP_FLAGS heap_flags, const D3D12_RESOURCE_DESC& resource_desc, D3D12_RESOURCE_STATES initial_state, const D3D12_CLEAR_VALUE* clear_value = nullptr);

	void Flush() {
		mCQDirect.Flush();
		mCQCompute.Flush();
		mCQCopy.Flush();
	}

	std::unique_ptr<SwapChain> CreateSwapChain(HWND hWnd, bool vSync);

private:

	Device mDevice;
	CommandQueue mCQDirect;
	CommandQueue mCQCompute;
	CommandQueue mCQCopy;

	std::unique_ptr<CPUDescriptorAllocator> mCPUDescriptorAllocators[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES];
	CentralResourceStateTracker mCRST;
};