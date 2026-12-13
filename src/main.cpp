#include "include/bus.hpp"
#include "include/cpu.hpp"

#include <iomanip>
#include <iostream>

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::cerr << "[ERR] Uso: gba_emu <percorso_rom.gba>\n";
        return 1;
    }

    Bus bus;
    if (!bus.load_rom(argv[1]))
    {
        return 1;
    }

    std::cout << "ROM caricata correttamente: " << bus.rom_size() << "byte\n";
    std::cout << "Titolo header" << bus.rom_title() << "\n";
    std::cout << "Prime 4 word da 0x08000000" << "\n";

    for (uint32_t offset = 0; offset < 16; offset += 4)
    {
        const uint32_t addr = 0x08000000 + offset;
        const uint32_t word = bus.read32(addr);
        std::cout << "  0x" << std::hex << std::setw(8) << std::setfill('0') << addr
                  << ": 0x" << std::setw(8) << word << std::dec << "\n";
    }

    Cpu cpu(bus);

    std::cout << "Pc: " << cpu.pc() << "\n";
    cpu.step();

    std::cout << "Pc: " << cpu.pc() << "\n";
    cpu.step();

    std::cout << "Pc: " << cpu.pc() << "\n";
    cpu.step();

    return 0;
}

/*

g++ -std=c++20 -Wall -Wextra -Wpedantic -g -Isrc -Isrc/include src/main.cpp src/code/bus.cpp src/code/cpu.cpp -o build/gba_emu.exe

.\build\gba_emu.exe .\data\Pong-Homebrew-GBA.gba

*/