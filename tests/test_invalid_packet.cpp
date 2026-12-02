#include <iostream>
#include <string>
#include <vector>
#include <cstdint>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cerr << "Usage: test_invalid_packet <size>\n";
        return 1;
    }

    int packet_size;

    try
    {
        std::size_t pos = 0;
        packet_size = std::stoi(argv[1], &pos);

        if (pos != std::string(argv[1]).size())
        {
            return 1;
        }
    }
    catch (...)
    {
        std::cerr << "Invalid size argument.\n";
        return 1;
    }

    if (packet_size < 0 || packet_size > 2048)
    {
        std::cerr << "Size must be between 0 and 2048.\n";
        return 1;
    }

    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);

    if (sockfd < 0)
    {
        std::cerr << "Socket creation failed.\n";
        return 1;
    }

    sockaddr_in server_address{};

    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(9000);
    server_address.sin_addr.s_addr =
        htonl(INADDR_LOOPBACK);

    std::vector<std::uint8_t> buffer(
        static_cast<std::size_t>(packet_size), 0);

    const ssize_t sent_bytes = sendto(
        sockfd,
        buffer.data(),
        buffer.size(),
        0,
        reinterpret_cast<const sockaddr*>(
            &server_address),
        sizeof(server_address)
    );

    if (sent_bytes < 0)
    {
        std::cerr << "Transmission failed.\n";
        close(sockfd);
        return 1;
    }

    std::cout << "Test packet sent: "
              << sent_bytes << " bytes\n";

    close(sockfd);

    return 0;
}
