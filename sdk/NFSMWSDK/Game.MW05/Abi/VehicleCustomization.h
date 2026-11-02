#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct VehicleCustomization final
{
    static constexpr std::size_t PartSlotCount = 139;
    static constexpr std::size_t InstalledParts = 0;
    static constexpr std::size_t RideCarType = 0;
    static constexpr std::uintptr_t GetRidePart = 0x739C70;
    static constexpr std::uint8_t GetRidePartSignature[] = {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x44, 0x81, 0x48};
    // GetPartPrice: thiscall(manager, SelectablePart*), ret 4 at 7AEFD0/7AF00A.
    // List builders 7AF834/7AFA4C store its result at SelectablePart +24h;
    // AddToCart copies that field at 7B5974..7B5977; cart totals read it at
    // 7AEDE5/7AEE16 (and the trade-in value at 7AEE35).
    static constexpr std::uintptr_t GetPartPrice = 0x7AEF70;
    static constexpr std::uint8_t GetPartPriceSignature[] = {0x53, 0x56, 0x8B, 0x74, 0x24, 0x0C};
    static constexpr std::size_t SelectablePartPrice = 0x24;

    static constexpr std::uint8_t ConstructPvehicleSignature[16] = {
        0x6a,
        0xff,
        0x68,
        0x98,
        0xcd,
        0x86,
        0x00,
        0x64,
        0xa1,
        0x00,
        0x00,
        0x00,
        0x00,
        0x50,
        0x64,
        0x89
    };
    static constexpr std::uint8_t DestroyAttributeSignature[16] = {
        0x8b,
        0x41,
        0x04,
        0x85,
        0xc0,
        0x74,
        0x2a,
        0x8b,
        0x48,
        0x1c,
        0x83,
        0xf9,
        0x01,
        0x76,
        0x05,
        0x49
    };
    static constexpr std::uint8_t ModelNameHashSignature[16] = {
        0x8b,
        0x54,
        0x24,
        0x04,
        0x8a,
        0x0a,
        0x83,
        0xc8,
        0xff,
        0x84,
        0xc9,
        0x74,
        0x20,
        0x8d,
        0x49,
        0x00
    };
    static constexpr std::uint8_t FindCarTypeSignature[16] = {
        0x53,
        0x8b,
        0x5c,
        0x24,
        0x08,
        0x56,
        0x57,
        0x33,
        0xf6,
        0x8d,
        0xa4,
        0x24,
        0x00,
        0x00,
        0x00,
        0x00
    };
    static constexpr std::uint8_t InitRideSignature[16] = {
        0x8b,
        0x44,
        0x24,
        0x04,
        0x8b,
        0xd1,
        0x8a,
        0x4c,
        0x24,
        0x0c,
        0x89,
        0x02,
        0x8a,
        0x44,
        0x24,
        0x10
    };
    static constexpr std::uint8_t RandomPartsSignature[16] = {
        0x56,
        0x8b,
        0xf1,
        0xe8,
        0x78,
        0xe2,
        0xff,
        0xff,
        0x6a,
        0x03,
        0xe8,
        0x01,
        0x28,
        0xd0,
        0xff,
        0x83
    };
    static constexpr std::uint8_t RandomPaintSignature[16] = {
        0x53,
        0x55,
        0x56,
        0x57,
        0x6a,
        0xff,
        0x8b,
        0xe9,
        0x8b,
        0x45,
        0x00,
        0x33,
        0xdb,
        0x53,
        0x6a,
        0x4c
    };
    static constexpr std::uint8_t ConstructCustomizationSignature[16] = {
        0x8b,
        0xd1,
        0x33,
        0xc0,
        0x53,
        0x55,
        0x56,
        0x8d,
        0xb2,
        0x18,
        0x01,
        0x00,
        0x00,
        0x8b,
        0xce,
        0x89
    };
    static constexpr std::uint8_t WriteRideSignature[16] = {
        0x53,
        0x55,
        0x8b,
        0x6c,
        0x24,
        0x0c,
        0x56,
        0x57,
        0x8b,
        0xd9,
        0x33,
        0xff,
        0x8d,
        0x64,
        0x24,
        0x00
    };

    static constexpr int InvalidCarType = 0x54;
    static constexpr std::size_t AttributeSize = 0x14;
    static constexpr std::size_t AttributeDataExtent = 0x20;

    static constexpr std::size_t RideSize = 0x310;
    static constexpr std::size_t AttributeCollection = 4;
    static constexpr std::size_t AttributeData = 8;
    static constexpr std::size_t ModelName = 0x1C;

    static constexpr std::uintptr_t ConstructPvehicle = 0x4E4EA0;
    static constexpr std::uintptr_t DestroyAttribute = 0x45A430;
    static constexpr std::uintptr_t ModelNameHash = 0x460BC0;
    static constexpr std::uintptr_t FindCarType = 0x7398D0;
    static constexpr std::uintptr_t InitRide = 0x739A70;
    static constexpr std::uintptr_t RandomParts = 0x75B220;
    static constexpr std::uintptr_t RandomPaint = 0x759800;
    static constexpr std::uintptr_t ConstructCustomization = 0x581C20;
    static constexpr std::uintptr_t WriteRide = 0x56F2F0;
};
} // namespace NFSMWSDK::MW05::abi
