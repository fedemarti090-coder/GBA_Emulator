#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace GbaKeys
{
    inline constexpr uint16_t A = 1u << 0;
    inline constexpr uint16_t B = 1u << 1;
    inline constexpr uint16_t Select = 1u << 2;
    inline constexpr uint16_t Start = 1u << 3;
    inline constexpr uint16_t Right = 1u << 4;
    inline constexpr uint16_t Left = 1u << 5;
    inline constexpr uint16_t Up = 1u << 6;
    inline constexpr uint16_t Down = 1u << 7;
    inline constexpr uint16_t R = 1u << 8;
    inline constexpr uint16_t L = 1u << 9;
}

class Bus
{
private:
    std::vector<uint8_t> ewram_;
    std::vector<uint8_t> iwram_;
    std::vector<uint8_t> io_;
    std::vector<uint8_t> vram_;
    std::vector<uint8_t> palette_;
    std::vector<uint8_t> oam_;
    std::vector<uint8_t> rom_;
    std::function<void()> vblank_handler_;
    std::function<void()> vblank_start_handler_;
    std::function<uint16_t()> scanline_provider_;

public:
    Bus();

    bool load_rom(const std::string &path);
    void set_keys(uint16_t pressed_mask);
    void set_vblank_handler(std::function<void()> handler);
    void set_vblank_start_handler(std::function<void()> handler);
    void set_scanline_provider(std::function<uint16_t()> provider);
    void update_video_timing();
    void set_vcount(uint16_t scanline);
    void wait_for_vblank();

    uint8_t read8(uint32_t addr) const;
    uint16_t read16(uint32_t addr) const;
    uint32_t read32(uint32_t addr) const;

    void write8(uint32_t addr, uint8_t value);
    void write16(uint32_t addr, uint16_t value);
    void write32(uint32_t addr, uint32_t value);

    std::string rom_title() const;
    size_t rom_size() const { return rom_.size(); };
};