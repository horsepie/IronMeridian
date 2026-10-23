#include "game.h"

int main(int argc, char* argv[])
{
    (void)argc;
    (void)argv;

    Game game;
    if (!game.Initialize("assets/config.txt"))
    {
        return 1;
    }

    game.Run();
    return 0;
}
