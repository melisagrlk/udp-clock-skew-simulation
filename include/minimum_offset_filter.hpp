
#ifndef MINIMUM_OFFSET_FILTER_HPP
#define MINIMUM_OFFSET_FILTER_HPP

#include <cstdint>
#include <vector>

namespace clockskew {

struct RawMeasurement {
    std::uint32_t device_id;
    std::uint32_t sequence_number;
    std::uint64_t sender_timestamp_ns;
    std::uint64_t receiver_timestamp_ns;
};

struct NormalizedMeasurement {
    std::uint32_t device_id;
    std::uint32_t sequence_number;
    std::uint64_t elapsed_time_ns;
    std::int64_t relative_offset_ns;
};

struct FilteredMeasurement {
    std::uint32_t device_id;
    std::uint64_t window_index;
    std::uint64_t window_start_ns;
    std::uint64_t window_end_ns;
    std::uint64_t elapsed_time_ns;
    std::int64_t minimum_offset_ns;
    std::uint32_t sequence_number;
    std::uint64_t samples_in_window;
};

class MinimumOffsetFilter {
public:
    explicit MinimumOffsetFilter(
        std::uint64_t window_size_ns = 10000000000ULL
    );

    std::vector<NormalizedMeasurement> normalize(
        const std::vector<RawMeasurement>& measurements
    ) const;

    std::vector<FilteredMeasurement> filter(
        const std::vector<NormalizedMeasurement>& measurements
    ) const;

    std::uint64_t get_window_size_ns() const;

private:
    std::uint64_t window_size_ns_;
};

} // namespace clockskew

#endif
