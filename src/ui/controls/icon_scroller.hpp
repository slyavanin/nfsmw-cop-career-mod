#pragma once
#include "platform/sdk.hpp"
#include "ui/controls/icon_option.hpp"
#include "ui/feng/fe_text.hpp"

namespace cpa::nfs
{
// Borrowed controller; options remain owned by the native menu.
class IconScrollerView final
{
public:
    explicit IconScrollerView(native::IconScroller* object) :
        m_object(object)
    {
    }

    IconOptionView GetCurrentOption() const;
    CFEText GetPrimaryText() const;
    bool IsAcceptEnabled() const;
    IconOptionView FindOptionByIconHash(std::uint32_t hash, std::uint32_t limit) const;
    static IconOptionView FindFrom(IconOptionView start, std::uint32_t hash, std::uint32_t limit);
    FEObjectView AddOption(IconOptionView option) const;
    static bool PlaceAfter(IconOptionView item, IconOptionView anchor, std::uint32_t limit);

private:
    native::IconScroller* m_object;
};
} // namespace cpa::nfs
