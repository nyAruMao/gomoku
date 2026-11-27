#pragma once

#include "common.hpp"

#include <algorithm>
#include <array>
#include <span>

const int board_size = 15;

struct Move {
    u8 x, y;
    bool side;
};

class Board {
private:
    static constexpr int edge = 3;
    static constexpr int diagonal_count = board_size * 2 - 1;
    static constexpr int line_capacity = board_size + 2;
    static constexpr int affected_capacity = std::min(line_capacity, 2 * pattern_length - 1);
    static constexpr std::size_t direction_count = 4;

    int row[line_capacity][line_capacity]{}; // [x][y]
    int col[line_capacity][line_capacity]{}; // [y][x]
    int d_diag[diagonal_count][line_capacity]{};
    int u_diag[diagonal_count][line_capacity]{};
    std::array<std::array<int, affected_capacity>, direction_count> previous_areas_{};

    static constexpr int diagonal_length(int line) {
        return std::min(line + 1, diagonal_count - line);
    }

    struct Line {
        std::span<int> cells;
        int offset;
    };

    std::array<Line, direction_count> lines_at(int x, int y) {
        const int down = x - y + board_size - 1;
        const int up = x + y;
        // Count from the leftmost square of each diagonal, leaving index 0 for padding.
        return {{
            {col[y + 1], x + 1},
            {row[x + 1], y + 1},
            {std::span{d_diag[down]}.first(diagonal_length(down) + 2), std::min(x, y) + 1},
            {std::span{u_diag[up]}.first(diagonal_length(up) + 2), std::min(x, board_size - 1 - y) + 1},
        }};
    }

public:
    struct View {
        std::span<const int> before;
        std::span<const int> after;
        int offset;
    };

    class Views {
        friend class Board;

        std::array<View, direction_count> areas_{};
        std::size_t size_ = 0;

    public:
        const View *begin() const { return areas_.data(); }
        const View *end() const { return areas_.data() + size_; }
        std::size_t size() const { return size_; }
        const View &operator[](std::size_t i) const { return areas_[i]; }
    };

    Board() {
        for (int line = 1; line <= board_size; ++line) {
            row[line][0] = row[line][board_size + 1] = edge;
            col[line][0] = col[line][board_size + 1] = edge;
        }
        for (int line = 0; line < diagonal_count; ++line) {
            const int end = diagonal_length(line) + 1;
            d_diag[line][0] = d_diag[line][end] = edge;
            u_diag[line][0] = u_diag[line][end] = edge;
        }
    }

    int at(u8 x, u8 y) const {
        ASSERT(x < board_size && y < board_size, "Invalid move coordinates");
        return col[y + 1][x + 1];
    }

    bool is_empty(u8 x, u8 y) const {
        return at(x, y) == 0;
    }

    // Plays on an empty square and returns the affected windows' union for each
    // direction that can fit a full pattern, including any edge padding.
    // The spans borrow from this board. Use them before the next successful move or recall.
    // Coordinates are zero-based, with x increasing rightward and y downward.
    Views make_move(Move move) {
        ASSERT(is_empty(move.x, move.y), "Square is occupied");
        const auto lines = lines_at(move.x, move.y);

        Views views{};
        for (const auto &line : lines) {
            const int length = static_cast<int>(line.cells.size());
            if (length >= pattern_length) {
                const int start = std::max(0, line.offset - pattern_length + 1);
                const int end = std::min(length, line.offset + pattern_length);
                const auto area = line.cells.subspan(start, end - start);
                const auto before = std::span{previous_areas_[views.size_]}.first(area.size());
                std::ranges::copy(area, before.begin());
                views.areas_[views.size_++] = {before, area, line.offset - start};
            }
            line.cells[line.offset] = move.side ? 2 : 1;
        }
        return views;
    }

    ret recall_move(Move move) {
        ASSERT(move.x < board_size && move.y < board_size, "Invalid move coordinates");
        const auto lines = lines_at(move.x, move.y);
        if (lines.front().cells[lines.front().offset] != (move.side ? 2 : 1)) {
            return ret::Failed;
        }
        for (const auto &line : lines) {
            line.cells[line.offset] = 0;
        }
        return ret::Okay;
    }
};

