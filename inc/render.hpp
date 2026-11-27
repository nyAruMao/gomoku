#pragma once

#include "board.hpp"

#include <iosfwd>
#include <memory>
#include <optional>
#include <string_view>

class Renderer {
public:
    virtual ~Renderer() = default;
    virtual ret open() { return ret::Okay; }
    virtual void close() noexcept {}
    virtual void draw(const Board &board, std::optional<Move> last_move) = 0;
    virtual void status(std::string_view message) = 0;
    virtual std::optional<Move> read_move(bool side) = 0;
    virtual void finish() {}
};

namespace terminal {

inline constexpr int label_width = 3;
inline constexpr int cell_width = 3;
inline constexpr int board_width = label_width + cell_width * board_size;
inline constexpr int status_row = board_size + 2;
inline constexpr int prompt_row = status_row + 1;
inline constexpr int minimum_columns = board_width + 1;
inline constexpr int minimum_rows = prompt_row + 2;
inline constexpr char stones[] = {'.', 'X', 'O'};

constexpr int cell_column(int x) {
    return label_width + cell_width * x + cell_width - 1;
}

constexpr int cell_row(int y) {
    return y + 1;
}

constexpr const char *side_name(bool side) {
    return side ? "White" : "Black";
}

bool is_interactive();
std::unique_ptr<Renderer> make_renderer();
std::unique_ptr<Renderer> make_renderer(std::istream &input, std::ostream &output);
std::unique_ptr<Renderer> make_tui_renderer();

} // namespace terminal
