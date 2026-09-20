#include "nfs/mw05/language.hpp"
#include "nfs/mw05/race_presentation.hpp"
#include "nfs/hud_widgets.hpp"
#include "nfs/feng_package.hpp"

#include <cstddef>
#include "nfs/mw05/constants.hpp"
#include "nfs/mw05/layouts.hpp"
#include "nfs/mw05/addresses.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
bool HasVTable(void* pObject, std::uintptr_t nVTable)
{
    return GameMemory::IsReadable(pObject) && *reinterpret_cast<void**>(pObject) == reinterpret_cast<void*>(
               GameMemory::Rebase(nVTable));
}

void* ValidateInterface(
    void* pObject,
    std::uintptr_t nObjectVTable,
    std::uintptr_t nInterfaceVTable,
    std::size_t nObjectSize
)
{
    if (!GameMemory::IsReadable(pObject, nObjectSize) || !HasVTable(pObject, nObjectVTable))
    {
        return nullptr;
    }
    auto* pInterface = static_cast<std::uint8_t*>(pObject) + game::layout::HudInterface;
    return HasVTable(pInterface, nInterfaceVTable) ? pInterface : nullptr;
}

template <typename... TArgs>
bool CallInterfaceSlot(void* pInterface, std::size_t nSlot, TArgs... args)
{
    if (!pInterface)
    {
        return false;
    }
    using TFunction = void(CPA_THISCALL*)(void*, TArgs...);
    const auto function = GameMemory::VirtualFunction<TFunction>(pInterface, nSlot);
    if (!function || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)))
    {
        return false;
    }
    function(pInterface, args...);
    return true;
}
} // namespace

CFEText::CFEText(void* pNativeText) :
    m_pNativeText(pNativeText)
{
}

bool CFEText::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeText, game::layout::FEObjectRenderState + sizeof(void*)) && game::Field<int>(
               m_pNativeText,
               game::layout::FEObjectType
           ) == game::layout::FEObjectTypeText;
}

void* CFEText::GetNativeObject() const
{
    return IsValid() ? m_pNativeText : nullptr;
}

bool CFEText::IsVisible() const
{
    return IsValid() && (game::Field<std::uint32_t>(m_pNativeText, game::layout::FEObjectFlags) &
                         game::layout::FEObjectHidden) == 0;
}

bool CFEText::GetCenter(float& fX, float& fY) const
{
    if (!IsValid())
    {
        return false;
    }
    void* pRenderState = game::Field<void*>(m_pNativeText, game::layout::FEObjectRenderState);
    if (!GameMemory::IsReadable(pRenderState, game::layout::FERenderStateCenterY + sizeof(float)))
    {
        return false;
    }
    const float x = game::Field<float>(pRenderState, game::layout::FERenderStateCenterX);
    const float y = game::Field<float>(pRenderState, game::layout::FERenderStateCenterY);
    if (!std::isfinite(x) || !std::isfinite(y))
    {
        return false;
    }
    fX = x;
    fY = y;
    return true;
}

bool CFEText::SetCenter(float fX, float fY) const
{
    if (!IsValid() || !std::isfinite(fX) || !std::isfinite(fY))
    {
        return false;
    }
    using TSetCenter = void(CPA_CDECL*)(void*, float, float);
    const auto setCenter = reinterpret_cast<TSetCenter>(GameMemory::Rebase(
        game::address::function::FEngSetObjectCenter
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setCenter)))
    {
        return false;
    }
    setCenter(m_pNativeText, fX, fY);
    return true;
}

bool CFEText::SetText(const char* szText) const
{
    if (!IsValid() || !szText)
    {
        return false;
    }
    using TSetText = int(CPA_CDECL*)(const char*, void*, const char*, ...);
    const auto setText = reinterpret_cast<TSetText>(GameMemory::Rebase(game::address::function::FEngSetFormattedText));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setText)))
    {
        return false;
    }
    // The package argument is used only for groups; IsValid() requires a text object.
    return setText(nullptr, m_pNativeText, "%s", szText) == 0;
}

