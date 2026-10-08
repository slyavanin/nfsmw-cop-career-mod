#pragma once
#include "platform/mw05/types.hpp"
#include <cstddef>

namespace cpa::nfs
{
// Borrowed native appearance buffer, owned by the customization transaction.
// Calls require CarCustomization::IsAvailable(). This view owns no storage.
class CarAppearanceView final
{
public:
    explicit CarAppearanceView(native::Ride* object) :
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
} // namespace cpa::nfs
