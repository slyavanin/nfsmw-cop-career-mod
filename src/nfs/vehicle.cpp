#include "nfs/vehicle.hpp"

#include <cstddef>
#include "core/constants/numeric_constants.hpp"
#include "core/constants/text_constants.hpp"
#include "nfs/mw05/constants.hpp"
#include "nfs/detail/vehicle_access.hpp"

#include <cmath>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/language.hpp"

namespace cpa::nfs
{
namespace
{
using GetInterfaceHandleFn = void*(CPA_CDECL*)();
using FindInterfaceFn = void*(CPA_THISCALL*)(void*, void*);
} // namespace

ISimableView::ISimableView(void* pNativeSimable) :
    m_pNativeSimable(static_cast<NativeType*>(pNativeSimable))
{
}

bool ISimableView::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeSimable, game::layout::ComObjectSize);
}

ISimableView::NativeType* ISimableView::GetNativeObject() const
{
    return IsValid() ? m_pNativeSimable : nullptr;
}

IVehicleView ISimableView::GetVehicle() const
{
    return IVehicleView(detail::VehicleAccess::Find(GetNativeObject()));
}

bool ISimableView::RequestDespawn() const
{
    using KillFn = void(CPA_THISCALL*)(void*);
    const auto kill = GameMemory::VirtualFunction<KillFn>(m_pNativeSimable, game::slot::SimableKill);
    const auto address = GameMemory::Rebase(game::address::function::SimableKill);
    static constexpr std::uint8_t signature[] = {0x51, 0x56, 0x8B, 0xF1, 0x57, 0x8D, 0x46, 0xD4};
    const auto* code = reinterpret_cast<const void*>(address);
    if (reinterpret_cast<std::uintptr_t>(kill) != address || !GameMemory::IsExecutableAddress(code) || !
        GameMemory::IsReadable(code, sizeof(signature)) || std::memcmp(code, signature, sizeof(signature)) != 0 || !
        GameMemory::IsReadable(m_pNativeSimable, game::layout::SimableKilledExtent))
    {
        return false;
    }
    // Native Kill marks Simable+0x1C, queues its owner with 0x676540,
    // and unregisters its activities. Destruction is left to the world manager.
    if (!game::Field<std::uint8_t>(m_pNativeSimable, game::layout::SimableKilled))
    {
        kill(m_pNativeSimable);
    }
    return true;
}

IVehicleAIView::IVehicleAIView(void* pNativeAI) :
    m_pNativeAI(static_cast<NativeType*>(pNativeAI))
{
}

bool IVehicleAIView::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeAI);
}

IVehicleAIView::NativeType* IVehicleAIView::GetNativeObject() const
{
    return IsValid() ? m_pNativeAI : nullptr;
}

bool IVehicleAIView::IsPoliceUnit() const
{
    return detail::VehicleAccess::IsPoliceAi(GetNativeObject());
}

bool IVehicleAIView::HasGoal(
const char* name
) const
{
    // AICopCar::SetGoal (422480) stores the hash at primary+C4 = IVehicleAI+78.
    // StartRoadBlock (4234A9) and StartPatrol (423341) use BuildStringHash.
    const auto address = GameMemory::Rebase(game::address::function::BuildStringHash);
    static constexpr std::uint8_t signature[] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0};
    if (
    !IsPoliceUnit() || !GameMemory::IsReadable(m_pNativeAI, 0x7C) ||
    !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(address)) ||
    !GameMemory::IsReadable(reinterpret_cast<void*>(address), sizeof(signature)) ||
    std::memcmp(reinterpret_cast<void*>(address), signature, sizeof(signature)) != 0)
    {
        return false;
    }
    const auto hash = reinterpret_cast<std::uint32_t(CPA_CDECL*)(const char*)>(address)(name);
    return game::Field<std::uint32_t>(m_pNativeAI, 0x78) == hash;
}

bool IVehicleAIView::StartPatrol() const
{
    static constexpr std::uint8_t signature[] = {0x51, 0x56, 0x8B, 0xF1, 0x8B, 0x06, 0x6A, 0x00};
    const auto address = GameMemory::Rebase(0x00423320u);
    if (
    !IsPoliceUnit() || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(address)) ||
    !GameMemory::IsReadable(reinterpret_cast<void*>(address), sizeof(signature)) ||
    std::memcmp(reinterpret_cast<void*>(address), signature, sizeof(signature)) != 0)
    {
        return false;
    }
    // IPursuitAI::StartPatrol clears pursuit state/target and replaces the
    // active driving goal. Clearing AITarget alone leaves pursuit actions alive.
    auto* pursuitAi = reinterpret_cast<std::uint8_t*>(m_pNativeAI) + game::layout::AiCopPursuitInterfaceDelta;
    if (!GameMemory::IsReadable(pursuitAi, sizeof(void*)))
    {
        return false;
    }
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(address)(pursuitAi);
    return true;
}