bool CFEText::SetVisible(bool bVisible) const
{
    if (!IsValid())
    {
        return false;
    }
    using TSetVisible = void(CPA_CDECL*)(void*);
    const auto setVisible = reinterpret_cast<TSetVisible>(GameMemory::Rebase(
        bVisible ? game::address::function::FEngShowObject : game::address::function::FEngHideObject
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setVisible)))
    {
        return false;
    }
    setVisible(m_pNativeText);
    return true;
}

CHudGenericMessage::CHudGenericMessage(void* pNativeWidget) :
    m_pNativeWidget(pNativeWidget)
{
}

bool CHudGenericMessage::IsValid() const
{
    return GetInterface() != nullptr;
}

bool CHudGenericMessage::Request(const char* szText, int nPriority, std::uint32_t nColor) const
{
    if (!szText || !*szText)
    {
        return false;
    }
    void* pInterface = GetInterface();
    if (!pInterface)
    {
        return false;
    }
    auto** pTable = *reinterpret_cast<void***>(pInterface);
    if (!GameMemory::IsReadable(pTable + 1) || pTable[1] != reinterpret_cast<void*>(GameMemory::Rebase(
            game::address::function::GenericMessageRequest
        )))
    {
        return false;
    }
    // 568033h compares argument 6 against the current signed priority at
    // interface+14h. Rejection returns AL=0; acceptance returns AL=1, ret 18h.
    using TRequest = bool(CPA_THISCALL*)(void*, const char*, bool, std::uint32_t, std::uint32_t, std::uint32_t, int);
    return reinterpret_cast<TRequest>(pTable[1])(
        pInterface,
        szText,
        false,
        game::hud::GenericMessageIcon,
        0u,
        nColor,
        nPriority
    );
}

bool CHudGenericMessage::RequestPoliceRaceDefeat() const
{
    return RequestLocalized(
        "TARGETS ESCAPED. RACE LOST.",
        L"Вы упустили цели. Заезд проигран.",
        std::numeric_limits<int>::max()
    );
}

bool CHudGenericMessage::RequestLocalized(const char* english, const wchar_t* russian, int priority) const
{
    // Same language/character-map contract as the Police Career menu.
    constexpr std::uintptr_t activeLanguage = game::address::global::ActiveLanguage;
    constexpr std::uintptr_t characterMap = game::address::global::ActiveCharacterMap;
    constexpr std::uintptr_t encodeText = game::address::function::EncodeFrontendText;
    // A terminal outcome supersedes the preceding racer-knockout notice.
    // The native widget owns the priority/timer reset after displaying it.
    const auto* language = reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(activeLanguage));
    const auto* map = reinterpret_cast<void* const*>(GameMemory::Rebase(characterMap));
    const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(encodeText));

    if (
    !GameMemory::IsReadable(language, sizeof(*language)) || *language != game::frontend_language::Russian ||
    !GameMemory::IsReadable(map, sizeof(*map)) ||
    !GameMemory::IsReadable(*map, game::layout::FrontendCharacterMapSize) || !GameMemory::IsExecutableAddress(code) ||
    !GameMemory::IsReadable(code, sizeof(game::mw05::Language::EncodeFrontendTextSignature)) ||
    std::memcmp(
    code,
    game::mw05::Language::EncodeFrontendTextSignature,
    sizeof(game::mw05::Language::EncodeFrontendTextSignature)) != 0)
    {
        return Request(english, priority);
    }

    using TEncode = bool(CPA_CDECL*)(char*, int, const wchar_t*);
    static constexpr std::size_t kTextCapacity = 256;
    char text[kTextCapacity]{};
    const auto encode = reinterpret_cast<TEncode>(GameMemory::Rebase(encodeText));
    return encode(text, sizeof(text) - game::frontend_language::TerminatorReserve, russian)
               ? Request(text, priority)
               : Request(english, priority);
}

CFEText CHudGenericMessage::GetPersistentTextAnchor() const
{
    if (!IsValid() || !GameMemory::IsReadable(m_pNativeWidget, game::layout::GenericMessageSecondLine + sizeof(void*)))
    {
        return CFEText();
    }
    return CFEText(game::Field<void*>(m_pNativeWidget, game::layout::GenericMessageSecondLine));
}

