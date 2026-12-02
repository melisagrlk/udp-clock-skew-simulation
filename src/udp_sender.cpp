#include <iostream>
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

    // Configure receiver address
    sockaddr_in server_address{};

    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(9000);
    server_address.sin_addr.s_addr =
        htonl(INADDR_LOOPBACK);

    // Create a sample probe packet
    clockskew::ProbePacket packet{};

    packet.device_id = 1;
    packet.sequence_number = 5;
    packet.sender_timestamp = clockskew::get_timestamp_ns();
    packet.reserved = 0;

    // Serialize the packet
    const clockskew::ProbeBuffer buffer =
        clockskew::serialize(packet);

    // Send binary UDP payload
    const ssize_t sent_bytes = sendto(
        sockfd,
        buffer.data(),
        buffer.size(),
        0,
        reinterpret_cast<const sockaddr*>(
            &server_address
        ),
        sizeof(server_address)
    );

    if (sent_bytes < 0 ||
        static_cast<std::size_t>(sent_bytes) != buffer.size())
    {
        std::cerr << "Packet transmission failed.\n";
        close(sockfd);
        return 1;
    }

    std::cout << "Binary UDP probe sent.\n";
    std::cout << "Device ID: "
              << packet.device_id << '\n';
    std::cout << "Sequence number: "
              << packet.sequence_number << '\n';
    std::cout << "Sender timestamp: "
              << packet.sender_timestamp << '\n';
    std::cout << "Reserved: "
              << packet.reserved << '\n';
    std::cout << "Sent bytes: "
              << sent_bytes << '\n';

    close(sockfd);

    return 0;
}
