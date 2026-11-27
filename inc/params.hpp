#pragma once

#include "board.hpp"

#include <algorithm>
#include <array>

template<int Length>
struct pattern_lut {
    static constexpr int pattern_count = [] {
        int count = 1;
        for (int i = 0; i < Length; ++i) {
            count *= 3;
        }
        return count;
    }();

    struct table {
        // Signed one-based weight indices. Zero marks a pattern whose score must be zero.
        std::array<int, pattern_count> entries{};
        int weight_count = 0;
    };

private:
    static constexpr table build() {
        table result{};
        for (int code = 0; code < pattern_count; ++code) {
            int reversed = 0;
            int swapped = 0;
            int reversed_swapped = 0;
            int remaining = code;
            int place = 1;
            for (int i = 0; i < Length; ++i) {
                const int cell = remaining % 3;
                const int opposite = cell == 0 ? 0 : 3 - cell;
                reversed = reversed * 3 + cell;
                swapped += opposite * place;
                reversed_swapped = reversed_swapped * 3 + opposite;
                remaining /= 3;
                place *= 3;
            }

            const int same_color = std::min(code, reversed);
            const int other_color = std::min(swapped, reversed_swapped);
            if (same_color == other_color) {
                continue;
            }

            const int representative = std::min(same_color, other_color);
            if (code == representative) {
                result.entries[code] = ++result.weight_count;
            } else {
                const int sign = same_color < other_color ? 1 : -1;
                result.entries[code] = sign * result.entries[representative];
            }
        }
        return result;
    }

public:
    static constexpr table values = build();
};

using eval_lut = pattern_lut<pattern_length>;
inline constexpr int weight_size = eval_lut::values.weight_count;

class Params {
private:
    std::array<double, weight_size> weight_{};
public:
    // Signed pattern counts from Black's perspective, scaled by two for edge windows.
    using Features = std::array<int, weight_size>;

    static Params mock();
    static void update_features(Features &features, const Board::Views &views);
    ret load(const std::string &fname);
    ret save(const std::string &fname) const;
    // Base-3 digits are 0 for empty, 1 for own, and 2 for opponent.
    double eval(int pattern) const;
    double eval(const Features &features) const;
    // Black's outcome is 1 for a win, 0 for a loss, and 0.5 for a draw.
    void learn(const Features &features, double black_outcome);
};
