#include "core/game_config.h"
#include "core/game_engine.h"

// int main(int argc, char **argv)
// └── seeds rng, parses optional --demo-test flag, initializes GameEngine, and runs loop
int main(int argc, char **argv) {
    // seed standard random generator with current time
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    GameEngine game_engine;

    // parse optional --map <index> and --demo-test <output_dir> flags
    for (int index = 1; index < argc; index++) {
        if (std::strcmp(argv[index], "--map") == 0 && index + 1 < argc) {
            game_engine.setThemeIndex(std::atoi(argv[index + 1]));
            index++;
        } else if (std::strcmp(argv[index], "--demo-test") == 0 && index + 1 < argc) {
            game_engine.enableDemoMode(argv[index + 1]);
            index++;
        }
    }

    if (!game_engine.initialize()) {
        return 1;
    }

    game_engine.run();
    return 0;
}
