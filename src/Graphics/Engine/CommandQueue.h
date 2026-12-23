#pragma once

#include <memory>
#include <cstdint>
#include <mutex>
#include <atomic>
#include <vector>
#include <queue>

#include <d3d12.h>
#include <wrl/client.h>
#include "Graphics/Engine/Device.h"
#include "Graphics/Resource/CentralResourceStateTracker.h"

class CommandList;

class CommandQueue {
public:

	void SubmitCommandList(std::unique_ptr<CommandList> list);

	std::unique_ptr<CommandList> GetCommandList();

	uint64_t Execute();

	// stalls the thread until completion
	// free threaded
	bool WaitUntilCompletion(uint64_t until, DWORD milliseconds = INFINITE);
	
	// flushes all work by the queue stalling the until completion
	// thread safe
	void Flush();

	// returns the internal ID3D12CommandQueue
	ID3D12CommandQueue* GetID3D12CommandQueue() const noexcept {
		return mID3D12CommandQueue.Get() ;
	}

	uint64_t GetCompletedValue() const {
		return mFence->GetCompletedValue();
	}

	uint64_t GetNextSignalValue() const noexcept {
		return mFenceCounter + 1;
	}

protected:

	friend class GraphicsEngine;

	CommandQueue(
		Device& device,
		CentralResourceStateTracker& tracker,
		D3D12_COMMAND_LIST_TYPE type,
		D3D12_FENCE_FLAGS flags = D3D12_FENCE_FLAG_NONE
	);

	~CommandQueue();

private:

	struct CommandListInFlight
	{
		uint64_t signal;
		std::vector<std::unique_ptr<CommandList>> lists;
	};

	uint64_t Signal();

	Device& mDevice;
	CentralResourceStateTracker& mResoruceStateTracker;

	D3D12_COMMAND_LIST_TYPE mType;

	Microsoft::WRL::ComPtr<ID3D12CommandQueue> mID3D12CommandQueue;
	Microsoft::WRL::ComPtr<ID3D12Fence> mFence;
	std::atomic<uint64_t> mFenceCounter;

	std::queue<CommandListInFlight> mInFlightLists;
	std::vector<std::unique_ptr<CommandList>> mSubmissions;

	std::mutex mSubmitListLock;
	std::mutex mFlightListLock;
	std::mutex mExecuteLock;
};