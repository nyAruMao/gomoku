#include "game.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <numeric>
#include <sstream>
#include <unistd.h>

Params Params::mock() {
    constexpr std::array<double, win_length + 1> threat{0, 1, 8, 64, 512, 4096};
    Params params;
    for (int code = 0; code < eval_lut::pattern_count; ++code) {
        const int entry = eval_lut::values.entries[code];
        if (entry <= 0) {
            continue;
        }

        std::array<int, pattern_length> cells{};
        int digits = code;
        for (int &cell : cells) {
            cell = digits % 3;
            digits /= 3;
        }

        // A five-cell window is a threat when only one side can complete it.
        double score = 0;
        for (int start = 0; start + win_length <= pattern_length; ++start) {
            std::array<int, 3> counts{};
            for (int i = start; i < start + win_length; ++i) {
                ++counts[cells[i]];
            }
            if (counts[2] == 0) {
                score += threat[counts[1]];
            }
            if (counts[1] == 0) {
                score -= threat[counts[2]];
            }
        }
        params.weight_[entry - 1] = score;
    }
    return params;
}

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

ret Params::save(const std::string &fname) const {
    std::ostringstream output;
    output << std::setprecision(std::numeric_limits<double>::max_digits10);
    for (double weight : weight_) {
        output << weight << '\n';
    }
    const std::string data = output.str();

    // Replace the checkpoint only after its sibling temporary file is complete.
    std::string temporary = fname + ".XXXXXX";
    const int fd = mkstemp(temporary.data());
    if (fd < 0) {
        return ret::Failed;
    }
    std::FILE *file = fdopen(fd, "w");
    if (!file) {
        close(fd);
        std::remove(temporary.c_str());
        return ret::Failed;
    }

    const auto written = std::fwrite(data.data(), 1, data.size(), file);
    const bool closed = std::fclose(file) == 0;
    if (written == data.size() && closed && std::rename(temporary.c_str(), fname.c_str()) == 0) {
        return ret::Okay;
    }
    std::remove(temporary.c_str());
    return ret::Failed;
}

double Params::eval(int pattern) const {
    const int entry = eval_lut::values.entries[pattern];
    if (entry == 0) {
        return 0;
    }
    return entry > 0 ? weight_[entry - 1] : -weight_[-entry - 1];
}

double Params::eval(const Features &features) const {
    return 0.5 * std::inner_product(features.begin(), features.end(), weight_.begin(), 0.0);
}

void Params::learn(const Features &features, double black_outcome) {
    constexpr double score_scale = 512.0;
    constexpr double learning_rate = 0.05;
    const double score = eval(features);
    if (std::isnan(score)) {
        return;
    }
    const double prediction = 1.0 / (1.0 + std::exp(-std::clamp(score / score_scale, -40.0, 40.0)));
    double squared_norm = 0.0;
    for (double count : features) {
        squared_norm += count * count;
    }

    // Normalize the update so positions with more active patterns take a comparable step.
    const double step = 2.0 * score_scale * learning_rate * (black_outcome - prediction) / (1.0 + squared_norm);
    for (std::size_t i = 0; i < weight_.size(); ++i) {
        weight_[i] += step * features[i];
    }
}

namespace {

template<typename Visit>
void for_changed_windows(const Board::Views &views, Visit visit) {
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
            visit(before_first, before_second, before_first + first_change, before_second + second_change);

            // The changed cell moves one place toward the leading end of the window.
            first_change *= 3;
            second_change *= 3;
        }
    }
}

} // namespace

void Params::update_features(Features &features, const Board::Views &views) {
    const auto add = [&features](int code, int change) {
        const int entry = eval_lut::values.entries[code];
        if (entry > 0) {
            features[entry - 1] += change;
        } else if (entry < 0) {
            features[-entry - 1] -= change;
        }
    };
    for_changed_windows(views, [&](int before_first, int before_second, int after_first, int after_second) {
        add(before_first, -1);
        add(before_second, 1);
        add(after_first, 1);
        add(after_second, -1);
    });
}

Game::Scores Game::eval_delta(const Board::Views &views) const {
    const auto &first = player_for(false).params();
    const auto &second = player_for(true).params();
    Scores delta{};
    for_changed_windows(views, [&](int before_first, int before_second, int after_first, int after_second) {
        delta[0] += ((first.eval(after_first) - first.eval(before_first)) -
                     (first.eval(after_second) - first.eval(before_second))) * 0.5;
        delta[1] += ((second.eval(after_second) - second.eval(before_second)) -
                     (second.eval(after_first) - second.eval(before_first))) * 0.5;
    });
    return delta;
}

