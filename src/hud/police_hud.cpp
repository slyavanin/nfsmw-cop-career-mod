#include "hud/police_hud.hpp"
#include "game/game.hpp"

#include <cstddef>

#include <cstdio>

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
constexpr std::uint32_t kTargetTextHash = 0x8C8A00B4u;
constexpr std::uint32_t kPanelHash = 0x68D3011Du;
constexpr std::uint32_t kLineHash = 0xC51B9B35u;
constexpr std::uint32_t kRequestHash = 0x8D1FD536u;
constexpr std::uint32_t kRequestTargetHash = 0xA9D563FCu;
constexpr std::uint32_t kRequestActionHash = 0x7DA8B393u;
// Top-level group of the native pursuit board, with no parent transform.
constexpr std::uint32_t kStockPursuitRootHash = 0xAB9C1D4Du;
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
    if (!hud.GetPursuitBoard().IsValid() || !model.m_bAssignedPursuitTarget || !model.m_szTarget[0])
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
        || !m_package.FitTextWidth(kTargetTextHash, width, 1.0f) || !m_package.SetObjectVisible(kPanelHash, true))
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
        ) || !m_package.FitTextWidth(kRequestActionHash, kRequestTextWidth, 1.0f) || !m_package.SetObjectVisible(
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
    return name && (lstrcmpiA(name, "Car_Select.fng") == 0 || lstrcmpiA(name, "GarageMain.fng") == 0 || lstrcmpiA(
                        name,
                        "CustomizeMain.fng"
                    ) == 0 || lstrcmpiA(name, "ShoppingCart.fng") == 0);
}

bool CPoliceHUD::IsServiceScreenActive()
{
    for (const char* name : {"Car_Select.fng", "GarageMain.fng", "CustomizeMain.fng", "ShoppingCart.fng"})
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
