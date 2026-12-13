#include "include/bus.hpp"
#include "include/cpu.hpp"
#include "include/video.hpp"
#ifdef _WIN32
#include "include/win32_window.hpp"
#endif

#include <charconv>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <string>

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::cerr << "[ERR] Uso: gba_emu <rom.gba> [--window] [--steps N] [--ppm file.ppm] [--start] [--a]\n";
        return 1;
    }

    uint64_t max_steps = 500000000ULL;
    uint16_t pressed_keys = 0;
    std::string ppm_path;
    bool window_mode = false;
    bool steps_specified = false;
    for (int arg = 2; arg < argc; ++arg)
    {
        const std::string option = argv[arg];
        if (option == "--window")
        {
            window_mode = true;
        }
        else if (option == "--start")
        {
            pressed_keys |= GbaKeys::Start;
        }
        else if (option == "--a")
        {
            pressed_keys |= GbaKeys::A;
        }
        else if (option == "--ppm" && arg + 1 < argc)
        {
            ppm_path = argv[++arg];
        }
        else if (option == "--steps" && arg + 1 < argc)
        {
            steps_specified = true;
            const std::string value = argv[++arg];
            const auto result = std::from_chars(value.data(), value.data() + value.size(), max_steps);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() || max_steps == 0)
            {
                std::cerr << "[ERR] numero di step non valido: " << value << "\n";
                return 1;
            }
        }
        else
        {
            std::cerr << "[ERR] opzione non valida: " << option << "\n";
            return 1;
        }
    }

#ifdef _WIN32
    if (window_mode && !steps_specified)
    {
        max_steps = std::numeric_limits<uint64_t>::max();
    }
#endif

    Bus bus;
    if (!bus.load_rom(argv[1]))
    {
        return 1;
    }
    bus.set_keys(pressed_keys);

#ifdef _WIN32
    std::unique_ptr<Win32Window> window;
    if (window_mode)
    {
        window = std::make_unique<Win32Window>(bus);
        if (!window->create())
        {
            return 1;
        }
        bus.set_vblank_handler([&window]()
                               { window->wait_for_vblank(); });
        bus.set_vblank_start_handler([&window]()
                                     { window->render_vblank_frame(); });
        bus.set_scanline_provider([&window]()
                                  { return window->current_scanline(); });
    }
    const auto window_is_open = [&window]()
    { return !window || window->is_open(); };
#else
    if (window_mode)
    {
        std::cerr << "[ERR] La modalità finestra è disponibile solo su Windows\n";
        return 1;
    }
    const auto window_is_open = []()
    { return true; };
