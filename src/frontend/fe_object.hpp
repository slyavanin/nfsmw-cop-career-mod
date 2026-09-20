#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>
namespace cpa::nfs
{
// Borrowed FEng object. Resolve from its package again after every transition.
class FEObjectView final
{
public:
    explicit FEObjectView(
    void* object) :
        m_object(static_cast<native::FEObject*>(object))
    {
    }
    bool SetVisible(bool visible) const;
    bool SetColor(std::uint32_t color) const;
    bool GetTransform(float& x, float& y, float& scaleX, float& scaleY) const;
    bool SetTransform(float x, float y, float scaleX, float scaleY) const;

private:
    native::FEObject* m_object;
};
} // namespace cpa::nfs
