#pragma once
namespace cpa::nfs
{
class IVehicleView;

// Secondary native interface. Never overlay a C++ vtable or own its lifetime.
class IRacerBustStateView final
{
public:
    static IRacerBustStateView Find(const IVehicleView& vehicle);
    bool IsValid() const;
    bool CanCommit() const;
    bool IsReady() const;
    bool Commit() const;
    float GetProgress() const;
    bool SetProgress(float progress) const;

private:
    void* m_object = nullptr;
};
} // namespace cpa::nfs
