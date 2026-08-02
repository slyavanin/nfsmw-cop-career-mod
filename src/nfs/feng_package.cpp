#include "nfs/feng_package.hpp"

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{

CFEngPackage::CFEngPackage(
    const char* szPackageName)
    : m_szPackageName(szPackageName)
{
}

void* CFEngPackage::GetManager() const
{
    auto** ppManager =
        reinterpret_cast<void**>(
            GameMemory::Rebase(
                game::address::global::
                    FEngManager));
    if (!GameMemory::IsReadable(
            ppManager,
            sizeof(*ppManager)))
    {
        return nullptr;
    }

    void* pManager = *ppManager;
    // The public package wrappers immediately dereference the manager's
    // internal UI-root pointer. Validate both levels before entering native
    // code so transitional frontend frames fail closed.
    if (!GameMemory::IsReadable(
            pManager,
            sizeof(void*)))
    {
        return nullptr;
    }
    void* pUiRoot =
        *reinterpret_cast<void**>(pManager);
    return GameMemory::IsReadable(
               pUiRoot,
               sizeof(void*))
        ? pManager
        : nullptr;
}

bool CFEngPackage::IsLoaded() const
{
    void* pManager = GetManager();
    if (!pManager ||
        !m_szPackageName ||
        !*m_szPackageName)
    {
        return false;
    }

    using TIsPackageLoaded =
        bool(CPA_THISCALL*)(
            void*, const char*);
    const auto isPackageLoaded =
        reinterpret_cast<TIsPackageLoaded>(
            GameMemory::Rebase(
                game::address::function::
                    FEngIsPackageLoaded));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(
                isPackageLoaded)))
    {
        return false;
    }
    return isPackageLoaded(
        pManager,
        m_szPackageName);
}

CFEText CFEngPackage::ResolveTextNode(
    std::uint32_t nObjectHash) const
{
    if (!GetManager() ||
        !m_szPackageName ||
        !*m_szPackageName)
    {
        return CFEText();
    }

    using TFindText =
        void*(CPA_CDECL*)(
            const char*,
            std::uint32_t);
    const auto findText =
        reinterpret_cast<TFindText>(
            GameMemory::Rebase(
                game::address::function::
                    FEngFindTextObject));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(
                findText)))
    {
        return CFEText();
    }
    return CFEText(
        findText(
            m_szPackageName,
            nObjectHash));
}

bool CFEngPackage::SetTextNode(
    std::uint32_t nObjectHash,
    const char* szText) const
{
    if (!GetManager() ||
        !m_szPackageName ||
        !*m_szPackageName ||
        !szText)
    {
        return false;
    }

    // Resolve and update in one native FEng operation.  This is safer than
    // retaining an FEText pointer across NIS/package generation changes and
    // is the same named-node path used by stock HUD controllers.
    using TSetNamedText =
        int(CPA_CDECL*)(
            const char*,
            std::uint32_t,
            const char*, ...);
    const auto setNamedText =
        reinterpret_cast<TSetNamedText>(
            GameMemory::Rebase(
                game::address::function::
                    FEngSetNamedFormattedText));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(
                setNamedText)))
    {
        return false;
    }
    return setNamedText(
               m_szPackageName,
               nObjectHash,
               "%s",
               szText) == 0;
}

bool CFEngPackage::SetLiteralTextNode(
    std::uint32_t nObjectHash,
    const char* szText) const
{
    if (!GetManager() ||
        !m_szPackageName ||
        !*m_szPackageName ||
        !szText)
    {
        return false;
    }

    // A non-zero language hash lets the FNG localization pass overwrite a
    // value previously written with SetNamedFormattedText. Clear the binding
    // first for branch-local literal text such as the Police Motor Pool rows.
    using TSetLanguageHash =
        void(CPA_CDECL*)(
            const char*, std::uint32_t,
            std::uint32_t);
    const auto setLanguageHash =
        reinterpret_cast<TSetLanguageHash>(
            GameMemory::Rebase(
                game::address::function::
                    FEngSetLanguageHash));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(
                setLanguageHash)))
    {
        return false;
    }
    setLanguageHash(
        m_szPackageName,
        nObjectHash,
        0u);
    return SetTextNode(nObjectHash, szText);
}

bool CFEngPackage::SetObjectVisible(
    std::uint32_t nObjectHash,
    bool bVisible) const
{
    if (!GetManager() ||
        !m_szPackageName ||
        !*m_szPackageName)
    {
        return false;
    }

    using TFindObject =
        void*(CPA_CDECL*)(
            const char*, std::uint32_t);
    using TSetVisible =
        void(CPA_CDECL*)(void*);
    const auto findObject =
        reinterpret_cast<TFindObject>(
            GameMemory::Rebase(
                game::address::function::
                    FEngFindObject));
    const auto setVisible =
        reinterpret_cast<TSetVisible>(
            GameMemory::Rebase(
                bVisible
                    ? game::address::function::FEngShowObject
                    : game::address::function::FEngHideObject));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(findObject)) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(setVisible)))
    {
        return false;
    }

    void* const pObject = findObject(
        m_szPackageName,
        nObjectHash);
    if (!GameMemory::IsReadable(
            pObject,
            sizeof(void*)))
    {
        return false;
    }
    setVisible(pObject);
    return true;
}

const char* CFEngPackage::GetName() const
{
    return m_szPackageName;
}

} // namespace cpa::nfs
