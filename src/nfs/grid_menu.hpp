#pragma once
#include "core/calling_conventions.hpp"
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
    void* object = nullptr) :
        m_object(object)
    {
    }
    static GridMenuOptionView Create(std::uint32_t icon, std::uint32_t language);
    void* GetNativeObject() const
    {
        return m_object;
    }

private:
    void* m_object;
};
class GridMenuView final
{
public:
    explicit GridMenuView(
    void* object) :
        m_object(object)
    {
    }
    GridMenuOptionView GetOption(unsigned index) const;
    void Clear() const;
    void Refresh() const;
    void AddOption(GridMenuOptionView option) const;
    void Select(int index) const;

private:
    void* m_object;
};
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
    unsigned GetSelectedIndex(unsigned count) const;
    void SetTitleObject(std::uint32_t hash) const;
    void NotifyGrid(std::uint32_t message, void* object, std::uint32_t param1, std::uint32_t param2) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
