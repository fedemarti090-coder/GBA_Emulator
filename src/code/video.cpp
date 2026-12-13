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

    uint32_t rgb_from_bgr555(uint16_t color)
    {
        const uint32_t red = expand_color5(color & 0x1Fu);
        const uint32_t green = expand_color5((color >> 5u) & 0x1Fu);
        const uint32_t blue = expand_color5((color >> 10u) & 0x1Fu);
        return (red << 16u) | (green << 8u) | blue;
    }

    struct TextBackground
    {
        uint16_t control = 0;
        uint16_t horizontal_offset = 0;
        uint16_t vertical_offset = 0;
        uint32_t width = 256;
        uint32_t height = 256;
        uint32_t character_base = 0;
        uint32_t screen_base = 0;
        uint32_t priority = 0;
        bool enabled = false;
        bool color_8bpp = false;
    };

    bool sample_text_background(const Bus &bus, const TextBackground &background,
                                uint32_t x, uint32_t y, uint16_t &color)
    {
        if (!background.enabled)
        {
            return false;
        }

        const uint32_t source_x = (x + background.horizontal_offset) & (background.width - 1u);
        const uint32_t source_y = (y + background.vertical_offset) & (background.height - 1u);
        const uint32_t tile_x = source_x >> 3u;
        const uint32_t tile_y = source_y >> 3u;
        const uint32_t screen_block_x = tile_x >> 5u;
        const uint32_t screen_block_y = tile_y >> 5u;
        const uint32_t size = (background.control >> 14u) & 0x3u;

        uint32_t screen_block = 0;
        if (size == 1u)
        {
            screen_block = screen_block_x;
        }
        else if (size == 2u)
        {
            screen_block = screen_block_y;
        }
        else if (size == 3u)
        {
            screen_block = screen_block_y * 2u + screen_block_x;
        }

        const uint32_t tile_in_block = ((tile_y & 31u) * 32u) + (tile_x & 31u);
        const uint32_t map_address = 0x06000000u + background.screen_base +
                                     screen_block * 0x800u + tile_in_block * 2u;
        const uint16_t map_entry = bus.read16(map_address);
        uint32_t pixel_x = source_x & 7u;
        uint32_t pixel_y = source_y & 7u;
        if ((map_entry & (1u << 10u)) != 0)
        {
            pixel_x = 7u - pixel_x;
        }
        if ((map_entry & (1u << 11u)) != 0)
        {
            pixel_y = 7u - pixel_y;
        }

        const uint32_t tile_number = map_entry & 0x03FFu;
        const uint32_t bytes_per_tile = background.color_8bpp ? 64u : 32u;
        const uint32_t row_offset = background.color_8bpp ? pixel_x : pixel_x / 2u;
        const uint32_t tile_address = 0x06000000u + background.character_base +
                                      tile_number * bytes_per_tile + pixel_y * (background.color_8bpp ? 8u : 4u) +
                                      row_offset;
        const uint8_t packed_pixel = bus.read8(tile_address);
        const uint32_t pixel_index = background.color_8bpp
                                         ? packed_pixel
                                         : ((pixel_x & 1u) == 0 ? packed_pixel & 0x0Fu : packed_pixel >> 4u);
        if (pixel_index == 0)
        {
            return false;
        }

        const uint32_t palette_index = background.color_8bpp
                                           ? pixel_index
                                           : (((map_entry >> 12u) & 0x0Fu) * 16u + pixel_index);
        color = bus.read16(0x05000000u + palette_index * 2u);
        return true;
    }

    bool read_mode0_frame(const Bus &bus, uint16_t dispcnt, Mode3Frame &frame)
    {
        TextBackground backgrounds[4]{};
        for (uint32_t index = 0; index < 4; ++index)
        {
            TextBackground &background = backgrounds[index];
            background.control = bus.read16(0x04000008u + index * 2u);
            background.horizontal_offset = bus.read16(0x04000010u + index * 4u) & 0x01FFu;
            background.vertical_offset = bus.read16(0x04000012u + index * 4u) & 0x01FFu;
            background.width = ((background.control >> 14u) & 0x1u) != 0 ? 512u : 256u;
            background.height = ((background.control >> 15u) & 0x1u) != 0 ? 512u : 256u;
            background.character_base = ((background.control >> 2u) & 0x3u) * 0x4000u;
            background.screen_base = ((background.control >> 8u) & 0x1Fu) * 0x800u;
            background.priority = background.control & 0x3u;
            background.enabled = (dispcnt & (1u << (8u + index))) != 0;
            background.color_8bpp = (background.control & (1u << 7u)) != 0;
        }

        const uint16_t backdrop = bus.read16(0x05000000u);
        for (uint32_t y = 0; y < GbaScreenHeight; ++y)
        {
            for (uint32_t x = 0; x < GbaScreenWidth; ++x)
            {
                uint16_t top_color = backdrop;
                uint32_t top_priority = 4;
                uint32_t top_background = 4;
                for (uint32_t index = 0; index < 4; ++index)
                {
                    const TextBackground &background = backgrounds[index];
                    if (!background.enabled ||
                        background.priority > top_priority ||
                        (background.priority == top_priority && index >= top_background))
                    {
                        continue;
                    }

                    uint16_t color = 0;
                    if (sample_text_background(bus, background, x, y, color))
                    {
                        top_color = color;
                        top_priority = background.priority;
                        top_background = index;
                    }
                }
                frame[y * GbaScreenWidth + x] = rgb_from_bgr555(top_color);
            }
        }
        return true;
    }

    bool write_ppm(const Mode3Frame &frame, const std::string &path)
    {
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

} // namespace

