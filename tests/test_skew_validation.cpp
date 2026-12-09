
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <vector>
#include <string>
#include <map>
#include <set>
#include <tuple>
#include <cmath>
#include <stdexcept>
#include <algorithm>

namespace fs = std::filesystem;

using Row = std::vector<std::string>;
using Table = std::vector<Row>;

const std::vector<std::string> EXPERIMENTS = {
    "J0_disabled",
    "J1_constant_5ms",
    "J2_uniform_0_5ms",
    "J3_uniform_2ms",
    "J4_uniform_5ms",
    "J5_uniform_10ms",
    "J6_normal"
};

const std::map<int, double> GROUND_TRUTH = {
    {1, 25.0},
    {2, -15.0},
    {3, 50.0},
    {4, -40.0}
};

int passed = 0;

void require(
    bool condition,
    const std::string& message
) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void pass(const std::string& message) {
    ++passed;
    std::cout << "[PASS] " << message << '\n';
}

bool near(
    double a,
    double b,
    double tolerance = 1e-6
) {
    return std::isfinite(a) &&
           std::isfinite(b) &&
           std::abs(a - b) <= tolerance;
}

double number(const std::string& value) {
    std::size_t position = 0;

    const double result =
        std::stod(value, &position);

    require(
        position == value.size() &&
        std::isfinite(result),
        "Invalid numeric field."
    );

    return result;
}

int integer(const std::string& value) {
    std::size_t position = 0;

    const int result =
        std::stoi(value, &position);

    require(
        position == value.size(),
        "Invalid integer field."
    );

    return result;
}

Table read_csv(
    const fs::path& path,
    const std::string& header,
    std::size_t columns
) {
    std::ifstream file(path);

    require(
        file.is_open(),
        "Cannot open: " + path.string()
    );

    std::string line;

    require(
        static_cast<bool>(std::getline(file, line)) &&
        line == header,
        "Invalid header: " + path.string()
    );

    Table rows;

    while (std::getline(file, line)) {
        std::stringstream stream(line);
        Row fields;
        std::string field;

        while (std::getline(stream, field, ',')) {
            fields.push_back(field);
        }

        require(
            fields.size() == columns,
            "Invalid column count: " + path.string()
        );

        rows.push_back(fields);
    }

    require(!file.bad(), "CSV read failure.");

    return rows;
}

struct IndependentFit {
    double skew;
    double slope;
    double intercept;
    double r_squared;
    double rmse;
    double mae;
    double duration;
    std::size_t count;
};

IndependentFit independent_fit(
    const fs::path& path,
    int device_id,
    bool filtered
) {
    const auto rows = read_csv(
        path,
        filtered
        ? "device_id,window_index,window_start_ns,"
          "window_end_ns,elapsed_time_ns,"
          "minimum_offset_ns,sequence_number,"
          "samples_in_window"
        : "device_id,sequence_number,"
          "elapsed_time_ns,relative_offset_ns",
        filtered ? 8 : 4
    );

    std::vector<long double> x;
    std::vector<long double> y;

    for (const auto& row : rows) {
        if (integer(row[0]) != device_id) {
            continue;
        }

        x.push_back(
            std::stold(row[filtered ? 4 : 2])
        );

        y.push_back(
            std::stold(row[filtered ? 5 : 3])
        );
    }

    require(
        x.size() == (filtered ? 6U : 600U),
        "Unexpected independent sample count."
    );

    const long double n = x.size();

    long double sx = 0;
    long double sy = 0;
    long double sxx = 0;
    long double sxy = 0;

    // Independent normal-equation calculation.
    for (std::size_t i = 0; i < x.size(); ++i) {
        sx += x[i];
        sy += y[i];
        sxx += x[i] * x[i];
        sxy += x[i] * y[i];
    }

    const long double denominator =
        n * sxx - sx * sx;

    require(
        denominator > 0,
        "Invalid independent denominator."
    );

    const long double slope =
        (n * sxy - sx * sy) / denominator;

    const long double intercept =
        (sy - slope * sx) / n;

    const long double mean_y = sy / n;

    long double sse = 0;
    long double sst = 0;
    long double sae = 0;

    for (std::size_t i = 0; i < x.size(); ++i) {
        const long double residual =
            y[i] - (intercept + slope * x[i]);

        const long double deviation =
            y[i] - mean_y;

        sse += residual * residual;
        sst += deviation * deviation;
        sae += std::abs(residual);
    }

    const long double r_squared =
        sst == 0
        ? (sse == 0 ? 1.0L : 0.0L)
        : 1.0L - sse / sst;

    const auto range =
        std::minmax_element(x.begin(), x.end());

    return {
        static_cast<double>(-slope * 1000000.0L),
        static_cast<double>(slope),
        static_cast<double>(intercept),
        static_cast<double>(r_squared),
        static_cast<double>(std::sqrt(sse / n)),
        static_cast<double>(sae / n),
        static_cast<double>(
            (*range.second - *range.first) / 1e9L
        ),
        x.size()
    };
}

