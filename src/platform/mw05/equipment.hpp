#pragma once
#include <cstdint>
#include <cstddef>

namespace game::mw05::equipment
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// Preferred VAs, not runtime pointers.
inline constexpr std::uintptr_t MainCategories = 0x7BCDB0;
inline constexpr std::uintptr_t SubSetup = 0x7BFBD0;
inline constexpr std::uintptr_t PerformanceFactory = 0x571AA0;
inline constexpr std::uintptr_t CategoryFactory = 0x571740;
inline constexpr std::uint8_t PerformanceFactorySignature[] = {0x6A,0xFF,0x68,0x74,0x1C,0x87,0x00};
inline constexpr std::uint8_t CategoryFactorySignature[] = {0x6A,0xFF,0x68,0x54,0x1B,0x87,0x00};
inline constexpr std::uintptr_t RemoveCar = 0x581370;
inline constexpr std::uintptr_t Manager = 0x9B9EC0;
inline constexpr std::uintptr_t OptionConstructor = 0x586FA0;
inline constexpr std::uintptr_t OptionVTable = 0x8B7558;
inline constexpr std::uintptr_t SubVTable = 0x8B8054;
inline constexpr std::uintptr_t Allocate = 0x652AD0;
inline constexpr std::uintptr_t PushPackage = 0x525940;
inline constexpr std::uintptr_t BaseNotify = 0x587D30;
inline constexpr std::uintptr_t CategoryNotify = 0x7BB680;
inline constexpr std::uintptr_t BaseRefresh = 0x573870;
inline constexpr std::uintptr_t SubDestructor = 0x7C2A00;
inline constexpr std::uintptr_t DebitCash = 0x56D7A0;
// Whole instructions without relative operands, suitable for FunctionDetour.
inline constexpr std::uint8_t MainSignature[] = {0x53,0x56,0x8B,0xF1,0x8B,0x0D,0xC4,0x9E,0x9B,0x00};
inline constexpr std::uint8_t SetupSignature[] = {0x56,0x8B,0xF1,0x8B,0x86,0x50,0x01,0x00,0x00};
inline constexpr std::uint8_t RemoveSignature[] = {0x56,0x8B,0x74,0x24,0x08};
inline constexpr std::uint8_t DebitSignature[] = {0x8B,0x41,0x0C,0x8B,0x54,0x24,0x04};
inline constexpr std::uint8_t OptionSignature[] = {0x8B,0x54,0x24,0x04,0x8B,0xC1};
inline constexpr std::uint8_t CategoryNotifySignature[] = {0x8B,0x44,0x24,0x10,0x8B,0x54,0x24,0x08};
inline constexpr std::uint32_t Category = 0x7800, SpikeStrip = 0x7801;
inline constexpr std::uint32_t LabelBase = 0xC9F13000;
inline constexpr std::uint32_t EquipmentIcon = 0x6E0CA66C;
inline constexpr std::uint32_t UpgradeIcon = 0xB8C8C0D4;
inline constexpr std::uint32_t Title = 0xB71B576D;
inline constexpr std::uint32_t CashText = 0xC60ADCFD, TotalText = 0x7A6D2F71;
// Money panel hidden by native 0x7B15CE outside career customization.
// 0x7B13C0 writes selected-part cost and the third argument (trade-in).
inline constexpr std::uint32_t MoneyPanel = 0x8D1559A4;
inline constexpr std::uint32_t CostText = 0xDBB80EDD, TradeInText = 0xA91EDA8A;
// CustomizePerformance.fng object table; status textures from 0x7A6A40.
inline constexpr std::uint32_t StatusIcon = 0xD0582FEB;
inline constexpr std::uint32_t InstalledTexture = 0x696AE039, CartTexture = 0x1A777E25;
inline constexpr std::uint32_t CurrentLevelText = 0x6F25A248, LevelCountText = 0xB2037BDC;
inline constexpr std::uint32_t Details = 0x0957FC90, DetailsTitle = 0x913F8DF8;
inline constexpr std::uint32_t DetailsRows[] = {0xB97E5A0E,0xB97E5A0F,0xB97E5A10};
inline constexpr std::uint32_t PerformanceBars = 0x4678838E, Heat = 0x5535E559;
inline constexpr std::uint32_t StockOnlyObjects[] = {PerformanceBars, Heat, 0x18F0276F, 0x18F02770, 0x18F02771};
inline constexpr std::uint32_t StockDetailsTitle = 0x48189CA4;
inline constexpr std::uint32_t ViewCart = 0x1720B124, ViewCartAlternate = 0xB5AF2461;
// 0x7BB7BA packs category<<16 | parentCategory and opens parentPackage.
inline constexpr std::size_t ParentPackage = 0x14C, ParentCategory = 0x154;
inline constexpr std::size_t ProfileMoney = 0xA8, ProfileCash = 0xB4;
} // namespace game::mw05::equipment
