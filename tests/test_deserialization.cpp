#include <iostream>
#include <limits>
#include "serialization.hpp"

bool packets_equal(
    const clockskew::ProbePacket& first,
    const clockskew::ProbePacket& second)
{
    return
        first.device_id == second.device_id &&
        first.sequence_number == second.sequence_number &&
        first.sender_timestamp == second.sender_timestamp &&
        first.reserved == second.reserved;
}

int main()
{
    // Test 1: Known byte sequence

    const clockskew::ProbeBuffer known_buffer = {
        0x12, 0x34, 0x56, 0x78,
        0x00, 0x00, 0x00, 0x05,
        0x11, 0x22, 0x33, 0x44,
        0x55, 0x66, 0x77, 0x88,
        0x00, 0x00, 0x00, 0x00
    };

    const clockskew::ProbePacket expected{
        0x12345678,
        5,
        0x1122334455667788ULL,
        0
    };

    const auto decoded =
        clockskew::deserialize(known_buffer);

    if (!packets_equal(expected, decoded))
    {
        std::cerr << "Known byte test: FAILED\n";
        return 1;
    }

    std::cout << "Known byte test: PASSED\n";

    // Test 2: Round-trip

    const clockskew::ProbePacket original{
        42,
        100,
        9876543210ULL,
        123
    };

    const auto buffer =
        clockskew::serialize(original);

    const auto restored =
        clockskew::deserialize(buffer);

    if (!packets_equal(original, restored))
    {
        std::cerr << "Round-trip test: FAILED\n";
        return 1;
    }

    std::cout << "Round-trip test: PASSED\n";

    // Test 3: Boundary values

    const clockskew::ProbePacket zero_packet{};

    const clockskew::ProbePacket max_packet{
        std::numeric_limits<std::uint32_t>::max(),
        std::numeric_limits<std::uint32_t>::max(),
        std::numeric_limits<std::uint64_t>::max(),
        std::numeric_limits<std::uint32_t>::max()
    };

    if (!packets_equal(
            zero_packet,
            clockskew::deserialize(
                clockskew::serialize(zero_packet))) ||
        !packets_equal(
            max_packet,
            clockskew::deserialize(
                clockskew::serialize(max_packet))))
    {
        std::cerr << "Boundary value test: FAILED\n";
        return 1;
    }

    std::cout << "Boundary value test: PASSED\n";

    std::cout << "\nAll deserialization tests passed.\n";

    return 0;
}
