#pragma once

#include "nfs/mw05/types.hpp"

#include <cstdint>

namespace cpa::nfs
{
// Borrowed native race definition. This object does not own race lifecycle,
// placement or the career context; GRaceStatusView applies those policies.
class GRaceParametersView final
{
public:
    explicit GRaceParametersView(native::GRaceParameters* object = nullptr) : m_object(object) {}
    bool IsValid() const;
    int GetRaceType() const;
    float GetMaximumHeatLevel() const;
    std::uint32_t GetCashReward() const;

private:
    native::GRaceParameters* m_object = nullptr;
};

} // namespace cpa::nfs
