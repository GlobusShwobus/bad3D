#pragma once

#include "App/InputState.h"

class IScene
{
public:

	IScene();
	virtual ~IScene();

	// init destroy
	virtual bool init();
	virtual void destroy();

	// content loading / unloading
	virtual void load_content() = 0;
	virtual void unload_content() = 0;

protected:

	friend class RenderWindow;

	// on game specific logic update and rendering update
	virtual void on_update(double delta);
	virtual void on_render();
	virtual void on_window_destroy();
	virtual void on_resize( int w, int h ) = 0;

	virtual void on_key_press(unsigned char wParam);
	virtual void on_key_release(unsigned char wParam);

	virtual void on_mouse_press(MouseButtonType type, unsigned char wParam);
	virtual void on_mouse_release(MouseButtonType type, unsigned char wParam);

	virtual void on_mouse_wheel(int ticks, int delta);
	virtual void on_mouse_move(int x, int y);
};
