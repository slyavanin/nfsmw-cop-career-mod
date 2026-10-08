#include "hud/police_hud.hpp"
#include "game/game.hpp"

#include <cstddef>

#include <cstdio>
#include <cstring>

#include "platform/logger.hpp"
#include "hud/hud_minimap.hpp"
#include "hud/hud_widgets.hpp"
#include "hud/race_hud.hpp"
#include "hud/race_results.hpp"
#include "core/string_hash.hpp"

namespace cpa
{
namespace
{
// Geometry of the mod-owned FNG panel, in its local coordinate system.
struct PoliceRacePanelLayout final
{
    static constexpr float TextWidth = 194.0f;
    static constexpr float TextScale = 0.8f;
    static constexpr float HintScale = 0.7f;
    static constexpr float NativeTimingOffset = 3.0f;
    static constexpr float RowHeight = 22.0f;
    static constexpr float PanelWidth = 210.0f;
    static constexpr float BaseHeight = 84.0f;
    static constexpr float HeightWithHint = 106.0f;
    static constexpr float BackgroundOffset = 28.0f;
    static constexpr float ActionOffset = 42.0f;
    static constexpr float HintOffset = 64.0f;
    static constexpr float SelectionOffset = 38.0f;
    static constexpr float SelectionHeight = 21.0f;
    static constexpr float ProgressOffset = 34.0f;
    static constexpr float ProgressWidth = 190.0f;
    static constexpr float ProgressHalfWidth = ProgressWidth * 0.5f;
    static constexpr float ProgressHeight = 3.0f;
};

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
    "Car_Select.fng",
    "GarageMain.fng",
    "CustomizeMain.fng",
    "ShoppingCart.fng",
    "InGameReputationOverview.fng",
    "InGameRivalChallenge.fng",
    "InGameRivalBio.fng",
    "InGameRaceSheet.fng",
    "InGameMilestones.fng",
    "InGameBounty.fng",
    "SMS_MailBoxes.fng",
    "SMS_Message.fng"
};
constexpr std::uint32_t kTargetTextHash = nfs::StringHash::Calculate("COPPLAYER_TARGET");
constexpr std::uint32_t kPanelHash = nfs::StringHash::Calculate("COPPLAYER_PANEL");
constexpr std::uint32_t kLineHash = nfs::StringHash::Calculate("COPPLAYER_LINE");
constexpr std::uint32_t kRequestHash = nfs::StringHash::Calculate("COPPLAYER_REQUEST");
constexpr std::uint32_t kRequestTargetHash = nfs::StringHash::Calculate("COPPLAYER_REQUEST_TARGET");
constexpr std::uint32_t kRequestActionHash = nfs::StringHash::Calculate("COPPLAYER_REQUEST_ACTION");
} // namespace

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
    if ((!model.m_bRaceObjective && (!hud.GetPursuitBoard().IsValid() || !model.m_bAssignedPursuitTarget)) || !model.
        m_szTarget[0])
    {
        HideCustomTargetPanel();
        return false;
    }
    // Both root groups share FEng's viewport space. Copy the live stock
    // transform; local offsets and visual scale belong to the FNG layout.
    nfs::HudTransform transform;
    float lineX, lineY, width, height;
    if (!nfs::RaceHud().GetPursuitTransform(transform) || !m_package.
        GetObjectTransform(kLineHash, lineX, lineY, width, height) || !m_package.SetObjectTransform(
            kPanelHash,
            transform.x,
            transform.y,
            transform.scaleX,
            transform.scaleY
        ) || !m_package.SetLiteralTextNode(kTargetTextHash, model.m_szTarget) || !m_package.
        FitTextWidth(kTargetTextHash, width, 1.0f) || !m_package.SetObjectVisible(kPanelHash, true) || !m_package.
        SetObjectVisible(kTargetTextHash, true))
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

bool CPoliceHUD::UpdateRaceResults(const PoliceRacePanel& model)
{
    // Reuse the native table: its amber type, shadows, striped backing and
    // frontend animations remain owned by PostRace_Results, not by the HUD.
    HideRacePanel();
    const nfs::RaceResultsScreen table;
    if (!table.IsLoaded())
    {
        return false;
    }
    bool ready = table.SetMetricHeading(model.title, model.count);
    for (unsigned i = 0; i < nfs::RaceResultsScreen::RowCount; ++i)
    {
        char label[192]{};
        const char* value = "";
        if (i < nfs::RaceResultsScreen::MetricRowCount)
        {
            std::snprintf(label, sizeof(label), "%s", model.rows[i]);
            if (auto* separator = std::strchr(label, ':'))
            {
                *separator = '\0';
                value = separator + 1;
                while (*value == ' ')
                {
                    ++value;
                }
            }
        }
        ready = table.SetMetricRow(i, label, value, i < nfs::RaceResultsScreen::MetricRowCount) && ready;
    }
    return ready;
}

