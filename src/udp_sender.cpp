#include <iostream>
#include <iomanip>
#include <string>
#include <cstdint>
#include <chrono>
#include <thread>
#include <stdexcept>
#include <limits>
#include <cmath>

#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "serialization.hpp"
#include "virtual_clock.hpp"

struct SenderConfig
{
    std::uint32_t device_id = 1;
    double skew_ppm = 0.0;
    std::int64_t offset_ns = 0;
    std::uint32_t packet_count = 10;
    std::uint32_t interval_ms = 100;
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

    std::size_t pos = 0;

    const unsigned long long parsed =
        std::stoull(value, &pos);

    if (pos != value.size() ||
        parsed == 0 ||
        parsed > maximum)
    {
        throw std::invalid_argument(
            name + " is out of range.");
    }

    return static_cast<std::uint32_t>(parsed);
}

SenderConfig parse_arguments(int argc, char* argv[])
{
    SenderConfig config;

    if (argc == 1)
    {
        return config;
    }

    if (argc != 6)
    {
        throw std::invalid_argument(
            "Usage: ./build/udp_sender "
            "[device_id skew_ppm offset_ns "
            "packet_count interval_ms]");
    }

    config.device_id = parse_positive_uint32(
        argv[1],
        std::numeric_limits<std::uint32_t>::max(),
        "Device ID");

    std::size_t skew_pos = 0;
    std::size_t offset_pos = 0;

    const std::string skew_arg = argv[2];
    const std::string offset_arg = argv[3];

    config.skew_ppm =
        std::stod(skew_arg, &skew_pos);

    config.offset_ns =
        std::stoll(offset_arg, &offset_pos);

    if (skew_pos != skew_arg.size() ||
        offset_pos != offset_arg.size())
    {
        throw std::invalid_argument(
            "Invalid clock argument.");
    }

    if (!std::isfinite(config.skew_ppm) ||
        config.skew_ppm <= -1000000.0)
    {
        throw std::invalid_argument(
            "Invalid clock skew value.");
    }

    config.packet_count = parse_positive_uint32(
        argv[4], 100000, "Packet count");

    config.interval_ms = parse_positive_uint32(
        argv[5], 60000, "Transmission interval");

    return config;
}

int main(int argc, char* argv[])
{
    int sockfd = -1;

    try
    {
        const SenderConfig config =
            parse_arguments(argc, argv);

        clockskew::VirtualClock virtual_clock(
            config.skew_ppm,
            config.offset_ns);

        sockfd = socket(AF_INET, SOCK_DGRAM, 0);

        if (sockfd < 0)
        {
            throw std::runtime_error(
                "Socket creation failed.");
        }

        sockaddr_in server_address{};

        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(9000);

        server_address.sin_addr.s_addr =
            htonl(INADDR_LOOPBACK);

        std::cout << "UDP Sender Configuration\n";
        std::cout << "========================\n";

        std::cout << "Device ID: "
                  << config.device_id << '\n';

        std::cout << "Clock skew: "
                  << config.skew_ppm << " ppm\n";

        std::cout << "Clock offset: "
                  << config.offset_ns << " ns\n";

        std::cout << "Clock rate: "
                  << std::fixed
                  << std::setprecision(9)
                  << virtual_clock.get_clock_rate()
                  << '\n';

        std::cout << "Packet count: "
                  << config.packet_count << '\n';

        std::cout << "Transmission interval: "
                  << config.interval_ms << " ms\n";

        std::cout << "Destination: 127.0.0.1:9000\n";
        std::cout << "\nStarting transmission...\n";

        using Clock = std::chrono::steady_clock;

        const auto interval =
            std::chrono::milliseconds(
                config.interval_ms);

        const auto start_time = Clock::now();

        std::uint32_t successful_packets = 0;
        std::uint32_t failed_packets = 0;

        for (std::uint32_t i = 0;
             i < config.packet_count;
             ++i)
        {
            const auto scheduled_time =
                start_time + interval * i;

            std::this_thread::sleep_until(
                scheduled_time);

            clockskew::ProbePacket packet{};

            packet.device_id = config.device_id;
            packet.sequence_number = i + 1;
            packet.reserved = 0;

            packet.sender_timestamp =
                virtual_clock.now_ns();

            const clockskew::ProbeBuffer buffer =
                clockskew::serialize(packet);

            const ssize_t sent_bytes = sendto(
                sockfd,
                buffer.data(),
                buffer.size(),
                0,
                reinterpret_cast<const sockaddr*>(
                    &server_address),
                sizeof(server_address));

            if (sent_bytes < 0 ||
                static_cast<std::size_t>(sent_bytes)
                    != buffer.size())
            {
                ++failed_packets;

                std::cerr
                    << "Transmission failed. "
                    << "Sequence: "
                    << packet.sequence_number
                    << '\n';

                continue;
            }

            ++successful_packets;

            std::cout
                << "Device: " << packet.device_id
                << " | Seq: " << packet.sequence_number
                << " | Timestamp: "
                << packet.sender_timestamp
                << " ns | Bytes: " << sent_bytes
                << '\n';
        }

        const auto end_time = Clock::now();

        const double elapsed_seconds =
            std::chrono::duration<double>(
                end_time - start_time).count();

        std::cout << "\nTransmission Summary\n";
        std::cout << "====================\n";

        std::cout << "Device ID: "
                  << config.device_id << '\n';

        std::cout << "Attempted packets: "
                  << config.packet_count << '\n';

        std::cout << "Successful sends: "
                  << successful_packets << '\n';

        std::cout << "Failed sends: "
                  << failed_packets << '\n';

        std::cout << "Elapsed time: "
                  << std::setprecision(6)
                  << elapsed_seconds
                  << " seconds\n";

        close(sockfd);
        sockfd = -1;

        return failed_packets == 0 ? 0 : 1;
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
