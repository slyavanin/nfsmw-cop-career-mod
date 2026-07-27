#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace cpa {

// Owns the native AITarget used by AICopManager's one-frame pursuit request.
// PlayerCar's personal target is managed by the stock player AI and may be
// rewritten between HUD and manager updates, so it must not back this request.
class PolicePursuitRequestTarget {
public:
    static constexpr std::size_t NativeSize = 0x40u;

    bool BindOwner(void* playerSimable);
    void Reset();

    void* Get();
    const void* Get() const;
    void* Owner() const;
    bool IsBoundTo(void* playerSimable) const;

private:
    alignas(void*) std::array<std::uint8_t, NativeSize> storage_{};
    void* owner_ = nullptr;
    bool constructed_ = false;
};

}  // namespace cpa
