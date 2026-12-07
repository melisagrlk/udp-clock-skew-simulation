
#include <iostream>
#include <string>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>
#include <chrono>
#include <thread>

#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "serialization.hpp"
#include "timestamp.hpp"

std::uint32_t parse_positive_uint32(
    const std::string& value)
{
    if (value.empty() ||
        value.find_first_not_of("0123456789")
            != std::string::npos)
    {
        throw std::invalid_argument(
            "Invalid numeric argument.");
    }

    const unsigned long long parsed =
        std::stoull(value);

    if (parsed == 0 ||
        parsed >
        std::numeric_limits<std::uint32_t>::max())
    {
        throw std::invalid_argument(
            "Argument out of range.");
    }

    return static_cast<std::uint32_t>(parsed);
}

int main(int argc, char* argv[])
{
    int sockfd = -1;

    try
    {
        if (argc < 3)
        {
            throw std::invalid_argument(
                "Usage: ./build/test_sequence_packets "
                "device_id seq1 seq2 ...");
        }

        const std::uint32_t device_id =
            parse_positive_uint32(argv[1]);

        std::vector<std::uint32_t> sequences;

        for (int i = 2; i < argc; ++i)
        {
            sequences.push_back(
                parse_positive_uint32(argv[i]));
        }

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

        std::cout << "Controlled Sequence Test\n";
        std::cout << "========================\n";

        std::size_t sent_packets = 0;

        for (const auto sequence : sequences)
        {
            clockskew::ProbePacket packet{};

            packet.device_id = device_id;
            packet.sequence_number = sequence;

            packet.sender_timestamp =
                clockskew::get_timestamp_ns();

            packet.reserved = 0;

            const clockskew::ProbeBuffer buffer =
                clockskew::serialize(packet);

            const ssize_t sent_bytes =
                sendto(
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
                throw std::runtime_error(
                    "Packet transmission failed.");
            }

            ++sent_packets;

            std::cout
                << "Device: " << device_id
                << " | Sequence: " << sequence
                << " | Bytes: " << sent_bytes
                << '\n';

            std::this_thread::sleep_for(
                std::chrono::milliseconds(100));
        }

        std::cout << "\nTotal packets sent: "
                  << sent_packets << '\n';

        close(sockfd);
        sockfd = -1;

        return 0;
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
