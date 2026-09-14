#include "world/world_lifecycle.hpp"

namespace cpa
{
void WorldLifecycle::Update(bool statusValid, bool loading, bool driving)
{
    // Losing driving control (NIS/results) does not destroy world objects.
    // Loading or loss of native status invalidates borrowed references once.
    if ((!statusValid || loading) && m_hasWorld)
    {
        if (++m_generation == 0)
        {
            ++m_generation;
        }
        m_hasWorld = false;
    }
    m_loading = loading;
    m_driving = statusValid && !loading && driving;
    if (m_driving && !m_hasWorld)
    {
        if (!m_generation)
        {
            m_generation = 1;
        }
        m_hasWorld = true;
    }
}
} // namespace cpa
