#pragma once

#include <array>
#include <cstdint>

#include "core/calling_conventions.hpp"

namespace cpa::nfs
{

// Extends speed.exe's fixed FEng screen-factory registry without borrowing a
// shipping record. The FNG resource parser retains a pointer to one of these
// records exactly as it does for the 178 native package records.
class CFEngScreenFactoryRegistry final
{
public:
    static constexpr std::uint32_t MaximumAliases = 8u;
    using TLog = void(*)(const char* szMessage);
    using TPostConstruct = void(*)(void* pScreen);

    struct SControllerAlias
    {
        const char* szPackageName = nullptr;
        const char* szNativeControllerPackage = nullptr;
        TPostConstruct pPostConstruct = nullptr;
    };

    bool RegisterAlias(const SControllerAlias& descriptor);
    bool Install(TLog pLog);
    bool IsInstalled() const { return m_bInstalled; }

private:
    using TScreenFactory = void*(CPA_CDECL*)(void* pConstructorData);
    using TAssociateFactory =
        void*(CPA_THISCALL*)(void* pMetadata, void* pResourceChunk);
    using TInstantiateScreen =
        void(CPA_THISCALL*)(
            void* pMetadata, void* pFrontendOwner, void* pContext);

    // This layout is the native {name, factory} pair consumed by
    // CFrontendScreen's constructor data.
    struct SFactoryRecord
    {
        const char* szPackageName = nullptr;
        TScreenFactory pFactory = nullptr;
    };

    struct SRegisteredAlias
    {
        SControllerAlias descriptor{};
        SFactoryRecord record{};
        TScreenFactory pNativeFactory = nullptr;
        bool bBound = false;
        bool bConstructed = false;
    };

    static void* CPA_FASTCALL AssociateFactory(
        void* pMetadata, void* pEdx, void* pResourceChunk);
    static void CPA_FASTCALL InstantiateScreen(
        void* pMetadata, void* pEdx,
        void* pFrontendOwner, void* pContext);
    void* OnAssociateFactory(
        void* pMetadata, void* pResourceChunk);
    void OnInstantiateScreen(
        void* pMetadata, void* pFrontendOwner, void* pContext);
    bool ResolveNativeFactories();
    const char* ResourcePackageName(void* pResourceChunk) const;
    void Log(const char* szMessage) const;

    static CFEngScreenFactoryRegistry* s_pInstance;

    TLog m_pLog = nullptr;
    TAssociateFactory m_pAssociateFactory = nullptr;
    TInstantiateScreen m_pInstantiateScreen = nullptr;
    void* m_pAssociateTrampoline = nullptr;
    void* m_pInstantiateTrampoline = nullptr;
    std::array<SRegisteredAlias, MaximumAliases> m_aliases{};
    std::uint32_t m_nAliasCount = 0u;
    bool m_bInstalled = false;
};

} // namespace cpa::nfs
