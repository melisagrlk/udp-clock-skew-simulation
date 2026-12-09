
#include "ols_regression.hpp"

#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <vector>
#include <string>
#include <map>
#include <cmath>
#include <iomanip>
#include <stdexcept>
#include <locale>
#include <cstdint>

namespace fs = std::filesystem;
using namespace clockskew;

using DevicePoints =
    std::map<std::uint32_t, std::vector<RegressionPoint>>;

const std::vector<std::string> EXPERIMENTS = {
    "J0_disabled",
    "J1_constant_5ms",
    "J2_uniform_0_5ms",
    "J3_uniform_2ms",
    "J4_uniform_5ms",
    "J5_uniform_10ms",
    "J6_normal"
};

const std::map<std::uint32_t, double> GROUND_TRUTH = {
    {1, 25.0},
    {2, -15.0},
    {3, 50.0},
    {4, -40.0}
};

struct EstimationRecord {
    std::string experiment;
    std::uint32_t device_id;
    std::string method;

    double configured_skew_ppm;

    RegressionResult regression;

    double signed_error_ppm;
    double absolute_error_ppm;
    double relative_error_percent;
};

std::vector<std::string> split_csv(
    const std::string& line
) {
    std::stringstream stream(line);
    std::vector<std::string> fields;
    std::string field;

    while (std::getline(stream, field, ',')) {
        fields.push_back(field);
    }

    return fields;
}

std::uint64_t parse_unsigned(
    const std::string& value
) {
    if (value.empty() ||
        value.find_first_not_of("0123456789") !=
            std::string::npos) {
        throw std::runtime_error(
            "Invalid unsigned value: " + value
        );
    }

    return std::stoull(value);
}

std::int64_t parse_signed(
    const std::string& value
) {
    std::size_t position = 0;

    const auto result =
        std::stoll(value, &position);

    if (position != value.size()) {
        throw std::runtime_error(
            "Invalid signed value: " + value
        );
    }

    return result;
}

DevicePoints read_dataset(
    const fs::path& path,
    bool filtered
) {
    std::ifstream file(path);

    if (!file.is_open()) {
        throw std::runtime_error(
            "Cannot open dataset: " + path.string()
        );
    }

    const std::string expected_header =
        filtered
        ? "device_id,window_index,"
          "window_start_ns,window_end_ns,"
          "elapsed_time_ns,minimum_offset_ns,"
          "sequence_number,samples_in_window"
        : "device_id,sequence_number,"
          "elapsed_time_ns,relative_offset_ns";

    std::string line;

    if (!std::getline(file, line) ||
        line != expected_header) {
        throw std::runtime_error(
            "Invalid CSV header: " + path.string()
        );
    }

    DevicePoints devices;

    std::map<std::uint32_t, std::uint64_t>
        covered_samples;

    while (std::getline(file, line)) {
        const auto fields = split_csv(line);

        const std::size_t expected_fields =
            filtered ? 8 : 4;

        if (fields.size() != expected_fields) {
            throw std::runtime_error(
                "Invalid CSV field count."
            );
        }

        const auto raw_id =
            parse_unsigned(fields[0]);

        if (raw_id < 1 || raw_id > 4) {
            throw std::runtime_error(
                "Invalid device ID."
            );
        }

        const auto device_id =
            static_cast<std::uint32_t>(raw_id);

        const auto elapsed = parse_unsigned(
            fields[filtered ? 4 : 2]
        );

        const auto offset = parse_signed(
            fields[filtered ? 5 : 3]
        );

        auto& points = devices[device_id];

        if (!points.empty() &&
            elapsed <= points.back().elapsed_time_ns) {
            throw std::runtime_error(
                "Non-increasing elapsed timestamps."
            );
        }

        if (filtered) {
            const auto window_index =
                parse_unsigned(fields[1]);

            const auto window_start =
                parse_unsigned(fields[2]);

            const auto window_end =
                parse_unsigned(fields[3]);

            const auto sequence =
                parse_unsigned(fields[6]);

            const auto count =
                parse_unsigned(fields[7]);

            constexpr std::uint64_t WINDOW_NS =
                10000000000ULL;

            if (window_index >= 6 ||
                window_index != points.size() ||
                window_start != window_index * WINDOW_NS ||
                window_end != window_start + WINDOW_NS ||
                elapsed < window_start ||
                elapsed >= window_end ||
                sequence == 0 ||
                sequence > 600 ||
                count == 0 ||
                count > 600) {
                throw std::runtime_error(
                    "Invalid filtered measurement."
                );
            }

            covered_samples[device_id] += count;

        } else {
            const auto sequence =
                parse_unsigned(fields[1]);

            if (sequence != points.size() + 1) {
                throw std::runtime_error(
                    "Invalid normalized sequence."
                );
            }

            if (points.empty() &&
                (elapsed != 0 || offset != 0)) {
                throw std::runtime_error(
                    "Invalid normalization reference."
                );
            }
        }

        points.push_back({
            elapsed,
            offset
        });
    }

    if (file.bad()) {
        throw std::runtime_error(
            "Dataset read failure."
        );
    }

    if (devices.size() != 4) {
        throw std::runtime_error(
            "Expected four devices."
        );
    }

    const std::size_t expected_samples =
        filtered ? 6 : 600;

    for (const auto& entry : devices) {
        if (entry.second.size() != expected_samples) {
            throw std::runtime_error(
                "Unexpected device sample count."
            );
        }

        if (filtered &&
            covered_samples.at(entry.first) != 600) {
            throw std::runtime_error(
                "Filtered sample coverage mismatch."
            );
        }
    }

    return devices;
}

