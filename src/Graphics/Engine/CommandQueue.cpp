#include "Graphics/Engine/CommandQueue.h"

#include <utility>
#include <stdexcept>

#include "Common/ThrowIfFailed.h"
#include "Common/UniqueHandle.h"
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

	if (list->GetCommandListType() != mType)
		throw std::invalid_argument{ "invalid command list type" };

	std::lock_guard lock(mSubmitListLock);
	mSubmissions.push_back(std::move(list));
}

void CommandQueue::DiscardSubmittedLists()
{
	std::lock_guard lock(mSubmitListLock);
	mSubmissions.clear();
}

std::unique_ptr<CommandList> CommandQueue::GetCommandList() 
{
	// retire any lists, it is important because of list->reset, which may otherwise track stale resources
	RetireCompleted(GetCompletedValue());
	// if any available list
	{
		std::lock_guard lock(mFlightListLock);
		if (!mAvailableLists.empty()) {
			std::unique_ptr<CommandList> list = std::move(mAvailableLists.back());
			mAvailableLists.pop_back();
			return list;
		}
	}

	return std::unique_ptr<CommandList>(new CommandList(mDevice, mType));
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

void CommandQueue::RetireCompleted(uint64_t completed)
{
	std::lock_guard lock(mFlightListLock);

	while (!mInFlightLists.empty() && mInFlightLists.front().first <= completed) {
		for (auto& list : mInFlightLists.front().second) {
			list->Reset(); // must drop tracked objects
			mAvailableLists.push_back(std::move(list));
		}
		mInFlightLists.pop();
	}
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
	if (!WaitUntilCompletion(value))
		throw std::runtime_error("Flush: wait failed");

	// flush retires any command lists because the command lists should let go of any stale resource it tracks
	RetireCompleted(value);
}



