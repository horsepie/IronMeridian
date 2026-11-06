#include "game.h"

#include <cstdlib>
#include <cstring>

int main(int argc, char* argv[])
{
    bool validate = false;
    int frames = 120;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--validate") == 0)
        {
            validate = true;
        }
        else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc)
        {
            frames = std::atoi(argv[++i]);
        }
    }

    Game game;
    if (!game.Initialize("assets/config.txt", validate))
    {
        return 1;
    }

    if (validate)
    {
        // Headless smoke test: run N frames, then assert the level is
        // populated/connected and the rendered frame is not blank.
        return game.RunValidation(frames) ? 0 : 2;
    }

    game.Run();
    return 0;
}