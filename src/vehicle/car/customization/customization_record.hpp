#pragma once
#include "platform/sdk.hpp"

#include "vehicle/car/customization/car_appearance.hpp"
#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
// Borrowed native customization record; does not own its storage.
// Native calls require CarCustomization::IsAvailable().
class FECustomizationRecordView final
{
public:
    explicit FECustomizationRecordView(native::FECustomizationRecord* object) :
        m_object(object)
    {
    }

    void Initialize() const;
    bool IsFree() const;
    void WriteAppearanceParts(CarAppearanceView appearance) const;
    bool ReadInstalledPart(std::size_t slot, std::int16_t& partIndex) const;
    // Occupied record only. Copies visual part indices, preserving handle,
    // physics and tuning. The caller must verify the appearance's model first.
    bool TryWriteInstalledParts(CarAppearanceView appearance) const;

private:
    native::FECustomizationRecord* m_object;
};
} // namespace cpa::nfs
