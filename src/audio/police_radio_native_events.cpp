#include "audio/police_radio_controller.hpp"
#include "audio/sound_system.hpp"
#include "game/game.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "core/calling_conventions.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/vehicle.hpp"
#include <cstdio>

namespace cpa
{
namespace
{
using nfs::PoliceSpeechEvent;
// SoundAI collision dispatch (71B990, thiscall, ret 4). Keep the native
// collision processing intact; only qualify the player's impact speech.
using CollisionFn = void(CPA_THISCALL*)(void*, const void*);
CollisionFn processCollision = nullptr;
void* collisionTrampoline = nullptr;

struct CollisionParticipants
{
    std::uint32_t first = 0, second = 0;
};

CollisionParticipants collisionParticipants{};
native::ISimable* airborneSimable = nullptr;

using AirborneSourceFn = void(CPA_CDECL*)(native::ISimable*);
AirborneSourceFn processAirborneSource = nullptr;
void* airborneSourceTrampoline = nullptr;

void CPA_FASTCALL ProcessCollision(void* sound, void*, const void* event)
{
    const auto previous = collisionParticipants;
    collisionParticipants = {};
    // 71B9E6 / 71BA2A resolve these HSIMABLE values through the native
    // instance table. They describe this collision, not the radio's pursuit.
    if (GameMemory::IsReadable(event, 0x50))
    {
        collisionParticipants.first = game::Field<const std::uint32_t>(event, 0x3C);
        collisionParticipants.second = game::Field<const std::uint32_t>(event, 0x4C);
    }
    processCollision(sound, event);
    collisionParticipants = previous;
}

bool AllowImpactReport(void* actor)
{
    if (!g_pGame || !g_pGame->pPursuit->PoliceRuntimeHooksActive() || actor != g_pGame->pSound->PlayerVoice().
        VoiceActor())
    {
        return true;
    }
    auto& sound = *g_pGame->pSound;
    const nfs::IPursuitView pursuit(sound.Radio().Pursuit());
    if (!sound.Radio().IsActive() || !g_pGame->pWorld->IsAvailable() || !pursuit.IsValid() || pursuit.IsPerpBusted() ||
        pursuit.IsInCooldown())
    {
        return false;
    }
    const auto target = nfs::ISimableView(pursuit.GetTargetSimable());
    const auto handle = target.GetHandle();
    if (!handle)
    {
        return false;
    }
    const auto other = collisionParticipants.first == handle
                           ? collisionParticipants.second
                           : collisionParticipants.second == handle
                           ? collisionParticipants.first
                           : 0u;
    if (!other || other == handle)
    {
        return false;
    }
    // A sign, wall or scenery object cannot establish a head-on/car impact.
    const auto vehicles = g_pGame->pWorld->GetVehicles();
    for (int i = 0; i < vehicles.GetCount(); ++i)
    {
        const auto vehicle = vehicles.GetVehicle(i);
        if (vehicle.IsValid() && vehicle.IsActive() && vehicle.GetSimable().GetHandle() == other)
        {
            return true;
        }
    }
    return false;
}

bool IsSelectedOffender(native::ISimable* simable)
{
    if (!g_pGame || !g_pGame->pSound || !simable)
    {
        return false;
    }
    const nfs::IPursuitView pursuit(g_pGame->pSound->Radio().Pursuit());
    return pursuit.IsValid() && pursuit.GetTargetSimable() == simable;
}

bool AllowAirborneReport(void* actor)
{
    if (!g_pGame || !g_pGame->pPursuit->PoliceRuntimeHooksActive() || actor != g_pGame->pSound->PlayerVoice().
        VoiceActor())
    {
        return true;
    }
    return IsSelectedOffender(airborneSimable);
}

void CPA_CDECL ProcessAirborneSource(native::ISimable* simable)
{
    auto* previous = airborneSimable;
    airborneSimable = simable;
    processAirborneSource(simable);
    airborneSimable = previous;
}

void InstallAirborneObservationHook()
{
    // 479F80 receives the Simable whose landing/air-time metrics are being
    // evaluated. The eventual 70A6E0 call is synchronous, so the source never
    // escapes this stack frame.
    constexpr std::uint8_t signature[] = {
        0x55,
        0x8B,
        0xEC,
        0x83,
        0xE4,
        0xF0,
        0x81,
        0xEC,
        0x84,
        0x00,
        0x00,
        0x00
    };
    auto* entry = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(0x479F80u));
    if (!GameMemory::MatchesBytes(entry, signature, sizeof(signature)) || !CodePatcher::InstallDetour(
            entry,
            6,
            &ProcessAirborneSource,
            processAirborneSource,
            airborneSourceTrampoline
        ))
    {
        Logger::Write("police radio airborne observer unavailable; player airborne reports suppressed", true);
        return;
    }
    Logger::Write("police radio airborne observer: reports require selected offender physics", true);
}

void InstallCollisionObservationHook()
{
    // One complete instruction, no relative operands: mov eax,fs:[0].
    constexpr std::uint8_t signature[] = {
        0x64,
        0xA1,
        0x00,
        0x00,
        0x00,
        0x00,
        0x6A,
        0xFF,
        0x68,
        0xB8,
        0x02,
        0x88,
        0x00,
        0x50
    };
    auto* entry = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(0x71B990u));
    if (!GameMemory::MatchesBytes(entry, signature, sizeof(signature)) || !CodePatcher::InstallDetour(
            entry,
            6,
            &ProcessCollision,
            processCollision,
            collisionTrampoline
        ))
    {
        Logger::Write("police radio collision observer unavailable; unverified player impact reports suppressed", true);
        return;
    }
    Logger::Write(
        "police radio collision observer: impact reports require selected offender and another vehicle",
        true
    );
}

