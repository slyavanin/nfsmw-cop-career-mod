#pragma once
#include <cstdint>
namespace cpa::nfs
{
// Borrowed native objects. Accessors require IsValid(), calls require native
// entrypoints validated by the radio exchange before its first mutation.
class SetupFlowView final
{
public:
    explicit SetupFlowView(
    void* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    int GetState() const;
    int GetStage() const;
    void SetReportingUnit(std::int16_t unit) const;
    void SetStage(int stage) const;

private:
    void* m_object;
};
class EAXDispatchView final
{
public:
    explicit EAXDispatchView(
    void* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    void AcknowledgePursuit() const;

private:
    void* m_object;
};
} // namespace cpa::nfs
