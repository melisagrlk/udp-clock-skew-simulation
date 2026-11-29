#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int main()
{
    // 1. Create a UDP socket
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);

    if (sockfd < 0)
    {
        std::cerr << "Socket creation failed.\n";
        return 1;
    }

    // 2. Configure the receiver address
    sockaddr_in receiverAddress{};

    receiverAddress.sin_family = AF_INET;
    receiverAddress.sin_port = htons(9000);
    receiverAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    // 3. Bind the socket
    if (bind(sockfd,
             reinterpret_cast<sockaddr*>(&receiverAddress),
             sizeof(receiverAddress)) < 0)
    {
        std::cerr << "Bind failed.\n";
        close(sockfd);
        return 1;
    }

    std::cout << "UDP Receiver started.\n";
    std::cout << "Listening on 127.0.0.1:9000\n";

    // 4. Prepare the receive buffer
    char buffer[1024]{};

    sockaddr_in senderAddress{};
    socklen_t senderLength = sizeof(senderAddress);

    // 5. Receive a UDP datagram
    ssize_t receivedBytes = recvfrom(
        sockfd,
        buffer,
        sizeof(buffer) - 1,
        0,
        reinterpret_cast<sockaddr*>(&senderAddress),
        &senderLength
    );

    if (receivedBytes < 0)
    {
        std::cerr << "Receive failed.\n";
        close(sockfd);
        return 1;
    }

    buffer[receivedBytes] = '\0';

    // 6. Display the received message
    std::cout << "Received message: " << buffer << '\n';
    std::cout << "Received bytes: " << receivedBytes << '\n';

    // 7. Close the socket
    close(sockfd);

    return 0;
}