IPursuitView IVehicleAIView::GetPursuit() const
{
    return IPursuitView(detail::VehicleAccess::AiPursuit(GetNativeObject()));
}

AITargetView IVehicleAIView::GetTarget() const
{
    return AITargetView(detail::VehicleAccess::AiPersonalTarget(GetNativeObject()));
}

IVehicleView IVehicleAIView::GetVehicle() const
{
    return IVehicleView(detail::VehicleAccess::AiVehicle(GetNativeObject()));
}

IVehicleView::IVehicleView(void* pNativeVehicle) :
    m_pNativeVehicle(static_cast<NativeType*>(pNativeVehicle))
{
}

IVehicleView IVehicleView::Find(const ISimableView& simable)
{
    return simable.GetVehicle();
}

bool IVehicleView::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeVehicle);
}

IVehicleView::NativeType* IVehicleView::GetNativeObject() const
{
    return IsValid() ? m_pNativeVehicle : nullptr;
}

ISimableView IVehicleView::GetSimable() const
{
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(m_pNativeVehicle, 1);
    return ISimableView(function ? function(m_pNativeVehicle) : nullptr);
}

const Vector3* IVehicleView::GetPosition() const
{
    return detail::VehicleAccess::Position(GetNativeObject());
}

float IVehicleView::GetAbsoluteSpeed() const
{
    return detail::VehicleAccess::AbsoluteSpeed(GetNativeObject());
}

bool IVehicleView::ComputeHeading(Vector3& heading) const
{
    return detail::VehicleAccess::Heading(GetNativeObject(), &heading);
}

const char* IVehicleView::GetVehicleName() const
{
    return detail::VehicleAccess::Name(GetNativeObject());
}

bool IVehicleView::IsPoliceVehicle() const
{
    return detail::VehicleAccess::IsPoliceName(GetVehicleName());
}

bool IVehicleView::IsDestroyed() const
{
    return detail::VehicleAccess::IsDestroyed(GetNativeObject());
}

bool IVehicleView::IsActive() const
{
    return detail::VehicleAccess::IsActive(GetNativeObject());
}

IVehicleAIView IVehicleView::GetAIVehiclePtr() const
{
    return IVehicleAIView(detail::VehicleAccess::Ai(GetNativeObject()));
}

void* IVehicleView::FindInterface(std::uintptr_t nHandleFunction) const
{
    return detail::VehicleAccess::FindInterface(GetNativeObject(), nHandleFunction);
}

bool IVehicleView::SetGlare(std::uint32_t nLight, bool bEnabled) const
{
    return detail::VehicleAccess::SetGlare(GetNativeObject(), nLight, bEnabled);
}

bool IVehicleView::SetPoliceLightChannels(std::uint32_t nChannels, bool bEnabled) const
{
    return detail::VehicleAccess::SetPoliceLightChannels(GetNativeObject(), nChannels, bEnabled);
}

void IVehicleView::SetPoliceLights(bool bEnabled) const
{
    detail::VehicleAccess::SetPoliceLights(GetNativeObject(), bEnabled);
}

bool IVehicleView::ForceStopOn() const
{
    return detail::VehicleAccess::ForceStopOn(GetNativeObject());
}

bool IVehicleView::ForceStopOn(std::uint32_t nStopType) const
{
    return detail::VehicleAccess::ForceStopOn(GetNativeObject(), nStopType);
}

bool IVehicleView::CommitRacerBust() const
{
    return detail::VehicleAccess::CommitRacerBust(GetNativeObject());
}

void* detail::VehicleAccess::Find(void* simable)
{
    if (!GameMemory::IsReadable(simable, game::layout::ComObjectSize))
    {
        return nullptr;
    }
    void* comObject = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(simable) + sizeof(void*));
    if (!GameMemory::IsReadable(comObject))
    {
        return nullptr;
    }
    const auto getHandle = reinterpret_cast<GetInterfaceHandleFn>(GameMemory::Rebase(
        game::address::function::GetVehicleInterfaceHandle
    ));
    const auto findInterface = reinterpret_cast<FindInterfaceFn>(GameMemory::Rebase(
        game::address::function::FindInterface
    ));
    return findInterface(comObject, getHandle());
}

