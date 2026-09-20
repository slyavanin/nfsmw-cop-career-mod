#pragma once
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
} // namespace cpa::nfs
