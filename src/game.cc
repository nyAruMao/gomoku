#include "game.hpp"
#include "render.hpp"

#include <algorithm>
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
    return right - left + 1 >= win_length;
}

struct RendererSession {
    Renderer &renderer;
    ~RendererSession() { renderer.close(); }
};

} // namespace

Game::Game() : Game(GameMode::PVP) {}

Game::Game(GameMode mode, Params first, Params second)
    : Game(nullptr, mode, std::move(first), std::move(second)) {}

Game::Game(std::unique_ptr<Renderer> renderer, GameMode mode, Params first, Params second)
    : player1(mode != GameMode::BVB, flip_a_coin(), std::move(first)),
      player2(mode == GameMode::PVP, !player1.isfirst(), std::move(second)),
      renderer_(std::move(renderer)) {}

Game::~Game() = default;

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

ret Game::start() {
    if (!renderer_) {
        renderer_ = terminal::make_renderer();
    }
    return play(*renderer_);
}

void Game::start(std::istream &input, std::ostream &output) {
    const auto renderer = terminal::make_renderer(input, output);
    play(*renderer);
}

ret Game::play(Renderer &renderer) {
    if (renderer.open() != ret::Okay) {
        return ret::Failed;
    }
    const RendererSession session{renderer};

    renderer.draw(board_, std::nullopt);
    while (state() == GameState::PLAYING) {
        const bool side = side_to_move();
        const bool human = player_for(side).ishuman();
        const auto move = human ? renderer.read_move(side) : search();
        if (!move) {
            return ret::Okay;
        }
        if (make_move(*move) != ret::Okay) {
            renderer.status("That square is occupied.");
            continue;
        }
        renderer.draw(board_, move);
        if (human) {
            renderer.status({});
        } else {
            renderer.status(std::string(terminal::side_name(side)) + " bot plays " +
                            std::to_string(move->x) + ' ' + std::to_string(move->y) + '.');
        }
    }
    const auto result = winner();
    renderer.status(result ? std::string(terminal::side_name(*result)) + " wins." : "Draw.");
    renderer.finish();
    return ret::Okay;
}
