
#include "jitter_simulator.hpp"

#include <iostream>
#include <iomanip>
#include <vector>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

using namespace clockskew;

constexpr std::size_t SAMPLE_COUNT = 100000;
constexpr std::uint64_t UNIFORM_MAX = 5000000;
constexpr std::uint64_t NORMAL_MAX = 10000000;
constexpr std::uint64_t CONSTANT_DELAY_NS = 5000000;
constexpr double TOLERANCE = 0.02;

int passed = 0;
int failed = 0;

void check(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "[PASS] " << name << '\n';
        ++passed;
    } else {
        std::cout << "[FAIL] " << name << '\n';
        ++failed;
    }
}

std::vector<std::uint64_t> generate_samples(
    JitterSimulator& simulator,
    std::size_t count
) {
    std::vector<std::uint64_t> samples;
    samples.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        samples.push_back(simulator.next_delay_ns());
    }

    return samples;
}

bool all_in_range(
    const std::vector<std::uint64_t>& samples,
    std::uint64_t maximum
) {
    return std::all_of(
        samples.begin(),
        samples.end(),
        [maximum](std::uint64_t value) {
            return value <= maximum;
        }
    );
}

double calculate_mean(
    const std::vector<std::uint64_t>& samples
) {
    long double sum = 0.0L;

    for (const auto value : samples) {
        sum += value;
    }

    return static_cast<double>(
        sum / samples.size()
    );
}

double calculate_stddev(
    const std::vector<std::uint64_t>& samples
) {
    const double mean = calculate_mean(samples);

    long double sum_squared = 0.0L;

    for (const auto value : samples) {
        const long double difference =
            static_cast<long double>(value) - mean;

        sum_squared += difference * difference;
    }

    return static_cast<double>(
        std::sqrt(
            sum_squared / (samples.size() - 1)
        )
    );
}

bool approximately_equal(
    double actual,
    double expected
) {
    return std::abs(actual - expected)
        <= std::abs(expected) * TOLERANCE;
}

bool rejects_config(const JitterConfig& config) {
    try {
        JitterSimulator simulator(config);
    } catch (const std::invalid_argument&) {
        return true;
    } catch (...) {
        return false;
    }

    return false;
}

