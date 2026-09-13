#include "plugin.hpp"
#include "game/game.hpp"

DWORD WINAPI cpa::InitializePlugin(void*)
{
    return g_pGame->Initialize();
}
