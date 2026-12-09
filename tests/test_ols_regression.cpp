
#include "ols_regression.hpp"

#include <iostream>
#include <vector>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <functional>
#include <string>

using namespace clockskew;

int passed = 0;
int failed = 0;

void check(
    bool condition,
    const std::string& name
) {
    if (condition) {
        ++passed;
        std::cout << "[PASS] " << name << '\n';
    } else {
        ++failed;
        std::cout << "[FAIL] " << name << '\n';
    }
}

bool near(
    double actual,
    double expected,
    double tolerance = 1e-6
) {
    return std::abs(actual - expected) <= tolerance;
}

bool rejects(const std::function<void()>& action) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return true;
    } catch (...) {
        return false;
    }

    return false;
}

std::vector<RegressionPoint> generate_points(
    int skew_ppm,
    std::int64_t intercept_ns = 0,
    std::size_t count = 600
) {
    std::vector<RegressionPoint> points;

    for (std::size_t i = 0; i < count; ++i) {
        const std::uint64_t elapsed =
            static_cast<std::uint64_t>(i) *
            100000000ULL;

        const std::int64_t offset =
            intercept_ns -
            static_cast<std::int64_t>(i) *
            static_cast<std::int64_t>(skew_ppm) *
            100;

        points.push_back({elapsed, offset});
    }

    return points;
}

