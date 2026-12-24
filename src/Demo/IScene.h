#pragma once

#include <d3d12.h>
#include <cstdint>
#include "Demo/Events.h"

class GraphicsEngine;
struct FrameContext;

class IScene
{
public:

	IScene() = default;
	virtual ~IScene() = default;

	virtual const char* Name() const = 0;

	// content loading / unloading
	virtual void LoadContent(GraphicsEngine& gfx) = 0;
	virtual void UnloadContent() = 0;

	virtual void Update(double delta) = 0;
	virtual void Render(const FrameContext& fc) = 0;

	virtual void OnResize(uint32_t width, uint32_t height) {};
	virtual void OnEvent(const Event& event) {};
};
