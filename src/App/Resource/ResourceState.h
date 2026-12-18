#pragma once

#include <cstdint>
#include <map>

#include <d3d12.h>

// This class represents the state of the resource, in two different ways:
//		- there is a uniform state, a state that represents all (if any subresources) states
//		- subresources are not tracked
//		- the different states from the uniform state are tracked
// 
// The class does not know nor care how many potential subresources the resource actually has. It only cares about
// states that are different from the uniform state. That is why set_state erases all entries in the map if D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES is used
// and why get_state returns the uniform state if an unknown subresource is asked for.
class ResourceState
{
public:

	ResourceState(D3D12_RESOURCE_STATES initial = D3D12_RESOURCE_STATE_COMMON)
		:mUniformState(initial)
	{
	}

	void SetState(UINT subresource_index, D3D12_RESOURCE_STATES state) {
		if (subresource_index == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES) {
			mUniformState = state;
			mDifferenceMap.clear();
		}
		else {
			mDifferenceMap[subresource_index] = state;
		}
	}

	D3D12_RESOURCE_STATES GetState(UINT subresource_index) const {
		D3D12_RESOURCE_STATES state = mUniformState;
		const auto iter = mDifferenceMap.find(subresource_index);
		if (iter != mDifferenceMap.end())
			state = iter->second;

		return state;
	}

	bool IsUniform() const noexcept {
		return mDifferenceMap.empty();
	}

	auto begin() const noexcept {
		return mDifferenceMap.begin();
	}

	auto end() const noexcept {
		return mDifferenceMap.end();
	}

private:
	D3D12_RESOURCE_STATES mUniformState;
	std::map<uint32_t, D3D12_RESOURCE_STATES> mDifferenceMap;
};