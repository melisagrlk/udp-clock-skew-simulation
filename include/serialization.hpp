#ifndef SERIALIZATION_HPP
#define SERIALIZATION_HPP

#include <array>
#include <cstdint>
#include "probe_packet.hpp"

namespace clockskew
{
    using ProbeBuffer =
        std::array<std::uint8_t, PROBE_PACKET_SIZE>;

    ProbeBuffer serialize(const ProbePacket& packet);

    ProbePacket deserialize(const ProbeBuffer& buffer);
}

#endif // SERIALIZATION_HPP
