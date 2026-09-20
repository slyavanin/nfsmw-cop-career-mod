#pragma once
namespace cpa::nfs
{
class GameRandom final
{
public:
    static bool IsAvailable();
    static unsigned Below(unsigned upperBound);
};
} // namespace cpa::nfs
