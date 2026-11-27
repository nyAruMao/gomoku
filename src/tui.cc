#include "render.hpp"

#include <algorithm>
#include <cstdio>
#include <iostream>
#include <string>

#include <curses.h>

namespace {

class CursesRenderer final : public Renderer {
    SCREEN *screen_ = nullptr;
    const Board *board_ = nullptr;
    std::string status_;
    std::string prompt_;
    int x_ = board_size / 2;
    int y_ = board_size / 2;
    bool selecting_ = false;

    bool fits() const {
        return LINES >= terminal::minimum_rows && COLS >= terminal::minimum_columns;
    }

    void paint() const {
        erase();
        if (!fits()) {
            const auto message = "Resize to at least " + std::to_string(terminal::minimum_columns) +
                                 "x" + std::to_string(terminal::minimum_rows) + ", or press q.";
            mvaddnstr(0, 0, message.c_str(), std::max(0, COLS - 1));
            refresh();
            return;
        }

        for (int x = 0; x < board_size; ++x) {
            mvprintw(0, terminal::label_width + terminal::cell_width * x, "%*d", terminal::cell_width, x);
        }
        for (int y = 0; y < board_size; ++y) {
            mvprintw(terminal::cell_row(y), 0, "%*d", terminal::label_width - 1, y);
            for (int x = 0; x < board_size; ++x) {
                mvaddch(terminal::cell_row(y), terminal::cell_column(x), terminal::stones[board_->at(x, y)]);
            }
        }
        if (selecting_) {
            mvchgat(terminal::cell_row(y_), terminal::cell_column(x_), 1, A_REVERSE, 0, nullptr);
        }
        mvaddnstr(terminal::status_row, 0, status_.c_str(), COLS - 1);
        mvaddnstr(terminal::prompt_row, 0, prompt_.c_str(), COLS - 1);
        refresh();
    }

    bool select_mouse_cell() {
        MEVENT event{};
        if (getmouse(&event) != OK || !(event.bstate & BUTTON1_PRESSED) ||
            event.x < terminal::label_width || event.x >= terminal::board_width ||
            event.y < terminal::cell_row(0) || event.y > terminal::cell_row(board_size - 1)) {
            return false;
        }
        x_ = (event.x - terminal::label_width) / terminal::cell_width;
        y_ = event.y - terminal::cell_row(0);
        return true;
    }

public:
    CursesRenderer() = default;
    CursesRenderer(const CursesRenderer &) = delete;
    CursesRenderer &operator=(const CursesRenderer &) = delete;

    ~CursesRenderer() override { close(); }

    ret open() override {
        if (!terminal::is_interactive()) {
            std::cerr << "--tui requires an interactive terminal.\n";
            return ret::Failed;
        }
        screen_ = newterm(nullptr, stdout, stdin);
        if (!screen_) {
            std::cerr << "Could not initialize the terminal UI.\n";
            return ret::Failed;
        }

        cbreak();
        noecho();
        keypad(stdscr, true);
        curs_set(0);
        mouseinterval(0);
        mousemask(BUTTON1_PRESSED, nullptr);
        return ret::Okay;
    }

    void close() noexcept override {
        if (screen_) {
            mousemask(0, nullptr);
            endwin();
            delscreen(screen_);
            screen_ = nullptr;
            board_ = nullptr;
            status_.clear();
            prompt_.clear();
            selecting_ = false;
        }
    }

    void draw(const Board &board, std::optional<Move>) override {
        board_ = &board;
        paint();
    }

    void status(std::string_view message) override {
        status_ = message;
        paint();
    }

    std::optional<Move> read_move(bool side) override {
        prompt_ = std::string(terminal::side_name(side)) + "  Click or arrows + Enter  q Quit";
        selecting_ = true;
        paint();
        for (;;) {
            const int key = getch();
            if (key == 'q' || key == 'Q' || key == ERR) {
                return std::nullopt;
            }
            if (key == KEY_RESIZE) {
                paint();
                continue;
            }
            if (!fits()) {
                continue;
            }

            bool place = false;
            switch (key) {
            case KEY_LEFT:  x_ = std::max(0, x_ - 1); break;
            case KEY_RIGHT: x_ = std::min(board_size - 1, x_ + 1); break;
            case KEY_UP:    y_ = std::max(0, y_ - 1); break;
            case KEY_DOWN:  y_ = std::min(board_size - 1, y_ + 1); break;
            case KEY_MOUSE: place = select_mouse_cell(); break;
            case KEY_ENTER:
            case '\n':
            case '\r':
            case ' ':       place = true; break;
            default:        continue;
            }
            if (place) {
                prompt_.clear();
                selecting_ = false;
                return Move{static_cast<u8>(x_), static_cast<u8>(y_), side};
            }
            paint();
        }
    }

    void finish() override {
        prompt_ = "Press q or Enter to close.";
        paint();
        for (;;) {
            const int key = getch();
            if (key == 'q' || key == 'Q' || key == '\n' || key == '\r' || key == KEY_ENTER || key == ERR) {
                return;
            }
            if (key == KEY_RESIZE) {
                paint();
            }
        }
    }
};

} // namespace

std::unique_ptr<Renderer> terminal::make_tui_renderer() {
    return std::make_unique<CursesRenderer>();
}
