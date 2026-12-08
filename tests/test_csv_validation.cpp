#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cstdint>
#include <limits>
#include <stdexcept>

std::vector<std::string> split_csv(
    const std::string& line)
{
    std::vector<std::string> fields;
    std::stringstream stream(line);
    std::string field;

    while (std::getline(stream, field, ','))
    {
        fields.push_back(field);
    }

    if (!line.empty() && line.back() == ',')
    {
        fields.emplace_back();
    }

    return fields;
}

std::uint64_t parse_unsigned(
    const std::string& value)
{
    if (value.empty() ||
        value.find_first_not_of("0123456789")
            != std::string::npos)
    {
        throw std::invalid_argument(
            "Invalid unsigned integer");
    }

    return std::stoull(value);
}

std::int64_t parse_signed(
    const std::string& value)
{
    const std::size_t start =
        !value.empty() && value[0] == '-' ? 1 : 0;

    if (value.size() <= start ||
        value.find_first_not_of(
            "0123456789", start) != std::string::npos)
    {
        throw std::invalid_argument(
            "Invalid signed integer");
    }

    return std::stoll(value);
}

bool valid_status(const std::string& status)
{
    return status == "IN_ORDER" ||
           status == "DUPLICATE" ||
           status == "OUT_OF_ORDER" ||
           status == "SEQUENCE_GAP";
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cerr
            << "Usage: ./build/test_csv_validation "
            << "<csv_file>\n";

        return 1;
    }

    std::ifstream file(argv[1]);

    if (!file.is_open())
    {
        std::cerr << "Could not open CSV file.\n";
        return 1;
    }

    const std::string expected_header =
        "packet_index,device_id,sequence_number,"
        "sender_timestamp_ns,receiver_timestamp_ns,"
        "time_difference_ns,packet_size_bytes,"
        "sequence_status";

    std::string line;

    if (!std::getline(file, line) ||
        line != expected_header)
    {
        std::cerr << "[FAIL] Invalid CSV header.\n";
        return 1;
    }

    std::cout << "[PASS] CSV header\n";

    std::uint64_t record_count = 0;
    std::uint64_t valid_records = 0;
    std::uint64_t invalid_records = 0;

    std::uint64_t previous_receiver_timestamp = 0;

    const auto max_timestamp =
        static_cast<std::uint64_t>(
            std::numeric_limits<std::int64_t>::max());

    while (std::getline(file, line))
    {
        ++record_count;

        try
        {
            const auto fields = split_csv(line);

            if (fields.size() != 8)
            {
                throw std::runtime_error(
                    "Expected 8 columns");
            }

            const auto packet_index =
                parse_unsigned(fields[0]);

            const auto device_id =
                parse_unsigned(fields[1]);

            const auto sequence_number =
                parse_unsigned(fields[2]);

            const auto sender_timestamp =
                parse_unsigned(fields[3]);

            const auto receiver_timestamp =
                parse_unsigned(fields[4]);

            const auto time_difference =
                parse_signed(fields[5]);

            const auto packet_size =
                parse_unsigned(fields[6]);

            const auto& status = fields[7];

            if (packet_index != record_count)
            {
                throw std::runtime_error(
                    "Invalid packet index");
            }

            if (device_id == 0 ||
                sequence_number == 0 ||
                device_id >
                    std::numeric_limits<std::uint32_t>::max() ||
                sequence_number >
                    std::numeric_limits<std::uint32_t>::max())
            {
                throw std::runtime_error(
                    "Invalid device ID or sequence");
            }

            if (sender_timestamp > max_timestamp ||
                receiver_timestamp > max_timestamp)
            {
                throw std::runtime_error(
                    "Timestamp out of range");
            }

            const std::int64_t calculated_difference =
                static_cast<std::int64_t>(
                    receiver_timestamp) -
                static_cast<std::int64_t>(
                    sender_timestamp);

            if (calculated_difference != time_difference)
            {
                throw std::runtime_error(
                    "Incorrect time difference");
            }

            if (packet_size != 20)
            {
                throw std::runtime_error(
                    "Incorrect packet size");
            }

            if (!valid_status(status))
            {
                throw std::runtime_error(
                    "Invalid sequence status");
            }

            if (receiver_timestamp <
                previous_receiver_timestamp)
            {
                throw std::runtime_error(
                    "Receiver timestamp decreased");
            }

            previous_receiver_timestamp =
                receiver_timestamp;

            ++valid_records;
        }
        catch (const std::exception& error)
        {
            ++invalid_records;

            std::cerr
                << "[FAIL] Record "
                << record_count
                << ": " << error.what() << '\n';
        }
    }

    if (file.bad())
    {
        std::cerr << "CSV read error.\n";
        return 1;
    }

    std::cout << "\nCSV Validation Summary\n";
    std::cout << "======================\n";

    std::cout << "Total records: "
              << record_count << '\n';

    std::cout << "Valid records: "
              << valid_records << '\n';

    std::cout << "Invalid records: "
              << invalid_records << '\n';

    if (invalid_records == 0 && record_count > 0)
    {
        std::cout
            << "[PASS] All CSV records are valid.\n";

        return 0;
    }

    std::cout << "[FAIL] CSV validation failed.\n";

    return 1;
}
