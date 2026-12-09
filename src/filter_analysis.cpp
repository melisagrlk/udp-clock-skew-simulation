
#include "minimum_offset_filter.hpp"

#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <vector>
#include <string>
#include <map>
#include <limits>
#include <stdexcept>
#include <iomanip>
#include <locale>

namespace fs = std::filesystem;
using namespace clockskew;

const std::string CSV_HEADER =
    "packet_index,device_id,sequence_number,"
    "sender_timestamp_ns,receiver_timestamp_ns,"
    "time_difference_ns,packet_size_bytes,sequence_status";

std::vector<std::string> split_csv(
    const std::string& line
) {
    std::vector<std::string> fields;
    std::stringstream stream(line);
    std::string field;

    while (std::getline(stream, field, ',')) {
        fields.push_back(field);
    }

    return fields;
}

std::uint64_t parse_unsigned(const std::string& value) {
    if (value.empty() ||
        value.find_first_not_of("0123456789") !=
            std::string::npos) {
        throw std::runtime_error(
            "Invalid unsigned value: " + value
        );
    }

    return std::stoull(value);
}

std::int64_t parse_signed(const std::string& value) {
    std::size_t position = 0;
    const auto result = std::stoll(value, &position);

    if (position != value.size()) {
        throw std::runtime_error(
            "Invalid signed value: " + value
        );
    }

    return result;
}

std::vector<RawMeasurement> read_measurements(
    const fs::path& path
) {
    std::ifstream file(path);

    if (!file.is_open()) {
        throw std::runtime_error(
            "Cannot open input: " + path.string()
        );
    }

    std::string line;

    if (!std::getline(file, line) || line != CSV_HEADER) {
        throw std::runtime_error(
            "Invalid CSV header: " + path.string()
        );
    }

    std::vector<RawMeasurement> records;

    std::map<std::uint32_t, std::uint32_t>
        previous_sequences;

    std::uint64_t expected_index = 1;
    std::uint64_t previous_receiver = 0;

    const auto max_u32 =
        std::numeric_limits<std::uint32_t>::max();

    const auto max_i64 = static_cast<std::uint64_t>(
        std::numeric_limits<std::int64_t>::max()
    );

    while (std::getline(file, line)) {
        const auto fields = split_csv(line);

        if (fields.size() != 8) {
            throw std::runtime_error(
                "Invalid CSV field count."
            );
        }

        const auto index = parse_unsigned(fields[0]);
        const auto device = parse_unsigned(fields[1]);
        const auto sequence = parse_unsigned(fields[2]);
        const auto sender = parse_unsigned(fields[3]);
        const auto receiver = parse_unsigned(fields[4]);
        const auto difference = parse_signed(fields[5]);
        const auto packet_size = parse_unsigned(fields[6]);

        if (index != expected_index ||
            device == 0 || device > max_u32 ||
            sequence == 0 || sequence > max_u32 ||
            sender > max_i64 || receiver > max_i64 ||
            packet_size != 20 ||
            fields[7] != "IN_ORDER") {
            throw std::runtime_error(
                "Invalid measurement at packet " +
                std::to_string(index)
            );
        }

        if (receiver < previous_receiver) {
            throw std::runtime_error(
                "Non-monotonic receiver timestamp."
            );
        }

        const auto calculated_difference =
            static_cast<std::int64_t>(receiver) -
            static_cast<std::int64_t>(sender);

        if (difference != calculated_difference) {
            throw std::runtime_error(
                "Timestamp difference mismatch."
            );
        }

        const auto device_id =
            static_cast<std::uint32_t>(device);

        const auto sequence_number =
            static_cast<std::uint32_t>(sequence);

        if (sequence !=
            static_cast<std::uint64_t>(
                previous_sequences[device_id]
            ) + 1) {
            throw std::runtime_error(
                "Unexpected sequence number."
            );
        }

        previous_sequences[device_id] = sequence_number;

        records.push_back({
            device_id,
            sequence_number,
            sender,
            receiver
        });

        previous_receiver = receiver;
        ++expected_index;
    }

    if (file.bad() || records.empty()) {
        throw std::runtime_error(
            "Empty or unreadable dataset."
        );
    }

    return records;
}

void write_normalized(
    const fs::path& path,
    const std::vector<NormalizedMeasurement>& records
) {
    std::ofstream file(path);
    file.imbue(std::locale::classic());

    if (!file) {
        throw std::runtime_error(
            "Cannot create normalized CSV."
        );
    }

    file << "device_id,sequence_number,"
         << "elapsed_time_ns,relative_offset_ns\n";

    for (const auto& record : records) {
        file << record.device_id << ','
             << record.sequence_number << ','
             << record.elapsed_time_ns << ','
             << record.relative_offset_ns << '\n';
    }

    file.close();

    if (file.fail()) {
        throw std::runtime_error(
            "Normalized CSV write failure."
        );
    }
}

void write_filtered(
    const fs::path& path,
    const std::vector<FilteredMeasurement>& records
) {
    std::ofstream file(path);
    file.imbue(std::locale::classic());

    if (!file) {
        throw std::runtime_error(
            "Cannot create filtered CSV."
        );
    }

    file << "device_id,window_index,"
         << "window_start_ns,window_end_ns,"
         << "elapsed_time_ns,minimum_offset_ns,"
         << "sequence_number,samples_in_window\n";

    for (const auto& record : records) {
        file << record.device_id << ','
             << record.window_index << ','
             << record.window_start_ns << ','
             << record.window_end_ns << ','
             << record.elapsed_time_ns << ','
             << record.minimum_offset_ns << ','
             << record.sequence_number << ','
             << record.samples_in_window << '\n';
    }

    file.close();

    if (file.fail()) {
        throw std::runtime_error(
            "Filtered CSV write failure."
        );
    }
}

