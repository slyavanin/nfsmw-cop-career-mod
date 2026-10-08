#include "platform/mw05/audio_objects.hpp"

#include <cstring>
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/executable_profile.hpp"

namespace game
{
namespace
{
using CreateCarSfxSirenFn = void*(CPA_CDECL*)(int);
using AssignDefaultCarSfxMixersFn = void(CPA_THISCALL*)(void*);

std::uint32_t BuildCarSfxComponentKey(int ownerType, int channel, int componentBit)
{
    std::uint32_t key = (static_cast<std::uint32_t>(ownerType) << game::car_sfx_key::ChannelBits) | static_cast<
                            std::uint32_t>(channel);
    key = (key << game::car_sfx_key::ComponentBits) | static_cast<std::uint32_t>(componentBit);
    return key << game::car_sfx_key::ReservedBits;
}
} // namespace

bool CARSFX_Siren::IsInstance(const CARSFX_Component* component)
{
    return cpa::GameMemory::IsReadable(component) && *reinterpret_cast<void* const*>(component) == reinterpret_cast<void
               *>(cpa::GameMemory::Rebase(game::address::vtable::CARSFX_Siren));
}

bool CARSFX_Siren::Initialize()
{
    using InitializeFn = void(CPA_THISCALL*)(void*);
    const auto initialize = cpa::GameMemory::GetVirtualFunction<InitializeFn>(this, game::slot::CarSfxInitialize);
    if (!initialize)
    {
        return false;
    }
    initialize(this);
    return true;
}

bool CARSFX_Siren::UpdateSound()
{
    using UpdateSoundFn = void(CPA_THISCALL*)(void*);
    const auto update = cpa::GameMemory::GetVirtualFunction<UpdateSoundFn>(this, game::slot::CarSfxUpdateSound);
    if (!update)
    {
        return false;
    }
    update(this);
    return true;
}

CARSFX_Container::SirenPreparationStatus CARSFX_Container::PrepareSiren(CARSFX_Siren*& siren)
{
    siren = nullptr;
    if (!cpa::GameMemory::IsReadable(this, MinimumReadableSize))
    {
        return SirenPreparationStatus::InvalidState;
    }
    auto* cursor = this->GetActiveComponents();
    game::CARSFX_Component* tail = nullptr;
    constexpr std::size_t maximumComponents = 64;
    for (std::size_t i = 0; cursor && i < maximumComponents; ++i)
    {
        if (!cpa::GameMemory::IsReadable(cursor, game::layout::IntrusiveListLinkSize))
        {
            return SirenPreparationStatus::InvalidState;
        }
        if (CARSFX_Siren::IsInstance(cursor))
        {
            siren = static_cast<CARSFX_Siren*>(cursor);
            return SirenPreparationStatus::Existing;
        }
        tail = cursor;
        cursor = static_cast<game::CARSFX_Component*>(cursor->GetNext());
    }
    if (cursor)
    {
        return SirenPreparationStatus::InvalidState;
    }

    auto* context = this->GetContext();
    if (!cpa::GameMemory::IsReadable(context, game::CARSFX_Context::MinimumReadableSize))
    {
        return SirenPreparationStatus::InvalidState;
    }
    auto* assignDefaultMixersTarget = reinterpret_cast<std::uint8_t*>(cpa::GameMemory::Rebase(
        game::address::function::AssignDefaultCarSfxMixers
    ));
    if (!cpa::GameMemory::IsReadable(
            assignDefaultMixersTarget,
            sizeof(cpa::profile::kExpectedAssignDefaultCarSfxMixersPrologue)
        ) || std::memcmp(
            assignDefaultMixersTarget,
            cpa::profile::kExpectedAssignDefaultCarSfxMixersPrologue,
            sizeof(cpa::profile::kExpectedAssignDefaultCarSfxMixersPrologue)
        ) != 0)
    {
        return SirenPreparationStatus::UnsupportedMixers;
    }
    auto* createSirenTarget = reinterpret_cast<std::uint8_t*>(cpa::GameMemory::Rebase(
        game::address::function::CreateCarSfxSiren
    ));
    if (!cpa::GameMemory::IsReadable(createSirenTarget, sizeof(cpa::profile::kExpectedCreateCarSfxSirenPrologue)) ||
        std::memcmp(
            createSirenTarget,
            cpa::profile::kExpectedCreateCarSfxSirenPrologue,
            sizeof(cpa::profile::kExpectedCreateCarSfxSirenPrologue)
        ) != 0)
    {
        return SirenPreparationStatus::UnsupportedFactory;
    }
    const auto createSiren = reinterpret_cast<CreateCarSfxSirenFn>(createSirenTarget);
    siren = static_cast<game::CARSFX_Siren*>(createSiren(0));
    if (!cpa::GameMemory::IsReadable(siren, game::CARSFX_Siren::Size) || !CARSFX_Siren::IsInstance(siren))
    {
        return SirenPreparationStatus::InvalidState;
    }

    siren->GetKey() = BuildCarSfxComponentKey(context->GetOwnerType(), this->GetChannel(), game::CARSFX_Siren::ComponentBit);
    using BindFn = void(CPA_THISCALL*)(void*, void*);
    const auto bind = cpa::GameMemory::GetVirtualFunction<BindFn>(siren, game::slot::CarSfxBind);
    using InitializeFn = void(CPA_THISCALL*)(void*);
    const auto initialize = cpa::GameMemory::GetVirtualFunction<InitializeFn>(siren, game::slot::CarSfxInitialize);
    if (!bind || !initialize)
    {
        return SirenPreparationStatus::InvalidState;
    }
    bind(siren, this);

    siren->GetNext() = nullptr;
    if (tail)
    {
        tail->GetNext() = siren;
    }
    else
    {
        this->GetActiveComponents() = siren;
    }
    ++this->GetActiveComponentCount();

    // The normal player mask has no siren route, but the game provides a
    // safe fallback pass for components without explicit mixers. It assigns
    // the same global controls used by native CARSFX and marks them dirty so
    // pause/menu/master-volume changes continue to propagate.
    const auto assignDefaultMixers = reinterpret_cast<AssignDefaultCarSfxMixersFn>(assignDefaultMixersTarget);
    assignDefaultMixers(this);
    return SirenPreparationStatus::Created;
}

bool CARSFX_Container::IsPlayerAudio() const
{
    if (!cpa::GameMemory::IsReadable(this, MinimumReadableSize))
    {
        return false;
    }
    const auto* context = GetContext();
    const auto* state = GetState();
    return (cpa::GameMemory::IsReadable(context, CARSFX_Context::MinimumReadableSize) && context->GetOwnerType() == 0) || (
               cpa::GameMemory::IsReadable(state, VehicleAudioState::MinimumReadableSize) && state->GetType() == 0);
}
} // namespace game
