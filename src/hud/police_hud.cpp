#include "hud/police_hud.hpp"
#include "game/game.hpp"

#include <cstddef>

#include <cstdio>
#include <cstring>

#include "core/logger.hpp"
#include "nfs/hud_minimap.hpp"
#include "nfs/hud_widgets.hpp"

namespace cpa
{
namespace
{
constexpr std::uint32_t kStockPursuitChildHash = 0xC519570Fu;
constexpr std::uint32_t kStockPursuitOverlayHash = 0x8B839091u;
constexpr float kRequestTextWidth = 280.0f;
constexpr DWORD kArrestNoticeDurationMs = 3000u;
constexpr DWORD kArrestNoticeTimeoutMs = 5000u;
constexpr std::uint32_t kArrestNoticeColor = 0x13FF94u;
constexpr int kArrestNoticePriority = 2;

constexpr char kPoliceHudPackageName[] = "CopPlayerHUD.fng";
// Use the same exclusion list on package entry and on subsequent HUD ticks:
// frontend menus can stop HUD updates before the pause check runs again.
constexpr const char* kHudBlockingPackages[] = {
    "Car_Select.fng", "GarageMain.fng", "CustomizeMain.fng", "ShoppingCart.fng",
    "InGameReputationOverview.fng", "InGameRivalChallenge.fng", "InGameRivalBio.fng",
    "InGameRaceSheet.fng", "InGameMilestones.fng", "InGameBounty.fng",
    "SMS_MailBoxes.fng", "SMS_Message.fng"
};
constexpr std::uint32_t kTargetTextHash = 0x8C8A00B4u;
constexpr std::uint32_t kPanelHash = 0x68D3011Du;
constexpr std::uint32_t kLineHash = 0xC51B9B35u;
constexpr std::uint32_t kRequestHash = 0x8D1FD536u;
constexpr std::uint32_t kRequestTargetHash = 0xA9D563FCu;
constexpr std::uint32_t kRequestActionHash = 0x7DA8B393u;
// Top-level group of the native pursuit board, with no parent transform.
constexpr std::uint32_t kStockPursuitRootHash = 0xAB9C1D4Du;
} // namespace

namespace
{
constexpr std::uint32_t RaceHash(const char* name)
{
    std::uint32_t value = 0xFFFFFFFFu;
    while (*name) value = value * 33u + static_cast<unsigned char>(*name++);
    return value;
}
}

bool CPoliceHUD::UpdateRacePanel(const PoliceRacePanel& model)
{
    // A live race can keep ticking underneath the standings frontend.
    // Resume naturally once the native package is closed; keep the race model.
    if (g_pGame->pFrontend->GetPackage("PostRace_Results.fng").IsLoaded())
    {
        HideRacePanel();
        return false;
    }
    constexpr auto root = RaceHash("COPPLAYER_RACE");
    const char* prefix = "COPPLAYER_RACE";
    if (!m_package.IsLoaded()) return false;
    const auto set = [&](const char* name, const char* text)
    {
        char fullName[64]{};
        std::snprintf(fullName, sizeof(fullName), "%s_%s", prefix, name);
        const auto hash = RaceHash(fullName);
        return m_package.SetLiteralTextNode(hash, text) &&
               (!*text || m_package.FitTextWidth(hash, 194.0f, .8f));
    };
    bool ready = set("TITLE", model.title) &&
                 set("COUNT", model.count) &&
                 set("ACTION", model.action) &&
                 set("HINT", model.hint);
    for (int i = 0; i < 8; ++i)
    {
        char name[48]{};
        std::snprintf(name, sizeof(name), "ROW_%d", i);
        ready = set(name, model.rows[i]) && ready;
    }
    if (!ready) { HideRacePanel(); return false; }
    {
        // Compose the actual stock hierarchy, including widescreen placement.
        const auto stock = g_pGame->pFrontend->GetPackage("HUD_SingleRace.fng");
        float x, y, sx, sy, bx, by, bsx, bsy, tx, ty, tsx, tsy;
        if (!stock.GetObjectTransform(0x5D0101F1u, x, y, sx, sy) ||
            !stock.GetObjectTransform(0x5C7A5C8Au, bx, by, bsx, bsy) ||
            !stock.GetObjectTransform(0xB1C5ED0Du, tx, ty, tsx, tsy))
        {
            HideRacePanel();
            return false;
        }
        m_package.SetObjectTransform(root, x + sx * (bx + bsx * tx),
                                     y + sy * (by + bsy * (ty + 3.0f)), sx * bsx * tsx, sy * bsy * tsy);
    }
    m_package.SetObjectVisible(RaceHash("COPPLAYER_RESULTS"), false);
    m_package.SetObjectVisible(root, true);
    {
        const int rows = model.rowCount > 0 && model.rowCount <= 8 ? model.rowCount : 1;
        const float height = (model.hint[0] ? 106.0f : 84.0f) + 22.0f * rows;
        m_package.SetObjectTransform(RaceHash("COPPLAYER_RACE_BACK"), 0, height * .5f - 28.0f, 210, height);
        m_package.SetObjectTransform(RaceHash("COPPLAYER_RACE_ACTION"), 0, 42.0f + 22.0f * rows, .8f, .8f);
        if (model.action[0]) m_package.FitTextWidth(RaceHash("COPPLAYER_RACE_ACTION"), 194, .8f);
        const auto hint = RaceHash("COPPLAYER_RACE_HINT");
        m_package.SetObjectTransform(hint, 0, 64.0f + 22.0f * rows, .7f, .7f);
        if (model.hint[0]) m_package.FitTextWidth(hint, 194, .7f);
        m_package.SetObjectVisible(hint, model.hint[0] != '\0');
        const auto highlight = RaceHash("COPPLAYER_RACE_SELECTED");
        if (model.selectedRow >= 0 && model.selectedRow < 8)
            m_package.SetObjectTransform(highlight, 0, 38.0f + model.selectedRow * 22.0f, 210, 21);
        m_package.SetObjectVisible(highlight, model.selectedRow >= 0 && model.selectedRow < 8);
        const auto progress = RaceHash("COPPLAYER_RACE_PROGRESS");
        const bool showProgress = model.arrestProgress > 0.0f && model.arrestProgress <= 1.0f;
        if (showProgress)
            m_package.SetObjectTransform(progress, -95.0f + 95.0f * model.arrestProgress,
                                         34.0f + 22.0f * rows, 190.0f * model.arrestProgress, 3);
        m_package.SetObjectVisible(progress, showProgress);
        for (int i = 0; i < 8; ++i)
        {
            char name[48]{};
            std::snprintf(name, sizeof(name), "COPPLAYER_RACE_BACK_%d", i);
            m_package.SetObjectVisible(RaceHash(name), i < model.rowCount);
        }
        SuppressStockRaceBoard();
    }
    return true;
}

bool CPoliceHUD::UpdateRaceResults(const PoliceRacePanel& model)
{
    // Reuse the native table: its amber type, shadows, striped backing and
    // frontend animations remain owned by PostRace_Results, not by the HUD.
    HideRacePanel();
    const auto table = g_pGame->pFrontend->GetPackage("PostRace_Results.fng");
    if (!table.IsLoaded()) return false;
    bool ready = true;
    const auto text = [&](std::uint32_t hash, const char* value, float width, float scale = .8f)
    {
        ready = table.SetLiteralTextNode(hash, value) && ready;
        if (*value) ready = table.FitTextWidth(hash, width, scale) && ready;
    };
    text(0x848122A4u, model.title, 470, .9f);
    text(0xB7CD77E5u, model.title, 470, .9f); // Native title shadow.
    text(0x586AB4A6u, model.count, 510);
    text(0x44AC8987u, "", 1);
    text(0x30EE5E68u, "", 1);
    constexpr std::uint32_t rows[] = {0x57F17624u, 0xA4EBB2E5u, 0xF1E5EFA6u, 0x3EE02C67u};
    for (const auto row : rows) table.SetObjectVisible(row, true);
    table.SetObjectVisible(0x586AB4A6u, true);
    for (unsigned i = 0; i < 11; ++i)
    {
        const auto position = i < 9 ? 0x38B136A8u + i : 0x4ED80BD8u + i - 9;
        const auto name = i < 9 ? 0x85AB7369u + i : 0x3B19E0B9u + i - 9;
        const auto time = i < 9 ? 0xD2A5B02Au + i : 0x275BB59Au + i - 9;
        char label[192]{};
        const char* value = "";
        if (i < 4)
        {
            std::snprintf(label, sizeof(label), "%s", model.rows[i]);
            if (auto* separator = std::strchr(label, ':'))
            {
                *separator = '\0';
                value = separator + 1;
                while (*value == ' ') ++value;
            }
        }
        text(position, label, 370);
        text(name, "", 1);
        text(time, value, 135);
        // Native standings may have fewer than four racers. Enable our four
        // metric labels explicitly after restoring the four native row groups.
        table.SetObjectVisible(position, i < 4);
        table.SetObjectVisible(time, i < 4);
    }
    return ready;
}

void CPoliceHUD::HideRacePanel()
{
    m_package.SetObjectVisible(RaceHash("COPPLAYER_RACE"), false);
    m_package.SetObjectVisible(RaceHash("COPPLAYER_RESULTS"), false);
}

void CPoliceHUD::SuppressStockRaceBoard()
{
    const auto stock = g_pGame->pFrontend->GetPackage("HUD_SingleRace.fng");
    // Never show/hide their common parent: it also owns the speedometer.
    const bool rows = stock.SetObjectVisible(0x5ED609A1u, false);
    const bool timing = stock.SetObjectVisible(0xB1C5ED0Du, false);
    m_raceBoardHidden = m_raceBoardHidden || rows || timing;
}

void CPoliceHUD::RestoreStockRaceBoard()
{
    if (!m_raceBoardHidden) return;
    const auto stock = g_pGame->pFrontend->GetPackage("HUD_SingleRace.fng");
    stock.SetObjectVisible(0x5ED609A1u, true);
    stock.SetObjectVisible(0xB1C5ED0Du, true);
    m_raceBoardHidden = false;
}

CPoliceHUD::CPoliceHUD() :
    m_package(kPoliceHudPackageName)
{
}

void CPoliceHUD::Reset()
{
    m_state = {};
    ClearArrestExperience();
}

bool CPoliceHUD::SetPoliceMinimapEnabled(bool bEnabled)
{
    if (m_state.m_bPoliceMinimapEnabled == bEnabled)
    {
        return false;
    }
    m_state.m_bPoliceMinimapEnabled = bEnabled;
    if (!bEnabled)
    {
        m_state.m_bMinimapStyleLogged = false;
    }
    return true;
}

bool CPoliceHUD::ApplyPoliceMinimapStyle(nfs::CHudMinimap& minimap, bool bPursuitActive)
{
    if (!m_state.m_bPoliceMinimapEnabled)
    {
        return false;
    }
    return minimap.SetPolicePlayerState(bPursuitActive ? nfs::ePPMS_Pursuit : nfs::ePPMS_Patrol);
}

void CPoliceHUD::HidePlayerPursuitMeters(nfs::CHudWidgetArray& hud)
{
    hud.GetBustedMeter().HideAndReset();
    hud.GetGetAwayMeter().Hide();
}

bool CPoliceHUD::UpdateTargetPanel(nfs::CHudWidgetArray& hud, const SPoliceHUDPanelModel& model)
{
    if ((!model.m_bRaceObjective && (!hud.GetPursuitBoard().IsValid() || !model.m_bAssignedPursuitTarget)) ||
        !model.m_szTarget[0])
    {
        HideCustomTargetPanel();
        return false;
    }
    // Both root groups share FEng's viewport space. Copy the live stock
    // transform; local offsets and visual scale belong to the FNG layout.
    const auto stock = g_pGame->pFrontend->GetPackage("HUD_SingleRace.fng");
    float x, y, sx, sy;
    float lineX, lineY, width, height;
    if (!stock.GetObjectTransform(kStockPursuitRootHash, x, y, sx, sy) || !m_package.
        GetObjectTransform(kLineHash, lineX, lineY, width, height) || !m_package.
        SetObjectTransform(kPanelHash, x, y, sx, sy) || !m_package.SetLiteralTextNode(kTargetTextHash, model.m_szTarget)
        || !m_package.FitTextWidth(kTargetTextHash, width, 1.0f) || !m_package.SetObjectVisible(kPanelHash, true)
        || !m_package.SetObjectVisible(kTargetTextHash, true))
    {
        HideCustomTargetPanel();
        return false;
    }
    if (!m_state.m_bCustomPackageLogged)
    {
        g_pGame->pPlatform->pLogger->Write(
            "CopPlayerHUD graphical target group connected to stock pursuit board",
            true
        );
        m_state.m_bCustomPackageLogged = true;
    }
    m_state.m_bTargetPanelVisible = true;
    return true;
}

void CPoliceHUD::HideTargetPanel(nfs::CHudWidgetArray&)
{
    HideCustomTargetPanel();
    ForgetTargetPanel();
}

void CPoliceHUD::HideCustomTargetPanel()
{
    HidePursuitRequest();
    HideRacePanel();
    // Native 0x00514C70 recursively hides type-5 children. Resolve afresh even
    // on pause entry, when HudWidgetArray is no longer ticking.
    m_package.SetObjectVisible(kPanelHash, false);
    // Fail closed with an older installed text-only resource as well.
    m_package.SetObjectVisible(kTargetTextHash, false);
    m_package.SetObjectVisible(kStockPursuitChildHash, false);
    m_package.SetObjectVisible(kStockPursuitOverlayHash, false);
    m_state.m_bTargetPanelVisible = false;
}

bool CPoliceHUD::UpdatePursuitRequest(const char* target, const char* action)
{
    if (IsServiceScreenActive() || !m_package.SetLiteralTextNode(kRequestTargetHash, target) || !m_package.
        SetLiteralTextNode(kRequestActionHash, action) || !m_package.FitTextWidth(
            kRequestTargetHash,
            kRequestTextWidth,
            1.0f
        ) || (action && *action && !m_package.FitTextWidth(kRequestActionHash, kRequestTextWidth, 1.0f)) || !m_package.SetObjectVisible(
            kRequestHash,
            true
        ))
    {
        HidePursuitRequest();
        return false;
    }
    return true;
}

void CPoliceHUD::HidePursuitRequest()
{
    m_package.SetObjectVisible(kRequestHash, false);
}

bool CPoliceHUD::IsServicePackage(const char* name)
{
    if (!name) return false;
    for (const char* package : kHudBlockingPackages)
    {
        if (!lstrcmpiA(name, package)) return true;
    }
    return false;
}

bool CPoliceHUD::IsServiceScreenActive()
{
    for (const char* name : kHudBlockingPackages)
    {
        if (g_pGame->pFrontend->GetPackage(name).IsLoaded())
        {
            return true;
        }
    }
    return false;
}

void CPoliceHUD::QueueServiceNotice(const char* text)
{
    if (text && *text) m_arrestNotices.emplace_back(text);
}

void CPoliceHUD::QueueArrestExperience(const char* vehicleName, std::uint32_t experience)
{
    if (!experience)
    {
        return;
    }
    static constexpr std::size_t kTextCapacity = 256;
    char text[kTextCapacity]{};
    std::snprintf(
        text,
        sizeof(text),
        "%s\n+%lu XP",
        vehicleName && *vehicleName ? vehicleName : "RACER",
        static_cast<unsigned long>(experience)
    );
    m_arrestNotices.emplace_back(text);
}

bool CPoliceHUD::ShowArrestExperience(nfs::CHudWidgetArray& hud)
{
    const auto now = GetTickCount();
    if (m_arrestNoticeVisible)
    {
        if (now - m_arrestNoticeAt < kArrestNoticeDurationMs)
        {
            return true;
        }
        m_arrestNoticeVisible = false;
    }
    if (m_arrestNotices.empty())
    {
        return false;
    }
    if (!m_arrestNoticeWaiting)
    {
        m_arrestNoticeAt = now;
        m_arrestNoticeWaiting = true;
    }
    // Native takedown call 0x595C8C uses priority 2 and color 0x13FF94.
    // Use its generic-message presentation without a police-takedown icon.
    if (hud.GetGenericMessage().Request(m_arrestNotices.front().c_str(), kArrestNoticePriority, kArrestNoticeColor))
    {
        m_arrestNotices.pop_front();
        m_arrestNoticeAt = now;
        m_arrestNoticeVisible = true;
        m_arrestNoticeWaiting = false;
        return true;
    }
    // A missing HUD or a terminal higher-priority message must not strand results.
    if (now - m_arrestNoticeAt >= kArrestNoticeTimeoutMs)
    {
        g_pGame->pPlatform->pLogger->Write("Police arrest XP notification unavailable", true);
        m_arrestNotices.pop_front();
        m_arrestNoticeWaiting = false;
    }
    return !m_arrestNotices.empty();
}

void CPoliceHUD::ClearArrestExperience()
{
    m_arrestNotices.clear();
    m_arrestNoticeVisible = false;
    m_arrestNoticeWaiting = false;
    m_arrestNoticeAt = 0u;
}

SPoliceHUDState& CPoliceHUD::GetState()
{
    return m_state;
}

void CPoliceHUD::ForgetTargetPanel()
{
    m_state.m_pTargetText = nullptr;
    m_state.m_pHeatText = nullptr;
    m_state.m_pStatusText = nullptr;
    m_state.m_pFallbackText = nullptr;
    m_state.m_fFallbackOriginalX = 0.0f;
    m_state.m_fFallbackOriginalY = 0.0f;
    m_state.m_bFallbackPositionCaptured = false;
    m_state.m_bTargetPanelVisible = false;
    m_state.m_szTargetText[0] = '\0';
    m_state.m_szHeatText[0] = '\0';
    m_state.m_szStatusText[0] = '\0';
}
} // namespace cpa
