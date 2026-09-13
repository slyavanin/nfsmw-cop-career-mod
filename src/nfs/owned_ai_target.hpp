#pragma once

#include "nfs/mw05/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
// Owns the native AITarget used by AICopManager's one-frame pursuit request.
// PlayerCar's personal target is managed by the stock player AI and may be
// rewritten between HUD and manager updates, so it must not back this request.
class OwnedAITarget
{
public:
    static constexpr std::size_t NativeSize = 0x40u;

    bool BindOwner(native::ISimable* playerSimable);
    void Reset();

    native::AITarget* Get();
    const native::AITarget* Get() const;
    native::ISimable* Owner() const;
    bool IsBoundTo(native::ISimable* playerSimable) const;

private:
    alignas(void*) std::array<std::uint8_t, NativeSize> storage_{};
    native::ISimable* owner_ = nullptr;
    bool constructed_ = false;
};
} // namespace cpa::nfs
