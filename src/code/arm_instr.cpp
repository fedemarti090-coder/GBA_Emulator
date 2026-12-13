#include "arm_instr.hpp"
#include "bus.hpp"
#include "cpu.hpp"

#include <bit>
#include <iomanip>
#include <iostream>
#include <limits>

namespace
{

    uint32_t ror32(uint32_t val, uint32_t rot)
    {
        rot &= 31u;
        if (rot == 0)
        {
            return val;
        }
        return (val >> rot) | (val << (32u - rot));
    }

    uint32_t shift_value(uint32_t val, uint32_t shift_type, uint32_t amount, bool &carry_out)
    {
        amount &= 31u;
        switch (shift_type)
        {
        case 0:
        { // LSL
            if (amount == 0)
            {
                return val;
            }
            carry_out = ((val >> (32u - amount)) & 1u) != 0;
            return val << amount;
        }
        case 1:
        { // LSR
            if (amount == 0)
            {
                return val;
            }
            carry_out = ((val >> (amount - 1u)) & 1u) != 0;
            return val >> amount;
        }
        case 2:
        { // ASR
            if (amount == 0)
            {
                return val;
            }
            carry_out = ((val >> (amount - 1u)) & 1u) != 0;
            return static_cast<uint32_t>(static_cast<int32_t>(val) >> amount);
        }
        case 3:
        { // ROR
            if (amount == 0)
            {
                return val;
            }
            const uint32_t res = ror32(val, amount);
            carry_out = ((res >> 31u) & 1u) != 0;
            return res;
        }
        default:
            return val;
        }
    }

    void update_logic_flags(Cpu &cpu, uint32_t res, bool carry)
    {
        cpu.set_flag_n(((res >> 31u) & 1u) != 0);
        cpu.set_flag_z(res == 0);
        cpu.set_flag_c(carry);
    }

    void update_add_flags(Cpu &cpu, uint32_t a, uint32_t b, uint32_t res)
    {
        cpu.set_flag_n(((res >> 31u) & 1u) != 0);
        cpu.set_flag_z(res == 0);
        cpu.set_flag_c(res < a);
        const bool overflow = (((a ^ res) & (b ^ res)) >> 31u) != 0;
        cpu.set_flag_v(overflow);
    }

    void update_add_flags_with_carry(Cpu &cpu, uint32_t a, uint32_t b, bool carry_in, uint32_t res)
    {
        const uint64_t sum = static_cast<uint64_t>(a) + b + static_cast<uint64_t>(carry_in);
        const int64_t signed_sum =
            static_cast<int64_t>(std::bit_cast<int32_t>(a)) +
            static_cast<int64_t>(std::bit_cast<int32_t>(b)) +
            static_cast<int64_t>(carry_in);
        cpu.set_flag_n(((res >> 31u) & 1u) != 0);
        cpu.set_flag_z(res == 0);
        cpu.set_flag_c(sum > std::numeric_limits<uint32_t>::max());
        cpu.set_flag_v(signed_sum > std::numeric_limits<int32_t>::max() ||
                       signed_sum < std::numeric_limits<int32_t>::min());
    }

    void update_sub_flags(Cpu &cpu, uint32_t a, uint32_t b, uint32_t res)
    {
        cpu.set_flag_n(((res >> 31u) & 1u) != 0);
        cpu.set_flag_z(res == 0);
        cpu.set_flag_c(a >= b);
        const bool overflow = (((a ^ b) & (a ^ res)) >> 31u) != 0;
        cpu.set_flag_v(overflow);
    }

    void update_sub_flags_with_borrow(Cpu &cpu, uint32_t a, uint32_t b, bool borrow_in, uint32_t res)
    {
        const uint64_t subtrahend = static_cast<uint64_t>(b) + static_cast<uint64_t>(borrow_in);
        const int64_t signed_difference =
            static_cast<int64_t>(std::bit_cast<int32_t>(a)) -
            static_cast<int64_t>(std::bit_cast<int32_t>(b)) -
            static_cast<int64_t>(borrow_in);
        cpu.set_flag_n(((res >> 31u) & 1u) != 0);
        cpu.set_flag_z(res == 0);
        cpu.set_flag_c(static_cast<uint64_t>(a) >= subtrahend);
        cpu.set_flag_v(signed_difference > std::numeric_limits<int32_t>::max() ||
                       signed_difference < std::numeric_limits<int32_t>::min());
    }

} // namespace

