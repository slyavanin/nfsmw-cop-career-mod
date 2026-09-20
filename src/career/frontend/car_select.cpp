#include "career/frontend/car_select.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
struct Node
{
    Node* next;
    Node* previous;
    std::uint32_t key;
    std::uint8_t locked;
    std::uint8_t padding[game::layout::CarSelectNodePadding];
};

static_assert(sizeof(Node) == game::layout::CarSelectNodeSize);

void Append(Node* sentinel, Node* node)
{
    node->previous = sentinel->previous;
    node->next = sentinel;
    sentinel->previous->next = node;
    sentinel->previous = node;
}

void Clear(Node* sentinel)
{
    using Free = void(CPA_CDECL*)(void*);
    const auto free = GameMemory::RebasedFunction<Free>(game::address::function::FreeCarSelectNode);
    while (sentinel->next != sentinel)
    {
        Node* node = sentinel->next;
        sentinel->next = node->next;
        node->next->previous = sentinel;
        free(node);
    }
}
} // namespace

bool CarSelectIterator::Next(CarSelectEntry& entry)
{
    if (!m_remaining || m_next == m_sentinel || !GameMemory::IsReadable(m_next, sizeof(Node)))
    {
        m_remaining = 0;
        return false;
    }
    const auto* node = static_cast<const Node*>(m_next);
    entry = {node->key, node->locked != 0};
    m_next = node->next;
    --m_remaining;
    return true;
}

const char* CarSelectView::GetPackageName() const
{
    if (!GameMemory::IsReadable(m_screen, game::layout::CarSelectSize))
    {
        return nullptr;
    }
    const auto* name = game::Field<const char*>(m_screen, game::layout::FrontendScreenPackageName);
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
    const auto* node = game::Field<Node*>(m_screen, game::layout::CarSelectSelectedNode);
    return GameMemory::IsReadable(node, sizeof(Node)) ? node->key : game::car_record::InvalidKey;
}

CarSelectIterator CarSelectView::GetEntries() const
{
    CarSelectIterator result;
    if (!GetPackageName())
    {
        return result;
    }
    auto* sentinel = reinterpret_cast<Node*>(static_cast<std::uint8_t*>(m_screen) + game::layout::CarSelectList);
    result.m_sentinel = sentinel;
    result.m_next = sentinel->next;
    result.m_remaining = game::layout::FEPlayerCarRecordCount;
    return result;
}

bool CarSelectView::SetSelectedLocked(bool locked) const
{
    if (!GetPackageName())
    {
        return false;
    }
    auto* node = game::Field<Node*>(m_screen, game::layout::CarSelectSelectedNode);
    if (!GameMemory::IsReadable(node, sizeof(Node)))
    {
        return false;
    }
    // UIQRCarSelect::Refresh consumes node +0x0C at 0x7ADD3A.
    node->locked = locked;
    return true;
}

bool CarSelectView::ReplaceCatalog(const CarSelectEntry* entries, std::size_t count) const
{
    if (!GetPackageName() || (!entries && count))
    {
        return false;
    }
    using Allocate = void*(CPA_CDECL*)(std::size_t);
    const auto allocate = GameMemory::RebasedFunction<Allocate>(game::address::function::AllocateCarSelectNode);
    Node pending{};
    pending.next = &pending;
    pending.previous = &pending;
    bool ready = true;
    for (std::size_t i = 0; i < count; ++i)
    {
        auto* node = static_cast<Node*>(allocate(sizeof(Node)));
        if (!node)
        {
            ready = false;
            break;
        }
        *node = {};
        node->key = entries[i].key;
        node->locked = entries[i].locked;
        Append(&pending, node);
    }
    auto* sentinel = reinterpret_cast<Node*>(static_cast<std::uint8_t*>(m_screen) + game::layout::CarSelectList);
    Clear(sentinel);
    game::Field<void*>(m_screen, game::layout::CarSelectSelectedNode) = nullptr;
    if (!ready)
    {
        Clear(&pending);
        return false;
    }
    while (pending.next != &pending)
    {
        Node* node = pending.next;
        pending.next = node->next;
        node->next->previous = &pending;
        Append(sentinel, node);
    }
    return true;
}

void CarSelectView::RestoreSelection(std::size_t count) const
{
    auto& selection = game::Field<int>(m_screen, game::layout::CarSelectSelectionIndex);
    if (selection < 0 || static_cast<std::size_t>(selection) >= count)
    {
        selection = 0;
    }
    if (count)
    {
        using Select = void(CPA_THISCALL*)(void*, int);
        GameMemory::RebasedFunction<Select>(game::address::function::SelectCarSelectIndex)(m_screen, selection);
    }
}
} // namespace cpa::nfs
