#include "cpu.hpp"
#include "bus.hpp"
#include "arm_instr.hpp"
#include "thumb_instr.hpp"

#include <iostream>

Cpu::Cpu(Bus &bus) : bus_(bus)
{
    reset();
}

void Cpu::reset()
{
    regs_.fill(0);
    regs_[13] = 0x03007F00;
    regs_[15] = 0x08000000;
    cpsr_ = 0x0000001F;
}

bool Cpu::step()
{
    bus_.update_video_timing();

    const bool thumb = ((cpsr_ >> 5) & 0x1) != 0;
    if (!thumb)
    {
        // ARM instruction
        const uint32_t instr_addr = regs_[15];
        const uint32_t instr = bus_.read32(instr_addr);
        regs_[15] = instr_addr + 4;
        return execute_arm_instr(*this, bus_, instr);
    }

    // Thumb instruction
    
    const uint32_t thumb_addr = regs_[15];
    const uint16_t thumb_instr = bus_.read16(thumb_addr);
    regs_[15] = thumb_addr + 2;
    return execute_thumb_instr(*this, bus_, thumb_instr);
}

void Cpu::execute_arm(uint32_t instr)
{
    const uint32_t op_group = (instr >> 25) & 0x7;
    if (op_group == 0x5)
    {
        exec_branch(instr);
    }
}

void Cpu::exec_branch(uint32_t instr)
{
    const bool link = ((instr >> 24) & 0x1) != 0;
    uint32_t imm24 = instr & 0x00FFFFFF;
    if ((imm24 & 0x00800000) != 0)
    {
        imm24 |= 0xFF000000;
    }
    const int32_t offset = static_cast<int32_t>(imm24) << 2;

    if (link)
    {
        regs_[14] = regs_[15];
    }

    const uint32_t fetched_pc = (regs_[15] - 4) + 8;
    regs_[15] = static_cast<uint32_t>(static_cast<int32_t>(fetched_pc) + offset);
}