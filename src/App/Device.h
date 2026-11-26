#pragma once

#include <d3d12.h>
#include "Tools/Viewptr.h"
#include "App/SystemStateTypes.h"

class CommandQueue;

namespace Device
{
	// Initialized the graphics device. Not thread safe. Should be called on the main thread.
	bool device_init(bool WARP_adapter);

	// Destroys the graphics device. Not thread safe. Should be called on the same thread as init.
	bool device_destroy();

	// Flushes all of the command queues in the graphics device. Not thread safe.
	void device_flush_all();

	// Drains the win32 messages. Returns true if system quit message is found, otherwise false. Stops dispatching messages if is quit is found. Usable in the main loop.
	bool drain_messages();

	ViewPtr<ID3D12Device4> get_device() noexcept;

	ViewPtr<CommandQueue> get_direct_queue()  noexcept;
	ViewPtr<CommandQueue> get_compute_queue() noexcept;
	ViewPtr<CommandQueue> get_copy_queue()    noexcept;

	const ClockState& get_system_clock();
	const KeyboardState& get_keyboard();
	const MouseState& get_mouse();

	// A class that handles the RAII aspect of init/destroy of the device for better guarantees against throwing logic.
	// Not thread safe and should be called on the main thread.
	// Does not provide getters...
	class DeviceEasyRAII {
	public:
		DeviceEasyRAII(bool WARP_adapter);
		~DeviceEasyRAII();

		DeviceEasyRAII(const DeviceEasyRAII&) = delete;
		DeviceEasyRAII& operator=(const DeviceEasyRAII&) = delete;
		DeviceEasyRAII(DeviceEasyRAII&&)noexcept = delete;
		DeviceEasyRAII& operator=(DeviceEasyRAII&&)noexcept = delete;
	};
}