#pragma once

#include <unordered_map>
#include <mutex>

#include <d3d12.h>
#include <wrl/client.h>

#include "Graphics/Resource/ResourceState.h"

class CentralResourceStateTracker
{
public:

	CentralResourceStateTracker() = default;

	// thread safe - locks
	void AddTracker(ID3D12Resource* resource, D3D12_RESOURCE_STATES initial_state)
	{
		if (resource) {
			std::lock_guard lock(mLock);
			mStates[resource].SetState(D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, initial_state);
		}
	}

	// thread safe - locks
	void RemoveTracker(ID3D12Resource* resource) {
		std::lock_guard lock(mLock);
		mStates.erase(resource);
	}

	// not thread safe
	auto Find(ID3D12Resource* p) {
		return mStates.find(p);
	}

	auto Find(ID3D12Resource* p) const {
		return mStates.find(p);
	}

	// not thread safe
	auto End() const noexcept {
		return mStates.end();
	}

	void lock() {
		mLock.lock();
	}

	void unLock() {
		mLock.unlock();
	}


private:
	std::unordered_map<ID3D12Resource*, ResourceState> mStates;
	std::mutex mLock;
};