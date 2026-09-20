#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>
namespace cpa::nfs
{
class CollisionEventView final
{
public:
    explicit CollisionEventView(
    const native::CollisionEvent* event) :
        m_event(event)
    {
    }
    bool ReadParticipants(std::uint32_t& first, std::uint32_t& second) const;

private:
    const native::CollisionEvent* m_event;
};
class TireDamageEventView final
{
public:
    explicit TireDamageEventView(
    const native::TireDamageEvent* event) :
        m_event(event)
    {
    }
    bool ReadSimableHandle(std::uint32_t& handle) const;

private:
    const native::TireDamageEvent* m_event;
};
} // namespace cpa::nfs
