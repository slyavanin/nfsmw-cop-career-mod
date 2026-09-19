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
#include <cstring>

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
    bool policeRole = false;
    native::ISimable* offender = nullptr;
};

CollisionParticipants collisionParticipants{};
native::ISimable* airborneSimable = nullptr;

using AirborneSourceFn = void(CPA_CDECL*)(native::ISimable*);
AirborneSourceFn processAirborneSource = nullptr;
void* airborneSourceTrampoline = nullptr;

using TireEventFn = void(CPA_THISCALL*)(void*);
TireEventFn processTireEvent = nullptr;
CollisionFn reportTireDamage = nullptr;
void* tireEventTrampoline = nullptr;
void* tireReportTrampoline = nullptr;
bool tireSourceInstalled = false;

void CPA_FASTCALL ReportTireDamage(void* sound, void*, const void* event)
{
    // TireBlo has no offender check in SoundAI. In police mode the source
    // observer below supplies the report; keep the native message for racers.
    if (!tireSourceInstalled || !g_pGame->pPursuit->PoliceRuntimeHooksActive())
    {
        reportTireDamage(sound, event);
    }
}

void CPA_FASTCALL ProcessTireEvent(void* event, void*)
{
    // ETirePunctured's native destructor resolves the damaged Simable from
    // +8, but emits TireBlo only when ISimable::IsPlayer returns true.
    const auto handle = game::Field<const std::uint32_t>(event, 0x08);
    processTireEvent(event);
    if (!tireSourceInstalled || !g_pGame->pPursuit->PoliceRuntimeHooksActive() || !g_pGame->pWorld->IsAvailable())
    {
        return;
    }
    auto& sound = *g_pGame->pSound;
    const nfs::IPursuitView pursuit(sound.Radio().Pursuit());
    if (!sound.Radio().IsActive() || !pursuit.IsValid() || pursuit.IsInCooldown() ||
        nfs::IsCompletedPursuit(pursuit.GetPursuitStatus(), pursuit.IsPerpBusted()))
    {
        return;
    }
    const nfs::ISimableView target(pursuit.GetTargetSimable());
    const auto vehicle = target.GetVehicle();
    const auto context = sound.pSpeech->ReadRuntimeState(sound.PlayerVoice().Activity());
    if (!handle || target.GetHandle() != handle || !vehicle.IsValid() || !vehicle.IsActive() ||
        !context.readable || context.pursuit != pursuit.GetNativeObject() || context.aiPursuit != pursuit.GetNativeObject())
    {
        return;
    }
    if (void* primary = sound.pSpeech->ResolvePrimary(sound.PlayerVoice().Activity()))
    {
        // 7132A0 ignores its message argument (ret 4). It drives the existing
        // tire-damage conversation flow; no synthetic voice or global event.
        reportTireDamage(primary, nullptr);
    }
}

void InstallTireObservationHooks()
{
    constexpr std::uint8_t sourceBytes[] = {0x6A, 0xFF, 0x68, 0xA8, 0x95, 0x87, 0x00};
    constexpr std::uint8_t reportBytes[] = {0x56, 0x8B, 0xF1, 0x8B, 0x86, 0x08, 0x02, 0x00, 0x00};
    auto* source = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(0x63BCC0u));
    auto* report = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(0x7132A0u));
    if (!GameMemory::MatchesBytes(source, sourceBytes, sizeof(sourceBytes)) ||
        !GameMemory::MatchesBytes(report, reportBytes, sizeof(reportBytes)) ||
        !CodePatcher::InstallDetour(report, sizeof(reportBytes), &ReportTireDamage, reportTireDamage, tireReportTrampoline) ||
        !CodePatcher::InstallDetour(source, sizeof(sourceBytes), &ProcessTireEvent, processTireEvent, tireEventTrampoline))
    {
        // A report-only installation remains a transparent pass-through.
        Logger::Write("police radio tire observer unavailable; native tire reports retained", true);
        return;
    }
    tireSourceInstalled = true;
    Logger::Write("police radio tire observer: reports follow selected offender punctures", true);
}

