
#include "ols_regression.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace clockskew {

double OLSRegression::slope_to_skew_ppm(
    double slope
) {
    if (!std::isfinite(slope)) {
        throw std::invalid_argument(
            "Slope must be finite."
        );
    }

    return -slope * 1000000.0;
}

RegressionResult OLSRegression::fit(
    const std::vector<RegressionPoint>& points
) const {
    if (points.size() < 2) {
        throw std::invalid_argument(
            "At least two regression points are required."
        );
    }

    const std::size_t n = points.size();

    long double sum_x = 0.0L;
    long double sum_y = 0.0L;

    std::uint64_t min_time =
        std::numeric_limits<std::uint64_t>::max();

    std::uint64_t max_time = 0;

    // Calculate sums and timestamp range.
    for (const auto& point : points) {
        sum_x += static_cast<long double>(
            point.elapsed_time_ns
        );

        sum_y += static_cast<long double>(
            point.offset_ns
        );

        min_time = std::min(
            min_time,
            point.elapsed_time_ns
        );

        max_time = std::max(
            max_time,
            point.elapsed_time_ns
        );
    }

    if (min_time == max_time) {
        throw std::invalid_argument(
            "Regression requires distinct timestamps."
        );
    }

    // Calculate means.
    const long double mean_x =
        sum_x / static_cast<long double>(n);

    const long double mean_y =
        sum_y / static_cast<long double>(n);

    long double sxx = 0.0L;
    long double sxy = 0.0L;
    long double syy = 0.0L;

    // Calculate centered sums.
    for (const auto& point : points) {
        const long double x =
            static_cast<long double>(
                point.elapsed_time_ns
            );

        const long double y =
            static_cast<long double>(
                point.offset_ns
            );

        const long double dx = x - mean_x;
        const long double dy = y - mean_y;

        sxx += dx * dx;
        sxy += dx * dy;
        syy += dy * dy;
    }

    if (sxx <= 0.0L) {
        throw std::runtime_error(
            "Invalid regression denominator."
        );
    }

    // Calculate regression coefficients.
    const long double slope = sxy / sxx;

    const long double intercept =
        mean_y - slope * mean_x;

    long double squared_error = 0.0L;
    long double absolute_error = 0.0L;

    // Calculate residual errors.
    for (const auto& point : points) {
        const long double x =
            static_cast<long double>(
                point.elapsed_time_ns
            );

        const long double y =
            static_cast<long double>(
                point.offset_ns
            );

        const long double predicted =
            mean_y + slope * (x - mean_x);

        const long double residual =
            y - predicted;

        squared_error += residual * residual;
        absolute_error += std::abs(residual);
    }

    // Calculate coefficient of determination.
    long double r_squared = 0.0L;

    if (syy == 0.0L) {
        r_squared =
            squared_error == 0.0L ? 1.0L : 0.0L;
    } else {
        r_squared =
            1.0L - squared_error / syy;

        r_squared = std::clamp(
            r_squared,
            0.0L,
            1.0L
        );
    }

    // Calculate residual error metrics.
    const long double rmse = std::sqrt(
        squared_error /
        static_cast<long double>(n)
    );

    const long double mae =
        absolute_error /
        static_cast<long double>(n);

    const long double duration_seconds =
        static_cast<long double>(
            max_time - min_time
        ) / 1000000000.0L;

    RegressionResult result{};

    result.sample_count = n;

    result.slope =
        static_cast<double>(slope);

    result.intercept_ns =
        static_cast<double>(intercept);

    result.estimated_skew_ppm =
        slope_to_skew_ppm(result.slope);

    result.r_squared =
        static_cast<double>(r_squared);

    result.rmse_ns =
        static_cast<double>(rmse);

    result.mae_ns =
        static_cast<double>(mae);

    result.duration_seconds =
        static_cast<double>(duration_seconds);

    if (!std::isfinite(result.slope) ||
        !std::isfinite(result.intercept_ns) ||
        !std::isfinite(result.estimated_skew_ppm) ||
        !std::isfinite(result.r_squared) ||
        !std::isfinite(result.rmse_ns) ||
        !std::isfinite(result.mae_ns) ||
        !std::isfinite(result.duration_seconds)) {
        throw std::runtime_error(
            "Non-finite regression result."
        );
    }

    return result;
}

} // namespace clockskew
