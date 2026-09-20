#pragma once
#include "platform/mw05/types.hpp"
#include "platform/calling_conventions.hpp"
#include <cstdint>
namespace cpa::nfs
{
// Borrowed native score object. Session/lease/restart policy lives separately.
class MusicFlowView final
{
public:
    using StopFunction = void(CPA_THISCALL*)(native::MusicFlow*);
    explicit MusicFlowView(
    native::MusicFlow* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    int GetMode() const;
    // Resolve and validate the native object before accessing event/control fields.
    std::uint32_t GetCurrentEvent() const;
    std::uint32_t GetPreviousEvent() const;
    void ClearCurrentEvent() const;
    std::int8_t GetControl() const;
    std::int8_t GetPreviousControl() const;
    int GetCurrentSlotState() const;
    bool TryStartPursuitMusic() const;
    bool StartInteractive(std::uint32_t event) const;
    bool StartLicensed(std::uint32_t event) const;
    bool StopInteractive(StopFunction original = nullptr) const;

private:
    native::MusicFlow* m_object;
};
} // namespace cpa::nfs
