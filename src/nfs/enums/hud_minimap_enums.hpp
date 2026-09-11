#pragma once

#include <cstdint>

namespace cpa::nfs {

enum EPolicePlayerMinimapState
{
    ePPMS_Patrol = 0,
    ePPMS_Pursuit
};

enum EPlayerMinimapMarker
{
    ePMM_Primary = 0,
    ePMM_Overlay
};

}  // namespace cpa::nfs
