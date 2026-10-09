#include "ui/controls/icon_option.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
bool IconOptionView::IsValid() const
{
    return GameMemory::IsReadable(m_object, game::layout::IconOptionSize);
}

bool IconOptionView::CanActivate() const
{
    return IsValid() && !game::GetField<std::uint8_t>(m_object, game::layout::IconOptionInputBlocked) && !game::GetField<
               std::uint8_t>(m_object, game::layout::IconOptionLocked);
}

std::uint32_t IconOptionView::GetIconHash() const
{
    return IsValid() ? game::GetField<std::uint32_t>(m_object, game::layout::IconOptionIconHash) : 0u;
}

FEObjectView IconOptionView::GetBoundObject() const
{
    return FEObjectView(
        IsValid() ? game::GetField<native::FEObject*>(m_object, game::layout::IconOptionBoundObject) : nullptr
    );
}

void IconOptionView::SetIconHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        game::GetField<std::uint32_t>(m_object, game::layout::IconOptionIconHash) = hash;
    }
}

void IconOptionView::SetLabelHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        game::GetField<std::uint32_t>(m_object, game::layout::IconOptionLabelHash) = hash;
    }
}

void IconOptionView::SetAuxiliaryHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        game::GetField<std::uint32_t>(m_object, game::layout::IconOptionAuxiliaryHash) = hash;
    }
}
} // namespace cpa::nfs
