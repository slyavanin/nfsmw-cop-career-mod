#include "ui/controls/icon_scroller.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
IconOptionView IconScrollerView::GetCurrentOption() const
{
    return IconOptionView(
        GameMemory::IsReadable(m_object, mw05::layout::IconScrollerCurrentOption + sizeof(void*))
            ? mw05::GetField<native::IconOption*>(m_object, mw05::layout::IconScrollerCurrentOption)
            : nullptr
    );
}

CFEText IconScrollerView::GetPrimaryText() const
{
    return CFEText(
        GameMemory::IsReadable(m_object, mw05::layout::IconScrollerPrimaryText + sizeof(void*))
            ? mw05::GetField<native::FEText*>(m_object, mw05::layout::IconScrollerPrimaryText)
            : nullptr
    );
}

bool IconScrollerView::IsAcceptEnabled() const
{
    return GameMemory::IsReadable(m_object, mw05::layout::IconScrollerAcceptEnabled + 1u) && mw05::GetField<std::uint8_t>(
               m_object,
               mw05::layout::IconScrollerAcceptEnabled
           );
}

IconOptionView IconScrollerView::FindOptionByIconHash(std::uint32_t nIconHash, std::uint32_t limit) const
{
    return FindFrom(GetCurrentOption(), nIconHash, limit);
}

IconOptionView IconScrollerView::FindFrom(IconOptionView start, std::uint32_t nIconHash, std::uint32_t limit)
{
    native::IconOption* const pCurrent = start.GetNativeObject();
    if (!GameMemory::IsReadable(pCurrent, mw05::layout::IconOptionSize))
    {
        return IconOptionView();
    }
    if (mw05::GetField<std::uint32_t>(pCurrent, mw05::layout::IconOptionIconHash) == nIconHash)
    {
        return IconOptionView(pCurrent);
    }

    auto* const pCurrentLink = reinterpret_cast<std::uint8_t*>(pCurrent) + mw05::layout::IconOptionNextLink;
    for (std::size_t nDirection = 0u; nDirection < mw05::layout::IntrusiveListDirectionCount; ++nDirection)
    {
        void* pLink = pCurrentLink;
        for (std::uint32_t nProbe = 0u; nProbe < limit; ++nProbe)
        {
            if (!GameMemory::IsReadable(pLink, mw05::layout::IntrusiveListLinkSize))
            {
                break;
            }
            pLink = mw05::GetField<void*>(pLink, nDirection * sizeof(void*));
            if (pLink == pCurrentLink)
            {
                break;
            }
            if (!GameMemory::IsReadable(pLink, mw05::layout::IntrusiveListLinkSize))
            {
                break;
            }
            auto* const pCandidate = static_cast<std::uint8_t*>(pLink) - mw05::layout::IconOptionNextLink;
            if (GameMemory::IsReadable(pCandidate, mw05::layout::IconOptionSize) && mw05::GetField<std::uint32_t>(
                    pCandidate,
                    mw05::layout::IconOptionIconHash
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
    using Add = native::FEObject*(NFSMOD_THISCALL*)(native::IconScroller*, native::IconOption*);
    const auto call = GameMemory::GetRebasedFunction<Add>(mw05::address::function::IconScrollerAddOption);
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
    auto* const pItemLink = reinterpret_cast<std::uint8_t*>(item.GetNativeObject()) + mw05::layout::IconOptionNextLink;
    auto* const pAnchorLink = reinterpret_cast<std::uint8_t*>(anchor.GetNativeObject()) +
                              mw05::layout::IconOptionNextLink;
    void* const pFirstAfterAnchor = mw05::GetField<void*>(pAnchorLink, mw05::layout::IntrusiveListNext);
    if (pFirstAfterAnchor == pItemLink)
    {
        return true;
    }
    if (!GameMemory::IsReadable(pFirstAfterAnchor, mw05::layout::IntrusiveListLinkSize))
    {
        return false;
    }

    void* const pItemPrevious = mw05::GetField<void*>(pItemLink, sizeof(void*));
    void* const pItemNext = mw05::GetField<void*>(pItemLink, mw05::layout::IntrusiveListNext);
    if (!GameMemory::IsReadable(pItemPrevious, mw05::layout::IntrusiveListLinkSize) || !GameMemory::IsReadable(
            pItemNext,
            mw05::layout::IntrusiveListLinkSize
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
        if (!GameMemory::IsReadable(pProbeLink, mw05::layout::IntrusiveListLinkSize) || !GameMemory::IsReadable(
                static_cast<std::uint8_t*>(pProbeLink) - mw05::layout::IconOptionNextLink,
                mw05::layout::IconOptionSize
            ))
        {
            break;
        }
        pProbeLink = mw05::GetField<void*>(pProbeLink, mw05::layout::IntrusiveListNext);
    }
    if (!bItemReachable)
    {
        return false;
    }

    auto* const pFirstOption = static_cast<std::uint8_t*>(pFirstAfterAnchor) - mw05::layout::IconOptionNextLink;
    if (!GameMemory::IsReadable(pFirstOption, mw05::layout::IconOptionSize))
    {
        return false;
    }
    const float fItemPosition = mw05::GetField<float>(pFirstOption, mw05::layout::IconOptionCarouselPosition);
    pProbeLink = pFirstAfterAnchor;
    while (pProbeLink != pItemLink)
    {
        void* const pNextLink = mw05::GetField<void*>(pProbeLink, mw05::layout::IntrusiveListNext);
        auto* const pProbeOption = static_cast<std::uint8_t*>(pProbeLink) - mw05::layout::IconOptionNextLink;
        auto* const pNextOption = static_cast<std::uint8_t*>(pNextLink) - mw05::layout::IconOptionNextLink;
        if (!GameMemory::IsReadable(pProbeOption, mw05::layout::IconOptionSize) || !GameMemory::IsReadable(
                pNextOption,
                mw05::layout::IconOptionSize
            ))
        {
            return false;
        }
        mw05::GetField<float>(pProbeOption, mw05::layout::IconOptionCarouselPosition) = mw05::GetField<float>(
            pNextOption,
            mw05::layout::IconOptionCarouselPosition
        );
        pProbeLink = pNextLink;
    }
    mw05::GetField<float>(item.GetNativeObject(), mw05::layout::IconOptionCarouselPosition) = fItemPosition;

    mw05::GetField<void*>(pItemPrevious, mw05::layout::IntrusiveListNext) = pItemNext;
    mw05::GetField<void*>(pItemNext, sizeof(void*)) = pItemPrevious;
    mw05::GetField<void*>(pAnchorLink, mw05::layout::IntrusiveListNext) = pItemLink;
    mw05::GetField<void*>(pItemLink, sizeof(void*)) = pAnchorLink;
    mw05::GetField<void*>(pItemLink, mw05::layout::IntrusiveListNext) = pFirstAfterAnchor;
    mw05::GetField<void*>(pFirstAfterAnchor, sizeof(void*)) = pItemLink;

    return true;
}
} // namespace cpa::nfs
