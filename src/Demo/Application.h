#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "Graphics/Engine/GraphicsEngine.h"
#include "Demo/IScene.h"
#include "Common/SystemClock.h"

class Application {

public:

	Application()
		:mGFX(false)
	{
	}

	void Run() {
		mClock.Reset();
		bool is_running = true;
		while (is_running) {
			MSG msg = {};
			while (::PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE) && msg.message != WM_QUIT) {
				if (msg.message == WM_QUIT) {
					is_running = false;
					break;
				}
				// ::TranslateMessage(&msg); // when WM_CHAR
				::DispatchMessageW(&msg);
			}

			if (!is_running)
				break;

			if (mCurrentScene) {
				mCurrentScene->Update(mClock.Delta());
				mCurrentScene->Render();
			}
		}
	}

protected:

	void SetScene(std::unique_ptr<IScene> scene) {
		// TODO: maybe create scene by name or something instead because i need to LoadContent/Unload
		if (scene) {
			std::string name = scene->Name();
			mScenes[name] = std::move(scene);
		}
	}

	void RemoveScene() {
		// TODO
	}

private:
	GraphicsEngine mGFX;
	Clock mClock;
	std::unordered_map<std::string, std::unique_ptr<IScene>> mScenes;
	IScene* mCurrentScene = nullptr;
};