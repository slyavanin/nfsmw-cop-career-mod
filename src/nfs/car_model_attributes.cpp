#include "nfs/car_model_attributes.hpp"

#include <array>
#include <cstring>
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
template <std::size_t N>
bool ModelSignature(std::uintptr_t address, const std::uint8_t (&expected)[N])
{
    const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(address));
    return GameMemory::IsExecutableAddress(code) && GameMemory::IsReadable(code, N) &&
           !std::memcmp(code, expected, N);
}

} // namespace

bool CarModelAttributes::IsAvailable()
{
    static constexpr std::uint8_t hash[] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0};
    static constexpr std::uint8_t find[] = {0xA1, 0xBC, 0xDC, 0x90, 0x00, 0x56};
    static constexpr std::uint8_t construct[] = {0x6A, 0xFF, 0x68, 0x98, 0xCD, 0x86, 0x00};
    static constexpr std::uint8_t get[] = {0x8B, 0x49, 0x04, 0x85, 0xC9, 0x74, 0x05};
    static constexpr std::uint8_t destroy[] = {0x8B, 0x41, 0x04, 0x85, 0xC0, 0x74, 0x2A};
    static constexpr std::uint8_t initialize[] = {0x64, 0xA1, 0, 0, 0, 0, 0x6A, 0xFF, 0x68, 0x68, 0x20, 0x87, 0};
    // Verify once for this loaded executable; none of these entrypoints is patched by this mod.
    static const bool available = ModelSignature(game::address::function::BuildStringHash, hash) &&
                                  ModelSignature(game::address::function::AttribFindCollection, find) && ModelSignature(
                                      game::address::function::ConstructPVehicleAttributes,
                                      construct
                                  ) && ModelSignature(game::address::function::AttributeGet, get) && ModelSignature(
                                      game::address::function::DestroyAttributeInstance,
                                      destroy
                                  ) && ModelSignature(game::address::function::InitializeFECarRecord, initialize);
    return available;
}

std::uint32_t CarModelAttributes::HashName(const char* name)
{
    using Hash = std::uint32_t(CPA_CDECL*)(const char*);
    return GameMemory::RebasedFunction<Hash>(game::address::function::BuildStringHash)(name);
}

bool CarModelAttributes::Resolve(const char* lower, std::uint32_t& ecarKey, std::uint32_t& pvehicleKey)
{
    if (!lower || !IsAvailable())
    {
        return false;
    }
    using Hash = std::uint32_t(CPA_CDECL*)(const char*);
    using Find = void*(CPA_CDECL*)(std::uint32_t, std::uint32_t);
    using Construct = void(CPA_THISCALL*)(void*, std::uint32_t, void*, unsigned);
    using Get = const std::uint32_t*(CPA_THISCALL*)(void*, std::uint32_t, unsigned);
    using Destroy = void(CPA_THISCALL*)(void*);
    const auto hash = reinterpret_cast<Hash>(GameMemory::Rebase(
        game::address::function::BuildStringHash
    ));
    const auto find = reinterpret_cast<Find>(GameMemory::Rebase(
        game::address::function::AttribFindCollection
    ));
    const auto construct = reinterpret_cast<Construct>(GameMemory::Rebase(
        game::address::function::ConstructPVehicleAttributes
    ));
    const auto get = reinterpret_cast<Get>(GameMemory::Rebase(game::address::function::AttributeGet));
    const auto destroy = reinterpret_cast<Destroy>(GameMemory::Rebase(
        game::address::function::DestroyAttributeInstance
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(hash)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(find)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(construct)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(get)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(destroy)))
    {
        return false;
    }
    pvehicleKey = hash(lower);
    constexpr std::uint32_t pvehicleClass = 0x4A97EC8Fu;
    if (!find(pvehicleClass, pvehicleKey))
    {
        return false;
    }
    // Same pvehicle -> ecar RefSpec lookup as FEPlayerCarDB's stock catalog.
    // Attrib::Instance is 0x14 bytes, owns references, and must be destroyed.
    alignas(4) std::array<std::uint8_t, 0x14> instance{};
    construct(instance.data(), pvehicleKey, nullptr, 0);
    bool valid = false;
    if (game::Field<void*>(instance.data(), 4))
    {
        const auto* reference = get(instance.data(), 0x85885722u, 0);
        if (GameMemory::IsReadable(reference, 12) && reference[0] && reference[1] && find(
                reference[0],
                reference[1]
            ))
        {
            ecarKey = reference[1];
            valid = true;
        }
    }
    destroy(instance.data());
    return valid;
}
} // namespace cpa::nfs
