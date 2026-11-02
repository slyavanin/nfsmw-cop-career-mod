#include "vehicle/car/pvehicle_attributes.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Abi/CarModelAttributes.h>
#include <NFSMODSDK/Game.MW05/Abi/VehicleCustomization.h>

namespace cpa::nfs
{
using Profile = mw05::abi::CarModelAttributes;

PVehicleAttributes::PVehicleAttributes(std::uint32_t key)
{
    if (!GameMemory::MatchesCode(
            mw05::address::function::ConstructPVehicleAttributes,
            Profile::ConstructPvehicleSignature
        ) || !GameMemory::MatchesCode(
            mw05::address::function::DestroyAttributeInstance,
            Profile::DestroyAttributeSignature
        ))
    {
        return;
    }
    using Construct = void(NFSMOD_THISCALL*)(void*, std::uint32_t, void*, unsigned);
    GameMemory::GetRebasedFunction<Construct>(mw05::address::function::ConstructPVehicleAttributes)(
        m_storage.data(),
        key,
        nullptr,
        0
    );
    m_constructed = true;
}

PVehicleAttributes::~PVehicleAttributes()
{
    if (!m_constructed)
    {
        return;
    }
    using Destroy = void(NFSMOD_THISCALL*)(void*);
    GameMemory::GetRebasedFunction<Destroy>(mw05::address::function::DestroyAttributeInstance)(m_storage.data());
}

bool PVehicleAttributes::ReadModelNameHash(std::uint32_t& hash) const
{
    using Layout = mw05::abi::VehicleCustomization;
    if (!m_constructed || !mw05::GetField<void*>(m_storage.data(), Layout::AttributeCollection))
    {
        return false;
    }
    auto* data = mw05::GetField<void*>(m_storage.data(), Layout::AttributeData);
    if (!GameMemory::IsReadable(data, Layout::AttributeDataExtent))
    {
        return false;
    }
    auto* model = mw05::GetField<void*>(data, Layout::ModelName);
    if (!GameMemory::IsReadable(model, 4) || !GameMemory::MatchesCode(
            Layout::ModelNameHash,
            Layout::ModelNameHashSignature
        ))
    {
        return false;
    }
    using Hash = std::uint32_t(NFSMOD_CDECL*)(const void*);
    hash = GameMemory::GetRebasedFunction<Hash>(Layout::ModelNameHash)(model);
    return true;
}
} // namespace cpa::nfs
