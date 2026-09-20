#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>
#include <cstddef>
namespace cpa::nfs
{
// Borrowed buffers, sized and owned by the customization transaction.
// Calls require VehicleCustomization::IsAvailable(). No native allocations
// are owned by these views; they must never destroy another object's storage.
class RideView final
{
public:
    explicit RideView(
    native::Ride* object) :
        m_object(object)
    {
    }
    void Initialize(int carType) const;
    void RandomizeParts() const;
    void RandomizePaint() const;
    bool ReadCarType(int& type) const;
    // The part is borrowed from the loaded catalog; nullptr means an empty slot.
    bool ReadPart(std::size_t slot, const native::CarPart*& part) const;
    const native::Ride* GetNativeObject() const
    {
        return m_object;
    }

private:
    native::Ride* m_object;
};
class FECustomizationRecordView final
{
public:
    explicit FECustomizationRecordView(
    native::FECustomizationRecord* object) :
        m_object(object)
    {
    }
    void Initialize() const;
    bool IsFree() const;
    void WriteRide(RideView ride) const;
    bool ReadInstalledPart(std::size_t slot, std::int16_t& partIndex) const;
    // Occupied record only. Copies visual part indices, preserving handle,
    // physics and tuning. The caller must verify the ride's model first.
    bool TryWriteInstalledParts(RideView ride) const;

private:
    native::FECustomizationRecord* m_object;
};
} // namespace cpa::nfs
