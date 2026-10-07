#include "game/game.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/function_detour.hpp"
#include "platform/mw05/action.hpp"
#include "platform/mw05/action_registry.hpp"

namespace cpa::nfs
{
namespace
{
using namespace action_native;
FunctionDetour enqueueDetour;
FunctionDetour resetDetour;
FunctionDetour destroyDetour;
FunctionDetour updateDetour;
using Queue = native::ActionQueuePrefix;
using Enqueue = bool (CPA_THISCALL*)(Queue*, const native::ActionData*);
using QueueOperation = void (CPA_THISCALL*)(Queue*);
using Update = void (CPA_THISCALL*)(void*);

bool CPA_FASTCALL OnEnqueue(Queue* queue, void*, const native::ActionData* action)
{
    const bool readable = GameMemory::IsReadable(queue, sizeof(*queue)) &&
                          GameMemory::IsReadable(action, sizeof(*action));
    const auto data = readable ? *action : native::ActionData{};
    const ActionSource source{readable ? queue->uniqueId : 0, data.slot};
    const bool accepted = reinterpret_cast<Enqueue>(enqueueDetour.trampoline)(queue, action);
    if (accepted && readable)
    {
        // The stock keyboard skips polling when inactive. Do not publish a
        // registered gameplay command from its last sampled device values.
        if (g_pGame->pActions->FindAction(static_cast<EAction>(data.id)))
        {
            const auto* active = reinterpret_cast<const std::uint32_t*>(
                GameMemory::Rebase(action_registry::kApplicationActive));
            if (!GameMemory::IsReadable(active) || !*active) return accepted;
        }
        g_pGame->pActions->OnNativeAction(static_cast<EAction>(data.id), data.value, source);
    }
    return accepted;
}

void CPA_FASTCALL OnReset(Queue* queue, void*)
{
    const bool readable = GameMemory::IsReadable(queue, sizeof(*queue));
    const ActionSource source{readable ? queue->uniqueId : 0, readable ? queue->port : -1};
    reinterpret_cast<QueueOperation>(resetDetour.trampoline)(queue);
    if (readable)
    {
        g_pGame->pActions->OnNativeReset(source);
    }
}

void CPA_FASTCALL OnDestroy(Queue* queue, void*)
{
    const bool readable = GameMemory::IsReadable(queue, sizeof(*queue));
    const ActionSource source{readable ? queue->uniqueId : 0, readable ? queue->port : -1};
    reinterpret_cast<QueueOperation>(destroyDetour.trampoline)(queue);
    if (readable)
    {
        g_pGame->pActions->OnNativeReset(source);
    }
}

void CPA_FASTCALL OnUpdate(void* manager, void*)
{
    InitializeActionRegistry();
    reinterpret_cast<Update>(updateDetour.trampoline)(manager);
    g_pGame->pActions->OnNativeUpdateCompleted();
}
} // namespace

bool InstallActionHooks()
{
    if (!GameMemory::MatchesCode(kEnqueue, kEnqueuePrefix) ||
        !GameMemory::MatchesCode(kReset, kResetPrefix) ||
        !GameMemory::MatchesCode(kDestroy, kDestroyPrefix) ||
        !GameMemory::MatchesCode(kUpdate, kUpdatePrefix) ||
        !GameMemory::MatchesCode(0x006440BB, kPortCheck) ||
        !GameMemory::MatchesCode(0x0064416A, kEnqueueCall) ||
        !GameMemory::MatchesCode(0x00644A3A, kMappingData))
    {
        return false;
    }
    if (!InstallActionRegistryHooks()) return false;
    if (!updateDetour.Attach(kUpdate, reinterpret_cast<const void*>(&OnUpdate),
                             kUpdatePrefix, sizeof(kUpdatePrefix)) ||
        !resetDetour.Attach(kReset, reinterpret_cast<const void*>(&OnReset),
                            kResetPrefix, sizeof(kResetPrefix)) ||
        !destroyDetour.Attach(kDestroy, reinterpret_cast<const void*>(&OnDestroy),
                              kDestroyPrefix, sizeof(kDestroyPrefix)) ||
        !enqueueDetour.Attach(kEnqueue, reinterpret_cast<const void*>(&OnEnqueue),
                              kEnqueuePrefix, sizeof(kEnqueuePrefix)))
    {
        enqueueDetour.Restore();
        destroyDetour.Restore();
        resetDetour.Restore();
        updateDetour.Restore();
        RestoreActionRegistryHooks();
        return false;
    }
    return true;
}
} // namespace cpa::nfs
