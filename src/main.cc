#include "game.hpp"
#include "render.hpp"

#include <iostream>
#include <string_view>

int main(int argc, char **argv) {
#ifdef BENCH
    Game game(GameMode::BVB);
    // An empty board returns the center move without entering minimax.
    for (const Move move : {Move{7, 7, false}, Move{8, 7, true}}) {
        if (game.make_move(move) != ret::Okay) {
            std::cerr << "Could not set up the benchmark position.\n";
            return 1;
        }
    }
    const auto move = game.search();
    if (!move) {
        std::cerr << "Benchmark search did not return a move.\n";
        return 1;
    }
    std::cout << "Best move: " << static_cast<int>(move->x) << ' '
              << static_cast<int>(move->y) << '\n';
    return 0;
#else
    GameMode mode = GameMode::PVP;
    bool tui = false;
    const char *weights = nullptr;
    for (int i = 1; i < argc; ++i) {
        const std::string_view option(argv[i]);
        if (option == "--bot") {
            mode = GameMode::PVB;
        } else if (option == "--tui") {
            tui = true;
        } else if (option == "--weights" && i + 1 < argc) {
            weights = argv[++i];
        } else {
            std::cerr << "Usage: " << argv[0] << " [--bot] [--tui] [--weights FILE]\n";
            return 1;
        }
    }
    Params params = Params::mock();
    if (weights && params.load(weights) != ret::Okay) {
        std::cerr << "Could not load weights from " << weights << ".\n";
        return 1;
    }
    Game game(tui ? terminal::make_tui_renderer() : terminal::make_renderer(), mode, params, params);
    return game.start() == ret::Okay ? 0 : 1;
#endif
}
