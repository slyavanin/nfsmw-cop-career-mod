#include "game/game.hpp"

namespace cpa
{
namespace
{
CGame gameInstance;
}

CGame* const g_pGame = &gameInstance;

} // namespace cpa
