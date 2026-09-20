#pragma once
#include "platform/mw05/types.hpp"
#include "platform/mw05/types.hpp"
#include <cstdint>
namespace cpa::nfs
{
// Borrowed FEng object. Resolve from its package again after every transition.
class FEObjectView final
{
public:
    explicit FEObjectView(
    native::FEObject* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    native::FEObject* GetNativeObject() const
    {
        return m_object;
    }
    // Allocation uses the native clone method; caller must publish into a package.
    FEObjectView Clone(bool copyChildren) const;
    void SetNameHash(std::uint32_t hash) const;
    void ClearCachedObject() const;
    bool SetVisible(bool visible) const;
    bool SetTexture(std::uint32_t hash) const;
    bool SetColor(std::uint32_t color) const;
    bool GetTransform(float& x, float& y, float& scaleX, float& scaleY) const;
    bool SetTransform(float x, float y, float scaleX, float scaleY) const;

private:
    native::FEObject* m_object;
};
} // namespace cpa::nfs
