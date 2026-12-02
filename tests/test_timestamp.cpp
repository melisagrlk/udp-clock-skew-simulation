#include <iostream>
#include <chrono>
#include <thread>
#include <limits>

#include "timestamp.hpp"

int main()
{
    // Test 1: Timestamp generation

    const auto t1 =
        clockskew::get_timestamp_ns();

    std::cout << "First timestamp: "
              << t1 << " ns\n";

    // Wait for 100 milliseconds

    std::this_thread::sleep_for(
        std::chrono::milliseconds(100)
    );

    const auto t2 =
        clockskew::get_timestamp_ns();

    std::cout << "Second timestamp: "
              << t2 << " ns\n";

    // Test 2: Monotonicity

    if (t2 < t1)
    {
        std::cerr << "Monotonicity test: FAILED\n";
        return 1;
    }

    std::cout << "Monotonicity test: PASSED\n";

    // Test 3: Elapsed time

    const auto elapsed_ns = t2 - t1;

    const double elapsed_ms =
        static_cast<double>(elapsed_ns) / 1000000.0;

    std::cout << "Elapsed time: "
              << elapsed_ns << " ns\n";

    std::cout << "Elapsed time: "
              << elapsed_ms << " ms\n";

    if (elapsed_ns < 100000000ULL)
    {
        std::cerr << "Elapsed time test: FAILED\n";
        return 1;
    }

    std::cout << "Elapsed time test: PASSED\n";

    // Test 4: Nominal clock period

    using Clock = std::chrono::steady_clock;

    const double period_ns =
        static_cast<double>(Clock::period::num) /
        Clock::period::den * 1000000000.0;

    std::cout << "Clock is steady: "
              << std::boolalpha
              << Clock::is_steady << '\n';

    std::cout << "Nominal clock period: "
              << period_ns << " ns\n";

    // Test 5: Repeated timestamp measurements

    std::uint64_t min_difference =
        std::numeric_limits<std::uint64_t>::max();

    auto previous =
        clockskew::get_timestamp_ns();

    for (int i = 0; i < 10000; ++i)
    {
        const auto current =
            clockskew::get_timestamp_ns();

        if (current < previous)
        {
            std::cerr << "Repeated clock test: FAILED\n";
            return 1;
        }

        const auto difference =
            current - previous;

        if (difference > 0 &&
            difference < min_difference)
        {
            min_difference = difference;
        }

        previous = current;
    }

    if (min_difference ==
        std::numeric_limits<std::uint64_t>::max())
    {
        std::cerr << "No positive clock difference observed.\n";
        return 1;
    }

    std::cout << "Minimum observed difference: "
              << min_difference << " ns\n";

    std::cout << "Repeated clock test: PASSED\n";

    std::cout << "\nAll timestamp tests passed.\n";

    return 0;
}
