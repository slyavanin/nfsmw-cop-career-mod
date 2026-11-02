#include "platform/mw05/types.hpp"
#include "physics/vehicle_events.hpp"
#include "platform/mw05/police_radio_observers.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "audio/speech/police_radio_controller.hpp"
#include "audio/sound_system.hpp"
#include "game/game.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/logger.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/pursuit.hpp"
#include "vehicle/vehicle.hpp"
#include <cstdio>
#include <cstring>

namespace cpa
{
namespace
{
using RadioObserverProfile = game::mw05::PoliceRadioObservers;
using nfs::PoliceSpeechEvent;

void CPA_FASTCALL ReportRoadblockReply(native::SpeechDispatcher* dispatcher, void*,
    native::EAXCop* actor, bool pending, int subtype)
{
    if (g_pGame && g_pGame->pSound && g_pGame->pSound->GetRadio().ShouldSuppressRoadblockReply(actor)) return;
    using Call = void(CPA_THISCALL*)(native::SpeechDispatcher*, native::EAXCop*, bool, int);
    GameMemory::GetRebasedFunction<Call>(game::address::function::EaxDispatchRoadblockReply)(
        dispatcher, actor, pending, subtype);
    if (g_pGame && g_pGame->pSound)
        g_pGame->pSound->GetRadio().ObserveRoadblockReply(dispatcher, actor);
}

void InstallRoadblockReplyObservers()
{
    if (!GameMemory::MatchesCode(game::address::function::EaxDispatchRoadblockReply,
            profile::kExpectedEaxDispatchRoadblockReplyPrologue)) return;
    for (std::size_t i = 0; i < 2; ++i)
    {
        std::uint8_t replacement[5] = {0xE8};
        const auto displacement = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(&ReportRoadblockReply)
            - (GameMemory::Rebase(RadioObserverProfile::RoadblockReplyCalls[i]) + sizeof(replacement)));
        std::memcpy(replacement + 1, &displacement, sizeof(displacement));
        if (!CodePatcher::Patch(RadioObserverProfile::RoadblockReplyCalls[i],
                RadioObserverProfile::RoadblockReplyCallSignatures[i], replacement, sizeof(replacement), false))
            NFSLogAlways("roadblock dispatcher observer unavailable; speech queue polling retained");
    }
}
// SoundAI collision dispatch (71B990, thiscall, ret 4). Keep the native
// collision processing intact; only qualify the player's impact speech.
using CollisionFn = void(CPA_THISCALL*)(native::SoundAI*, const native::CollisionEvent*);
CollisionFn processCollision = nullptr;
void* collisionTrampoline = nullptr;

struct CollisionParticipants
{
    std::uint32_t first = 0, second = 0;
    bool policeRole = false;
    native::ISimable* offender = nullptr;
};

CollisionParticipants collisionParticipants{};
native::ISimable* airborneSimable = nullptr;

using AirborneSourceFn = void(CPA_CDECL*)(native::ISimable*);
AirborneSourceFn processAirborneSource = nullptr;
void* airborneSourceTrampoline = nullptr;

using TireEventFn = void(CPA_THISCALL*)(native::TireDamageEvent*);
TireEventFn processTireEvent = nullptr;
using TireReportFn = void(CPA_THISCALL*)(native::SoundAI*, const native::TireBlowoutMessage*);
TireReportFn reportTireDamage = nullptr;
void* tireEventTrampoline = nullptr;
void* tireReportTrampoline = nullptr;
bool tireSourceInstalled = false;

void CPA_FASTCALL ReportTireDamage(native::SoundAI* sound, void*, const native::TireBlowoutMessage* event)
{
    // TireBlo has no offender check in SoundAI. In police mode the source
    // observer below supplies the report; keep the native message for racers.
    if (!tireSourceInstalled || !g_pGame->pPursuit->ArePoliceRuntimeHooksActive())
    {
        reportTireDamage(sound, event);
    }
}

void CPA_FASTCALL ProcessTireEvent(native::TireDamageEvent* event, void*)
{
    // ETirePunctured's native destructor resolves the damaged Simable from
    // +8, but emits TireBlo only when ISimable::IsPlayer returns true.
    std::uint32_t handle = 0;
    const bool valid = nfs::TireDamageEventView(event).ReadSimableHandle(handle);
    processTireEvent(event);
    if (!valid || !tireSourceInstalled || !g_pGame->pPursuit->ArePoliceRuntimeHooksActive() || !g_pGame->pWorld->
        IsAvailable())
    {
        return;
    }
    auto& sound = *g_pGame->pSound;
    const nfs::IPursuitView pursuit(sound.GetRadio().GetContextPursuit());
    if (!sound.GetRadio().IsActive() || !pursuit.IsValid() || pursuit.IsInCooldown() || nfs::IsCompletedPursuit(
            pursuit.GetPursuitStatus(),
            pursuit.IsPerpBusted()
        ))
    {
        return;
    }
    const nfs::ISimableView target(pursuit.GetTargetSimable());
    const auto vehicle = target.GetVehicle();
    const auto context = sound.pSpeech->ReadRuntimeState(sound.GetPlayerVoice().GetActivity());
    if (!handle || target.GetHandle() != handle || !vehicle.IsValid() || !vehicle.IsActive() || !context.readable ||
        context.pursuit != pursuit.GetNativeObject() || context.aiPursuit != pursuit.GetNativeObject())
    {
        return;
    }
    if (native::SoundAI* primary = sound.pSpeech->ResolvePrimary(sound.GetPlayerVoice().GetActivity()))
    {
        // 7132A0 ignores its message argument (ret 4). It drives the existing
        // tire-damage conversation flow; no synthetic voice or global event.
        reportTireDamage(primary, nullptr);
    }
}

void InstallTireObservationHooks()
{
    auto* source = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(RadioObserverProfile::TireEventSource));
    auto* report = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(RadioObserverProfile::ReportTireDamage));
    if (!GameMemory::MatchesBytes(
            source,
            RadioObserverProfile::TireEventSourceSignature,
            sizeof(RadioObserverProfile::TireEventSourceSignature)
        ) || !GameMemory::MatchesBytes(
            report,
            RadioObserverProfile::ReportTireDamageSignature,
            sizeof(RadioObserverProfile::ReportTireDamageSignature)
        ) || !CodePatcher::InstallDetour(
            report,
            sizeof(RadioObserverProfile::ReportTireDamageSignature),
            &ReportTireDamage,
            reportTireDamage,
            tireReportTrampoline
        ) || !CodePatcher::InstallDetour(
            source,
            sizeof(RadioObserverProfile::TireEventSourceSignature),
            &ProcessTireEvent,
            processTireEvent,
            tireEventTrampoline
        ))
    {
        // A report-only installation remains a transparent pass-through.
        NFSLogAlways("police radio tire observer unavailable; native tire reports retained");
        return;
    }
    tireSourceInstalled = true;
    NFSLogAlways("police radio tire observer: reports follow selected offender punctures");
}

