#pragma once

enum class MouseButtonType : unsigned int
{
    Left,
    Right,
    Middle,
    Count
};

class KeyboardState
{
public:

    constexpr KeyboardState() noexcept
        :mKeys{ false }
    {}

    constexpr const bool* const keys() const noexcept {  return mKeys;  }
    constexpr bool is_pressed(unsigned char key) const noexcept { return mKeys[key]; }
    constexpr void set_up(unsigned long long param) noexcept { mKeys[param] = false; }
    constexpr void set_down(unsigned long long param) noexcept {  mKeys[param] = true; }

private:
    bool mKeys[256];
};

class MousePosState
{
public:

    constexpr MousePosState() noexcept
        :mPosX(0), mPosY(0)
    { }

    constexpr int pos_x() const noexcept { return mPosX;  }
    constexpr int pos_y() const noexcept { return mPosY;  }
    constexpr void set(int x, int y) noexcept { mPosX = x; mPosY = y;  }
    constexpr void shift(int deltaX, int deltaY) noexcept { mPosX += deltaX; mPosY += deltaY; }

private:
    int mPosX;
    int mPosY;
};

class MouseWheelState
{
public:
    constexpr MouseWheelState() noexcept
        :mWheelDelta(0), mWheelDeltaNormalized(0.0f)
    {}
    
    constexpr int units() const noexcept { 
        return mWheelDelta; 
    }

    constexpr float normalized() const noexcept { 
        return mWheelDeltaNormalized;
    }

    constexpr void accumulate(int delta, int wheel_delta_per_indent) noexcept {
        mWheelDelta += delta;
        mWheelDeltaNormalized += delta / static_cast<float>(wheel_delta_per_indent);
    }

    constexpr void reset() noexcept {
        mWheelDelta = 0;
        mWheelDeltaNormalized = 0; 
    }

private:

    int mWheelDelta;
    float mWheelDeltaNormalized;
};

class MouseButtonsState
{
public:

    constexpr MouseButtonsState() noexcept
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

    constexpr const MousePosState& position() const noexcept {
        return mPos; 
    }
    constexpr MousePosState& position() noexcept {
        return mPos;
    }

    constexpr const MouseWheelState& wheel() const noexcept {
        return mWheel; 
    }
    constexpr MouseWheelState& wheel() noexcept {
        return mWheel;
    }

    constexpr const MouseButtonsState& button() const noexcept {
        return mButton;
    }
    constexpr MouseButtonsState& button() noexcept {
        return mButton;
    }

private:
    MousePosState mPos;
    MouseWheelState mWheel;
    MouseButtonsState mButton;
};

class InputState
{
public:

    constexpr const MouseState& mouse() const noexcept {
        return mMouse;
    }

    constexpr MouseState& mouse() noexcept {
        return mMouse;
    }


    constexpr const KeyboardState& keyboard() const noexcept {
        return mKeyboard;
    }

    constexpr KeyboardState& keyboard() noexcept {
        return mKeyboard;
    }

private:
    KeyboardState mKeyboard;
    MouseState mMouse;
};