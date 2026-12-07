#ifndef VIRTUAL_CLOCK_HPP
#define VIRTUAL_CLOCK_HPP

#include <cstdint>

namespace clockskew
{

class VirtualClock
{
public:

    // Constructor
    explicit VirtualClock(
        double skew_ppm = 0.0,
        std::int64_t offset_ns = 0
    );

    // Generate current virtual timestamp
    std::uint64_t now_ns() const;

    // Calculate virtual timestamp at a given reference time
    std::uint64_t timestamp_at(
        std::uint64_t reference_ns
    ) const;

    // Get clock configuration
    double get_skew_ppm() const;

    std::int64_t get_offset_ns() const;

    long double get_clock_rate() const;

    std::uint64_t get_reference_start_ns() const;

private:

    double skew_ppm_;

    std::int64_t offset_ns_;

    long double clock_rate_;

    std::uint64_t reference_start_ns_;
};

}

#endif
