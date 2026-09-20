#include "nfs/feng_package.hpp"

#include <cmath>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{
CFEngPackage::CFEngPackage(const char* szPackageName) :
    m_szPackageName(szPackageName)
{
}

void* CFEngPackage::Load(void* manager, std::uint32_t category) const
{
    if (!manager || !m_szPackageName)
    {
        return nullptr;
    }
    using LoadPackage = void*(CPA_THISCALL*)(void*, const char*, std::uint32_t);
    const auto load = GameMemory::RebasedFunction<LoadPackage>(game::address::function::FEngLoadPackage);
    return load ? load(manager, m_szPackageName, category) : nullptr;
}

void* CFEngPackage::Load(std::uint32_t category) const
{
    return Load(GetManager(), category);
}

bool CFEngPackage::IsLoaded() const
{
    void* pManager = GetManager();
    if (!pManager || !m_szPackageName || !*m_szPackageName)
    {
        return false;
    }

    using TIsPackageLoaded = bool(CPA_THISCALL*)(void*, const char*);
    const auto isPackageLoaded = reinterpret_cast<TIsPackageLoaded>(GameMemory::Rebase(
        game::address::function::FEngIsPackageLoaded
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(isPackageLoaded)))
    {
        return false;
    }
    return isPackageLoaded(pManager, m_szPackageName);
}

bool CFEngPackage::MatchesNativePackage(const void* package) const
{
    if (!m_szPackageName || !GameMemory::IsReadable(package, game::layout::FEPackageName + sizeof(void*)))
    {
        return false;
    }
    const auto* name = game::Field<const char*>(package, game::layout::FEPackageName);
    return GameMemory::IsReadable(name, std::strlen(m_szPackageName) + 1u) && lstrcmpiA(name, m_szPackageName) == 0;
}

CFEText CFEngPackage::ResolveTextNode(std::uint32_t nObjectHash) const
{
    if (!GetManager() || !m_szPackageName || !*m_szPackageName)
    {
        return CFEText();
    }

    using TFindText = void*(CPA_CDECL*)(const char*, std::uint32_t);
    const auto findText = reinterpret_cast<TFindText>(GameMemory::Rebase(game::address::function::FEngFindTextObject));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(findText)))
    {
        return CFEText();
    }
    return CFEText(findText(m_szPackageName, nObjectHash));
}

bool CFEngPackage::SetTextNode(std::uint32_t nObjectHash, const char* szText) const
{
    if (!GetManager() || !m_szPackageName || !*m_szPackageName || !szText)
    {
        return false;
    }

    // Resolve and update in one native FEng operation.  This is safer than
    // retaining an FEText pointer across NIS/package generation changes and
    // is the same named-node path used by stock HUD controllers.
    using TSetNamedText = int(CPA_CDECL*)(const char*, std::uint32_t, const char*, ...);
    const auto setNamedText = reinterpret_cast<TSetNamedText>(GameMemory::Rebase(
        game::address::function::FEngSetNamedFormattedText
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setNamedText)))
    {
        return false;
    }
    return setNamedText(m_szPackageName, nObjectHash, "%s", szText) == 0;
}

bool CFEngPackage::SetLiteralTextNode(std::uint32_t nObjectHash, const char* szText) const
{
    if (!GetManager() || !m_szPackageName || !*m_szPackageName || !szText)
    {
        return false;
    }

    // A non-zero language hash lets the FNG localization pass overwrite a
    // value previously written with SetNamedFormattedText. Clear the binding
    // first for branch-local literal text such as the Police Motor Pool rows.
    using TSetLanguageHash = void(CPA_CDECL*)(const char*, std::uint32_t, std::uint32_t);
    const auto setLanguageHash = reinterpret_cast<TSetLanguageHash>(GameMemory::Rebase(
        game::address::function::FEngSetLanguageHash
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setLanguageHash)))
    {
        return false;
    }
    setLanguageHash(m_szPackageName, nObjectHash, 0u);
    return SetTextNode(nObjectHash, szText);
}

bool CFEngPackage::SetObjectVisible(std::uint32_t nObjectHash, bool bVisible) const
{
    if (!GetManager() || !m_szPackageName || !*m_szPackageName)
    {
        return false;
    }

    using TFindObject = void*(CPA_CDECL*)(const char*, std::uint32_t);
    using TSetVisible = void(CPA_CDECL*)(void*);
    const auto findObject = reinterpret_cast<TFindObject>(GameMemory::Rebase(game::address::function::FEngFindObject));
    const auto setVisible = reinterpret_cast<TSetVisible>(GameMemory::Rebase(
        bVisible ? game::address::function::FEngShowObject : game::address::function::FEngHideObject
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(findObject)) || !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(setVisible)
        ))
    {
        return false;
    }

    void* const pObject = findObject(m_szPackageName, nObjectHash);
    if (!GameMemory::IsReadable(pObject, sizeof(void*)))
    {
        return false;
    }
    setVisible(pObject);
    return true;
}

bool CFEngPackage::SetObjectColor(std::uint32_t hash, std::uint32_t color) const
{
    void* object = ResolveObject(hash);
    using SetColor = void(CPA_CDECL*)(void*, std::uint32_t);
    const auto setColor = reinterpret_cast<SetColor>(GameMemory::Rebase(game::address::function::SetUiObjectColor));
    if (!GameMemory::IsReadable(object, sizeof(void*)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setColor))) return false;
    setColor(object, color);
    return true;
}