int main(int argc, char* argv[]) {
    try {
        require(
            argc == 3,
            "Usage: test_skew_validation "
            "<data_root> <results_root>"
        );

        const fs::path data = argv[1];
        const fs::path results = argv[2];

        std::cout << "Clock Skew Result Validation\n"
                  << "============================\n\n";

        const auto estimates = read_csv(
            results / "skew_estimates.csv",
            "experiment_id,device_id,method,"
            "configured_skew_ppm,estimated_skew_ppm,"
            "signed_error_ppm,absolute_error_ppm,"
            "relative_error_percent,sample_count,"
            "duration_seconds,slope,intercept_ns,"
            "r_squared,rmse_ns,mae_ns",
            15
        );

        const auto comparisons = read_csv(
            results / "raw_vs_filtered.csv",
            "experiment_id,device_id,"
            "configured_skew_ppm,"
            "raw_estimated_skew_ppm,"
            "filtered_estimated_skew_ppm,"
            "raw_absolute_error_ppm,"
            "filtered_absolute_error_ppm,"
            "error_reduction_ppm,"
            "improvement_percent,filter_effect",
            10
        );

        const auto summaries = read_csv(
            results / "estimation_summary.csv",
            "experiment_id,raw_mae_ppm,"
            "filtered_mae_ppm,raw_rmse_ppm,"
            "filtered_rmse_ppm,mae_reduction_ppm,"
            "improved_devices,worsened_devices,"
            "unchanged_devices",
            9
        );

        require(
            estimates.size() == 56 &&
            comparisons.size() == 28 &&
            summaries.size() == 7,
            "Incorrect result row counts."
        );

        pass("CSV headers and row counts");

        using Key =
            std::tuple<std::string, int, std::string>;

        std::map<Key, Row> indexed;

        for (const auto& row : estimates) {
            const auto& experiment = row[0];
            const int id = integer(row[1]);
            const auto& method = row[2];

            require(
                std::find(
                    EXPERIMENTS.begin(),
                    EXPERIMENTS.end(),
                    experiment
                ) != EXPERIMENTS.end(),
                "Unknown experiment."
            );

            require(
                GROUND_TRUTH.count(id) == 1,
                "Unknown device."
            );

            require(
                method == "RAW" ||
                method == "FILTERED",
                "Unknown method."
            );

            require(
                indexed.emplace(
                    Key{experiment, id, method},
                    row
                ).second,
                "Duplicate estimation."
            );

            const bool filtered =
                method == "FILTERED";

            const auto fit = independent_fit(
                data / experiment /
                (filtered
                    ? "filtered.csv"
                    : "normalized.csv"),
                id,
                filtered
            );

            const double configured =
                GROUND_TRUTH.at(id);

            const double estimated = number(row[4]);

            const double error =
                estimated - configured;

            require(
                near(number(row[3]), configured) &&
                near(estimated, fit.skew) &&
                near(number(row[5]), error) &&
                near(number(row[6]), std::abs(error)) &&
                near(
                    number(row[7]),
                    100.0 * std::abs(error) /
                    std::abs(configured)
                ),
                "Skew or error mismatch."
            );

            require(
                integer(row[8]) ==
                    static_cast<int>(fit.count) &&
                near(number(row[9]), fit.duration) &&
                near(number(row[10]), fit.slope, 1e-12) &&
                near(number(row[11]), fit.intercept, 1e-3) &&
                near(number(row[12]), fit.r_squared) &&
                near(number(row[13]), fit.rmse, 1e-3) &&
                near(number(row[14]), fit.mae, 1e-3),
                "Regression metric mismatch."
            );
        }

        pass("56 independent regression calculations");
        pass("56 signed, absolute and relative errors");
        pass("56 regression metric records");

        std::set<std::pair<std::string, int>> pairs;

        for (const auto& row : comparisons) {
            const auto& experiment = row[0];
            const int id = integer(row[1]);

            require(
                pairs.emplace(experiment, id).second,
                "Duplicate comparison."
            );

            const auto& raw =
                indexed.at({experiment, id, "RAW"});

            const auto& filtered =
                indexed.at({experiment, id, "FILTERED"});

            const double a = number(raw[6]);
            const double b = number(filtered[6]);
            const double reduction = a - b;

            require(
                near(number(row[2]), number(raw[3])) &&
                near(number(row[3]), number(raw[4])) &&
                near(number(row[4]), number(filtered[4])) &&
                near(number(row[5]), a) &&
                near(number(row[6]), b) &&
                near(number(row[7]), reduction),
                "Comparison mismatch."
            );

            if (a > 1e-9) {
                require(
                    near(
                        number(row[8]),
                        100.0 * reduction / a,
                        1e-3
                    ),
                    "Improvement percentage mismatch."
                );
            }

            const std::string effect =
                reduction > 1e-9 ? "IMPROVED" :
                reduction < -1e-9 ? "WORSENED" :
                "UNCHANGED";

            require(
                row[9] == effect,
                "Filter effect mismatch."
            );
        }

        pass("28 raw versus filtered comparisons");

        double total_raw = 0;
        double total_filtered = 0;

        int total_improved = 0;
        int total_worsened = 0;
        int total_unchanged = 0;

        std::set<std::string> summary_ids;

        for (const auto& row : summaries) {
            const auto& experiment = row[0];

            require(
                summary_ids.insert(experiment).second,
                "Duplicate summary."
            );

            double raw_sum = 0;
            double filtered_sum = 0;
            double raw_squared = 0;
            double filtered_squared = 0;

            int improved = 0;
            int worsened = 0;
            int unchanged = 0;

            for (const auto& device : GROUND_TRUTH) {
                const int id = device.first;

                const double a = number(
                    indexed.at(
                        {experiment, id, "RAW"}
                    )[6]
                );

                const double b = number(
                    indexed.at(
                        {experiment, id, "FILTERED"}
                    )[6]
                );

                raw_sum += a;
                filtered_sum += b;

                raw_squared += a * a;
                filtered_squared += b * b;

                if (a - b > 1e-9) {
                    ++improved;
                } else if (a - b < -1e-9) {
                    ++worsened;
                } else {
                    ++unchanged;
                }
            }

            require(
                near(number(row[1]), raw_sum / 4) &&
                near(number(row[2]), filtered_sum / 4) &&
                near(
                    number(row[3]),
                    std::sqrt(raw_squared / 4)
                ) &&
                near(
                    number(row[4]),
                    std::sqrt(filtered_squared / 4)
                ) &&
                near(
                    number(row[5]),
                    (raw_sum - filtered_sum) / 4
                ) &&
                integer(row[6]) == improved &&
                integer(row[7]) == worsened &&
                integer(row[8]) == unchanged,
                "Experiment summary mismatch."
            );

            total_raw += raw_sum;
            total_filtered += filtered_sum;

            total_improved += improved;
            total_worsened += worsened;
            total_unchanged += unchanged;

            pass("Experiment summary: " + experiment);
        }

        std::cout << "\nValidation Summary\n"
                  << "==================\n"
                  << "Passed checks: " << passed << '\n'
                  << "Verified estimations: 56\n"
                  << "Verified comparisons: 28\n"
                  << "Verified summaries: 7\n"
                  << "Overall raw MAE: "
                  << total_raw / 28 << " ppm\n"
                  << "Overall filtered MAE: "
                  << total_filtered / 28 << " ppm\n"
                  << "Improved: " << total_improved << '\n'
                  << "Worsened: " << total_worsened << '\n'
                  << "Unchanged: " << total_unchanged << '\n'
                  << "Overall result: PASS\n";

        return 0;

    } catch (const std::exception& error) {
        std::cerr << "[FAIL] "
                  << error.what() << '\n';

        return 1;
    }
}