EstimationRecord estimate(
    const std::string& experiment,
    std::uint32_t device_id,
    const std::string& method,
    const std::vector<RegressionPoint>& points
) {
    OLSRegression regression;

    // Estimate skew using timestamp measurements only.
    const auto result = regression.fit(points);

    // Ground truth is used only for evaluation.
    const double configured =
        GROUND_TRUTH.at(device_id);

    const double signed_error =
        result.estimated_skew_ppm - configured;

    const double absolute_error =
        std::abs(signed_error);

    const double relative_error =
        100.0 * absolute_error /
        std::abs(configured);

    return {
        experiment,
        device_id,
        method,
        configured,
        result,
        signed_error,
        absolute_error,
        relative_error
    };
}

void write_results(
    const fs::path& path,
    const std::vector<EstimationRecord>& records
) {
    std::ofstream file(path);

    file.imbue(std::locale::classic());

    if (!file) {
        throw std::runtime_error(
            "Cannot create estimation CSV."
        );
    }

    file << "experiment_id,device_id,method,"
         << "configured_skew_ppm,estimated_skew_ppm,"
         << "signed_error_ppm,absolute_error_ppm,"
         << "relative_error_percent,sample_count,"
         << "duration_seconds,slope,intercept_ns,"
         << "r_squared,rmse_ns,mae_ns\n";

    file << std::fixed << std::setprecision(9);

    for (const auto& record : records) {
        const auto& r = record.regression;

        file << record.experiment << ','
             << record.device_id << ','
             << record.method << ','
             << record.configured_skew_ppm << ','
             << r.estimated_skew_ppm << ','
             << record.signed_error_ppm << ','
             << record.absolute_error_ppm << ','
             << record.relative_error_percent << ','
             << r.sample_count << ','
             << r.duration_seconds << ','
             << std::setprecision(15)
             << r.slope << ','
             << std::setprecision(9)
             << r.intercept_ns << ','
             << r.r_squared << ','
             << r.rmse_ns << ','
             << r.mae_ns << '\n';
    }

    file.close();

    if (file.fail()) {
        throw std::runtime_error(
            "Estimation CSV write failure."
        );
    }
}

void write_comparison(
    const fs::path& path,
    const std::vector<EstimationRecord>& records
) {
    std::ofstream file(path);

    file.imbue(std::locale::classic());

    if (!file) {
        throw std::runtime_error(
            "Cannot create comparison CSV."
        );
    }

    file << "experiment_id,device_id,"
         << "configured_skew_ppm,"
         << "raw_estimated_skew_ppm,"
         << "filtered_estimated_skew_ppm,"
         << "raw_absolute_error_ppm,"
         << "filtered_absolute_error_ppm,"
         << "error_reduction_ppm,"
         << "improvement_percent,"
         << "filter_effect\n";

    file << std::fixed << std::setprecision(9);

    for (std::size_t i = 0;
         i < records.size();
         i += 2) {

        const auto& raw = records.at(i);
        const auto& filtered = records.at(i + 1);

        if (raw.experiment != filtered.experiment ||
            raw.device_id != filtered.device_id ||
            raw.method != "RAW" ||
            filtered.method != "FILTERED") {
            throw std::runtime_error(
                "Invalid estimation pairing."
            );
        }

        const double reduction =
            raw.absolute_error_ppm -
            filtered.absolute_error_ppm;

        std::string effect = "UNCHANGED";

        if (reduction > 1e-9) {
            effect = "IMPROVED";
        } else if (reduction < -1e-9) {
            effect = "WORSENED";
        }

        file << raw.experiment << ','
             << raw.device_id << ','
             << raw.configured_skew_ppm << ','
             << raw.regression.estimated_skew_ppm << ','
             << filtered.regression.estimated_skew_ppm << ','
             << raw.absolute_error_ppm << ','
             << filtered.absolute_error_ppm << ','
             << reduction << ',';

        if (raw.absolute_error_ppm > 1e-12) {
            file << 100.0 * reduction /
                raw.absolute_error_ppm;
        } else {
            file << "NA";
        }

        file << ',' << effect << '\n';
    }

    file.close();

    if (file.fail()) {
        throw std::runtime_error(
            "Comparison CSV write failure."
        );
    }
}

