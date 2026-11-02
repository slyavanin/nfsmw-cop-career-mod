#pragma once
#include "platform/sdk.hpp"
#include <cstdint>

namespace cpa::nfs
{
// Game-owned asynchronous resource. Start does not imply completion; never
// destroy it or retain its memory after the native completion callback.
class ResourceFileView final
{
public:
    using Ready = void(NFSMOD_CDECL*)(void*);
    using CreateFunction = native::ResourceFile*(NFSMOD_CDECL*)(
        const char*,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t,
        std::uint32_t
    );
    using StartFunction = void(NFSMOD_THISCALL*)(native::ResourceFile*, Ready, void*);

    explicit ResourceFileView(native::ResourceFile* object = nullptr) :
        m_object(object)
    {
    }

    static ResourceFileView Create(
        CreateFunction original,
        const char* path,
        std::uint32_t phase,
        std::uint32_t memoryClass,
        std::uint32_t offset,
        std::uint32_t size
    )
    {
        return ResourceFileView(original ? original(path, phase, memoryClass, offset, size) : nullptr);
    }

    native::ResourceFile* GetNativeObject() const
    {
        return m_object;
    }

    // Functions are supplied by the loader only after signature validation.
    bool Start(StartFunction start, Ready ready, void* context) const
    {
        if (!m_object || !start)
        {
            return false;
        }
        start(m_object, ready, context);
        return true;
    }

private:
    native::ResourceFile* m_object;
};
} // namespace cpa::nfs
