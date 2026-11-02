#include "platform/sdk.hpp"
#include "ui/hud/race_hud.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FEngPackage.h>
#include <NFSMODSDK/Game.MW05/Race/RacePresentationAbi.h>

namespace cpa::nfs
{
namespace
{
using Profile = mw05::abi::RaceHud;
}

bool RaceHud::GetTimingTransform(HudTransform& transform, float localYOffset) const
{
    const CFEngPackage package(Profile::Package);
    HudTransform root, board, timing;
    if (!package.GetObjectTransform(Profile::Root, root.x, root.y, root.scaleX, root.scaleY) || !package.
        GetObjectTransform(Profile::Board, board.x, board.y, board.scaleX, board.scaleY) || !package.GetObjectTransform(
            Profile::Timing,
            timing.x,
            timing.y,
            timing.scaleX,
            timing.scaleY
        ))
    {
        return false;
    }
    transform = {
        root.x + root.scaleX * (board.x + board.scaleX * timing.x),
        root.y + root.scaleY * (board.y + board.scaleY * (timing.y + localYOffset)),
        root.scaleX * board.scaleX * timing.scaleX,
        root.scaleY * board.scaleY * timing.scaleY
    };
    return true;
}

bool RaceHud::GetPursuitTransform(HudTransform& transform) const
{
    return CFEngPackage(Profile::Package).GetObjectTransform(
        Profile::PursuitRoot,
        transform.x,
        transform.y,
        transform.scaleX,
        transform.scaleY
    );
}

bool RaceHud::SetRaceBoardVisible(bool visible) const
{
    const CFEngPackage package(Profile::Package);
    // Their common parent also contains the speedometer.
    const bool rows = package.SetObjectVisible(Profile::Standings, visible);
    const bool timing = package.SetObjectVisible(Profile::Timing, visible);
    return rows || timing;
}

bool RaceHud::SetMilestonesVisible(bool visible) const
{
    return CFEngPackage(Profile::Package).SetObjectVisible(Profile::Milestones, visible);
}
} // namespace cpa::nfs
