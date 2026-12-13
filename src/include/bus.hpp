#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class Bus
{
private:
    std::vector<uint8_t> ewram_;
    std::vector<uint8_t> iwram_;
    std::vector<uint8_t> vram_;
    std::vector<uint8_t> palette_;
    std::vector<uint8_t> oam_;
    std::vector<uint8_t> rom_;

public:
    Bus();

    bool load_rom(const std::string &path);

    uint8_t read8(uint32_t addr) const;
    uint16_t read16(uint32_t addr) const;
    uint32_t read32(uint32_t addr) const;

    void write8(uint32_t addr, uint8_t value);
    void write16(uint32_t addr, uint16_t value);
    void write32(uint32_t addr, uint32_t value);

    std::string rom_title() const;
    size_t rom_size() const { return rom_.size(); };
};