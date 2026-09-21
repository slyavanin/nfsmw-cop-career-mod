#pragma once

namespace cpa
{
// Synchronous frontend-thread notifications. Package names are borrowed only
// for the callback; listeners must resolve package views when using them later.
struct IFrontendListener
{
    virtual ~IFrontendListener() = default;

    virtual void OnServiceFrontendOpening()
    {
    }

    virtual void OnFrontendPackageStarting(const char*)
    {
    }

    virtual void OnFrontendPackageReady(const char*)
    {
    }

    // Runs after ready listeners, including when no readable name is available.
    virtual void OnFrontendStartupCompleted()
    {
    }
};
} // namespace cpa
