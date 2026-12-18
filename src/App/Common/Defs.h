#pragma once

#include <cstdint>

static constexpr uint32_t MAX_UINT32 = 0xFFFFFFFF;
static constexpr uint64_t UNINITALIZED_UINT32 = MAX_UINT32;
static constexpr uint64_t MAX_UINT64 = 0xFFFFFFFFFFFFFFFF;
static constexpr uint64_t UNINITALIZED_UINT64 = MAX_UINT64;
static constexpr float    MAX_FLOAT32 = 3.402823466e+38f;
static constexpr double   MAX_FLOAT64 = 1.7976931348623157e+308;

static constexpr uint32_t DEFAULT_INT = 0u;
static constexpr float    DEFAULT_FLOAT = 0.0f;
static constexpr double   DEFAULT_DOUBLE = 0.0;

static constexpr uint32_t ROOT_SIGNATURE_ROOT_PARAMETER_COUNT_MAX = 32u;
static constexpr uint32_t ROOT_SIGNATURE_DWORD_VALUE_MAX = 32u;

constexpr unsigned long long KB(unsigned long long x) noexcept {
    return x * 1024ULL;
}

constexpr unsigned long long MB(unsigned long long x) noexcept {
    return x * 1024ULL * 1024ULL;
}

enum PageSize : unsigned long long
{
    _64KB = KB(64),
    _1MB = MB(1),
    _2MB = MB(2),
    _4MB = MB(4),
    _8MB = MB(8),
    _16MB = MB(16),
    _32MB = MB(32),
    _64MB = MB(64),
    _128MB = MB(128),
    _256MB = MB(256)
};