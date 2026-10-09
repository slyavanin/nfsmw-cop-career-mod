#include "weapon/spike_strip.hpp"
#include "platform/mw05/spike_strip.hpp"

#include <cmath>

namespace cpa::nfs
{
namespace
{
namespace Native = mw05::spike_strip;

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
    return SpikeStrip(object);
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
