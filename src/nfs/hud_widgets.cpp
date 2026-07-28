#include "nfs/hud_widgets.hpp"

#include <cmath>
#include <cstdint>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

bool HasVTable(void* pObject, std::uintptr_t nVTable)
{
    return GameMemory::IsReadable(pObject) &&
        *reinterpret_cast<void**>(pObject) ==
            reinterpret_cast<void*>(
                GameMemory::Rebase(nVTable));
}

void* ValidateInterface(
    void* pObject,
    std::uintptr_t nObjectVTable,
    std::uintptr_t nInterfaceVTable,
    std::size_t nObjectSize)
{
    if (!GameMemory::IsReadable(pObject, nObjectSize) ||
        !HasVTable(pObject, nObjectVTable))
    {
        return nullptr;
    }
    auto* pInterface =
        static_cast<std::uint8_t*>(pObject) +
        game::layout::HudInterface;
    return HasVTable(pInterface, nInterfaceVTable)
        ? pInterface
        : nullptr;
}

}

CHudGenericMessage::CHudGenericMessage(
    void* pNativeWidget)
    : m_pNativeWidget(pNativeWidget)
{
}

void* CHudGenericMessage::GetInterface() const
{
    return ValidateInterface(
        m_pNativeWidget,
        game::address::vtable::GenericMessage,
        game::address::vtable::GenericMessageInterface,
        game::layout::HudInterface + sizeof(void*));
}

bool CHudGenericMessage::IsValid() const
{
    return GetInterface() != nullptr;
}

bool CHudGenericMessage::Request(
    const char* szText) const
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
    auto** pTable =
        *reinterpret_cast<void***>(pInterface);
    if (!GameMemory::IsReadable(pTable + 1) ||
        pTable[1] != reinterpret_cast<void*>(
            GameMemory::Rebase(
                game::address::function::
                    GenericMessageRequest)))
    {
        return false;
    }
    using TRequest = void(CPA_THISCALL*)(
        void*, const char*, bool, std::uint32_t,
        std::uint32_t, std::uint32_t, std::uint32_t);
    reinterpret_cast<TRequest>(pTable[1])(
        pInterface, szText, false,
        0x8AB83EDBu, 0u, 0u, 0u);
    return true;
}

CHudPursuitBoard::CHudPursuitBoard(
    void* pNativeWidget)
    : m_pNativeWidget(pNativeWidget)
{
}

void* CHudPursuitBoard::GetInterface() const
{
    return ValidateInterface(
        m_pNativeWidget,
        game::address::vtable::HudPursuitBoard,
        game::address::vtable::
            HudPursuitBoardInterface,
        0xD8u);
}

bool CHudPursuitBoard::IsValid() const
{
    return GetInterface() != nullptr;
}

bool CHudPursuitBoard::SetModel(
    bool bVisible, float fArrestProgress,
    bool bBusted, int nUnitCount) const
{
    void* pInterface = GetInterface();
    if (!pInterface)
    {
        return false;
    }

    using TSetVisible =
        void(CPA_THISCALL*)(void*, bool);
    using TSetArrestProgress =
        void(CPA_THISCALL*)(void*, float, bool);
    using TSetUnitCount =
        void(CPA_THISCALL*)(void*, int);
    const auto setVisible =
        GameMemory::VirtualFunction<TSetVisible>(
            pInterface,
            game::slot::PursuitBoardVisible);
    const auto setArrestProgress =
        GameMemory::VirtualFunction<TSetArrestProgress>(
            pInterface,
            game::slot::PursuitBoardArrestProgress);
    const auto setUnitCount =
        GameMemory::VirtualFunction<TSetUnitCount>(
            pInterface,
            game::slot::PursuitBoardUnitCount);
    if (setVisible !=
            reinterpret_cast<TSetVisible>(
                GameMemory::Rebase(
                    game::address::function::
                        SetPursuitBoardVisible)) ||
        setArrestProgress !=
            reinterpret_cast<TSetArrestProgress>(
                GameMemory::Rebase(
                    game::address::function::
                        SetPursuitBoardArrestProgress)) ||
        setUnitCount !=
            reinterpret_cast<TSetUnitCount>(
                GameMemory::Rebase(
                    game::address::function::
                        SetPursuitBoardUnitCount)))
    {
        return false;
    }

    if (!std::isfinite(fArrestProgress) ||
        fArrestProgress < 0.0f)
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

    setVisible(pInterface, bVisible);
    setArrestProgress(
        pInterface, fArrestProgress, bBusted);
    setUnitCount(pInterface, nUnitCount);
    return true;
}

