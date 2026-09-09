#pragma once

#include <cstdint>

#include "nfs/hud_widgets.hpp"

namespace cpa::nfs
{

// Non-owning view of a package managed by the game's active FEng context.
// Package and node lifetimes remain entirely native; callers must resolve
// their nodes again after a frontend or world transition.
class CFEngPackage final
{
public:
    explicit CFEngPackage(const char* szPackageName);

    bool IsLoaded() const;
    CFEText ResolveTextNode(
        std::uint32_t nObjectHash) const;
    bool SetTextNode(
        std::uint32_t nObjectHash,
        const char* szText) const;
    bool SetLiteralTextNode(
        std::uint32_t nObjectHash,
        const char* szText) const;
    bool SetObjectVisible(
        std::uint32_t nObjectHash,
        bool bVisible) const;
    bool GetObjectTransform(std::uint32_t hash,
        float& x, float& y, float& scaleX, float& scaleY) const;
    bool SetObjectTransform(std::uint32_t hash,
        float x, float y, float scaleX, float scaleY) const;
    bool FitTextWidth(std::uint32_t hash, float maximumWidth,
        float baseScale) const;

    const char* GetName() const;

private:
    void* GetManager() const;
    void* ResolveObject(std::uint32_t hash) const;

    const char* m_szPackageName = nullptr;
};

} // namespace cpa::nfs
