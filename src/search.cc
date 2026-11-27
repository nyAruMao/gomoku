#include "game.hpp"

std::optional<Move> Game::search(const Player &player) const {
    for (u8 y = 0; y < board_size; ++y) {
        for (u8 x = 0; x < board_size; ++x) {
            if (board_.is_empty(x, y)) {
                return Move{x, y, !player.isfirst()};
            }
        }
    }
    return std::nullopt;
}
