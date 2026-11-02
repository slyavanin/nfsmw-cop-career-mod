#pragma once
#include "platform/sdk.hpp"

#include <cstdint>

#include "ui/feng/fe_text.hpp"

namespace cpa::nfs
{
// Non-owning view of a package managed by the game's active FEng context.
// Package and node lifetimes remain entirely native; callers must resolve
// their nodes again after a frontend or world transition.
class CFEngPackage final
{
public:
    explicit CFEngPackage(const char* szPackageName);

    // Load through the caller's current FEng context. The returned package is
    // game-owned and may be invalidated by the next frontend transition.
    void* Load(void* manager, std::uint32_t category) const;
    // Resolve the current frontend manager; never retain it across a transition.
    void* Load(std::uint32_t category) const;
    bool IsLoaded() const;
    // Compare the name of a borrowed native package with this package name.
    bool MatchesNativePackage(const void* package) const;
    CFEText ResolveTextNode(std::uint32_t nObjectHash) const;
    bool SetTextNode(std::uint32_t nObjectHash, const char* szText) const;
    bool SetLiteralTextNode(std::uint32_t nObjectHash, const char* szText) const;
    bool SetObjectVisible(std::uint32_t nObjectHash, bool bVisible) const;
    void AnimateObject(std::uint32_t hash, std::uint32_t animation, bool restart) const;
    void SetTextureNode(std::uint32_t hash, std::uint32_t texture) const;
    bool SetObjectColor(std::uint32_t hash, std::uint32_t color) const;
    bool GetObjectTransform(std::uint32_t hash, float& x, float& y, float& scaleX, float& scaleY) const;
    bool SetObjectTransform(std::uint32_t hash, float x, float y, float scaleX, float scaleY) const;
    bool FitTextWidth(std::uint32_t hash, float maximumWidth, float baseScale) const;

    const char* GetName() const;

private:
    void* GetManager() const;
    native::FEObject* ResolveObject(std::uint32_t hash) const;

    const char* m_szPackageName = nullptr;
};
} // namespace cpa::nfs
