#include "world/sim_activity.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
namespace cpa::nfs
{
namespace
{
using ActivityObjectFn = bool(CPA_THISCALL*)(void*, void*);
using GetInterfaceHandleFn = void*(CPA_CDECL*)();
using FindInterfaceFn = void*(CPA_THISCALL*)(void*, void*);

constexpr int kMaximumActivityObjects = 256;

// Sim::IActivity is a secondary interface. Its +0x18 field points at the
// shared activity implementation whose intrusive object list begins at +0x08.
// Each list node stores the resolved Sim::IAttachable at +0x08. These offsets
// are the exact fields walked by Sim::Activity::Attach/Detach at
// speed.exe 0x006FBF80/0x006FC060.
constexpr std::size_t kActivityImplementation = 0x18u;
constexpr std::size_t kActivityObjectList = 0x08u;
constexpr std::size_t kActivityObjectCount = 0x0Cu;
constexpr std::size_t kActivityNodeNext = 0x00u;
constexpr std::size_t kActivityNodeAttachable = 0x08u;

void* ResolveObjectAttachable(
void* object)
{
    if (!GameMemory::IsReadable(object, game::layout::ComObjectSize))
    {
        return nullptr;
    }
    void* comObject = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(object) + sizeof(void*));
    if (!GameMemory::IsReadable(comObject))
    {
        return nullptr;
    }

    const auto getHandle =
    reinterpret_cast<GetInterfaceHandleFn>(GameMemory::Rebase(game::address::function::GetAttachableInterfaceHandle));
    const auto findInterface =
    reinterpret_cast<FindInterfaceFn>(GameMemory::Rebase(game::address::function::FindInterface));
    return GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(getHandle)) &&
           GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(findInterface))
           ? findInterface(comObject, getHandle())
           : nullptr;
}
} // namespace
bool AttachableView::IsUsableObject(
void* object)
{
    if (!GameMemory::IsReadable(object, game::layout::ComObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(object);
    void* comOwner = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(object) + sizeof(void*));
    return GameMemory::IsReadable(table) && GameMemory::IsExecutableAddress(table[0]) &&
           GameMemory::IsReadable(comOwner);
}

AttachableView AttachableView::Resolve(
void* object)
{
    return AttachableView(IsUsableObject(object) ? ResolveObjectAttachable(object) : nullptr);
}
bool SimActivityView::Contains(
AttachableView object) const
{
    void* attachable = object.GetNativeObject();
    if (
    !GameMemory::IsReadable(m_activity, kActivityImplementation + sizeof(void*)) ||
    !GameMemory::IsReadable(attachable, game::layout::ComObjectSize))
        return false;
    void* implementation =
    *reinterpret_cast<void**>(reinterpret_cast<std::uint8_t*>(m_activity) + kActivityImplementation);
    if (!GameMemory::IsReadable(implementation, kActivityObjectCount + sizeof(std::uint32_t)))
    {
        return false;
    }

    void* sentinel = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(implementation) + kActivityObjectList);
    const auto count =
    *reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(implementation) + kActivityObjectCount);
    if (
    !GameMemory::IsReadable(sentinel, game::layout::IntrusiveListLinkSize) ||
    count > static_cast<std::uint32_t>(kMaximumActivityObjects))
    {
        return false;
    }

    void* node = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(sentinel) + kActivityNodeNext);
    for (std::uint32_t index = 0; index < count && node != sentinel; ++index)
    {
        if (!GameMemory::IsReadable(node, kActivityNodeAttachable + sizeof(void*)))
        {
            return false;
        }
        if (*reinterpret_cast<void**>(static_cast<std::uint8_t*>(node) + kActivityNodeAttachable) == attachable)
        {
            return true;
        }
        node = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(node) + kActivityNodeNext);
    }
    return false;
}
bool SimActivityView::Attach(
void* object) const
{
    if (!AttachableView::IsUsableObject(object))
        return false;
    const auto call = GameMemory::ExecutableVirtualFunction<ActivityObjectFn>(m_activity, game::slot::ActivityAttach);
    return call && call(m_activity, object);
}
bool SimActivityView::Detach(
void* object) const
{
    if (!AttachableView::IsUsableObject(object))
        return false;
    const auto call = GameMemory::ExecutableVirtualFunction<ActivityObjectFn>(m_activity, game::slot::ActivityDetach);
    return call && call(m_activity, object);
}
} // namespace cpa::nfs
