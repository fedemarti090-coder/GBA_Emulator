#include "thumb_instr.hpp"
#include "arm_instr.hpp"
#include "bus.hpp"
#include "cpu.hpp"

#include <iomanip>
#include <iostream>

namespace
{

    bool exec_thumb_shift_add_sub(Cpu &cpu, uint16_t instr)
    {
        const uint32_t group_op = (instr >> 11) & 0x3;
        const uint32_t rd = instr & 0x7;
        const uint32_t rs = (instr >> 3) & 0x7;
        const uint32_t rs_val = cpu.reg_val(static_cast<int>(rs));

        if (group_op < 3)
        {
            const uint32_t imm5 = (instr >> 6) & 0x1F;
            uint32_t res = 0;
            bool carry = cpu.flag_c();

            if (group_op == 0)
            { // LSL Rd, Rs, #imm5
                if (imm5 == 0)
                {
                    res = rs_val;
                }
                else
                {
                    carry = ((rs_val >> (32u - imm5)) & 1u) != 0;
                    res = rs_val << imm5;
                }
            }
            else if (group_op == 1)
            { // LSR Rd, Rs, #imm5
                if (imm5 == 0)
                {
                    carry = ((rs_val >> 31u) & 1u) != 0;
                    res = 0;
                }
                else
                {
                    carry = ((rs_val >> (imm5 - 1u)) & 1u) != 0;
                    res = rs_val >> imm5;
                }
            }
            else
            { // ASR Rd, Rs, #imm5
                if (imm5 == 0)
                {
                    carry = ((rs_val >> 31u) & 1u) != 0;
                    res = carry ? 0xFFFFFFFFu : 0u;
                }
                else
                {
                    carry = ((rs_val >> (imm5 - 1u)) & 1u) != 0;
                    res = static_cast<uint32_t>(static_cast<int32_t>(rs_val) >> imm5);
                }
            }

            cpu.reg_ref(static_cast<int>(rd)) = res;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c(carry);
            return true;
        }

        const bool is_sub = ((instr >> 9) & 0x1) != 0;
        const bool is_reg = ((instr >> 10) & 0x1) == 0;
        const uint32_t op2 = is_reg ? cpu.reg_val(static_cast<int>((instr >> 6) & 0x7))
                                    : ((instr >> 6) & 0x7);

        const uint32_t res = is_sub ? (rs_val - op2) : (rs_val + op2);
        cpu.reg_ref(static_cast<int>(rd)) = res;
        cpu.set_flag_n(((res >> 31u) & 1u) != 0);
        cpu.set_flag_z(res == 0);

        if (is_sub)
        {
            cpu.set_flag_c(rs_val >= op2);
            cpu.set_flag_v((((rs_val ^ op2) & (rs_val ^ res)) >> 31u) != 0);
        }
        else
        {
            cpu.set_flag_c(res < rs_val);
            cpu.set_flag_v((((rs_val ^ res) & (op2 ^ res)) >> 31u) != 0);
        }
        return true;
    }

    bool exec_thumb_imm_ops(Cpu &cpu, uint16_t instr)
    {
        const uint32_t op = (instr >> 11) & 0x3;
        const uint32_t rd = (instr >> 8) & 0x7;
        const uint32_t imm8 = instr & 0xFFu;
        const uint32_t val = cpu.reg_val(static_cast<int>(rd));

        switch (op)
        {
        case 0:
        { // MOV Rd, #imm8
            cpu.reg_ref(static_cast<int>(rd)) = imm8;
            cpu.set_flag_n(false);
            cpu.set_flag_z(imm8 == 0);
            return true;
        }
        case 1:
        { // CMP Rd, #imm8
            const uint32_t res = val - imm8;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c(val >= imm8);
            cpu.set_flag_v((((val ^ imm8) & (val ^ res)) >> 31u) != 0);
            return true;
        }
        case 2:
        { // ADD Rd, #imm8
            const uint32_t res = val + imm8;
            cpu.reg_ref(static_cast<int>(rd)) = res;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c(res < val);
            cpu.set_flag_v((((val ^ res) & (imm8 ^ res)) >> 31u) != 0);
            return true;
        }
        case 3:
        { // SUB Rd, #imm8
            const uint32_t res = val - imm8;
            cpu.reg_ref(static_cast<int>(rd)) = res;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c(val >= imm8);
            cpu.set_flag_v((((val ^ imm8) & (val ^ res)) >> 31u) != 0);
            return true;
        }
        default:
            return false;
        }
    }