bool check_arm_condition(const Cpu &cpu, uint32_t cond)
{
    const bool n = cpu.flag_n();
    const bool z = cpu.flag_z();
    const bool c = cpu.flag_c();
    const bool v = cpu.flag_v();

    switch (cond)
    {
    case 0x0:
        return z; // EQ
    case 0x1:
        return !z; // NE
    case 0x2:
        return c; // CS / HS
    case 0x3:
        return !c; // CC / LO
    case 0x4:
        return n; // MI
    case 0x5:
        return !n; // PL
    case 0x6:
        return v; // VS
    case 0x7:
        return !v; // VC
    case 0x8:
        return c && !z; // HI
    case 0x9:
        return !c || z; // LS
    case 0xA:
        return n == v; // GE
    case 0xB:
        return n != v; // LT
    case 0xC:
        return !z && (n == v); // GT
    case 0xD:
        return z || (n != v); // LE
    case 0xE:
        return true; // AL
    default:
        return false; // NV (riservato / non eseguire)
    }
}

bool execute_arm_instr(Cpu &cpu, Bus &bus, uint32_t instr)
{
    const uint32_t cond = (instr >> 28) & 0xF;
    if (!check_arm_condition(cpu, cond))
    {
        return true;
    }

    if ((instr & 0x0FFFFFF0u) == 0x012FFF10u)
    {
        return exec_arm_bx(cpu, instr);
    }

    if ((instr & 0x0F000000u) == 0x0F000000u)
    {
        const uint32_t swi = instr & 0x00FFFFFFu;
        if (swi == 0x05u)
        {
            bus.wait_for_vblank();
            return true;
        }
        std::cerr << "ARM SWI non gestita: 0x" << std::hex << swi
                  << " @ PC=0x" << (cpu.pc() - 4u) << std::dec << "\n";
        return false;
    }

    const uint32_t group = (instr >> 25) & 0x7;
    switch (group)
    {
    case 0x0:
    case 0x1:
        return exec_arm_data_processing(cpu, instr);
    case 0x2:
    case 0x3:
        return exec_arm_single_transfer(cpu, bus, instr);
    case 0x4:
        return exec_arm_block_transfer(cpu, bus, instr);
    case 0x5:
        exec_arm_branch(cpu, instr);
        return true;
    default:
        std::cerr << "ARM non gestito: 0x" << std::hex << std::setw(8) << std::setfill('0')
                  << instr << " @ PC=0x" << (cpu.pc() - 4) << std::dec << "\n";
        return false;
    }
}

void exec_arm_branch(Cpu &cpu, uint32_t instr)
{
    const bool link = ((instr >> 24) & 0x1) != 0;
    uint32_t imm24 = instr & 0x00FFFFFFu;
    if ((imm24 & 0x00800000u) != 0)
    {
        imm24 |= 0xFF000000u;
    }
    const int32_t offset = static_cast<int32_t>(imm24) << 2;

    if (link)
    {
        cpu.reg_ref(14) = cpu.pc();
    }

    const uint32_t fetched_pc = (cpu.pc() - 4) + 8;
    cpu.reg_ref(15) = static_cast<uint32_t>(static_cast<int32_t>(fetched_pc) + offset);
}

bool exec_arm_bx(Cpu &cpu, uint32_t instr)
{
    const uint32_t rn = instr & 0xF;
    const uint32_t target = (rn == 15) ? ((cpu.pc() - 4) + 8) : cpu.reg_val(rn);
    const bool thumb = (target & 1u) != 0;

    cpu.set_thumb_mode(thumb);
    cpu.reg_ref(15) = target & ~1u;
    return true;
}

