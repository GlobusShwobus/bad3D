#pragma once

#include <cstdint>

namespace Config 
{
	inline constexpr uint32_t WINDOW_RTV_COUNT = 3u;

	inline constexpr uint32_t ROOT_PARAMETER_LIMIT = 32u;
	inline constexpr uint32_t ROOT_DWORD_LIMIT = 64u;
	inline constexpr uint32_t NOT_A_ROOT_TABLE = 0xFFFFFFFF;

	inline constexpr uint32_t RGBA_COUNT = 4u;

	inline constexpr uint32_t UNKNOWN_INT32 = UINT32_MAX;
	inline constexpr uint64_t UNKNOWN_INT64 = UINT64_MAX;
	inline constexpr long UNKNOWN_LONG = LONG_MAX;
	inline constexpr float UNKNOWN_FLOAT32 = 3.402823466e+38f;
	inline constexpr double UNKNOWN_FLOAT64 = 1.7976931348623157e+308;
}