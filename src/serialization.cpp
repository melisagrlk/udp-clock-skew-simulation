#include "serialization.hpp"

namespace clockskew
{
    namespace
    {
        void write_uint32(
            ProbeBuffer& buffer,
            std::size_t offset,
            std::uint32_t value)
        {
            for (std::size_t i = 0; i < 4; ++i)
            {
                buffer[offset + i] =
                    static_cast<std::uint8_t>(
                        (value >> (24 - 8 * i)) & 0xFF
                    );
            }
        }

        void write_uint64(
            ProbeBuffer& buffer,
            std::size_t offset,
            std::uint64_t value)
        {
            for (std::size_t i = 0; i < 8; ++i)
            {
                buffer[offset + i] =
                    static_cast<std::uint8_t>(
                        (value >> (56 - 8 * i)) & 0xFF
                    );
            }
        }

        std::uint32_t read_uint32(
            const ProbeBuffer& buffer,
            std::size_t offset)
        {
            std::uint32_t value = 0;

            for (std::size_t i = 0; i < 4; ++i)
            {
                value = (value << 8) |
                    static_cast<std::uint32_t>(
                        buffer[offset + i]
                    );
            }

            return value;
        }

        std::uint64_t read_uint64(
            const ProbeBuffer& buffer,
            std::size_t offset)
        {
            std::uint64_t value = 0;

            for (std::size_t i = 0; i < 8; ++i)
            {
                value = (value << 8) |
                    static_cast<std::uint64_t>(
                        buffer[offset + i]
                    );
            }

            return value;
        }
    }

    ProbeBuffer serialize(const ProbePacket& packet)
    {
        ProbeBuffer buffer{};

        write_uint32(buffer, 0, packet.device_id);
        write_uint32(buffer, 4, packet.sequence_number);
        write_uint64(buffer, 8, packet.sender_timestamp);
        write_uint32(buffer, 16, packet.reserved);

        return buffer;
    }

    ProbePacket deserialize(const ProbeBuffer& buffer)
    {
        ProbePacket packet{};

        packet.device_id = read_uint32(buffer, 0);
        packet.sequence_number = read_uint32(buffer, 4);
        packet.sender_timestamp = read_uint64(buffer, 8);
        packet.reserved = read_uint32(buffer, 16);

        return packet;
    }
}
