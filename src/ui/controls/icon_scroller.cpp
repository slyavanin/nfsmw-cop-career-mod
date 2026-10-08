#include "ui/controls/icon_scroller.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
IconOptionView IconScrollerView::GetCurrentOption() const
{
    return IconOptionView(
        GameMemory::IsReadable(m_object, game::layout::IconScrollerCurrentOption + sizeof(void*))
            ? game::GetField<native::IconOption*>(m_object, game::layout::IconScrollerCurrentOption)
            : nullptr
    );
}

CFEText IconScrollerView::GetPrimaryText() const
{
    return CFEText(
        GameMemory::IsReadable(m_object, game::layout::IconScrollerPrimaryText + sizeof(void*))
            ? game::GetField<native::FEText*>(m_object, game::layout::IconScrollerPrimaryText)
            : nullptr
    );
}

bool IconScrollerView::IsAcceptEnabled() const
{
    return GameMemory::IsReadable(m_object, game::layout::IconScrollerAcceptEnabled + 1u) && game::GetField<std::uint8_t>(
               m_object,
               game::layout::IconScrollerAcceptEnabled
           );
}

IconOptionView IconScrollerView::FindOptionByIconHash(std::uint32_t nIconHash, std::uint32_t limit) const
{
    return FindFrom(GetCurrentOption(), nIconHash, limit);
}

IconOptionView IconScrollerView::FindFrom(IconOptionView start, std::uint32_t nIconHash, std::uint32_t limit)
{
    native::IconOption* const pCurrent = start.GetNativeObject();
    if (!GameMemory::IsReadable(pCurrent, game::layout::IconOptionSize))
    {
        return IconOptionView();
    }
    if (game::GetField<std::uint32_t>(pCurrent, game::layout::IconOptionIconHash) == nIconHash)
    {
        return IconOptionView(pCurrent);
    }

    auto* const pCurrentLink = reinterpret_cast<std::uint8_t*>(pCurrent) + game::layout::IconOptionNextLink;
    for (std::size_t nDirection = 0u; nDirection < game::layout::IntrusiveListDirectionCount; ++nDirection)
    {
        void* pLink = pCurrentLink;
        for (std::uint32_t nProbe = 0u; nProbe < limit; ++nProbe)
        {
            if (!GameMemory::IsReadable(pLink, game::layout::IntrusiveListLinkSize))
            {
                break;
            }
            pLink = game::GetField<void*>(pLink, nDirection * sizeof(void*));
            if (pLink == pCurrentLink)
            {
                break;
            }
            if (!GameMemory::IsReadable(pLink, game::layout::IntrusiveListLinkSize))
            {
                break;
            }
            auto* const pCandidate = static_cast<std::uint8_t*>(pLink) - game::layout::IconOptionNextLink;
            if (GameMemory::IsReadable(pCandidate, game::layout::IconOptionSize) && game::GetField<std::uint32_t>(
                    pCandidate,
                    game::layout::IconOptionIconHash
                ) == nIconHash)
            {
                return IconOptionView(reinterpret_cast<native::IconOption*>(pCandidate));
            }
        }
    }
    return IconOptionView();
}

FEObjectView IconScrollerView::AddOption(IconOptionView option) const
{
    using Add = native::FEObject*(CPA_THISCALL*)(native::IconScroller*, native::IconOption*);
    const auto call = GameMemory::GetRebasedFunction<Add>(game::address::function::IconScrollerAddOption);
    return FEObjectView(
        m_object && option.IsValid() && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(call))
            ? call(m_object, option.GetNativeObject())
            : nullptr
    );
}

