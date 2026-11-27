#include "game.hpp"
#include "render.hpp"

#include <iostream>
#include <string_view>

int main(int argc, char **argv) {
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
}
