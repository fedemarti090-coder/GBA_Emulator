#pragma once

#include <array>
#include <cstdint>

class Bus;

class Cpu
{
private:
    Bus &bus_;
    std::array<uint32_t, 16> regs_{};
    uint32_t cpsr_ = 0x0000001F;

    void execute_arm(uint32_t instr);
    void exec_branch(uint32_t instr);

public:
    explicit Cpu(Bus &bus);

    void reset();
    void step();

    uint32_t pc() const { return regs_[15]; };
    uint32_t sp() const { return regs_[13]; };
    uint32_t lr() const { return regs_[14]; };
    uint32_t reg(int idx) const { return regs_[idx & 0xF]; };
    uint32_t cpstr() const { return cpsr_; }
};