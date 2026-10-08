#include "race/racer_vehicle.hpp"
#include "platform/mw05/racer_vehicle.hpp"
#include "platform/mw05/native.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::RacerVehicle;
}

bool RacerVehicle::IsAvailable()
{
    return GameMemory::MatchesCode(Profile::Start, Profile::StartSignature) && GameMemory::MatchesCode(
               Profile::SetOnGround,
               Profile::SetOnGroundSignature
           ) && GameMemory::MatchesCode(Profile::Deactivate, Profile::DeactivateSignature);
}

bool RacerVehicle::CanQueryLoading() const
{
    return GameMemory::GetVirtualFunction<bool(CPA_THISCALL*)(void*)>(
               m_vehicle.GetNativeObject(),
               game::slot::VehicleLoading
           ) != nullptr;
}

bool RacerVehicle::IsLoading() const
{
    const auto query = GameMemory::GetVirtualFunction<bool(CPA_THISCALL*)(void*)>(
        m_vehicle.GetNativeObject(),
        game::slot::VehicleLoading
    );
    return !query || query(m_vehicle.GetNativeObject());
}

bool RacerVehicle::Deactivate() const
{
    const auto deactivate = GameMemory::GetVirtualFunction<void(CPA_THISCALL*)(void*)>(
        m_vehicle.GetNativeObject(),
        game::slot::VehicleDeactivate
    );
    if (!deactivate)
    {
        return false;
    }
    deactivate(m_vehicle.GetNativeObject());
    return true;
}

bool RacerVehicle::PrepareForPlacement() const
{
    const auto deactivate = GameMemory::GetVirtualFunction<void(CPA_THISCALL*)(void*)>(
        m_vehicle.GetNativeObject(),
        game::slot::VehicleDeactivate
    );
    if (!deactivate)
    {
        return false;
    }
    if (m_vehicle.IsActive())
    {
        deactivate(m_vehicle.GetNativeObject());
    }
    return true;
}

bool RacerVehicle::PlaceAndStart(const Vector3& position, const Vector3& heading, float initialSpeed) const
{
    auto* object = m_vehicle.GetNativeObject();
    void* racer = m_vehicle.FindInterface(game::address::function::GetRacerInterfaceHandle);
    using Start = void(CPA_THISCALL*)(void*, int);
    using Place = bool(CPA_THISCALL*)(void*, const Vector3*, const Vector3*);
    using Action = void(CPA_THISCALL*)(void*);
    const auto start = GameMemory::GetVirtualFunction<Start>(racer, game::slot::RacerStart);
    const auto activate = GameMemory::GetVirtualFunction<Action>(object, game::slot::VehicleActivate);
    const auto deactivate = GameMemory::GetVirtualFunction<Action>(object, game::slot::VehicleDeactivate);
    const auto place = GameMemory::GetVirtualFunction<Place>(object, game::slot::VehicleSetOnGround);
    const auto speed = GameMemory::GetVirtualFunction<void(CPA_THISCALL*)(void*, float)>(
        object,
        game::slot::VehicleSetSpeed
    );
    if (start != GameMemory::GetRebasedFunction<Start>(Profile::Start) || !activate || !deactivate || !place || !speed)
    {
        return false;
    }
    // Placement requires active physics; roll back before rendering on failure.
    activate(object);
    if (!place(object, &position, &heading))
    {
        deactivate(object);
        return false;
    }
    start(racer, Profile::DefaultStartMode);
    speed(object, initialSpeed);
    return true;
}
} // namespace cpa::nfs
