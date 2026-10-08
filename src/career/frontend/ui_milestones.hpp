#pragma once
#include "platform/mw05/types.hpp"
#include "ui/controls/grid_menu.hpp"
#include "ui/frontend/map/frontend_map.hpp"

namespace cpa::nfs
{
// Borrowed screen; only use during a validated live menu callback.
class UIMilestonesView final
{
public:
    explicit UIMilestonesView(native::UIMilestones* object) :
        m_object(object)
    {
    }

    static UIMilestonesView CreateFromGrid(native::GridMenu* grid);

    native::UIMilestones* GetNativeObject() const
    {
        return m_object;
    }

    const char* GetPackageName() const;
    GridMenuView GetGrid() const;
    FrontendMapView GetMap() const;
    native::FrontendMapResource* GetMapResource() const;
    unsigned GetSelectedIndex(unsigned count) const;
    void SetTitleObject(std::uint32_t hash) const;
    void NotifyGrid(std::uint32_t message, void* object, std::uint32_t param1, std::uint32_t param2) const;

private:
    native::UIMilestones* m_object;
};
} // namespace cpa::nfs