    bool exec_thumb_alu_reg(Cpu &cpu, uint16_t instr)
    {
        const uint32_t op = (instr >> 6) & 0xF;
        const uint32_t rs = (instr >> 3) & 0x7;
        const uint32_t rd = instr & 0x7;

        const uint32_t a = cpu.reg_val(static_cast<int>(rd));
        const uint32_t b = cpu.reg_val(static_cast<int>(rs));
        uint32_t res = 0;
        bool write_rd = true;

        switch (op)
        {
        case 0x0: // AND
            res = a & b;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            break;
        case 0x1: // EOR
            res = a ^ b;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            break;
        case 0x2: // LSL
        case 0x3: // LSR
        case 0x4: // ASR
        case 0x7: // ROR
        {
            const uint32_t amount = b & 0xFFu;
            bool carry = cpu.flag_c();
            if (amount != 0)
            {
                if (op == 0x2)
                {
                    if (amount < 32)
                    {
                        carry = ((a >> (32u - amount)) & 1u) != 0;
                        res = a << amount;
                    }
                    else
                    {
                        carry = amount == 32 && (a & 1u) != 0;
                    }
                }
                else if (op == 0x3)
                {
                    if (amount < 32)
                    {
                        carry = ((a >> (amount - 1u)) & 1u) != 0;
                        res = a >> amount;
                    }
                    else
                    {
                        carry = amount == 32 && ((a >> 31u) & 1u) != 0;
                    }
                }
                else if (op == 0x4)
                {
                    if (amount < 32)
                    {
                        carry = ((a >> (amount - 1u)) & 1u) != 0;
                        res = static_cast<uint32_t>(static_cast<int32_t>(a) >> amount);
                    }
                    else
                    {
                        carry = ((a >> 31u) & 1u) != 0;
                        res = carry ? 0xFFFFFFFFu : 0u;
                    }
                }
                else
                {
                    const uint32_t rotate = amount & 31u;
                    res = rotate == 0 ? a : ((a >> rotate) | (a << (32u - rotate)));
                    carry = ((res >> 31u) & 1u) != 0;
                }
            }
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c(carry);
            break;
        }
        case 0x5: // ADC
        {
            const uint32_t carry_in = cpu.flag_c() ? 1u : 0u;
            const uint64_t wide = static_cast<uint64_t>(a) + b + carry_in;
            res = static_cast<uint32_t>(wide);
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c((wide >> 32u) != 0);
            cpu.set_flag_v((((~(a ^ b)) & (a ^ res)) >> 31u) != 0);
            break;
        }
        case 0x6: // SBC
        {
            const uint32_t borrow = cpu.flag_c() ? 0u : 1u;
            const uint64_t subtrahend = static_cast<uint64_t>(b) + borrow;
            res = a - static_cast<uint32_t>(subtrahend);
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c(static_cast<uint64_t>(a) >= subtrahend);
            cpu.set_flag_v((((a ^ static_cast<uint32_t>(subtrahend)) & (a ^ res)) >> 31u) != 0);
            break;
        }
        case 0x8: // TST
            res = a & b;
            write_rd = false;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            break;
        case 0x9: // NEG (-Rs)
            res = 0u - b;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c(0u >= b);
            cpu.set_flag_v((((0u ^ b) & (0u ^ res)) >> 31u) != 0);
            break;
        case 0xA: // CMP
            res = a - b;
            write_rd = false;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c(a >= b);
            cpu.set_flag_v((((a ^ b) & (a ^ res)) >> 31u) != 0);
            break;
        case 0xB: // CMN
        {
            const uint64_t wide = static_cast<uint64_t>(a) + b;
            res = static_cast<uint32_t>(wide);
            write_rd = false;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c((wide >> 32u) != 0);
            cpu.set_flag_v((((~(a ^ b)) & (a ^ res)) >> 31u) != 0);
            break;
        }
        case 0xC: // ORR
            res = a | b;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            break;
        case 0xD: // MUL
            res = a * b;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            break;
        case 0xE: // BIC
            res = a & ~b;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            break;
        case 0xF: // MVN
            res = ~b;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            break;
        default:
            std::cerr << "[RunTime] Thumb ALU op non gestito: 0x" << std::hex << op
                      << " @ PC=0x" << (cpu.pc() - 2u) << std::dec << "\n";
            return false;
        }

        if (write_rd)
        {
            cpu.reg_ref(static_cast<int>(rd)) = res;
        }
        return true;
    }

