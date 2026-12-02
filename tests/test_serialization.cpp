#include <iostream>
#include <iomanip>
#include "serialization.hpp"

int main()
{
    clockskew::ProbePacket packet{};

    packet.device_id = 0x12345678;
    packet.sequence_number = 0x00000005;
    packet.sender_timestamp = 0x1122334455667788ULL;
    packet.reserved = 0;

    const clockskew::ProbeBuffer buffer =
        clockskew::serialize(packet);

    const clockskew::ProbeBuffer expected = {
        0x12, 0x34, 0x56, 0x78,
        0x00, 0x00, 0x00, 0x05,
        0x11, 0x22, 0x33, 0x44,
        0x55, 0x66, 0x77, 0x88,
        0x00, 0x00, 0x00, 0x00
    };

    std::cout << "Struct size: "
              << sizeof(packet) << " bytes\n";

    std::cout << "Serialized size: "
              << buffer.size() << " bytes\n";

    std::cout << "Serialized packet:\n";

    for (std::uint8_t byte : buffer)
    {
        std::cout << std::hex
                  << std::uppercase
                  << std::setw(2)
                  << std::setfill('0')
                  << static_cast<unsigned int>(byte)
                  << ' ';
    }

    std::cout << '\n';

    if (buffer != expected)
    {
        std::cerr << "Serialization test: FAILED\n";
        return 1;
    }

    std::cout << "Serialization test: PASSED\n";

    return 0;
}
