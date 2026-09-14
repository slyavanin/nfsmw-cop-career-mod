#include "nfs/opponent_generator.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"

#include <cmath>

namespace cpa::nfs
{
namespace
{
// Installed PE32 SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
constexpr std::uintptr_t kGenerateOpponents = 0x61D8E0;
constexpr std::uintptr_t kCreateListNode = 0x60C820;
constexpr std::uintptr_t kDestroyList = 0x60C840;

template <typename Function>
Function Native(std::uintptr_t address)
{
    return GameMemory::RebasedFunction<Function>(address);
}

bool Supported()
{
    struct Signature
    {
        std::uintptr_t address;
        std::uint8_t bytes[16];
    };
    static constexpr Signature signatures[] = {
        {kGenerateOpponents, {0x6a, 0xff, 0x68, 0x58, 0x69, 0x87, 0, 0x64, 0xa1, 0, 0, 0, 0, 0x50, 0x64, 0x89}},
        {kCreateListNode, {0x6a, 0, 0x6a, 0x0c, 0xb9, 0x30, 0x5b, 0x92, 0, 0xe8, 0xa2, 0x61, 0xfc, 0xff, 0x85, 0xc0}},
        {
            kDestroyList,
            {0x56, 0x8b, 0xf1, 0xe8, 0xf8, 0xfc, 0xff, 0xff, 0x8b, 0x46, 0x04, 0x85, 0xc0, 0x74, 0x0f, 0x6a}
        },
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
        value.head = Native<KeyNode*(CPA_CDECL*)()>(kCreateListNode)();
    }

    ~NativeKeyList()
    {
        if (value.head)
        {
            Native<void(CPA_THISCALL*)(KeyList*)>(kDestroyList)(&value);
        }
    }

    NativeKeyList(const NativeKeyList&) = delete;
    NativeKeyList& operator=(const NativeKeyList&) = delete;
};
}

bool OpponentGenerator::IsAvailable()
{
    static const bool available = Supported();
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
    if (Native<Generate>(kGenerateOpponents)(&list.value, count, &performance))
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
