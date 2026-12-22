#include "Graphics/Engine/CommandQueue.h"

#include <utility>
#include <stdexcept>

#include "Graphics/Common/ThrowIfFailed.h"
#include "Tools/UniqueHandle.h"
#include "Graphics/Engine/CommandList.h"
#include "Graphics/Resource/CentralResourceStateTracker.h"

CommandQueue::CommandQueue(
	Device& device,
	CentralResourceStateTracker& tracker,
	D3D12_COMMAND_LIST_TYPE type,
	D3D12_FENCE_FLAGS flags
)
	: mDevice(device)
	, mResoruceStateTracker(tracker)
	, mType(type)
	, mFenceCounter(0ull)
{
	if (type != D3D12_COMMAND_LIST_TYPE_DIRECT && type != D3D12_COMMAND_LIST_TYPE_COMPUTE && type != D3D12_COMMAND_LIST_TYPE_COPY)
		throw std::runtime_error{ "invalid type" };

	if (mDevice.IsNull())
		throw std::runtime_error{ "nullptr" };

	mID3D12CommandQueue = mDevice.CreateCommandQueue(type);

	mFence = mDevice.CreateFence(mFenceCounter, flags);
}

CommandQueue::~CommandQueue()
{
	// idk flush or no flush. if queue is rip bozo then it's rip bozo
	// 
	 try {
	 	Flush();
	 }
	 catch (...) {
	 	//...
	 }
}

void CommandQueue::SubmitCommandList(std::unique_ptr<CommandList> list) {
	if (!list)
		throw std::invalid_argument("nullptr");

	std::lock_guard lock(mSubmitListLock);
	mSubmissions.push_back(std::move(list));
}

std::unique_ptr<CommandList> CommandQueue::GetCommandList() 
{
	std::unique_ptr<CommandList> list;
	{
		std::lock_guard lock(mFlightListLock);
		if (!mInFlightLists.empty() && GetCompletedValue() >= mInFlightLists.front().signal)
		{
			std::vector<std::unique_ptr<CommandList>>& lists = mInFlightLists.front().lists;

			if (lists.empty()) {
				mInFlightLists.pop();
			}
			else {
				list = std::move(lists.back());
				lists.pop_back();

				if (lists.empty()) {
					mInFlightLists.pop();
				}
			}

			list->Reset();
		}
	}

	if (!list)
		list = std::unique_ptr<CommandList>(new CommandList(mDevice, mType));

	return list;
}

uint64_t CommandQueue::Execute()
{
	// lock the execute method
	std::lock_guard execute_guard(mExecuteLock);

	// lock the submit queue temporarily and swap the contents of it to function local
	std::vector<std::unique_ptr<CommandList>> submitted;
	{
		std::lock_guard swap_guard(mSubmitListLock);
		submitted.swap(mSubmissions);
	}

	// if no work just return last signal val
	if (submitted.empty())
		return mFenceCounter;

	// collec submitted data into locals - one gets pushed to flight list, other is used to execute
	std::vector<std::unique_ptr<CommandList>> in_flight;
	in_flight.reserve(submitted.size() * 2);
	std::vector<ID3D12CommandList*> batch;
	batch.reserve(submitted.size() * 2);

	uint64_t signal = 0;
	{
		std::lock_guard tracker_guard(mResoruceStateTracker);

		for (auto& list : submitted) {
			auto pending = GetCommandList(); // locks in flight list
			// the real worker command list tracked resource states not knowing before states
			// to resolve it another a pending list is required
			// the data is resolved into the pending list, both are closed then the pending list gets pushed FIRST
			list->CloseAndResolve(pending->GetID3D12GraphicsCommandList(), mResoruceStateTracker);
			pending->Close();

			batch.push_back(pending->GetID3D12GraphicsCommandList());
			batch.push_back(list->GetID3D12GraphicsCommandList());
			in_flight.push_back(std::move(pending));
			in_flight.push_back(std::move(list));
		}

		mID3D12CommandQueue->ExecuteCommandLists(static_cast<UINT>(batch.size()), batch.data());
		signal = Signal();
	}

	std::lock_guard flight_guard(mFlightListLock);
	mInFlightLists.push({signal, std::move(in_flight)});

	return signal;
}

bool CommandQueue::WaitUntilCompletion(uint64_t until, DWORD milliseconds)
{
	if (mFence->GetCompletedValue() >= until)
		return true;

	UniqueHandle event_handle(::CreateEventW(nullptr, FALSE, FALSE, nullptr));

	if (!event_handle)
		throw std::runtime_error("Failed to create fence event handle");

	ThrowIfFailed(
		mFence->SetEventOnCompletion(until, event_handle.Get())
	);

	return ::WaitForSingleObject(event_handle.Get(), milliseconds) == WAIT_OBJECT_0;
}

uint64_t CommandQueue::Signal()
{
	const uint64_t value = ++mFenceCounter;

	ThrowIfFailed(
		mID3D12CommandQueue->Signal(mFence.Get(), value)
	);

	return value;
}

void CommandQueue::Flush() {
	uint64_t value;
	{
		std::lock_guard lock(mExecuteLock);
		value = Signal();
	}
	WaitUntilCompletion(value, INFINITE);

	//std::lock_guard guard(mFlightListLock);
	//for (auto& entry : mInFlightLists) {
	//	if (entry.signal > value) continue; // submitted after this flush
	//	for (auto& list : entry.lists)
	//		list->ReleaseTrackedObjects();
	//}
}