#endif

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

    std::cout << "\nCodice Thumb @ 0x0800019c..0x080001c0:\n";
    for (uint32_t addr = 0x0800019cu; addr <= 0x080001c0u; addr += 2u)
    {
        std::cout << "  0x" << std::hex << std::setw(8) << std::setfill('0') << addr
                  << ": 0x" << std::setw(4) << bus.read16(addr) << std::dec << "\n";
    }

    std::cout << "\nCodice Thumb @ 0x0800014e..0x08000186:\n";
    for (uint32_t addr = 0x0800014eu; addr <= 0x08000186u; addr += 2u)
    {
        std::cout << "  0x" << std::hex << std::setw(8) << std::setfill('0') << addr
                  << ": 0x" << std::setw(4) << bus.read16(addr) << std::dec << "\n";
    }

    std::cout << "\nCodice Thumb @ 0x08001700..0x08001740:\n";
    for (uint32_t addr = 0x08001700u; addr <= 0x08001740u; addr += 2u)
    {
        std::cout << "  0x" << std::hex << std::setw(8) << std::setfill('0') << addr
                  << ": 0x" << std::setw(4) << bus.read16(addr) << std::dec << "\n";
    }

    const size_t rom_size = bus.rom_size();
    auto in_valid_gba_range = [rom_size](uint32_t addr)
    {
        if (addr >= 0x08000000u && addr < 0x0E000000u)
        {
            const size_t rom_offset = static_cast<size_t>(addr & 0x01FFFFFFu);
            return rom_offset < rom_size;
        }
        return (addr >= 0x02000000u && addr < 0x02040000u) ||
               (addr >= 0x03000000u && addr < 0x03008000u);
    };

    Cpu cpu(bus);
    uint64_t executed = 0;

    for (uint64_t i = 0; i < max_steps && window_is_open(); ++i)
    {
#ifdef _WIN32
        if (window && (i & 0x3FFu) == 0u && !window->process_events())
        {
            break;
        }
#endif

        const uint32_t pc_before = cpu.pc();
        const bool is_thumb = ((cpu.cpstr() >> 5) & 1u) != 0;
        const uint16_t raw_thumb = is_thumb ? bus.read16(pc_before) : 0u;
        const uint32_t raw_arm = !is_thumb ? bus.read32(pc_before) : 0u;

        static uint32_t apple_respawn_trace = 0;
        if (is_thumb && pc_before == 0x0800057Au && raw_thumb == 0x5299u &&
            cpu.reg(3) + cpu.reg(2) == 0x0600129Eu &&
            static_cast<uint16_t>(cpu.reg(1)) == 0)
        {
            apple_respawn_trace = 400;
        }
        if (apple_respawn_trace != 0)
        {
            --apple_respawn_trace;
            std::cout << "[APPLE_RESPAWN_TRACE " << i << "] PC=0x" << std::hex
                      << std::setw(8) << std::setfill('0') << pc_before
                      << " OP=0x" << (is_thumb ? std::setw(4) : std::setw(8))
                      << (is_thumb ? static_cast<uint32_t>(raw_thumb) : raw_arm)
                      << " CPSR=0x" << std::setw(8) << cpu.cpstr();
            for (int reg = 0; reg < 8; ++reg)
            {
                std::cout << " R" << reg << "=0x" << std::setw(8) << cpu.reg(reg);
            }
            std::cout << std::dec << "\n";
        }

        if (pc_before >= 0x0800019cu && pc_before <= 0x080001c0u)
        {
            static int fn_dbg = 0;
            if (fn_dbg < 25)
            {
                ++fn_dbg;
                std::cout << "[FN1A8 " << i << "] "
                          << (is_thumb ? "THM" : "ARM")
                          << " PC=0x" << std::hex << std::setw(8) << std::setfill('0') << pc_before
                          << " OP=0x" << (is_thumb ? std::setw(4) : std::setw(8))
                          << (is_thumb ? static_cast<uint32_t>(raw_thumb) : raw_arm)
                          << " R0=0x" << std::setw(8) << cpu.reg(0)
                          << " R1=0x" << std::setw(8) << cpu.reg(1)
                          << " R2=0x" << std::setw(8) << cpu.reg(2)
                          << " R3=0x" << std::setw(8) << cpu.reg(3)
                          << " R4=0x" << std::setw(8) << cpu.reg(4)
                          << " LR=0x" << std::setw(8) << cpu.lr()
                          << std::dec << "\n";
            }
        }

        if (i >= 331558980ULL && i <= 331559040ULL)
        {
            std::cout << "[TRACE " << i << "] "
                      << (is_thumb ? "THM" : "ARM")
                      << " PC=0x" << std::hex << std::setw(8) << std::setfill('0') << pc_before
                      << " OP=0x" << (is_thumb ? std::setw(4) : std::setw(8))
                      << (is_thumb ? static_cast<uint32_t>(raw_thumb) : raw_arm)
                      << " CPSR=0x" << std::setw(8) << cpu.cpstr()
                      << " R0=0x" << std::setw(8) << cpu.reg(0)
                      << " R1=0x" << std::setw(8) << cpu.reg(1)
                      << " R2=0x" << std::setw(8) << cpu.reg(2)
                      << " R3=0x" << std::setw(8) << cpu.reg(3)
                      << " R4=0x" << std::setw(8) << cpu.reg(4)
                      << " LR=0x" << std::setw(8) << cpu.lr()
                      << std::dec << "\n";
        }

        if (!cpu.step())
        {
            std::cout << "\n[STOP] Arresto allo step " << i
                      << " @ PC=0x" << std::hex << std::setw(8) << std::setfill('0') << pc_before
                      << std::dec << "\n";
            break;
        }
        ++executed;

        if (!(pc_before >= 0x08000188u && pc_before <= 0x080001aeu))
        {
            const bool is_bl_suffix = is_thumb && ((raw_thumb & 0xF800u) == 0xF800u);
            const bool is_bx = is_thumb && ((raw_thumb & 0xFF80u) == 0x4700u);
            if (is_bl_suffix || is_bx)
            {
                static int call_dbg = 0;
                if (call_dbg < 30)
                {
                    ++call_dbg;
                    std::cout << "[CALL " << call_dbg << "] step=" << i
                              << " from=0x" << std::hex << std::setw(8) << std::setfill('0') << pc_before
                              << " -> to=0x" << std::setw(8) << cpu.pc()
                              << " R0=0x" << std::setw(8) << cpu.reg(0)
                              << " R1=0x" << std::setw(8) << cpu.reg(1)
                              << " R2=0x" << std::setw(8) << cpu.reg(2)
                              << " LR=0x" << std::setw(8) << cpu.lr()
                              << std::dec << "\n";
                }
            }
        }

        if (pc_before == 0x080001aeu)
        {
            static bool hit_1ae = false;
            if (!hit_1ae)
            {
                hit_1ae = true;
                std::cout << "\n[EXIT_1A8] step=" << i
                          << " -> next_PC=0x" << std::hex << std::setw(8) << std::setfill('0') << cpu.pc()
                          << " R0=0x" << std::setw(8) << cpu.reg(0)
                          << " R1=0x" << std::setw(8) << cpu.reg(1)
                          << " R2=0x" << std::setw(8) << cpu.reg(2)
                          << " LR=0x" << std::setw(8) << cpu.lr()
                          << std::dec << "\n";
            }
        }

        if (!in_valid_gba_range(cpu.pc()))
        {
            std::cout << "\n[OUT_OF_RANGE] PC fuori range allo step " << i
                      << ": 0x" << std::hex << std::setw(8) << std::setfill('0') << pc_before
                      << " -> 0x" << std::setw(8) << cpu.pc()
                      << " (R0=0x" << std::setw(8) << cpu.reg(0)
                      << ", R1=0x" << std::setw(8) << cpu.reg(1)
                      << ", LR=0x" << std::setw(8) << cpu.lr() << ")"
                      << std::dec << "\n";
            break;
        }
    }

    if (!ppm_path.empty() && !save_video_frame_ppm(bus, ppm_path))
    {
        return 1;
    }

    std::cout << "\nTotale istruzioni eseguite: " << executed << "\n";
    std::cout << "--- Stato finale ---\n";
    std::cout << std::hex << std::setfill('0');
    std::cout << "PC   = 0x" << std::setw(8) << cpu.pc() << "\n";
    std::cout << "CPSR = 0x" << std::setw(8) << cpu.cpstr() << "\n";

    for (int r = 0; r < 16; ++r)
    {
        std::cout << "R" << std::dec << std::setw(2) << std::setfill(' ') << r
                  << "  = 0x" << std::hex << std::setw(8) << std::setfill('0') << cpu.reg(r) << "\n";
    }
    std::cout << std::dec;

    return 0;
}

/*

 g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -g -Isrc -Isrc/include src/main.cpp src/code/bus.cpp src/code/cpu.cpp src/code/arm_instr.cpp src/code/thumb_instr.cpp src/code/video.cpp src/code/win32_window.cpp -lgdi32 -luser32 -o build/gba_emu.exe

.\build\gba_emu.exe .\data\Pong-Homebrew-GBA.gba
.\build\gba_emu.exe .\data\Pong-Homebrew-GBA.gba --steps 500000 --ppm menu.ppm
.\build\gba_emu.exe .\data\Pong-Homebrew-GBA.gba --steps 500000 --start --ppm match.ppm
.\build\gba_emu.exe .\data\Pong-Homebrew-GBA.gba --window

*/