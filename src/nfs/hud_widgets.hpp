#pragma once

#include <cstddef>

namespace cpa::nfs
{

class CHudGenericMessage final
{
public:
    CHudGenericMessage() = default;
    explicit CHudGenericMessage(void* pNativeWidget);

    bool IsValid() const;
    bool Request(const char* szText) const;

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
