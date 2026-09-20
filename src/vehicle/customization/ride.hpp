#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>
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

private:
    native::FECustomizationRecord* m_object;
};
} // namespace cpa::nfs
