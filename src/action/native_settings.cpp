#include "action/native_settings.hpp"
#include "game/game.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/function_detour.hpp"
#include "platform/mw05/action_settings.hpp"
#include "platform/mw05/constants.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <vector>

namespace cpa::nfs
{
namespace
{
using namespace action_settings;
using Binding = action_registry::KeyBinding;
using Channel = action_registry::KeyboardChannel;
using Bindings = std::array<Binding, 4>;
Channel* channels = nullptr;
FunctionDetour build, refresh, unchanged, cancel, commit, load, size;
struct AppliedPatch { const Site* site; std::array<std::uint8_t, 8> bytes; };
std::vector<AppliedPatch> patches;
struct MenuState
{
    void* screen = nullptr;
    int device = 0;
    std::vector<Bindings> saved;
} menu;
struct ArchiveEntry { char name[kNameCapacity]; Bindings bindings; };
struct Archive
{
    std::uint32_t magic, version, size, count;
    ArchiveEntry entries[kArchiveCapacity];
};
static_assert(sizeof(Archive) == kArchiveSize);
std::array<std::string, action_registry::kMaxAddedActions> labels;

const auto& Actions() { return g_pGame->pActions->RegisteredActions(); }
template<class T> T& Field(void* p, std::size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(p) + offset);
}
template<class F> F Native(std::uintptr_t address) { return GameMemory::RebasedFunction<F>(address); }
Bindings Read(std::size_t i)
{
    Bindings result;
    std::copy_n(channels[action_registry::kStockChannels + i].bindings, 4, result.begin());
    return result;
}
void Write(std::size_t i, const Bindings& value)
{
    std::copy(value.begin(), value.end(), channels[action_registry::kStockChannels + i].bindings);
}
void Defaults()
{
    for (std::size_t i = 0; i < Actions().size(); ++i)
        Write(i, {{{1, static_cast<std::uint32_t>(Actions()[i].definition.key), 0}, {}, {}, {}}});
}
int ChannelIndex(int device, int row)
{
    if (device == 1 && row >= static_cast<int>(kStockKeyboardRows) &&
        row < static_cast<int>(kStockKeyboardRows + Actions().size()))
        return static_cast<int>(action_registry::kStockChannels) + row - kStockKeyboardRows;
    return row;
}
std::uint32_t LabelHash(std::size_t i)
{
    return Native<std::uint32_t(CPA_CDECL*)(const char*)>(kHashName)(Actions()[i].definition.name.c_str());
}
bool TextSource(void*, std::uint32_t key, const char*& text)
{
    for (std::size_t i = 0; i < Actions().size(); ++i)
    {
        if (key != LabelHash(i)) continue;
        const auto& definition = Actions()[i].definition;
        auto& label = labels[i];
        char encoded[256]{};
        auto* language = g_pGame->pFrontend->pLanguage;
        if (!definition.russianLabel.empty() && language->IsLanguage(game::frontend_language::Russian) &&
            language->EncodeText(definition.russianLabel.c_str(), encoded, sizeof(encoded))) label = encoded;
        else label = definition.label.empty() ? definition.name : definition.label;
        text = label.c_str();
        return true;
    }
    return false;
}
void Redraw(void* screen)
{
    auto* list = static_cast<std::uint8_t*>(screen) + kMenuList;
    auto** vtable = Field<void**>(list, 0);
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(vtable[2])(list);
}
void UpdateRows(void* screen)
{
    if (menu.screen != screen || menu.device != 1) return;
    auto* list = static_cast<std::uint8_t*>(screen) + kMenuList;
    const auto columns = Field<int>(screen, kMenuColumns);
    for (std::size_t i = 0; i < menu.saved.size(); ++i)
        for (int column = 0; column < 2; ++column)
        {
            auto* row = Native<void*(CPA_THISCALL*)(void*, int)>(kRowAt)(
                list, static_cast<int>(kStockKeyboardRows + i) * columns + column);
            if (!row) continue;
            Native<void(CPA_CDECL*)(char*, int, int, bool)>(kFormatBinding)(
                static_cast<char*>(row) + kRowText, 1, action_registry::kStockChannels + i, column == 0);
        }
    Redraw(screen);
}
void CPA_FASTCALL OnBuild(void* screen, void*)
{
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(build.trampoline)(screen);
    menu = {};
    menu.screen = screen;
    menu.device = Field<int>(screen, kMenuDevice);
    if (menu.device != 1) return;
    auto* list = static_cast<std::uint8_t*>(screen) + kMenuList;
    for (std::size_t i = 0; i < Actions().size(); ++i)
    {
        // Native rows are allocated/constructed exactly as in 52AD4C..52AE06.
        for (int column = 0; column < 2; ++column)
        {
            auto* row = Native<void*(CPA_CDECL*)(std::size_t)>(kAllocate)(kRowSize);
            if (!row) return;
            Native<void*(CPA_THISCALL*)(void*, std::uint32_t)>(kRowConstruct)(row, LabelHash(i));
            Native<void(CPA_CDECL*)(char*, int, int, bool)>(kFormatBinding)(
                static_cast<char*>(row) + kRowText, 1, action_registry::kStockChannels + i, column == 0);
            Native<void(CPA_THISCALL*)(void*, void*)>(kAppendRow)(list, row);
        }
        menu.saved.push_back(Read(i));
    }
    Redraw(screen);
}
void CPA_FASTCALL OnRefresh(void* screen, void*)
{
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(refresh.trampoline)(screen);
    UpdateRows(screen);
}
bool CPA_FASTCALL OnUnchanged(void* screen, void*)
{
    if (!reinterpret_cast<bool(CPA_THISCALL*)(void*)>(unchanged.trampoline)(screen)) return false;
    if (menu.screen == screen && menu.device == 1)
        for (std::size_t i = 0; i < menu.saved.size(); ++i)
        {
            const auto current = Read(i);
            if (std::memcmp(current.data(), menu.saved[i].data(), sizeof(Binding) * 2)) return false;
        }
    return true;
}
void CPA_FASTCALL OnCancel(void* screen, void*)
{
    if (menu.screen == screen && menu.device == 1)
        for (std::size_t i = 0; i < menu.saved.size(); ++i)
        {
            auto current = Read(i);
            std::copy_n(menu.saved[i].begin(), 2, current.begin());
            Write(i, current);
        }
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(cancel.trampoline)(screen);
}
void CPA_FASTCALL OnDefaults(void* keyboard, void*)
{
    Native<void(CPA_THISCALL*)(void*)>(kDefaults)(keyboard);
    Defaults();
}
void CPA_FASTCALL OnCapture(void* keyboard, void*, int device, int row, bool primary)
{
    Native<void(CPA_THISCALL*)(void*, int, int, bool)>(kBeginCapture)(keyboard, device, ChannelIndex(device, row), primary);
}
void CPA_FASTCALL OnClear(void* keyboard, void*, int device, int row, bool primary)
{
    Native<void(CPA_THISCALL*)(void*, int, int, bool)>(kClearBinding)(keyboard, device, ChannelIndex(device, row), primary);
}
std::uint32_t CPA_CDECL OnLabel(int row)
{
    return Native<std::uint32_t(CPA_CDECL*)(int)>(kActionLabelHash)(ChannelIndex(menu.device, row));
}
void CPA_FASTCALL OnCommit(void* keyboard, void*, void* event, const Binding* binding)
{
    const Binding value = *binding;
    const auto selected = Field<int>(keyboard, kCaptureChannel);
    const auto slot = Field<int>(keyboard, kCaptureSlot);
    if (selected >= static_cast<int>(action_registry::kStockChannels) &&
        (value.type != 1 || value.code == 0 || value.code >= 256 || value.extra != 0)) return;
    reinterpret_cast<void(CPA_THISCALL*)(void*, void*, const Binding*)>(commit.trampoline)(keyboard, event, binding);
    // Stock conflict resolution visits channels 0..18. Extend it to declarations,
    // without allowing a gameplay rebind to clear reserved frontend channels.
    if (slot < 0 || slot > 3) return;
    const int first = slot < 2 ? 0 : 2;
    for (std::size_t i = 0; i < Actions().size(); ++i)
    {
        const int channel = action_registry::kStockChannels + i;
        if (channel == selected) continue;
        auto* bindings = channels[channel].bindings;
        if (!std::memcmp(&bindings[first], &value, sizeof(value)))
        {
            bindings[first] = bindings[first + 1];
            bindings[first + 1] = {};
        }
        else if (!std::memcmp(&bindings[first + 1], &value, sizeof(value))) bindings[first + 1] = {};
    }
}

std::uint8_t* CPA_CDECL OnWrite(std::uint8_t* begin, std::uint8_t* end)
{
    auto* next = Native<std::uint8_t*(CPA_CDECL*)(std::uint8_t*, std::uint8_t*)>(kWriteBindings)(begin, end);
    if (next > end || static_cast<std::size_t>(end - next) < sizeof(Archive) + 16) return next;
    Archive archive{};
    archive.magic = kArchiveMagic;
    archive.version = kArchiveVersion;
    archive.size = sizeof(archive);
    archive.count = static_cast<std::uint32_t>(Actions().size());
    for (std::size_t i = 0; i < Actions().size(); ++i)
    {
        std::memcpy(archive.entries[i].name, Actions()[i].definition.name.c_str(), Actions()[i].definition.name.size() + 1);
        archive.entries[i].bindings = Read(i);
    }
    std::memcpy(next, &archive, sizeof(archive));
    return next + sizeof(archive);
}
std::uint8_t* CPA_CDECL OnRead(std::uint8_t* begin, std::uint8_t* end)
{
    auto* next = Native<std::uint8_t*(CPA_CDECL*)(std::uint8_t*, std::uint8_t*)>(kReadBindings)(begin, end);
    Defaults();
    if (next > end || static_cast<std::size_t>(end - next) < sizeof(Archive) + 16) return next;
    Archive archive;
    std::memcpy(&archive, next, sizeof(archive));
    if (archive.magic != kArchiveMagic || archive.version != kArchiveVersion ||
        archive.size != sizeof(archive) || archive.count > kArchiveCapacity) return next;
    for (std::size_t i = 0; i < archive.count; ++i)
    {
        const auto& entry = archive.entries[i];
        if (!std::memchr(entry.name, 0, sizeof(entry.name))) continue;
        // Added actions currently expose keyboard bindings only. Reject malformed
        // serialized codes before they can reach the native device evaluator.
        bool valid = true;
        for (std::size_t slot = 0; slot < 4; ++slot)
        {
            const auto& b = entry.bindings[slot];
            if (slot < 2) valid &= b.type == 0 || (b.type == 1 && b.code > 0 && b.code < 256 && b.extra == 0);
            else valid &= b.type == 0;
        }
        if (!valid) continue;
        for (std::size_t j = 0; j < Actions().size(); ++j)
            if (Actions()[j].definition.name == entry.name) { Write(j, entry.bindings); break; }
    }
    return next + sizeof(archive);
}
bool CPA_FASTCALL OnLoad(void* profile, void*, void* buffer, std::uint32_t bytes, int skipCareer, int player)
{
    std::vector<Bindings> previous;
    for (std::size_t i = 0; i < Actions().size(); ++i) previous.push_back(Read(i));
    const bool accepted = reinterpret_cast<bool(CPA_THISCALL*)(void*, void*, std::uint32_t, int, int)>(load.trampoline)(
        profile, buffer, bytes, skipCareer, player);
    if (!accepted)
        for (std::size_t i = 0; i < previous.size(); ++i) Write(i, previous[i]);
    return accepted;
}
std::uint32_t CPA_FASTCALL OnSize(void* owner, void*, bool partial)
{
    return reinterpret_cast<std::uint32_t(CPA_THISCALL*)(void*, bool)>(size.trampoline)(owner, partial) + kArchiveSize;
}
std::uint32_t CPA_CDECL OnReadSize(std::uint32_t value, int bits, int stream)
{
    const auto actual = Native<std::uint32_t(CPA_CDECL*)(std::uint32_t, int, int)>(kReadSizeValue)(
        value, bits, stream);
    auto* operation = *reinterpret_cast<void**>(GameMemory::Rebase(kSaveOperation));
    if (GameMemory::IsReadable(operation, 0xC4))
    {
        auto& expected = Field<std::uint32_t>(operation, 0xC0);
        // 519347 rejects a different size BEFORE handing the allocated buffer
        // to the reader. Keep the larger allocation, but use the stock payload
        // length for this read and its later native checksum verification.
        // Native type/status checks and every other size remain unchanged.
        if (expected == kStockProfileSize + kArchiveSize && actual == kStockProfileSize)
        {
            expected = actual;
            runtime::CPlatformSystem::LogMessage("legacy profile size accepted for native read");
        }
    }
    return actual;
}
bool Patch(const Site& site, std::uint32_t value)
{
    AppliedPatch patch{&site, {}};
    std::copy_n(site.bytes, site.size, patch.bytes.begin());
    std::memcpy(patch.bytes.data() + site.operand, &value, sizeof(value));
    if (!CodePatcher::Patch(site.address, site.bytes, patch.bytes.data(), site.size, false)) return false;
    patches.push_back(patch);
    return true;
}
bool Call(const Site& site, const void* callback)
{
    return Patch(site, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(callback) -
                                               (GameMemory::Rebase(site.address) + 5)));
}
void Rollback()
{
    for (auto it = patches.rbegin(); it != patches.rend(); ++it)
        CodePatcher::Patch(it->site->address, it->site->bytes, it->bytes.data(), it->site->size, true);
    patches.clear();
    for (auto* hook : {&build, &refresh, &unchanged, &cancel, &commit, &load, &size}) hook->Restore();
}
} // namespace