int main() {
    std::cout << "Jitter Simulator Unit Tests\n";
    std::cout << "===========================\n\n";

    // ----------------------------------------
    // Disabled mode tests
    // ----------------------------------------

    std::cout << "Disabled Mode Tests\n";
    std::cout << "-------------------\n";

    JitterSimulator disabled;

    check(
        !disabled.is_enabled() &&
        disabled.get_config().mode ==
            JitterMode::DISABLED,
        "T1 - Default configuration"
    );

    const auto disabled_samples =
        generate_samples(disabled, 1000);

    check(
        all_in_range(disabled_samples, 0),
        "T2 - Disabled delay is always zero"
    );

    // ----------------------------------------
    // Uniform distribution tests
    // ----------------------------------------

    std::cout << "\nUniform Distribution Tests\n";
    std::cout << "--------------------------\n";

    JitterConfig uniform_config;

    uniform_config.mode = JitterMode::UNIFORM;
    uniform_config.max_delay_ns = UNIFORM_MAX;
    uniform_config.seed = 42;

    JitterSimulator uniform(uniform_config);

    check(
        uniform.is_enabled(),
        "T3 - Uniform mode enabled"
    );

    const auto uniform_samples =
        generate_samples(uniform, SAMPLE_COUNT);

    check(
        all_in_range(uniform_samples, UNIFORM_MAX),
        "T4 - Uniform range validation"
    );

    JitterConfig zero_config = uniform_config;
    zero_config.max_delay_ns = 0;

    JitterSimulator zero_uniform(zero_config);

    check(
        all_in_range(
            generate_samples(zero_uniform, 1000),
            0
        ),
        "T5 - Uniform zero maximum"
    );

    const double theoretical_uniform_mean =
        static_cast<double>(UNIFORM_MAX) / 2.0;

    const double maximum =
        static_cast<double>(UNIFORM_MAX);

    const double theoretical_uniform_stddev =
        std::sqrt(maximum * (maximum + 2.0) / 12.0);

    const double uniform_mean =
        calculate_mean(uniform_samples);

    const double uniform_stddev =
        calculate_stddev(uniform_samples);

    check(
        approximately_equal(
            uniform_mean,
            theoretical_uniform_mean
        ),
        "T6 - Uniform mean"
    );

    check(
        approximately_equal(
            uniform_stddev,
            theoretical_uniform_stddev
        ),
        "T7 - Uniform standard deviation"
    );

    JitterSimulator uniform_a(uniform_config);
    JitterSimulator uniform_b(uniform_config);

    const auto uniform_sequence =
        generate_samples(uniform_a, 100);

    check(
        uniform_sequence ==
            generate_samples(uniform_b, 100),
        "T8 - Same uniform seed"
    );

    JitterConfig different_seed = uniform_config;
    different_seed.seed = 100;

    JitterSimulator uniform_c(different_seed);

    check(
        uniform_sequence !=
            generate_samples(uniform_c, 100),
        "T9 - Different uniform seeds"
    );

    uniform_a.reset();

    check(
        uniform_sequence ==
            generate_samples(uniform_a, 100),
        "T10 - Uniform reset"
    );

    // ----------------------------------------
    // Normal distribution tests
    // ----------------------------------------

    std::cout << "\nNormal Distribution Tests\n";
    std::cout << "-------------------------\n";

    JitterConfig normal_config;

    normal_config.mode = JitterMode::NORMAL;
    normal_config.max_delay_ns = NORMAL_MAX;
    normal_config.mean_ns = 5000000.0;
    normal_config.stddev_ns = 2000000.0;
    normal_config.seed = 42;

    JitterSimulator normal(normal_config);

    check(
        normal.is_enabled(),
        "T11 - Normal mode enabled"
    );

    const auto normal_samples =
        generate_samples(normal, SAMPLE_COUNT);

    check(
        all_in_range(normal_samples, NORMAL_MAX),
        "T12 - Normal range validation"
    );

    const auto lower_count = std::count(
        normal_samples.begin(),
        normal_samples.end(),
        0ULL
    );

    const auto upper_count = std::count(
        normal_samples.begin(),
        normal_samples.end(),
        NORMAL_MAX
    );

    check(
        lower_count > 0,
        "T13 - Lower boundary observed"
    );

    check(
        upper_count > 0,
        "T14 - Upper boundary observed"
    );

    const double normal_mean =
        calculate_mean(normal_samples);

    const double normal_stddev =
        calculate_stddev(normal_samples);

    check(
        approximately_equal(
            normal_mean,
            normal_config.mean_ns
        ),
        "T15 - Normal mean"
    );

    JitterSimulator normal_a(normal_config);
    JitterSimulator normal_b(normal_config);

    const auto normal_sequence =
        generate_samples(normal_a, 101);

    check(
        normal_sequence ==
            generate_samples(normal_b, 101),
        "T16 - Same normal seed"
    );

    normal_a.reset();

    check(
        normal_sequence ==
            generate_samples(normal_a, 101),
        "T17 - Normal reset"
    );

    // ----------------------------------------
    // Configuration getter test
    // ----------------------------------------

    std::cout << "\nConfiguration Test\n";
    std::cout << "------------------\n";

    const auto& stored_config = normal.get_config();

    check(
        stored_config.mode == normal_config.mode &&
        stored_config.max_delay_ns ==
            normal_config.max_delay_ns &&
        stored_config.mean_ns == normal_config.mean_ns &&
        stored_config.stddev_ns ==
            normal_config.stddev_ns &&
        stored_config.seed == normal_config.seed,
        "T18 - Configuration getter"
    );

    // ----------------------------------------
    // Invalid configuration tests
    // ----------------------------------------

    std::cout << "\nInvalid Configuration Tests\n";
    std::cout << "---------------------------\n";

    JitterConfig invalid = uniform_config;
    invalid.max_delay_ns = 1000000001ULL;

    check(
        rejects_config(invalid),
        "T19 - Excessive maximum delay"
    );

    invalid = normal_config;
    invalid.stddev_ns = 0.0;

    check(
        rejects_config(invalid),
        "T20 - Zero standard deviation"
    );

    invalid = normal_config;
    invalid.stddev_ns = -1.0;

    check(
        rejects_config(invalid),
        "T21 - Negative standard deviation"
    );

    invalid = normal_config;
    invalid.mean_ns =
        std::numeric_limits<double>::quiet_NaN();

    check(
        rejects_config(invalid),
        "T22 - NaN mean"
    );

    invalid = normal_config;
    invalid.stddev_ns =
        std::numeric_limits<double>::infinity();

    check(
        rejects_config(invalid),
        "T23 - Infinite standard deviation"
    );

    invalid = normal_config;
    invalid.mean_ns = -1000.0;

    check(
        rejects_config(invalid),
        "T24 - Negative mean"
    );

    invalid = uniform_config;
    invalid.mode = static_cast<JitterMode>(99);

    check(
        rejects_config(invalid),
        "T25 - Unsupported jitter mode"
    );

    // ----------------------------------------
    // Constant delay tests
    // ----------------------------------------

    std::cout << "\nConstant Delay Tests\n";
    std::cout << "--------------------\n";

    JitterConfig constant_config;

    constant_config.mode = JitterMode::CONSTANT;
    constant_config.constant_delay_ns =
        CONSTANT_DELAY_NS;
    constant_config.seed = 42;

    JitterSimulator constant(constant_config);

    check(
        constant.is_enabled(),
        "T26 - Constant mode enabled"
    );

    const auto constant_samples =
        generate_samples(constant, 1000);

    check(
        std::all_of(
            constant_samples.begin(),
            constant_samples.end(),
            [](std::uint64_t value) {
                return value == CONSTANT_DELAY_NS;
            }
        ),
        "T27 - Constant delay values"
    );

    const double constant_mean =
        calculate_mean(constant_samples);

    check(
        constant_mean ==
            static_cast<double>(CONSTANT_DELAY_NS),
        "T28 - Constant mean"
    );

    const double constant_stddev =
        calculate_stddev(constant_samples);

    check(
        constant_stddev == 0.0,
        "T29 - Constant standard deviation"
    );

    JitterConfig zero_constant_config =
        constant_config;

    zero_constant_config.constant_delay_ns = 0;

    JitterSimulator zero_constant(
        zero_constant_config
    );

    check(
        all_in_range(
            generate_samples(zero_constant, 1000),
            0
        ),
        "T30 - Zero constant delay"
    );

    JitterConfig maximum_constant_config =
        constant_config;

    maximum_constant_config.constant_delay_ns =
        1000000000ULL;

    JitterSimulator maximum_constant(
        maximum_constant_config
    );

    check(
        maximum_constant.next_delay_ns() ==
            1000000000ULL,
        "T31 - Maximum supported constant delay"
    );

    JitterConfig invalid_constant_config =
        constant_config;

    invalid_constant_config.constant_delay_ns =
        1000000001ULL;

    check(
        rejects_config(invalid_constant_config),
        "T32 - Excessive constant delay"
    );

    constant.reset();

    check(
        constant_samples ==
            generate_samples(constant, 1000),
        "T33 - Constant reset"
    );

    JitterConfig constant_seed_config =
        constant_config;

    constant_seed_config.seed = 100;

    JitterSimulator constant_other_seed(
        constant_seed_config
    );

    check(
        constant_samples ==
            generate_samples(
                constant_other_seed, 1000
            ),
        "T34 - Constant seed independence"
    );

    const auto& stored_constant_config =
        constant.get_config();

    check(
        stored_constant_config.mode ==
            JitterMode::CONSTANT &&
        stored_constant_config.constant_delay_ns ==
            CONSTANT_DELAY_NS &&
        stored_constant_config.seed ==
            constant_config.seed,
        "T35 - Constant configuration getter"
    );

    // ----------------------------------------
    // Statistical results
    // ----------------------------------------

    std::cout << std::fixed << std::setprecision(6);

    std::cout << "\nStatistical Results\n";
    std::cout << "===================\n";

    std::cout << "Samples per distribution: "
              << SAMPLE_COUNT << '\n';

    std::cout << "\nUniform Distribution\n";

    std::cout << "Theoretical mean: "
              << theoretical_uniform_mean / 1000000.0
              << " ms\n";

    std::cout << "Measured mean: "
              << uniform_mean / 1000000.0
              << " ms\n";

    std::cout << "Theoretical standard deviation: "
              << theoretical_uniform_stddev / 1000000.0
              << " ms\n";

    std::cout << "Measured standard deviation: "
              << uniform_stddev / 1000000.0
              << " ms\n";

    std::cout << "Minimum: "
              << *std::min_element(
                     uniform_samples.begin(),
                     uniform_samples.end()
                 )
              << " ns\n";

    std::cout << "Maximum: "
              << *std::max_element(
                     uniform_samples.begin(),
                     uniform_samples.end()
                 )
              << " ns\n";

    std::cout << "\nClamped Normal Distribution\n";

    std::cout << "Configured mean: "
              << normal_config.mean_ns / 1000000.0
              << " ms\n";

    std::cout << "Measured mean: "
              << normal_mean / 1000000.0
              << " ms\n";

    std::cout << "Configured standard deviation: "
              << normal_config.stddev_ns / 1000000.0
              << " ms\n";

    std::cout << "Measured standard deviation: "
              << normal_stddev / 1000000.0
              << " ms\n";

    std::cout << "Lower boundary count: "
              << lower_count << '\n';

    std::cout << "Upper boundary count: "
              << upper_count << '\n';

    std::cout << "Boundary percentage: "
              << 100.0 *
                 static_cast<double>(
                     lower_count + upper_count
                 ) / SAMPLE_COUNT
              << "%\n";

    std::cout << "\nConstant Delay Statistics\n";

    std::cout << "Sample count: "
              << constant_samples.size() << '\n';

    std::cout << "Configured delay: "
              << CONSTANT_DELAY_NS / 1000000.0
              << " ms\n";

    std::cout << "Measured mean: "
              << constant_mean / 1000000.0
              << " ms\n";

    std::cout << "Measured standard deviation: "
              << constant_stddev / 1000000.0
              << " ms\n";

    // ----------------------------------------
    // Final summary
    // ----------------------------------------

    std::cout << "\nTest Summary\n";
    std::cout << "============\n";

    std::cout << "Total tests: "
              << passed + failed << '\n';

    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    std::cout << "Overall result: "
              << (failed == 0 ? "PASS" : "FAIL")
              << '\n';

    return failed == 0 ? 0 : 1;
}
