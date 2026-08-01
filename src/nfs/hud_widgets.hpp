#pragma once

#include <cstddef>

namespace cpa::nfs
{

// Non-owning wrapper over a type-2 FEng text object. The node remains owned by
// its active .fng package and must be reacquired after every HUD transition.
class CFEText final
{
public:
    CFEText() = default;
    explicit CFEText(void* pNativeText);

    bool IsValid() const;
    void* GetNativeObject() const;
    bool IsVisible() const;
    bool GetCenter(float& fX, float& fY) const;
    bool SetCenter(float fX, float fY) const;
    bool SetText(const char* szText) const;
    bool SetVisible(bool bVisible) const;

private:
    void* m_pNativeText = nullptr;
};

class CHudGenericMessage final
{
public:
    CHudGenericMessage() = default;
    explicit CHudGenericMessage(void* pNativeWidget);

    bool IsValid() const;
    bool Request(const char* szText) const;
    CFEText GetPersistentTextAnchor() const;

private:
    void* GetInterface() const;
    void* m_pNativeWidget = nullptr;
};

class CHudPursuitBoard final
{
public:
    CHudPursuitBoard() = default;
    explicit CHudPursuitBoard(void* pNativeWidget);

    bool IsValid() const;
    bool SetModel(
        bool bVisible, float fArrestProgress,
        bool bBusted, int nUnitCount) const;

private:
    void* GetInterface() const;
    void* m_pNativeWidget = nullptr;
};

class CHudBustedMeter final
{
public:
    CHudBustedMeter() = default;
    explicit CHudBustedMeter(void* pNativeWidget);

    bool IsValid() const;
    void HideAndReset() const;

private:
    void* m_pNativeWidget = nullptr;
};

class CHudGetAwayMeter final
{
public:
    CHudGetAwayMeter() = default;
    explicit CHudGetAwayMeter(void* pNativeWidget);

    bool IsValid() const;
    void Hide() const;

private:
    void* m_pNativeWidget = nullptr;
};

// Root stock HUD widget array passed to HUD::Update. Child lookup and every
// recovered layout offset are contained here.
class CHudWidgetArray final
{
public:
    CHudWidgetArray() = default;
    explicit CHudWidgetArray(void* pNativeHud);

    bool IsValid() const;
    void* GetNativeObject() const;
    CHudGenericMessage GetGenericMessage() const;
    CHudPursuitBoard GetPursuitBoard() const;
    CHudBustedMeter GetBustedMeter() const;
    CHudGetAwayMeter GetGetAwayMeter() const;

private:
    void* GetWidget(std::size_t nOffset) const;
    void* m_pNativeHud = nullptr;
};

} // namespace cpa::nfs
