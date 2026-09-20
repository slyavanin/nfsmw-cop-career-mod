#pragma once
#include "platform/mw05/types.hpp"
#include "platform/calling_conventions.hpp"
#include <cstdint>
namespace cpa::nfs
{
// Requires a live screen callback and validated menu entrypoints.
// These views borrow native base options. They do not claim the extra fields
// of milestone/bounty-specific options or own an option after AddOption.
class GridMenuOptionView final
{
public:
    explicit GridMenuOptionView(
    native::GridMenuOption* object = nullptr) :
        m_object(object)
    {
    }
    static GridMenuOptionView Create(std::uint32_t icon, std::uint32_t language);
    native::GridMenuOption* GetNativeObject() const
    {
        return m_object;
    }

private:
    native::GridMenuOption* m_object;
};
class GridMenuView final
{
public:
    explicit GridMenuView(
    native::GridMenu* object) :
        m_object(object)
    {
    }
    GridMenuOptionView GetOption(unsigned index) const;
    void Clear() const;
    void Refresh() const;
    void AddOption(GridMenuOptionView option) const;
    void Select(int index) const;

private:
    native::GridMenu* m_object;
};
} // namespace cpa::nfs
