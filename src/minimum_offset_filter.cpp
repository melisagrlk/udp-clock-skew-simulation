
#include "minimum_offset_filter.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>

namespace clockskew {

MinimumOffsetFilter::MinimumOffsetFilter(
    std::uint64_t window_size_ns
) : window_size_ns_(window_size_ns) {

    if (window_size_ns_ == 0) {
        throw std::invalid_argument(
            "Window size must be greater than zero."
        );
    }
}

std::vector<NormalizedMeasurement>
MinimumOffsetFilter::normalize(
    const std::vector<RawMeasurement>& measurements
) const {

    std::map<std::uint32_t,
             std::vector<RawMeasurement>> devices;

    for (const auto& measurement : measurements) {
        if (measurement.device_id == 0 ||
            measurement.sequence_number == 0) {
            throw std::invalid_argument(
                "Invalid device ID or sequence number."
            );
        }

        devices[measurement.device_id].push_back(measurement);
    }

    std::vector<NormalizedMeasurement> normalized;
    normalized.reserve(measurements.size());

    const auto max_signed = static_cast<std::uint64_t>(
        std::numeric_limits<std::int64_t>::max()
    );

    for (auto& entry : devices) {
        auto& records = entry.second;

        std::sort(
            records.begin(),
            records.end(),
            [](const RawMeasurement& a,
               const RawMeasurement& b) {
                return a.sequence_number < b.sequence_number;
            }
        );

        const auto first_sender =
            records.front().sender_timestamp_ns;

        const auto first_receiver =
            records.front().receiver_timestamp_ns;

        std::uint32_t previous_sequence = 0;
        std::uint64_t previous_sender = first_sender;
        std::uint64_t previous_receiver = first_receiver;

        for (const auto& record : records) {

            if (record.sequence_number == previous_sequence) {
                throw std::invalid_argument(
                    "Duplicate sequence number."
                );
            }

            if (record.sender_timestamp_ns < previous_sender ||
                record.receiver_timestamp_ns < previous_receiver) {
                throw std::invalid_argument(
                    "Non-monotonic timestamp."
                );
            }

            const auto sender_elapsed =
                record.sender_timestamp_ns - first_sender;

            const auto receiver_elapsed =
                record.receiver_timestamp_ns - first_receiver;

            if (sender_elapsed > max_signed ||
                receiver_elapsed > max_signed) {
                throw std::overflow_error(
                    "Elapsed timestamp exceeds signed range."
                );
            }

            const auto relative_offset =
                static_cast<std::int64_t>(receiver_elapsed) -
                static_cast<std::int64_t>(sender_elapsed);

            normalized.push_back({
                record.device_id,
                record.sequence_number,
                receiver_elapsed,
                relative_offset
            });

            previous_sequence = record.sequence_number;
            previous_sender = record.sender_timestamp_ns;
            previous_receiver = record.receiver_timestamp_ns;
        }
    }

    return normalized;
}

std::vector<FilteredMeasurement>
MinimumOffsetFilter::filter(
    const std::vector<NormalizedMeasurement>& measurements
) const {

    using WindowKey =
        std::pair<std::uint32_t, std::uint64_t>;

    std::map<WindowKey, FilteredMeasurement> windows;

    for (const auto& measurement : measurements) {

        if (measurement.device_id == 0 ||
            measurement.sequence_number == 0) {
            throw std::invalid_argument(
                "Invalid normalized measurement."
            );
        }

        const auto window_index =
            measurement.elapsed_time_ns / window_size_ns_;

        const auto window_start =
            window_index * window_size_ns_;

        if (window_start >
            std::numeric_limits<std::uint64_t>::max()
            - window_size_ns_) {
            throw std::overflow_error(
                "Window end timestamp overflow."
            );
        }

        const auto window_end =
            window_start + window_size_ns_;

        const WindowKey key{
            measurement.device_id,
            window_index
        };

        auto it = windows.find(key);

        if (it == windows.end()) {

            windows.emplace(
                key,
                FilteredMeasurement{
                    measurement.device_id,
                    window_index,
                    window_start,
                    window_end,
                    measurement.elapsed_time_ns,
                    measurement.relative_offset_ns,
                    measurement.sequence_number,
                    1
                }
            );

        } else {

            auto& selected = it->second;

            ++selected.samples_in_window;

            const bool lower_offset =
                measurement.relative_offset_ns <
                selected.minimum_offset_ns;

            const bool equal_offset =
                measurement.relative_offset_ns ==
                selected.minimum_offset_ns;

            const bool earlier_measurement =
                measurement.elapsed_time_ns <
                selected.elapsed_time_ns;

            const bool same_time_lower_sequence =
                measurement.elapsed_time_ns ==
                selected.elapsed_time_ns &&
                measurement.sequence_number <
                selected.sequence_number;

            if (lower_offset ||
                (equal_offset &&
                 (earlier_measurement ||
                  same_time_lower_sequence))) {

                selected.elapsed_time_ns =
                    measurement.elapsed_time_ns;

                selected.minimum_offset_ns =
                    measurement.relative_offset_ns;

                selected.sequence_number =
                    measurement.sequence_number;
            }
        }
    }

    std::vector<FilteredMeasurement> filtered;
    filtered.reserve(windows.size());

    for (const auto& entry : windows) {
        filtered.push_back(entry.second);
    }

    return filtered;
}

std::uint64_t
MinimumOffsetFilter::get_window_size_ns() const {
    return window_size_ns_;
}

} // namespace clockskew
