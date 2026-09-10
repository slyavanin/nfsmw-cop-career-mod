#include "career/police_garage.hpp"
#include "nfs/language.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <windows.h>

#include "campaign/police_fleet.hpp"
#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "career/frontend_career.hpp"
#include "nfs/frontend_dialog.hpp"
#include "nfs/feng_package.hpp"
#include "nfs/mw05/native.hpp"
#include "career/police_career_menu.hpp"
#include "career/police_career_profile.hpp"

namespace cpa::career {

namespace {
CPoliceCareerMenu* menu = nullptr;
CPoliceCareerProfile* profile = nullptr;
CFrontendCareer* career = nullptr;
void (*logMessage)(const char*) = nullptr;
bool installed = false;
constexpr std::uint32_t invalidKey = 0xFFFFFFFFu;
constexpr std::uint32_t buyAccepted = 0x6F56DDB1u;
constexpr std::uint32_t buyCancelled = 0x6F56DDB2u;
void* pendingScreen = nullptr;
void* pendingProfile = nullptr;
std::uint32_t pendingKey = invalidKey;
std::uint32_t pendingIdentity = 0u;
bool noticeOpen = false;
void* noticeScreen = nullptr;

template<class T> T Function(std::uintptr_t address) {
    return reinterpret_cast<T>(GameMemory::Rebase(address));
}
template<class T> T& Field(void* p, std::size_t offset) {
    return game::Field<T>(p, offset);
}
void* NativeProfile() {
    auto** slot = Function<std::uint8_t**>(game::address::global::FrontendDatabase);
    if (!GameMemory::IsReadable(slot) ||
        !GameMemory::IsReadable(*slot, 0x130u)) return nullptr;
    return Field<void*>(*slot, game::layout::FrontendDatabaseUserProfile);
}
bool Active() { return menu && menu->HasActivePoliceCareer(); }
bool Dealer() {
    auto** slot = Function<std::uint8_t**>(game::address::global::FrontendDatabase);
    return Active() && GameMemory::IsReadable(slot) &&
        GameMemory::IsReadable(*slot, 0x130u) &&
        (Field<std::uint32_t>(*slot, 0x12Cu) & 0x8001u) == 0x8001u;
}
const char* Package(void* screen) {
    if (!GameMemory::IsReadable(screen, 0x1B0u)) return nullptr;
    auto* name = Field<const char*>(screen, 0x10u);
    if (!GameMemory::IsReadable(name, sizeof("Car_Select.fng"))) return nullptr;
    return lstrcmpiA(name, "Car_Select.fng") == 0 ? name : nullptr;
}
std::uint32_t SelectedKey(void* screen) {
    if (!Package(screen)) return invalidKey;
    auto* node = Field<void*>(screen, 0x34u);
    return GameMemory::IsReadable(node, 16u) ?
        Field<std::uint32_t>(node, 8u) : invalidKey;
}

bool HasReplacementPoliceCar(void* screen) {
    const auto selected = SelectedKey(screen);
    if (selected == invalidKey) return false;
    auto* sentinel = static_cast<std::uint8_t*>(screen) + 0x2Cu;
    void* node = Field<void*>(sentinel, 0u);
    // Use the selector's isolated owned list, not the shared profile count:
    // hidden racer cars cannot replace the departing service vehicle.
    for (std::size_t i = 0; i < game::layout::FEPlayerCarRecordCount; ++i) {
        if (node == sentinel || !GameMemory::IsReadable(node, 16u)) return false;
        const auto key = Field<std::uint32_t>(node, 8u);
        if (key != selected && key != invalidKey &&
            CFrontendCareer::PoliceVehicleIndex(key) < 4u) return true;
        node = Field<void*>(node, 0u);
    }
    return false;
}

// The prologues below contain complete instructions without relative calls.
struct Detour {
    std::uintptr_t address = 0;
    std::size_t size = 0;
    std::array<std::uint8_t, 16> original{};
    std::array<std::uint8_t, 16> patched{};
    void* trampoline = nullptr;
    bool Attach(std::uintptr_t target, const void* hook,
        const std::uint8_t* signature, std::size_t length) {
        auto* code = Function<std::uint8_t*>(target);
        if (length < 5u || length > original.size() ||
            !GameMemory::IsExecutableAddress(code) ||
            !GameMemory::IsReadable(code, length) ||
            std::memcmp(code, signature, length)) return false;
        auto* copy = static_cast<std::uint8_t*>(VirtualAlloc(nullptr,
            length + 5u, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!copy) return false;
        std::memcpy(copy, code, length);
        CodePatcher::WriteRelativeJump(copy + length, code + length);
        FlushInstructionCache(GetCurrentProcess(), copy, length + 5u);
        std::memcpy(original.data(), signature, length);
        patched.fill(0x90u);
        patched[0] = 0xE9u;
        auto delta = static_cast<std::int32_t>(reinterpret_cast<std::intptr_t>(hook) -
            reinterpret_cast<std::intptr_t>(code + 5u));
        std::memcpy(patched.data() + 1u, &delta, 4u);
        // Publish the trampoline before the entry jump becomes executable.
        trampoline = copy;
        if (!CodePatcher::Patch(target, original.data(), patched.data(), length, false)) {
            trampoline = nullptr;
            VirtualFree(copy, 0, MEM_RELEASE);
            return false;
        }
        address = target;
        size = length;
        return true;
    }
    void Restore() {
        if (address) CodePatcher::Patch(address, original.data(), patched.data(), size, true);
        // A frontend callback may already be inside this trampoline.
        // Keep its allocation alive until the process exits.
    }
};
Detour listHook, priceHook, smsHook, languageHook;
using BuildList = void(CPA_THISCALL*)(void*);
using RecordValue = std::uint32_t(CPA_THISCALL*)(void*);
using GetSms = void*(CPA_THISCALL*)(void*, unsigned);
using Lookup = const char*(CPA_FASTCALL*)(void*, std::uint32_t);

std::uint32_t Hash(const char* text) {
    std::uint32_t value = 0xFFFFFFFFu;
    while (*text) value = value * 33u + static_cast<unsigned char>(*text++);
    return value;
}
bool Russian() {
    auto* language = Function<const std::uint32_t*>(0x008F41C0u);
    return GameMemory::IsReadable(language) && *language == 13u;
}
const char* Text(const char* english, const wchar_t* russian, char* buffer, int size) {
    lstrcpynA(buffer, english, size);
    auto** map = Function<void**>(0x0091CF84u);
    if (!Russian() || !GameMemory::IsReadable(map) ||
        !GameMemory::IsReadable(*map, 0x204u)) return buffer;
    using Encode = bool(CPA_CDECL*)(char*, int, const wchar_t*);
    const auto encode = Function<Encode>(0x0057E8A0u);
    if (GameMemory::IsExecutableAddress(reinterpret_cast<void*>(encode)))
        encode(buffer, size - 2, russian);
    return buffer;
}

std::uint32_t CPA_FASTCALL Price(void* record, void*) {
    if (installed && Dealer() && GameMemory::IsReadable(record, 4u) &&
        CFrontendCareer::PoliceVehicleIndex(Field<std::uint32_t>(record, 0u)) < 4u)
        return 0u;
    return reinterpret_cast<RecordValue>(priceHook.trampoline)(record);
}
void CPA_FASTCALL BuildDealerList(void* screen, void*) {
    if (!installed || !Dealer() || !Package(screen)) {
        reinterpret_cast<BuildList>(listHook.trampoline)(screen);
        return;
    }
    // Same 16-byte intrusive nodes and allocator as 0x007BF7B0. Build the new
    // list completely before releasing old nodes. A failure leaves an empty
    // dealer instead of exposing the native civilian purchase path.
    struct Node { Node* next; Node* previous; std::uint32_t key; std::uint8_t locked; std::uint8_t pad[3]; };
    static_assert(sizeof(Node) == 16u);
    auto* sentinel = reinterpret_cast<Node*>(static_cast<std::uint8_t*>(screen) + 0x2Cu);
    using Alloc = void*(CPA_CDECL*)(std::size_t);
    using Free = void(CPA_CDECL*)(void*);
    const auto alloc = Function<Alloc>(0x00652AD0u);
    const auto free = Function<Free>(0x00652B00u);
    const auto keys = career->PreparePoliceDealerCatalog();
    const auto bin = profile->State().ServiceBin();
    std::array<Node*, 4> nodes{};
    bool ready = true;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (keys[i] == invalidKey || !(nodes[i] = static_cast<Node*>(alloc(sizeof(Node))))) {
            ready = false;
            break;
        }
        *nodes[i] = {};
        nodes[i]->key = keys[i];
        nodes[i]->locked = !PoliceFleetProgression::IsUnlocked(bin,
            PoliceFleetProgression::Vehicles()[i]);
    }
    while (sentinel->next != sentinel) {
        Node* node = sentinel->next;
        sentinel->next = node->next;
        node->next->previous = sentinel;
        free(node);
    }
    Field<void*>(screen, 0x34u) = nullptr;
    if (!ready) {
        for (auto* node : nodes) if (node) free(node);
        if (logMessage) logMessage("Police dealer unavailable: complete catalog could not be created");
        return;
    }
    for (auto* node : nodes) {
        node->previous = sentinel->previous;
        node->next = sentinel;
        sentinel->previous->next = node;
        sentinel->previous = node;
    }
    // Native selection/model startup, including the first showroom render.
    using Select = void(CPA_THISCALL*)(void*, int);
    Function<Select>(0x007B4E20u)(screen, Field<int>(screen, 0x1A8u));
}

void* CPA_FASTCALL Sms(void* nativeCareer, void*, unsigned id) {
    if (id >= 150u && id < 165u) {
        static CPoliceCareerProfile::SPhoneMessage absent{255u, 0u, 0u};
        return installed && Active() ? profile->PromotionMessage(id - 150u) : &absent;
    }
    return reinterpret_cast<GetSms>(smsHook.trampoline)(nativeCareer, id);
}

const char* CPA_FASTCALL Localized(void* unused, std::uint32_t key) {
    // Private SMS IDs never overlap native IDs [0,149]. The text is stable
    // for a historical promotion and does not depend on today's selected car.
    if (installed && profile && profile->HasActivePoliceProfile()) {
        static char buffers[15][3][1024]{};
        static const auto keys = [] {
            std::array<std::array<std::uint32_t, 3>, 15> result{};
            for (unsigned i = 0; i < 15u; ++i)
                for (unsigned part = 0; part < 3u; ++part) {
                    char name[64]{};
                    std::snprintf(name, sizeof(name), "SMS_MESSAGE_%u%s", 150u + i,
                        part == 1u ? "_FROM" : part == 2u ? "_SUBJECT" : "");
                    result[i][part] = Hash(name);
                }
            return result;
        }();
        for (unsigned i = 0; i < 15u; ++i) {
            for (unsigned part = 0; part < 3u; ++part) {
                if (keys[i][part] != key) continue;
                if (part == 1u) return Text("Police Department", L"Управление полиции", buffers[i][part], 1024);
                if (part == 2u) return Text("Service promotion", L"Повышение по службе", buffers[i][part], 1024);
                const auto bin = static_cast<std::uint8_t>(15u - i);
                const char* rank = bin <= 1u ? "Sergeant, Major Crimes" : bin <= 4u ? "Federal Task Force" :
                    bin <= 8u ? "Pursuit Specialist" : bin <= 12u ? "Senior Patrol Officer" : "Patrol Officer";
                const wchar_t* rankRu = bin <= 1u ? L"Сержант отдела тяжких преступлений" : bin <= 4u ? L"Федеральная оперативная группа" :
                    bin <= 8u ? L"Специалист по преследованию" : bin <= 12u ? L"Старший патрульный" : L"Патрульный";
                char vehicles[512]{};
                wchar_t vehiclesRu[512]{};
                const auto unlocked = PoliceFleetProgression::NewlyUnlockedVehicleMask(
                    static_cast<std::uint8_t>(bin + 1u), bin);
                for (std::size_t j = 0; j < PoliceFleetProgression::Vehicles().size(); ++j) {
                    if (!(unlocked & (1u << j))) continue;
                    const auto& vehicle = PoliceFleetProgression::Vehicles()[j];
                    const auto used = std::strlen(vehicles);
                    const auto usedRu = std::wcslen(vehiclesRu);
                    std::snprintf(vehicles + used, sizeof(vehicles) - used,
                        "%s%s", used ? ", " : "", vehicle.displayName);
                    std::swprintf(vehiclesRu + usedRu, 512u - usedRu,
                        L"%ls%ls", usedRu ? L", " : L"", vehicle.russianDisplayName);
                }
                const char* vehicle = unlocked ? vehicles : "No new vehicles at this stage.";
                const wchar_t* vehicleRu = unlocked ? vehiclesRu : L"На этом этапе новые автомобили не открыты.";
                char english[1024]{};
                wchar_t russian[1024]{};
                std::snprintf(english, sizeof(english),
                    "Service promotion: %s.\nVehicles unlocked: %s\nEligible service vehicles are available at the dealer for $0.", rank, vehicle);
                std::swprintf(russian, 1024,
                    L"Повышение по службе: %ls.\nОткрытые автомобили: %ls\nДоступные служебные машины можно получить у дилера за 0.", rankRu, vehicleRu);
                return Text(english, russian, buffers[i][part], 1024);
            }
        }
    }
    return reinterpret_cast<Lookup>(languageHook.trampoline)(unused, key);
}
}

bool CPoliceGarage::Install(CPoliceCareerMenu& m, CPoliceCareerProfile& p,
    CFrontendCareer& c, void (*logger)(const char*)) {
    if (installed) return true;
    menu = &m; profile = &p; career = &c; logMessage = logger;
    const auto supports = [](std::uintptr_t address,
        std::initializer_list<std::uint8_t> signature) {
        auto* code = Function<const std::uint8_t*>(address);
        return GameMemory::IsExecutableAddress(code) &&
            GameMemory::IsReadable(code, signature.size()) &&
            std::memcmp(code, signature.begin(), signature.size()) == 0;
    };
    if (!supports(0x0057E8A0u, {0x8B,0x44,0x24,0x0C,0x8B,0x4C,0x24,0x08,0x8B,0x54,0x24,0x04}) ||
        !supports(0x00652AD0u, {0xE9,0xFB,0x3B,0x17,0x00}) ||
        !supports(0x00652B00u, {0xE9,0x4B,0x47,0x17,0x00}) ||
        !supports(0x005F5120u, {0x56,0x8B,0x74,0x24,0x08,0x83,0xFE,0x09,0x57,0x8B,0xF9}) ||
        !supports(0x007B4E20u, {0x51,0x53,0x8B,0x1D,0x90,0xCF,0x91,0x00})) {
        if (logger) logger("Police garage adapters unavailable: native dependency signature mismatch");
        return false;
    }
    constexpr std::uint8_t list[] = {0x83,0xEC,0x0C,0x53,0x8B,0xD9};
    constexpr std::uint8_t price[] = {0x8B,0x41,0x04,0x83,0xEC,0x14};
    constexpr std::uint8_t sms[] = {0x8B,0x44,0x24,0x04,0x3D,0x96,0x00,0x00,0x00};
    constexpr std::uint8_t language[] = {0x53,0x8B,0x1D,0x80,0xCF,0x91,0x00};
    constexpr std::uint8_t mailbox[] = {0xBF,0x95,0x00,0x00,0x00};
    constexpr std::uint8_t extendedMailbox[] = {0xBF,0xA4,0x00,0x00,0x00};
    if (!listHook.Attach(0x007BF7B0u, reinterpret_cast<void*>(&BuildDealerList), list, sizeof(list)) ||
        !priceHook.Attach(0x00581730u, reinterpret_cast<void*>(&Price), price, sizeof(price)) ||
        !smsHook.Attach(0x0056D720u, reinterpret_cast<void*>(&Sms), sms, sizeof(sms)) ||
        !languageHook.Attach(0x0056BB80u, reinterpret_cast<void*>(&Localized), language, sizeof(language)) ||
        !CodePatcher::Patch(0x00548B30u, mailbox, extendedMailbox, sizeof(mailbox), false)) {
        listHook.Restore(); priceHook.Restore(); smsHook.Restore(); languageHook.Restore();
        if (logger) logger("Police garage/dealer hooks rejected: executable signature mismatch or patch failure");
        return false;
    }
    nfs::CGameLanguage::SetOriginalLookup(languageHook.trampoline);
    installed = true;
    if (logger) logger("Police garage, dealer and phone-mail hooks installed");
    return true;
}

bool CPoliceGarage::OnNotify(void* screen, std::uint32_t message) {
    if (!installed) return false;
    // Only the confirmed sale is destructive. Raw PAD_BUTTON0 also reaches
    // Showcase, so neither that input nor its queued request is a sale guard.
    // Native 0x007C1F45 credits cash and deletes the record before selecting
    // the next car; validate the current list immediately before that branch.
    if (Active() && !Dealer() && Package(screen) &&
        message == 0xA46253BAu &&
        !HasReplacementPoliceCar(screen)) {
        if (logMessage) logMessage("Police sale blocked: no replacement service car in owned list");
        if (!noticeOpen || noticeScreen != screen) {
            char text[256]{};
            noticeScreen = screen;
            noticeOpen = nfs::CFrontendDialog::ShowOk(Package(screen), Text(
                "You cannot sell your last police vehicle.",
                L"Нельзя продать последний полицейский автомобиль.", text, sizeof(text)));
        }
        return true;
    }
    if (noticeOpen && noticeScreen == screen &&
        message == nfs::CFrontendDialog::DismissedMessage) {
        noticeOpen = false;
        return true;
    }
    if (noticeOpen && noticeScreen == screen &&
        (message == game::feng_message::PadAccept ||
         message == game::feng_message::ButtonPressed)) return true;
    if (message == buyCancelled) { pendingKey = invalidKey; return true; }
    if (message == buyAccepted) {
        const auto key = pendingKey;
        pendingKey = invalidKey;
        if (!Dealer() || screen != pendingScreen || NativeProfile() != pendingProfile ||
            profile->ActiveIdentity() != pendingIdentity ||
            SelectedKey(screen) != key) return true;
        menu->RefreshActiveProfile();
        if (!Dealer() || profile->ActiveIdentity() != pendingIdentity) return true;
        const auto index = CFrontendCareer::PoliceVehicleIndex(key);
        const auto state = profile->State();
        if (index >= 4u || !PoliceFleetProgression::IsUnlocked(state.ServiceBin(),
            PoliceFleetProgression::Vehicles()[index])) return true;
        const auto result = career->IssueUnlockedPoliceFleet(state.ServiceBin(),
            state.nSelectedServiceCar, state.nSelectedRacerCar, index);
        profile->SynchronizeSelectedCars(result.racerCar, result.serviceCar);
        char text[256]{};
        const bool acquired = !result.profileUnavailable &&
            ((result.issuedVehicleMask | result.existingVehicleMask) & (1u << index));
        noticeScreen = screen;
        noticeOpen = nfs::CFrontendDialog::ShowOk(Package(screen), acquired ?
            Text("Vehicle added to your garage. Price: $0.", L"Автомобиль доступен в вашем гараже. Стоимость: 0.", text, sizeof(text)) :
            Text("The vehicle could not be acquired. Check garage capacity.", L"Не удалось получить автомобиль. Проверьте наличие места в гараже.", text, sizeof(text)));
        OnRefresh(screen);
        return true;
    }
    if (!Dealer() || !Package(screen)) return false;
    // Never forward native purchase confirmation responses: they call
    // CreateNewCareerCar and debit the racer's cash independently of UI locks.
    if (message == 0xD05FC3A3u || message == 0xB1EE867Du) return true;
    if (message != game::feng_message::PadAccept && message != 0x0C407210u)
        return false;
    if (pendingKey != invalidKey) return true;
    const auto key = SelectedKey(screen);
    const auto index = CFrontendCareer::PoliceVehicleIndex(key);
    char text[256]{};
    if (index >= 4u || !PoliceFleetProgression::IsUnlocked(profile->State().ServiceBin(),
        PoliceFleetProgression::Vehicles()[index])) {
        noticeScreen = screen;
        noticeOpen = nfs::CFrontendDialog::ShowOk(Package(screen), Text(
            "This vehicle requires a service promotion.", L"Для получения этого автомобиля необходимо повышение по службе.", text, sizeof(text)));
        return true;
    }
    pendingScreen = screen;
    pendingProfile = NativeProfile();
    pendingIdentity = profile->ActiveIdentity();
    pendingKey = key;
    if (!nfs::CFrontendDialog::ShowYesNo(Package(screen), Text(
        "Acquire this service vehicle for $0?", L"Получить этот служебный автомобиль за 0?", text, sizeof(text)), buyAccepted, buyCancelled))
        pendingKey = invalidKey;
    return true;
}

std::uint32_t CPoliceGarage::RecordCurrentVehicleArrest(float heat) {
    if (!installed || !Active()) return 0u;
    auto* nativeProfile = NativeProfile();
    auto key = invalidKey;
    if (GameMemory::IsReadable(nativeProfile, game::layout::UserProfileCurrentCar + 4u)) {
        key = Field<std::uint32_t>(nativeProfile, game::layout::UserProfileCurrentCar);
        if (CFrontendCareer::PoliceVehicleIndex(key) >= 4u) key = invalidKey;
    }
    // XP belongs to the player even if the current owned-car key is unavailable.
    return profile->RecordVehicleArrest(key, heat);
}

void CPoliceGarage::PresentVehicleArrests(std::uint32_t key) {
    if (!installed || !Active() || Dealer()) return;
    nfs::CFEngPackage package("Car_Select.fng");
    if (!package.IsLoaded()) return;
    package.SetObjectVisible(0xF2492598u, false); // Heat group.
    package.SetObjectVisible(0x75721326u, false); // Tow truck and impound crosses.
    // Garage Bounty/Fines nodes are distinct from the dealer Funds/Cost
    // nodes. Native garage refresh writes these at 0x007AE218..0x007AE2B0.
    package.SetObjectVisible(0x9D974DF3u, false); // Fines Due label.
    package.SetObjectVisible(0x7044A5A4u, false); // Fines Due value.
    char label[128]{};
    char count[24]{};
    std::snprintf(count, sizeof(count), "%lu",
        static_cast<unsigned long>(profile->VehicleArrests(key)));
    package.SetLiteralTextNode(0x72E7EA88u, Text(
        "Arrests:", L"Аресты:", label, sizeof(label)));
    package.SetLiteralTextNode(0x322B18F9u, count);
}

void CPoliceGarage::OnPackageReady(const char* packageName) {
    if (!packageName || lstrcmpiA(packageName, "Car_Select.fng") != 0) return;
    auto* nativeProfile = NativeProfile();
    if (!GameMemory::IsReadable(nativeProfile, game::layout::UserProfileCurrentCar + 4u)) return;
    PresentVehicleArrests(Field<std::uint32_t>(nativeProfile, game::layout::UserProfileCurrentCar));
}

void CPoliceGarage::OnRefresh(void* screen) {
    if (!installed) return;
    const char* packageName = Package(screen);
    if (!packageName) return;
    if (!Active()) return;
    PresentVehicleArrests(SelectedKey(screen));
    if (noticeScreen != screen) noticeOpen = false;
    if (pendingKey != invalidKey && (pendingScreen != screen || NativeProfile() != pendingProfile))
        pendingKey = invalidKey;
    if (Dealer()) {
        nfs::CFEngPackage package(Package(screen));
        // 0x007ADF2D is the price field; 0x1930B057 is the player's wallet.
        package.SetLiteralTextNode(0x20C83C31u, "0");
        const auto index = CFrontendCareer::PoliceVehicleIndex(SelectedKey(screen));
        if (index < 4u && !PoliceFleetProgression::IsUnlocked(profile->State().ServiceBin(),
            PoliceFleetProgression::Vehicles()[index])) {
            char text[256]{};
            package.SetLiteralTextNode(0x2D25B2C4u, Text(
                "Unlocks after a service promotion", L"Открывается после повышения по службе", text, sizeof(text)));
        }
    }
}

bool CPoliceGarage::IsReady() { return installed; }

void CPoliceGarage::DeliverPromotionMail() {
    if (!installed || !Active()) return;
    static DWORD lastAttempt = 0u;
    const DWORD now = GetTickCount();
    if (now - lastAttempt < 1000u) return;
    lastAttempt = now;
    auto** context = Function<void**>(0x0091E00Cu);
    if (!GameMemory::IsReadable(context) || !*context || !NativeProfile()) return;
    using QueueMessage = void(CPA_THISCALL*)(void*, unsigned);
    const auto queueMessage = Function<QueueMessage>(0x005F5120u);
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(queueMessage))) return;
    const auto before = profile->State().promotionMessages;
    for (unsigned i = 0; i < 15u; ++i) {
        if (before[i].flags != 0x80u) continue;
        auto* message = profile->PromotionMessage(i);
        if (!message || message->flags != 0x80u) continue;
        message->flags = 0u;
        // Use the native queued delivery path (stock caller 6202C9h), not
        // 5DDD20h's immediate inbox/ECellCall path. 5EDFE0h waits until the
        // phone can notify, then 5EC160h sets inbox flags and 631420h opens
        // the notification. The context owns the queue at +2A4h and removes
        // duplicate IDs, so retrying while delivery is deferred is safe.
        queueMessage(*context, 150u + i);
        // Keep pending mail durable until the native queue actually delivers
        // it. If a world transition drops the queue, the next HUD requeues it.
        if (message->flags == 0u) message->flags = 0x80u;
        profile->FlushActive();
    }
    // Native phone controls change flags through SMSDatum pointers. Persist
    // those changes after returning to the HUD, even without a native save.
    static std::uint32_t lastIdentity = 0u;
    static std::array<CPoliceCareerProfile::SPhoneMessage, 15> lastMessages{};
    const auto identity = profile->ActiveIdentity();
    const auto messages = profile->State().promotionMessages;
    if (identity != lastIdentity || std::memcmp(messages.data(), lastMessages.data(), sizeof(messages))) {
        if (profile->FlushActive()) {
            lastIdentity = identity;
            lastMessages = messages;
        }
    }
}
}