    bool exec_thumb_hi_reg_bx(Cpu &cpu, uint16_t instr)
    {
        const uint32_t op = (instr >> 8) & 0x3;
        const bool h1 = ((instr >> 7) & 0x1) != 0;
        const bool h2 = ((instr >> 6) & 0x1) != 0;
        const uint32_t hs = ((instr >> 3) & 0x7) + (h2 ? 8u : 0u);
        const uint32_t hd = (instr & 0x7) + (h1 ? 8u : 0u);

        const uint32_t src = (hs == 15) ? ((cpu.pc() - 2u) + 4u) : cpu.reg_val(static_cast<int>(hs));

        if (op == 3)
        { // BX Hs
            cpu.set_thumb_mode((src & 1u) != 0);
            cpu.reg_ref(15) = src & ~1u;
            return true;
        }

        const uint32_t dst = (hd == 15) ? ((cpu.pc() - 2u) + 4u) : cpu.reg_val(static_cast<int>(hd));

        if (op == 0)
        { // ADD Hd, Hs
            const uint32_t res = dst + src;
            cpu.reg_ref(static_cast<int>(hd)) = (hd == 15) ? (res & ~1u) : res;
            return true;
        }
        if (op == 1)
        { // CMP Hd, Hs
            const uint32_t res = dst - src;
            cpu.set_flag_n(((res >> 31u) & 1u) != 0);
            cpu.set_flag_z(res == 0);
            cpu.set_flag_c(dst >= src);
            cpu.set_flag_v((((dst ^ src) & (dst ^ res)) >> 31u) != 0);
            return true;
        }
        // op == 2: MOV Hd, Hs
        cpu.reg_ref(static_cast<int>(hd)) = (hd == 15) ? (src & ~1u) : src;
        return true;
    }

    bool exec_thumb_ldr_pc(Cpu &cpu, Bus &bus, uint16_t instr)
    {
        const uint32_t rd = (instr >> 8) & 0x7;
        const uint32_t imm8 = instr & 0xFFu;
        const uint32_t pc_aligned = ((cpu.pc() - 2u) + 4u) & ~3u;
        const uint32_t addr = pc_aligned + (imm8 * 4u);
        cpu.reg_ref(static_cast<int>(rd)) = bus.read32(addr);
        return true;
    }

    bool exec_thumb_ls_imm(Cpu &cpu, Bus &bus, uint16_t instr)
    {
        const uint32_t b = (instr >> 12) & 0x1;
        const uint32_t l = (instr >> 11) & 0x1;
        const uint32_t offset5 = (instr >> 6) & 0x1F;
        const uint32_t rb = (instr >> 3) & 0x7;
        const uint32_t rd = instr & 0x7;

        const uint32_t base = cpu.reg_val(static_cast<int>(rb));
        const uint32_t addr = b ? (base + offset5) : (base + offset5 * 4u);

        if (l)
        {
            cpu.reg_ref(static_cast<int>(rd)) = b ? bus.read8(addr) : bus.read32(addr);
        }
        else
        {
            if (b)
            {
                bus.write8(addr, static_cast<uint8_t>(cpu.reg_val(static_cast<int>(rd)) & 0xFFu));
            }
            else
            {
                bus.write32(addr, cpu.reg_val(static_cast<int>(rd)));
            }
        }
        return true;
    }

