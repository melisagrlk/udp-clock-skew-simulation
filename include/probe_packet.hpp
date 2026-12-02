#ifndef PROBE_PACKET_HPP
#define PROBE_PACKET_HPP

#include <cstdint>
#include <cstddef>

namespace clockskew
{
    constexpr std::size_t PROBE_PACKET_SIZE = 20;

    struct ProbePacket
    {
        std::uint32_t device_id;
        std::uint32_t sequence_number;
        std::uint64_t sender_timestamp;
        std::uint32_t reserved;
    };
}

#endif // PROBE_PACKET_HPP
