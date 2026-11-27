#include "game.hpp"

#include <array>
#include <fstream>

ret Params::load(const std::string &fname) {
    std::ifstream file(fname);
    decltype(weight_) loaded{};
    for (auto &weight : loaded) {
        if (!(file >> weight)) {
            return ret::Failed;
        }
    }
    file >> std::ws;
    if (!file.eof() || file.bad()) {
        return ret::Failed;
    }

    weight_ = loaded;
    return ret::Okay;
}

double Params::eval(int pattern) const {
    const int entry = eval_lut::values.entries[pattern];
    if (entry == 0) {
        return 0;
    }
    return entry > 0 ? weight_[entry - 1] : -weight_[-entry - 1];
}

Game::Scores Game::eval_delta(const Board::Views &views) const {
    // A boundary (3) represents an opponent in both perspectives.
    constexpr int first_view[] = {0, 1, 2, 2};
    constexpr int second_view[] = {0, 2, 1, 2};
    constexpr auto places = [] {
        std::array<int, pattern_length> values{};
        values.back() = 1;
        for (int i = pattern_length - 2; i >= 0; --i) {
            values[i] = 3 * values[i + 1];
        }
        return values;
    }();

    const auto &first = player_for(false).params();
    const auto &second = player_for(true).params();
    Scores delta{};
    for (const auto &view : views) {
        int before_first = 0;
        int before_second = 0;
        for (int cell : view.before.first<pattern_length - 1>()) {
            before_first = before_first * 3 + first_view[cell];
            before_second = before_second * 3 + second_view[cell];
        }

        const int old_cell = view.before[view.offset];
        const int new_cell = view.after[view.offset];
        int first_change = (first_view[new_cell] - first_view[old_cell]) * places[view.offset];
        int second_change = (second_view[new_cell] - second_view[old_cell]) * places[view.offset];
        for (int cell : view.before.subspan(pattern_length - 1)) {
            // Drop the leading ternary digit as the incoming cell is appended.
            before_first = (before_first * 3 + first_view[cell]) % eval_lut::pattern_count;
            before_second = (before_second * 3 + second_view[cell]) % eval_lut::pattern_count;
            const int after_first = before_first + first_change;
            const int after_second = before_second + second_change;
            delta[0] += ((first.eval(after_first) - first.eval(before_first)) -
                         (first.eval(after_second) - first.eval(before_second))) * 0.5;
            delta[1] += ((second.eval(after_second) - second.eval(before_second)) -
                         (second.eval(after_first) - second.eval(before_first))) * 0.5;

            // The changed cell moves one place toward the leading end of the window.
            first_change *= 3;
            second_change *= 3;
        }
    }
    return delta;
}

