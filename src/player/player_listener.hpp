#pragma once

namespace cpa
{
// Presentation boundary after binding state has been prepared. Native ownership
// and detach remain in the gameplay coordinator's safe callback phases.
struct IPolicePlayerListener
{
    virtual ~IPolicePlayerListener() = default;

    virtual void OnPolicePlayerBindingStarted()
    {
    }

    virtual void OnPolicePlayerDetached()
    {
    }
};
} // namespace cpa
