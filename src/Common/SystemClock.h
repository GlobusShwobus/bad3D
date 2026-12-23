#pragma once

#include <chrono>

class DeltaClock final
{
public:
	explicit DeltaClock() noexcept
		:mTimePoint(std::chrono::steady_clock::now())
	{
	}

	std::chrono::steady_clock::duration DurationSinceLastCall() noexcept {
		const auto old = mTimePoint;
		mTimePoint = std::chrono::steady_clock::now();
		return mTimePoint - old;
	}

	void Reset()noexcept {
		mTimePoint = std::chrono::steady_clock::now();
	}

private:
	std::chrono::steady_clock::time_point mTimePoint;
};

static inline double DurationAsDouble(const std::chrono::steady_clock::duration& duration) noexcept {
	return std::chrono::duration<double>(duration).count();
}

static inline std::size_t DurationAsMillisec(const std::chrono::steady_clock::duration& duration) noexcept {
	return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

static inline std::size_t DurationAsMicrosec(const std::chrono::steady_clock::duration& duration) noexcept {
	return std::chrono::duration_cast<std::chrono::microseconds>(duration).count();
}

static inline std::size_t DurationAsNanosec(const std::chrono::steady_clock::duration& duration) noexcept {
	return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
}

class Clock
{
public:
	Clock()
        :mAge(std::chrono::steady_clock::now())
    {
    }

	double Delta() noexcept {
		return DurationAsDouble(mDelta.DurationSinceLastCall());
	}

    double Age() const noexcept {
		return std::chrono::duration<double>(std::chrono::steady_clock::now() - mAge).count();
    }

	void Reset() noexcept {
		mDelta.Reset();
		mAge = std::chrono::steady_clock::now();
	}

private:
    std::chrono::steady_clock::time_point mAge;
	DeltaClock mDelta;
};