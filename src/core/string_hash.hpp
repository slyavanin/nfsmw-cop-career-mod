#pragma once
#include <cstdint>

namespace cpa::nfs
{
class StringHash final
{
public:
    // Native bStringHash, case-sensitive and wrapping at 32 bits.
    static constexpr std::uint32_t Calculate(const char* text)
    {
        std::uint32_t value = InitialValue;
        while (*text)
        {
            value = value * Multiplier + static_cast<unsigned char>(*text++);
        }
        return value;
    }

private:
    static constexpr std::uint32_t InitialValue = 0xFFFFFFFFu;
    static constexpr std::uint32_t Multiplier = 33u;
};
} // namespace cpa::nfs
