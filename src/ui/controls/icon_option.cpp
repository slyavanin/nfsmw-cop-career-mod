#include "ui/controls/icon_option.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
bool IconOptionView::IsValid() const
{
    return GameMemory::IsReadable(m_object, mw05::layout::IconOptionSize);
}

bool IconOptionView::CanActivate() const
{
    return IsValid() && !mw05::GetField<std::uint8_t>(m_object, mw05::layout::IconOptionInputBlocked) && !mw05::GetField<
               std::uint8_t>(m_object, mw05::layout::IconOptionLocked);
}

std::uint32_t IconOptionView::GetIconHash() const
{
    return IsValid() ? mw05::GetField<std::uint32_t>(m_object, mw05::layout::IconOptionIconHash) : 0u;
}

FEObjectView IconOptionView::GetBoundObject() const
{
    return FEObjectView(
        IsValid() ? mw05::GetField<native::FEObject*>(m_object, mw05::layout::IconOptionBoundObject) : nullptr
    );
}

void IconOptionView::SetIconHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        mw05::GetField<std::uint32_t>(m_object, mw05::layout::IconOptionIconHash) = hash;
    }
}

void IconOptionView::SetLabelHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        mw05::GetField<std::uint32_t>(m_object, mw05::layout::IconOptionLabelHash) = hash;
    }
}

void IconOptionView::SetAuxiliaryHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        mw05::GetField<std::uint32_t>(m_object, mw05::layout::IconOptionAuxiliaryHash) = hash;
    }
}
} // namespace cpa::nfs