bool is_mode3_enabled(const Bus &bus)
{
    const uint16_t dispcnt = bus.read16(kDispcnt);
    return (dispcnt & 0x7u) == 3u && (dispcnt & (1u << 10u)) != 0;
}

bool read_mode3_frame(const Bus &bus, Mode3Frame &frame)
{
    if (!is_mode3_enabled(bus))
    {
        const uint16_t dispcnt = bus.read16(kDispcnt);
        std::cerr << "[ERR] Mode 3 non attiva, DISPCNT=0x"
                  << std::hex << dispcnt << std::dec << "\n";
        return false;
    }

    for (uint32_t y = 0; y < GbaScreenHeight; ++y)
    {
        for (uint32_t x = 0; x < GbaScreenWidth; ++x)
        {
            const uint32_t pixel_addr = kVramBase + 2u * (y * GbaScreenWidth + x);
            frame[y * GbaScreenWidth + x] = rgb_from_bgr555(bus.read16(pixel_addr));
        }
    }
    return true;
}

bool read_video_frame(const Bus &bus, Mode3Frame &frame)
{
    const uint16_t dispcnt = bus.read16(kDispcnt);
    const uint16_t mode = dispcnt & 0x7u;
    if (mode == 0u)
    {
        return read_mode0_frame(bus, dispcnt, frame);
    }
    if (mode == 3u && (dispcnt & (1u << 10u)) != 0)
    {
        return read_mode3_frame(bus, frame);
    }
    return false;
}

bool save_mode3_ppm(const Bus &bus, const std::string &path)
{
    Mode3Frame frame{};
    if (!read_mode3_frame(bus, frame))
    {
        return false;
    }

    return write_ppm(frame, path);
}

bool save_video_frame_ppm(const Bus &bus, const std::string &path)
{
    Mode3Frame frame{};
    if (!read_video_frame(bus, frame))
    {
        const uint16_t dispcnt = bus.read16(kDispcnt);
        std::cerr << "[ERR] modalita' video non supportata, DISPCNT=0x"
                  << std::hex << dispcnt << std::dec << "\n";
        return false;
    }
    return write_ppm(frame, path);
}