bool exec_arm_data_processing(Cpu &cpu, uint32_t instr)
{
    const bool imm_op = ((instr >> 25) & 0x1) != 0;
    const uint32_t opcode = (instr >> 21) & 0xF;
    const bool set_cond = ((instr >> 20) & 0x1) != 0;
    const uint32_t rn = (instr >> 16) & 0xF;
    const uint32_t rd = (instr >> 12) & 0xF;

    uint32_t op1 = (rn == 15) ? ((cpu.pc() - 4) + 8) : cpu.reg_val(rn);
    const bool carry_in = cpu.flag_c();
    bool carry = carry_in;
    uint32_t op2 = 0;

    if (imm_op)
    {
        const uint32_t imm8 = instr & 0xFFu;
        const uint32_t rot = ((instr >> 8) & 0xFu) * 2u;
        op2 = ror32(imm8, rot);
        if (rot != 0)
        {
            carry = ((op2 >> 31u) & 1u) != 0;
        }
    }
    else
    {
        const uint32_t rm = instr & 0xFu;
        const uint32_t shift_type = (instr >> 5) & 0x3u;
        const uint32_t shift_amt = (instr >> 7) & 0x1Fu;
        const uint32_t rm_val = (rm == 15) ? ((cpu.pc() - 4) + 8) : cpu.reg_val(rm);
        op2 = shift_value(rm_val, shift_type, shift_amt, carry);
    }

    uint32_t res = 0;
    bool write_rd = true;

    switch (opcode)
    {
    case 0x0: // AND
        res = op1 & op2;
        if (set_cond)
            update_logic_flags(cpu, res, carry);
        break;
    case 0x1: // EOR
        res = op1 ^ op2;
        if (set_cond)
            update_logic_flags(cpu, res, carry);
        break;
    case 0x2: // SUB
        res = op1 - op2;
        if (set_cond)
            update_sub_flags(cpu, op1, op2, res);
        break;
    case 0x3: // RSB
        res = op2 - op1;
        if (set_cond)
            update_sub_flags(cpu, op2, op1, res);
        break;
    case 0x4: // ADD
        res = op1 + op2;
        if (set_cond)
            update_add_flags(cpu, op1, op2, res);
        break;
    case 0x5: // ADC
        res = op1 + op2 + static_cast<uint32_t>(carry_in);
        if (set_cond)
            update_add_flags_with_carry(cpu, op1, op2, carry_in, res);
        break;
    case 0x6: // SBC
    {
        const bool borrow_in = !carry_in;
        res = op1 - op2 - static_cast<uint32_t>(borrow_in);
        if (set_cond)
            update_sub_flags_with_borrow(cpu, op1, op2, borrow_in, res);
        break;
    }
    case 0x7: // RSC
    {
        const bool borrow_in = !carry_in;
        res = op2 - op1 - static_cast<uint32_t>(borrow_in);
        if (set_cond)
            update_sub_flags_with_borrow(cpu, op2, op1, borrow_in, res);
        break;
    }
    case 0x8: // TST
        res = op1 & op2;
        write_rd = false;
        update_logic_flags(cpu, res, carry);
        break;
    case 0x9: // TEQ
        res = op1 ^ op2;
        write_rd = false;
        update_logic_flags(cpu, res, carry);
        break;
    case 0xA: // CMP
        res = op1 - op2;
        write_rd = false;
        update_sub_flags(cpu, op1, op2, res);
        break;
    case 0xB: // CMN
        res = op1 + op2;
        write_rd = false;
        update_add_flags(cpu, op1, op2, res);
        break;
    case 0xC: // ORR
        res = op1 | op2;
        if (set_cond)
            update_logic_flags(cpu, res, carry);
        break;
    case 0xD: // MOV
        res = op2;
        if (set_cond)
            update_logic_flags(cpu, res, carry);
        break;
    case 0xE: // BIC
        res = op1 & ~op2;
        if (set_cond)
            update_logic_flags(cpu, res, carry);
        break;
    case 0xF: // MVN
        res = ~op2;
        if (set_cond)
            update_logic_flags(cpu, res, carry);
        break;
    default:
        std::cerr << "ALU opcode non gestito: 0x" << std::hex << opcode << std::dec << "\n";
        return false;
    }

    if (write_rd)
    {
        cpu.reg_ref(static_cast<int>(rd)) = res;
    }
    return true;
}