CHudBustedMeter::CHudBustedMeter(
    void* pNativeWidget)
    : m_pNativeWidget(pNativeWidget)
{
}

bool CHudBustedMeter::IsValid() const
{
    return ValidateInterface(
               m_pNativeWidget,
               game::address::vtable::BustedMeter,
               game::address::vtable::
                   BustedMeterInterface,
               0x52u) != nullptr;
}

void CHudBustedMeter::HideAndReset() const
{
    if (!IsValid())
    {
        return;
    }
    game::Field<std::uint8_t>(
        m_pNativeWidget, 0x38u) = 0;
    game::Field<std::uint32_t>(
        m_pNativeWidget, 0x3Cu) = 0;
    game::Field<std::uint8_t>(
        m_pNativeWidget, 0x40u) = 0;
    game::Field<std::uint8_t>(
        m_pNativeWidget, 0x50u) = 0;
    game::Field<std::uint8_t>(
        m_pNativeWidget, 0x51u) = 0;
}

CHudGetAwayMeter::CHudGetAwayMeter(
    void* pNativeWidget)
    : m_pNativeWidget(pNativeWidget)
{
}

bool CHudGetAwayMeter::IsValid() const
{
    return ValidateInterface(
               m_pNativeWidget,
               game::address::vtable::GetAwayMeter,
               game::address::vtable::
                   GetAwayMeterInterface,
               0x44u) != nullptr;
}

void CHudGetAwayMeter::Hide() const
{
    if (IsValid())
    {
        game::Field<std::uint8_t>(
            m_pNativeWidget, 0x38u) = 0;
    }
}

CHudWidgetArray::CHudWidgetArray(void* pNativeHud)
    : m_pNativeHud(pNativeHud)
{
}

bool CHudWidgetArray::IsValid() const
{
    return GameMemory::IsReadable(
               m_pNativeHud,
               game::layout::HudWidgetPointerExtent) &&
        HasVTable(
            m_pNativeHud,
            game::address::vtable::HudWidgetArray);
}

void* CHudWidgetArray::GetNativeObject() const
{
    return IsValid() ? m_pNativeHud : nullptr;
}

void* CHudWidgetArray::GetWidget(
    std::size_t nOffset) const
{
    if (!IsValid() ||
        nOffset + sizeof(void*) >
            game::layout::HudWidgetPointerExtent)
    {
        return nullptr;
    }
    void* pWidget =
        game::Field<void*>(m_pNativeHud, nOffset);
    return GameMemory::IsReadable(pWidget)
        ? pWidget
        : nullptr;
}

CHudGenericMessage
CHudWidgetArray::GetGenericMessage() const
{
    return CHudGenericMessage(
        GetWidget(
            game::layout::HudGenericMessage));
}

CHudPursuitBoard
CHudWidgetArray::GetPursuitBoard() const
{
    return CHudPursuitBoard(
        GetWidget(
            game::layout::HudPursuitBoard));
}

CHudBustedMeter
CHudWidgetArray::GetBustedMeter() const
{
    return CHudBustedMeter(
        GetWidget(
            game::layout::HudBustedMeter));
}

CHudGetAwayMeter
CHudWidgetArray::GetGetAwayMeter() const
{
    return CHudGetAwayMeter(
        GetWidget(
            game::layout::HudGetAwayMeter));
}

} // namespace cpa::nfs
