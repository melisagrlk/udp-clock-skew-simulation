#include <iostream>
#include <array>
#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <map>
#include <set>
#include <stdexcept>
#include <cerrno>
#include <memory>

#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <unistd.h>

#include "serialization.hpp"
#include "timestamp.hpp"
#include "csv_logger.hpp"

struct ReceiverConfig
{
    std::uint32_t expected_packets = 10;
    std::uint32_t timeout_seconds = 10;
    std::string csv_path;
};

struct DeviceSequenceStats
{
    std::set<std::uint32_t> seen_sequences;

    std::uint32_t highest_sequence = 0;

    std::uint64_t total_packets = 0;
    std::uint64_t duplicate_packets = 0;
    std::uint64_t out_of_order_packets = 0;
    std::uint64_t gap_events = 0;
};

std::uint32_t parse_positive_uint32(
    const std::string& value,
    std::uint32_t maximum,
    const std::string& name)
{
    if (value.empty() ||
        value.find_first_not_of("0123456789")
            != std::string::npos)
    {
        throw std::invalid_argument(
            "Invalid " + name);
    }

    const unsigned long long parsed =
        std::stoull(value);

    if (parsed == 0 || parsed > maximum)
    {
        throw std::invalid_argument(
            name + " is out of range.");
    }

    return static_cast<std::uint32_t>(parsed);
}

ReceiverConfig parse_arguments(
    int argc, char* argv[])
{
    ReceiverConfig config;

    if (argc == 1)
    {
        return config;
    }

    if (argc != 3 && argc != 4)
    {
        throw std::invalid_argument(
            "Usage: ./build/udp_receiver "
            "[expected_packets timeout_seconds [csv_path]]");
    }

    config.expected_packets =
        parse_positive_uint32(
            argv[1], 1000000,
            "Expected packet count");

    config.timeout_seconds =
        parse_positive_uint32(
            argv[2], 3600,
            "Receive timeout");

    if (argc == 4)
    {
        config.csv_path = argv[3];
        if (config.csv_path.empty())
        {
            throw std::invalid_argument("CSV path cannot be empty.");
        }
    }

    return config;
}

std::string validate_sequence(
    DeviceSequenceStats& stats,
    std::uint32_t sequence)
{
    ++stats.total_packets;

    const auto result =
        stats.seen_sequences.insert(sequence);

    if (!result.second)
    {
        ++stats.duplicate_packets;

        return "DUPLICATE";
    }

    if (sequence < stats.highest_sequence)
    {
        ++stats.out_of_order_packets;

        return "OUT_OF_ORDER";
    }

    if (static_cast<std::uint64_t>(sequence) >
        static_cast<std::uint64_t>(
            stats.highest_sequence) + 1)
    {
        ++stats.gap_events;

        stats.highest_sequence = sequence;

        return "SEQUENCE_GAP";
    }

    stats.highest_sequence = sequence;

    return "IN_ORDER";
}

