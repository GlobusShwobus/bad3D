#pragma once

#include <cstdint>
#include <memory>

#include "Demo/IWin32Window.h"
#include "Demo/Events.h"

class GraphicsEngine;
class SwapChain;
struct FrameContext;

class MainWindow : public IWin32Window {
public:

	MainWindow(GraphicsEngine& gfx, uint32_t client_width, uint32_t client_height);

	~MainWindow();

	bool IsFullscreen() const noexcept {
		return mFullscreen;
	}

	void ToggleFullscreen();

	void Present();

	uint32_t GetClientWidth() const noexcept {
		return mCWidth;
	}

	uint32_t GetClientHeight() const noexcept {
		return mCHeight;
	}

	FrameContext GetFrameContext() const;

	void Clear() const;

	void SetScene(IScene* scene) {
		IWin32Window::SetScene(scene);
	}

	void Show();

	void Hide();

protected:

	// The swap chain flushes. So remember that the scene does not need to flush again.
	void OnResize(uint32_t width, uint32_t height) override;

	void OnEvent(const Event& event) override {
		if (event.type == Event::Type::KEY_DOWN &&
			event.key.key == Key::F11 && !event.key.repeat)
		{
			ToggleFullscreen();
			return;             // consumed, the scene doesn't need it
		}

		IWin32Window::OnEvent(event); // scene still sees everything else

		if (event.type == Event::Type::WINDOW_DESTROY)
			PostQuitMessage(0);       // or count open windows first
	}

private:

	std::unique_ptr<SwapChain> mSwapChain;
	bool mFullscreen;
	RECT mWindowRect;

	uint32_t mCWidth;
	uint32_t mCHeight;
	
	float mClearColor[4] = { 1,0,0,1 };
};