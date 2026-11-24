#pragma once

#include <chrono>

class DeltaClock final
{
public:
	explicit DeltaClock() noexcept
		:time_point(std::chrono::steady_clock::now())
	{
	}

	std::chrono::steady_clock::duration delta() noexcept
	{
		const auto old = time_point;
		time_point = std::chrono::steady_clock::now();
		return time_point - old;
	}

	void reset()noexcept {
		time_point = std::chrono::steady_clock::now();
	}

private:
	std::chrono::steady_clock::time_point time_point;
};

inline double duration_as_double(const std::chrono::steady_clock::duration& duration) noexcept {
	return std::chrono::duration<double>(duration).count();
}

inline std::size_t duration_as_millisec(const std::chrono::steady_clock::duration& duration) noexcept {
	return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

inline std::size_t duration_as_microsec(const std::chrono::steady_clock::duration& duration) noexcept {
	return std::chrono::duration_cast<std::chrono::microseconds>(duration).count();
}

inline std::size_t duration_as_nanosec(const std::chrono::steady_clock::duration& duration) noexcept {
	return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
}

class SystemClock
{
public:
    SystemClock() 
        :mAge(std::chrono::steady_clock::now())
    {
    }

	double delta() noexcept
	{
		return duration_as_double(mDelta.delta());
	}

    double age() const noexcept {
		return std::chrono::duration<double>(std::chrono::steady_clock::now() - mAge).count();
    }

private:
    std::chrono::steady_clock::time_point mAge;
	DeltaClock mDelta;
};