bool IconScrollerView::PlaceAfter(IconOptionView item, IconOptionView anchor, std::uint32_t limit)
{
    if (!item.IsValid() || !anchor.IsValid() || item.GetNativeObject() == anchor.GetNativeObject())
    {
        return false;
    }
    auto* const pItemLink = reinterpret_cast<std::uint8_t*>(item.GetNativeObject()) + game::layout::IconOptionNextLink;
    auto* const pAnchorLink = reinterpret_cast<std::uint8_t*>(anchor.GetNativeObject()) +
                              game::layout::IconOptionNextLink;
    void* const pFirstAfterAnchor = game::GetField<void*>(pAnchorLink, game::layout::IntrusiveListNext);
    if (pFirstAfterAnchor == pItemLink)
    {
        return true;
    }
    if (!GameMemory::IsReadable(pFirstAfterAnchor, game::layout::IntrusiveListLinkSize))
    {
        return false;
    }

    void* const pItemPrevious = game::GetField<void*>(pItemLink, sizeof(void*));
    void* const pItemNext = game::GetField<void*>(pItemLink, game::layout::IntrusiveListNext);
    if (!GameMemory::IsReadable(pItemPrevious, game::layout::IntrusiveListLinkSize) || !GameMemory::IsReadable(
            pItemNext,
            game::layout::IntrusiveListLinkSize
        ))
    {
        return false;
    }

    // Verify that the appended item is reachable after the anchor and rotate
    // the already-assigned carousel coordinates over the same segment. This
    // preserves one coordinate per logical slot even on controllers which
    // do not recompute +0x14 during their finalization pass.
    bool bItemReachable = false;
    void* pProbeLink = pFirstAfterAnchor;
    for (std::uint32_t nProbe = 0u; nProbe < limit; ++nProbe)
    {
        if (pProbeLink == pItemLink)
        {
            bItemReachable = true;
            break;
        }
        if (!GameMemory::IsReadable(pProbeLink, game::layout::IntrusiveListLinkSize) || !GameMemory::IsReadable(
                static_cast<std::uint8_t*>(pProbeLink) - game::layout::IconOptionNextLink,
                game::layout::IconOptionSize
            ))
        {
            break;
        }
        pProbeLink = game::GetField<void*>(pProbeLink, game::layout::IntrusiveListNext);
    }
    if (!bItemReachable)
    {
        return false;
    }

    auto* const pFirstOption = static_cast<std::uint8_t*>(pFirstAfterAnchor) - game::layout::IconOptionNextLink;
    if (!GameMemory::IsReadable(pFirstOption, game::layout::IconOptionSize))
    {
        return false;
    }
    const float fItemPosition = game::GetField<float>(pFirstOption, game::layout::IconOptionCarouselPosition);
    pProbeLink = pFirstAfterAnchor;
    while (pProbeLink != pItemLink)
    {
        void* const pNextLink = game::GetField<void*>(pProbeLink, game::layout::IntrusiveListNext);
        auto* const pProbeOption = static_cast<std::uint8_t*>(pProbeLink) - game::layout::IconOptionNextLink;
        auto* const pNextOption = static_cast<std::uint8_t*>(pNextLink) - game::layout::IconOptionNextLink;
        if (!GameMemory::IsReadable(pProbeOption, game::layout::IconOptionSize) || !GameMemory::IsReadable(
                pNextOption,
                game::layout::IconOptionSize
            ))
        {
            return false;
        }
        game::GetField<float>(pProbeOption, game::layout::IconOptionCarouselPosition) = game::GetField<float>(
            pNextOption,
            game::layout::IconOptionCarouselPosition
        );
        pProbeLink = pNextLink;
    }
    game::GetField<float>(item.GetNativeObject(), game::layout::IconOptionCarouselPosition) = fItemPosition;

    game::GetField<void*>(pItemPrevious, game::layout::IntrusiveListNext) = pItemNext;
    game::GetField<void*>(pItemNext, sizeof(void*)) = pItemPrevious;
    game::GetField<void*>(pAnchorLink, game::layout::IntrusiveListNext) = pItemLink;
    game::GetField<void*>(pItemLink, sizeof(void*)) = pAnchorLink;
    game::GetField<void*>(pItemLink, game::layout::IntrusiveListNext) = pFirstAfterAnchor;
    game::GetField<void*>(pFirstAfterAnchor, sizeof(void*)) = pItemLink;

    return true;
}
} // namespace cpa::nfs
