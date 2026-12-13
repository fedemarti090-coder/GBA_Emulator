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
    bool step();

    uint32_t pc() const { return regs_[15]; };
    uint32_t sp() const { return regs_[13]; };
    uint32_t lr() const { return regs_[14]; };
    uint32_t reg(int idx) const { return regs_[idx & 0xF]; };
    uint32_t cpstr() const { return cpsr_; }

    // helper per ARM instruction
    
    uint32_t &reg_ref(int idx) { return regs_[idx & 0xF]; }
    uint32_t reg_val(int idx) const { return regs_[idx & 0xF]; }

    bool flag_n() const { return (cpsr_ & (1u << 31)) != 0; }
    bool flag_z() const { return (cpsr_ & (1u << 30)) != 0; }
    bool flag_c() const { return (cpsr_ & (1u << 29)) != 0; }
    bool flag_v() const { return (cpsr_ & (1u << 28)) != 0; }

    void set_flag_n(bool v) { v ? (cpsr_ |= (1u << 31)) : (cpsr_ &= ~(1u << 31)); }
    void set_flag_z(bool v) { v ? (cpsr_ |= (1u << 30)) : (cpsr_ &= ~(1u << 30)); }
    void set_flag_c(bool v) { v ? (cpsr_ |= (1u << 29)) : (cpsr_ &= ~(1u << 29)); }
    void set_flag_v(bool v) { v ? (cpsr_ |= (1u << 28)) : (cpsr_ &= ~(1u << 28)); }

    void set_thumb_mode(bool enabled)
    {
        enabled ? (cpsr_ |= (1u << 5)) : (cpsr_ &= ~(1u << 5));
    }
};