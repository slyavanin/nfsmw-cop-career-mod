#pragma once

namespace cpa::nfs
{
// Keeps native racer skill while removing player-relative catch-up corrections
// in police races. Ordinary racer gameplay still uses the original methods.
class RacerCatchup final
{
public:
    static bool Install();
};
}
