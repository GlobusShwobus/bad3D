#pragma once

#include <cstdint>

enum class MouseButton {
	MOUSE_BUTTON_LEFT,
	MOUSE_BUTTON_RIGHT,
	MOUSE_BUTTON_MIDDLE,
	MOUSE_BUTTON_RESERVED
};

enum class Key : uint8_t
{
	Unknown = 0,

	// letters
	A, B, C, D, E, F, G, H, I, J, K, L, M,
	N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

	// top-row digits
	Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,

	// function keys
	F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,

	// whitespace and editing
	Space, Enter, Tab, Backspace, Escape, Delete, Insert,

	// navigation
	Left, Right, Up, Down,
	Home, End, PageUp, PageDown,

	// modifiers
	LShift, RShift,
	LControl, RControl,
	LAlt, RAlt,
	LSuper, RSuper, // Windows key
	Menu,           // context menu key

	// locks and system
	CapsLock, NumLock, ScrollLock,
	PrintScreen, Pause,

	// punctuation (US layout names)
	Grave,        // `  ~
	Minus,        // -  _
	Equals,       // =  +
	LeftBracket,  // [  {
	RightBracket, // ]  }
	Backslash,    // \  |
	Semicolon,    // ;  :
	Apostrophe,   // '  "
	Comma,        // ,  <
	Period,       // .  >
	Slash,        // /  ?

	// numpad
	Numpad0, Numpad1, Numpad2, Numpad3, Numpad4,
	Numpad5, Numpad6, Numpad7, Numpad8, Numpad9,
	NumpadAdd, NumpadSubtract, NumpadMultiply, NumpadDivide,
	NumpadDecimal, NumpadEnter,

	Count
};

struct KeyEvent {
	Key key;
	bool repeat; 
};

struct MouseButtonEvent { 
	MouseButton button;
	bool down; 
	int x, y;
};

struct MouseMoveEvent {
	int x, y, dx, dy; 
};

struct MouseWheelEvent {
	int delta;
	int x, y;
};

struct Event {

	enum class Type : uint8_t {
		KEY_DOWN,
		KEY_UP,
		MOUSE_BUTTON,
		MOUSE_MOTION,
		MOUSE_WHEEL,
		FOCUS_LOST,     
		WINDOW_DESTROY 
	};

	Type type;

	union {
		KeyEvent key;
		MouseButtonEvent button;
		MouseMoveEvent motion;
		MouseWheelEvent wheel;
	};
};