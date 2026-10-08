#pragma once

#include "platform/mw05/types.hpp"
#include <array>
#include <cstdint>

namespace cpa::nfs
{
enum class VehicleCustomizationStatus
{
    Ready, Unsupported, InvalidModel
};

// Owns stable opaque storage for a native FE record, never a player-save slot.
// Do not reset while a created vehicle can still borrow the record.
class VehicleCustomization final
{
public:
    VehicleCustomization() = default;
    VehicleCustomization(const VehicleCustomization&) = delete;
    VehicleCustomization& operator=(const VehicleCustomization&) = delete;
    VehicleCustomization(VehicleCustomization&&) = delete;
    VehicleCustomization& operator=(VehicleCustomization&&) = delete;
    static bool IsAvailable();
    VehicleCustomizationStatus GenerateRandom(std::uint32_t modelKey);
    void Reset();

    std::uint32_t GetModelKey() const
    {
        return m_modelKey;
    }

    native::FECustomizationRecord* GetNativeObject();

private:
    alignas(4) std::array<std::uint8_t, 0x198> m_record{};
    std::uint32_t m_modelKey = 0;
};
}
