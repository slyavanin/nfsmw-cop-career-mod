#include "game/game_random.hpp"
#include <NFSMODSDK/Game.MW05/Abi/GameRandom.h>
#include "platform/sdk.hpp"

namespace cpa::nfs
{
bool GameRandom::IsAvailable()
{
    return GameMemory::MatchesCode(mw05::abi::Random::Integer, mw05::abi::Random::IntegerSignature);
}

unsigned GameRandom::GenerateBelow(unsigned upperBound)
{
    return GameMemory::GetRebasedFunction<unsigned(NFSMOD_CDECL*)(unsigned)>(mw05::abi::Random::Integer)(upperBound);
}
} // namespace cpa::nfs
