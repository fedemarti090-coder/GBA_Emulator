#pragma once

#include <cstdint>

class Bus;
class Cpu;

bool execute_arm_instr(Cpu& cpu, Bus& bus, uint32_t instr);

bool check_arm_condition(const Cpu& cpu, uint32_t cond);
void exec_arm_branch(Cpu& cpu, uint32_t instr);
bool exec_arm_bx(Cpu& cpu, uint32_t instr);
bool exec_arm_data_processing(Cpu& cpu, uint32_t instr);
bool exec_arm_single_transfer(Cpu& cpu, Bus& bus, uint32_t instr);
bool exec_arm_block_transfer(Cpu& cpu, Bus& bus, uint32_t instr);