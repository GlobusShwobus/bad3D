#include "SystemContext.h"

GraphicsContext::GraphicsContext(bool WARP_adapter, std::initializer_list<D3D12_COMMAND_LIST_TYPE> types)
	:mDevice(WARP_adapter)
{
	for (D3D12_COMMAND_LIST_TYPE type : types) {
		auto insert = mQueues.try_emplace(type, mDevice.get(), type);
		if (!insert.second)
			throw std::runtime_error{ "failed to emplace command queue" };
	}
}

GraphicsContext::~GraphicsContext()
{
	for (auto& [key, val] : mQueues)
		val.flush();

	mQueues.clear();
}

bool GraphicsContext::drain_messages()
{
	const double delta = mSystemClock.delta();

	mClockState.set(delta);
	mMouseState.hover().accumulate(delta);
	mMouseState.wheel().reset();

	MSG msg = {};
	while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
	{
		if (msg.message == WM_QUIT) {
			return true;
		}

		switch (msg.message) {
		case WM_SYSKEYDOWN:
		case WM_KEYDOWN:
			mKeyboardState.set_down(msg.wParam);
			break;

		case WM_SYSKEYUP:
		case WM_KEYUP:
			mKeyboardState.set_up(msg.wParam);
			break;

		case WM_LBUTTONDOWN:
			mMouseState.button().set_down(MouseButtonType::Left);
			break;
		case WM_LBUTTONUP:
			mMouseState.button().set_up(MouseButtonType::Left);
			break;
		case WM_RBUTTONDOWN:
			mMouseState.button().set_down(MouseButtonType::Right);
			break;
		case WM_RBUTTONUP:
			mMouseState.button().set_up(MouseButtonType::Right);
			break;
		case WM_MBUTTONDOWN:
			mMouseState.button().set_down(MouseButtonType::Middle);
			break;
		case WM_MBUTTONUP:
			mMouseState.button().set_up(MouseButtonType::Middle);
			break;

			// Not supported yet
			//case WM_XBUTTONDOWN:
			//case WM_XBUTTONUP:

		case WM_MOUSEWHEEL:
			mMouseState.wheel().accumulate(GET_WHEEL_DELTA_WPARAM(msg.wParam), WHEEL_DELTA);
			break;
		case WM_MOUSEMOVE:
		{
			int nx = ((int)(short)LOWORD(msg.lParam));
			int ny = ((int)(short)HIWORD(msg.lParam));
			int cx = mMouseState.position().x();
			int cy = mMouseState.position().y();

			if (nx != cx || ny != cy) // because windows can generate WM_MOUSEMOVE even when mouse seems stationary
				mMouseState.hover().reset();
			mMouseState.position().set(nx, ny);
		}
		break;

		default:
			break;
		}

		DispatchMessage(&msg);
	}

	return false;
}
