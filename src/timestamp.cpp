#include "timestamp.hpp"
#include <chrono>

namespace clockskew
{
    std::uint64_t get_timestamp_ns()
    {
        const auto now =
            std::chrono::steady_clock::now();

        const auto duration =
            now.time_since_epoch();

        const auto nanoseconds =
            std::chrono::duration_cast<
                std::chrono::nanoseconds
            >(duration);

        return static_cast<std::uint64_t>(
            nanoseconds.count()
        );
    }
}
