#include "game/game.hpp"
#include "action/native_settings.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/function_detour.hpp"
#include "platform/mw05/action_registry.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace cpa::nfs
{
namespace
{
using namespace action_registry;
using Queue = native::ActionQueuePrefix;
FunctionDetour mappingUpdateDetour;
std::array<NameEntry, kStockActions + kMaxAddedActions + 1> names{};
std::array<KeyboardChannel, kStockChannels + kMaxAddedActions> channels{};
bool installed = false;
bool initialized = false;
bool failed = false;

// Patches only the verified absolute table operands; no borrowed instruction
// or relative branch is moved. Original bytes are retained for rollback.
struct TablePatch
{
    std::uintptr_t address;
    const std::uint8_t* expected;
    std::size_t size;
    std::size_t operand;
    std::array<std::uint8_t, 6> replacement{};
    bool applied = false;

    bool Apply(const void* pointer)
    {
        std::memcpy(replacement.data(), expected, size);
        const auto value = reinterpret_cast<std::uintptr_t>(pointer);
        std::memcpy(replacement.data() + operand, &value, sizeof(value));
        applied = CodePatcher::Patch(address, expected, replacement.data(), size, false);
        return applied;
    }
    void Restore()
    {
        if (applied && CodePatcher::Patch(address, expected, replacement.data(), size, true)) applied = false;
    }
};
TablePatch patches[] = {
    {kKeyboardBase, kKeyboardBaseBytes, sizeof(kKeyboardBaseBytes), 1},
    {kKeyboardEnd, kKeyboardEndBytes, sizeof(kKeyboardEndBytes), 2},
    {kBindingBase, kBindingBaseBytes, sizeof(kBindingBaseBytes), 1},
    {kLookupName, kLookupNameBytes, sizeof(kLookupNameBytes), 2},
    {kLookupTable, kLookupTableBytes, sizeof(kLookupTableBytes), 1}
};

template<class T> T& GetField(void* object, std::size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

bool IsFocused()
{
    const auto* active = reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(kApplicationActive));
    return GameMemory::IsReadable(active) && *active != 0;
}

bool MatchesName(const char* nativeName, const std::string& name)
{
    return GameMemory::IsReadable(nativeName, name.size() + 1) &&
           std::memcmp(nativeName, name.c_str(), name.size() + 1) == 0;
}

void* GetKeyboardFor(Queue* queue)
{
    if (queue->port != 0) return nullptr;
    using GetManager = void* (CPA_CDECL*)();
    auto* manager = GameMemory::GetRebasedFunction<GetManager>(kManager)();
    if (!GameMemory::IsReadable(manager, 12)) return nullptr;
    auto* keyboard = GetField<void*>(manager, 8); // manager's logical port 0
    if (!GameMemory::IsReadable(keyboard, kKeyboardCount + 4) ||
        GetField<std::uintptr_t>(keyboard, 0) != GameMemory::Rebase(kKeyboardVtable)) return nullptr;
    return keyboard;
}

void AddMappings(Queue* queue)
{
    if (!initialized || !GameMemory::IsReadable(queue, sizeof(*queue)) || !queue->enabled) return;
    auto* keyboard = GetKeyboardFor(queue);
    auto* list = static_cast<MappingList*>(queue->mappings);
    if (!keyboard || !GameMemory::IsReadable(list, sizeof(*list)) ||
        !GameMemory::IsReadable(list->head, sizeof(MappingNode))) return;
    const auto& declarations = g_pGame->pActions->GetRegisteredActions();
    for (std::size_t i = 0; i < declarations.size(); ++i)
    {
        const auto& action = declarations[i];
        if (!MatchesName(queue->name, action.definition.context)) continue;
        const auto id = static_cast<std::uint32_t>(action.id);
        bool found = false;
        auto* node = list->head->next;
        for (std::uint32_t n = 0; node != list->head && n < list->count; ++n)
        {
            if (!GameMemory::IsReadable(node, sizeof(*node))) return;
            if (node->data.action == id) { found = true; break; }
            node = node->next;
        }
        if (found) continue;
        if (GetField<std::uint32_t>(keyboard, kKeyboardCount) <= kStockChannels + i) continue;
        MappingData data{static_cast<std::uint32_t>(action.definition.trigger), 0.0f, 0.0f,
                         id, static_cast<std::int32_t>(kStockChannels + i), -1.0f, -1.0f};
        // 647B36..647B70: this=list, stack=(head, tail, &data), ret 12.
        // The game's allocator owns the resulting node; native list teardown
        // frees it together with the stock mappings (635210/6466B0).
        using CreateNode = MappingNode* (CPA_THISCALL*)(MappingList*, MappingNode*, MappingNode*, const MappingData*);
        auto* added = GameMemory::GetRebasedFunction<CreateNode>(kMappingNode)(list, list->head, list->head->previous, &data);
        if (!added) return;
        using Grow = void (CPA_THISCALL*)(MappingList*, std::uint32_t);
        GameMemory::GetRebasedFunction<Grow>(kMappingGrow)(list, 1);
        list->head->previous->next = added;
        list->head->previous = added;
    }
}

void CPA_FASTCALL OnMappingUpdate(Queue* queue, void*)
{
    AddMappings(queue);
    using Update = void (CPA_THISCALL*)(Queue*);
    reinterpret_cast<Update>(mappingUpdateDetour.trampoline)(queue);
    if (initialized && !IsFocused() && GameMemory::IsReadable(queue, sizeof(*queue)))
    {
        auto* list = static_cast<MappingList*>(queue->mappings);
        if (!GameMemory::IsReadable(list, sizeof(*list)) || !GameMemory::IsReadable(list->head, sizeof(MappingNode))) return;
        auto* node = list->head->next;
        for (std::uint32_t n = 0; node != list->head && n < list->count; ++n)
        {
            if (!GameMemory::IsReadable(node, sizeof(*node))) return;
            if (g_pGame->pActions->FindAction(static_cast<EAction>(node->data.action)))
                node->data.previous = node->data.current = -1.0f;
            node = node->next;
        }
    }
}
} // namespace

bool InstallActionRegistryHooks()
{
    if (installed) return true;
    for (const auto& patch : patches)
        if (!GameMemory::MatchesCode(patch.address, patch.expected, patch.size)) return false;
    if (!GameMemory::MatchesCode(kDictionaryConstruct, kDictionaryConstructBytes) ||
        !GameMemory::MatchesCode(kDictionaryDestroy, kDictionaryDestroyBytes) ||
        !GameMemory::MatchesCode(kMappingNode, kMappingNodeBytes) ||
        !GameMemory::MatchesCode(kMappingGrow, kMappingGrowBytes)) return false;
    installed = mappingUpdateDetour.Attach(kMappingUpdate, reinterpret_cast<const void*>(&OnMappingUpdate),
                                           kMappingUpdateBytes, sizeof(kMappingUpdateBytes));
    return installed;
}

void RestoreActionRegistryHooks()
{
    // Only used while installing, before the registry is published.
    mappingUpdateDetour.Restore();
    installed = false;
}

void InitializeActionRegistry()
{
    if (!installed || initialized || failed) return;
    const auto& declarations = g_pGame->pActions->GetRegisteredActions();
    if (declarations.empty() || !CanInstallActionSettings()) return;
    // An existing native settings snapshot has the old allocation size. Wait
    // until its transaction completes before increasing snapshot/save sizes.
    auto* dictionary = reinterpret_cast<Dictionary*>(GameMemory::Rebase(kDictionary));
    auto* stockNames = reinterpret_cast<NameEntry*>(GameMemory::Rebase(kNames));
    auto* stockKeys = reinterpret_cast<KeyboardChannel*>(GameMemory::Rebase(kKeyboardBindings));
    if (!GameMemory::IsReadable(dictionary, sizeof(*dictionary)) || dictionary->count != kStockActions ||
        !GameMemory::IsReadable(stockNames, kStockActions * sizeof(NameEntry)) ||
        !GameMemory::IsReadable(stockKeys, kStockChannels * sizeof(KeyboardChannel))) return;
    for (const auto& action : declarations)
        for (std::size_t i = 0; i < kStockActions; ++i)
            if (MatchesName(stockNames[i].name, action.definition.name))
            {
                failed = true;
                runtime::CPlatformSystem::LogMessage("action registration failed: native name collision");
                return;
            }
    std::copy_n(stockNames, kStockActions, names.begin());
    std::copy_n(stockKeys, kStockChannels, channels.begin());
    for (std::size_t i = 0; i < declarations.size(); ++i)
    {
        const auto& action = declarations[i];
        names[kStockActions + i] = {static_cast<std::uint32_t>(action.id), action.definition.name.c_str()};
        channels[kStockChannels + i] = {action.definition.name.c_str(),
            {{1, static_cast<std::uint32_t>(action.definition.key), 0}, {}, {}, {}}};
    }
    Dictionary replacement{};
    using Construct = Dictionary* (CPA_THISCALL*)(Dictionary*, NameEntry*);
    using Destroy = void (CPA_THISCALL*)(Dictionary*);
    GameMemory::GetRebasedFunction<Construct>(kDictionaryConstruct)(&replacement, names.data());
    const void* targets[] = {&channels[0].bindings[0],
        reinterpret_cast<const std::uint8_t*>(channels.data() + kStockChannels + declarations.size()) + 4,
        channels.data(), &names[0].name, names.data()};
    for (std::size_t i = 0; i < std::size(patches); ++i)
    {
        if (!patches[i].Apply(targets[i]))
        {
            for (auto& patch : patches) patch.Restore();
            GameMemory::GetRebasedFunction<Destroy>(kDictionaryDestroy)(&replacement);
            failed = true;
            runtime::CPlatformSystem::LogMessage("action registration failed: table patch conflict");
            return;
        }
    }
    if (!InstallActionSettings(channels.data()))
    {
        for (auto& patch : patches) patch.Restore();
        GameMemory::GetRebasedFunction<Destroy>(kDictionaryDestroy)(&replacement);
        failed = true;
        runtime::CPlatformSystem::LogMessage("action registration failed: native settings hooks unavailable");
        return;
    }
    auto previous = *dictionary;
    *dictionary = replacement;
    GameMemory::GetRebasedFunction<Destroy>(kDictionaryDestroy)(&previous);
    initialized = true;
    runtime::CPlatformSystem::LogMessage("native action declarations and keyboard channels registered");
}

void PrepareActionKeyboard(void* keyboard)
{
    if (!initialized || !GameMemory::IsReadable(keyboard, kKeyboardCount + 4) ||
        GetField<std::uintptr_t>(keyboard, 0) != GameMemory::Rebase(kKeyboardVtable) ||
        GetField<std::int32_t>(keyboard, kDevicePort) != 0) return;
    auto* deviceChannels = GetField<DeviceChannel*>(keyboard, kDeviceChannels);
    auto* previous = GetField<float*>(keyboard, kDevicePrevious);
    auto* current = GetField<float*>(keyboard, kDeviceCurrent);
    const auto count = kStockChannels + g_pGame->pActions->GetRegisteredActions().size();
    if (!GameMemory::IsReadable(deviceChannels, 256 * sizeof(DeviceChannel)) ||
        !GameMemory::IsReadable(previous, 256 * sizeof(float)) ||
        !GameMemory::IsReadable(current, 256 * sizeof(float))) return;
    using Hash = std::uint32_t (CPA_CDECL*)(const char*);
    for (std::size_t i = kStockChannels; i < count; ++i)
    {
        // Native initialization 63F8CE..63F8EB uses the same channel layout.
        deviceChannels[i] = {1, GameMemory::GetRebasedFunction<Hash>(kChannelHash)(channels[i].name), previous + i, current + i};
    }
    GetField<std::uint32_t>(keyboard, kKeyboardCount) = static_cast<std::uint32_t>(count);
}

bool InvokeRegisteredAction(EAction action, float value, std::int32_t slot)
{
    const auto* declaration = g_pGame->pActions->FindAction(action);
    if (!initialized || !declaration || !std::isfinite(value)) return false;
    const auto* count = reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(kQueueCount));
    auto*** array = reinterpret_cast<Queue***>(GameMemory::Rebase(kQueueArray));
    if (!GameMemory::IsReadable(count) || !GameMemory::IsReadable(array) ||
        !GameMemory::IsReadable(*array, *count * sizeof(Queue*))) return false;
    for (std::uint32_t i = 0; i < *count; ++i)
    {
        auto* queue = (*array)[i];
        if (!GameMemory::IsReadable(queue, sizeof(*queue)) || !queue->enabled || queue->port != slot ||
            !MatchesName(queue->name, declaration->definition.context)) continue;
        const native::ActionData data{static_cast<std::uint32_t>(action), slot, value};
        using Enqueue = bool (CPA_THISCALL*)(Queue*, const native::ActionData*);
        return GameMemory::GetRebasedFunction<Enqueue>(action_native::kEnqueue)(queue, &data);
    }
    return false;
}
} // namespace cpa::nfs
