#include "race/racer_vehicle.hpp"
#include <NFSMODSDK/Game.MW05/Abi/RacerVehicle.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include "platform/sdk.hpp"

namespace cpa::nfs
{
namespace
{
using Profile = mw05::abi::RacerVehicle;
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
    return GameMemory::GetVirtualFunction<bool(NFSMOD_THISCALL*)(void*)>(
               m_vehicle.GetNativeObject(),
               mw05::slot::VehicleLoading
           ) != nullptr;
}

bool RacerVehicle::IsLoading() const
{
    const auto query = GameMemory::GetVirtualFunction<bool(NFSMOD_THISCALL*)(void*)>(
        m_vehicle.GetNativeObject(),
        mw05::slot::VehicleLoading
    );
    return !query || query(m_vehicle.GetNativeObject());
}

bool RacerVehicle::Deactivate() const
{
    const auto deactivate = GameMemory::GetVirtualFunction<void(NFSMOD_THISCALL*)(void*)>(
        m_vehicle.GetNativeObject(),
        mw05::slot::VehicleDeactivate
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
    const auto deactivate = GameMemory::GetVirtualFunction<void(NFSMOD_THISCALL*)(void*)>(
        m_vehicle.GetNativeObject(),
        mw05::slot::VehicleDeactivate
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
    void* racer = m_vehicle.FindInterface(mw05::address::function::GetRacerInterfaceHandle);
    using Start = void(NFSMOD_THISCALL*)(void*, int);
    using Place = bool(NFSMOD_THISCALL*)(void*, const Vector3*, const Vector3*);
    using Action = void(NFSMOD_THISCALL*)(void*);
    const auto start = GameMemory::GetVirtualFunction<Start>(racer, mw05::slot::RacerStart);
    const auto activate = GameMemory::GetVirtualFunction<Action>(object, mw05::slot::VehicleActivate);
    const auto deactivate = GameMemory::GetVirtualFunction<Action>(object, mw05::slot::VehicleDeactivate);
    const auto place = GameMemory::GetVirtualFunction<Place>(object, mw05::slot::VehicleSetOnGround);
    const auto speed = GameMemory::GetVirtualFunction<void(NFSMOD_THISCALL*)(void*, float)>(
        object,
        mw05::slot::VehicleSetSpeed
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