// Observe after the unmodified native call. Other actors retain their voice
// and every native condition/argument; only failed PlayerCar reports are retried.
template <PoliceSpeechEvent Event>
void CPA_FASTCALL Report0(void* actor, void*)
{
    const auto& spec = nfs::GetPoliceSpeechSpec(Event);
    GameMemory::RebasedFunction<void(CPA_THISCALL*)(void*)>(spec.method)(actor);
    if (g_pGame && g_pGame->pSound)
    {
        g_pGame->pSound->Radio().ObserveNativeReport(Event, actor, 0, 0);
    }
}

template <PoliceSpeechEvent Event>
void CPA_FASTCALL Report1(void* actor, void*, std::uint32_t argument)
{
    if constexpr (Event == PoliceSpeechEvent::CollisionCivilian || Event == PoliceSpeechEvent::ImpactHeadOn || Event ==
                  PoliceSpeechEvent::ImpactRear || Event == PoliceSpeechEvent::ImpactSide || Event ==
                  PoliceSpeechEvent::ImpactTbone)
    {
        // Filter before the original can enqueue speech, and before retry capture.
        if (!AllowImpactReport(actor))
        {
            return;
        }
    }
    if constexpr (Event == PoliceSpeechEvent::Airborne)
    {
        if (!AllowAirborneReport(actor))
        {
            return;
        }
    }
    const auto& spec = nfs::GetPoliceSpeechSpec(Event);
    GameMemory::RebasedFunction<void(CPA_THISCALL*)(void*, std::uint32_t)>(spec.method)(actor, argument);
    if (g_pGame && g_pGame->pSound)
    {
        g_pGame->pSound->Radio().ObserveNativeReport(Event, actor, argument, 0);
    }
}

template <PoliceSpeechEvent Event>
void CPA_FASTCALL Report2(void* actor, void*, std::uint32_t argument, std::uint32_t second)
{
    const auto& spec = nfs::GetPoliceSpeechSpec(Event);
    GameMemory::RebasedFunction<void(CPA_THISCALL*)(void*, std::uint32_t, std::uint32_t)>(spec.method)(
        actor,
        argument,
        second
    );
    if (g_pGame && g_pGame->pSound)
    {
        g_pGame->pSound->Radio().ObserveNativeReport(Event, actor, argument, second);
    }
}

struct Observer
{
    PoliceSpeechEvent event;
    const void* callback;
};
}