bool CPA_CDECL DoesCollisionInvolveOffender(native::ISimable* player, native::ISimable* participant)
{
    using Equal = bool(CPA_CDECL*)(native::ISimable*, native::ISimable*);
    const auto equal = GameMemory::GetRebasedFunction<Equal>(RadioObserverProfile::SimableEquals);
    if (collisionParticipants.policeRole)
    {
        return collisionParticipants.offender && participant && equal(collisionParticipants.offender, participant);
    }
    return equal(player, participant);
}

int CPA_FASTCALL GetCollisionDriverClass(native::IVehicle* vehicle, void*)
{
    using DriverClass = int(CPA_THISCALL*)(native::IVehicle*);
    const int driver = GameMemory::GetVirtualFunction<DriverClass>(vehicle, game::slot::VehicleDriverClass)(vehicle);
    if (!collisionParticipants.policeRole)
    {
        return driver;
    }
    // Only within SoundAI's scenery-collision branch, class 0 selects the
    // suspect report. Do not change the actual vehicle or its driver class.
    if (collisionParticipants.offender && nfs::IVehicleView(vehicle).GetSimable().GetNativeObject() ==
        collisionParticipants.offender)
    {
        return 0;
    }
    return driver == 0 ? 1 : driver;
}

void CPA_FASTCALL ProcessCollision(native::SoundAI* sound, void*, const native::CollisionEvent* event)
{
    const auto previous = collisionParticipants;
    collisionParticipants = {};
    collisionParticipants.policeRole = g_pGame && g_pGame->pPursuit->ArePoliceRuntimeHooksActive();
    if (collisionParticipants.policeRole)
    {
        const auto& radio = g_pGame->pSound->GetRadio();
        const nfs::IPursuitView pursuit(radio.GetContextPursuit());
        if (radio.IsActive() && pursuit.IsValid() && !pursuit.IsPerpBusted() && !pursuit.IsInCooldown())
        {
            const auto target = nfs::ISimableView(pursuit.GetTargetSimable());
            const auto vehicle = target.GetVehicle();
            if (vehicle.IsValid() && vehicle.IsActive())
            {
                collisionParticipants.offender = target.GetNativeObject();
            }
        }
    }
    // 71B9E6 / 71BA2A resolve these HSIMABLE values through the native
    // instance table. They describe this collision, not the radio's pursuit.
    nfs::CollisionEventView(event).ReadParticipants(collisionParticipants.first, collisionParticipants.second);
    processCollision(sound, event);
    collisionParticipants = previous;
}

