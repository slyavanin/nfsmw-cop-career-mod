#include "ui/controls/icon_scroller_controller.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
IconScrollerControllerView IconScrollerControllerView::CreateFromScreen(native::IconScroller* screen)
{
    return IconScrollerControllerView(
        screen
            ? reinterpret_cast<native::IconScrollerController*>(
                reinterpret_cast<std::uint8_t*>(screen) + mw05::layout::IconScrollerController)
            : nullptr
    );
}

native::IconScroller* IconScrollerControllerView::GetScreen() const
{
    return m_object
               ? reinterpret_cast<native::IconScroller*>(
                   reinterpret_cast<std::uint8_t*>(m_object) - mw05::layout::IconScrollerController)
               : nullptr;
}

bool IconScrollerControllerView::ReadCurrentIndex(std::uint32_t& index) const
{
    using Get = std::uint32_t(NFSMOD_THISCALL*)(native::IconScrollerController*);
    const auto get = GameMemory::GetRebasedFunction<Get>(mw05::address::function::IconScrollerGetCurrentOptionIndex);
    if (!GameMemory::IsReadable(m_object) || !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(get)))
    {
        return false;
    }
    index = get(m_object);
    return true;
}
} // namespace cpa::nfs
