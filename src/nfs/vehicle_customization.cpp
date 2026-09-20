#include "nfs/vehicle_customization.hpp"
#include "nfs/mw05/vehicle_customization.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::VehicleCustomization;
// Installed PE32 SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.

template <typename Function>
Function Native(std::uintptr_t address)
{
    return GameMemory::RebasedFunction<Function>(address);
}

bool Supported()
{
    struct Signature
    {
        std::uintptr_t address;
        const std::uint8_t (&bytes)[16];
    };
    static constexpr Signature signatures[] = {
    {Profile::ConstructPvehicle, Profile::ConstructPvehicleSignature},
    {Profile::DestroyAttribute, Profile::DestroyAttributeSignature},
    {Profile::ModelNameHash, Profile::ModelNameHashSignature},
    {Profile::FindCarType, Profile::FindCarTypeSignature},
    {Profile::InitRide, Profile::InitRideSignature},
    {Profile::RandomParts, Profile::RandomPartsSignature},
    {Profile::RandomPaint, Profile::RandomPaintSignature},
    {Profile::ConstructCustomization, Profile::ConstructCustomizationSignature},
    {Profile::WriteRide, Profile::WriteRideSignature},
    };
    for (const auto& signature : signatures)
    {
        if (!GameMemory::MatchesCode(signature.address, signature.bytes))
        {
            return false;
        }
    }
    return true;
}
}

bool VehicleCustomization::IsAvailable()
{
    static const bool available = Supported();
    return available;
}

// Same customization pipeline as the race participant factory at 5E8F5E.
VehicleCustomizationStatus VehicleCustomization::GenerateRandom(std::uint32_t key)
{
    Reset();
    if (!IsAvailable())
    {
        return VehicleCustomizationStatus::Unsupported;
    }
    if (!key)
    {
        return VehicleCustomizationStatus::InvalidModel;
    }
    auto* customization = m_record.data();
    alignas(4) std::uint8_t attributes[Profile::AttributeSize]{};
    Native<void(CPA_THISCALL*)(void*, std::uint32_t, int, int)>(Profile::ConstructPvehicle)(attributes, key, 0, 0);
    auto* collection = game::Field<void*>(attributes, Profile::AttributeCollection);
    auto* data = game::Field<void*>(attributes, Profile::AttributeData);
    int type = Profile::InvalidCarType; // native FindCarType failure sentinel
    if (collection && GameMemory::IsReadable(data, Profile::AttributeDataExtent))
    {
        const auto* model = game::Field<void*>(data, Profile::ModelName);
        if (GameMemory::IsReadable(model, 4))
        {
            const auto hash = Native<std::uint32_t(CPA_CDECL*)(const void*)>(Profile::ModelNameHash)(model);
            type = Native<int(CPA_THISCALL*)(void*, std::uint32_t)>(Profile::FindCarType)(
            Native<void*>(game::address::global::CarTypeDatabase), hash);
        }
    }
    Native<void(CPA_THISCALL*)(void*)>(Profile::DestroyAttribute)(attributes);
    if (type < 0 || type >= Profile::InvalidCarType)
    {
        return VehicleCustomizationStatus::InvalidModel;
    }
    alignas(4) std::uint8_t ride[Profile::RideSize]{};
    Native<void(CPA_THISCALL*)(void*, int, int, int, int)>(Profile::InitRide)(ride, type, 2, 0, 0);
    Native<void(CPA_THISCALL*)(void*)>(Profile::RandomParts)(ride);
    Native<void(CPA_THISCALL*)(void*)>(Profile::RandomPaint)(ride);
    Native<void(CPA_THISCALL*)(void*)>(Profile::ConstructCustomization)(customization);
    Native<void(CPA_THISCALL*)(void*, const void*)>(Profile::WriteRide)(customization, ride);
    m_modelKey = key;
    return VehicleCustomizationStatus::Ready;
}

void VehicleCustomization::Reset()
{
    // FE record stores part indices and values; it owns no native allocations.
    m_modelKey = 0;
    m_record.fill(0);
}

native::FECustomizationRecord* VehicleCustomization::GetNativeObject()
{
    return m_modelKey ? reinterpret_cast<native::FECustomizationRecord*>(m_record.data()) : nullptr;
}
}