bool CanInstallActionSettings()
{
    const auto* database = reinterpret_cast<void* const*>(GameMemory::Rebase(action_settings::kFrontendDatabase));
    return GameMemory::IsReadable(database) &&
           GameMemory::IsReadable(*database, action_settings::kProfileSnapshot + sizeof(void*)) &&
           Field<void*>(*database, action_settings::kProfileSnapshot) == nullptr;
}

bool InstallActionSettings(Channel* table)
{
    for (const auto& contract : kContracts)
        if (!GameMemory::MatchesCode(contract.address, contract.bytes, contract.size)) return false;
    channels = table;
    bool ok = true;
    for (std::size_t i = 0; ok && i < std::size(kBindingSites); ++i)
        ok = Patch(kBindingSites[i], reinterpret_cast<std::uintptr_t>(table) + kBindingOffsets[i]);
    for (const auto& site : kSizeSites)
    {
        if (!ok) break;
        std::uint32_t original;
        std::memcpy(&original, site.bytes + site.operand, sizeof(original));
        ok = Patch(site, original + kArchiveSize);
    }
#define ATTACH(object, Name, callback) \
    if (ok) ok = object.Attach(k##Name, reinterpret_cast<const void*>(&callback), k##Name##Bytes, sizeof(k##Name##Bytes))
    ATTACH(build, BuildMenu, OnBuild);
    ATTACH(refresh, RefreshMenu, OnRefresh);
    ATTACH(unchanged, MenuUnchanged, OnUnchanged);
    ATTACH(cancel, CancelMenu, OnCancel);
    ATTACH(commit, CommitBinding, OnCommit);
    ATTACH(load, LoadProfile, OnLoad);
    ATTACH(size, ProfileSize, OnSize);
#undef ATTACH
#define CALL(Name, callback) if (ok) ok = Call(k##Name[0], reinterpret_cast<const void*>(&callback))
    CALL(WriteCall, OnWrite);
    CALL(ReadCall, OnRead);
    CALL(DefaultsCall, OnDefaults);
    CALL(ReadSizeCall, OnReadSize);
    CALL(CaptureCall, OnCapture);
    CALL(ClearCall, OnClear);
    CALL(LabelCall, OnLabel);
#undef CALL
    if (ok) ok = g_pGame->pFrontend->pLanguage->AddTextSource(&TextSource, table);
    if (!ok) { Rollback(); channels = nullptr; }
    return ok;
}
std::string RegisteredActionKeyName(EAction id)
{
    if (!channels) return "-";
    for (std::size_t i = 0; i < Actions().size(); ++i)
    {
        if (Actions()[i].id != id) continue;
        const auto current = Read(i);
        char text[260]{};
        const bool primary = current[0].type != 0 || current[1].type == 0;
        Native<void(CPA_CDECL*)(char*, int, int, bool)>(kFormatBinding)(text, 1, action_registry::kStockChannels + i, primary);
        std::string result = text;
        if (current[0].type && current[1].type)
        {
            Native<void(CPA_CDECL*)(char*, int, int, bool)>(kFormatBinding)(text, 1, action_registry::kStockChannels + i, false);
            result += " / ";
            result += text;
        }
        return result;
    }
    return "-";
}
} // namespace cpa::nfs
