#pragma once

#include <cstdint>
#include "platform/mw05/types.hpp"

namespace cpa::nfs
{
// Handle-based view: resolve the activity afresh for each operation, so no
// native pointer survives world loading. Use only on the gameplay thread.
class GActivityView final
{
public:
    explicit GActivityView(std::uint32_t activityKey = 0u);

    std::uint32_t GetKey() const;
    bool IsValid() const;

    // Queue MNotifyRacePlacement(activity, racer, one-based placement).
    // Does not record standings/rewards. true means queued, not completed.
    bool NotifyRacePlacement(NFSPluginSDK::MW05::ISimable* racer, int placement) const;

    // Queue MNotifyFinished(activity). This is a distinct script event;
    // the racing state does not subscribe to it. Not a race-victory API.
    bool NotifyFinished() const;

private:
    std::uint32_t m_activityKey = 0u;
};
} // namespace cpa::nfs
