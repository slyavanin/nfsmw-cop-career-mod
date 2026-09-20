#pragma once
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
    void* object) :
        m_object(object)
    {
    }
    void Initialize(int carType) const;
    void RandomizeParts() const;
    void RandomizePaint() const;
    const void* GetNativeObject() const
    {
        return m_object;
    }

private:
    void* m_object;
};
class FECustomizationRecordView final
{
public:
    explicit FECustomizationRecordView(
    void* object) :
        m_object(object)
    {
    }
    void Initialize() const;
    void WriteRide(RideView ride) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