bool exec_arm_single_transfer(Cpu &cpu, Bus &bus, uint32_t instr)
{
    const bool imm_offset = ((instr >> 25) & 0x1) == 0;
    const bool pre_index = ((instr >> 24) & 0x1) != 0;
    const bool up = ((instr >> 23) & 0x1) != 0;
    const bool byte_xfer = ((instr >> 22) & 0x1) != 0;
    const bool writeback = ((instr >> 21) & 0x1) != 0;
    const bool load = ((instr >> 20) & 0x1) != 0;
    const uint32_t rn = (instr >> 16) & 0xF;
    const uint32_t rd = (instr >> 12) & 0xF;

    uint32_t offset = 0;
    if (imm_offset)
    {
        offset = instr & 0xFFFu;
    }
    else
    {
        const uint32_t rm = instr & 0xFu;
        const uint32_t shift_type = (instr >> 5) & 0x3u;
        const uint32_t shift_amt = (instr >> 7) & 0x1Fu;
        bool unused_carry = false;
        offset = shift_value(cpu.reg_val(static_cast<int>(rm)), shift_type, shift_amt, unused_carry);
    }

    const uint32_t base = (rn == 15) ? ((cpu.pc() - 4) + 8) : cpu.reg_val(static_cast<int>(rn));
    const uint32_t signed_off = up ? offset : static_cast<uint32_t>(-static_cast<int32_t>(offset));
    const uint32_t addr = pre_index ? (base + signed_off) : base;

    if (load)
    {
        cpu.reg_ref(static_cast<int>(rd)) = byte_xfer ? bus.read8(addr) : bus.read32(addr);
    }
    else
    {
        if (byte_xfer)
        {
            bus.write8(addr, static_cast<uint8_t>(cpu.reg_val(static_cast<int>(rd)) & 0xFFu));
        }
        else
        {
            bus.write32(addr, cpu.reg_val(static_cast<int>(rd)));
        }
    }

    if (!pre_index)
    {
        cpu.reg_ref(static_cast<int>(rn)) = base + signed_off;
    }
    else if (writeback && (!load || rn != rd))
    {
        cpu.reg_ref(static_cast<int>(rn)) = addr;
    }

    return true;
}

bool exec_arm_block_transfer(Cpu &cpu, Bus &bus, uint32_t instr)
{
    const bool pre_index = ((instr >> 24) & 0x1) != 0;
    const bool up = ((instr >> 23) & 0x1) != 0;
    const bool writeback = ((instr >> 21) & 0x1) != 0;
    const bool load = ((instr >> 20) & 0x1) != 0;
    const uint32_t rn = (instr >> 16) & 0xF;
    const uint32_t reg_list = instr & 0xFFFFu;

    int count = 0;
    for (int i = 0; i < 16; ++i)
    {
        if (((reg_list >> i) & 1u) != 0)
        {
            ++count;
        }
    }

    const uint32_t base = cpu.reg_val(static_cast<int>(rn));
    const uint32_t total_bytes = static_cast<uint32_t>(count) * 4u;

    uint32_t current_addr = 0;
    uint32_t final_base = base;

    if (up)
    {
        current_addr = pre_index ? (base + 4u) : base;
        final_base = base + total_bytes;
    }
    else
    {
        current_addr = pre_index ? (base - total_bytes) : (base - total_bytes + 4u);
        final_base = base - total_bytes;
    }

    for (int i = 0; i < 16; ++i)
    {
        if (((reg_list >> i) & 1u) != 0)
        {
            if (load)
            {
                cpu.reg_ref(i) = bus.read32(current_addr);
            }
            else
            {
                const uint32_t val = (i == 15) ? ((cpu.pc() - 4) + 12u) : cpu.reg_val(i);
                bus.write32(current_addr, val);
            }
            current_addr += 4u;
        }
    }

    if (writeback && !(load && ((reg_list >> rn) & 1u) != 0))
    {
        cpu.reg_ref(static_cast<int>(rn)) = final_base;
    }

    return true;
}