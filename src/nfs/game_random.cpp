#include "nfs/game_random.hpp"
#include "nfs/mw05/game_random.hpp"
#include "core/game_memory.hpp"
#include "core/calling_conventions.hpp"
namespace cpa::nfs
{
bool GameRandom::IsAvailable()
{

    return GameMemory::MatchesCode(game::mw05::Random::Integer, game::mw05::Random::IntegerSignature);
}
unsigned GameRandom::Below(
unsigned upperBound)
{
    return GameMemory::RebasedFunction<unsigned(CPA_CDECL*)(unsigned)>(game::mw05::Random::Integer)(upperBound);
}
} // namespace cpa::nfs