int main() {
    OLSRegression regression;

    std::cout << "OLS Regression Unit Tests\n"
              << "=========================\n\n";

    // T1 - Positive skew
    const auto positive =
        regression.fit(generate_points(25));

    check(
        near(positive.estimated_skew_ppm, 25.0),
        "T1 - Positive skew (+25 ppm)"
    );

    // T2 - Negative skew
    const auto negative =
        regression.fit(generate_points(-15));

    check(
        near(negative.estimated_skew_ppm, -15.0),
        "T2 - Negative skew (-15 ppm)"
    );

    // T3 - Zero skew
    const auto zero =
        regression.fit(generate_points(0));

    check(
        near(zero.estimated_skew_ppm, 0.0),
        "T3 - Zero skew"
    );

    // T4 - Device 3
    check(
        near(
            regression.fit(
                generate_points(50)
            ).estimated_skew_ppm,
            50.0
        ),
        "T4 - Positive skew (+50 ppm)"
    );

    // T5 - Device 4
    check(
        near(
            regression.fit(
                generate_points(-40)
            ).estimated_skew_ppm,
            -40.0
        ),
        "T5 - Negative skew (-40 ppm)"
    );

    // T6 - Slope
    check(
        near(positive.slope, -0.000025, 1e-12),
        "T6 - Regression slope"
    );

    // T7 - Zero intercept
    check(
        near(positive.intercept_ns, 0.0),
        "T7 - Zero intercept"
    );

    // T8 - Positive intercept
    const auto positive_intercept =
        regression.fit(generate_points(25, 5000000));

    check(
        near(
            positive_intercept.intercept_ns,
            5000000.0
        ),
        "T8 - Positive intercept"
    );

    // T9 - Negative intercept
    const auto negative_intercept =
        regression.fit(generate_points(-15, -5000000));

    check(
        near(
            negative_intercept.intercept_ns,
            -5000000.0
        ),
        "T9 - Negative intercept"
    );

    // T10 - Intercept independence
    check(
        near(
            positive_intercept.estimated_skew_ppm,
            25.0
        ),
        "T10 - Skew independent of constant offset"
    );

    // T11 - Perfect R-squared
    check(
        near(positive.r_squared, 1.0),
        "T11 - Perfect linear R-squared"
    );

    // T12 - Zero RMSE
    check(
        near(positive.rmse_ns, 0.0),
        "T12 - Perfect fit RMSE"
    );

    // T13 - Zero MAE
    check(
        near(positive.mae_ns, 0.0),
        "T13 - Perfect fit MAE"
    );

    // T14 - Sample count
    check(
        positive.sample_count == 600,
        "T14 - Sample count"
    );

    // T15 - Measurement duration
    check(
        near(positive.duration_seconds, 59.9),
        "T15 - Measurement duration"
    );

    // T16 - Two-point regression
    const auto two_points = regression.fit({
        {0, 0},
        {1000000000ULL, -25000}
    });

    check(
        near(two_points.estimated_skew_ppm, 25.0) &&
        two_points.sample_count == 2,
        "T16 - Two-point regression"
    );

    // T17 - Constant nonzero offset
    const auto constant = regression.fit({
        {0, 5000},
        {1000000000ULL, 5000},
        {2000000000ULL, 5000}
    });

    check(
        near(constant.estimated_skew_ppm, 0.0) &&
        near(constant.intercept_ns, 5000.0) &&
        near(constant.r_squared, 1.0),
        "T17 - Constant offset"
    );

    // T18 - Empty input
    check(
        rejects([&]() {
            regression.fit({});
        }),
        "T18 - Empty input rejection"
    );

    // T19 - Single point
    check(
        rejects([&]() {
            regression.fit({{0, 0}});
        }),
        "T19 - Single point rejection"
    );

    // T20 - Identical timestamps
    check(
        rejects([&]() {
            regression.fit({
                {1000, 10},
                {1000, 20},
                {1000, 30}
            });
        }),
        "T20 - Identical timestamp rejection"
    );

    // T21 - Unsorted input
    const auto unsorted = regression.fit({
        {2000000000ULL, -50000},
        {0, 0},
        {1000000000ULL, -25000}
    });

    check(
        near(unsorted.estimated_skew_ppm, 25.0),
        "T21 - Unsorted input"
    );

    // T22 - Non-finite slope
    check(
        rejects([]() {
            OLSRegression::slope_to_skew_ppm(
                std::numeric_limits<double>::quiet_NaN()
            );
        }),
        "T22 - NaN slope rejection"
    );

    // T23 - Infinite slope
    check(
        rejects([]() {
            OLSRegression::slope_to_skew_ppm(
                std::numeric_limits<double>::infinity()
            );
        }),
        "T23 - Infinite slope rejection"
    );

    // T24 - Known noisy regression
    const auto noisy = regression.fit({
        {0, 100},
        {1000000000ULL, -100},
        {2000000000ULL, 100}
    });

    check(
        near(noisy.slope, 0.0) &&
        near(noisy.intercept_ns, 100.0 / 3.0) &&
        near(noisy.r_squared, 0.0),
        "T24 - Known noisy regression"
    );

    // T25 - Known RMSE
    check(
        near(
            noisy.rmse_ns,
            std::sqrt(80000.0 / 9.0)
        ),
        "T25 - Known RMSE"
    );

    // T26 - Known MAE
    check(
        near(noisy.mae_ns, 800.0 / 9.0),
        "T26 - Known MAE"
    );

    // T27 - Large timestamps
    const auto large = regression.fit({
        {1000000000000000ULL, 0},
        {1000001000000000ULL, -25000},
        {1000002000000000ULL, -50000}
    });

    check(
        near(large.estimated_skew_ppm, 25.0),
        "T27 - Large timestamp precision"
    );

    // T28 - Six filtered measurements
    std::vector<RegressionPoint> filtered;

    for (std::uint64_t i = 0; i < 6; ++i) {
        filtered.push_back({
            i * 10000000000ULL,
            -static_cast<std::int64_t>(i) * 250000
        });
    }

    const auto filtered_result =
        regression.fit(filtered);

    check(
        filtered_result.sample_count == 6 &&
        near(
            filtered_result.estimated_skew_ppm,
            25.0
        ),
        "T28 - Six-point filtered regression"
    );

    // T29 - Twenty-minute synthetic duration
    const auto long_duration = regression.fit({
        {0, 0},
        {600000000000ULL, -15000000},
        {1200000000000ULL, -30000000}
    });

    check(
        near(long_duration.estimated_skew_ppm, 25.0) &&
        near(long_duration.duration_seconds, 1200.0),
        "T29 - Twenty-minute synthetic regression"
    );

    // T30 - Four-device estimation
    bool all_devices_correct = true;

    for (int skew : {25, -15, 50, -40}) {
        const auto result =
            regression.fit(generate_points(skew));

        if (!near(result.estimated_skew_ppm, skew)) {
            all_devices_correct = false;
        }
    }

    check(
        all_devices_correct,
        "T30 - Four-device estimation"
    );

    std::cout << "\nTest Summary\n"
              << "============\n"
              << "Total tests: " << passed + failed << '\n'
              << "Passed: " << passed << '\n'
              << "Failed: " << failed << '\n'
              << "Overall result: "
              << (failed == 0 ? "PASS" : "FAIL")
              << '\n';

    return failed == 0 ? 0 : 1;
}
