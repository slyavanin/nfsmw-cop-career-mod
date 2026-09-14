#include "nfs/vehicle_customization.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
// Installed PE32 SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
constexpr std::uintptr_t kConstructPvehicle = 0x4E4EA0;
constexpr std::uintptr_t kDestroyAttribute = 0x45A430;
constexpr std::uintptr_t kModelNameHash = 0x460BC0;
constexpr std::uintptr_t kFindCarType = 0x7398D0;
constexpr std::uintptr_t kInitRide = 0x739A70;
constexpr std::uintptr_t kRandomParts = 0x75B220;
constexpr std::uintptr_t kRandomPaint = 0x759800;
constexpr std::uintptr_t kConstructCustomization = 0x581C20;
constexpr std::uintptr_t kWriteRide = 0x56F2F0;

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
        std::uint8_t bytes[16];
    };
    static constexpr Signature signatures[] = {
        {
            kConstructPvehicle,
            {0x6a, 0xff, 0x68, 0x98, 0xcd, 0x86, 0x00, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00, 0x50, 0x64, 0x89}
        },
        {
            kDestroyAttribute,
            {0x8b, 0x41, 0x04, 0x85, 0xc0, 0x74, 0x2a, 0x8b, 0x48, 0x1c, 0x83, 0xf9, 0x01, 0x76, 0x05, 0x49}
        },
        {
            kModelNameHash,
            {0x8b, 0x54, 0x24, 0x04, 0x8a, 0x0a, 0x83, 0xc8, 0xff, 0x84, 0xc9, 0x74, 0x20, 0x8d, 0x49, 0x00}
        },
        {
            kFindCarType,
            {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x33, 0xf6, 0x8d, 0xa4, 0x24, 0x00, 0x00, 0x00, 0x00}
        },
        {kInitRide, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0xd1, 0x8a, 0x4c, 0x24, 0x0c, 0x89, 0x02, 0x8a, 0x44, 0x24, 0x10}},
        {
            kRandomParts,
            {0x56, 0x8b, 0xf1, 0xe8, 0x78, 0xe2, 0xff, 0xff, 0x6a, 0x03, 0xe8, 0x01, 0x28, 0xd0, 0xff, 0x83}
        },
        {
            kRandomPaint,
            {0x53, 0x55, 0x56, 0x57, 0x6a, 0xff, 0x8b, 0xe9, 0x8b, 0x45, 0x00, 0x33, 0xdb, 0x53, 0x6a, 0x4c}
        },
        {
            kConstructCustomization,
            {0x8b, 0xd1, 0x33, 0xc0, 0x53, 0x55, 0x56, 0x8d, 0xb2, 0x18, 0x01, 0x00, 0x00, 0x8b, 0xce, 0x89}
        },
        {kWriteRide, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x56, 0x57, 0x8b, 0xd9, 0x33, 0xff, 0x8d, 0x64, 0x24, 0x00}},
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
    alignas(4) std::uint8_t attributes[0x14]{};
    Native<void(CPA_THISCALL*)(void*, std::uint32_t, int, int)>(kConstructPvehicle)(attributes, key, 0, 0);
    auto* collection = game::Field<void*>(attributes, 4);
    auto* data = game::Field<void*>(attributes, 8);
    int type = 0x54; // native FindCarType failure sentinel
    if (collection && GameMemory::IsReadable(data, 0x20))
    {
        const auto* model = game::Field<void*>(data, 0x1C);
        if (GameMemory::IsReadable(model, 4))
        {
            const auto hash = Native<std::uint32_t(CPA_CDECL*)(const void*)>(kModelNameHash)(model);
            type = Native<int(CPA_THISCALL*)(void*, std::uint32_t)>(kFindCarType)(Native<void*>(0x9B26A8), hash);
        }
    }
    Native<void(CPA_THISCALL*)(void*)>(kDestroyAttribute)(attributes);
    if (type < 0 || type >= 0x54)
    {
        return VehicleCustomizationStatus::InvalidModel;
    }
    alignas(4) std::uint8_t ride[0x310]{};
    Native<void(CPA_THISCALL*)(void*, int, int, int, int)>(kInitRide)(ride, type, 2, 0, 0);
    Native<void(CPA_THISCALL*)(void*)>(kRandomParts)(ride);
    Native<void(CPA_THISCALL*)(void*)>(kRandomPaint)(ride);
    Native<void(CPA_THISCALL*)(void*)>(kConstructCustomization)(customization);
    Native<void(CPA_THISCALL*)(void*, const void*)>(kWriteRide)(customization, ride);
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