void write_summary(
    const fs::path& path,
    const std::vector<EstimationRecord>& records
) {
    std::ofstream file(path);

    file.imbue(std::locale::classic());

    if (!file) {
        throw std::runtime_error(
            "Cannot create summary CSV."
        );
    }

    file << "experiment_id,"
         << "raw_mae_ppm,filtered_mae_ppm,"
         << "raw_rmse_ppm,filtered_rmse_ppm,"
         << "mae_reduction_ppm,"
         << "improved_devices,"
         << "worsened_devices,"
         << "unchanged_devices\n";

    file << std::fixed << std::setprecision(9);

    for (const auto& experiment : EXPERIMENTS) {
        double raw_sum = 0.0;
        double filtered_sum = 0.0;

        double raw_squared = 0.0;
        double filtered_squared = 0.0;

        int improved = 0;
        int worsened = 0;
        int unchanged = 0;
        int count = 0;

        for (std::size_t i = 0;
             i < records.size();
             i += 2) {

            const auto& raw = records.at(i);
            const auto& filtered = records.at(i + 1);

            if (raw.experiment != experiment) {
                continue;
            }

            const double a =
                raw.absolute_error_ppm;

            const double b =
                filtered.absolute_error_ppm;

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

            ++count;
        }

        if (count != 4) {
            throw std::runtime_error(
                "Unexpected comparison count."
            );
        }

        const double raw_mae = raw_sum / count;

        const double filtered_mae =
            filtered_sum / count;

        const double raw_rmse =
            std::sqrt(raw_squared / count);

        const double filtered_rmse =
            std::sqrt(filtered_squared / count);

        file << experiment << ','
             << raw_mae << ','
             << filtered_mae << ','
             << raw_rmse << ','
             << filtered_rmse << ','
             << raw_mae - filtered_mae << ','
             << improved << ','
             << worsened << ','
             << unchanged << '\n';
    }

    file.close();

    if (file.fail()) {
        throw std::runtime_error(
            "Summary CSV write failure."
        );
    }
}

int main(int argc, char* argv[]) {
    try {
        if (argc != 3) {
            throw std::invalid_argument(
                "Usage: clock_skew_analysis "
                "<input_root> <output_root>"
            );
        }

        const fs::path input_root = argv[1];
        const fs::path output_root = argv[2];

        std::vector<EstimationRecord> records;

        std::cout << "Clock Skew Estimation Analysis\n"
                  << "==============================\n\n";

        std::cout << std::fixed
                  << std::setprecision(6);

        for (const auto& experiment : EXPERIMENTS) {
            const auto raw = read_dataset(
                input_root / experiment /
                "normalized.csv",
                false
            );

            const auto filtered = read_dataset(
                input_root / experiment /
                "filtered.csv",
                true
            );

            std::cout << experiment << '\n';

            for (const auto& entry : GROUND_TRUTH) {
                const auto device_id = entry.first;

                const auto raw_result = estimate(
                    experiment,
                    device_id,
                    "RAW",
                    raw.at(device_id)
                );

                const auto filtered_result = estimate(
                    experiment,
                    device_id,
                    "FILTERED",
                    filtered.at(device_id)
                );

                records.push_back(raw_result);
                records.push_back(filtered_result);

                std::cout
                    << "  Device " << device_id
                    << " | Configured: "
                    << entry.second
                    << " | Raw: "
                    << raw_result.regression.estimated_skew_ppm
                    << " | Filtered: "
                    << filtered_result.regression.estimated_skew_ppm
                    << " ppm\n";
            }

            std::cout << "[PASS] "
                      << experiment << "\n\n";
        }

        if (records.size() != 56) {
            throw std::runtime_error(
                "Unexpected estimation count."
            );
        }

        fs::create_directories(output_root);

        write_results(
            output_root / "skew_estimates.csv",
            records
        );

        write_comparison(
            output_root / "raw_vs_filtered.csv",
            records
        );

        write_summary(
            output_root / "estimation_summary.csv",
            records
        );

        std::cout << "Analysis Summary\n"
                  << "================\n"
                  << "Experiments: 7\n"
                  << "Devices per experiment: 4\n"
                  << "Raw estimations: 28\n"
                  << "Filtered estimations: 28\n"
                  << "Total estimations: "
                  << records.size() << '\n'
                  << "Output CSV files: 3\n"
                  << "Overall result: PASS\n";

        return 0;

    } catch (const std::exception& error) {
        std::cerr << "[FAIL] "
                  << error.what() << '\n';

        return 1;
    }
}
