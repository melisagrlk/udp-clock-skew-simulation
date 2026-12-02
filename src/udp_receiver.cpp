#include <iostream>
#include <array>
#include <algorithm>
#include <cstdint>
#include <limits>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "serialization.hpp"
#include "timestamp.hpp"

int main()
{
    // Create UDP socket
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);

    if (sockfd < 0)
    {
        std::cerr << "Socket creation failed.\n";
        return 1;
    }

    // Configure local address
    sockaddr_in server_address{};

    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(9000);
    server_address.sin_addr.s_addr =
        htonl(INADDR_LOOPBACK);

    // Bind socket
    if (bind(
            sockfd,
            reinterpret_cast<const sockaddr*>(
                &server_address
            ),
            sizeof(server_address)) < 0)
    {
        std::cerr << "Bind failed.\n";
        close(sockfd);
        return 1;
    }

    std::cout << "Binary UDP Receiver started.\n";
    std::cout << "Listening on 127.0.0.1:9000\n";

    // Receive buffer
    std::array<std::uint8_t, 1024> receive_buffer{};

    sockaddr_in sender_address{};
    socklen_t sender_length = sizeof(sender_address);

    // Receive UDP packet
    const ssize_t received_bytes = recvfrom(
        sockfd,
        receive_buffer.data(),
        receive_buffer.size(),
        0,
        reinterpret_cast<sockaddr*>(&sender_address),
        &sender_length
    );

    // Capture receiver timestamp immediately
    const std::uint64_t receiver_timestamp =
        clockskew::get_timestamp_ns();

    // Check reception status
    if (received_bytes < 0)
    {
        std::cerr << "Packet reception failed.\n";
        close(sockfd);
        return 1;
    }

    // Validate packet length
    if (static_cast<std::size_t>(received_bytes) !=
        clockskew::PROBE_PACKET_SIZE)
    {
        std::cerr << "Invalid packet size: "
                  << received_bytes << " bytes\n";

        close(sockfd);
        return 1;
    }

    // Copy validated payload
    clockskew::ProbeBuffer buffer{};

    std::copy_n(
        receive_buffer.begin(),
        clockskew::PROBE_PACKET_SIZE,
        buffer.begin()
    );

    // Deserialize the received packet
    const clockskew::ProbePacket packet =
        clockskew::deserialize(buffer);

    // Validate timestamp range
    const auto max_signed_timestamp =
        static_cast<std::uint64_t>(
            std::numeric_limits<std::int64_t>::max()
        );

    if (receiver_timestamp > max_signed_timestamp ||
        packet.sender_timestamp > max_signed_timestamp)
    {
        std::cerr << "Timestamp out of supported range.\n";
        close(sockfd);
        return 1;
    }

    // Calculate signed timestamp difference
    const std::int64_t time_difference_ns =
        static_cast<std::int64_t>(receiver_timestamp) -
        static_cast<std::int64_t>(packet.sender_timestamp);

    // Convert nanoseconds to microseconds
    const double time_difference_us =
        static_cast<double>(time_difference_ns) / 1000.0;

    // Convert nanoseconds to milliseconds
    const double time_difference_ms =
        static_cast<double>(time_difference_ns) / 1000000.0;

    // Display received packet information
    std::cout << "\nBinary UDP probe received.\n";

    std::cout << "Received bytes: "
              << received_bytes << '\n';

    std::cout << "Device ID: "
              << packet.device_id << '\n';

    std::cout << "Sequence number: "
              << packet.sequence_number << '\n';

    std::cout << "Sender timestamp: "
              << packet.sender_timestamp << " ns\n";

    std::cout << "Receiver timestamp: "
              << receiver_timestamp << " ns\n";

    std::cout << "Time difference: "
              << time_difference_ns << " ns\n";

    std::cout << "Time difference: "
              << time_difference_us << " us\n";

    std::cout << "Time difference: "
              << time_difference_ms << " ms\n";

    std::cout << "Reserved: "
              << packet.reserved << '\n';

    // Close socket
    close(sockfd);

    return 0;
}
