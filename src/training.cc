#include "game.hpp"

#include <charconv>
#include <iostream>
#include <optional>
#include <random>
#include <string_view>
#include <vector>

namespace {

struct PlayedGame {
    std::vector<Move> moves;
    std::optional<bool> winner;
};

bool parse_number(std::string_view text, unsigned &value) {
    const auto *end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}

Move opening_move(const Game &game, std::mt19937 &random) {
    constexpr int center = board_size / 2;
    std::uniform_int_distribution<int> coordinate(center - 2, center + 2);
    Move move{};
    move.side = game.side_to_move();
    do {
        move.x = static_cast<u8>(coordinate(random));
        move.y = static_cast<u8>(coordinate(random));
    } while (!game.board().is_empty(move.x, move.y));
    return move;
}

std::optional<PlayedGame> self_play(const Params &params, std::mt19937 &random) {
    Game game(GameMode::BVB, params, params);
    PlayedGame played;
    played.moves.reserve(board_size * board_size);
    constexpr std::size_t exploratory_moves = 4;
    while (game.state() == GameState::PLAYING) {
        const auto ply = played.moves.size();
        const auto move = ply > 0 && ply <= exploratory_moves
            ? std::optional<Move>(opening_move(game, random))
            : game.search();
        if (!move || game.make_move(*move) != ret::Okay) {
            return std::nullopt;
        }
        played.moves.push_back(*move);
    }
    played.winner = game.winner();
    return played;
}

void train_on_game(Params &params, const PlayedGame &game) {
    const double black_outcome = game.winner ? static_cast<double>(!*game.winner) : 0.5;
    Board board;
    Params::Features features{};
    // Search scores terminal positions directly. Train on the positions leading up to them.
    for (std::size_t i = 0; i + 1 < game.moves.size(); ++i) {
        const auto views = board.make_move(game.moves[i]);
        Params::update_features(features, views);
        params.learn(features, black_outcome);
    }
}

int usage(const char *program) {
    std::cerr << "Usage: " << program << " GAMES OUTPUT [--input WEIGHTS] [--seed N]\n";
    return 1;
}

} // namespace

int main(int argc, char **argv) {
    unsigned games = 0;
    if (argc < 3 || !parse_number(argv[1], games) || games == 0) {
        return usage(argv[0]);
    }

    const char *output = argv[2];
    const char *input = nullptr;
    unsigned seed = 1;
    for (int i = 3; i < argc; ++i) {
        const std::string_view option(argv[i]);
        if (i + 1 == argc) {
            return usage(argv[0]);
        }
        const char *value = argv[++i];
        if (option == "--input") {
            input = value;
        } else if (option != "--seed" || !parse_number(value, seed)) {
            return usage(argv[0]);
        }
    }

    Params params = Params::mock();
    if (input && params.load(input) != ret::Okay) {
        std::cerr << "Could not load weights from " << input << ".\n";
        return 1;
    }

    std::mt19937 random(seed);
    for (unsigned i = 0; i < games; ++i) {
        const auto game = self_play(params, random);
        if (!game) {
            std::cerr << "Self-play failed to find a legal move.\n";
            return 1;
        }
        train_on_game(params, *game);
        if (params.save(output) != ret::Okay) {
            std::cerr << "Could not save weights to " << output << ".\n";
            return 1;
        }

        const char *result = "draw";
        if (game->winner) {
            result = *game->winner ? "White wins" : "Black wins";
        }
        std::cout << "Game " << i + 1 << '/' << games << ", " << result << " ("
                  << game->moves.size() << " moves), checkpoint saved\n" << std::flush;
    }
}
