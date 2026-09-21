#include "game/game_random.hpp"
#include "platform/mw05/game_random.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"

namespace cpa::nfs
{
bool GameRandom::IsAvailable()
{
    return GameMemory::MatchesCode(game::mw05::Random::Integer, game::mw05::Random::IntegerSignature);
}

unsigned GameRandom::Below(unsigned upperBound)
{
    return GameMemory::RebasedFunction<unsigned(CPA_CDECL*)(unsigned)>(game::mw05::Random::Integer)(upperBound);
}
} // namespace cpa::nfs