void CHudGenericMessage::HideText() const
{
    if (!IsValid() || !GameMemory::IsReadable(m_pNativeWidget, game::layout::GenericMessageExtent))
        return;
    CFEText(game::Field<void*>(m_pNativeWidget, game::layout::GenericMessageFirstLine)).SetVisible(false);
    GetPersistentTextAnchor().SetVisible(false);
}

bool CHudWidgetArray::IsPresentationEnabled() const
{
    // HUD::Update 58CA50..58CA67 stores the native camera/context mask here.
    // A zero mask suppresses the stock HUD, including during rear view.
    return IsValid() && GameMemory::IsReadable(m_pNativeHud, game::layout::HudPresentationExtent) &&
           (game::Field<std::uint32_t>(m_pNativeHud, game::layout::HudCameraMask) | game::Field<std::uint32_t>(m_pNativeHud, game::layout::HudContextMask)) !=
           0u;
}

void* CHudGenericMessage::GetInterface() const
{
    return ValidateInterface(
        m_pNativeWidget,
        game::address::vtable::GenericMessage,
        game::address::vtable::GenericMessageInterface,
        game::layout::HudInterface + sizeof(void*)
    );
}

CHudPursuitBoard::CHudPursuitBoard(void* pNativeWidget) :
    m_pNativeWidget(pNativeWidget)
{
}

bool CHudPursuitBoard::IsValid() const
{
    return GetInterface() != nullptr;
}

void* CHudPursuitBoard::GetNativeObject() const
{
    return IsValid() ? m_pNativeWidget : nullptr;
}

bool CHudPursuitBoard::SetVisible(bool bVisible) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardVisible, bVisible);
}

bool CHudPursuitBoard::SetSecondaryVisible(bool bVisible) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardSecondaryVisible, bVisible);
}

bool CHudPursuitBoard::SetAuxiliaryProgress(float fProgress) const
{
    return std::isfinite(fProgress) && CallInterfaceSlot(
               GetInterface(),
               game::slot::PursuitBoardAuxiliaryProgress,
               fProgress
           );
}

bool CHudPursuitBoard::SetArrestEvadeProgress(float fProgress, bool bBusted) const
{
    return std::isfinite(fProgress) && CallInterfaceSlot(
               GetInterface(),
               game::slot::PursuitBoardArrestProgress,
               fProgress,
               bBusted
           );
}

bool CHudPursuitBoard::SetBackupSeconds(float fSeconds) const
{
    return std::isfinite(fSeconds) && CallInterfaceSlot(
               GetInterface(),
               game::slot::PursuitBoardBackupSeconds,
               fSeconds
           );
}

bool CHudPursuitBoard::SetTargetInSight(bool bInSight) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardTargetInSight, bInSight);
}

bool CHudPursuitBoard::SetElapsedSeconds(float fSeconds) const
{
    return std::isfinite(fSeconds) && CallInterfaceSlot(
               GetInterface(),
               game::slot::PursuitBoardElapsedSeconds,
               fSeconds
           );
}

bool CHudPursuitBoard::SetGaugeCurrent(float fValue) const
{
    return std::isfinite(fValue) && CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardGaugeCurrent, fValue);
}

bool CHudPursuitBoard::SetGaugeMaximum(float fValue) const
{
    return std::isfinite(fValue) && CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardGaugeMaximum, fValue);
}

bool CHudPursuitBoard::SetUnitCount(int nCount) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardUnitCount, nCount);
}

bool CHudPursuitBoard::SetTakedownCount(
    int nCount,
    std::uint32_t nVehicleClassHash,
    int nScoreMultiplier,
    int nReserved
) const
{
    return CallInterfaceSlot(
        GetInterface(),
        game::slot::PursuitBoardTakedownCount,
        nCount,
        nVehicleClassHash,
        nScoreMultiplier,
        nReserved
    );
}

bool CHudPursuitBoard::SetInfractionCount(int nCount) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardInfractionCount, nCount);
}

