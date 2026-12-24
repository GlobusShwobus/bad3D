#pragma once

#include <bitset>
#include "Demo/Events.h"

class KeyboardState {
public:

    void Set(Key key, bool down) noexcept {
        const auto k = static_cast<size_t>(key);
        if (k >= kCount) return;

        if (down && !mDown[k])
            mPressed[k] = true;
        else if (!down && mDown[k])
            mReleased[k] = true;

        mDown[k] = down;
    }

    void BeginFrame() noexcept {
        mReleased |= mDown;
        mDown.reset();
    }

    // on focus loss
    void ReleaseAll() noexcept { 
        mDown.reset();
    }  

    bool IsDown(Key k) const noexcept {
        return mDown[size_t(k)]; 
    }

    bool WasPressed(Key k) const noexcept { 
        return mPressed[size_t(k)]; 
    }

    bool WasReleased(Key k) const noexcept {
        return mReleased[size_t(k)]; 
    }

private:
    static constexpr size_t kCount = size_t(Key::Count);
    std::bitset<kCount> mDown, mPressed, mReleased;
};

class MouseState {
public:
    static constexpr int kWheelDelta = 120;

    void Set(const MouseMoveEvent& e) noexcept {
        mX = e.x;
        mY = e.y;
        mDX += e.dx;
        mDY += e.dy;
    }

    void Set(const MouseButtonEvent& e) noexcept {
        mX = e.x;
        mY = e.y;
        const auto b = size_t(e.button);
        if (b >= kButtons) 
            return;

        if (e.down) {
            if (!mDown[b]) 
                mPressed[b] = true;
            mDown[b] = true;
        }
        else {
            if (mDown[b]) 
                mReleased[b] = true;
            mDown[b] = false; 
        }
    }

    void Set(const MouseWheelEvent& e) noexcept {
        mX = e.x; mY = e.y;
        mWheelUnits += e.delta;
        mWheelNotches += e.delta / float(kWheelDelta);
    }

    void BeginFrame() noexcept {
        mDX = mDY = 0;
        mWheelUnits = 0; 
        mWheelNotches = 0.0f;
        mPressed.reset();
        mReleased.reset();
    }

    void ReleaseAll() noexcept { mDown.reset(); }

    int   X() const noexcept { return mX; }
    int   Y() const noexcept { return mY; }
    int   DX() const noexcept { return mDX; }
    int   DY() const noexcept { return mDY; }
    int   WheelUnits() const noexcept { return mWheelUnits; }
    float WheelNotches() const noexcept { return mWheelNotches; }

    bool IsDown(MouseButton b) const noexcept { 
        return mDown[size_t(b)]; 
    }
    bool WasPressed(MouseButton b) const noexcept {
        return mPressed[size_t(b)]; 
    }
    bool WasReleased(MouseButton b) const noexcept {
        return mReleased[size_t(b)]; 
    }

private:
    static constexpr size_t kButtons = size_t(MouseButton::MOUSE_BUTTON_RESERVED);
    int mX = 0, mY = 0, mDX = 0, mDY = 0, mWheelUnits = 0;
    float mWheelNotches = 0.0f;
    std::bitset<kButtons> mDown, mPressed, mReleased;
};