bool AllowImpactReport(native::EAXCop* actor)
{
    if (!g_pGame || !g_pGame->pPursuit->ArePoliceRuntimeHooksActive() || actor != g_pGame->pSound->GetPlayerVoice().
        GetVoiceActor())
    {
        return true;
    }
    auto& sound = *g_pGame->pSound;
    const nfs::IPursuitView pursuit(sound.GetRadio().GetContextPursuit());
    if (!sound.GetRadio().IsActive() || !g_pGame->pWorld->IsAvailable() || !pursuit.IsValid() || pursuit.IsPerpBusted() ||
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
    // Static scenery may have no Simable handle. The suspect's participation
    // is sufficient; the native dispatcher decides impact type and severity.
    return collisionParticipants.first == handle || collisionParticipants.second == handle;
}

bool IsSelectedOffender(native::ISimable* simable)
{
    if (!g_pGame || !g_pGame->pSound || !simable)
    {
        return false;
    }
    const nfs::IPursuitView pursuit(g_pGame->pSound->GetRadio().GetContextPursuit());
    return pursuit.IsValid() && pursuit.GetTargetSimable() == simable;
}

bool AllowAirborneReport(native::EAXCop* actor)
{
    if (!g_pGame || !g_pGame->pPursuit->ArePoliceRuntimeHooksActive() || actor != g_pGame->pSound->GetPlayerVoice().
        GetVoiceActor())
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

    auto* entry = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(RadioObserverProfile::AirborneSource));
    if (!GameMemory::MatchesBytes(
            entry,
            RadioObserverProfile::AirborneSourceSignature,
            sizeof(RadioObserverProfile::AirborneSourceSignature)
        ) || !CodePatcher::InstallDetour(
            entry,
            6,
            &ProcessAirborneSource,
            processAirborneSource,
            airborneSourceTrampoline
        ))
    {
        NFSLogAlways("police radio airborne observer unavailable; player airborne reports suppressed");
        return;
    }
    NFSLogAlways("police radio airborne observer: reports require selected offender physics");
}

