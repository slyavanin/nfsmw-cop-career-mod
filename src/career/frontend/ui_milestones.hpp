#pragma once
#include "frontend/grid_menu.hpp"
#include "frontend/map/frontend_map.hpp"
namespace cpa::nfs
{
// Borrowed screen; only use during a validated live menu callback.
class UIMilestonesView final
{
public:
    explicit UIMilestonesView(
    void* object) :
        m_object(object)
    {
    }
    static UIMilestonesView FromGrid(void* grid);
    void* GetNativeObject() const
    {
        return m_object;
    }
    const char* GetPackageName() const;
    GridMenuView GetGrid() const;
    FrontendMapView GetMap() const;
    void* GetMapResource() const;
    unsigned GetSelectedIndex(unsigned count) const;
    void SetTitleObject(std::uint32_t hash) const;
    void NotifyGrid(std::uint32_t message, void* object, std::uint32_t param1, std::uint32_t param2) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
