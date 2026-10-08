#include "game/game.hpp"
#include "platform/mw05/quick_race_options.hpp"
#include "race/frontend/quick_race_options.hpp"

#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "ui/frontend/frontend_database.hpp"
#include "platform/mw05/native.hpp"

#include <cstring>

namespace cpa::nfs
{
namespace
{
namespace qr = mw05::quick_race_options;

template <typename T>
T ResolveNativeAddress(std::uintptr_t address)
{
    return reinterpret_cast<T>(GameMemory::Rebase(address));
}
} // namespace

bool CQuickRaceOptions::Install(void (*populate)(void* screen))
{
    if (m_installed)
    {
        return s_instance == this;
    }
    if (!populate || s_instance)
    {
        return false;
    }
    if (!g_pGame->pUI->pControls->InitializeMenuToggles() || !GameMemory::MatchesBytes(
            ResolveNativeAddress<const void*>(qr::SelectOption),
            game::mw05::QuickRaceOptions::SelectOptionSignature))
    {
        return false;
    }
    m_populate = populate;
    auto* call = ResolveNativeAddress<std::uint8_t*>(qr::SelectCall);
    std::uint8_t replacement[sizeof(qr::SelectCallBytes)] = {0xE8};
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&Select) - reinterpret_cast<std::uintptr_t>(call + sizeof(replacement)));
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
        s_instance->m_populate(screen);
    }
    ResolveNativeAddress<void(CPA_THISCALL*)(void*, int)>(qr::SelectOption)(screen, index);
}

CQuickRaceOptions* CQuickRaceOptions::s_instance = nullptr;
} // namespace cpa::nfs