bool CFEngPackage::GetObjectTransform(std::uint32_t hash, float& x, float& y, float& scaleX, float& scaleY) const
{
    void* object = ResolveObject(hash);
    if (!object)
    {
        return false;
    }
    void* state = game::Field<void*>(object, game::layout::FEObjectRenderState);
    if (!GameMemory::IsReadable(state, game::layout::FERenderStateScaleY + sizeof(float)))
    {
        return false;
    }
    x = game::Field<float>(state, game::layout::FERenderStateCenterX);
    y = game::Field<float>(state, game::layout::FERenderStateCenterY);
    scaleX = game::Field<float>(state, game::layout::FERenderStateScaleX);
    scaleY = game::Field<float>(state, game::layout::FERenderStateScaleY);
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(scaleX) && std::isfinite(scaleY) && scaleX > 0.0f &&
           scaleY > 0.0f;
}

bool CFEngPackage::SetObjectTransform(std::uint32_t hash, float x, float y, float scaleX, float scaleY) const
{
    void* object = ResolveObject(hash);
    if (!object || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(scaleX) || !std::isfinite(scaleY) || scaleX
        <= 0 || scaleY <= 0)
    {
        return false;
    }
    void* state = game::Field<void*>(object, game::layout::FEObjectRenderState);
    if (!GameMemory::IsReadable(state, game::layout::FERenderStateScaleY + sizeof(float)))
    {
        return false;
    }
    using Set = void(CPA_CDECL*)(void*, float, float);
    const auto size = reinterpret_cast<Set>(GameMemory::Rebase(game::address::function::FEngSetObjectSize));
    const auto center = reinterpret_cast<Set>(GameMemory::Rebase(game::address::function::FEngSetObjectCenter));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(size)) || !GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(center)
        ))
    {
        return false;
    }
    // For groups/text, +0x38/+0x3C hold scale; for images they hold dimensions.
    size(object, scaleX, scaleY);
    center(object, x, y);
    return true;
}

bool CFEngPackage::FitTextWidth(std::uint32_t hash, float maximumWidth, float baseScale) const
{
    const auto text = ResolveTextNode(hash);
    void* object = text.GetNativeObject();
    if (!object || !std::isfinite(maximumWidth) || maximumWidth <= 0 || !std::isfinite(baseScale) || baseScale <= 0)
    {
        return false;
    }
    float x, y, sx, sy;
    if (!GetObjectTransform(hash, x, y, sx, sy))
    {
        return false;
    }
    using Set = void(CPA_CDECL*)(void*, float, float);
    using Get = void(CPA_CDECL*)(void*, float*, float*);
    const auto size = reinterpret_cast<Set>(GameMemory::Rebase(game::address::function::FEngSetObjectSize));
    const auto measure = reinterpret_cast<Get>(GameMemory::Rebase(game::address::function::FEngGetObjectSize));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(size)) || !GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(measure)
        ))
    {
        return false;
    }
    size(object, baseScale, baseScale);
    float width = 0, height = 0;
    measure(object, &width, &height);
    if (!std::isfinite(width) || width <= 0)
    {
        return false;
    }
    if (width > maximumWidth)
    {
        const float scale = baseScale * maximumWidth / width;
        size(object, scale, scale);
    }
    return true;
}

const char* CFEngPackage::GetName() const
{
    return m_szPackageName;
}

void* CFEngPackage::GetManager() const
{
    auto** ppManager = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::FEngManager));
    if (!GameMemory::IsReadable(ppManager, sizeof(*ppManager)))
    {
        return nullptr;
    }

    void* pManager = *ppManager;
    // The public package wrappers immediately dereference the manager's
    // internal UI-root pointer. Validate both levels before entering native
    // code so transitional frontend frames fail closed.
    if (!GameMemory::IsReadable(pManager, sizeof(void*)))
    {
        return nullptr;
    }
    void* pUiRoot = *reinterpret_cast<void**>(pManager);
    return GameMemory::IsReadable(pUiRoot, sizeof(void*)) ? pManager : nullptr;
}

void* CFEngPackage::ResolveObject(std::uint32_t hash) const
{
    if (!GetManager() || !m_szPackageName)
    {
        return nullptr;
    }
    using Find = void*(CPA_CDECL*)(const char*, std::uint32_t);
    const auto find = reinterpret_cast<Find>(GameMemory::Rebase(game::address::function::FEngFindObject));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(find)))
    {
        return nullptr;
    }
    void* object = find(m_szPackageName, hash);
    return GameMemory::IsReadable(object, game::layout::FEObjectSize) ? object : nullptr;
}
void CFEngPackage::AnimateObject(
std::uint32_t hash, std::uint32_t animation, bool restart) const
{
    using Animate = void(CPA_CDECL*)(const char*, std::uint32_t, std::uint32_t, bool);
    GameMemory::RebasedFunction<Animate>(game::address::function::FEngAnimateObject)(
    m_szPackageName, hash, animation, restart);
}

void CFEngPackage::SetTextureNode(
std::uint32_t hash, std::uint32_t texture) const
{
    using SetTexture = void(CPA_CDECL*)(const char*, std::uint32_t, std::uint32_t);
    GameMemory::RebasedFunction<SetTexture>(game::address::function::FEngSetNamedTexture)(
    m_szPackageName, hash, texture);
}

} // namespace cpa::nfs
