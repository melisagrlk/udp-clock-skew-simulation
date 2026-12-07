#include "virtual_clock.hpp"
#include "timestamp.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace clockskew
{

VirtualClock::VirtualClock(
    double skew_ppm,
    std::int64_t offset_ns
)
    : skew_ppm_(skew_ppm),
      offset_ns_(offset_ns),
      clock_rate_(
          1.0L +
          static_cast<long double>(skew_ppm) / 1000000.0L
      ),
      reference_start_ns_(get_timestamp_ns())
{
    if (!std::isfinite(skew_ppm_) ||
        clock_rate_ <= 0.0L)
    {
        throw std::invalid_argument(
            "Invalid clock skew value."
        );
    }
}

std::uint64_t VirtualClock::now_ns() const
{
    return timestamp_at(get_timestamp_ns());
}

std::uint64_t VirtualClock::timestamp_at(
    std::uint64_t reference_ns
) const
{
    if (reference_ns < reference_start_ns_)
    {
        throw std::invalid_argument(
            "Reference timestamp precedes clock start."
        );
    }

    const std::uint64_t elapsed_ns =
        reference_ns - reference_start_ns_;

    const long double scaled_elapsed_ns =
        static_cast<long double>(elapsed_ns) *
        clock_rate_;

    const long double virtual_timestamp_ns =
        static_cast<long double>(reference_start_ns_) +
        scaled_elapsed_ns +
        static_cast<long double>(offset_ns_);

    const long double rounded_timestamp_ns =
        std::round(virtual_timestamp_ns);

    const long double upper_bound =
        std::ldexp(
            1.0L,
            std::numeric_limits<std::uint64_t>::digits
        );

    if (!std::isfinite(rounded_timestamp_ns) ||
        rounded_timestamp_ns < 0.0L ||
        rounded_timestamp_ns >= upper_bound)
    {
        throw std::overflow_error(
            "Virtual timestamp is out of range."
        );
    }

    return static_cast<std::uint64_t>(
        rounded_timestamp_ns
    );
}

double VirtualClock::get_skew_ppm() const
{
    return skew_ppm_;
}

std::int64_t VirtualClock::get_offset_ns() const
{
    return offset_ns_;
}

long double VirtualClock::get_clock_rate() const
{
    return clock_rate_;
}

std::uint64_t VirtualClock::get_reference_start_ns() const
{
    return reference_start_ns_;
}

}
