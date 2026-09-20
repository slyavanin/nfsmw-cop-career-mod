#include "nfs/mw05/quick_race_options.hpp"
#include "nfs/quick_race_options.hpp"

#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "nfs/frontend_database.hpp"
#include "nfs/hud_widgets.hpp"
#include "nfs/mw05/native.hpp"

#include <cstring>

namespace cpa::nfs
{
namespace
{
namespace qr = mw05::quick_race_options;

template <typename T>
T Native(std::uintptr_t address)
{
    return reinterpret_cast<T>(GameMemory::Rebase(address));
}

void SetLiteral(void* node, const char* text)
{
    const CFEText label(node);
    if (label.IsValid() && text)
    {
        Native<void(CPA_CDECL*)(void*, std::uint32_t)>(qr::SetTextLanguageHash)(node, 0u);
        label.SetText(text);
    }
}
} // namespace

CQuickRaceOptions* CQuickRaceOptions::s_instance = nullptr;

bool CQuickRaceOptions::Install(const Callbacks& callbacks)
{
    if (m_installed)
    {
        return s_instance == this;
    }
    if (!callbacks.toggle || !callbacks.text || s_instance)
    {
        return false;
    }
    const auto* table = Native<const std::uintptr_t*>(qr::TrafficToggleVtable);
    // Verify all slots before copying the native toggle ABI. Only React and
    // Refresh are replaced; in particular the game retains its own delete.
    constexpr auto& expected = qr::ExpectedTrafficToggleVtable;
    if (!GameMemory::IsReadable(table, sizeof(expected)))
    {
        return false;
    }
    for (std::size_t i = 0; i < m_vtable.size(); ++i)
    {
        if (table[i] != GameMemory::Rebase(expected[i]) ||
            !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(table[i])))
        {
            return false;
        }
        m_vtable[i] = table[i];
    }

    if (
    !GameMemory::MatchesBytes(
    Native<const void*>(qr::ConstructToggle), game::mw05::QuickRaceOptions::ConstructToggleSignature) ||
    !GameMemory::MatchesBytes(Native<const void*>(qr::AddToggle), game::mw05::QuickRaceOptions::AddToggleSignature) ||
    !GameMemory::MatchesBytes(
    Native<const void*>(qr::SelectOption), game::mw05::QuickRaceOptions::SelectOptionSignature) ||
    !GameMemory::MatchesBytes(
    Native<const void*>(qr::SetTextLanguageHash), game::mw05::QuickRaceOptions::SetTextLanguageHashSignature) ||
    !GameMemory::IsExecutableAddress(Native<const void*>(qr::Allocate)))
    {
        return false;
    }
    m_vtable[qr::ReactSlot] = reinterpret_cast<std::uintptr_t>(&React);
    m_vtable[qr::RefreshSlot] = reinterpret_cast<std::uintptr_t>(&Refresh);
    m_callbacks = callbacks;
    auto* call = Native<std::uint8_t*>(qr::SelectCall);
    std::uint8_t replacement[sizeof(qr::SelectCallBytes)] = {0xE8};
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&Select) - reinterpret_cast<std::uintptr_t>(call + sizeof(replacement))
    );
    std::memcpy(replacement + 1, &displacement, sizeof(displacement));
    s_instance = this;
    if (!CodePatcher::Patch(qr::SelectCall, qr::SelectCallBytes, replacement, sizeof(replacement), false))
    {
        s_instance = nullptr;
        return false;
    }
    m_installed = true;
    return true;
}

void CPA_FASTCALL CQuickRaceOptions::Select(void* screen, void*, int index)
{
    if (s_instance && FrontendDatabaseView::Get().IsOfflineQuickRace())
    {
        void* option = Native<void*(CPA_CDECL*)(std::size_t)>(qr::Allocate)(qr::ToggleSize);
        if (option)
        {
            Native<void*(CPA_THISCALL*)(void*, bool)>(qr::ConstructToggle)(option, true);
            *static_cast<std::uintptr_t**>(option) = s_instance->m_vtable.data();
            // Native AddToggle creates both labels and arrows, links the row
            // into the owning list, then invokes our Refresh slot.
            Native<int(CPA_THISCALL*)(void*, void*, int)>(qr::AddToggle)(screen, option, 1);
        }
    }
    Native<void(CPA_THISCALL*)(void*, int)>(qr::SelectOption)(screen, index);
}

void CPA_FASTCALL CQuickRaceOptions::React(void* option, void*, const char*, std::uint32_t message)
{
    if (s_instance && (message == qr::Left || message == qr::Right) &&
        FrontendDatabaseView::Get().IsOfflineQuickRace())
    {
        s_instance->m_callbacks.toggle();
        game::Field<std::uint8_t>(option, qr::Changed) = 1u;
        Refresh(option, nullptr);
    }
}

void CPA_FASTCALL CQuickRaceOptions::Refresh(void* option, void*)
{
    if (!s_instance || !GameMemory::IsReadable(option, qr::ToggleSize))
    {
        return;
    }
    const char* label = nullptr;
    const char* value = nullptr;
    s_instance->m_callbacks.text(label, value);
    SetLiteral(game::Field<void*>(option, qr::Label), label);
    SetLiteral(game::Field<void*>(option, qr::Value), value);
}
} // namespace cpa::nfs
