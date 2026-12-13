#include "bus.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

void log_bus_write(const char *width, uint32_t addr, uint32_t value)
    {
        static int count = 0;
        if (count >= 40 || value == 0u)
        {
            return;
        }

        const bool is_io = (addr >= 0x04000000u && addr < 0x04000400u);
        const bool is_gfx = (addr >= 0x05000000u && addr < 0x07000400u);
        if (!is_io && !is_gfx)
        {
            return;
        }

        ++count;
        std::cout << "[BUS " << width << "] addr=0x" << std::hex << std::setw(8) << std::setfill('0')
                  << addr << " val=0x" << value << std::dec << "\n";
    }

// inizializzazione vettori di memoria
Bus::Bus()
    : ewram_(256 * 1024, 0), // 256KB
      iwram_(32 * 1024, 0),  // 32KB
      vram_(96 * 1024, 0),   // 96KB
      palette_(1024, 0),
      oam_(1024, 0)
{
} // 1KB

bool Bus::load_rom(const std::string &path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);

    if (!file.is_open())
    {
        std::cerr << "[ERR] apertura ROM fallita\n";
        return false;
    }

    const std::streamsize size = file.tellg();
    if (size <= 0)
    {
        std::cerr << "[ERR] file rom vuoto\n";
        return false;
    }

    rom_.resize(static_cast<size_t>(size));
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char *>(rom_.data()), size))
    {
        std::cerr << "[ERR] lettura incompleta della ROM\n";
        rom_.clear();
        return false;
    }

    return true;
}

// Read

uint8_t Bus::read8(uint32_t addr) const
{
    if (addr >= 0x02000000 && addr < 0x02040000)
    {
        return ewram_[addr & 0x3FFFF];
    }
    if (addr >= 0x03000000 && addr < 0x03008000)
    {
        return iwram_[addr & 0x7FFF];
    }
    if (addr >= 0x05000000 && addr < 0x05000400)
    {
        return palette_[addr & 0x3FF];
    }
    if (addr >= 0x06000000 && addr < 0x06018000)
    {
        return vram_[addr & 0x18000 ? (addr & 0x17FFF) : (addr & 0x17FFF)];
    }
    if (addr >= 0x07000000 && addr < 0x07000400)
    {
        return oam_[addr & 0x3FF];
    }
    if (addr >= 0x08000000 && addr < 0x0E000000)
    {
        const size_t offset = static_cast<size_t>(addr & 0x01FFFFFF);
        return (offset < rom_.size()) ? rom_[offset] : 0;
    }

    return 0;
}

uint16_t Bus::read16(uint32_t addr) const
{
    const uint16_t lo = read8(addr);
    const uint16_t hi = read8(addr + 1);
    return static_cast<uint16_t>(lo | (hi << 8));
}

uint32_t Bus::read32(uint32_t addr) const
{
    const uint32_t b0 = read8(addr);
    const uint32_t b1 = read8(addr + 1);
    const uint32_t b2 = read8(addr + 2);
    const uint32_t b3 = read8(addr + 3);
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

// Write

void Bus::write8(uint32_t addr, uint8_t value)
{
    log_bus_write("W8 ", addr, value);

    if (addr >= 0x02000000 && addr < 0x02040000)
    {
        ewram_[addr & 0x3FFFF] = value;
    }
    else if (addr >= 0x03000000 && addr < 0x03008000)
    {
        iwram_[addr & 0x7FFF] = value;
    }
    else if (addr >= 0x05000000 && addr < 0x05000400)
    {
        palette_[addr & 0x3FF] = value;
    }
    else if (addr >= 0x06000000 && addr < 0x06018000)
    {
        vram_[addr & 0x17FFF] = value;
    }
    else if (addr >= 0x07000000 && addr < 0x07000400)
    {
        oam_[addr & 0x3FF] = value;
    }
}

void Bus::write16(uint32_t addr, uint16_t value)
{
    write8(addr, static_cast<uint8_t>(value & 0xFF));
    write8(addr + 1, static_cast<uint8_t>((value >> 8) & 0xFF));
}

void Bus::write32(uint32_t addr, uint32_t value)
{
    write8(addr, static_cast<uint8_t>(value & 0xFF));
    write8(addr + 1, static_cast<uint8_t>((value >> 8) & 0xFF));
    write8(addr + 2, static_cast<uint8_t>((value >> 16) & 0xFF));
    write8(addr + 3, static_cast<uint8_t>((value >> 24) & 0xFF));
}

std::string Bus::rom_title() const
{
    if (rom_.size() < 0xB0)
    {
        return {};
    }

    std::string title;
    for (size_t i = 0xA0; i < 0xAC; ++i)
    {
        const unsigned char c = static_cast<unsigned char>(rom_[i]);
        if (c == 0)
        {
            break;
        }
        if (c >= 32 && c <= 126)
        {
            title.push_back(static_cast<char>(c));
        }
    }

    return title;
}
