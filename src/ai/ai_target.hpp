#pragma once

#include "platform/mw05/types.hpp"
#include "ai/ai_target_kind.hpp"
#include "core/vector3.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
// One adapter for native AITarget operations and explicit construction.
// A pointer constructor borrows a game-owned target. BindOwner constructs a
// separate target in stable storage; Reset releases only that owned object.
// Reset is explicit so DLL teardown never calls into a destroyed game world.
class CAITarget final
{
public:
    using NativeType = native::AITarget;
    static constexpr std::size_t NativeSize = 0x40u;

    CAITarget() = default;
    explicit CAITarget(NativeType* pNativeTarget);
    // Native code can retain the address of our owned storage.
    CAITarget(const CAITarget&) = delete;
    CAITarget& operator=(const CAITarget&) = delete;
    CAITarget(CAITarget&&) = delete;
    CAITarget& operator=(CAITarget&&) = delete;

    bool IsValid() const;
    NativeType* GetNativeObject() const;
    native::ISimable* GetSimable() const;
    bool IsActive() const;
    AITargetKind GetKind() const;
    bool ReadPosition(Vector3& position) const;
    void Acquire(native::ISimable* simable) const;
    void Clear() const;

    bool BindOwner(native::ISimable* playerSimable);
    void Reset();
    native::ISimable* GetOwner() const;
    bool IsBoundTo(native::ISimable* playerSimable) const;

private:
    NativeType* m_pNativeTarget = nullptr;
    alignas(void*) std::array<std::uint8_t, NativeSize> storage_{};
    native::ISimable* owner_ = nullptr;
    bool constructed_ = false;
};
} // namespace cpa::nfs
