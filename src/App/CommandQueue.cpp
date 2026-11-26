#include "App/CommandQueue.h"

#include <utility>
#include <stdexcept>

#include "App/GFXUtils.h"
#include "D3D12/CommandList.h"
#include "Tools/UniqueHandle.h"

CommandQueue::CommandQueue(ViewPtr<ID3D12Device4> device, D3D12_COMMAND_LIST_TYPE type)
	: mQueueType(type), mFenceCounter(0ull)
{
	if (mQueueType != D3D12_COMMAND_LIST_TYPE_DIRECT && mQueueType != D3D12_COMMAND_LIST_TYPE_COMPUTE && mQueueType != D3D12_COMMAND_LIST_TYPE_COPY)
		throw std::runtime_error{"invalid type"};

	if (!device)
		throw std::runtime_error{ "nullptr" };

	D3D12_COMMAND_QUEUE_DESC command_queue_desc = DESC::command_queue_desc(mQueueType);

	execute_and_test_hresult(
		device->CreateCommandQueue(&command_queue_desc, IID_PPV_ARGS(&mID3D12CommandQueue))
	);

	execute_and_test_hresult(
		device->CreateFence(mFenceCounter, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&mFence))
	);
}

void CommandQueue::submit(std::unique_ptr<CommandList> list)
{
	if (!list)
		throw std::invalid_argument("nullptr");

	execute_and_test_hresult(
		list->command_list->Close()
	);

	std::lock_guard lock(mLock);
	mSubmittedLists.push_back(std::move(list));
}

uint64_t CommandQueue::execute( )
{
	std::lock_guard lock(mLock);

	// if nothing is pending, early out
	if (mSubmittedLists.empty())
		return mFenceCounter;

	// create a contiguous array command lists
	std::vector<ID3D12CommandList*> execution_list;
	execution_list.reserve(mSubmittedLists.size());

	for (const auto& l : mSubmittedLists)
		execution_list.push_back(l->command_list.Get());

	mID3D12CommandQueue->ExecuteCommandLists(static_cast<UINT>(execution_list.size()), execution_list.data());

	const uint64_t fence_value = signal();

	for (auto& l : mSubmittedLists)
		mInFlightLists.push(CommandListEntry{ fence_value, std::move(l) });

	mSubmittedLists.clear();

	return fence_value;
}

bool CommandQueue::wait_until_completion(uint64_t until, DWORD milliseconds)
{
	if (mFence->GetCompletedValue() >= until)
		return true;

	UniqueHandle event_handle(::CreateEventW(nullptr, FALSE, FALSE, nullptr));

	if (!event_handle)
		throw std::runtime_error("Failed to create fence event handle");

	execute_and_test_hresult(
		mFence->SetEventOnCompletion(until, event_handle.get())
	);

	return ::WaitForSingleObject(event_handle.get(), milliseconds) == WAIT_OBJECT_0;
}

uint64_t CommandQueue::signal()
{
	const uint64_t value = ++mFenceCounter;

	execute_and_test_hresult(
		mID3D12CommandQueue->Signal(mFence.Get(), value)
	);

	return value;
}

void CommandQueue::flush()
{
	uint64_t value;
	{
		std::lock_guard lock(mLock);
		value = signal();
	}
	wait_until_completion( value, INFINITE );
}

std::unique_ptr<CommandList> CommandQueue::get_command_list(ViewPtr<ID3D12Device4> device)
{
	std::unique_ptr<CommandList> list;

	{
		// only lock the pop. the list is local so after this case it's thread safe
		std::lock_guard lock(mLock);
		if (!mInFlightLists.empty() && mFence->GetCompletedValue() >= mInFlightLists.front().fence_value)
		{
			list = std::move(mInFlightLists.front().list);
			mInFlightLists.pop();
		}
	}

	if (list) 
	{
		execute_and_test_hresult(list->command_allocator->Reset());
	}
	else
	{
		if (!device)
			throw std::runtime_error{"nullptr"};

		Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator;
		execute_and_test_hresult(
			device->CreateCommandAllocator(mQueueType, IID_PPV_ARGS(&allocator))
		);
		Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList1> command_list;
		execute_and_test_hresult(
			device->CreateCommandList1(0ull, mQueueType, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&command_list))
		);

		list = std::make_unique<CommandList>(
			std::move(allocator),
			std::move(command_list)
		);
	}

	execute_and_test_hresult(
		list->command_list->Reset(list->command_allocator.Get(), nullptr)
	);

	return list;
}
