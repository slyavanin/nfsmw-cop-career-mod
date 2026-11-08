#include "platform/sdk.hpp"
#include "weapon/spike_strip.hpp"
#include <NFSMODSDK/Game.MW05/Weapon/SpikeStripAbi.h>

#include <cmath>
#include <algorithm>

namespace cpa::nfs
{
namespace
{
namespace Native = mw05::abi::spike_strip;

bool IsRegistered(void* deployable)
{
    if (!deployable) return false;
    const auto* manager = reinterpret_cast<const std::uint8_t*>(GameMemory::Rebase(Native::EntityManager));
    if (!GameMemory::IsReadable(manager + Native::EntityCount, sizeof(std::uint32_t))) return false;
    struct Entry { void* object; std::uint32_t live; };
    const auto* entries = *reinterpret_cast<Entry* const*>(manager + Native::Entities);
    const auto count = *reinterpret_cast<const std::uint32_t*>(manager + Native::EntityCount);
    if (count > 65536 || !GameMemory::IsReadable(entries, count * sizeof(Entry))) return false;
    const auto primary = reinterpret_cast<std::uintptr_t>(deployable) - Native::InterfaceOffset;
    for (std::uint32_t i = 0; i < count; ++i)
        if (entries[i].live && reinterpret_cast<std::uintptr_t>(entries[i].object) == primary) return true;
    return false;
}
}

bool SpikeStrip::IsAvailable()
{
    const auto* table = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(Native::Vtable));
    return GameMemory::IsReadable(table, 3 * sizeof(*table)) &&
           table[0] == GameMemory::Rebase(Native::DestroyAddress) &&
           table[1] == GameMemory::Rebase(Native::RetractAddress) &&
           table[2] == GameMemory::Rebase(Native::DeployAddress) &&
           GameMemory::MatchesCode(Native::RegisterEntityAddress, Native::RegisterEntitySignature) &&
           GameMemory::MatchesCode(Native::DrainEntitiesAddress, Native::DrainEntitiesSignature) &&
           GameMemory::MatchesCode(Native::CreateAddress, Native::CreateSignature) &&
           GameMemory::MatchesCode(Native::DeployAddress, Native::DeploySignature) &&
           GameMemory::MatchesCode(Native::RetractAddress, Native::RetractSignature) &&
           GameMemory::MatchesCode(Native::DestroyAddress, Native::DestroySignature) &&
           GameMemory::MatchesCode(Native::GroundAddress, Native::GroundSignature) &&
           GameMemory::MatchesCode(Native::DimensionsAddress, Native::DimensionsSignature) &&
           GameMemory::MatchesCode(Native::MatrixAddress, Native::MatrixSignature);
}

SpikeStrip SpikeStrip::CreateBehind(const Vector3& position, const Vector3& heading)
{
    if (!IsAvailable()) return {};
    const float length = std::sqrt(heading.x * heading.x + heading.z * heading.z);
    if (!std::isfinite(length) || length < 0.01f) return {};
    const Vector3 forward{heading.x / length, 0.0f, heading.z / length};
    Vector3 point{position.x - forward.x * 6.0f, position.y, position.z - forward.z * 6.0f};
    if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) return {};
    Native::GroundQuery query;
    Vector3 normal{};
    float height = 0.0f;
    if (!Native::FindGround(&query, &point, &height, &normal) ||
        !std::isfinite(height) || std::fabs(height - position.y) > 3.0f) return {};
    if (normal.y < 0.0f) normal = {-normal.x, -normal.y, -normal.z};
    if (!std::isfinite(normal.x) || !std::isfinite(normal.y) || !std::isfinite(normal.z) ||
        normal.y < 0.5f) return {};
    Native::Matrix transform;
    Native::MakeMatrix(&transform, &forward, &normal);
    transform.values[12] = point.x;
    transform.values[13] = height;
    transform.values[14] = point.z;
    auto* object = Native::Create("XO_SpikeBelt_1b_DW_00", 0xCA89EF8F);
    if (!object) return {};
    // Native Deploy repeats the ground query and adds the model's vertical
    // extent, exactly as the roadblock caller does. It can fail without a mesh.
    if (!Native::Deploy(object, &transform, true))
    {
        Native::Destroy(object, 1);
        return {};
    }
    Vector3 dimensions{};
    Native::GetDimensions(reinterpret_cast<std::uint8_t*>(object) - Native::InterfaceOffset
        + Native::CollisionBodyOffset, &dimensions);
    if (!std::isfinite(dimensions.x) || dimensions.x <= 0.0f)
    {
        Native::Retract(object);
        Native::Destroy(object, 1);
        return {};
    }
    SpikeStrip strip(object);
    strip.m_position = {point.x, height, point.z};
    strip.m_right = {transform.values[0], 0.0f, transform.values[2]};
    const float rightLength = std::sqrt(strip.m_right.x * strip.m_right.x + strip.m_right.z * strip.m_right.z);
    if (!std::isfinite(rightLength) || rightLength < 0.01f)
    {
        Native::Retract(object);
        Native::Destroy(object, 1);
        return {};
    }
    strip.m_right.x /= rightLength;
    strip.m_right.z /= rightLength;
    strip.m_forward = {-strip.m_right.z, 0.0f, strip.m_right.x};
    strip.m_halfWidth = dimensions.x;
    return strip;
}

