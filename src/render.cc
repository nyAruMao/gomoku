#include "render.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <istream>
#include <ostream>
#include <sstream>
#include <string>
#include <sys/ioctl.h>
#include <unistd.h>

bool terminal::is_interactive() {
    const char *term = std::getenv("TERM");
    return term && *term && std::string_view(term) != "dumb" &&
           isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
}

namespace {

void draw_board(std::ostream &output, const Board &board) {
    output << std::setw(terminal::label_width) << "";
    for (int x = 0; x < board_size; ++x) {
        output << std::setw(terminal::cell_width) << x;
    }
    output << '\n';
    for (int y = 0; y < board_size; ++y) {
        output << std::setw(terminal::label_width - 1) << y << ' ';
        for (int x = 0; x < board_size; ++x) {
            output << std::setw(terminal::cell_width) << terminal::stones[board.at(x, y)];
        }
        output << '\n';
    }
}

class TerminalRenderer final : public Renderer {
    std::istream &input_;
    std::ostream &output_;
    bool interactive_;
    bool partial_ = false;
    winsize size_{};

    void position(int row, int column) {
        output_ << "\x1b[" << row + 1 << ';' << column + 1 << 'H';
    }

    void erase_line(int row) {
        position(row, 0);
        output_ << "\x1b[2K";
    }

public:
    TerminalRenderer(std::istream &input, std::ostream &output, bool interactive)
        : input_(input), output_(output), interactive_(interactive) {}

    void close() noexcept override {
        if (partial_) {
            partial_ = false;
            try {
                erase_line(terminal::prompt_row);
                output_.flush();
            } catch (const std::ios_base::failure &) {
                // Output can be unavailable when the terminal is closing.
            }
        }
    }

    void draw(const Board &board, std::optional<Move> last_move) override {
        winsize size{};
        const bool partial = interactive_ && ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 &&
                             size.ws_row >= terminal::minimum_rows &&
                             size.ws_col >= terminal::minimum_columns;
        if (partial && partial_ && last_move &&
            size.ws_row == size_.ws_row && size.ws_col == size_.ws_col) {
            const auto x = last_move->x;
            const auto y = last_move->y;
            position(terminal::cell_row(y), terminal::cell_column(x));
            output_ << terminal::stones[board.at(x, y)];
        } else {
            if (partial) {
                output_ << "\x1b[2J\x1b[H";
            }
            draw_board(output_, board);
        }
        size_ = size;
        partial_ = partial;
    }

    void status(std::string_view message) override {
        if (partial_) {
            erase_line(terminal::status_row);
            output_ << message;
            erase_line(terminal::prompt_row);
            output_.flush();
        } else if (!message.empty()) {
            output_ << message << '\n';
        }
    }

    std::optional<Move> read_move(bool side) override {
        for (;;) {
            if (partial_) {
                erase_line(terminal::prompt_row);
            }
            output_ << terminal::side_name(side) << " (x y, or q to quit)> " << std::flush;
            std::string line;
            if (!std::getline(input_, line) || line == "q") {
                return std::nullopt;
            }
            std::istringstream command(line);
            int x, y;
            std::string extra;
            if ((command >> x >> y) && !(command >> extra) &&
                x >= 0 && x < board_size && y >= 0 && y < board_size) {
                return Move{static_cast<u8>(x), static_cast<u8>(y), side};
            }
            status("Enter two coordinates from 0 to " + std::to_string(board_size - 1) + '.');
        }
    }
};

} // namespace

std::unique_ptr<Renderer> terminal::make_renderer() {
    return std::make_unique<TerminalRenderer>(std::cin, std::cout, is_interactive());
}

std::unique_ptr<Renderer> terminal::make_renderer(std::istream &input, std::ostream &output) {
    return std::make_unique<TerminalRenderer>(input, output, false);
}