bool CHudPursuitBoard::SetScore(std::uint32_t nScore) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardScore, nScore);
}

bool CHudPursuitBoard::SetSpecialUnitPresent(bool bPresent) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardSpecialUnitPresent, bPresent);
}

bool CHudPursuitBoard::SetBounty(std::uint32_t nBounty) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::PursuitBoardBounty, nBounty);
}

bool CHudPursuitBoard::SetMilestones(const PursuitMilestoneDisplay& display) const
{
    // Existing HUD_SingleRace.fng subtree under the pursuit timer/bounty.
    // Native dispatcher updates it before the police model is applied.
    const CFEngPackage package("HUD_SingleRace.fng");
    constexpr std::uint32_t root = game::mw05::MilestoneHud::Root;
    if (!display.visible) return package.SetObjectVisible(root, false);
    if (!IsValid()) return false;
    // INIT chains to HIDE on these native groups. Showing the object flag
    // alone leaves their animation's alpha at zero. Do not restart an already
    // selected animation each frame (the last argument must remain false).
    package.AnimateObject(game::mw05::MilestoneHud::Header, game::mw05::MilestoneHud::ShowRowsAnimation, false);
    package.AnimateObject(game::mw05::MilestoneHud::Icons, game::mw05::MilestoneHud::ShowRowsAnimation, false);
    package.AnimateObject(
    game::mw05::MilestoneHud::ProgressGroup, game::mw05::MilestoneHud::ShowProgressAnimation, false);
    package.AnimateObject(
    game::mw05::MilestoneHud::ProgressBacking,
    game::mw05::MilestoneHud::ShowProgressAnimation,
    false); // Amber progress backing.
    package.SetObjectVisible(root, true);
    package.SetObjectVisible(game::mw05::MilestoneHud::Header, true);        // Header/count row.
    package.SetObjectVisible(game::mw05::MilestoneHud::Icons, true);         // Icons/progress row.
    package.SetObjectVisible(game::mw05::MilestoneHud::ProgressGroup, true); // Progress text group.
    package.SetLiteralTextNode(game::mw05::MilestoneHud::CompletedText, display.completed);
    package.SetLiteralTextNode(game::mw05::MilestoneHud::ProgressText, display.progress);
    package.FitTextWidth(game::mw05::MilestoneHud::CompletedText, 40.0f, 0.7f);
    package.FitTextWidth(game::mw05::MilestoneHud::ProgressText, 225.0f, 0.7f);
    for (unsigned i = 0; i < display.icons.size(); ++i)
    {
        const auto icon = game::mw05::MilestoneHud::FirstIcon + i;
        package.SetObjectVisible(icon, display.icons[i] != 0u);
        // A completed assignment remains completed when replayed. Restore both
        // states each frame because these FEng slots are reused across pursuits.
        package.SetObjectVisible(
        game::mw05::MilestoneHud::FirstIconMarker + i, i == 0u && display.icons[i] != 0u && !display.iconCompleted[i]);
        if (display.icons[i])
        {
            package.SetTextureNode(icon, display.icons[i]);
            // Native milestone tick 59FB23..59FB74 uses alpha 1.0 / 0.25
            // (255 / 63) for incomplete / completed icons.
            package.SetObjectColor(
            icon,
            display.iconCompleted[i] ? game::mw05::MilestoneHud::CompletedColor
                                     : game::mw05::MilestoneHud::ActiveColor);
        }
    }
    return true;
}

