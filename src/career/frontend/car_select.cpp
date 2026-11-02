#include "career/frontend/car_select.hpp"
#include <NFSMODSDK/Game.MW05/Abi/MenuFunctions.h>

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
bool CarSelectIterator::ReadNext(CarSelectEntry& entry)
{
    if (!m_remaining || m_next == m_sentinel || !GameMemory::IsReadable(m_next, sizeof(native::CarSelectNode)))
    {
        m_remaining = 0;
        return false;
    }
    const auto* node = static_cast<const native::CarSelectNode*>(m_next);
    entry = {node->key, node->locked != 0};
    m_next = node->next;
    --m_remaining;
    return true;
}

void CarSelectListView::Append(native::CarSelectNode* node) const
{
    auto* sentinel = m_sentinel;
    node->previous = sentinel->previous;
    node->next = sentinel;
    sentinel->previous->next = node;
    sentinel->previous = node;
}

void CarSelectListView::Clear() const
{
    auto* sentinel = m_sentinel;
    using Free = void(NFSMOD_CDECL*)(native::CarSelectNode*);
    const auto free = GameMemory::GetRebasedFunction<Free>(mw05::address::function::FreeCarSelectNode);
    while (sentinel->next != sentinel)
    {
        native::CarSelectNode* node = sentinel->next;
        sentinel->next = node->next;
        node->next->previous = sentinel;
        free(node);
    }
}

CarSelectIterator CarSelectListView::GetEntries(std::size_t limit) const
{
    CarSelectIterator result;
    result.m_sentinel = m_sentinel;
    result.m_next = m_sentinel->next;
    result.m_remaining = limit;
    return result;
}

const char* CarSelectView::GetPackageName() const
{
    if (!GameMemory::IsReadable(m_screen, mw05::layout::CarSelectSize))
    {
        return nullptr;
    }
    const auto* name = mw05::GetField<const char*>(m_screen, mw05::layout::FrontendScreenPackageName);
    if (!GameMemory::IsReadable(name, sizeof("Car_Select.fng")))
    {
        return nullptr;
    }
    return lstrcmpiA(name, "Car_Select.fng") == 0 ? name : nullptr;
}

std::uint32_t CarSelectView::GetSelectedKey() const
{
    if (!GetPackageName())
    {
        return mw05::car_record::InvalidKey;
    }
    const auto* node = mw05::GetField<native::CarSelectNode*>(m_screen, mw05::layout::CarSelectSelectedNode);
    return GameMemory::IsReadable(node, sizeof(native::CarSelectNode)) ? node->key : mw05::car_record::InvalidKey;
}

CarSelectIterator CarSelectView::GetEntries() const
{
    CarSelectIterator result;
    if (!GetPackageName())
    {
        return result;
    }
    auto* sentinel = reinterpret_cast<native::CarSelectNode*>(
        static_cast<std::uint8_t*>(m_screen) + mw05::layout::CarSelectList);
    return CarSelectListView(sentinel).GetEntries(mw05::layout::FEPlayerCarRecordCount);
}

bool CarSelectView::SetSelectedLocked(bool locked) const
{
    if (!GetPackageName())
    {
        return false;
    }
    auto* node = mw05::GetField<native::CarSelectNode*>(m_screen, mw05::layout::CarSelectSelectedNode);
    if (!GameMemory::IsReadable(node, sizeof(native::CarSelectNode)))
    {
        return false;
    }
    // UIQRCarSelect::Refresh consumes node +0x0C at 0x7ADD3A.
    node->locked = locked;
    return true;
}

void CarSelectView::RestoreSelection(std::size_t count) const
{
    auto& selection = mw05::GetField<int>(m_screen, mw05::layout::CarSelectSelectionIndex);
    if (selection < 0 || static_cast<std::size_t>(selection) >= count)
    {
        selection = 0;
    }
    if (count)
    {
        using Select = void(NFSMOD_THISCALL*)(void*, int);
        GameMemory::GetRebasedFunction<Select>(mw05::address::function::SelectCarSelectIndex)(m_screen, selection);
    }
}
bool CarSelectView::ReplaceCatalog(
    const CarSelectEntry* entries, std::size_t count) const
{
    if (!GetPackageName() || (!entries && count))
    {
        return false;
    }
    native::CarSelectNode pending{};
    pending.next = &pending;
    pending.previous = &pending;
    const auto pendingList = CarSelectListView(&pending);
    bool ready = true;
    for (std::size_t i = 0; i < count; ++i)
    {
        auto* node = static_cast<native::CarSelectNode*>(mw05::abi::menu_functions::AllocateCarSelectNode(sizeof(native::CarSelectNode)));
        if (!node)
        {
            ready = false;
            break;
        }
        *node = {};
        node->key = entries[i].key;
        node->locked = entries[i].locked;
        pendingList.Append(node);
    }
    auto* sentinel =
        reinterpret_cast<native::CarSelectNode*>(static_cast<std::uint8_t*>(m_screen) + mw05::layout::CarSelectList);
    const auto catalog = CarSelectListView(sentinel);
    catalog.Clear();
    mw05::GetField<void*>(m_screen, mw05::layout::CarSelectSelectedNode) = nullptr;
    if (!ready)
    {
        pendingList.Clear();
        return false;
    }
    while (pending.next != &pending)
    {
        native::CarSelectNode* node = pending.next;
        pending.next = node->next;
        node->next->previous = &pending;
        catalog.Append(node);
    }
    return true;
}

} // namespace cpa::nfs
