#include "video.hpp"

#include "bus.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>

namespace
{

    constexpr uint32_t kVramBase = 0x06000000u;
    constexpr uint32_t kDispcnt = 0x04000000u;

    uint8_t expand_color5(uint16_t value)
    {
        return static_cast<uint8_t>((value << 3u) | (value >> 2u));
    }

} // namespace

bool read_mode3_frame(const Bus &bus, Mode3Frame &frame)
{
    const uint16_t dispcnt = bus.read16(kDispcnt);
    if ((dispcnt & 0x7u) != 3u || (dispcnt & (1u << 10u)) == 0)
    {
        std::cerr << "[ERR] Mode 3 non attiva, DISPCNT=0x"
                  << std::hex << dispcnt << std::dec << "\n";
        return false;
    }

    for (uint32_t y = 0; y < GbaScreenHeight; ++y)
    {
        for (uint32_t x = 0; x < GbaScreenWidth; ++x)
        {
            const uint32_t pixel_addr = kVramBase + 2u * (y * GbaScreenWidth + x);
            const uint16_t pixel = bus.read16(pixel_addr);
            const uint32_t red = expand_color5(pixel & 0x1Fu);
            const uint32_t green = expand_color5((pixel >> 5u) & 0x1Fu);
            const uint32_t blue = expand_color5((pixel >> 10u) & 0x1Fu);
            frame[y * GbaScreenWidth + x] = (red << 16u) | (green << 8u) | blue;
        }
    }
    return true;
}

bool save_mode3_ppm(const Bus &bus, const std::string &path)
{
    Mode3Frame frame{};
    if (!read_mode3_frame(bus, frame))
    {
        return false;
    }

    std::ofstream file(path, std::ios::binary);
    if (!file)
    {
        std::cerr << "[ERR] impossibile creare il file PPM: " << path << "\n";
        return false;
    }

    file << "P6\n" << GbaScreenWidth << ' ' << GbaScreenHeight << "\n255\n";
    for (const uint32_t pixel : frame)
    {
        file.put(static_cast<char>((pixel >> 16u) & 0xFFu));
        file.put(static_cast<char>((pixel >> 8u) & 0xFFu));
        file.put(static_cast<char>(pixel & 0xFFu));
    }

    if (!file)
    {
        std::cerr << "[ERR] scrittura del file PPM fallita: " << path << "\n";
        return false;
    }
    return true;
}
