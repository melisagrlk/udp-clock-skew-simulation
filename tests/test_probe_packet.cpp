#include <iostream>
#include <cstddef>
#include "probe_packet.hpp"

int main()
{
    clockskew::ProbePacket packet{};

    packet.device_id = 1;
    packet.sequence_number = 5;
    packet.sender_timestamp = 1000000;
    packet.reserved = 0;

    std::cout << "Device ID: "
              << packet.device_id << '\n';

    std::cout << "Sequence number: "
              << packet.sequence_number << '\n';

    std::cout << "Sender timestamp: "
              << packet.sender_timestamp << '\n';

    std::cout << "Reserved: "
              << packet.reserved << '\n';

    std::cout << "\nExpected wire size: "
              << clockskew::PROBE_PACKET_SIZE
              << " bytes\n";

    std::cout << "Actual struct size: "
              << sizeof(clockskew::ProbePacket)
              << " bytes\n";

    std::cout << "Struct alignment: "
              << alignof(clockskew::ProbePacket)
              << " bytes\n";

    std::cout << "\nField offsets:\n";

    std::cout << "Device ID: "
              << offsetof(clockskew::ProbePacket, device_id)
              << '\n';

    std::cout << "Sequence number: "
              << offsetof(clockskew::ProbePacket, sequence_number)
              << '\n';

    std::cout << "Sender timestamp: "
              << offsetof(clockskew::ProbePacket, sender_timestamp)
              << '\n';

    std::cout << "Reserved: "
              << offsetof(clockskew::ProbePacket, reserved)
              << '\n';

    return 0;
}