void PoliceRadioController::InstallNativeReportObservers()
{
    static bool attempted = false;
    if (attempted || !g_pGame->pWorld->IsAvailable())
    {
        return;
    }
    attempted = true;
    InstallRolloverObservationHook();
    InstallCollisionObservationHook();
    InstallAirborneObservationHook();
    const Observer observers[] = {
        {PoliceSpeechEvent::InitialBackup, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::InitialBackup>)},
        {PoliceSpeechEvent::BackupRequest, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::BackupRequest>)},
        {PoliceSpeechEvent::BackupReminder, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::BackupReminder>)},
        {PoliceSpeechEvent::BackupArrived, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::BackupArrived>)},
        {PoliceSpeechEvent::BackupDenied, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::BackupDenied>)},
        {PoliceSpeechEvent::TakePosition, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::TakePosition>)},
        {
            PoliceSpeechEvent::PositionReminder,
            reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::PositionReminder>)
        },
        {
            PoliceSpeechEvent::AnticipateSuccess,
            reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::AnticipateSuccess>)
        },
        {
            PoliceSpeechEvent::AnticipateFailure,
            reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::AnticipateFailure>)
        },
        {PoliceSpeechEvent::StrategyFailed, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::StrategyFailed>)},
        {PoliceSpeechEvent::StrategyReset, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::StrategyReset>)},
        {PoliceSpeechEvent::IntentToRam, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::IntentToRam>)},
        {
            PoliceSpeechEvent::EmergencyVehicle,
            reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::EmergencyVehicle>)
        },
        {PoliceSpeechEvent::UnitDisabled, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::UnitDisabled>)},
        {PoliceSpeechEvent::Bailout, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::Bailout>)},
        {
            PoliceSpeechEvent::RoadblockRequest,
            reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::RoadblockRequest>)
        },
        {
            PoliceSpeechEvent::RoadblockReminder,
            reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::RoadblockReminder>)
        },
        {
            PoliceSpeechEvent::RoadblockDenied,
            reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::RoadblockDenied>)
        },
        {
            PoliceSpeechEvent::RoadblockApproach,
            reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::RoadblockApproach>)
        },
        {
            PoliceSpeechEvent::RoadblockEngage,
            reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::RoadblockEngage>)
        },
        {
            PoliceSpeechEvent::RoadblockAverted,
            reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::RoadblockAverted>)
        },
        {
            PoliceSpeechEvent::PursuitApproaching,
            reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::PursuitApproaching>)
        },
        {PoliceSpeechEvent::SuspectOutrun, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::SuspectOutrun>)},
        {PoliceSpeechEvent::Offroad, reinterpret_cast<const void*>(&Report2<PoliceSpeechEvent::Offroad>)},
        {PoliceSpeechEvent::Direction, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::Direction>)},
        {PoliceSpeechEvent::Spotted, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::Spotted>)},
        {PoliceSpeechEvent::PursuitUpdate, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::PursuitUpdate>)},
        {PoliceSpeechEvent::Weather, reinterpret_cast<const void*>(&Report0<PoliceSpeechEvent::Weather>)},
        {
            PoliceSpeechEvent::CollisionCivilian,
            reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::CollisionCivilian>)
        },
        {PoliceSpeechEvent::Flip, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::Flip>)},
        {PoliceSpeechEvent::Airborne, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::Airborne>)},
        {PoliceSpeechEvent::Spin, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::Spin>)},
        {PoliceSpeechEvent::ImpactRear, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::ImpactRear>)},
        {PoliceSpeechEvent::ImpactHeadOn, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::ImpactHeadOn>)},
        {PoliceSpeechEvent::ImpactSide, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::ImpactSide>)},
        {PoliceSpeechEvent::ImpactTbone, reinterpret_cast<const void*>(&Report1<PoliceSpeechEvent::ImpactTbone>)},
    };
    unsigned installed = 0;
    for (const auto& observer : observers)
    {
        const auto& spec = nfs::GetPoliceSpeechSpec(observer.event);
        const auto original = GameMemory::Rebase(spec.method);
        const auto replacement = reinterpret_cast<std::uintptr_t>(observer.callback);
        if (!GameMemory::MatchesBytes(reinterpret_cast<void*>(original), spec.signature.data(), spec.signature.size())
            || !CodePatcher::Patch(
                game::address::vtable::EaxCop + spec.slot * sizeof(void*),
                reinterpret_cast<const std::uint8_t*>(&original),
                reinterpret_cast<const std::uint8_t*>(&replacement),
                sizeof(void*),
                false
            ))
        {
            char line[160]{};
            std::snprintf(line, sizeof(line), "police radio observer unavailable: event=%s", spec.name);
            Logger::Write(line, true);
            continue;
        }
        ++installed;
    }
    char line[128]{};
    std::snprintf(
        line,
        sizeof(line),
        "police radio native observers installed: %u/%u",
        installed,
        static_cast<unsigned>(sizeof(observers) / sizeof(*observers))
    );
    Logger::Write(line, true);
}
}
