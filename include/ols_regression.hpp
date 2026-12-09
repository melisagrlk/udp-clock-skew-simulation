
#ifndef OLS_REGRESSION_HPP
#define OLS_REGRESSION_HPP

#include <cstdint>
#include <cstddef>
#include <vector>

namespace clockskew {

struct RegressionPoint {
    std::uint64_t elapsed_time_ns;
    std::int64_t offset_ns;
};

struct RegressionResult {
    std::size_t sample_count;

    double slope;
    double intercept_ns;

    double estimated_skew_ppm;

    double r_squared;
    double rmse_ns;
    double mae_ns;

    double duration_seconds;
};

class OLSRegression {
public:
    RegressionResult fit(
        const std::vector<RegressionPoint>& points
    ) const;

    static double slope_to_skew_ppm(
        double slope
    );
};

} // namespace clockskew

#endif
