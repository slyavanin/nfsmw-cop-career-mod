#pragma once

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK
{
class CodePatcher final
{
public:
    static void WriteRelativeJump(std::uint8_t* instruction, const void* destination);

    // Caller verifies the signature and supplies whole instructions without
    // relative operands. This copies a prologue; it is not an x86 relocator.
    static std::uint8_t* CreateTrampoline(std::uint8_t* target, std::size_t stolenSize);
    static bool RedirectJump(std::uint8_t* target, const void* destination, std::size_t size);

    template <typename Function, typename Callback>
    static bool InstallDetour(
        std::uint8_t* target,
        std::size_t stolenSize,
        Callback callback,
        Function& original,
        void*& storage
    )
    {
        auto* trampoline = CreateTrampoline(target, stolenSize);
        if (!trampoline)
        {
            return false;
        }
        // Publish the original before making the callback reachable.
        storage = trampoline;
        original = reinterpret_cast<Function>(trampoline);
        if (!RedirectJump(target, reinterpret_cast<const void*>(callback), stolenSize))
        {
            original = nullptr;
            storage = nullptr;
            ReleaseTrampoline(trampoline);
            return false;
        }
        return true;
    }

    static bool Patch(
        std::uintptr_t preferredAddress,
        const std::uint8_t* expected,
        const std::uint8_t* replacement,
        std::size_t size,
        bool restoring
    );

private:
    static void ReleaseTrampoline(std::uint8_t* trampoline);
};
} // namespace NFSMWSDK
