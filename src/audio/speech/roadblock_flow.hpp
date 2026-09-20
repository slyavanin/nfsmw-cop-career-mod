#pragma once
#include <cstdint>
namespace cpa::nfs
{
// Borrowed native flow; resolve from SoundAI for each synchronous operation.
class RoadblockFlowView final
{
public:
    explicit RoadblockFlowView(
    void* object) :
        m_object(object)
    {
    }
    bool IsReadable() const;
    bool CanUpdate() const;
    std::uint32_t GetFlags() const;
    void Update() const; // Requires CanUpdate() before the operation.
private:
    void* m_object;
};
class StrategyFlowView final
{
public:
    explicit StrategyFlowView(
    void* object) :
        m_object(object)
    {
    }
    bool ReadStage(int& stage) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
