#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

// supress warnings that come from windows header itself and include windows
#pragma warning(push, 0)
#include <windows.h>
#pragma warning(pop) 

#include <unordered_map>

#include "App/Device.h"
#include "App/CommandQueue.h"
#include "App/SystemStateTypes.h"

#include "Tools/SystemClock.h"

class GraphicsContext 
{
public:
	GraphicsContext(bool WARP_adapter, std::initializer_list<D3D12_COMMAND_LIST_TYPE> types);
	~GraphicsContext();

	GraphicsContext(const GraphicsContext&) = delete;
	GraphicsContext& operator=(const GraphicsContext&) = delete;
	GraphicsContext(GraphicsContext&&)noexcept = delete;
	GraphicsContext& operator=(GraphicsContext&&)noexcept = delete;

	ViewPtr<ID3D12Device4> get_device() const noexcept {
		return mDevice.get();
	}

	CommandQueue& get_queue(D3D12_COMMAND_LIST_TYPE type) {
		return mQueues.at(type);
	}

	bool drain_messages();

private:

	Device mDevice;
	std::unordered_map<D3D12_COMMAND_LIST_TYPE, CommandQueue> mQueues;

	SystemClock mSystemClock;
	ClockState mClockState;
	KeyboardState mKeyboardState;
	MouseState mMouseState;
};