bool SpikeStrip::FindAvoidanceTarget(const Vector3& position, const Vector3& heading, float speed,
    const Vector3& destination, Vector3& target, float& distance) const
{
    if (!IsActive() || !std::isfinite(speed) || std::fabs(position.y - m_position.y) > 3.0f) return false;
    const auto dot = [](const Vector3& a, const Vector3& b) { return a.x * b.x + a.z * b.z; };
    const Vector3 offset{position.x - m_position.x, 0.0f, position.z - m_position.z};
    const float longitudinal = dot(offset, m_forward);
    const float lateral = dot(offset, m_right);
    const Vector3 desired{destination.x - position.x, 0.0f, destination.z - position.z};
    const float desiredForward = dot(desired, m_forward);
    const float headingForward = dot(heading, m_forward);
    float approach = headingForward;
    float crossing = 0.0f;
    // Predict along the unmodified racing line. Using only the current heading
    // would drop the threat as soon as the evasive turn starts, causing weaving.
    if (std::fabs(desiredForward) > 0.01f && longitudinal * desiredForward < 0.0f)
    {
        crossing = lateral - longitudinal * dot(desired, m_right) / desiredForward;
        const float sideways = crossing - lateral;
        distance = std::sqrt(longitudinal * longitudinal + sideways * sideways);
        approach = desiredForward;
    }
    else
    {
        if (!std::isfinite(approach) || std::fabs(approach) < 0.2f) return false;
        distance = -longitudinal / approach;
        crossing = lateral + dot(heading, m_right) * distance;
    }
    // Two seconds' notice, including a generous minimum at low speed. Only
    // hazards ahead on this level affect steering; an overpass is not a threat.
    if (!std::isfinite(distance) || distance < 0.0f || distance > std::clamp(speed * 2.0f, 35.0f, 140.0f))
        return false;
    const float clearance = m_halfWidth + 3.5f;
    if (!std::isfinite(crossing) || std::fabs(crossing) > clearance) return false;
    const float side = lateral < 0.0f ? -1.0f : 1.0f;
    // Reach the safe side BEFORE crossing the belt. A single waypoint beyond
    // its end would cut diagonally over the spikes during a late deployment.
    const float along = std::fabs(lateral) < clearance - 0.25f
        ? std::copysign(std::min(std::fabs(longitudinal) * 0.5f, 6.0f), longitudinal)
        : (approach < 0.0f ? -8.0f : 8.0f);
    target = {m_position.x + m_right.x * side * clearance + m_forward.x * along,
        destination.y,
        m_position.z + m_right.z * side * clearance + m_forward.z * along};
    return true;
}

bool SpikeStrip::IsActive() const
{
    return IsRegistered(m_object) && GameMemory::IsReadable(m_object) &&
        *reinterpret_cast<const std::uintptr_t*>(m_object) == GameMemory::Rebase(Native::Vtable);
}

void SpikeStrip::Remove()
{
    if (IsActive())
    {
        auto* object = static_cast<Native::Deployable*>(m_object);
        Native::Retract(object);
        Native::Destroy(object, 1);
    }
    m_object = nullptr;
}
} // namespace cpa::nfs
