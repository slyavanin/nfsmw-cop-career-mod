#include "frontend/icon_option.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
IconOptionView IconOptionView::Create(std::uint32_t icon, std::uint32_t label, std::uint32_t auxiliary)
{
    using Allocate = void*(CPA_CDECL*)(std::size_t);
    using Construct = native::IconOption*(CPA_THISCALL*)(
        native::IconOption*,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t
    );
    const auto allocate = GameMemory::RebasedFunction<Allocate>(game::address::function::GameAllocate);
    const auto construct = GameMemory::RebasedFunction<Construct>(game::address::function::ConstructIconOption);
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(allocate)) || !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(construct)
        ))
    {
        return IconOptionView();
    }
    auto* memory = static_cast<native::IconOption*>(allocate(game::layout::IconOptionSize));
    return IconOptionView(memory ? construct(memory, icon, label, auxiliary) : nullptr);
}

bool IconOptionView::IsValid() const
{
    return GameMemory::IsReadable(m_object, game::layout::IconOptionSize);
}

bool IconOptionView::CanActivate() const
{
    return IsValid() && !game::Field<std::uint8_t>(m_object, game::layout::IconOptionInputBlocked) && !game::Field<
               std::uint8_t>(m_object, game::layout::IconOptionLocked);
}

std::uint32_t IconOptionView::GetIconHash() const
{
    return IsValid() ? game::Field<std::uint32_t>(m_object, game::layout::IconOptionIconHash) : 0u;
}

FEObjectView IconOptionView::GetBoundObject() const
{
    return FEObjectView(
        IsValid() ? game::Field<native::FEObject*>(m_object, game::layout::IconOptionBoundObject) : nullptr
    );
}

void IconOptionView::SetIconHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        game::Field<std::uint32_t>(m_object, game::layout::IconOptionIconHash) = hash;
    }
}

void IconOptionView::SetLabelHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        game::Field<std::uint32_t>(m_object, game::layout::IconOptionLabelHash) = hash;
    }
}

void IconOptionView::SetAuxiliaryHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        game::Field<std::uint32_t>(m_object, game::layout::IconOptionAuxiliaryHash) = hash;
    }
}
} // namespace cpa::nfs
