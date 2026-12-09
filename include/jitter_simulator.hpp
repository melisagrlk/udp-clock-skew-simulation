
#ifndef JITTER_SIMULATOR_HPP
#define JITTER_SIMULATOR_HPP

#include <cstdint>
#include <random>

namespace clockskew {

enum class JitterMode {
    DISABLED,
    UNIFORM,
    NORMAL,
    CONSTANT
};

struct JitterConfig {
    JitterMode mode = JitterMode::DISABLED;

    std::uint64_t max_delay_ns = 0;

    double mean_ns = 0.0;

    double stddev_ns = 1.0;

    std::uint32_t seed = 42;

    std::uint64_t constant_delay_ns = 0;
};

class JitterSimulator {
public:
    explicit JitterSimulator(
        const JitterConfig& config = JitterConfig{}
    );

    std::uint64_t next_delay_ns();

    void reset();

    const JitterConfig& get_config() const;

    bool is_enabled() const;

private:
    static void validate_config(
        const JitterConfig& config
    );

    JitterConfig config_;

    std::mt19937 generator_;

    std::uniform_int_distribution<std::uint64_t>
        uniform_distribution_;

    std::normal_distribution<double>
        normal_distribution_;
};

} // namespace clockskew

#endif // JITTER_SIMULATOR_HPP
