#include <iostream>
#include <iomanip>
#include <cstdint>

int main()
{
    std::uint32_t value = 0x12345678;

    const unsigned char* memory =
        reinterpret_cast<const unsigned char*>(&value);

    std::cout << std::hex
              << std::uppercase
              << std::setfill('0');

    std::cout << "Original value: 0x"
              << value << '\n';

    std::cout << "Host memory order: ";

    for (std::size_t i = 0; i < sizeof(value); ++i)
    {
        std::cout << std::setw(2)
                  << static_cast<unsigned int>(memory[i])
                  << ' ';
    }

    std::cout << "\nNetwork byte order: ";

    for (int shift = 24; shift >= 0; shift -= 8)
    {
        std::uint32_t byte =
            (value >> shift) & 0xFF;

        std::cout << std::setw(2)
                  << byte << ' ';
    }

    std::cout << '\n';

    return 0;
}
