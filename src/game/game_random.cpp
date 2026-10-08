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

unsigned GameRandom::GenerateBelow(unsigned upperBound)
{
    return GameMemory::GetRebasedFunction<unsigned(CPA_CDECL*)(unsigned)>(game::mw05::Random::Integer)(upperBound);
}
} // namespace cpa::nfs
