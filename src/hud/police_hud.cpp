#include "hud/police_hud.hpp"

#include "core/logger.hpp"
#include "nfs/hud_minimap.hpp"
#include "nfs/hud_widgets.hpp"

namespace cpa
{
namespace
{

constexpr char kPoliceHudPackageName[] = "CopPlayerHUD.fng";
constexpr std::uint32_t kTargetTextHash = 0x8C8A00B4u;
constexpr std::uint32_t kPanelHash = 0x68D3011Du;
constexpr std::uint32_t kLineHash = 0xC51B9B35u;
constexpr std::uint32_t kRequestHash = 0x8D1FD536u;
constexpr std::uint32_t kRequestTargetHash = 0xA9D563FCu;
constexpr std::uint32_t kRequestActionHash = 0x7DA8B393u;
// Top-level group of the native pursuit board, with no parent transform.
constexpr std::uint32_t kStockPursuitRootHash = 0xAB9C1D4Du;

}

CPoliceHUD::CPoliceHUD()
    : m_package(kPoliceHudPackageName)
{
}

void CPoliceHUD::Reset()
{
    m_state = {};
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

bool CPoliceHUD::ApplyPoliceMinimapStyle(
    nfs::CHudMinimap& minimap,
    bool bPursuitActive)
{
    if (!m_state.m_bPoliceMinimapEnabled)
    {
        return false;
    }
    return minimap.SetPolicePlayerState(
        bPursuitActive
            ? nfs::ePPMS_Pursuit
            : nfs::ePPMS_Patrol);
}

void CPoliceHUD::HidePlayerPursuitMeters(
    nfs::CHudWidgetArray& hud)
{
    hud.GetBustedMeter().HideAndReset();
    hud.GetGetAwayMeter().Hide();
}

bool CPoliceHUD::UpdateTargetPanel(
    nfs::CHudWidgetArray& hud,
    const SPoliceHUDPanelModel& model)
{
    if (!hud.GetPursuitBoard().IsValid() ||
        !model.m_bAssignedPursuitTarget || !model.m_szTarget[0]) {
        HideCustomTargetPanel();
        return false;
    }
    // Both root groups share FEng's viewport space. Copy the live stock
    // transform; local offsets and visual scale belong to the FNG layout.
    const nfs::CFEngPackage stock("HUD_SingleRace.fng");
    float x, y, sx, sy;
    float lineX, lineY, width, height;
    if (!stock.GetObjectTransform(kStockPursuitRootHash, x, y, sx, sy) ||
        !m_package.GetObjectTransform(kLineHash, lineX, lineY, width, height) ||
        !m_package.SetObjectTransform(kPanelHash, x, y, sx, sy) ||
        !m_package.SetLiteralTextNode(kTargetTextHash, model.m_szTarget) ||
        !m_package.FitTextWidth(kTargetTextHash, width, 1.0f) ||
        !m_package.SetObjectVisible(kPanelHash, true)) {
        HideCustomTargetPanel();
        return false;
    }
    if (!m_state.m_bCustomPackageLogged) {
        Logger::Write("CopPlayerHUD graphical target group connected to stock pursuit board", true);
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
    m_package.SetObjectVisible(0xC519570Fu, false);
    m_package.SetObjectVisible(0x8B839091u, false);
    m_state.m_bTargetPanelVisible = false;
}

bool CPoliceHUD::UpdatePursuitRequest(const char* target, const char* action)
{
    if (!m_package.SetLiteralTextNode(kRequestTargetHash, target) ||
        !m_package.SetLiteralTextNode(kRequestActionHash, action) ||
        !m_package.FitTextWidth(kRequestTargetHash, 280.0f, 1.0f) ||
        !m_package.FitTextWidth(kRequestActionHash, 280.0f, 1.0f) ||
        !m_package.SetObjectVisible(kRequestHash, true)) {
        HidePursuitRequest();
        return false;
    }
    return true;
}

void CPoliceHUD::HidePursuitRequest()
{
    m_package.SetObjectVisible(kRequestHash, false);
}

SPoliceHUDState& CPoliceHUD::GetState()
{
    return m_state;
}

} // namespace cpa