void* detail::VehicleAccess::FindInterface(void* vehicle, std::uintptr_t handleFunction)
{
    if (!GameMemory::IsReadable(vehicle))
    {
        return nullptr;
    }
    using GetSimableFn = void*(CPA_THISCALL*)(void*);
    const auto getSimable = GameMemory::VirtualFunction<GetSimableFn>(vehicle, game::slot::VehicleGetSimable);
    void* simable = getSimable ? getSimable(vehicle) : nullptr;
    if (!GameMemory::IsReadable(simable, game::layout::ComObjectSize))
    {
        return nullptr;
    }
    void* comObject = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(simable) + sizeof(void*));
    if (!GameMemory::IsReadable(comObject))
    {
        return nullptr;
    }
    const auto getHandle = reinterpret_cast<GetInterfaceHandleFn>(GameMemory::Rebase(handleFunction));
    const auto findInterface = reinterpret_cast<FindInterfaceFn>(GameMemory::Rebase(
        game::address::function::FindInterface
    ));
    return getHandle && findInterface ? findInterface(comObject, getHandle()) : nullptr;
}

const Vector3* detail::VehicleAccess::Position(void* vehicle)
{
    using Function = const Vector3*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, game::slot::VehiclePosition);
    return function ? function(vehicle) : nullptr;
}

float detail::VehicleAccess::AbsoluteSpeed(void* vehicle)
{
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, game::slot::VehicleAbsoluteSpeed);
    return function && GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
               ? std::fabs(function(vehicle))
               : 0.0f;
}

bool detail::VehicleAccess::Heading(void* vehicle, Vector3* heading)
{
    if (!heading)
    {
        return false;
    }
    using Function = void(CPA_THISCALL*)(void*, Vector3*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, game::slot::VehicleComputeHeading);
    if (!function || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)))
    {
        return false;
    }

    *heading = Vector3{};
    function(vehicle, heading);
    const float horizontalLengthSquared = heading->x * heading->x + heading->z * heading->z;
    if (horizontalLengthSquared < numeric::MinimumHeadingLengthSquared)
    {
        return false;
    }
    const float inverseLength = 1.0f / std::sqrt(horizontalLengthSquared);
    heading->x *= inverseLength;
    heading->y = 0.0f;
    heading->z *= inverseLength;
    return true;
}

bool detail::VehicleAccess::SetGlare(void* vehicle, std::uint32_t light, bool enabled)
{
    using Function = void(CPA_THISCALL*)(void*, std::uint32_t);
    const auto function = GameMemory::VirtualFunction<Function>(
        vehicle,
        enabled ? game::slot::VehicleGlareOn : game::slot::VehicleGlareOff
    );
    // Returning from the career menu can leave the previous light owner in
    // IVehicle base destruction (vtable 0x890970). Its glare slots point to
    // _purecall even though both the object and function memory are readable.
    const auto address = reinterpret_cast<std::uintptr_t>(function);
    if (!function || address == GameMemory::Rebase(game::address::function::PureCall) || !
        GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)))
    {
        return false;
    }
    function(vehicle, light);
    return true;
}

bool detail::VehicleAccess::SetPoliceLightChannels(void* vehicle, std::uint32_t channels, bool enabled)
{
    channels &= game::vehicle_light::PoliceAll;
    if (channels == 0u)
    {
        return true;
    }

    // Stock cop paths submit the combined mask in one virtual call. This is
    // significant for renderers that observe the glare transition atomically.
    return SetGlare(vehicle, channels, enabled);
}

void detail::VehicleAccess::SetPoliceLights(void* vehicle, bool enabled)
{
    SetPoliceLightChannels(vehicle, game::vehicle_light::PoliceAll, enabled);
}

const char* detail::VehicleAccess::Name(void* vehicle)
{
    using Function = const char*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, game::slot::VehicleName);
    return function ? function(vehicle) : nullptr;
}

