#pragma once

#include <cstdint>
#include "Demo/Events.h"

class IScene
{
public:

	IScene() = default;
	virtual ~IScene() = default;

	virtual const char* Name() const = 0;

	// content loading / unloading
	virtual void LoadContent() = 0;
	virtual void UnloadContent() = 0;

	virtual void Update(double delta) = 0;
	virtual void Render() = 0;

	virtual void OnResize(uint32_t width, uint32_t height) {};

	virtual void OnKeyEvent(unsigned char key, bool down) {};
	virtual void OnEvent(const Event& event) {};
};
