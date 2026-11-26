#pragma once

#include <cstdint>
#include <mutex>
#include <atomic>
#include <memory>
#include <queue>
#include <vector>

#include <d3d12.h>
#include <wrl/client.h>

#include "Tools/ViewPtr.h"

class CommandList;

class CommandQueue final
{
public:

	CommandQueue() = delete;
	CommandQueue(ViewPtr<ID3D12Device4> device, D3D12_COMMAND_LIST_TYPE type);

	void submit(std::unique_ptr<CommandList> list);

	uint64_t execute();

	bool wait_until_completion(uint64_t until, DWORD milliseconds = INFINITE);

	void flush();

	std::unique_ptr<CommandList> get_command_list(ViewPtr<ID3D12Device4> device);

	ViewPtr<ID3D12CommandQueue> get_queue() const noexcept { 
		return ViewPtr{ mID3D12CommandQueue.Get() };
	}

	uint64_t get_completed_value() const {
		return mFence->GetCompletedValue();
	}

protected:

	uint64_t signal();
	
private:

	struct CommandListEntry
	{
		uint64_t                      fence_value = 0ull;
		std::unique_ptr<CommandList>  list = nullptr;
	};

	using InFlightListQueue = std::queue<CommandListEntry>;
	using SubmissionVector = std::vector<std::unique_ptr<CommandList>>;

	Microsoft::WRL::ComPtr<ID3D12CommandQueue> mID3D12CommandQueue;
	D3D12_COMMAND_LIST_TYPE mQueueType;

	Microsoft::WRL::ComPtr<ID3D12Fence> mFence;
	std::atomic<uint64_t> mFenceCounter;
	std::mutex mLock;

	InFlightListQueue mInFlightLists;
	SubmissionVector mSubmittedLists;
};