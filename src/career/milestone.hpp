#pragma once

#include "platform/mw05/types.hpp"

#include <cstdint>

namespace cpa::nfs
{
// Borrowed GMilestone record, not a police assignment or MilestoneTypeInfo.
// Only the recovered record extent and operations are exposed; no ownership.
class GMilestoneView final
{
public:
    using NativeType = native::GMilestone;

    explicit GMilestoneView(NativeType* object = nullptr) :
        m_object(object)
    {
    }

    bool IsValid() const;
    unsigned GetOpponentBin() const;
    std::uint32_t GetEventKey() const;

private:
    NativeType* m_object = nullptr;
};
} // namespace cpa::nfs
