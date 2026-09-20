#pragma once
#include "core/calling_conventions.hpp"
#include <cstdint>
namespace cpa::nfs
{
// Borrowed native score object. Session/lease/restart policy lives separately.
class MusicFlowView final
{
public:
    using StopFunction = void(CPA_THISCALL*)(void*);
    explicit MusicFlowView(
    void* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    int GetMode() const;
    int GetCurrentSlotState() const;
    bool TryStartPursuitMusic() const;
    bool StartInteractive(std::uint32_t event) const;
    bool StartLicensed(std::uint32_t event) const;
    bool StopInteractive(StopFunction original = nullptr) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
