#pragma once

#include "action/action.hpp"
#include "platform/mw05/action.hpp"
#include <array>

namespace cpa::nfs::action_registry
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// All addresses are preferred VA (PE32/i386, base 00400000).
inline constexpr std::size_t kStockActions = 138;
inline constexpr std::size_t kStockChannels = 76;
inline constexpr std::size_t kMaxAddedActions = 32;
inline constexpr std::uintptr_t kDictionary = 0x009203C8;
inline constexpr std::uintptr_t kNames = 0x008F6728;
inline constexpr std::uintptr_t kKeyboardBindings = 0x0091F418;
inline constexpr std::uintptr_t kQueueArray = 0x00920E4C;
inline constexpr std::uintptr_t kQueueCount = 0x00920E54;
inline constexpr std::uintptr_t kChannelHash = 0x005CC240;
inline constexpr std::uintptr_t kManager = 0x00634370;
inline constexpr std::uintptr_t kKeyboardVtable = 0x008A7B9C;
inline constexpr std::uintptr_t kApplicationActive = 0x00982BEC;
inline constexpr std::size_t kDeviceChannels = 0x18;
inline constexpr std::size_t kDevicePrevious = 0x1C;
inline constexpr std::size_t kDeviceCurrent = 0x20;
inline constexpr std::size_t kDevicePort = 0x24;
inline constexpr std::size_t kKeyboardCount = 0x1838;

// 886940 builds this registry via 5D2AC0. Constructor creates two sorted
// native indexes; destructor 5D0560 releases their shared native allocation.
struct NameEntry { std::uint32_t id; const char* name; };
struct Dictionary { std::uint32_t count; NameEntry* table; NameEntry* byName; NameEntry* byId; };
// 628940 evaluates these bindings through the stock DirectInput device.
struct KeyBinding { std::uint32_t type; std::uint32_t code; std::uint32_t extra; };
struct KeyboardChannel { const char* name; KeyBinding bindings[4]; };
struct DeviceChannel { std::uint32_t type; std::uint32_t nameHash; float* previous; float* current; };
// 647B16..647B70 assembles/inserts a mapping; 635250 copies 7 words.
struct MappingData
{
    std::uint32_t mode;
    float lower;
    float upper;
    std::uint32_t action;
    std::int32_t channel;
    float previous;
    float current;
};
struct MappingNode { MappingNode* next; MappingNode* previous; MappingData data; };
struct MappingList { void* reserved; MappingNode* head; std::uint32_t count; };
static_assert(sizeof(NameEntry) == 8 && sizeof(Dictionary) == 16);
static_assert(sizeof(KeyboardChannel) == 0x34 && sizeof(DeviceChannel) == 16);
static_assert(sizeof(MappingData) == 0x1C && sizeof(MappingNode) == 0x24);
inline constexpr std::uintptr_t kMappingUpdate = 0x006448E0;
inline constexpr std::uint8_t kMappingUpdateBytes[] = {0x83, 0xEC, 0x14, 0x55, 0x57};
inline constexpr std::uintptr_t kDictionaryConstruct = 0x005D2AC0;
inline constexpr std::uint8_t kDictionaryConstructBytes[] = {0x53, 0x8B, 0x5C, 0x24, 0x08};
inline constexpr std::uintptr_t kDictionaryDestroy = 0x005D0560;
inline constexpr std::uint8_t kDictionaryDestroyBytes[] = {0x8B, 0x51, 0x08, 0x85, 0xD2};
inline constexpr std::uintptr_t kMappingNode = 0x00635250;
inline constexpr std::uint8_t kMappingNodeBytes[] = {0x6A, 0x00, 0x6A, 0x24, 0xB9, 0x30, 0x5B, 0x92, 0x00};
inline constexpr std::uintptr_t kMappingGrow = 0x00645F10;
inline constexpr std::uint8_t kMappingGrowBytes[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00};
inline constexpr std::uintptr_t kKeyboardBase = 0x00634AE1;
inline constexpr std::uint8_t kKeyboardBaseBytes[] = {0xBB, 0x1C, 0xF4, 0x91, 0x00};
inline constexpr std::uintptr_t kKeyboardEnd = 0x00634B30;
inline constexpr std::uint8_t kKeyboardEndBytes[] = {0x81, 0xFB, 0x8C, 0x03, 0x92, 0x00};
inline constexpr std::uintptr_t kBindingBase = 0x00628955;
inline constexpr std::uint8_t kBindingBaseBytes[] = {0x05, 0x18, 0xF4, 0x91, 0x00};
inline constexpr std::uintptr_t kLookupName = 0x00626CD0;
inline constexpr std::uint8_t kLookupNameBytes[] = {0x8B, 0x15, 0x2C, 0x67, 0x8F, 0x00};
inline constexpr std::uintptr_t kLookupTable = 0x00626CD8;
inline constexpr std::uint8_t kLookupTableBytes[] = {0xB8, 0x28, 0x67, 0x8F, 0x00};
} // namespace cpa::nfs::action_registry

namespace cpa::nfs
{
// Installation validates contracts only. Native allocation/publication occurs
// at the next input pump, before device and action mapping updates.
bool InstallActionRegistryHooks();
void RestoreActionRegistryHooks();
void InitializeActionRegistry();
void PrepareActionKeyboard(void* keyboard);
bool InvokeRegisteredAction(EAction action, float value, std::int32_t slot);
} // namespace cpa::nfs
