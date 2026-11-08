#pragma once

#include "platform/sdk.hpp"

namespace cpa
{
// Police subject-selection policy. Native camera/effect lifetimes remain in game.
class PolicePursuitIntro final
{
public:
    static bool Install();
    static bool Start(native::IVehicle* target);
};
} // namespace cpa
