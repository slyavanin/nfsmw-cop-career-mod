#pragma once
#include "platform/sdk.hpp"
#include "ui/feng/fe_object.hpp"

namespace cpa::nfs
{
class IconOptionView final
{
public:
    explicit IconOptionView(native::IconOption* object = nullptr) :
        m_object(object)
    {
    }

    native::IconOption* GetNativeObject() const
    {
        return m_object;
    }

    bool IsValid() const;
    bool CanActivate() const;
    std::uint32_t GetIconHash() const;
    FEObjectView GetBoundObject() const;
    void SetIconHash(std::uint32_t hash) const;
    void SetLabelHash(std::uint32_t hash) const;
    void SetAuxiliaryHash(std::uint32_t hash) const;

private:
    native::IconOption* m_object;
};
} // namespace cpa::nfs
