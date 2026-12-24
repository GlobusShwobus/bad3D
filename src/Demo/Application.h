#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "Graphics/Engine/GraphicsEngine.h"
#include "Demo/IScene.h"
#include "Common/SystemClock.h"
#include "Demo/MainWindow.h"

class Application {

public:

	Application()
		:mGFX(false)
		, mMainWindow(mGFX)
	{
	}

	// MAY BE OVERKILL. SEPARATE PEEK MESSAGE AND SCENE RUN? ALL DEPENDS ON THE TRUE PURPOSE OF APP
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

			mMainWindow.Present();
		}
	}


	void SetScene(IScene* scene) {
		// TODO: maybe create scene by name or something instead because i need to LoadContent/Unload
		if (scene) {
			
			mCurrentScene = scene;
			//std::string name = scene->Name();
			//mScenes[name] = std::move(scene);
		}
	}

protected:


	void RemoveScene() {
		// TODO
	}

private:
	GraphicsEngine mGFX;
	MainWindow mMainWindow;
	Clock mClock;
	//std::unordered_map<std::string, std::unique_ptr<IScene>> mScenes;
	IScene* mCurrentScene = nullptr;
};