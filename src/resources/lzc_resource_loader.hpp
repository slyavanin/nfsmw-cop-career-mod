#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "core/calling_conventions.hpp"

namespace cpa
{
// Declarative adapter over speed.exe's ResourceFile scheduler. Phase-bound
// archives are submitted only while their native parent archive is being
// created, so they inherit a live scheduler phase and memory class.
class CLzcResourceLoader final
{
public:
    using LogFn = void (*)(const char*);
    using ResourcePrepareFn = bool (*)();
    using ResourceReadyFn = void (*)();

    bool Install(
        LogFn log,
        ResourceReadyFn policeCareerIconReady = nullptr,
        ResourcePrepareFn policeFrontendPrepare = nullptr,
        ResourceReadyFn policeFrontendReady = nullptr
    );

    // Explicit requests are supported only by descriptors that declare a
    // safe live phase. Phase-bound frontend archives intentionally have no
    // explicit late-load entrypoint.
    bool IsInstalled() const
    {
        return m_installed;
    }

    bool EnsurePoliceHudQueued();
    bool EnsurePoliceCareerIconQueued();
    bool IsPoliceHudReady() const;
    bool IsPoliceCareerIconReady() const;
    bool IsPoliceFrontendReady() const;

private:
    using CreateResourceFileFn = void*(CPA_CDECL*)(
        const char*,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t
    );
    using NativeResourceReadyFn = void(CPA_CDECL*)(void*);
    using StartResourceFileFn = void(CPA_THISCALL*)(void*, NativeResourceReadyFn, void*);

    enum class EState : long
    {
        Idle = 0,
        Queueing = 1,
        Queued = 2,
        Ready = 3,
        Failed = 4, };

    enum class EFormat : std::uint8_t
    {
        Jdlz, TexturePack,
    };

    enum class EResource : std::size_t
    {
        PoliceHud = 0,
        PoliceCareerIcon,
        PoliceFrontend,
        Count, };

    struct SDescriptor final
    {
        const char* id = nullptr;
        const char* path = nullptr;
        const char* nativeParent = nullptr;
        EFormat format = EFormat::Jdlz;
        bool inheritParentContext = true;
        bool allowExplicitQueue = false;
        std::uint32_t explicitPhase = 0;
        std::uint32_t explicitMemoryClass = 0;
        ResourcePrepareFn prepare = nullptr;
        ResourceReadyFn ready = nullptr;
    };

    struct SRuntime final
    {
        CLzcResourceLoader* owner = nullptr;
        std::size_t index = 0;
        void* resource = nullptr;
        volatile long state = static_cast<long>(EState::Idle);
        bool missingLogged = false;
    };

    static void* CPA_CDECL HookCreateResourceFile(
        const char* path,
        std::uint32_t phase,
        std::uint32_t memoryClass,
        std::uint32_t fileOffset,
        std::uint32_t sizeOverride
    );
    static void CPA_CDECL OnResourceReady(void* context);

    void ConfigureResources(
        ResourceReadyFn policeCareerIconReady,
        ResourcePrepareFn policeFrontendPrepare,
        ResourceReadyFn policeFrontendReady
    );
    void QueueFollowers(const char* nativePath, std::uint32_t phase, std::uint32_t memoryClass);
    bool QueueResource(
        std::size_t index,
        std::uint32_t inheritedPhase,
        std::uint32_t inheritedMemoryClass,
        bool explicitRequest
    );
    bool IsReady(EResource resource) const;
    bool ValidateResource(const SDescriptor& descriptor) const;
    bool ValidateArchive(const char* path) const;
    bool ValidateTexturePack(const char* path) const;
    void* CreateOriginal(
        const char* path,
        std::uint32_t phase,
        std::uint32_t memoryClass,
        std::uint32_t fileOffset,
        std::uint32_t sizeOverride
    ) const;
    void Log(const char* message) const;

    static CLzcResourceLoader* s_instance;
    static constexpr std::size_t kResourceCount = static_cast<std::size_t>(EResource::Count);

    LogFn m_log = nullptr;
    CreateResourceFileFn m_createOriginal = nullptr;
    StartResourceFileFn m_startResourceFile = nullptr;
    void* m_trampoline = nullptr;
    std::array<SDescriptor, kResourceCount> m_descriptors{};
    std::array<SRuntime, kResourceCount> m_runtime{};
    bool m_installed = false;
};
} // namespace cpa
