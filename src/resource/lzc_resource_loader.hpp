#pragma once
#include "resource/resource_file.hpp"
#include "platform/logger.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

#include "platform/calling_conventions.hpp"

namespace cpa
{
enum class ResourceLoadResult
{
    Ready, AllocationFailed
};

// Declarative adapter over speed.exe's ResourceFile scheduler. Phase-bound
// archives are submitted only while their native parent archive is being
// created, so they inherit a live scheduler phase and memory class.
class CLzcResourceLoader final
{
public:
    using LogFn = void (*)(const char*);
    using ResourcePrepareFn = bool (*)();
    using ResourceCompletionFn = void (*)(ResourceLoadResult result);

    CLzcResourceLoader() = default;
    CLzcResourceLoader(const CLzcResourceLoader&) = delete;
    CLzcResourceLoader& operator=(const CLzcResourceLoader&) = delete;
    bool Install(LogFn log);
    // Explicit requests are supported only by descriptors that declare a
    // safe live phase. Phase-bound frontend archives intentionally have no
    // explicit late-load entrypoint.
    bool IsInstalled() const
    {
        return m_installed;
    }

    using ResourceId = std::size_t;
    static constexpr ResourceId InvalidResource = static_cast<ResourceId>(-1);
    bool EnsureQueued(ResourceId resource);
    bool IsReady(ResourceId resource) const;

    enum class EFormat : std::uint8_t
    {
        Jdlz, TexturePack,
    };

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
        // Terminal native outcome only. Validation/preparation failures remain retryable.
        ResourceCompletionFn completed = nullptr;
    };

    // Descriptor strings and callbacks must outlive this loader. Registration
    // precedes installation so native callback addresses remain stable.
    ResourceId Register(const SDescriptor& descriptor);

private:
    using CreateResourceFileFn = nfs::ResourceFileView::CreateFunction;
    using NativeResourceReadyFn = nfs::ResourceFileView::Ready;
    using StartResourceFileFn = nfs::ResourceFileView::StartFunction;

    enum class EState : long
    {
        Idle = 0,
        Queueing = 1,
        Queued = 2,
        Ready = 3,
        Failed = 4, };

    struct SRuntime final
    {
        CLzcResourceLoader* owner = nullptr;
        std::size_t index = 0;
        native::ResourceFile* resource = nullptr;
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

    void QueueFollowers(const char* nativePath, std::uint32_t phase, std::uint32_t memoryClass);
    bool QueueResource(
        std::size_t index,
        std::uint32_t inheritedPhase,
        std::uint32_t inheritedMemoryClass,
        bool explicitRequest
    );
    bool PrepareResource(const SDescriptor& descriptor, SRuntime& runtime);
    bool ValidateResource(const SDescriptor& descriptor) const;
    bool ValidateArchive(const char* path) const;
    bool ValidateTexturePack(const char* path) const;
    native::ResourceFile* CreateOriginal(
        const char* path,
        std::uint32_t phase,
        std::uint32_t memoryClass,
        std::uint32_t fileOffset,
        std::uint32_t sizeOverride
    ) const;
    void NFSLog(const char* message) const;

    static CLzcResourceLoader* s_instance;
    static constexpr std::size_t MaximumResources = 32;
    std::size_t m_resourceCount = 0;

    LogFn m_log = nullptr;
    CreateResourceFileFn m_createOriginal = nullptr;
    StartResourceFileFn m_startResourceFile = nullptr;
    void* m_trampoline = nullptr;
    std::array<SDescriptor, MaximumResources> m_descriptors{};
    std::array<SRuntime, MaximumResources> m_runtime{};
    bool m_installed = false;
};
} // namespace cpa
