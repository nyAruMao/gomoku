#pragma once

#include "player.hpp"
#include "board.hpp"

#include <array>
#include <iosfwd>
#include <optional>
#include <stack>
#include <utility>
#include <mutex>

enum class GameState {
    FINISHED,
    THINKING,
    IDLE,
    PLAYING,
};

enum class GameMode : u8{
    BVB = 0,
    PVB,
    PVP,
};

class Game {
private:
    using Scores = std::array<double, 2>;

    GameState game_state_ = GameState::PLAYING;
    std::optional<bool> winner_;
    std::mutex gs_lock_;

    Board board_{};
    Player player1;
    Player player2;
    Scores scores_{};
    std::stack<std::pair<Move, Scores>> history_;

    const Player &player_for(bool side) const;
    Scores eval_delta(const Board::Views &views) const;
    std::optional<Move> search(const Player &player) const;
    std::optional<Move> get_move(const Player &player, std::istream &input, std::ostream &output) const;
    void render(std::ostream &output) const;
public:
    Game();
    Game(GameMode mode, Params first, Params second);

    ret make_move(Move move);
    ret recall_move();

    GameState state() const { return game_state_; }
    std::optional<bool> winner() const { return winner_; }
    bool side_to_move() const { return history_.size() % 2 != 0; }
    const Board &board() const { return board_; }

    // Positive scores favor the requested side, using that player's weights.
    double eval(bool side) const;

    void start();
    void start(std::istream &input, std::ostream &output);
};
