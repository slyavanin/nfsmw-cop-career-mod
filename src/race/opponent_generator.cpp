#include "race/opponent_generator.hpp"
#include "platform/mw05/opponent_generator.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"

#include <cmath>

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::OpponentGenerator;
// Installed PE32 SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.

template <typename Function>
Function ResolveNativeAddress(std::uintptr_t address)
{
    return GameMemory::GetRebasedFunction<Function>(address);
}

bool IsSupported()
{
    struct Signature
    {
        std::uintptr_t address;
        const std::uint8_t (&bytes)[16];
    };
    static constexpr Signature signatures[] = {
        {Profile::GenerateOpponents, Profile::GenerateOpponentsSignature},
        {Profile::CreateListNode, Profile::CreateListNodeSignature},
        {Profile::DestroyList, Profile::DestroyListSignature},
    };
    for (const auto& signature : signatures)
    {
        if (!GameMemory::MatchesCode(signature.address, signature.bytes))
        {
            return false;
        }
    }
    return true;
}

struct KeyNode
{
    KeyNode* next;
    KeyNode* previous;
    std::uint32_t key;
};

struct KeyList
{
    std::uint32_t allocator = 0;
    KeyNode* head = nullptr;
    std::uint32_t size = 0;
};

static_assert(sizeof(KeyList) == 12);
static_assert(sizeof(VehiclePerformance) == 12);

class NativeKeyList final
{
public:
    KeyList value;

    NativeKeyList()
    {
        value.head = ResolveNativeAddress<KeyNode*(CPA_CDECL*)()>(Profile::CreateListNode)();
    }

    ~NativeKeyList()
    {
        if (value.head)
        {
            ResolveNativeAddress<void(CPA_THISCALL*)(KeyList*)>(Profile::DestroyList)(&value);
        }
    }

    NativeKeyList(const NativeKeyList&) = delete;
    NativeKeyList& operator=(const NativeKeyList&) = delete;
};
}

bool OpponentGenerator::IsAvailable()
{
    static const bool available = IsSupported();
    return available;
}

OpponentGenerationResult OpponentGenerator::Generate(const VehiclePerformance& performance, unsigned count)
{
    OpponentGenerationResult result;
    if (!IsAvailable())
    {
        result.status = OpponentGenerationStatus::Unsupported;
        return result;
    }
    const auto valid = [](float rating)
    {
        return std::isfinite(rating) && rating >= 0.0f && rating <= 1.0f;
    };
    if (!count || !valid(performance.topSpeed) || !valid(performance.handling) || !valid(performance.acceleration))
    {
        return result;
    }
    NativeKeyList list;
    if (!list.value.head)
    {
        result.status = OpponentGenerationStatus::AllocationFailed;
        return result;
    }
    using Generate = bool(CPA_CDECL*)(KeyList*, unsigned, const VehiclePerformance*);
    if (ResolveNativeAddress<Generate>(Profile::GenerateOpponents)(&list.value, count, &performance))
    {
        auto* node = list.value.head->next;
        for (unsigned i = 0; i < count && i < list.value.size && node != list.value.head; ++i)
        {
            if (!GameMemory::IsReadable(node, sizeof(KeyNode)))
            {
                break;
            }
            if (node->key)
            {
                result.modelKeys.push_back(node->key);
            }
            node = node->next;
        }
    }
    result.status = result.modelKeys.empty()
                        ? OpponentGenerationStatus::NoCandidates
                        : OpponentGenerationStatus::Success;
    return result;
}
}
