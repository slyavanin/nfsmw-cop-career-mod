#include <NFSMWSDK/Game.MW05/AudioObjects.h>

#include <cstring>
#include <NFSMWSDK/Core/CallingConventions.h>
#include <NFSMWSDK/Core/GameMemory.h>
#include <NFSMWSDK/Game.MW05/MW05.h>
#include <NFSMWSDK/Game.MW05/ExecutableProfile.h>

namespace NFSMWSDK::MW05
{
namespace
{
using CreateCarSfxSirenFn = void*(NFSMW_CDECL*)(int);
using AssignDefaultCarSfxMixersFn = void(NFSMW_THISCALL*)(void*);

std::uint32_t BuildCarSfxComponentKey(int ownerType, int channel, int componentBit)
{
    std::uint32_t key = (static_cast<std::uint32_t>(ownerType) << MW05::car_sfx_key::ChannelBits) | static_cast<
                            std::uint32_t>(channel);
    key = (key << MW05::car_sfx_key::ComponentBits) | static_cast<std::uint32_t>(componentBit);
    return key << MW05::car_sfx_key::ReservedBits;
}
} // namespace

bool CARSFX_Siren::IsInstance(const CARSFX_Component* component)
{
    return GameMemory::IsReadable(component) && *reinterpret_cast<void* const*>(component) == reinterpret_cast<void
               *>(GameMemory::Rebase(MW05::address::vtable::CARSFX_Siren));
}

bool CARSFX_Siren::Initialize()
{
    using InitializeFn = void(NFSMW_THISCALL*)(void*);
    const auto initialize = GameMemory::GetVirtualFunction<InitializeFn>(this, MW05::slot::CarSfxInitialize);
    if (!initialize)
    {
        return false;
    }
    initialize(this);
    return true;
}

bool CARSFX_Siren::UpdateSound()
{
    using UpdateSoundFn = void(NFSMW_THISCALL*)(void*);
    const auto update = GameMemory::GetVirtualFunction<UpdateSoundFn>(this, MW05::slot::CarSfxUpdateSound);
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
    if (!GameMemory::IsReadable(this, MinimumReadableSize))
    {
        return SirenPreparationStatus::InvalidState;
    }
    auto* cursor = this->GetActiveComponents();
    MW05::CARSFX_Component* tail = nullptr;
    constexpr std::size_t maximumComponents = 64;
    for (std::size_t i = 0; cursor && i < maximumComponents; ++i)
    {
        if (!GameMemory::IsReadable(cursor, MW05::layout::IntrusiveListLinkSize))
        {
            return SirenPreparationStatus::InvalidState;
        }
        if (CARSFX_Siren::IsInstance(cursor))
        {
            siren = static_cast<CARSFX_Siren*>(cursor);
            return SirenPreparationStatus::Existing;
        }
        tail = cursor;
        cursor = static_cast<MW05::CARSFX_Component*>(cursor->GetNext());
    }
    if (cursor)
    {
        return SirenPreparationStatus::InvalidState;
    }

    auto* context = this->GetContext();
    if (!GameMemory::IsReadable(context, MW05::CARSFX_Context::MinimumReadableSize))
    {
        return SirenPreparationStatus::InvalidState;
    }
    auto* assignDefaultMixersTarget = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        MW05::address::function::AssignDefaultCarSfxMixers
    ));
    if (!GameMemory::IsReadable(
            assignDefaultMixersTarget,
            sizeof(MW05::profile::kExpectedAssignDefaultCarSfxMixersPrologue)
        ) || std::memcmp(
            assignDefaultMixersTarget,
            MW05::profile::kExpectedAssignDefaultCarSfxMixersPrologue,
            sizeof(MW05::profile::kExpectedAssignDefaultCarSfxMixersPrologue)
        ) != 0)
    {
        return SirenPreparationStatus::UnsupportedMixers;
    }
    auto* createSirenTarget = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        MW05::address::function::CreateCarSfxSiren
    ));
    if (!GameMemory::IsReadable(createSirenTarget, sizeof(MW05::profile::kExpectedCreateCarSfxSirenPrologue)) ||
        std::memcmp(
            createSirenTarget,
            MW05::profile::kExpectedCreateCarSfxSirenPrologue,
            sizeof(MW05::profile::kExpectedCreateCarSfxSirenPrologue)
        ) != 0)
    {
        return SirenPreparationStatus::UnsupportedFactory;
    }
    const auto createSiren = reinterpret_cast<CreateCarSfxSirenFn>(createSirenTarget);
    siren = static_cast<MW05::CARSFX_Siren*>(createSiren(0));
    if (!GameMemory::IsReadable(siren, MW05::CARSFX_Siren::Size) || !CARSFX_Siren::IsInstance(siren))
    {
        return SirenPreparationStatus::InvalidState;
    }

    siren->GetKey() = BuildCarSfxComponentKey(context->GetOwnerType(), this->GetChannel(), MW05::CARSFX_Siren::ComponentBit);
    using BindFn = void(NFSMW_THISCALL*)(void*, void*);
    const auto bind = GameMemory::GetVirtualFunction<BindFn>(siren, MW05::slot::CarSfxBind);
    using InitializeFn = void(NFSMW_THISCALL*)(void*);
    const auto initialize = GameMemory::GetVirtualFunction<InitializeFn>(siren, MW05::slot::CarSfxInitialize);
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
    if (!GameMemory::IsReadable(this, MinimumReadableSize))
    {
        return false;
    }
    const auto* context = GetContext();
    const auto* state = GetState();
    return (GameMemory::IsReadable(context, CARSFX_Context::MinimumReadableSize) && context->GetOwnerType() == 0) || (
               GameMemory::IsReadable(state, VehicleAudioState::MinimumReadableSize) && state->GetType() == 0);
}
} // namespace NFSMWSDK::MW05
