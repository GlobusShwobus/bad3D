#pragma once

#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <source_location>

[[noreturn]] void ThrowHResult(HRESULT hr, const std::source_location& loc);

inline void ThrowIfFailed(HRESULT hr,
	const std::source_location& loc = std::source_location::current())
{
	if (FAILED(hr))
		ThrowHResult(hr, loc);
}