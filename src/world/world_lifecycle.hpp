#pragma once
#include <cstdint>

namespace cpa
{
class WorldLifecycle final
{
public:
    void Update(bool statusValid, bool loading, bool driving);

    bool IsLoading() const
    {
        return m_loading;
    }

    bool HasWorld() const
    {
        return m_hasWorld;
    }

    bool CanDrive() const
    {
        return m_driving;
    }

    std::uint32_t GetGeneration() const
    {
        return m_generation;
    }

    bool IsCurrentGeneration(std::uint32_t value) const
    {
        return m_hasWorld && value != 0 && value == m_generation;
    }

private:
    std::uint32_t m_generation = 0;
    bool m_loading = false;
    bool m_hasWorld = false;
    bool m_driving = false;
};
} // namespace cpa
