
#include "jitter_simulator.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace clockskew {

namespace {

constexpr std::uint64_t MAX_SUPPORTED_DELAY_NS =
    1000000000ULL;

} // anonymous namespace

JitterSimulator::JitterSimulator(
    const JitterConfig& config
)
    : config_(config),
      generator_(config.seed),
      uniform_distribution_(0, 0),
      normal_distribution_(0.0, 1.0)
{
    validate_config(config_);

    if (config_.mode == JitterMode::UNIFORM) {
        uniform_distribution_ =
            std::uniform_int_distribution<std::uint64_t>(
                0,
                config_.max_delay_ns
            );
    }

    if (config_.mode == JitterMode::NORMAL) {
        normal_distribution_ =
            std::normal_distribution<double>(
                config_.mean_ns,
                config_.stddev_ns
            );
    }
}

void JitterSimulator::validate_config(
    const JitterConfig& config
) {
    if (config.max_delay_ns > MAX_SUPPORTED_DELAY_NS) {
        throw std::invalid_argument(
            "Maximum delay exceeds supported limit"
        );
    }

    switch (config.mode) {

        case JitterMode::DISABLED:
            break;

        case JitterMode::UNIFORM:
            break;

        case JitterMode::CONSTANT:

            if (config.constant_delay_ns >
               MAX_SUPPORTED_DELAY_NS) {
               throw std::invalid_argument(
                   "Constant delay exceeds supported limit"
               );
            }

            break;

        case JitterMode::NORMAL:

            if (!std::isfinite(config.mean_ns)) {
                throw std::invalid_argument(
                    "Normal mean must be finite"
                );
            }

            if (!std::isfinite(config.stddev_ns)) {
                throw std::invalid_argument(
                    "Normal standard deviation must be finite"
                );
            }

            if (config.mean_ns < 0.0 ||
                config.mean_ns >
                    static_cast<double>(MAX_SUPPORTED_DELAY_NS)) {
                throw std::invalid_argument(
                    "Normal mean is outside supported range"
                );
            }

            if (config.stddev_ns <= 0.0 ||
                config.stddev_ns >
                    static_cast<double>(MAX_SUPPORTED_DELAY_NS)) {
                throw std::invalid_argument(
                    "Normal standard deviation is outside supported range"
                );
            }

            break;

        default:
            throw std::invalid_argument(
                "Unsupported jitter mode"
            );
    }
}

std::uint64_t JitterSimulator::next_delay_ns() {
    switch (config_.mode) {

        case JitterMode::DISABLED:
            return 0;

        case JitterMode::CONSTANT:
            return config_.constant_delay_ns;

        case JitterMode::UNIFORM:
            return uniform_distribution_(generator_);

        case JitterMode::NORMAL: {
            const double raw_delay =
                normal_distribution_(generator_);

            if (!std::isfinite(raw_delay)) {
                throw std::runtime_error(
                    "Generated delay is not finite"
                );
            }

            const double clamped_delay = std::clamp(
                raw_delay,
                0.0,
                static_cast<double>(config_.max_delay_ns)
            );

            const auto rounded_delay =
                std::llround(clamped_delay);

            return static_cast<std::uint64_t>(
                rounded_delay
            );
        }

        default:
            throw std::logic_error(
                "Invalid internal jitter mode"
            );
    }
}

void JitterSimulator::reset() {
    generator_.seed(config_.seed);

    uniform_distribution_.reset();

    normal_distribution_.reset();
}

const JitterConfig& JitterSimulator::get_config() const {
    return config_;
}

bool JitterSimulator::is_enabled() const {
    return config_.mode != JitterMode::DISABLED;
}

} // namespace clockskew