int main(int argc, char* argv[])
{
    int sockfd = -1;

    try
    {
        const ReceiverConfig config =
            parse_arguments(argc, argv);

        sockfd = socket(AF_INET, SOCK_DGRAM, 0);

        if (sockfd < 0)
        {
            throw std::runtime_error(
                "Socket creation failed.");
        }

        timeval timeout{};

        timeout.tv_sec = config.timeout_seconds;
        timeout.tv_usec = 0;

        if (setsockopt(
                sockfd,
                SOL_SOCKET,
                SO_RCVTIMEO,
                &timeout,
                sizeof(timeout)) < 0)
        {
            throw std::runtime_error(
                "Failed to configure receive timeout.");
        }

        sockaddr_in server_address{};

        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(9000);

        server_address.sin_addr.s_addr =
            htonl(INADDR_LOOPBACK);

        if (bind(
                sockfd,
                reinterpret_cast<const sockaddr*>(
                    &server_address),
                sizeof(server_address)) < 0)
        {
            throw std::runtime_error(
                "Socket bind failed.");
        }

        std::unique_ptr<clockskew::CsvLogger> logger;
        if (!config.csv_path.empty())
        {
            logger = std::make_unique<clockskew::CsvLogger>(config.csv_path);
        }

        std::cout << "Multi-Packet UDP Receiver\n";
        std::cout << "=========================\n";
        std::cout << "Listening on 127.0.0.1:9000\n";

        std::cout << "Expected unique packets: "
                  << config.expected_packets << '\n';

        std::cout << "Receive timeout: "
                  << config.timeout_seconds
                  << " seconds\n\n";

        std::cout << "CSV logging: "
                  << (logger ? config.csv_path : "Disabled")
                  << "\n\n";

        std::uint64_t valid_packets = 0;
        std::uint64_t invalid_packets = 0;
        std::uint64_t unique_packets = 0;

        bool timed_out = false;

        std::map<std::uint32_t, DeviceSequenceStats>
            device_statistics;

        std::array<std::uint8_t, 1024>
            receive_buffer{};

        const auto max_signed_timestamp =
            static_cast<std::uint64_t>(
                std::numeric_limits<
                    std::int64_t>::max());

        while (unique_packets <
               config.expected_packets)
        {
            sockaddr_in sender_address{};

            socklen_t sender_length =
                sizeof(sender_address);

            const ssize_t received_bytes =
                recvfrom(
                    sockfd,
                    receive_buffer.data(),
                    receive_buffer.size(),
                    0,
                    reinterpret_cast<sockaddr*>(
                        &sender_address),
                    &sender_length);

            if (received_bytes < 0)
            {
                if (errno == EINTR)
                {
                    continue;
                }

                if (errno == EAGAIN ||
                    errno == EWOULDBLOCK)
                {
                    timed_out = true;

                    std::cout
                        << "\nReceive timeout reached.\n";

                    break;
                }

                throw std::runtime_error(
                    "Packet reception failed.");
            }

            const std::uint64_t receiver_timestamp =
                clockskew::get_timestamp_ns();

            if (static_cast<std::size_t>(
                    received_bytes) !=
                clockskew::PROBE_PACKET_SIZE)
            {
                ++invalid_packets;

                std::cerr
                    << "Invalid packet size: "
                    << received_bytes << " bytes\n";

                continue;
            }

            clockskew::ProbeBuffer buffer{};

            std::copy_n(
                receive_buffer.begin(),
                clockskew::PROBE_PACKET_SIZE,
                buffer.begin());

            const clockskew::ProbePacket packet =
                clockskew::deserialize(buffer);

            if (packet.device_id == 0 ||
                packet.sequence_number == 0)
            {
                ++invalid_packets;

                std::cerr
                    << "Invalid device ID or sequence number.\n";

                continue;
            }

            if (receiver_timestamp >
                    max_signed_timestamp ||
                packet.sender_timestamp >
                    max_signed_timestamp)
            {
                ++invalid_packets;

                std::cerr
                    << "Timestamp out of supported range.\n";

                continue;
            }

            const std::int64_t time_difference_ns =
                static_cast<std::int64_t>(
                    receiver_timestamp) -
                static_cast<std::int64_t>(
                    packet.sender_timestamp);

            ++valid_packets;

            DeviceSequenceStats& stats =
                device_statistics[packet.device_id];

            const std::string sequence_status =
                validate_sequence(
                    stats,
                    packet.sequence_number);

            if (sequence_status != "DUPLICATE")
            {
                ++unique_packets;
            }

            if (logger)
            {
                const clockskew::MeasurementRecord record{
                    valid_packets,
                    packet.device_id,
                    packet.sequence_number,
                    packet.sender_timestamp,
                    receiver_timestamp,
                    time_difference_ns,
                    static_cast<std::uint32_t>(received_bytes),
                    sequence_status
                };
                logger->log(record);
            }

            std::cout
                << "Packet: " << valid_packets
                << " | Device: " << packet.device_id
                << " | Seq: " << packet.sequence_number
                << " | Sender TS: "
                << packet.sender_timestamp
                << " | Receiver TS: "
                << receiver_timestamp
                << " | Difference: "
                << time_difference_ns
                << " ns | Bytes: "
                << received_bytes
                << " | Status: "
                << sequence_status << '\n';
        }

        if (logger)
        {
            logger->close();
        }

        std::uint64_t total_duplicates = 0;
        std::uint64_t total_out_of_order = 0;
        std::uint64_t total_gap_events = 0;
        std::uint64_t total_missing = 0;

        std::cout << "\nReceiver Summary\n";
        std::cout << "================\n";

        std::cout << "Expected unique packets: "
                  << config.expected_packets << '\n';

        std::cout << "Valid packets: "
                  << valid_packets << '\n';

        std::cout << "Unique packets: "
                  << unique_packets << '\n';

        std::cout << "Invalid packets: "
                  << invalid_packets << '\n';

        std::cout << "Unique device IDs: "
                  << device_statistics.size()
                  << '\n';

        std::cout << "\nPer-Device Statistics\n";
        std::cout << "=====================\n";

        for (const auto& entry :
             device_statistics)
        {
            const auto device_id = entry.first;

            const DeviceSequenceStats& stats =
                entry.second;

            const std::uint64_t missing_sequences =
                static_cast<std::uint64_t>(
                    stats.highest_sequence) -
                stats.seen_sequences.size();

            total_duplicates +=
                stats.duplicate_packets;

            total_out_of_order +=
                stats.out_of_order_packets;

            total_gap_events += stats.gap_events;

            total_missing += missing_sequences;

            std::cout
                << "\nDevice " << device_id << '\n';

            std::cout
                << "Total packets: "
                << stats.total_packets << '\n';

            std::cout
                << "Unique packets: "
                << stats.seen_sequences.size()
                << '\n';

            std::cout
                << "Highest sequence: "
                << stats.highest_sequence << '\n';

            std::cout
                << "Duplicate packets: "
                << stats.duplicate_packets << '\n';

            std::cout
                << "Out-of-order packets: "
                << stats.out_of_order_packets << '\n';

            std::cout
                << "Gap events: "
                << stats.gap_events << '\n';

            std::cout
                << "Missing sequences up to highest: "
                << missing_sequences << '\n';
        }

        std::cout << "\nGlobal Sequence Statistics\n";
        std::cout << "==========================\n";

        std::cout << "Total duplicate packets: "
                  << total_duplicates << '\n';

        std::cout << "Total out-of-order packets: "
                  << total_out_of_order << '\n';

        std::cout << "Total gap events: "
                  << total_gap_events << '\n';

        std::cout << "Total missing sequences: "
                  << total_missing << '\n';

        std::cout << "\nTermination reason: "
                  << (timed_out
                      ? "Receive timeout"
                      : "Expected unique packet count reached")
                  << '\n';

        if (logger)
        {
            std::cout << "\nCSV Logging Summary\n";
            std::cout << "===================\n";
            std::cout << "CSV path: " << config.csv_path << '\n';
            std::cout << "Records written: "
                      << logger->get_record_count() << '\n';
            std::cout << "CSV file closed successfully.\n";
        }

        close(sockfd);
        sockfd = -1;

        return timed_out ? 1 : 0;
    }
    catch (const std::exception& error)
    {
        if (sockfd >= 0)
        {
            close(sockfd);
        }

        std::cerr << "Error: "
                  << error.what() << '\n';

        return 1;
    }
}
