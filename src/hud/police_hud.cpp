#include "hud/police_hud.hpp"

#include "core/logger.hpp"
#include "nfs/hud_minimap.hpp"
#include "nfs/hud_widgets.hpp"

namespace cpa
{
namespace
{

constexpr char kPoliceHudPackageName[] =
    "CopPlayerHUD.fng";
constexpr std::uint32_t kTargetTextHash =
    0x8C8A00B4u;
constexpr std::uint32_t kHeatTextHash =
    0xC519570Fu;
constexpr std::uint32_t kStatusTextHash =
    0x8B839091u;
// FEng gameplay coordinates are centered: X=0 is the horizontal center and
// negative Y moves toward the top edge of the 640x480 reference viewport.
constexpr float kPoliceTargetPanelX = 0.0f;
constexpr float kPoliceTargetPanelTargetY = -210.0f;
constexpr float kPoliceTargetPanelHeatY = -190.0f;
constexpr float kPoliceTargetPanelStatusY = -170.0f;

template <std::size_t Size>
bool UpdateTextNode(
    const nfs::CFEngPackage& package,
    std::uint32_t nObjectHash,
    const nfs::CFEText& text,
    const char* szValue,
    char (&szCurrent)[Size],
    float fX,
    float fY)
{
    if (!text.IsValid())
    {
        return false;
    }

    const bool bVisible =
        szValue && *szValue;
    if (!bVisible)
    {
        szCurrent[0] = '\0';
        return text.SetVisible(false);
    }

    // Package property evaluation can restore St after its widget pass.  This
    // controller runs after the stock HUD tick, so publish the live model on
    // every pass instead of trusting a cache of the last value we submitted.
    if (!package.SetTextNode(
            nObjectHash,
            szValue))
    {
        return false;
    }
    if (lstrcmpA(
            szCurrent,
            szValue) != 0)
    {
        lstrcpynA(
            szCurrent,
            szValue,
            static_cast<int>(Size));
    }
    return text.SetCenter(fX, fY) &&
        text.SetVisible(true);
}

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

bool CPoliceHUD::ResolveCustomTextNodes(
    nfs::CFEText& target,
    nfs::CFEText& heat,
    nfs::CFEText& status)
{
    if (!m_package.IsLoaded())
    {
        return false;
    }

    target = m_package.ResolveTextNode(
        kTargetTextHash);
    heat = m_package.ResolveTextNode(
        kHeatTextHash);
    status = m_package.ResolveTextNode(
        kStatusTextHash);
    if (!target.IsValid() ||
        !heat.IsValid() ||
        !status.IsValid())
    {
        return false;
    }

    const bool bUiGenerationChanged =
        m_state.m_pTargetText !=
            target.GetNativeObject() ||
        m_state.m_pHeatText !=
            heat.GetNativeObject() ||
        m_state.m_pStatusText !=
            status.GetNativeObject();
    if (bUiGenerationChanged)
    {
        m_state.m_pTargetText =
            target.GetNativeObject();
        m_state.m_pHeatText =
            heat.GetNativeObject();
        m_state.m_pStatusText =
            status.GetNativeObject();
        m_state.m_szTargetText[0] = '\0';
        m_state.m_szHeatText[0] = '\0';
        m_state.m_szStatusText[0] = '\0';
    }

    if (!m_state.m_bCustomPackageLogged)
    {
        Logger::Write(
            "CopPlayerHUD.fng loaded with HUD_SingleRace; "
            "custom police HUD nodes connected",
            true);
        m_state.m_bCustomPackageLogged = true;
    }
    return true;
}

bool CPoliceHUD::UpdateCustomTargetPanel(
    const SPoliceHUDPanelModel& model)
{
    nfs::CFEText target;
    nfs::CFEText heat;
    nfs::CFEText status;
    if (!ResolveCustomTextNodes(
            target,
            heat,
            status))
    {
        return false;
    }

    const bool bTargetUpdated =
        UpdateTextNode(
            m_package,
            kTargetTextHash,
            target,
            model.m_szTarget,
            m_state.m_szTargetText,
            kPoliceTargetPanelX,
            kPoliceTargetPanelTargetY);
    const bool bHeatUpdated =
        UpdateTextNode(
            m_package,
            kHeatTextHash,
            heat,
            model.m_szHeat,
            m_state.m_szHeatText,
            kPoliceTargetPanelX,
            kPoliceTargetPanelHeatY);
    const bool bStatusUpdated =
        UpdateTextNode(
            m_package,
            kStatusTextHash,
            status,
            model.m_szStatus,
            m_state.m_szStatusText,
            kPoliceTargetPanelX,
            kPoliceTargetPanelStatusY);
    if (!bTargetUpdated ||
        !bHeatUpdated ||
        !bStatusUpdated)
    {
        return false;
    }
    m_state.m_bTargetPanelVisible = true;
    return true;
}

bool CPoliceHUD::UpdateFallbackTargetPanel(
    nfs::CHudWidgetArray& hud,
    const char* szText)
{
    if (!szText || !*szText)
    {
        return false;
    }

    nfs::CFEText text =
        hud.GetGenericMessage().
            GetPersistentTextAnchor();
    void* pNativeText =
        text.GetNativeObject();
    if (!pNativeText)
    {
        return false;
    }
    if (m_state.m_pFallbackText !=
        pNativeText)
    {
        m_state.m_pFallbackText =
            pNativeText;
        m_state.m_bFallbackPositionCaptured =
            text.GetCenter(
                m_state.m_fFallbackOriginalX,
                m_state.m_fFallbackOriginalY);
        m_state.m_szStatusText[0] = '\0';
    }

    if (lstrcmpA(
            m_state.m_szStatusText,
            szText) != 0)
    {
        if (!text.SetText(szText))
        {
            return false;
        }
        lstrcpynA(
            m_state.m_szStatusText,
            szText,
            static_cast<int>(
                sizeof(m_state.m_szStatusText)));
    }
    if (!text.SetCenter(
            kPoliceTargetPanelX,
            kPoliceTargetPanelTargetY) ||
        !text.SetVisible(true))
    {
        return false;
    }
    if (!m_state.m_bFallbackLogged)
    {
        Logger::Write(
            "CopPlayerHUD.fng nodes not ready; "
            "using GenericMessage text anchor until it becomes available",
            true);
        m_state.m_bFallbackLogged = true;
    }
    m_state.m_bTargetPanelVisible = true;
    return true;
}

bool CPoliceHUD::UpdateTargetPanel(
    nfs::CHudWidgetArray& hud,
    const SPoliceHUDPanelModel& model)
{
    if (!model.m_szTarget[0] &&
        !model.m_szHeat[0] &&
        !model.m_szStatus[0])
    {
        HideTargetPanel(hud);
        return false;
    }

    if (UpdateCustomTargetPanel(model))
    {
        HideFallbackTargetPanel(hud);
        m_state.m_bTargetPanelVisible = true;
        return true;
    }
    return UpdateFallbackTargetPanel(
        hud,
        model.m_szStatus[0]
            ? model.m_szStatus
            : model.m_szTarget);
}

void CPoliceHUD::HideFallbackTargetPanel(
    nfs::CHudWidgetArray& hud)
{
    if (!m_state.m_pFallbackText)
    {
        return;
    }
    nfs::CFEText text =
        hud.GetGenericMessage().
            GetPersistentTextAnchor();
    if (text.GetNativeObject() !=
        m_state.m_pFallbackText)
    {
        m_state.m_pFallbackText = nullptr;
        m_state.m_bFallbackPositionCaptured =
            false;
        return;
    }
    if (m_state.m_bFallbackPositionCaptured)
    {
        text.SetCenter(
            m_state.m_fFallbackOriginalX,
            m_state.m_fFallbackOriginalY);
    }
    text.SetVisible(false);
    m_state.m_pFallbackText = nullptr;
    m_state.m_bFallbackPositionCaptured =
        false;
}

void CPoliceHUD::HideTargetPanel(
    nfs::CHudWidgetArray& hud)
{
    if (!m_state.m_bTargetPanelVisible &&
        !m_state.m_pTargetText &&
        !m_state.m_pFallbackText)
    {
        return;
    }

    if (m_package.IsLoaded())
    {
        m_package.ResolveTextNode(
            kTargetTextHash).
                SetVisible(false);
        m_package.ResolveTextNode(
            kHeatTextHash).
                SetVisible(false);
        m_package.ResolveTextNode(
            kStatusTextHash).
                SetVisible(false);
    }
    HideFallbackTargetPanel(hud);
    ForgetTargetPanel();
}

SPoliceHUDState& CPoliceHUD::GetState()
{
    return m_state;
}

} // namespace cpa
