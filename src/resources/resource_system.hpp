#pragma once

#include "resources/lzc_resource_loader.hpp"

namespace cpa
{
class CResourceSystem final
{
public:
    CResourceSystem() = default;
    CResourceSystem(const CResourceSystem&) = delete;
    CResourceSystem& operator=(const CResourceSystem&) = delete;

    CLzcResourceLoader& Loader()
    {
        return m_loader;
    }
    const CLzcResourceLoader& Loader() const
    {
        return m_loader;
    }
    bool IsInstalled() const
    {
        return m_loader.IsInstalled();
    }
    bool Install(
    CLzcResourceLoader::LogFn log, CLzcResourceLoader::ResourceReadyFn iconReady
    )
    {
        return m_loader.Install(log, iconReady);
    }

private:
    CLzcResourceLoader m_loader;
};
} // namespace cpa
