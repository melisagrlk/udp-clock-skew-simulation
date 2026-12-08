#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <filesystem>
#include <limits>

#include "csv_logger.hpp"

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

std::vector<std::string> read_lines(
    const std::string& path
) {
    std::ifstream file(path);

    if (!file.is_open()) {
        throw std::runtime_error(
            "Could not read test CSV file."
        );
    }

    std::vector<std::string> lines;
    std::string line;

    while (std::getline(file, line)) {
        lines.push_back(line);
    }

    if (file.bad()) {
        throw std::runtime_error(
            "Failed to read test CSV file."
        );
    }

    return lines;
}

int main() {
    const std::string path =
        "build/test_csv_logger_output.csv";

    const std::string header =
        "packet_index,device_id,sequence_number,"
        "sender_timestamp_ns,receiver_timestamp_ns,"
        "time_difference_ns,packet_size_bytes,"
        "sequence_status";

    try {
        clockskew::CsvLogger logger(path);

        // T1: File creation
        check(
            logger.is_open() &&
            std::filesystem::exists(path),
            "T1 - File creation and opening"
        );

        // T2: Initial record count
        check(
            logger.get_record_count() == 0,
            "T2 - Initial record count"
        );

        // T3: Positive time difference
        clockskew::MeasurementRecord record1{
            1, 1, 1,
            1000000000ULL,
            1000200000ULL,
            200000,
            20,
            "IN_ORDER"
        };

        logger.log(record1);
        logger.flush();

        auto lines = read_lines(path);

        check(
            logger.get_record_count() == 1 &&
            lines.size() == 2 &&
            lines[1] ==
                "1,1,1,1000000000,1000200000,"
                "200000,20,IN_ORDER",
            "T3 - Positive time difference"
        );

        // T4: Negative time difference
        clockskew::MeasurementRecord record2{
            2, 2, 1,
            1000200000ULL,
            1000000000ULL,
            -200000,
            20,
            "IN_ORDER"
        };

        logger.log(record2);
        logger.flush();

        lines = read_lines(path);

        check(
            logger.get_record_count() == 2 &&
            lines.size() == 3 &&
            lines[2] ==
                "2,2,1,1000200000,1000000000,"
                "-200000,20,IN_ORDER",
            "T4 - Negative time difference"
        );

        // T5: Large timestamp values
        const std::uint64_t large_timestamp =
            static_cast<std::uint64_t>(
                std::numeric_limits<std::int64_t>::max()
            );

        clockskew::MeasurementRecord record3{
            3, 3, 1,
            large_timestamp - 100,
            large_timestamp,
            100,
            20,
            "IN_ORDER"
        };

        logger.log(record3);
        logger.flush();

        lines = read_lines(path);

        check(
            logger.get_record_count() == 3 &&
            lines.size() == 4 &&
            lines[3] ==
                "3,3,1,9223372036854775707,"
                "9223372036854775807,"
                "100,20,IN_ORDER",
            "T5 - Large timestamp preservation"
        );

        // T6: Sequence status values
        clockskew::MeasurementRecord record4{
            4, 1, 1,
            1000000000ULL,
            1000300000ULL,
            300000,
            20,
            "DUPLICATE"
        };

        clockskew::MeasurementRecord record5{
            5, 1, 4,
            1300000000ULL,
            1300200000ULL,
            200000,
            20,
            "SEQUENCE_GAP"
        };

        clockskew::MeasurementRecord record6{
            6, 1, 2,
            1100000000ULL,
            1400000000ULL,
            300000000,
            20,
            "OUT_OF_ORDER"
        };

        logger.log(record4);
        logger.log(record5);
        logger.log(record6);
        logger.flush();

        lines = read_lines(path);

        check(
            logger.get_record_count() == 6 &&
            lines.size() == 7 &&
            lines[1].find(",IN_ORDER") !=
                std::string::npos &&
            lines[4].find(",DUPLICATE") !=
                std::string::npos &&
            lines[5].find(",SEQUENCE_GAP") !=
                std::string::npos &&
            lines[6].find(",OUT_OF_ORDER") !=
                std::string::npos,
            "T6 - All sequence status values"
        );

        // T7: Invalid sequence status
        bool invalid_status_rejected = false;

        try {
            auto invalid_record = record1;
            invalid_record.sequence_status = "UNKNOWN";

            logger.log(invalid_record);
        } catch (const std::invalid_argument&) {
            invalid_status_rejected = true;
        }

        logger.flush();
        lines = read_lines(path);

        check(
            invalid_status_rejected &&
            logger.get_record_count() == 6 &&
            lines.size() == 7,
            "T7 - Invalid sequence status rejection"
        );

        // T8: Complete CSV content
        const std::vector<std::string> expected{
            header,
            "1,1,1,1000000000,1000200000,"
            "200000,20,IN_ORDER",

            "2,2,1,1000200000,1000000000,"
            "-200000,20,IN_ORDER",

            "3,3,1,9223372036854775707,"
            "9223372036854775807,"
            "100,20,IN_ORDER",

            "4,1,1,1000000000,1000300000,"
            "300000,20,DUPLICATE",

            "5,1,4,1300000000,1300200000,"
            "200000,20,SEQUENCE_GAP",

            "6,1,2,1100000000,1400000000,"
            "300000000,20,OUT_OF_ORDER"
        };

        check(
            lines == expected,
            "T8 - Complete CSV content validation"
        );

        // T9: Close and repeated close
        logger.close();
        logger.close();

        check(
            !logger.is_open() &&
            logger.get_record_count() == 6,
            "T9 - File closing and repeated close"
        );

        // T10: Write to closed file
        bool closed_write_rejected = false;

        try {
            logger.log(record1);
        } catch (const std::runtime_error&) {
            closed_write_rejected = true;
        }

        check(
            closed_write_rejected &&
            logger.get_record_count() == 6 &&
            read_lines(path) == expected,
            "T10 - Closed file write rejection"
        );

        // T11: Truncate mode
        const std::string truncate_path =
            "build/test_csv_truncate.csv";

        {
            clockskew::CsvLogger first(truncate_path);
            first.log(record1);
            first.log(record2);
            first.close();
        }

        {
            clockskew::CsvLogger second(truncate_path);
            second.log(record1);
            second.close();
        }

        const auto truncated_lines =
            read_lines(truncate_path);

        check(
            truncated_lines.size() == 2 &&
            truncated_lines[0] == header &&
            truncated_lines[1] == expected[1],
            "T11 - Truncate mode"
        );

        // T12: Invalid file path
        bool invalid_path_rejected = false;

        try {
            clockskew::CsvLogger invalid_logger(
                path + "/invalid.csv"
            );
        } catch (const std::runtime_error&) {
            invalid_path_rejected = true;
        }

        check(
            invalid_path_rejected,
            "T12 - Invalid file path rejection"
        );

    } catch (const std::exception& error) {
        std::cerr << "Unexpected error: "
                  << error.what() << '\n';

        return 1;
    }

    std::cout << "\n============================\n";
    std::cout << "CSV Logger Test Summary\n";
    std::cout << "============================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "Total:  " << passed + failed << '\n';

    return failed == 0 ? 0 : 1;
}