    bool exec_thumb_ls_reg(Cpu &cpu, Bus &bus, uint16_t instr)
    {
        const uint32_t op = (instr >> 9) & 0x7u;
        const uint32_t ro = (instr >> 6) & 0x7u;
        const uint32_t rb = (instr >> 3) & 0x7u;
        const uint32_t rd = instr & 0x7u;
        const uint32_t addr = cpu.reg_val(static_cast<int>(rb)) +
                              cpu.reg_val(static_cast<int>(ro));

        switch (op)
        {
        case 0:
            bus.write32(addr, cpu.reg_val(static_cast<int>(rd)));
            break;
        case 1:
            bus.write16(addr, static_cast<uint16_t>(cpu.reg_val(static_cast<int>(rd))));
            break;
        case 2:
            bus.write8(addr, static_cast<uint8_t>(cpu.reg_val(static_cast<int>(rd))));
            break;
        case 3:
            cpu.reg_ref(static_cast<int>(rd)) =
                static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(bus.read8(addr))));
            break;
        case 4:
            cpu.reg_ref(static_cast<int>(rd)) = bus.read32(addr);
            break;
        case 5:
            cpu.reg_ref(static_cast<int>(rd)) = bus.read16(addr);
            break;
        case 6:
            cpu.reg_ref(static_cast<int>(rd)) = bus.read8(addr);
            break;
        case 7:
            cpu.reg_ref(static_cast<int>(rd)) =
                static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(bus.read16(addr))));
            break;
        }
        return true;
    }

    bool exec_thumb_ls_sp_relative(Cpu &cpu, Bus &bus, uint16_t instr)
    {
        const bool load = ((instr >> 11) & 0x1u) != 0;
        const uint32_t rd = (instr >> 8) & 0x7u;
        const uint32_t addr = cpu.sp() + ((instr & 0xFFu) * 4u);

        if (load)
        {
            cpu.reg_ref(static_cast<int>(rd)) = bus.read32(addr);
        }
        else
        {
            bus.write32(addr, cpu.reg_val(static_cast<int>(rd)));
        }
        return true;
    }

    bool exec_thumb_add_pc_sp(Cpu &cpu, uint16_t instr)
    {
        const uint32_t rd = (instr >> 8) & 0x7u;
        const uint32_t base = ((instr >> 11) & 0x1u) != 0
                                  ? cpu.sp()
                                  : (((cpu.pc() - 2u) + 4u) & ~3u);
        cpu.reg_ref(static_cast<int>(rd)) = base + ((instr & 0xFFu) * 4u);
        return true;
    }

    bool exec_thumb_ls_halfword(Cpu &cpu, Bus &bus, uint16_t instr)
    {
        const bool load = ((instr >> 11) & 0x1u) != 0;
        const uint32_t offset = ((instr >> 6) & 0x1Fu) * 2u;
        const uint32_t rb = (instr >> 3) & 0x7u;
        const uint32_t rd = instr & 0x7u;
        const uint32_t addr = cpu.reg_val(static_cast<int>(rb)) + offset;

        if (load)
        {
            cpu.reg_ref(static_cast<int>(rd)) = bus.read16(addr);
        }
        else
        {
            bus.write16(addr, static_cast<uint16_t>(cpu.reg_val(static_cast<int>(rd))));
        }
        return true;
    }

    bool exec_thumb_push_pop(Cpu &cpu, Bus &bus, uint16_t instr)
    {
        const bool load = ((instr >> 11) & 0x1) != 0;
        const bool pcar_lr = ((instr >> 8) & 0x1) != 0;
        const uint32_t rlist = instr & 0xFFu;

        int count = 0;
        for (int i = 0; i < 8; ++i)
        {
            if (((rlist >> i) & 1u) != 0)
                ++count;
        }
        if (pcar_lr)
            ++count;

        uint32_t sp = cpu.sp();
        if (!load)
        {
            sp -= static_cast<uint32_t>(count) * 4u;
            uint32_t addr = sp;
            for (int i = 0; i < 8; ++i)
            {
                if (((rlist >> i) & 1u) != 0)
                {
                    bus.write32(addr, cpu.reg_val(i));
                    addr += 4u;
                }
            }
            if (pcar_lr)
            {
                bus.write32(addr, cpu.lr());
            }
            cpu.reg_ref(13) = sp;
        }
        else
        {
            uint32_t addr = sp;
            for (int i = 0; i < 8; ++i)
            {
                if (((rlist >> i) & 1u) != 0)
                {
                    cpu.reg_ref(i) = bus.read32(addr);
                    addr += 4u;
                }
            }
            if (pcar_lr)
            {
                const uint32_t val = bus.read32(addr);
                cpu.set_thumb_mode((val & 1u) != 0);
                cpu.reg_ref(15) = val & ~1u;
            }
            cpu.reg_ref(13) = sp + static_cast<uint32_t>(count) * 4u;
        }
        return true;
    }

    bool exec_thumb_adjust_sp(Cpu &cpu, uint16_t instr)
    {
        const uint32_t offset = (instr & 0x7Fu) * 4u;
        const bool subtract = ((instr >> 7) & 0x1u) != 0;
        cpu.reg_ref(13) = subtract ? cpu.sp() - offset : cpu.sp() + offset;
        return true;
    }

    bool exec_thumb_cond_branch(Cpu &cpu, uint16_t instr)
    {
        const uint32_t cond = (instr >> 8) & 0xF;
        if (!check_arm_condition(cpu, cond))
        {
            return true;
        }
        int32_t offset = static_cast<int8_t>(instr & 0xFFu);
        offset <<= 1;
        const uint32_t fetched_pc = (cpu.pc() - 2u) + 4u;
        cpu.reg_ref(15) = static_cast<uint32_t>(static_cast<int32_t>(fetched_pc) + offset);
        return true;
    }

    bool exec_thumb_uncond_branch(Cpu &cpu, uint16_t instr)
    {
        uint32_t imm11 = instr & 0x7FFu;
        if ((imm11 & 0x400u) != 0)
        {
            imm11 |= 0xFFFFF800u;
        }
        const int32_t offset = static_cast<int32_t>(imm11) << 1;
        const uint32_t fetched_pc = (cpu.pc() - 2u) + 4u;
        cpu.reg_ref(15) = static_cast<uint32_t>(static_cast<int32_t>(fetched_pc) + offset);
        return true;
    }

    bool exec_thumb_bl_prefix(Cpu &cpu, uint16_t instr)
    {
        uint32_t imm11 = instr & 0x7FFu;
        if ((imm11 & 0x400u) != 0)
        {
            imm11 |= 0xFFFFF800u;
        }
        const uint32_t fetched_pc = (cpu.pc() - 2u) + 4u;
        cpu.reg_ref(14) = static_cast<uint32_t>(static_cast<int32_t>(fetched_pc) + (static_cast<int32_t>(imm11) << 12));
        return true;
    }

    bool exec_thumb_bl_suffix(Cpu &cpu, uint16_t instr)
    {
        const uint32_t imm11 = instr & 0x7FFu;
        const uint32_t next_instr_addr = cpu.pc();
        const uint32_t target = cpu.lr() + (imm11 << 1);
        cpu.reg_ref(14) = next_instr_addr | 1u;
        cpu.reg_ref(15) = target & ~1u;
        return true;
    }

    bool exec_thumb_ldm_stm(Cpu &cpu, Bus &bus, uint16_t instr)
    {
        const bool load = ((instr >> 11) & 0x1) != 0;
        const int rb = static_cast<int>((instr >> 8) & 0x7);
        const uint32_t rlist = instr & 0xFFu;

        uint32_t addr = cpu.reg_val(rb);
        int count = 0;

        for (int i = 0; i < 8; ++i)
        {
            if (((rlist >> i) & 1u) != 0)
            {
                if (load)
                {
                    cpu.reg_ref(i) = bus.read32(addr);
                }
                else
                {
                    bus.write32(addr, cpu.reg_val(i));
                }
                addr += 4u;
                ++count;
            }
        }

        if (!(load && (((rlist >> rb) & 1u) != 0)) && count > 0)
        {
            cpu.reg_ref(rb) = addr;
        }
        return true;
    }
} // namespace

