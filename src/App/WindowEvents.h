#pragma once

#include "Tools/Stopwatch.h"

enum class MouseButtonType : unsigned int
{
    Left,
    Right,
    Middle,
    Count
};

class ClockState
{
public:

    constexpr ClockState() noexcept
        :mDeltaAge(0.0), mTotalAge(0.0)
    { }

    constexpr double delta() const noexcept { 
        return mDeltaAge; 
    }

    constexpr double age() const noexcept { 
        return mTotalAge; 
    }

    constexpr void update(double delta) noexcept {
        mTotalAge += delta; 
        mDeltaAge = delta; 
    }

private:
    double mDeltaAge;
    double mTotalAge;
};

class WindowState
{
public:

    constexpr WindowState() noexcept
        :mWidth(0), mHeight(0), mResizeEvent(false), mWindowClose(false)
    {}

    constexpr bool is_resized() const noexcept {
        return mResizeEvent;
    }

    constexpr int width() const noexcept { 
        return mWidth; 
    }
    constexpr int height() const noexcept {
        return mHeight; 
    }

    constexpr void resize(int w, int h) noexcept { 
        mResizeEvent = true;
        mWidth = w; 
        mHeight = h;
    }

    constexpr void reset() noexcept { 
        mResizeEvent = false;
    }

    constexpr bool is_window_closed() const noexcept {
        return mWindowClose;
    }

    constexpr bool close() noexcept {
        return mWindowClose = true;
    }

private:
    int mWidth;
    int mHeight;
    bool mResizeEvent;
    bool mWindowClose;
};

class KeyboardState
{
public:

    constexpr KeyboardState() noexcept
        :mKeys{ false }
    {}

    const bool* keys() const noexcept { 
        return mKeys; 
    }

    const bool is_key_pressed(unsigned char key) const noexcept { 
        return mKeys[key]; 
    }

    constexpr void set_up(unsigned long long param) noexcept {
        mKeys[param] = false; 
    }

    constexpr void set_down(unsigned long long param) noexcept { 
        mKeys[param] = true; 
    }

private:
    bool mKeys[256];
};

class MousePos
{
public:

    constexpr MousePos() noexcept
        :mPosX(0), mPosY(0)
    { }

    constexpr int x() const noexcept {
        return mPosX; 
    }

    constexpr int y() const noexcept {
        return mPosY; 
    }

    constexpr void set(int x, int y) noexcept { 
        mPosX = x; mPosY = y; 
    }

    constexpr void shift(int deltaX, int deltaY) noexcept {
        mPosX += deltaX; mPosY += deltaY;
    }

private:
    int mPosX;
    int mPosY;
};

class MouseHover
{
public:

    constexpr MouseHover() noexcept
        :mHoverDuration(0.0)
    {}

    constexpr double duration() const noexcept { 
        return mHoverDuration; 
    }

    constexpr void update(double delta) noexcept { 
        mHoverDuration += delta;
    }

    constexpr void reset() noexcept {
        mHoverDuration = 0.0;
    }

private:
    double mHoverDuration;
};

class MouseWheel
{
public:
    constexpr MouseWheel() noexcept
        :mWheelDelta(0), mWheelDeltaNormalized(0.0f)
    {}
    
    constexpr int units() const noexcept { 
        return mWheelDelta; 
    }

    constexpr float normalized() const noexcept { 
        return mWheelDeltaNormalized;
    }

    constexpr void set(int delta, int wheel_delta_per_indent) noexcept {
        mWheelDelta = delta; mWheelDeltaNormalized = delta / static_cast<float>(wheel_delta_per_indent);
    }

    constexpr void reset() noexcept {
        mWheelDelta = 0;
        mWheelDeltaNormalized = 0; 
    }

private:

    int mWheelDelta;
    float mWheelDeltaNormalized;
};

class MouseButton
{
public:

    constexpr MouseButton() noexcept
        :mButtons{ false } 
    {}

    constexpr bool is_down(MouseButtonType button) const noexcept {
        return mButtons[(unsigned long long)(button)] == true;
    }

    constexpr void set_up(MouseButtonType button) noexcept { 
        mButtons[(unsigned long long)(button)] = false; 
    }

    constexpr void set_down(MouseButtonType button) noexcept { 
        mButtons[(unsigned long long)(button)] = true; 
    }

private:
    bool mButtons[(unsigned long long)(MouseButtonType::Count)];
};

class MouseState
{
public:

    constexpr MouseState() noexcept = default;

    constexpr const MousePos& position() const noexcept { 
        return mPos; 
    }
    constexpr MousePos& position() noexcept {
        return mPos;
    }

    constexpr const MouseHover& hover() const noexcept {
        return mHover; 
    }
    constexpr MouseHover& hover() noexcept {
        return mHover;
    }

    constexpr const MouseWheel& wheel() const noexcept { 
        return mWheel; 
    }
    constexpr MouseWheel& wheel() noexcept {
        return mWheel;
    }

    constexpr const MouseButton& button() const noexcept {
        return mButton;
    }
    constexpr MouseButton& button() noexcept {
        return mButton;
    }

private:
    MousePos mPos;
    MouseHover mHover;
    MouseWheel mWheel;
    MouseButton mButton;
};

class Events
{
public:

    Events() noexcept = default;

    const ClockState& clock() const noexcept { 
        return mClock; 
    }
    ClockState& clock() noexcept {
        return mClock;
    }

    const WindowState& window() const noexcept {
        return mWindow; 
    }
    WindowState& window() noexcept {
        return mWindow;
    }

    const KeyboardState& keyboard() const noexcept {
        return mKeys; 
    }
    KeyboardState& keyboard() noexcept {
        return mKeys;
    }

    const MouseState& mouse() const noexcept {
        return mMouse;  
    }
    MouseState& mouse() noexcept {
        return mMouse;  
    }

private:
    ClockState mClock;
    WindowState mWindow;
    KeyboardState mKeys;
    MouseState mMouse;
};

class Win32EventPump
{
public:

    const Events& events() const noexcept {
        return mEvents;
    }

    Events& events() noexcept {
        return mEvents;
    }

    void pump_events() noexcept;

protected:

    void reset_logical_events(double delta) noexcept
    {
        mEvents.clock().update(delta);
        mEvents.window().reset();
        mEvents.mouse().hover().update(delta);
        mEvents.mouse().wheel().reset();
    }

private:
    Stopwatch mTimer;
    Events mEvents;
};