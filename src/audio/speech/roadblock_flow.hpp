#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>

namespace cpa::nfs
{
// Borrowed native flow; resolve from SoundAI for each synchronous operation.
class RoadblockFlowView final
{
public:
    explicit RoadblockFlowView(native::RoadblockFlow* object) :
        m_object(object)
    {
    }

    bool IsReadable() const;
    bool CanUpdate() const;
    std::uint32_t GetFlags() const;
    void MarkRequestReported() const; // Requires CanUpdate(); preserves other native flags.
    void Update() const; // Requires CanUpdate() before the operation.
private:
    native::RoadblockFlow* m_object;
};

class StrategyFlowView final
{
public:
    explicit StrategyFlowView(native::StrategyFlow* object) :
        m_object(object)
    {
    }

    bool ReadStage(int& stage) const;

private:
    native::StrategyFlow* m_object;
};
} // namespace cpa::nfs