bool CHudPursuitBoard::SetModel(
    bool bVisible,
    float fArrestProgress,
    bool bBusted,
    float fBackupSeconds,
    int nUnitCount
) const
{
    void* pInterface = GetInterface();
    if (!pInterface)
    {
        return false;
    }

    using TSetVisible = void(CPA_THISCALL*)(void*, bool);
    using TSetArrestProgress = void(CPA_THISCALL*)(void*, float, bool);
    using TSetUnitCount = void(CPA_THISCALL*)(void*, int);
    using TSetBackupSeconds = void(CPA_THISCALL*)(void*, float);
    const auto setVisible = GameMemory::VirtualFunction<TSetVisible>(pInterface, game::slot::PursuitBoardVisible);
    const auto setArrestProgress = GameMemory::VirtualFunction<TSetArrestProgress>(
        pInterface,
        game::slot::PursuitBoardArrestProgress
    );
    const auto setUnitCount = GameMemory::VirtualFunction<TSetUnitCount>(pInterface, game::slot::PursuitBoardUnitCount);
    const auto setBackupSeconds = GameMemory::VirtualFunction<TSetBackupSeconds>(
        pInterface,
        game::slot::PursuitBoardBackupSeconds
    );
    if (setVisible != reinterpret_cast<TSetVisible>(GameMemory::Rebase(game::address::function::SetPursuitBoardVisible))
        || setArrestProgress != reinterpret_cast<TSetArrestProgress>(
            GameMemory::Rebase(game::address::function::SetPursuitBoardArrestProgress)) || setBackupSeconds !=
        reinterpret_cast<TSetBackupSeconds>(GameMemory::Rebase(game::address::function::SetPursuitBoardBackupSeconds))
        || setUnitCount != reinterpret_cast<TSetUnitCount>(GameMemory::Rebase(
            game::address::function::SetPursuitBoardUnitCount
        )))
    {
        return false;
    }

    // Negative values drive evade progress; values below -1 are the native
    // inactive sentinel. Preserve both instead of turning escape into zero.
    if (!std::isfinite(fArrestProgress))
    {
        fArrestProgress = 0.0f;
    }
    else if (fArrestProgress > 1.0f)
    {
        fArrestProgress = 1.0f;
    }
    if (nUnitCount < 0)
    {
        nUnitCount = 0;
    }
    if (!std::isfinite(fBackupSeconds) || fBackupSeconds < 0.0f)
    {
        fBackupSeconds = 0.0f;
    }

    setVisible(pInterface, bVisible);
    setArrestProgress(pInterface, fArrestProgress, bBusted);
    setBackupSeconds(pInterface, fBackupSeconds);
    setUnitCount(pInterface, nUnitCount);
    return true;
}

void* CHudPursuitBoard::GetInterface() const
{
    return ValidateInterface(
        m_pNativeWidget,
        game::address::vtable::HudPursuitBoard,
        game::address::vtable::HudPursuitBoardInterface,
        game::layout::HudPursuitBoardSize
    );
}

CHudBustedMeter::CHudBustedMeter(void* pNativeWidget) :
    m_pNativeWidget(pNativeWidget)
{
}

bool CHudBustedMeter::IsValid() const
{
    return GetInterface() != nullptr;
}

bool CHudBustedMeter::SetVisible(bool bVisible) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::BustedMeterVisible, bVisible);
}

bool CHudBustedMeter::SetReady(bool bReady) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::BustedMeterReady, bReady);
}

bool CHudBustedMeter::SetProgress(float fProgress) const
{
    return std::isfinite(fProgress) && CallInterfaceSlot(GetInterface(), game::slot::BustedMeterProgress, fProgress);
}

bool CHudBustedMeter::SetBusted(bool bBusted) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::BustedMeterBusted, bBusted);
}

void CHudBustedMeter::HideAndReset() const
{
    if (!IsValid())
    {
        return;
    }
    game::Field<std::uint8_t>(m_pNativeWidget, game::layout::HudBustedMeterVisible) = 0;
    game::Field<std::uint32_t>(m_pNativeWidget, game::layout::HudBustedMeterProgress) = 0;
    game::Field<std::uint8_t>(m_pNativeWidget, game::layout::HudBustedMeterReady) = 0;
    game::Field<std::uint8_t>(m_pNativeWidget, game::layout::HudBustedMeterBusted) = 0;
    game::Field<std::uint8_t>(m_pNativeWidget, game::layout::HudBustedMeterPreviousBusted) = 0;
}

void* CHudBustedMeter::GetInterface() const
{
    return ValidateInterface(
        m_pNativeWidget,
        game::address::vtable::BustedMeter,
        game::address::vtable::BustedMeterInterface,
        game::layout::HudBustedMeterSize
    );
}