int main(int argc, char* argv[]) {
    try {
        if (argc != 4 && argc != 5) {
            throw std::invalid_argument(
                "Usage: filter_analysis "
                "<input_root> <output_root> "
                "<summary_csv> [window_seconds]"
            );
        }

        const fs::path input_root = argv[1];
        const fs::path output_root = argv[2];
        const fs::path summary_path = argv[3];

        const std::uint64_t window_seconds =
            argc == 5 ? parse_unsigned(argv[4]) : 10;

        if (window_seconds == 0 ||
            window_seconds > 3600) {
            throw std::invalid_argument(
                "Window must be between 1 and 3600 seconds."
            );
        }

        const std::uint64_t window_ns =
            window_seconds * 1000000000ULL;

        MinimumOffsetFilter filter(window_ns);

        const std::vector<std::string> experiments = {
            "J0_disabled",
            "J1_constant_5ms",
            "J2_uniform_0_5ms",
            "J3_uniform_2ms",
            "J4_uniform_5ms",
            "J5_uniform_10ms",
            "J6_normal"
        };

        struct ExperimentData {
            std::string name;
            std::vector<NormalizedMeasurement> normalized;
            std::vector<FilteredMeasurement> filtered;
        };

        std::vector<ExperimentData> datasets;

        std::uint64_t total_raw = 0;
        std::uint64_t total_filtered = 0;

        // Read and validate all experiments first.
        for (const auto& experiment : experiments) {
            const auto raw = read_measurements(
                input_root / experiment / "receiver.csv"
            );

            std::map<std::uint32_t, std::uint64_t> counts;

            for (const auto& record : raw) {
                ++counts[record.device_id];
            }

            if (raw.size() != 2400 ||
                counts.size() != 4) {
                throw std::runtime_error(
                    "Unexpected dataset size: " + experiment
                );
            }

            for (std::uint32_t id = 1; id <= 4; ++id) {
                if (counts[id] != 600) {
                    throw std::runtime_error(
                        "Unexpected device packet count."
                    );
                }
            }

            auto normalized = filter.normalize(raw);
            auto filtered = filter.filter(normalized);

            std::uint64_t covered_samples = 0;

            for (const auto& record : filtered) {
                covered_samples += record.samples_in_window;
            }

            if (normalized.size() != raw.size() ||
                covered_samples != raw.size()) {
                throw std::runtime_error(
                    "Filtering sample count mismatch."
                );
            }

            datasets.push_back({
                experiment,
                std::move(normalized),
                std::move(filtered)
            });
        }

        // Write results after input validation.
        fs::create_directories(output_root);

        if (!summary_path.parent_path().empty()) {
            fs::create_directories(
                summary_path.parent_path()
            );
        }

        std::ofstream summary(summary_path);
        summary.imbue(std::locale::classic());

        if (!summary) {
            throw std::runtime_error(
                "Cannot create summary CSV."
            );
        }

        summary << "experiment_id,device_id,"
                << "window_seconds,raw_samples,"
                << "filtered_samples,reduction_percent\n";

        summary << std::fixed << std::setprecision(6);

        std::cout << "Minimum Offset Filter Analysis\n"
                  << "==============================\n\n"
                  << "Window size: "
                  << window_seconds << " seconds\n\n";

        for (const auto& dataset : datasets) {
            const auto directory =
                output_root / dataset.name;

            fs::create_directories(directory);

            write_normalized(
                directory / "normalized.csv",
                dataset.normalized
            );

            write_filtered(
                directory / "filtered.csv",
                dataset.filtered
            );

            std::map<std::uint32_t, std::uint64_t>
                raw_counts;

            std::map<std::uint32_t, std::uint64_t>
                filtered_counts;

            for (const auto& record : dataset.normalized) {
                ++raw_counts[record.device_id];
            }

            for (const auto& record : dataset.filtered) {
                ++filtered_counts[record.device_id];
            }

            for (const auto& entry : raw_counts) {
                const auto id = entry.first;
                const auto raw_count = entry.second;
                const auto filtered_count =
                    filtered_counts[id];

                const double reduction =
                    100.0 * (
                        1.0 -
                        static_cast<double>(filtered_count) /
                        static_cast<double>(raw_count)
                    );

                summary << dataset.name << ','
                        << id << ','
                        << window_seconds << ','
                        << raw_count << ','
                        << filtered_count << ','
                        << reduction << '\n';
            }

            total_raw += dataset.normalized.size();
            total_filtered += dataset.filtered.size();

            std::cout << "[PASS] " << dataset.name
                      << " | Raw: "
                      << dataset.normalized.size()
                      << " | Filtered: "
                      << dataset.filtered.size()
                      << '\n';
        }

        summary.close();

        if (summary.fail()) {
            throw std::runtime_error(
                "Summary CSV write failure."
            );
        }

        const double reduction =
            100.0 * (
                1.0 -
                static_cast<double>(total_filtered) /
                static_cast<double>(total_raw)
            );

        std::cout << "\nAnalysis Summary\n"
                  << "================\n"
                  << "Experiments: " << datasets.size()
                  << '\n'
                  << "Raw measurements: " << total_raw
                  << '\n'
                  << "Filtered measurements: "
                  << total_filtered << '\n'
                  << "Reduction: " << std::fixed
                  << std::setprecision(2)
                  << reduction << "%\n"
                  << "Overall result: PASS\n";

        return 0;

    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
