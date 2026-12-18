#include "App/Engine/CommandQueue.h"

#include <utility>
#include <stdexcept>

#include "App/Common/ThrowIfFailed.h"
#include "Tools/UniqueHandle.h"
#include "D3D12/CommandList.h"

CommandQueue::CommandQueue(
	Device& device,
	D3D12_COMMAND_LIST_TYPE type,
	D3D12_FENCE_FLAGS flags
)
	:mDevice(device)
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
	// try {
	// 	flush();
	// }
	// catch (...) {
	// 	//...
	// }
}

void CommandQueue::SubmitCommandList(std::unique_ptr<CommandList> list) {
	if (!list)
		throw std::invalid_argument("nullptr");

	ThrowIfFailed(
		list->command_list->Close()
	);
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
		}
	}

	if (list)
	{
		ThrowIfFailed(
			list->command_allocator->Reset()
		);
	}
	else
	{
		Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator = mDevice.CreateCommandAllocator(mType);
		Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList1> command_list = mDevice.CreateGraphicsCommandList(mType);

		list = std::make_unique<CommandList>(
			std::move(allocator),
			std::move(command_list)
		);
	}

	ThrowIfFailed(
		list->command_list->Reset(list->command_allocator.Get(), nullptr)
	);

	return list;
}

uint64_t CommandQueue::Execute()
{
	// lock submit and flight lists as they will be drained and pushed into
	std::scoped_lock lock(mSubmitListLock, mFlightListLock);

	// extract raw array of command lists for execution
	std::vector<ID3D12CommandList*> finalized_list;

	if (!mSubmissions.empty()) {
		finalized_list.reserve(mSubmissions.size());

		// in the future resource state resolution is also done somewhere hereish

		for (const auto& wiskey_cola_i_tequila : mSubmissions)
			finalized_list.push_back(wiskey_cola_i_tequila->command_list.Get());
	}

	// execute
	mID3D12CommandQueue->ExecuteCommandLists(finalized_list.size(), finalized_list.data());

	// signal and push the submissions into flight and clear submissions (clean up after a move)
	const uint64_t sig = Signal();

	mInFlightLists.push(CommandListInFlight{ sig, std::move(mSubmissions) });
	mSubmissions.clear();

	return sig;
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

void CommandQueue::Flush()
{
	uint64_t value;
	{
		std::scoped_lock lock(mSubmitListLock, mFlightListLock);
		value = Signal();
	}
	WaitUntilCompletion(value, INFINITE);
}



