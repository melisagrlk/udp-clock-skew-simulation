#include <iostream>
#include <iomanip>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

#include "virtual_clock.hpp"

using clockskew::VirtualClock;

int passed = 0;
int failed = 0;

void check(bool condition, const std::string& name)
{
    if (condition)
    {
        std::cout << name << ": PASSED\n";
        ++passed;
    }
    else
    {
        std::cout << name << ": FAILED\n";
        ++failed;
    }
}

int main()
{
    constexpr std::uint64_t SECOND = 1000000000ULL;
    constexpr std::uint64_t ELAPSED = 100 * SECOND;

    std::cout << "Virtual Clock Unit Tests\n";
    std::cout << "========================\n\n";

    // Test 1: Zero skew
    {
        VirtualClock clock(0.0, 0);

        const auto reference =
            clock.get_reference_start_ns() + ELAPSED;

        check(
            clock.timestamp_at(reference) == reference,
            "Zero skew test"
        );
    }

    // Test 2: Positive skew
    {
        VirtualClock clock(25.0, 0);

        const auto reference =
            clock.get_reference_start_ns() + ELAPSED;

        const auto actual =
            clock.timestamp_at(reference);

        check(
            actual == reference + 2500000ULL,
            "Positive skew test"
        );
    }

    // Test 3: Negative skew
    {
        VirtualClock clock(-15.0, 0);

        const auto reference =
            clock.get_reference_start_ns() + ELAPSED;

        const auto actual =
            clock.timestamp_at(reference);

        check(
            actual == reference - 1500000ULL,
            "Negative skew test"
        );
    }

    // Test 4: Positive offset
    {
        VirtualClock clock(0.0, 5000000);

        const auto reference =
            clock.get_reference_start_ns() + ELAPSED;

        check(
            clock.timestamp_at(reference) ==
                reference + 5000000ULL,
            "Positive offset test"
        );
    }

    // Test 5: Negative offset
    {
        VirtualClock clock(0.0, -5000000);

        const auto reference =
            clock.get_reference_start_ns() + ELAPSED;

        check(
            clock.timestamp_at(reference) ==
                reference - 5000000ULL,
            "Negative offset test"
        );
    }

    // Test 6: Combined skew and offset
    {
        VirtualClock clock(25.0, 5000000);

        const auto reference =
            clock.get_reference_start_ns() + ELAPSED;

        check(
            clock.timestamp_at(reference) ==
                reference + 7500000ULL,
            "Combined skew and offset test"
        );
    }

    // Test 7: Clock rate
    {
        VirtualClock clock(25.0, 0);

        const long double expected = 1.000025L;
        const long double actual =
            clock.get_clock_rate();

        check(
            std::fabs(actual - expected) < 1e-12L,
            "Clock rate test"
        );
    }

    // Test 8: Monotonicity
    {
        VirtualClock clock(-15.0, 0);

        auto previous = clock.now_ns();
        bool monotonic = true;

        for (int i = 0; i < 10000; ++i)
        {
            const auto current = clock.now_ns();

            if (current < previous)
            {
                monotonic = false;
                break;
            }

            previous = current;
        }

        check(monotonic, "Monotonicity test");
    }

    // Test 9: Invalid skew
    {
        bool rejected = false;

        try
        {
            VirtualClock clock(-1000000.0, 0);
        }
        catch (const std::invalid_argument&)
        {
            rejected = true;
        }

        check(rejected, "Invalid skew test");
    }

    // Test 10: Invalid reference time
    {
        VirtualClock clock(25.0, 0);

        bool rejected = false;

        try
        {
            clock.timestamp_at(
                clock.get_reference_start_ns() - 1
            );
        }
        catch (const std::invalid_argument&)
        {
            rejected = true;
        }

        check(
            rejected,
            "Invalid reference time test"
        );
    }

    // Test 11: Long-duration simulation
    {
        VirtualClock clock(25.0, 0);

        const auto reference =
            clock.get_reference_start_ns() +
            1200 * SECOND;

        const auto actual =
            clock.timestamp_at(reference);

        check(
            actual == reference + 30000000ULL,
            "Long duration test (20 minutes)"
        );
    }

    // Test 12: Timestamp overflow
    {
        VirtualClock clock(100.0, 0);

        bool rejected = false;

        try
        {
            clock.timestamp_at(
                std::numeric_limits<std::uint64_t>::max()
            );
        }
        catch (const std::overflow_error&)
        {
            rejected = true;
        }

        check(rejected, "Timestamp overflow test");
    }

    std::cout << "\n========================\n";
    std::cout << "Total tests: "
              << passed + failed << "\n";
    std::cout << "Passed: " << passed << "\n";
    std::cout << "Failed: " << failed << "\n";

    if (failed == 0)
    {
        std::cout
            << "\nAll virtual clock tests passed.\n";

        return 0;
    }

    return 1;
}