const char* detail::VehicleAccess::DisplayName(void* vehicle)
{
    const char* name = Name(vehicle);
    if (!name || !*name)
    {
        return nullptr;
    }

    // Labels.bin uses manufacturer/model keys, not IVehicle's type name.
    // Keep the displayed text in the language resource (also used by car mods).
    static constexpr struct
    {
        const char* type;
        const char* key;
    } names[] = {
        {"DB9", "ASTONMARTIN_DB9"},
        {"A3", "AUDI_A3_20T"},
        {"A4", "AUDI_A4_32"},
        {"TT", "AUDI_TT"},
        {"BMWM3", "BMW_M3_CSL"},
        {"BMWM3GTR", "BMW_M3_GTR"},
        {"BMWM3GTRE46", "BMW_M3_GTRE46"},
        {"CTS", "CADILLAC_CTS"},
        {"CAMARO", "CHEVROLET_CAMARO"},
        {"COBALTSS", "CHEVROLET_COBALTSS"},
        {"CORVETTE", "CORVETTE_CORVETTE_CAR"},
        {"CORVETTEC6R", "CORVETTE_CORVETTEC6R"},
        {"VIPER", "DODGE_VIPER"},
        {"PUNTO", "FIAT_PUNTO"},
        {"FORDGT", "FORD_FORDGT"},
        {"MUSTANGGT", "FORD_MUSTANGGT"},
        {"GALLARDO", "LAMBORGHINI_GALLARDO"},
        {"MURCIELAGO", "LAMBORGHINI_MURCIELAGO"},
        {"IS300", "LEXUS_IS300"},
        {"ELISE", "LOTUS_ELISE"},
        {"RX7", "MAZDA_RX7"},
        {"RX8", "MAZDA_RX8"},
        {"RX8SPEEDT", "MAZDA_RX8SPEED"},
        {"SLR", "MCLAREN_SLR"},
        {"CLK500", "MERCEDES_CLK500"},
        {"SL500", "MERCEDES_SL500"},
        {"SL65", "MERCEDES_SL65"},
        {"ECLIPSEGT", "MITSUBISHI_ECLIPSEGT"},
        {"LANCEREVO8", "MITSUBISHI_LANCEREVO8"},
        {"GTO", "PONTIAC_GTO"},
        {"911GT2", "PORSCHE_911GT2"},
        {"911TURBO", "PORSCHE_911TURBO"},
        {"997S", "PORSCHE_997S"},
        {"CARRERAGT", "PORSCHE_CARRERA_GT"},
        {"CAYMANS", "PORSCHE_CAYMANS"},
        {"CLIO", "RENAULT_CLIO"},
        {"IMPREZAWRX", "SUBARU_IMPREZZAWRX"},
        {"SUPRA", "TOYOTA_SUPRA"},
        {"MONARO", "VAUXHALL_MONARO"},
        {"GTI", "VOLKSWAGEN_GTI"},
    };
    static constexpr std::size_t kKeyCapacity = 96;
    char key[kKeyCapacity]{};
    for (const auto& entry : names)
    {
        if (lstrcmpiA(name, entry.type) == 0)
        {
            lstrcpyA(key, "CARNAME_");
            lstrcatA(key, entry.key);
            break;
        }
    }
    if (!key[0])
    {
        // Alternate key used by the stock frontend at 0x007A9454.
        lstrcpyA(key, "CAR_NAME_");
        lstrcpynA(key + sizeof("CAR_NAME_") - 1, name, sizeof(key) - (sizeof("CAR_NAME_") - 1));
    }
    std::uint32_t hash = game::string_hash::InitialValue;
    for (const char* p = key; *p; ++p)
    {
        unsigned char c = static_cast<unsigned char>(*p);
        if (c >= 'a' && c <= 'z')
        {
            c -= 'a' - 'A';
        }
        hash = hash * game::string_hash::Multiplier + c;
    }

    const char* localized = CGameLanguage::FindNativeText(hash);
    return localized ? localized : name;
}

bool detail::VehicleAccess::IsDestroyed(void* vehicle)
{
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, game::slot::VehicleDestroyed);
    return !function || function(vehicle);
}

bool detail::VehicleAccess::IsActive(void* vehicle)
{
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, game::slot::VehicleActive);
    return function && function(vehicle);
}

void* detail::VehicleAccess::Ai(void* vehicle)
{
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, game::slot::VehicleAi);
    // A readable PlayerCar can already be in base-interface destruction:
    // live menu-exit crash: vtable=0x00890970, slot 43=0x007C5200 (_purecall).
    // Executability alone does not make that method callable. Report no AI so
    // pursuit synchronization stops before touching the outgoing native object.
    const auto address = reinterpret_cast<std::uintptr_t>(function);
    if (!function || address == GameMemory::Rebase(game::address::function::PureCall) || !
        GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(function)))
    {
        return nullptr;
    }
    return function(vehicle);
}

