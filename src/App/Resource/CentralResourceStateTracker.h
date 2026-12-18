#pragma once

#include <unordered_map>
#include <mutex>

#include <d3d12.h>
#include <wrl/client.h>

#include "App/Resource/ResourceState.h"

class CentralResourceStateTracker;

class LockedCentralResourceStateMap
{
public:

	auto Find(ID3D12Resource* p)const {
		return mCentralStateMap.find(p);
	}

	auto End() const noexcept {
		return mCentralStateMap.end();
	}

	std::unordered_map<ID3D12Resource*, ResourceState>& mCentralStateMap;

private:

	friend class CentralResourceStateTracker;

	LockedCentralResourceStateMap(std::unordered_map<ID3D12Resource*, ResourceState>& map, std::mutex& lock)
		:mCentralStateMap(map), mLock(lock)
	{
	}

	std::unique_lock<std::mutex> mLock;
};

class CentralResourceStateTracker
{
public:

	// currently thus but in the future owned by some sort of resource creator - don't copy move or anything
	CentralResourceStateTracker() = default;

	void AddTracker(ID3D12Resource* resource, D3D12_RESOURCE_STATES initial_state)
	{
		if (resource) {
			std::lock_guard lock(mLock);
			mStates[resource].SetState(D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, initial_state);
		}
	}

	// not command queue safe, should flush before use. bad as is atm
	void RemoveTracker(ID3D12Resource* resource) {
		std::lock_guard lock(mLock);
		mStates.erase(resource);
	}

	LockedCentralResourceStateMap ViewLocked() {
		return LockedCentralResourceStateMap{ mStates , mLock };
	}

private:
	std::unordered_map<ID3D12Resource*, ResourceState> mStates;
	std::mutex mLock;
};