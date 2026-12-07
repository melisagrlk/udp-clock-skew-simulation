#include <iostream>
#include <iomanip>
#include <string>
#include <cstdint>
#include <chrono>
#include <thread>
#include <stdexcept>

#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "serialization.hpp"
#include "virtual_clock.hpp"

int main(int argc, char* argv[])
{
    double skew_ppm = 0.0;
    std::int64_t offset_ns = 0;

    constexpr int WAIT_SECONDS = 30;

    // Validate argument count
    if (argc != 1 && argc != 3)
    {
        std::cerr << "Usage: " << argv[0]
                  << " [skew_ppm offset_ns]\n";

        return 1;
    }

    try
    {
        // Parse command-line arguments
        if (argc == 3)
        {
            std::size_t skew_pos = 0;
            std::size_t offset_pos = 0;

            const std::string skew_arg = argv[1];
            const std::string offset_arg = argv[2];

            skew_ppm = std::stod(skew_arg, &skew_pos);
            offset_ns = std::stoll(offset_arg, &offset_pos);

            if (skew_pos != skew_arg.size() ||
                offset_pos != offset_arg.size())
            {
                throw std::invalid_argument(
                    "Invalid numeric argument."
                );
            }
        }

        // Initialize virtual clock
        clockskew::VirtualClock virtual_clock(
            skew_ppm,
            offset_ns
        );

        std::cout << "Virtual Clock Configuration\n";
        std::cout << "===========================\n";

        std::cout << "Clock skew: "
                  << skew_ppm << " ppm\n";

        std::cout << "Clock offset: "
                  << offset_ns << " ns\n";

        std::cout << "Clock rate: "
                  << std::fixed
                  << std::setprecision(9)
                  << virtual_clock.get_clock_rate()
                  << '\n';

        std::cout << "Reference start: "
                  << virtual_clock.get_reference_start_ns()
                  << " ns\n";

        // Allow clock skew to accumulate
        std::cout << "Waiting " << WAIT_SECONDS
                  << " seconds...\n" << std::flush;

        std::this_thread::sleep_for(
            std::chrono::seconds(WAIT_SECONDS)
        );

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
        packet.reserved = 0;

        // Generate virtual sender timestamp
        try
        {
            packet.sender_timestamp =
                virtual_clock.now_ns();
        }
        catch (...)
        {
            close(sockfd);
            throw;
        }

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
            static_cast<std::size_t>(sent_bytes)
                != buffer.size())
        {
            std::cerr << "Packet transmission failed.\n";
            close(sockfd);
            return 1;
        }

        std::cout << "\nBinary UDP probe sent.\n";

        std::cout << "Device ID: "
                  << packet.device_id << '\n';

        std::cout << "Sequence number: "
                  << packet.sequence_number << '\n';

        std::cout << "Sender timestamp: "
                  << packet.sender_timestamp
                  << " ns\n";

        std::cout << "Reserved: "
                  << packet.reserved << '\n';

        std::cout << "Sent bytes: "
                  << sent_bytes << '\n';

        close(sockfd);

        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "Error: "
                  << error.what() << '\n';

        return 1;
    }
}
