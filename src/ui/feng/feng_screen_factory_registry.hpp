#pragma once
#include <NFSMODSDK/Game.MW05/Frontend/FEngScreenMetadata.h>
#include "platform/logger.hpp"

#include <array>
#include <cstdint>

#include "platform/sdk.hpp"

namespace cpa::nfs
{
// Extends speed.exe's fixed FEng screen-factory registry without borrowing a
// shipping record. The FNG resource parser retains a pointer to one of these
// records exactly as it does for the 178 native package records.
class CFEngScreenFactoryRegistry final
{
public:
    static constexpr std::uint32_t MaximumAliases = 8u;
    using TLog = void (*)(const char* szMessage);
    using TPostConstruct = void (*)(void* pScreen);

    struct SControllerAlias
    {
        const char* szPackageName = nullptr;
        const char* szNativeControllerPackage = nullptr;
        TPostConstruct pPostConstruct = nullptr;
    };

    bool RegisterAlias(const SControllerAlias& descriptor);
    bool Install(TLog pLog);

    bool IsInstalled() const
    {
        return m_bInstalled;
    }

private:
    using TScreenFactory = mw05::FEngScreenFactory;
    using TAssociateFactory = native::FEngScreenMetadata*(NFSMOD_THISCALL*)(
        native::FEngScreenMetadata* pMetadata,
        native::FEngResourceChunk* pResourceChunk
    );
    using TInstantiateScreen = void(NFSMOD_THISCALL*)(
        native::FEngScreenMetadata* pMetadata,
        native::FrontendOwner* pFrontendOwner,
        native::FrontendScreenContext* pContext
    );

    using SFactoryRecord = mw05::FEngScreenFactoryRecord;

    struct SRegisteredAlias
    {
        SControllerAlias descriptor{};
        SFactoryRecord record{};
        TScreenFactory pNativeFactory = nullptr;
        bool bBound = false;
        bool bConstructed = false;
    };

    static native::FEngScreenMetadata* NFSMOD_FASTCALL AssociateFactory(
        native::FEngScreenMetadata* pMetadata,
        void* pEdx,
        native::FEngResourceChunk* pResourceChunk
    );
    static void NFSMOD_FASTCALL InstantiateScreen(
        native::FEngScreenMetadata* pMetadata,
        void* pEdx,
        native::FrontendOwner* pFrontendOwner,
        native::FrontendScreenContext* pContext
    );
    native::FEngScreenMetadata* OnAssociateFactory(
        native::FEngScreenMetadata* pMetadata,
        native::FEngResourceChunk* pResourceChunk
    );
    void OnInstantiateScreen(
        native::FEngScreenMetadata* pMetadata,
        native::FrontendOwner* pFrontendOwner,
        native::FrontendScreenContext* pContext
    );
    bool ResolveNativeFactories();
    void NFSLog(const char* szMessage) const;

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
