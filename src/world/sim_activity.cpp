#include "world/sim_object.hpp"
#include "world/sim_activity.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
using ActivityObjectFn = bool(CPA_THISCALL*)(native::IActivity*, native::SimInterface*);
using GetInterfaceHandleFn = native::InterfaceHandle*(CPA_CDECL*)();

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

native::SimAttachable* ResolveObjectAttachable(native::SimInterface* object)
{
    if (!GameMemory::IsReadable(object, game::layout::ComObjectSize))
    {
        return nullptr;
    }
    auto* comObject = *reinterpret_cast<native::SimObject**>(reinterpret_cast<std::uint8_t*>(object) + sizeof(void*));
    if (!GameMemory::IsReadable(comObject))
    {
        return nullptr;
    }

    const auto getHandle = reinterpret_cast<GetInterfaceHandleFn>(GameMemory::Rebase(
        game::address::function::GetAttachableInterfaceHandle
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(getHandle)))
    {
        return nullptr;
    }
    return reinterpret_cast<native::SimAttachable*>(SimObjectView(comObject).FindInterface(getHandle()));
}
} // namespace
bool AttachableView::IsUsableObject(native::SimInterface* object)
{
    if (!GameMemory::IsReadable(object, game::layout::ComObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(object);
    native::SimObject* comOwner = *reinterpret_cast<native::SimObject**>(
        reinterpret_cast<std::uint8_t*>(object) + sizeof(void*));
    return GameMemory::IsReadable(table) && GameMemory::IsExecutableAddress(table[0]) && GameMemory::IsReadable(
               comOwner
           );
}

AttachableView AttachableView::Resolve(native::SimInterface* object)
{
    return AttachableView(IsUsableObject(object) ? ResolveObjectAttachable(object) : nullptr);
}

bool SimActivityView::Contains(AttachableView object) const
{
    auto* attachable = object.GetNativeObject();
    if (!GameMemory::IsReadable(m_activity, kActivityImplementation + sizeof(void*)) || !GameMemory::IsReadable(
            attachable,
            game::layout::ComObjectSize
        ))
    {
        return false;
    }
    native::SimActivityImplementation* implementation = *reinterpret_cast<native::SimActivityImplementation**>(
        reinterpret_cast<std::uint8_t*>(m_activity) + kActivityImplementation);
    if (!GameMemory::IsReadable(implementation, kActivityObjectCount + sizeof(std::uint32_t)))
    {
        return false;
    }

    native::SimActivityNode* sentinel = *reinterpret_cast<native::SimActivityNode**>(
        reinterpret_cast<std::uint8_t*>(implementation) + kActivityObjectList);
    const auto count = *reinterpret_cast<const std::uint32_t*>(
        reinterpret_cast<const std::uint8_t*>(implementation) + kActivityObjectCount);
    if (!GameMemory::IsReadable(sentinel, game::layout::IntrusiveListLinkSize) || count > static_cast<std::uint32_t>(
            kMaximumActivityObjects))
    {
        return false;
    }

    native::SimActivityNode* node = *reinterpret_cast<native::SimActivityNode**>(
        reinterpret_cast<std::uint8_t*>(sentinel) + kActivityNodeNext);
    for (std::uint32_t index = 0; index < count && node != sentinel; ++index)
    {
        if (!GameMemory::IsReadable(node, kActivityNodeAttachable + sizeof(void*)))
        {
            return false;
        }
        if (*reinterpret_cast<native::SimAttachable**>(reinterpret_cast<std::uint8_t*>(node) + kActivityNodeAttachable)
            == attachable)
        {
            return true;
        }
        node = *reinterpret_cast<native::SimActivityNode**>(reinterpret_cast<std::uint8_t*>(node) + kActivityNodeNext);
    }
    return false;
}

bool SimActivityView::Attach(native::SimInterface* object) const
{
    if (!AttachableView::IsUsableObject(object))
    {
        return false;
    }
    const auto call = GameMemory::GetExecutableVirtualFunction<ActivityObjectFn>(m_activity, game::slot::ActivityAttach);
    return call && call(m_activity, object);
}

bool SimActivityView::Detach(native::SimInterface* object) const
{
    if (!AttachableView::IsUsableObject(object))
    {
        return false;
    }
    const auto call = GameMemory::GetExecutableVirtualFunction<ActivityObjectFn>(m_activity, game::slot::ActivityDetach);
    return call && call(m_activity, object);
}
} // namespace cpa::nfs
