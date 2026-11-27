#include "game.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <span>
#include <stdexcept>

namespace {

constexpr int neighbor_radius = 2;
constexpr double win_score = 1'000'000'000;
constexpr double infinity = std::numeric_limits<double>::infinity();

struct Candidate {
    Move move;
    double priority;
};

class SearchMove {
    Game &game_;

public:
    SearchMove(Game &game, Move move) : game_(game) {
        if (game_.make_move(move) != ret::Okay) {
            throw std::logic_error("Search generated an illegal move");
        }
    }
    SearchMove(const SearchMove &) = delete;
    SearchMove &operator=(const SearchMove &) = delete;

    ~SearchMove() {
        [[maybe_unused]] const auto result = game_.recall_move();
        ASSERT(result == ret::Okay, "Search could not undo its move");
    }
};

std::span<Candidate> candidates(const Game &game, std::span<Candidate> storage) {
    std::array<std::array<bool, board_size>, board_size> nearby{};
    bool has_stone = false;
    for (int y = 0; y < board_size; ++y) {
        for (int x = 0; x < board_size; ++x) {
            if (!game.board().is_empty(x, y)) {
                has_stone = true;
                const int left = std::max(0, x - neighbor_radius);
                const int right = std::min(board_size, x + neighbor_radius + 1);
                for (int row = std::max(0, y - neighbor_radius);
                     row <= std::min(board_size - 1, y + neighbor_radius); ++row) {
                    std::fill(nearby[row].begin() + left, nearby[row].begin() + right, true);
                }
            }
        }
    }

    const bool side = game.side_to_move();
    if (!has_stone) {
        storage.front() = {{board_size / 2, board_size / 2, side}, 0};
        return storage.first(1);
    }

    std::size_t count = 0;
    for (u8 y = 0; y < board_size; ++y) {
        for (u8 x = 0; x < board_size; ++x) {
            if (nearby[y][x] && game.board().is_empty(x, y)) {
                storage[count++] = {{x, y, side}, 0};
            }
        }
    }
    return storage.first(count);
}

double position_score(const Game &game, bool root_side, int ply) {
    if (game.state() == GameState::FINISHED) {
        const auto winner = game.winner();
        if (!winner) {
            return 0;
        }
        return *winner == root_side ? win_score - ply : -win_score + ply;
    }

    const double score = game.eval(root_side);
    return std::isnan(score) ? 0 : std::clamp(score, -win_score / 2, win_score / 2);
}

void order_moves(Game &game, std::span<Candidate> moves, bool root_side, int ply) {
    const double direction = game.side_to_move() == root_side ? 1 : -1;
    for (auto &candidate : moves) {
        const SearchMove trial(game, candidate.move);
        candidate.priority = direction * position_score(game, root_side, ply);
    }
    std::ranges::sort(moves, std::greater{}, &Candidate::priority);
}

double minimax(Game &game, bool root_side, int depth, int ply, double alpha, double beta) {
    if (depth == 0 || game.state() == GameState::FINISHED) {
        return position_score(game, root_side, ply);
    }

    std::array<Candidate, board_size * board_size> storage;
    const auto moves = candidates(game, storage);
    if (depth > 1) {
        order_moves(game, moves, root_side, ply + 1);
    }

    const bool maximize = game.side_to_move() == root_side;
    double best = maximize ? -infinity : infinity;
    for (const auto &candidate : moves) {
        const SearchMove trial(game, candidate.move);
        const double score = minimax(game, root_side, depth - 1, ply + 1, alpha, beta);
        if (maximize) {
            best = std::max(best, score);
            alpha = std::max(alpha, best);
        } else {
            best = std::min(best, score);
            beta = std::min(beta, best);
        }
        if (alpha >= beta) {
            break;
        }
    }
    return best;
}

} // namespace

std::optional<Move> Game::search() {
    if (state() != GameState::PLAYING) {
        return std::nullopt;
    }

    const bool side = side_to_move();
    const int depth = std::max(1, static_cast<int>(player_for(side).search_depth));
    std::array<Candidate, board_size * board_size> storage;
    const auto moves = candidates(*this, storage);
    if (moves.size() == 1) {
        return moves.front().move;
    }
    order_moves(*this, moves, side, 1);

    std::optional<Move> best_move;
    double best_score = -infinity;
    for (const auto &candidate : moves) {
        const SearchMove trial(*this, candidate.move);
        const double score = minimax(*this, side, depth - 1, 1, best_score, infinity);
        if (score > best_score) {
            best_move = candidate.move;
            best_score = score;
        }
        if (best_score == win_score - 1) {
            break;
        }
    }
    return best_move;
}