void InstallCollisionObservationHook()
{
    // 71BC76: mov edx,[eax]; mov ecx,eax; call [edx+58h].
    // 71C5A1/71C5BD: compare the local player's Simable with either participant.
    // These are source-selection sites; damage thresholds and event dispatch
    // remain native, including the delayed CollWorld scenery reports.
    struct SourcePatch
    {
        std::uintptr_t address;
        const std::uint8_t (&expected)[7];
        std::uint8_t replacement[7];
        std::size_t size;
        std::size_t callOffset;
        const void* callback;
    } patches[] = {
        {
            RadioObserverProfile::CollisionDriverQuery,
            RadioObserverProfile::CollisionDriverQuerySignature,
            {0x8B, 0xC8, 0xE8},
            7,
            2,
            reinterpret_cast<const void*>(&GetCollisionDriverClass)
        },
        {
            RadioObserverProfile::CollisionFirstParticipant,
            RadioObserverProfile::CollisionFirstParticipantSignature,
            {0xE8},
            5,
            0,
            reinterpret_cast<const void*>(&DoesCollisionInvolveOffender)
        },
        {
            RadioObserverProfile::CollisionSecondParticipant,
            RadioObserverProfile::CollisionSecondParticipantSignature,
            {0xE8},
            5,
            0,
            reinterpret_cast<const void*>(&DoesCollisionInvolveOffender)
        },
    };
    // One complete instruction, no relative operands: mov eax,fs:[0].

    auto* entry = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(RadioObserverProfile::CollisionObserver));
    if (!GameMemory::MatchesBytes(
        entry,
        RadioObserverProfile::CollisionObserverSignature,
        sizeof(RadioObserverProfile::CollisionObserverSignature)
    ))
    {
        NFSLogAlways("police radio collision observer: unsupported native entry");
        return;
    }
    for (auto& patch : patches)
    {
        if (!GameMemory::MatchesBytes(
            reinterpret_cast<const void*>(GameMemory::Rebase(patch.address)),
            patch.expected,
            patch.size
        ))
        {
            NFSLogAlways("police radio collision observer: unsupported source selection");
            return;
        }
        const auto displacement = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(patch.callback) - GameMemory::Rebase(patch.address) - patch.callOffset -
            5u);
        std::memcpy(patch.replacement + patch.callOffset + 1, &displacement, sizeof(displacement));
    }
    std::size_t applied = 0;
    for (const auto& patch : patches)
    {
        if (!CodePatcher::Patch(patch.address, patch.expected, patch.replacement, patch.size, false))
        {
            break;
        }
        ++applied;
    }
    if (applied != sizeof(patches) / sizeof(*patches) || !CodePatcher::InstallDetour(
            entry,
            6,
            &ProcessCollision,
            processCollision,
            collisionTrampoline
        ))
    {
        while (applied)
        {
            const auto& patch = patches[--applied];
            CodePatcher::Patch(patch.address, patch.replacement, patch.expected, patch.size, true);
        }
        NFSLogAlways("police radio collision observer unavailable; unverified player impact reports suppressed");
        return;
    }
    NFSLogAlways("police radio collision observer: selected offender drives vehicle and scenery impact reports");
}

// Observe after the unmodified native call. Other actors retain their voice
// and every native condition/argument; only failed PlayerCar reports are retried.
template <PoliceSpeechEvent Event>
void CPA_FASTCALL Report0(native::EAXCop* actor, void*)
{
    if constexpr (Event == PoliceSpeechEvent::RoadblockRequest || Event == PoliceSpeechEvent::RoadblockReminder)
    {
        if (g_pGame && g_pGame->pSound && g_pGame->pSound->GetRadio().ShouldSuppressRoadblockRequest(actor)) return;
    }
    const auto& spec = nfs::GetPoliceSpeechSpec(Event);
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(native::EAXCop*)>(spec.method)(actor);
    if (g_pGame && g_pGame->pSound)
    {
        g_pGame->pSound->GetRadio().ObserveNativeReport(Event, actor, 0, 0);
    }
}

template <PoliceSpeechEvent Event>
void CPA_FASTCALL Report1(native::EAXCop* actor, void*, std::uint32_t argument)
{
    // CollisionCivilian is delivered asynchronously by the native collision
    // flow (70050C), after ProcessCollision has restored its scoped handles.
    // Its offender is already selected at the source; a stack-local impact
    // check here would reject every delayed traffic-collision report.
    if constexpr (Event == PoliceSpeechEvent::ImpactHeadOn || Event == PoliceSpeechEvent::ImpactRear || Event ==
                  PoliceSpeechEvent::ImpactSide || Event == PoliceSpeechEvent::ImpactTbone)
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
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(native::EAXCop*, std::uint32_t)>(spec.method)(actor, argument);
    if (g_pGame && g_pGame->pSound)
    {
        g_pGame->pSound->GetRadio().ObserveNativeReport(Event, actor, argument, 0);
    }
}

template <PoliceSpeechEvent Event>
void CPA_FASTCALL Report2(native::EAXCop* actor, void*, std::uint32_t argument, std::uint32_t second)
{
    const auto& spec = nfs::GetPoliceSpeechSpec(Event);
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(native::EAXCop*, std::uint32_t, std::uint32_t)>(spec.method)(
        actor,
        argument,
        second
    );
    if (g_pGame && g_pGame->pSound)
    {
        g_pGame->pSound->GetRadio().ObserveNativeReport(Event, actor, argument, second);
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
    InstallTireObservationHooks();
    InstallRoadblockReplyObservers();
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
            NFSLogAlways(line);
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
    NFSLogAlways(line);
}
}
