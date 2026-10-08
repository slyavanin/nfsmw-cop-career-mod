#pragma once
namespace cpa::nfs
{
class GameRandom final
{
public:
    static bool IsAvailable();
    static unsigned GenerateBelow(unsigned upperBound);
};
} // namespace cpa::nfs