bool CPA_CDECL CollisionInvolvesOffender(void* player, void* participant)
{
    using Equal = bool(CPA_CDECL*)(void*, void*);
    const auto equal = GameMemory::RebasedFunction<Equal>(0x401F50u);
    if (collisionParticipants.policeRole)
    {
        return collisionParticipants.offender && participant && equal(collisionParticipants.offender, participant);
    }
    return equal(player, participant);
}

int CPA_FASTCALL CollisionDriverClass(native::IVehicle* vehicle, void*)
{
    using DriverClass = int(CPA_THISCALL*)(void*);
    const int driver = GameMemory::VirtualFunction<DriverClass>(vehicle, game::slot::VehicleDriverClass)(vehicle);
    if (!collisionParticipants.policeRole)
    {
        return driver;
    }
    // Only within SoundAI's scenery-collision branch, class 0 selects the
    // suspect report. Do not change the actual vehicle or its driver class.
    if (collisionParticipants.offender &&
        nfs::IVehicleView(vehicle).GetSimable().GetNativeObject() == collisionParticipants.offender)
    {
        return 0;
    }
    return driver == 0 ? 1 : driver;
}

void CPA_FASTCALL ProcessCollision(void* sound, void*, const void* event)
{
    const auto previous = collisionParticipants;
    collisionParticipants = {};
    collisionParticipants.policeRole = g_pGame && g_pGame->pPursuit->PoliceRuntimeHooksActive();
    if (collisionParticipants.policeRole)
    {
        const auto& radio = g_pGame->pSound->Radio();
        const nfs::IPursuitView pursuit(radio.Pursuit());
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
    // 71BC76: mov edx,[eax]; mov ecx,eax; call [edx+58h].
    // 71C5A1/71C5BD: compare the local player's Simable with either participant.
    // These are source-selection sites; damage thresholds and event dispatch
    // remain native, including the delayed CollWorld scenery reports.
    struct SourcePatch
    {
        std::uintptr_t address;
        std::uint8_t expected[7];
        std::uint8_t replacement[7];
        std::size_t size;
        std::size_t callOffset;
        const void* callback;
    } patches[] = {
        {0x71BC76u, {0x8B, 0x10, 0x8B, 0xC8, 0xFF, 0x52, 0x58}, {0x8B, 0xC8, 0xE8},
         7, 2, reinterpret_cast<const void*>(&CollisionDriverClass)},
        {0x71C5A1u, {0xE8, 0xAA, 0x59, 0xCE, 0xFF}, {0xE8},
         5, 0, reinterpret_cast<const void*>(&CollisionInvolvesOffender)},
        {0x71C5BDu, {0xE8, 0x8E, 0x59, 0xCE, 0xFF}, {0xE8},
         5, 0, reinterpret_cast<const void*>(&CollisionInvolvesOffender)},
    };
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
    if (!GameMemory::MatchesBytes(entry, signature, sizeof(signature)))
    {
        Logger::Write("police radio collision observer: unsupported native entry", true);
        return;
    }
    for (auto& patch : patches)
    {
        if (!GameMemory::MatchesBytes(reinterpret_cast<const void*>(GameMemory::Rebase(patch.address)),
                                      patch.expected, patch.size))
        {
            Logger::Write("police radio collision observer: unsupported source selection", true);
            return;
        }
        const auto displacement = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(patch.callback) - GameMemory::Rebase(patch.address) -
            patch.callOffset - 5u);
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
        Logger::Write("police radio collision observer unavailable; unverified player impact reports suppressed", true);
        return;
    }
    Logger::Write(
        "police radio collision observer: selected offender drives vehicle and scenery impact reports",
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
    // CollisionCivilian is delivered asynchronously by the native collision
    // flow (70050C), after ProcessCollision has restored its scoped handles.
    // Its offender is already selected at the source; a stack-local impact
    // check here would reject every delayed traffic-collision report.
    if constexpr (Event == PoliceSpeechEvent::ImpactHeadOn || Event ==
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
    InstallTireObservationHooks();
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
