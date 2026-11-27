#pragma once

#include <cstdint>
#include <cassert>
#include <string>
#include <random>

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;

inline constexpr int pattern_length = 7;
inline constexpr int win_length = 5;

enum class ret {
    Okay,
    Failed,
};

namespace {
    inline void msgAssert(bool cond, const std::string &msg){
        if(!cond){
            fprintf(stderr,"Assert Failed: %s\n", msg.c_str());
            std::abort();
        }
    }
}

#ifndef NDEBUG
#define ASSERT(cond, msg) msgAssert(cond, msg)
#else
#define ASSERT(cond, msg) (void)0
#endif


#define TODO() msgAssert(0, "not impl yet")

inline bool flip_a_coin() {
    static std::mt19937 rng{std::random_device{}()};
    return rng() % 2;
}
