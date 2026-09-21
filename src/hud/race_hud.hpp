#pragma once
namespace cpa::nfs
{
struct HudTransform
{
    float x = 0, y = 0, scaleX = 1, scaleY = 1;
};

// Resolves package nodes on each call; no borrowed FEng pointer survives it.
class RaceHud final
{
public:
    bool GetTimingTransform(HudTransform& transform, float localYOffset = 0) const;
    bool GetPursuitTransform(HudTransform& transform) const;
    bool SetRaceBoardVisible(bool visible) const;
    bool SetMilestonesVisible(bool visible) const;
};
} // namespace cpa::nfs
