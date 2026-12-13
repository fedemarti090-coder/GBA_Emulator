#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

class Bus;

inline constexpr uint32_t GbaScreenWidth = 240;
inline constexpr uint32_t GbaScreenHeight = 160;
inline constexpr size_t GbaScreenPixels = GbaScreenWidth * GbaScreenHeight;
using Mode3Frame = std::array<uint32_t, GbaScreenPixels>;

bool read_mode3_frame(const Bus &bus, Mode3Frame &frame);
bool save_mode3_ppm(const Bus &bus, const std::string &path);