bool CPoliceHUD::UpdateRacePanel(const PoliceRacePanel& model)
{
    using Layout = PoliceRacePanelLayout;
    // A live race can keep ticking underneath the standings frontend.
    // Resume naturally once the native package is closed; keep the race model.
    if (nfs::RaceResultsScreen().IsLoaded())
    {
        HideRacePanel();
        return false;
    }
    constexpr auto root = nfs::StringHash::Calculate("COPPLAYER_RACE");
    const char* prefix = "COPPLAYER_RACE";
    if (!m_package.IsLoaded())
    {
        return false;
    }
    const auto set = [&](const char* name, const char* text)
    {
        char fullName[64]{};
        std::snprintf(fullName, sizeof(fullName), "%s_%s", prefix, name);
        const auto hash = nfs::StringHash::Calculate(fullName);
        return m_package.SetLiteralTextNode(hash, text) && (!*text || m_package.FitTextWidth(
                                                                hash,
                                                                Layout::TextWidth,
                                                                Layout::TextScale
                                                            ));
    };
    bool ready = set("TITLE", model.title) && set("COUNT", model.count) && set("ACTION", model.action) && set(
                     "HINT",
                     model.hint
                 );
    for (int i = 0; i < PoliceRacePanel::RowCapacity; ++i)
    {
        char name[48]{};
        std::snprintf(name, sizeof(name), "ROW_%d", i);
        ready = set(name, model.rows[i]) && ready;
    }
    if (!ready)
    {
        HideRacePanel();
        return false;
    }
    {
        // Compose the actual stock hierarchy, including widescreen placement.
        nfs::HudTransform transform;
        if (!nfs::RaceHud().GetTimingTransform(transform, Layout::NativeTimingOffset))
        {
            HideRacePanel();
            return false;
        }
        m_package.SetObjectTransform(root, transform.x, transform.y, transform.scaleX, transform.scaleY);
    }
    m_package.SetObjectVisible(nfs::StringHash::Calculate("COPPLAYER_RESULTS"), false);
    m_package.SetObjectVisible(root, true);
    {
        const int rows = model.rowCount > 0 && model.rowCount <= PoliceRacePanel::RowCapacity ? model.rowCount : 1;
        const float height = (model.hint[0] ? Layout::HeightWithHint : Layout::BaseHeight) + Layout::RowHeight * rows;
        m_package.SetObjectTransform(
            nfs::StringHash::Calculate("COPPLAYER_RACE_BACK"),
            0,
            height * .5f - Layout::BackgroundOffset,
            Layout::PanelWidth,
            height
        );
        m_package.SetObjectTransform(
            nfs::StringHash::Calculate("COPPLAYER_RACE_ACTION"),
            0,
            Layout::ActionOffset + Layout::RowHeight * rows,
            Layout::TextScale,
            Layout::TextScale
        );
        if (model.action[0])
        {
            m_package.FitTextWidth(
                nfs::StringHash::Calculate("COPPLAYER_RACE_ACTION"),
                Layout::TextWidth,
                Layout::TextScale
            );
        }
        const auto hint = nfs::StringHash::Calculate("COPPLAYER_RACE_HINT");
        m_package.SetObjectTransform(
            hint,
            0,
            Layout::HintOffset + Layout::RowHeight * rows,
            Layout::HintScale,
            Layout::HintScale
        );
        if (model.hint[0])
        {
            m_package.FitTextWidth(hint, Layout::TextWidth, Layout::HintScale);
        }
        m_package.SetObjectVisible(hint, model.hint[0] != '\0');
        const auto highlight = nfs::StringHash::Calculate("COPPLAYER_RACE_SELECTED");
        if (model.selectedRow >= 0 && model.selectedRow < PoliceRacePanel::RowCapacity)
        {
            m_package.SetObjectTransform(
                highlight,
                0,
                Layout::SelectionOffset + model.selectedRow * Layout::RowHeight,
                Layout::PanelWidth,
                Layout::SelectionHeight
            );
        }
        m_package.SetObjectVisible(
            highlight,
            model.selectedRow >= 0 && model.selectedRow < PoliceRacePanel::RowCapacity
        );
        const auto progress = nfs::StringHash::Calculate("COPPLAYER_RACE_PROGRESS");
        const bool showProgress = model.arrestProgress > 0.0f && model.arrestProgress <= 1.0f;
        if (showProgress)
        {
            m_package.SetObjectTransform(
                progress,
                -Layout::ProgressHalfWidth + Layout::ProgressHalfWidth * model.arrestProgress,
                Layout::ProgressOffset + Layout::RowHeight * rows,
                Layout::ProgressWidth * model.arrestProgress,
                Layout::ProgressHeight
            );
        }
        m_package.SetObjectVisible(progress, showProgress);
        for (int i = 0; i < PoliceRacePanel::RowCapacity; ++i)
        {
            char name[48]{};
            std::snprintf(name, sizeof(name), "COPPLAYER_RACE_BACK_%d", i);
            m_package.SetObjectVisible(nfs::StringHash::Calculate(name), i < model.rowCount);
        }
        SuppressStockRaceBoard();
    }
    return true;
}

void CPoliceHUD::HideRacePanel()
{
    m_package.SetObjectVisible(nfs::StringHash::Calculate("COPPLAYER_RACE"), false);
    m_package.SetObjectVisible(nfs::StringHash::Calculate("COPPLAYER_RESULTS"), false);
}

void CPoliceHUD::SuppressStockRaceBoard()
{
    const bool hidden = nfs::RaceHud().SetRaceBoardVisible(false);
    m_raceBoardHidden = m_raceBoardHidden || hidden;
}

void CPoliceHUD::RestoreStockRaceBoard()
{
    if (!m_raceBoardHidden)
    {
        return;
    }
    nfs::RaceHud().SetRaceBoardVisible(true);
    m_raceBoardHidden = false;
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
        ) || (action && *action && !m_package.FitTextWidth(kRequestActionHash, kRequestTextWidth, 1.0f)) || !m_package.
        SetObjectVisible(kRequestHash, true))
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
    if (!name)
    {
        return false;
    }
    for (const char* package : kHudBlockingPackages)
    {
        if (!lstrcmpiA(name, package))
        {
            return true;
        }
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

void CPoliceHUD::QueueServiceNotice(const char* text)
{
    if (text && *text)
    {
        m_arrestNotices.emplace_back(text);
    }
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
