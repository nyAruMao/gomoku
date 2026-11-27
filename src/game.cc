#include "game.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

bool makes_five(const Board::View &view) {
    const int stone = view.after[view.offset];
    const int length = static_cast<int>(view.after.size());
    int left = view.offset;
    int right = view.offset;
    while (left > 0 && view.after[left - 1] == stone) {
        --left;
    }
    while (right + 1 < length && view.after[right + 1] == stone) {
        ++right;
    }
    return right - left + 1 >= 5;
}

const char *side_name(bool side) {
    return side ? "White" : "Black";
}

} // namespace

Game::Game() : Game(GameMode::PVP, {}, {}) {}

Game::Game(GameMode mode, Params first, Params second)
    : player1(mode != GameMode::BVB, flip_a_coin(), std::move(first)),
      player2(mode == GameMode::PVP, !player1.isfirst(), std::move(second)) {}

const Player &Game::player_for(bool side) const {
    return player1.isfirst() == !side ? player1 : player2;
}

ret Game::make_move(Move move) {
    if (game_state_ != GameState::PLAYING || move.side != side_to_move() ||
        move.x >= board_size || move.y >= board_size || !board_.is_empty(move.x, move.y)) {
        return ret::Failed;
    }

    // Store the old scores before changing the board, so undo restores them exactly.
    history_.emplace(move, scores_);
    const auto views = board_.make_move(move);
    const auto delta = eval_delta(views);
    for (std::size_t i = 0; i < scores_.size(); ++i) {
        scores_[i] += delta[i];
    }
    if (std::ranges::any_of(views, makes_five)) {
        winner_ = move.side;
        game_state_ = GameState::FINISHED;
    } else if (history_.size() == board_size * board_size) {
        game_state_ = GameState::FINISHED;
    }
    return ret::Okay;
}

ret Game::recall_move() {
    if (history_.empty()) {
        return ret::Failed;
    }

    const auto &[move, previous_scores] = history_.top();
    if (board_.recall_move(move) != ret::Okay) {
        return ret::Failed;
    }
    scores_ = previous_scores;
    history_.pop();
    winner_.reset();
    game_state_ = GameState::PLAYING;
    return ret::Okay;
}

double Game::eval(bool side) const {
    return scores_[side];
}

void Game::start() {
    start(std::cin, std::cout);
}

void Game::start(std::istream &input, std::ostream &output) {
    render(output);
    while (game_state_ == GameState::PLAYING) {
        const auto move = get_move(player_for(side_to_move()), input, output);
        if (!move) {
            return;
        }
        if (make_move(*move) != ret::Okay) {
            output << "That square is occupied.\n";
            continue;
        }
        render(output);
    }
    if (winner_) {
        output << side_name(*winner_) << " wins.\n";
    } else {
        output << "Draw.\n";
    }
}

std::optional<Move> Game::get_move(const Player &player, std::istream &input, std::ostream &output) const {
    if (!player.ishuman()) {
        return search(player);
    }

    for (;;) {
        output << side_name(!player.isfirst()) << " (x y, or q to quit)> " << std::flush;
        std::string line;
        if (!std::getline(input, line)) {
            return std::nullopt;
        }
        std::istringstream command(line);
        int x, y;
        std::string extra;
        if ((command >> x >> y) && !(command >> extra) &&
            x >= 0 && x < board_size && y >= 0 && y < board_size) {
            return Move{static_cast<u8>(x), static_cast<u8>(y), !player.isfirst()};
        }
        if (line == "q") {
            return std::nullopt;
        }
        output << "Enter two coordinates from 0 to " << board_size - 1 << ".\n";
    }
}

void Game::render(std::ostream &output) const {
    constexpr char stones[] = {'.', 'X', 'O'};
    output << "   ";
    for (int x = 0; x < board_size; ++x) {
        output << std::setw(3) << x;
    }
    output << '\n';
    for (int y = 0; y < board_size; ++y) {
        output << std::setw(2) << y << ' ';
        for (int x = 0; x < board_size; ++x) {
            output << std::setw(3) << stones[board_.at(x, y)];
        }
        output << '\n';
    }
}
