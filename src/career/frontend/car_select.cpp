#include "career/frontend/car_select.hpp"
#include "platform/mw05/menu_functions.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
bool CarSelectIterator::ReadNext(CarSelectEntry& entry)
{
    if (!m_remaining || m_next == m_sentinel || !GameMemory::IsReadable(m_next, sizeof(CarSelectNode)))
    {
        m_remaining = 0;
        return false;
    }
    const auto* node = static_cast<const CarSelectNode*>(m_next);
    entry = {node->key, node->locked != 0};
    m_next = node->next;
    --m_remaining;
    return true;
}

void CarSelectListView::Append(CarSelectNode* node) const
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
    using Free = void(CPA_CDECL*)(CarSelectNode*);
    const auto free = GameMemory::GetRebasedFunction<Free>(game::address::function::FreeCarSelectNode);
    while (sentinel->next != sentinel)
    {
        CarSelectNode* node = sentinel->next;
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
    if (!GameMemory::IsReadable(m_screen, game::layout::CarSelectSize))
    {
        return nullptr;
    }
    const auto* name = game::GetField<const char*>(m_screen, game::layout::FrontendScreenPackageName);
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
        return game::car_record::InvalidKey;
    }
    const auto* node = game::GetField<CarSelectNode*>(m_screen, game::layout::CarSelectSelectedNode);
    return GameMemory::IsReadable(node, sizeof(CarSelectNode)) ? node->key : game::car_record::InvalidKey;
}

CarSelectIterator CarSelectView::GetEntries() const
{
    CarSelectIterator result;
    if (!GetPackageName())
    {
        return result;
    }
    auto* sentinel = reinterpret_cast<CarSelectNode*>(
        static_cast<std::uint8_t*>(m_screen) + game::layout::CarSelectList);
    return CarSelectListView(sentinel).GetEntries(game::layout::FEPlayerCarRecordCount);
}

bool CarSelectView::SetSelectedLocked(bool locked) const
{
    if (!GetPackageName())
    {
        return false;
    }
    auto* node = game::GetField<CarSelectNode*>(m_screen, game::layout::CarSelectSelectedNode);
    if (!GameMemory::IsReadable(node, sizeof(CarSelectNode)))
    {
        return false;
    }
    // UIQRCarSelect::Refresh consumes node +0x0C at 0x7ADD3A.
    node->locked = locked;
    return true;
}

void CarSelectView::RestoreSelection(std::size_t count) const
{
    auto& selection = game::GetField<int>(m_screen, game::layout::CarSelectSelectionIndex);
    if (selection < 0 || static_cast<std::size_t>(selection) >= count)
    {
        selection = 0;
    }
    if (count)
    {
        using Select = void(CPA_THISCALL*)(void*, int);
        GameMemory::GetRebasedFunction<Select>(game::address::function::SelectCarSelectIndex)(m_screen, selection);
    }
}
bool CarSelectView::ReplaceCatalog(
    const CarSelectEntry* entries, std::size_t count) const
{
    if (!GetPackageName() || (!entries && count))
    {
        return false;
    }
    CarSelectNode pending{};
    pending.next = &pending;
    pending.previous = &pending;
    const auto pendingList = CarSelectListView(&pending);
    bool ready = true;
    for (std::size_t i = 0; i < count; ++i)
    {
        auto* node = static_cast<CarSelectNode*>(mw05::menu_functions::AllocateCarSelectNode(sizeof(CarSelectNode)));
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
        reinterpret_cast<CarSelectNode*>(static_cast<std::uint8_t*>(m_screen) + game::layout::CarSelectList);
    const auto catalog = CarSelectListView(sentinel);
    catalog.Clear();
    game::GetField<void*>(m_screen, game::layout::CarSelectSelectedNode) = nullptr;
    if (!ready)
    {
        pendingList.Clear();
        return false;
    }
    while (pending.next != &pending)
    {
        CarSelectNode* node = pending.next;
        pending.next = node->next;
        node->next->previous = &pending;
        catalog.Append(node);
    }
    return true;
}

} // namespace cpa::nfs
