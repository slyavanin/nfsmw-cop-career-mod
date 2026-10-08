#include "vehicle/customization/pvehicle_attributes.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/car_model_attributes.hpp"
#include "platform/mw05/vehicle_customization.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::CarModelAttributes;

PVehicleAttributes::PVehicleAttributes(std::uint32_t key)
{
    if (!GameMemory::MatchesCode(
            game::address::function::ConstructPVehicleAttributes,
            Profile::ConstructPvehicleSignature
        ) || !GameMemory::MatchesCode(
            game::address::function::DestroyAttributeInstance,
            Profile::DestroyAttributeSignature
        ))
    {
        return;
    }
    using Construct = void(CPA_THISCALL*)(void*, std::uint32_t, void*, unsigned);
    GameMemory::GetRebasedFunction<Construct>(game::address::function::ConstructPVehicleAttributes)(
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
    using Destroy = void(CPA_THISCALL*)(void*);
    GameMemory::GetRebasedFunction<Destroy>(game::address::function::DestroyAttributeInstance)(m_storage.data());
}

bool PVehicleAttributes::ReadModelNameHash(std::uint32_t& hash) const
{
    using Layout = game::mw05::VehicleCustomization;
    if (!m_constructed || !game::GetField<void*>(m_storage.data(), Layout::AttributeCollection))
    {
        return false;
    }
    auto* data = game::GetField<void*>(m_storage.data(), Layout::AttributeData);
    if (!GameMemory::IsReadable(data, Layout::AttributeDataExtent))
    {
        return false;
    }
    auto* model = game::GetField<void*>(data, Layout::ModelName);
    if (!GameMemory::IsReadable(model, 4) || !GameMemory::MatchesCode(
            Layout::ModelNameHash,
            Layout::ModelNameHashSignature
        ))
    {
        return false;
    }
    using Hash = std::uint32_t(CPA_CDECL*)(const void*);
    hash = GameMemory::GetRebasedFunction<Hash>(Layout::ModelNameHash)(model);
    return true;
}
} // namespace cpa::nfs