CHudGetAwayMeter::CHudGetAwayMeter(void* pNativeWidget) :
    m_pNativeWidget(pNativeWidget)
{
}

bool CHudGetAwayMeter::IsValid() const
{
    return GetInterface() != nullptr;
}

bool CHudGetAwayMeter::SetVisible(bool bVisible) const
{
    return CallInterfaceSlot(GetInterface(), game::slot::GetAwayMeterVisible, static_cast<std::uint32_t>(bVisible));
}

void CHudGetAwayMeter::Hide() const
{
    if (IsValid())
    {
        game::Field<std::uint8_t>(m_pNativeWidget, game::layout::HudGetAwayMeterVisible) = 0;
    }
}

void* CHudGetAwayMeter::GetInterface() const
{
    return ValidateInterface(
        m_pNativeWidget,
        game::address::vtable::GetAwayMeter,
        game::address::vtable::GetAwayMeterInterface,
        game::layout::HudGetAwayMeterSize
    );
}

CHudWidgetArray::CHudWidgetArray(void* pNativeHud) :
    m_pNativeHud(pNativeHud)
{
}

bool CHudWidgetArray::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeHud, game::layout::HudWidgetPointerExtent) && HasVTable(
               m_pNativeHud,
               game::address::vtable::HudWidgetArray
           );
}

void* CHudWidgetArray::GetNativeObject() const
{
    return IsValid() ? m_pNativeHud : nullptr;
}

CHudGenericMessage CHudWidgetArray::GetGenericMessage() const
{
    return CHudGenericMessage(GetWidget(game::layout::HudGenericMessage));
}

CHudPursuitBoard CHudWidgetArray::GetPursuitBoard() const
{
    return CHudPursuitBoard(GetWidget(game::layout::HudPursuitBoard));
}

bool CHudWidgetArray::SetPursuitHeat(float fHeat) const
{
    if (!std::isfinite(fHeat) || fHeat < 0.0f)
    {
        return false;
    }
    // Constructor 0x59CEC0; array assignment 0x5A6A45. Both inputs must
    // be published: primary +0x3C overrides the ordinary +0x40 heat.
    void* pInterface = ValidateInterface(
        GetWidget(game::layout::HudHeatMeter),
        game::address::vtable::HudHeatMeter,
        game::address::vtable::HudHeatMeterInterface,
        game::layout::HudHeatMeterSize
    );
    using TSetHeat = void(CPA_THISCALL*)(void*, float);
    if (!pInterface || GameMemory::VirtualFunction<TSetHeat>(pInterface, game::slot::HudHeatMeterSetHeat) !=
        reinterpret_cast<TSetHeat>(GameMemory::Rebase(game::address::function::HudHeatMeterSetHeat)) ||
        GameMemory::VirtualFunction<TSetHeat>(pInterface, game::slot::HudHeatMeterSetOverride) != reinterpret_cast<
            TSetHeat>(GameMemory::Rebase(game::address::function::HudHeatMeterSetOverride)))
    {
        return false;
    }
    return CallInterfaceSlot(pInterface, game::slot::HudHeatMeterSetHeat, fHeat) && CallInterfaceSlot(
               pInterface,
               game::slot::HudHeatMeterSetOverride,
               0.0f
           );
}

CHudBustedMeter CHudWidgetArray::GetBustedMeter() const
{
    return CHudBustedMeter(GetWidget(game::layout::HudBustedMeter));
}

CHudGetAwayMeter CHudWidgetArray::GetGetAwayMeter() const
{
    return CHudGetAwayMeter(GetWidget(game::layout::HudGetAwayMeter));
}

void* CHudWidgetArray::GetWidget(std::size_t nOffset) const
{
    if (!IsValid() || nOffset + sizeof(void*) > game::layout::HudWidgetPointerExtent)
    {
        return nullptr;
    }
    void* pWidget = game::Field<void*>(m_pNativeHud, nOffset);
    return GameMemory::IsReadable(pWidget) ? pWidget : nullptr;
}
} // namespace cpa::nfs
