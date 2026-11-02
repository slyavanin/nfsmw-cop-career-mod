#pragma once
#include "platform/sdk.hpp"
#include "ui/feng/fe_text.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
class CHudGenericMessage final
{
public:
    CHudGenericMessage() = default;
    explicit CHudGenericMessage(native::HudGenericMessage* pNativeWidget);

    bool IsValid() const;
    // Returns the native acceptance result; lower-priority messages may be rejected.
    bool Request(const char* szText, int nPriority = 0, std::uint32_t nColor = 0u) const;
    bool RequestPoliceRaceDefeat() const;
    bool RequestLocalized(const char* english, const wchar_t* russian, int priority) const;
    CFEText GetPersistentTextAnchor() const;
    void HideText() const;

private:
    void* GetInterface() const;
    native::HudGenericMessage* m_pNativeWidget = nullptr;
};

struct PursuitMilestoneDisplay final
{
    bool visible = false;
    std::array<std::uint32_t, 4> icons{};
    std::array<bool, 4> iconCompleted{};
    char completed[24]{};
    char progress[192]{};
};

class CHudPursuitBoard final
{
public:
    CHudPursuitBoard() = default;
    explicit CHudPursuitBoard(native::HudPursuitBoard* pNativeWidget);

    bool IsValid() const;
    native::HudPursuitBoard* GetNativeObject() const;
    bool SetVisible(bool bVisible) const;
    bool SetSecondaryVisible(bool bVisible) const;
    bool SetAuxiliaryProgress(float fProgress) const;
    bool SetArrestEvadeProgress(float fProgress, bool bBusted) const;
    bool SetBackupSeconds(float fSeconds) const;
    bool SetTargetInSight(bool bInSight) const;
    bool SetElapsedSeconds(float fSeconds) const;
    bool SetGaugeCurrent(float fValue) const;
    bool SetGaugeMaximum(float fValue) const;
    bool SetUnitCount(int nCount) const;
    bool SetTakedownCount(int nCount, std::uint32_t nVehicleClassHash, int nScoreMultiplier, int nReserved) const;
    bool SetInfractionCount(int nCount) const;
    bool SetScore(std::uint32_t nScore) const;
    bool SetSpecialUnitPresent(bool bPresent) const;
    bool SetBounty(std::uint32_t nBounty) const;
    bool SetMilestones(const PursuitMilestoneDisplay& display) const;
    bool SetModel(bool bVisible, float fArrestProgress, bool bBusted, float fBackupSeconds, int nUnitCount) const;

private:
    void* GetInterface() const;
    native::HudPursuitBoard* m_pNativeWidget = nullptr;
};

class CHudBustedMeter final
{
public:
    CHudBustedMeter() = default;
    explicit CHudBustedMeter(native::HudBustedMeter* pNativeWidget);

    bool IsValid() const;
    bool SetVisible(bool bVisible) const;
    bool SetReady(bool bReady) const;
    bool SetProgress(float fProgress) const;
    bool SetBusted(bool bBusted) const;
    void HideAndReset() const;

private:
    void* GetInterface() const;
    native::HudBustedMeter* m_pNativeWidget = nullptr;
};

class CHudGetAwayMeter final
{
public:
    CHudGetAwayMeter() = default;
    explicit CHudGetAwayMeter(native::HudGetAwayMeter* pNativeWidget);

    bool IsValid() const;
    bool SetVisible(bool bVisible) const;
    void Hide() const;

private:
    void* GetInterface() const;
    native::HudGetAwayMeter* m_pNativeWidget = nullptr;
};

class CHudHeatMeter final
{
public:
    explicit CHudHeatMeter(native::HudHeatMeter* object) :
        m_object(object)
    {
    }

    bool SetPursuitHeat(float heat) const;

private:
    native::HudHeatMeter* m_object;
};

// Root stock HUD widget array passed to HUD::Update. Child lookup and every
// recovered layout offset are contained here.
class CHudWidgetArray final
{
public:
    CHudWidgetArray() = default;
    explicit CHudWidgetArray(native::HudWidgetArray* pNativeHud);

    bool IsValid() const;
    bool IsPresentationEnabled() const;
    native::HudWidgetArray* GetNativeObject() const;
    CHudGenericMessage GetGenericMessage() const;
    CHudPursuitBoard GetPursuitBoard() const;
    bool SetPursuitHeat(float fHeat) const;
    CHudBustedMeter GetBustedMeter() const;
    CHudGetAwayMeter GetGetAwayMeter() const;

private:
    void* GetWidget(std::size_t nOffset) const;
    native::HudWidgetArray* m_pNativeHud = nullptr;
};
} // namespace cpa::nfs
