#pragma once
#include <array>
#include <atomic>
#include <cstdint>

namespace pg
{
constexpr int kLanes     = 10;
constexpr int kMaxSteps  = 64;
constexpr int kBanks     = 4;
constexpr int kPerBank   = 8;
constexpr int kPatterns  = kBanks * kPerBank;
constexpr int kPageSize  = 16;

// Step length in quarter notes for each resolution choice.
constexpr int kNumResolutions = 13;
inline const char* kResolutionNames[kNumResolutions] = {
    "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64", "1/64T", "1/128" };
inline const double kResolutionBeats[kNumResolutions] = {
    2.0, 4.0 / 3.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625, 1.0 / 24.0, 0.03125 };
constexpr int kDefaultResolution = 6; // 1/16

// Velocity levels: 0 = off, 1 = soft, 2 = medium, 3 = hard
enum Level : uint8_t { Off = 0, Soft = 1, Medium = 2, Hard = 3 };

struct Step
{
    std::atomic<uint8_t> level { Off };
    std::atomic<bool>    flam  { false };
};

struct Pattern
{
    std::array<std::array<Step, kMaxSteps>, kLanes> steps;
    std::atomic<int>  length     { 16 };
    std::atomic<int>  resolution { kDefaultResolution };
    std::atomic<bool> shuffle    { false };
};

// Plain (copyable) snapshot used for copy / paste.
struct PatternData
{
    uint8_t level[kLanes][kMaxSteps] {};
    bool    flam [kLanes][kMaxSteps] {};
    int     length = 16;
    int     resolution = kDefaultResolution;
    bool    shuffle = false;
};

struct Lane
{
    std::atomic<int> note    { 36 };
    std::atomic<int> channel { 10 };
};
} // namespace pg