void* detail::VehicleAccess::AiPursuit(void* ai)
{
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(ai, game::slot::VehiclePursuit);
    return function ? function(ai) : nullptr;
}

void* detail::VehicleAccess::AiPersonalTarget(void* ai)
{
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(ai, game::slot::LegacyGetTarget);
    return function ? function(ai) : nullptr;
}

void* detail::VehicleAccess::AiVehicle(void* ai)
{
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(ai, game::slot::AiVehicle);
    return function ? function(ai) : nullptr;
}

bool detail::VehicleAccess::IsPoliceAi(void* ai)
{
    if (!GameMemory::IsReadable(ai))
    {
        return false;
    }
    const void* table = *reinterpret_cast<void**>(ai);
    return table == reinterpret_cast<void*>(GameMemory::Rebase(game::address::vtable::AiCopCarVehicleInterface)) ||
           table == reinterpret_cast<void*>(GameMemory::Rebase(game::address::vtable::AiHelicopter));
}

bool detail::VehicleAccess::IsPoliceName(const char* szVehicleName)
{
    if (!szVehicleName)
    {
        return false;
    }
    for (; szVehicleName[0] && szVehicleName[1] && szVehicleName[2]; ++szVehicleName)
    {
        const char a = static_cast<char>(szVehicleName[0] & ~text::AsciiLowercaseBit);
        const char b = static_cast<char>(szVehicleName[1] & ~text::AsciiLowercaseBit);
        const char c = static_cast<char>(szVehicleName[2] & ~text::AsciiLowercaseBit);
        if (a == 'C' && b == 'O' && c == 'P')
        {
            return true;
        }
    }
    return false;
}

bool detail::VehicleAccess::ForceStopOn(void* vehicle)
{
    return ForceStopOn(vehicle, game::vehicle_stop::ForceStop);
}

bool detail::VehicleAccess::ForceStopOn(void* vehicle, std::uint32_t stopType)
{
    if (!GameMemory::IsReadable(vehicle))
    {
        return false;
    }

    using Function = void(CPA_THISCALL*)(void*, std::uint32_t);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, game::slot::VehicleForceStopOn);
    if (!function || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)))
    {
        return false;
    }

    // Stock AI-racer arrest reaches this slot through speed.exe:0x005E9240.
    // The caller chooses native ForceStopType flags. InputPlayer consumes
    // InstantStop; these flags alone do not immobilize an AI driving task.
    function(vehicle, stopType);
    return true;
}

bool detail::VehicleAccess::CommitRacerBust(void* vehicle)
{
    void* bustState = FindInterface(vehicle, game::address::function::GetRacerBustStateInterfaceHandle);
    if (!GameMemory::IsReadable(bustState, game::layout::RacerBustStateProgress + sizeof(float)) || *reinterpret_cast<
            void**>(bustState) != reinterpret_cast<void*>(GameMemory::Rebase(
            game::address::vtable::RacerBustStateInterface
        )))
    {
        return false;
    }

    using ReadyFn = bool(CPA_THISCALL*)(void*);
    using CommitFn = void(CPA_THISCALL*)(void*);
    const auto ready = GameMemory::VirtualFunction<ReadyFn>(bustState, game::slot::RacerBustStateReady);
    const auto commit = GameMemory::VirtualFunction<CommitFn>(bustState, game::slot::RacerBustStateCommit);
    if (!ready || !commit || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(ready)) || !
        GameMemory::IsExecutableAddress(reinterpret_cast<void*>(commit)))
    {
        return false;
    }

    // ReworkExtras calls Ready() and then Commit(). Native AIPursuit marks
    // its own offender as busted, but in police-player mode it does not feed
    // this separate racer-controller progress value. Synchronize only after
    // AIPursuit has already confirmed Busted, then use the exact native
    // commit method instead of freezing physics or player controls.
    float& progress = game::Field<float>(bustState, game::layout::RacerBustStateProgress);
    if (!std::isfinite(progress) || progress < 1.0f)
    {
        progress = 1.0f;
    }
    if (!ready(bustState))
    {
        return false;
    }
    commit(bustState);
    return true;
}

const char* IVehicleView::GetDisplayName() const
{
    return detail::VehicleAccess::DisplayName(GetNativeObject());
}

bool IVehicleView::IsPoliceName(const char* name)
{
    return detail::VehicleAccess::IsPoliceName(name);
}

bool IVehicleView::ComputeHeading(Vector3* heading) const
{
    return heading && ComputeHeading(*heading);
}
} // namespace cpa::nfs
