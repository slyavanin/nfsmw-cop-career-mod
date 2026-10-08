#pragma once

#include "resource/lzc_resource_loader.hpp"

namespace cpa
{
class CResourceSystem final
{
public:
    CResourceSystem() = default;
    CResourceSystem(const CResourceSystem&) = delete;
    CResourceSystem& operator=(const CResourceSystem&) = delete;

    CLzcResourceLoader& GetLoader()
    {
        return m_loader;
    }

    const CLzcResourceLoader& GetLoader() const
    {
        return m_loader;
    }

    bool IsInstalled() const
    {
        return m_loader.IsInstalled();
    }

    bool Install(CLzcResourceLoader::LogFn log, CLzcResourceLoader::ResourceCompletionFn iconCompleted);

    bool EnsurePoliceHudQueued()
    {
        return m_loader.EnsureQueued(m_hud);
    }

    bool EnsurePoliceCareerIconQueued()
    {
        return m_loader.EnsureQueued(m_icon);
    }

    bool IsPoliceHudReady() const
    {
        return m_loader.IsReady(m_hud);
    }

    bool IsPoliceCareerIconReady() const
    {
        return m_loader.IsReady(m_icon);
    }

    bool IsPoliceFrontendReady() const
    {
        return m_loader.IsReady(m_frontend);
    }

private:
    CLzcResourceLoader m_loader;
    CLzcResourceLoader::ResourceId m_hud = CLzcResourceLoader::InvalidResource;
    CLzcResourceLoader::ResourceId m_icon = CLzcResourceLoader::InvalidResource;
    CLzcResourceLoader::ResourceId m_frontend = CLzcResourceLoader::InvalidResource;
};
} // namespace cpa
