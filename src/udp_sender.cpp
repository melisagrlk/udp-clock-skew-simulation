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

    // 2. Configure the destination address
    sockaddr_in receiverAddress{};

    receiverAddress.sin_family = AF_INET;
    receiverAddress.sin_port = htons(9000);
    receiverAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    // 3. Prepare the message
    const char* message = "Hello from UDP Sender!";

    // 4. Send the UDP datagram
    ssize_t sentBytes = sendto(
        sockfd,
        message,
        std::strlen(message),
        0,
        reinterpret_cast<sockaddr*>(&receiverAddress),
        sizeof(receiverAddress)
    );

    if (sentBytes < 0)
    {
        std::cerr << "Send failed.\n";
        close(sockfd);
        return 1;
    }

    // 5. Display the result
    std::cout << "UDP message sent.\n";
    std::cout << "Message: " << message << '\n';
    std::cout << "Sent bytes: " << sentBytes << '\n';

    // 6. Close the socket
    close(sockfd);

    return 0;
}
