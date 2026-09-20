#pragma once

#include "platform/mw05/types.hpp"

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
