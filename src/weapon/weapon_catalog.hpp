#pragma once
#include <array>
#include <cstdint>

namespace cpa
{
enum class WeaponId : std::uint8_t { SpikeStrip };
enum class WeaponTier : std::uint8_t { None, Pro, SuperPro, Ultimate };

struct WeaponTierSpec
{
    std::uint32_t price; // Total investment; upgrading pays the difference.
    std::uint32_t uses;
    std::uint32_t cooldownMs;
};

// Initial balance. UI, purchases and both player/AI activation use this table.
inline constexpr std::array<WeaponTierSpec, 4> SpikeStripTiers{{
    {0, 0, 0}, 
    {2500, 3, 10000}, 
    {5000, 5, 6000}, 
    {10000, 8, 3000}
}};

inline const WeaponTierSpec& GetSpikeStripTier(WeaponTier tier)
{
    const auto index = static_cast<unsigned>(tier);
    return SpikeStripTiers[index < SpikeStripTiers.size() ? index : 0];
}
} // namespace cpa
