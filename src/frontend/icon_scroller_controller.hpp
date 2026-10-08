#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>

namespace cpa::nfs
{
class IconScrollerControllerView final
{
public:
    explicit IconScrollerControllerView(native::IconScrollerController* object) :
        m_object(object)
    {
    }

    static IconScrollerControllerView CreateFromScreen(native::IconScroller* screen);

    native::IconScrollerController* GetNativeObject() const
    {
        return m_object;
    }

    native::IconScroller* GetScreen() const;
    bool ReadCurrentIndex(std::uint32_t& index) const;

private:
    native::IconScrollerController* m_object;
};
} // namespace cpa::nfs
