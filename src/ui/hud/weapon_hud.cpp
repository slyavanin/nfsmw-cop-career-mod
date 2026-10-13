#include "ui/hud/weapon_hud.hpp"
#include "game/game.hpp"
#include "ui/feng/feng_package.hpp"
#include "core/string_hash.hpp"
#include "platform/mw05/native.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

namespace cpa
{
namespace
{
constexpr auto Root = nfs::StringHash::Calculate("COPPLAYER_WEAPON");
constexpr auto Title = nfs::StringHash::Calculate("COPPLAYER_WEAPON_TITLE");
constexpr auto Uses = nfs::StringHash::Calculate("COPPLAYER_WEAPON_USES");
constexpr auto Status = nfs::StringHash::Calculate("COPPLAYER_WEAPON_STATUS");
constexpr auto Accent = nfs::StringHash::Calculate("COPPLAYER_WEAPON_ACCENT");

std::string Text(const char* english, const wchar_t* russian)
{
    char encoded[128]{};
    auto& language = *g_pGame->pUI->pLanguage;
    if (language.IsLanguage(game::frontend_language::Russian) &&
        language.EncodeText(russian, encoded, sizeof(encoded))) return encoded;
    return english;
}
}

void WeaponHUD::Hide()
{
    nfs::CFEngPackage("CopPlayerHUD.fng").SetObjectVisible(Root, false);
}

void WeaponHUD::Update(bool presentationEnabled)
{
    WeaponHudState state;
    if (!presentationEnabled || !g_pGame->pPlatform->GetConfiguration().m_bEnabled ||
        g_pGame->pSound->IsGameAudioPaused() ||
        g_pGame->pUI->pFrontend->IsServiceScreenActive() || g_pGame->pRace->HasPendingResults() ||
        g_pGame->pUI->GetPackage("PostRace_Results.fng").IsLoaded() ||
        !g_pGame->pWeapons->ReadPlayerHud(state))
    {
        Hide();
        return;
    }
    // Resolve game-owned package/nodes every pass; no pointers survive a transition.
    nfs::CFEngPackage package("CopPlayerHUD.fng");
    const auto* equipment = FindEquipment(state.equipment);
    if (!equipment) { Hide(); return; }
    const bool empty = state.remainingUses == 0;
    const bool recharging = !empty && state.cooldownRemainingMs != 0;
    const auto color = empty ? 0xFF888888u : 0xFFFFC373u;
    char uses[32]{};
    std::snprintf(uses, sizeof(uses), "%u/%u", state.remainingUses, state.maximumUses);
    std::string status;
    if (empty)
        status = Text("EMPTY", L"НЕТ ЗАРЯДОВ");
    else if (recharging)
    {
        char seconds[32]{};
        std::snprintf(seconds, sizeof(seconds), " %u", (state.cooldownRemainingMs + 999u) / 1000u);
        status = Text("WAIT", L"ЖДАТЬ") + seconds + Text("s", L"с");
    }
    else
    {
        const auto key = g_pGame->pActions->GetKeyName(state.action);
        status = (key.empty() ? std::string() : "[" + key + "] ") + Text(equipment->GetUseLabel().english, equipment->GetUseLabel().russian);
    }
    const auto title = Text(equipment->GetHudName().english, equipment->GetHudName().russian);
    if (!package.SetLiteralTextNode(Title, title.c_str()) ||
        !package.SetLiteralTextNode(Uses, uses) || !package.SetLiteralTextNode(Status, status.c_str()) ||
        !package.FitTextWidth(Title, 40.0f, .58f) || !package.FitTextWidth(Uses, 26.0f, .64f) ||
        !package.FitTextWidth(Status, 70.0f, .55f))
    {
        Hide();
        return;
    }
    const float progress = empty ? 0.0f : state.cooldownDurationMs
        ? 1.0f - std::min(1.0f, float(state.cooldownRemainingMs) / float(state.cooldownDurationMs)) : 1.0f;
    package.SetObjectColor(Accent, color);
    package.SetObjectColor(Uses, color);
    // Showing the root reveals authored decorations as well. Each registered
    // type declares its own nodes; keep other types' decorations hidden.
    package.SetObjectVisible(Root, true);
    for (const auto* type : GetEquipmentCatalog())
        for (const auto hash : type->GetHudObjects()) package.SetObjectVisible(hash, false);
    for (const auto hash : equipment->GetHudObjects())
    {
        package.SetObjectColor(hash, 0xFFFFFFFFu);
        package.SetObjectVisible(hash, true);
    }
    for (unsigned i = 0; i < 12; ++i)
    {
        char name[48]{};
        std::snprintf(name, sizeof(name), "COPPLAYER_WEAPON_PROGRESS_%u", i);
        const auto hash = nfs::StringHash::Calculate(name);
        package.SetObjectColor(hash, color);
        package.SetObjectVisible(hash, progress >= float(i + 1) / 12.0f);
    }
}
}
