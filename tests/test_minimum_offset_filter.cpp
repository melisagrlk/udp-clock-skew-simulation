
#include "minimum_offset_filter.hpp"

#include <iostream>
#include <vector>
#include <stdexcept>
#include <limits>
#include <functional>
#include <string>

using namespace clockskew;

int passed = 0;
int failed = 0;

void check(bool condition, const std::string& name) {
    if (condition) {
        ++passed;
        std::cout << "[PASS] " << name << '\n';
    } else {
        ++failed;
        std::cout << "[FAIL] " << name << '\n';
    }
}

template<typename Exception>
bool throws_exception(const std::function<void()>& action) {
    try {
        action();
    } catch (const Exception&) {
        return true;
    } catch (...) {
        return false;
    }

    return false;
}

int main() {
    MinimumOffsetFilter filter;

    const std::uint64_t second = 1000000000ULL;

    std::cout << "Minimum Offset Filter Unit Tests\n";
    std::cout << "================================\n\n";

    // T1 - Default window size
    check(
        filter.get_window_size_ns() == 10 * second,
        "T1 - Default window size"
    );

    // T2 - Custom window size
    MinimumOffsetFilter custom_filter(5 * second);

    check(
        custom_filter.get_window_size_ns() == 5 * second,
        "T2 - Custom window size"
    );

    // T3 - Invalid window size
    check(
        throws_exception<std::invalid_argument>([] {
            MinimumOffsetFilter invalid_filter(0);
        }),
        "T3 - Zero window rejection"
    );

    // T4 - Empty normalization input
    check(
        filter.normalize({}).empty(),
        "T4 - Empty normalization input"
    );

    // T5 - Empty filtering input
    check(
        filter.filter({}).empty(),
        "T5 - Empty filtering input"
    );

    // T6 - First measurement normalization
    auto normalized = filter.normalize({
        {1, 1, 1000, 1200}
    });

    check(
        normalized.size() == 1 &&
        normalized[0].elapsed_time_ns == 0 &&
        normalized[0].relative_offset_ns == 0,
        "T6 - First measurement normalization"
    );

    // T7 - Positive relative offset
    normalized = filter.normalize({
        {1, 1, 1000, 1200},
        {1, 2, 2000, 2300}
    });

    check(
        normalized.size() == 2 &&
        normalized[1].elapsed_time_ns == 1100 &&
        normalized[1].relative_offset_ns == 100,
        "T7 - Positive relative offset"
    );

    // T8 - Negative relative offset
    normalized = filter.normalize({
        {1, 1, 1000, 1200},
        {1, 2, 2000, 2100}
    });

    check(
        normalized.size() == 2 &&
        normalized[1].relative_offset_ns == -100,
        "T8 - Negative relative offset"
    );

    // T9 - Independent device normalization
    normalized = filter.normalize({
        {1, 1, 1000, 1200},
        {2, 1, 5000, 5500},
        {1, 2, 2000, 2300},
        {2, 2, 6000, 6400}
    });

    check(
        normalized.size() == 4 &&
        normalized[0].relative_offset_ns == 0 &&
        normalized[1].relative_offset_ns == 100 &&
        normalized[2].relative_offset_ns == 0 &&
        normalized[3].relative_offset_ns == -100,
        "T9 - Independent device normalization"
    );

    // T10 - Sequence sorting
    normalized = filter.normalize({
        {1, 3, 3000, 3300},
        {1, 1, 1000, 1100},
        {1, 2, 2000, 2200}
    });

    check(
        normalized.size() == 3 &&
        normalized[0].sequence_number == 1 &&
        normalized[1].sequence_number == 2 &&
        normalized[2].sequence_number == 3,
        "T10 - Sequence sorting"
    );

    // T11 - Duplicate sequence rejection
    check(
        throws_exception<std::invalid_argument>([&] {
            filter.normalize({
                {1, 1, 1000, 1200},
                {1, 1, 2000, 2200}
            });
        }),
        "T11 - Duplicate sequence rejection"
    );

    // T12 - Invalid device ID
    check(
        throws_exception<std::invalid_argument>([&] {
            filter.normalize({
                {0, 1, 1000, 1200}
            });
        }),
        "T12 - Invalid device ID rejection"
    );

    // T13 - Invalid sequence number
    check(
        throws_exception<std::invalid_argument>([&] {
            filter.normalize({
                {1, 0, 1000, 1200}
            });
        }),
        "T13 - Invalid sequence rejection"
    );

    // T14 - Non-monotonic sender timestamp
    check(
        throws_exception<std::invalid_argument>([&] {
            filter.normalize({
                {1, 1, 2000, 2200},
                {1, 2, 1000, 3200}
            });
        }),
        "T14 - Non-monotonic sender rejection"
    );

    // T15 - Non-monotonic receiver timestamp
    check(
        throws_exception<std::invalid_argument>([&] {
            filter.normalize({
                {1, 1, 1000, 2200},
                {1, 2, 2000, 2100}
            });
        }),
        "T15 - Non-monotonic receiver rejection"
    );

    // T16 - Minimum selection
    auto filtered = filter.filter({
        {1, 1, 0, 0},
        {1, 2, second, -100},
        {1, 3, 2 * second, -300},
        {1, 4, 3 * second, 200}
    });

    check(
        filtered.size() == 1 &&
        filtered[0].minimum_offset_ns == -300 &&
        filtered[0].sequence_number == 3 &&
        filtered[0].samples_in_window == 4,
        "T16 - Minimum offset selection"
    );

    // T17 - Window boundary
    filtered = filter.filter({
        {1, 1, 0, 0},
        {1, 2, 10 * second - 1, -100},
        {1, 3, 10 * second, -200}
    });

    check(
        filtered.size() == 2 &&
        filtered[0].window_index == 0 &&
        filtered[0].samples_in_window == 2 &&
        filtered[1].window_index == 1 &&
        filtered[1].samples_in_window == 1,
        "T17 - Window boundary"
    );

    // T18 - Multiple devices
    filtered = filter.filter({
        {1, 1, 0, 100},
        {2, 1, 0, -500},
        {1, 2, second, -100},
        {2, 2, second, -200}
    });

    check(
        filtered.size() == 2 &&
        filtered[0].device_id == 1 &&
        filtered[0].minimum_offset_ns == -100 &&
        filtered[1].device_id == 2 &&
        filtered[1].minimum_offset_ns == -500,
        "T18 - Independent device filtering"
    );

    // T19 - Equal minimum, earlier timestamp
    filtered = filter.filter({
        {1, 2, 2 * second, -100},
        {1, 1, second, -100}
    });

    check(
        filtered.size() == 1 &&
        filtered[0].sequence_number == 1,
        "T19 - Equal minimum timestamp tie-break"
    );

    // T20 - Equal minimum and timestamp
    filtered = filter.filter({
        {1, 5, second, -100},
        {1, 3, second, -100}
    });

    check(
        filtered.size() == 1 &&
        filtered[0].sequence_number == 3,
        "T20 - Sequence tie-break"
    );

    // T21 - Empty window omission
    filtered = filter.filter({
        {1, 1, 0, 0},
        {1, 2, 30 * second, -300}
    });

    check(
        filtered.size() == 2 &&
        filtered[0].window_index == 0 &&
        filtered[1].window_index == 3,
        "T21 - Empty window omission"
    );

    // T22 - Window metadata
    filtered = filter.filter({
        {1, 1, 15 * second, -200}
    });

    check(
        filtered.size() == 1 &&
        filtered[0].window_start_ns == 10 * second &&
        filtered[0].window_end_ns == 20 * second &&
        filtered[0].elapsed_time_ns == 15 * second,
        "T22 - Window metadata"
    );

    // T23 - Invalid normalized measurement
    check(
        throws_exception<std::invalid_argument>([&] {
            filter.filter({
                {0, 1, 0, 0}
            });
        }),
        "T23 - Invalid normalized measurement"
    );

    // T24 - Normalization overflow
    check(
        throws_exception<std::overflow_error>([&] {
            filter.normalize({
                {1, 1, 0, 0},
                {1, 2,
                 std::numeric_limits<std::uint64_t>::max(),
                 100}
            });
        }),
        "T24 - Normalization overflow rejection"
    );

    // T25 - Window overflow
    check(
        throws_exception<std::overflow_error>([&] {
            filter.filter({
                {1, 1,
                 std::numeric_limits<std::uint64_t>::max(),
                 0}
            });
        }),
        "T25 - Window overflow rejection"
    );

    // T26 - Complete normalization and filtering
    std::vector<RawMeasurement> raw;

    for (std::uint32_t i = 0; i < 600; ++i) {
        const std::uint64_t elapsed =
            static_cast<std::uint64_t>(i) * 100000000ULL;

        const std::uint64_t skew_error =
            static_cast<std::uint64_t>(i) * 2500ULL;

        raw.push_back({
            1,
            i + 1,
            100000000000ULL + elapsed + skew_error,
            100000200000ULL + elapsed
        });
    }

    normalized = filter.normalize(raw);
    filtered = filter.filter(normalized);

    bool pipeline_valid =
        normalized.size() == 600 &&
        filtered.size() == 6;

    if (pipeline_valid) {
        for (std::size_t i = 0; i < filtered.size(); ++i) {
            const auto expected_sequence =
                static_cast<std::uint32_t>((i + 1) * 100);

            const auto expected_offset =
                -static_cast<std::int64_t>(
                    expected_sequence - 1
                ) * 2500;

            if (filtered[i].samples_in_window != 100 ||
                filtered[i].sequence_number != expected_sequence ||
                filtered[i].minimum_offset_ns != expected_offset) {
                pipeline_valid = false;
            }
        }
    }

    check(
        pipeline_valid,
        "T26 - Complete 600-packet filtering pipeline"
    );

    std::cout << "\nTest Summary\n";
    std::cout << "============\n";
    std::cout << "Total tests: " << passed + failed << '\n';
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "Overall result: "
              << (failed == 0 ? "PASS" : "FAIL")
              << '\n';

    return failed == 0 ? 0 : 1;
}
