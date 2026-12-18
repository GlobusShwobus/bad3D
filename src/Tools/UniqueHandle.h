#pragma once

#include <utility>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

class UniqueHandle
{
public:
	UniqueHandle() noexcept = default;

	explicit UniqueHandle(HANDLE h) noexcept 
		: mHandle(h) 
	{}

	~UniqueHandle() { 
		Reset(); 
	}

	UniqueHandle(const UniqueHandle&) = delete;
	UniqueHandle& operator=(const UniqueHandle&) = delete;

	UniqueHandle(UniqueHandle&& rhs) noexcept
		: mHandle(std::exchange(rhs.mHandle, nullptr))
	{
	}

	UniqueHandle& operator=(UniqueHandle&& rhs) noexcept {
		if (this != &rhs)
			Reset(std::exchange(rhs.mHandle, nullptr));
		return *this;
	}

	void Reset(HANDLE h = nullptr) noexcept {
		if (mHandle)
			::CloseHandle(mHandle);
		mHandle = h;
	}

	HANDLE Get() const noexcept { 
		return mHandle;
	}

	explicit operator bool() const noexcept {
		return mHandle != nullptr; 
	}

private:
	HANDLE mHandle = nullptr;
};