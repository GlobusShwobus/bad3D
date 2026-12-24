#pragma once

#include "Demo/IWin32Window.h"
#include "Demo/Events.h"

class GraphicsEngine;
class SwapChain;

class MainWindow : public IWin32Window {
public:

	MainWindow(GraphicsEngine& gfx);

	~MainWindow();

	bool IsFullscreen() const noexcept {
		return mFullscreen;
	}

	void ToggleFullscreen();

	void Present() {
		mSwapChain->Present();
	}

	uint32_t GetClientWidth() const noexcept {
		return mCWidth;
	}

	uint32_t GetClientHeight() const noexcept {
		return mCHeight;
	}

	void SetScene(IScene* scene) {
		IWin32Window::SetScene(scene);
	}

protected:

	// The swap chain flushes. So remember that the scene does not need to flush again.
	void OnResize(uint32_t width, uint32_t height) override;

	void OnEvent(const Event& event) override {
		IWin32Window::OnEvent(event); // scene still sees it
		if (event.type == Event::Type::WINDOW_DESTROY)
			PostQuitMessage(0);       // or count open windows first
	}

private:

	std::unique_ptr<SwapChain> mSwapChain;
	bool mFullscreen;
	RECT mWindowRect;

	uint32_t mCWidth;
	uint32_t mCHeight;
};