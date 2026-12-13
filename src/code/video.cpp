#include "video.hpp"

#include "bus.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>

namespace
{

    constexpr uint32_t kScreenWidth = 240;
    constexpr uint32_t kScreenHeight = 160;
    constexpr uint32_t kVramBase = 0x06000000u;
    constexpr uint32_t kDispcnt = 0x04000000u;

    uint8_t expand_color5(uint16_t value)
    {
        return static_cast<uint8_t>((value << 3u) | (value >> 2u));
    }

} // namespace

bool save_mode3_ppm(const Bus &bus, const std::string &path)
{
    const uint16_t dispcnt = bus.read16(kDispcnt);
    if ((dispcnt & 0x7u) != 3u || (dispcnt & (1u << 10u)) == 0)
    {
        std::cerr << "[ERR] PPM Mode 3 richiesto, DISPCNT=0x"
                  << std::hex << dispcnt << std::dec << "\n";
        return false;
    }

    std::ofstream file(path, std::ios::binary);
    if (!file)
    {
        std::cerr << "[ERR] impossibile creare il file PPM: " << path << "\n";
        return false;
    }

    file << "P6\n" << kScreenWidth << ' ' << kScreenHeight << "\n255\n";
    for (uint32_t y = 0; y < kScreenHeight; ++y)
    {
        for (uint32_t x = 0; x < kScreenWidth; ++x)
        {
            const uint32_t pixel_addr = kVramBase + 2u * (y * kScreenWidth + x);
            const uint16_t pixel = bus.read16(pixel_addr);
            const uint8_t red = expand_color5(pixel & 0x1Fu);
            const uint8_t green = expand_color5((pixel >> 5u) & 0x1Fu);
            const uint8_t blue = expand_color5((pixel >> 10u) & 0x1Fu);

            file.put(static_cast<char>(red));
            file.put(static_cast<char>(green));
            file.put(static_cast<char>(blue));
        }
    }

    if (!file)
    {
        std::cerr << "[ERR] scrittura del file PPM fallita: " << path << "\n";
        return false;
    }
    return true;
}