bool execute_thumb_instr(Cpu &cpu, Bus &bus, uint16_t instr)
{
    if ((instr >> 13) == 0b000)
    {
        return exec_thumb_shift_add_sub(cpu, instr);
    }
    if ((instr >> 13) == 0b001)
    {
        return exec_thumb_imm_ops(cpu, instr);
    }
    if ((instr >> 10) == 0b010000)
    {
        return exec_thumb_alu_reg(cpu, instr);
    }
    if ((instr >> 10) == 0b010001)
    {
        return exec_thumb_hi_reg_bx(cpu, instr);
    }
    if ((instr >> 11) == 0b01001)
    {
        return exec_thumb_ldr_pc(cpu, bus, instr);
    }
    if ((instr >> 12) == 0b0101)
    {
        return exec_thumb_ls_reg(cpu, bus, instr);
    }
    if (((instr >> 13) == 0b011) || ((instr >> 12) == 0b1000))
    {
        return (instr >> 12) == 0b1000 ? exec_thumb_ls_halfword(cpu, bus, instr)
                                       : exec_thumb_ls_imm(cpu, bus, instr);
    }
    if ((instr >> 12) == 0b1001)
    {
        return exec_thumb_ls_sp_relative(cpu, bus, instr);
    }
    if ((instr >> 12) == 0b1010)
    {
        return exec_thumb_add_pc_sp(cpu, instr);
    }
    if ((instr & 0xF600u) == 0xB400u)
    {
        return exec_thumb_push_pop(cpu, bus, instr);
    }
    if ((instr & 0xFF00u) == 0xB000u)
    {
        return exec_thumb_adjust_sp(cpu, instr);
    }
    if ((instr >> 12) == 0b1101 && ((instr >> 8) & 0xF) < 0xE)
    {
        return exec_thumb_cond_branch(cpu, instr);
    }
    if ((instr >> 11) == 0b11100)
    {
        return exec_thumb_uncond_branch(cpu, instr);
    }
    if ((instr >> 11) == 0b11110)
    {
        return exec_thumb_bl_prefix(cpu, instr);
    }
    if ((instr >> 11) == 0b11111)
    {
        return exec_thumb_bl_suffix(cpu, instr);
    }
    if ((instr >> 8) == 0b11011111)
    {
        const uint32_t swi = instr & 0xFFu;
        if (swi == 0x05u)
        {
            bus.wait_for_vblank();
            return true;
        }
        std::cerr << "[RunTime] Thumb SWI non gestita: 0x" << std::hex << swi
                  << " @ PC=0x" << (cpu.pc() - 2u) << std::dec << "\n";
        return false;
    }
    if ((instr >> 12) == 0b1100)
    {
        return exec_thumb_ldm_stm(cpu, bus, instr);
    }

    std::cerr << "[RunTime] Thumb non gestito: 0x" << std::hex << std::setw(4) << std::setfill('0')
              << instr << " @ PC=0x" << (cpu.pc() - 2u) << std::dec << "\n";
    return false;
}