
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <filesystem>
#include <cstdint>
#include <stdexcept>
#include <tuple>

namespace fs = std::filesystem;

constexpr std::uint64_t WINDOW_NS = 10000000000ULL;

struct Window {
    std::int64_t minimum;
    std::uint64_t elapsed;
    std::uint64_t sequence;
    std::uint64_t count;
};

using Key = std::pair<std::uint64_t, std::uint64_t>;

std::vector<std::string> split(const std::string& line) {
    std::stringstream stream(line);
    std::vector<std::string> fields;
    std::string field;

    while (std::getline(stream, field, ',')) {
        fields.push_back(field);
    }

    return fields;
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void validate(const fs::path& directory) {
    std::ifstream normalized(directory / "normalized.csv");
    std::ifstream filtered(directory / "filtered.csv");

    require(
        normalized.is_open() && filtered.is_open(),
        "Cannot open CSV files."
    );

    std::string line;

    require(
        static_cast<bool>(std::getline(normalized, line)) &&
        line == "device_id,sequence_number,"
                "elapsed_time_ns,relative_offset_ns",
        "Invalid normalized header."
    );

    require(
        static_cast<bool>(std::getline(filtered, line)) &&
        line == "device_id,window_index,"
                "window_start_ns,window_end_ns,"
                "elapsed_time_ns,minimum_offset_ns,"
                "sequence_number,samples_in_window",
        "Invalid filtered header."
    );

    std::map<Key, Window> expected;
    std::map<std::uint64_t, std::uint64_t> device_counts;
    std::map<std::uint64_t, std::uint64_t> previous_elapsed;

    std::uint64_t raw_count = 0;

    while (std::getline(normalized, line)) {
        const auto f = split(line);

        require(f.size() == 4, "Invalid normalized row.");

        const auto device = std::stoull(f[0]);
        const auto sequence = std::stoull(f[1]);
        const auto elapsed = std::stoull(f[2]);
        const auto offset = std::stoll(f[3]);

        require(
            device >= 1 && device <= 4,
            "Invalid device ID."
        );

        require(
            sequence == ++device_counts[device],
            "Invalid sequence number."
        );

        if (sequence == 1) {
            require(
                elapsed == 0 && offset == 0,
                "Invalid normalization reference."
            );
        }

        require(
            elapsed >= previous_elapsed[device],
            "Non-monotonic elapsed time."
        );

        previous_elapsed[device] = elapsed;

        const Key key{device, elapsed / WINDOW_NS};

        auto it = expected.find(key);

        if (it == expected.end()) {
            expected.emplace(
                key,
                Window{offset, elapsed, sequence, 1}
            );
        } else {
            auto& window = it->second;
            ++window.count;

            if (std::make_tuple(offset, elapsed, sequence) <
                std::make_tuple(
                    window.minimum,
                    window.elapsed,
                    window.sequence
                )) {
                window.minimum = offset;
                window.elapsed = elapsed;
                window.sequence = sequence;
            }
        }

        ++raw_count;
    }

    require(raw_count == 2400, "Invalid raw count.");
    require(device_counts.size() == 4, "Invalid device count.");

    for (const auto& entry : device_counts) {
        require(entry.second == 600, "Invalid device samples.");
    }

    std::uint64_t filtered_count = 0;
    std::uint64_t covered_samples = 0;

    while (std::getline(filtered, line)) {
        const auto f = split(line);

        require(f.size() == 8, "Invalid filtered row.");

        const auto device = std::stoull(f[0]);
        const auto index = std::stoull(f[1]);
        const auto start = std::stoull(f[2]);
        const auto end = std::stoull(f[3]);
        const auto elapsed = std::stoull(f[4]);
        const auto minimum = std::stoll(f[5]);
        const auto sequence = std::stoull(f[6]);
        const auto count = std::stoull(f[7]);

        require(
            index < 6,
            "Unexpected window index."
        );

        require(
            start == index * WINDOW_NS &&
            end == start + WINDOW_NS &&
            elapsed >= start && elapsed < end,
            "Invalid window boundaries."
        );

        const Key key{device, index};
        const auto it = expected.find(key);

        require(
            it != expected.end(),
            "Unexpected or duplicate window."
        );

        const auto& window = it->second;

        require(
            minimum == window.minimum &&
            elapsed == window.elapsed &&
            sequence == window.sequence &&
            count == window.count,
            "Incorrect minimum or window metadata."
        );

        covered_samples += count;
        ++filtered_count;

        expected.erase(it);
    }

    require(!normalized.bad(), "Normalized read failure.");
    require(!filtered.bad(), "Filtered read failure.");
    require(expected.empty(), "Missing filtered windows.");
    require(filtered_count == 24, "Invalid filtered count.");
    require(covered_samples == raw_count, "Sample count mismatch.");

    std::cout << "[PASS] "
              << directory.filename().string()
              << " | Raw: " << raw_count
              << " | Verified minima: " << filtered_count
              << " | Covered samples: " << covered_samples
              << '\n';
}

int main(int argc, char* argv[]) {
    try {
        if (argc != 2) {
            throw std::invalid_argument(
                "Usage: test_filter_validation <data_root>"
            );
        }

        const fs::path root = argv[1];

        const std::vector<std::string> experiments = {
            "J0_disabled",
            "J1_constant_5ms",
            "J2_uniform_0_5ms",
            "J3_uniform_2ms",
            "J4_uniform_5ms",
            "J5_uniform_10ms",
            "J6_normal"
        };

        for (const auto& experiment : experiments) {
            validate(root / experiment);
        }

        std::cout << "\nValidation Summary\n"
                  << "==================\n"
                  << "Experiments passed: 7/7\n"
                  << "Raw measurements: 16800\n"
                  << "Verified minima: 168\n"
                  << "Overall result: PASS\n";

        return 0;

    } catch (const std::exception& error) {
        std::cerr << "[FAIL] " << error.what() << '\n';
        return 1;
    }
}
