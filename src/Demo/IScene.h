#pragma once

#include <cstdint>
#include "Demo/Events.h"

class IScene
{
public:

	IScene() = default;
	virtual ~IScene() = default;

	// content loading / unloading
	virtual void LoadContent() = 0;
	virtual void UnloadContnet() = 0;

	virtual void Update(double delta) = 0;
	virtual void Render() = 0;

	virtual void OnResize(uint32_t width, uint32_t height);

	virtual void OnKeyEvent(unsigned char key, bool down);
	virtual void OnEvent(const Event& event);
};
