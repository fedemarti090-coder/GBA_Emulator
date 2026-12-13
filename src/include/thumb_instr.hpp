#pragma once

#include <cstdint>

class Bus;
class Cpu;

bool execute_thumb_instr(Cpu &cpu, Bus &bus, uint16_t instr);