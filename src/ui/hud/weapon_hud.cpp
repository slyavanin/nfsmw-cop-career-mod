#include "platform/sdk.hpp"
#include "ui/hud/weapon_hud.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FEngPackage.h>
#include <NFSMODSDK/Game.MW05/Resource/StringHash.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

#include <algorithm>
#include <cstdio>
#include <string>

namespace cpa
{
namespace
{
std::uint32_t CardHash(std::size_t slot, const char* suffix = "")
{
    std::string name = slot == 0 ? "COPPLAYER_WEAPON" : "COPPLAYER_WEAPON_2";
    if (*suffix) name += std::string("_") + suffix;
    return nfs::StringHash::Calculate(name.c_str());
}

std::string Text(const char* english, const wchar_t* russian)
{
    char encoded[128]{};
    auto& language = *g_pGame->pUI->pLanguage;
    if (language.IsLanguage(mw05::frontend_language::Russian) &&
        language.EncodeText(russian, encoded, sizeof(encoded))) return encoded;
    return english;
}

void DrawCard(nfs::CFEngPackage& package, std::size_t slot, const WeaponHudState& state)
{
    const auto Root = CardHash(slot);
    // Keep the published FNG node name: older ASIs also resolve TITLE.
    const auto Key = CardHash(slot, "TITLE");
    const auto Uses = CardHash(slot, "USES");
    const auto Status = CardHash(slot, "STATUS");
    const auto Accent = CardHash(slot, "ACCENT");
    const auto* equipment = FindEquipment(state.equipment);
    if (!equipment) { package.SetObjectVisible(Root, false); return; }
    const bool empty = state.remainingUses == 0;
    const bool recharging = !empty && state.cooldownRemainingMs != 0;
    const auto color = empty ? 0xFF888888u : 0xFFFFC373u;
    char uses[32]{};
    std::snprintf(uses, sizeof(uses), "%u/%u", state.remainingUses, state.maximumUses);
    std::string status;
    if (state.pending && state.deployment.phase != EquipmentDeploymentPhase::None)
    {
        status = state.deployment.phase == EquipmentDeploymentPhase::Preparing
            ? Text("PREPARING", L"ПОДГОТОВКА") : Text("DEPLOYING", L"РАЗВЁРТЫВАНИЕ");
        char seconds[16]{};
        std::snprintf(seconds, sizeof(seconds), " %u", (state.deployment.remainingMs + 999u) / 1000u);
        status += seconds + Text("s", L"с");
    }
    else if (state.pending)
        status = Text("REQUESTED", L"ЗАПРОШЕНО");
    else if (state.feedback == WeaponUseResult::NoTarget)
        status = Text("NO TARGET", L"НЕТ ЦЕЛИ");
    else if (state.feedback == WeaponUseResult::DeploymentLimit)
        status = Text("BUSY", L"ЗАНЯТО");
    else if (state.feedback == WeaponUseResult::AlreadyActive)
        status = Text("BLOCK ACTIVE", L"ЗАСЛОН АКТИВЕН");
    else if (state.feedback == WeaponUseResult::PlacementFailed)
        status = Text("FAILED", L"НЕ РАЗМЕЩЕНО");
    else if (state.feedback == WeaponUseResult::Cancelled)
        status = Text("CANCELLED", L"ОТМЕНЕНО");
    else if (state.feedback == WeaponUseResult::NoResources)
        status = Text("NO UNITS", L"НЕТ СИЛ");
    else if (state.feedback == WeaponUseResult::Deployed)
        status = Text("DEPLOYED", L"РАЗВЁРНУТО");
    else if (empty)
        status = Text("EMPTY", L"НЕТ ЗАРЯДОВ");
    else if (recharging)
    {
        char seconds[32]{};
        std::snprintf(seconds, sizeof(seconds), " %u", (state.cooldownRemainingMs + 999u) / 1000u);
        status = Text("WAIT", L"ЖДАТЬ") + seconds + Text("s", L"с");
    }
    else
        status = Text(equipment->GetHudName().english, equipment->GetHudName().russian);
    const auto key = g_pGame->pActions->GetKeyName(state.action);
    const auto keyLabel = key.empty() ? std::string("[-]") : "[" + key + "]";
    if (!package.SetLiteralTextNode(Key, keyLabel.c_str()) ||
        !package.SetLiteralTextNode(Uses, uses) || !package.SetLiteralTextNode(Status, status.c_str()) ||
        !package.FitTextWidth(Key, 18.0f, .52f) || !package.FitTextWidth(Uses, 22.0f, .56f) ||
        !package.FitTextWidth(Status, 60.0f, .54f))
    {
        package.SetObjectVisible(Root, false);
        return;
    }
    const float progress = (empty || state.pending) ? 0.0f : state.cooldownDurationMs
        ? 1.0f - std::min(1.0f, float(state.cooldownRemainingMs) / float(state.cooldownDurationMs)) : 1.0f;
    package.SetObjectColor(Accent, color);
    package.SetObjectColor(Uses, color);
    package.SetObjectColor(Key, 0xFFFFFFFFu);
    package.SetObjectColor(Status, 0xFFFFFFFFu);
    // Showing the root reveals authored decorations as well. Each registered
    // type declares its own nodes; keep other types' decorations hidden.
    package.SetObjectVisible(Root, true);
    for (const auto* type : GetEquipmentCatalog())
        for (const auto* suffix : type->GetHudObjects()) package.SetObjectVisible(CardHash(slot, suffix), false);
    for (const auto* suffix : equipment->GetHudObjects())
    {
        const auto hash = CardHash(slot, suffix);
        package.SetObjectColor(hash, empty ? 0xFF888888u : 0xFFFFFFFFu);
        package.SetObjectVisible(hash, true);
    }
    for (unsigned i = 0; i < 12; ++i)
    {
        char name[48]{};
        std::snprintf(name, sizeof(name), "PROGRESS_%u", i);
        const auto hash = CardHash(slot, name);
        package.SetObjectColor(hash, color);
        package.SetObjectVisible(hash, progress >= float(i + 1) / 12.0f);
    }
}
}

void WeaponHUD::Hide()
{
    nfs::CFEngPackage package("CopPlayerHUD.fng");
    for (std::size_t slot = 0; slot < EquipmentSlotCount; ++slot)
        package.SetObjectVisible(CardHash(slot), false);
}

void WeaponHUD::Update(bool presentationEnabled)
{
    if (!presentationEnabled || !g_pGame->pPlatform->GetConfiguration().m_bEnabled ||
        g_pGame->pSound->IsGameAudioPaused() ||
        g_pGame->pUI->pFrontend->IsServiceScreenActive() || g_pGame->pRace->HasPendingResults() ||
        g_pGame->pUI->GetPackage("PostRace_Results.fng").IsLoaded())
    {
        Hide();
        return;
    }
    std::array<WeaponHudState, EquipmentSlotCount> states{};
    const auto count = g_pGame->pWeapons->ReadPlayerHud(states);
    // Resolve game-owned package/nodes every pass; no pointers survive a transition.
    nfs::CFEngPackage package("CopPlayerHUD.fng");
    for (std::size_t slot = 0; slot < states.size(); ++slot)
    {
        if (slot < count) DrawCard(package, slot, states[slot]);
        else package.SetObjectVisible(CardHash(slot), false);
    }
}
}
