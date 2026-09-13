#include "career/police_garage.hpp"
#include "game/game.hpp"

#include <cstddef>
#include "nfs/mw05/executable_profile.hpp"
#include "career/constants/career_constants.hpp"
#include "nfs/mw05/constants.hpp"
#include "nfs/mw05/layouts.hpp"
#include "nfs/mw05/addresses.hpp"
#include "core/x86.hpp"
#include "nfs/language.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <cstdio>
#include <cstring>
#include <cwchar>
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

namespace cpa::career
{
namespace
{
CPoliceCareerMenu* menu = nullptr;
CPoliceCareerProfile* profile = nullptr;
CFrontendCareer* career = nullptr;
void (*logMessage)(const char*) = nullptr;
bool installed = false;
constexpr std::uint32_t invalidKey = game::car_record::InvalidKey;
constexpr std::uint32_t buyAccepted = 0x6F56DDB1u;
constexpr std::uint32_t buyCancelled = 0x6F56DDB2u;
void* pendingScreen = nullptr;
void* pendingProfile = nullptr;
std::uint32_t pendingKey = invalidKey;
std::uint32_t pendingIdentity = 0u;
bool noticeOpen = false;
void* noticeScreen = nullptr;

template <class T>
T Function(std::uintptr_t address)
{
    return reinterpret_cast<T>(g_pGame->pPlatform->pMemory->Rebase(address));
}

template <class T>
T& Field(void* p, std::size_t offset)
{
    return game::Field<T>(p, offset);
}

void* NativeProfile()
{
    auto** slot = Function<std::uint8_t**>(game::address::global::FrontendDatabase);
    if (!g_pGame->pPlatform->pMemory->IsReadable(slot) || !g_pGame->pPlatform->pMemory->IsReadable(
            *slot,
            game::layout::FrontendDatabaseModeExtent
        ))
    {
        return nullptr;
    }
    return Field<void*>(*slot, game::layout::FrontendDatabaseUserProfile);
}

bool Active()
{
    return menu && menu->HasActivePoliceCareer();
}

bool Dealer()
{
    auto** slot = Function<std::uint8_t**>(game::address::global::FrontendDatabase);
    return Active() && g_pGame->pPlatform->pMemory->IsReadable(slot) && g_pGame->pPlatform->pMemory->IsReadable(
               *slot,
               game::layout::FrontendDatabaseModeExtent
           ) && (Field<std::uint32_t>(*slot, game::layout::FrontendDatabaseMainMenuMode) &
                 game::frontend_mode::PoliceDealer) == game::frontend_mode::PoliceDealer;
}

const char* Package(void* screen)
{
    if (!g_pGame->pPlatform->pMemory->IsReadable(screen, game::layout::CarSelectSize))
    {
        return nullptr;
    }
    auto* name = Field<const char*>(screen, game::layout::FrontendScreenPackageName);
    if (!g_pGame->pPlatform->pMemory->IsReadable(name, sizeof("Car_Select.fng")))
    {
        return nullptr;
    }
    return lstrcmpiA(name, "Car_Select.fng") == 0 ? name : nullptr;
}

std::uint32_t SelectedKey(void* screen)
{
    if (!Package(screen))
    {
        return invalidKey;
    }
    auto* node = Field<void*>(screen, game::layout::CarSelectSelectedNode);
    return g_pGame->pPlatform->pMemory->IsReadable(node, game::layout::CarSelectNodeSize)
               ? Field<std::uint32_t>(node, game::layout::CarSelectNodeKey)
               : invalidKey;
}

bool HasReplacementPoliceCar(void* screen)
{
    const auto selected = SelectedKey(screen);
    if (selected == invalidKey)
    {
        return false;
    }
    auto* sentinel = static_cast<std::uint8_t*>(screen) + game::layout::CarSelectList;
    void* node = Field<void*>(sentinel, 0u);
    // Use the selector's isolated owned list, not the shared profile count:
    // hidden racer cars cannot replace the departing service vehicle.
    for (std::size_t i = 0; i < game::layout::FEPlayerCarRecordCount; ++i)
    {
        if (node == sentinel || !g_pGame->pPlatform->pMemory->IsReadable(node, game::layout::CarSelectNodeSize))
        {
            return false;
        }
        const auto key = Field<std::uint32_t>(node, game::layout::CarSelectNodeKey);
        if (key != selected && key != invalidKey && CFrontendCareer::PoliceVehicleIndex(key) < kPoliceFleetVehicleCount)
        {
            return true;
        }
        node = Field<void*>(node, 0u);
    }
    return false;
}

// The prologues below contain complete instructions without relative calls.
struct Detour
{
    std::uintptr_t address = 0;
    std::size_t size = 0;
    std::array<std::uint8_t, kGarageDetourCapacity> original{};
    std::array<std::uint8_t, kGarageDetourCapacity> patched{};
    void* trampoline = nullptr;

    bool Attach(std::uintptr_t target, const void* hook, const std::uint8_t* signature, std::size_t length)
    {
        auto* code = Function<std::uint8_t*>(target);
        if (length < x86::RelativeBranchSize || length > original.size() || !g_pGame->pPlatform->pMemory->
            IsExecutableAddress(code) || !g_pGame->pPlatform->pMemory->IsReadable(code, length) || std::memcmp(
                code,
                signature,
                length
            ))
        {
            return false;
        }
        auto* copy = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr,
            length + x86::RelativeBranchSize,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_EXECUTE_READWRITE
        ));
        if (!copy)
        {
            return false;
        }
        std::memcpy(copy, code, length);
        g_pGame->pPlatform->pPatches->WriteRelativeJump(copy + length, code + length);
        FlushInstructionCache(GetCurrentProcess(), copy, length + x86::RelativeBranchSize);
        std::memcpy(original.data(), signature, length);
        patched.fill(x86::Nop);
        patched[0] = x86::JumpRelative;
        auto delta = reinterpret_cast<std::intptr_t>(hook) - reinterpret_cast<std::intptr_t>(
                         code + x86::RelativeBranchSize);
        std::memcpy(patched.data() + x86::RelativeDisplacementOffset, &delta, sizeof(delta));
        // Publish the trampoline before the entry jump becomes executable.
        trampoline = copy;
        if (!g_pGame->pPlatform->pPatches->Patch(target, original.data(), patched.data(), length, false))
        {
            trampoline = nullptr;
            VirtualFree(copy, 0, MEM_RELEASE);
            return false;
        }
        address = target;
        size = length;
        return true;
    }

    void Restore()
    {
        if (address)
        {
            g_pGame->pPlatform->pPatches->Patch(address, original.data(), patched.data(), size, true);
        }
        // A frontend callback may already be inside this trampoline.
        // Keep its allocation alive until the process exits.
    }
};

Detour listHook, priceHook, smsHook, languageHook;
using BuildList = void(CPA_THISCALL*)(void*);
using RecordValue = std::uint32_t(CPA_THISCALL*)(void*);
using GetSms = void*(CPA_THISCALL*)(void*, unsigned);
using Lookup = const char*(CPA_FASTCALL*)(void*, std::uint32_t);

std::uint32_t Hash(const char* text)
{
    std::uint32_t value = game::string_hash::InitialValue;
    while (*text)
    {
        value = value * game::string_hash::Multiplier + static_cast<unsigned char>(*text++);
    }
    return value;
}

bool Russian()
{
    auto* language = Function<const std::uint32_t*>(game::address::global::ActiveLanguage);
    return g_pGame->pPlatform->pMemory->IsReadable(language) && *language == game::frontend_language::Russian;
}

const char* Text(const char* english, const wchar_t* russian, char* buffer, int size)
{
    lstrcpynA(buffer, english, size);
    auto** map = Function<void**>(game::address::global::ActiveCharacterMap);
    if (!Russian() || !g_pGame->pPlatform->pMemory->IsReadable(map) || !g_pGame->pPlatform->pMemory->IsReadable(
            *map,
            game::layout::FrontendCharacterMapSize
        ))
    {
        return buffer;
    }
    using Encode = bool(CPA_CDECL*)(char*, int, const wchar_t*);
    const auto encode = Function<Encode>(game::address::function::EncodeFrontendText);
    if (g_pGame->pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<void*>(encode)))
    {
        encode(buffer, size - game::frontend_language::TerminatorReserve, russian);
    }
    return buffer;
}

std::uint32_t CPA_FASTCALL Price(void* record, void*)
{
    if (installed && Dealer() && g_pGame->pPlatform->pMemory->IsReadable(record, sizeof(std::uint32_t)) &&
        CFrontendCareer::PoliceVehicleIndex(Field<std::uint32_t>(record, 0u)) < kPoliceFleetVehicleCount)
    {
        return 0u;
    }
    return reinterpret_cast<RecordValue>(priceHook.trampoline)(record);
}

void CPA_FASTCALL BuildDealerList(void* screen, void*)
{
    if (!installed || !Dealer() || !Package(screen))
    {
        reinterpret_cast<BuildList>(listHook.trampoline)(screen);
        return;
    }
    // Same 16-byte intrusive nodes and allocator as 0x007BF7B0. Build the new
    // list before releasing old nodes. Missing models are independent entries;
    // they must not discard the rest of the police catalog.
    struct Node
    {
        Node* next;
        Node* previous;
        std::uint32_t key;
        std::uint8_t locked;
        std::uint8_t pad[game::layout::CarSelectNodePadding];
    };
    static_assert(sizeof(Node) == game::layout::CarSelectNodeSize);
    auto* sentinel = reinterpret_cast<Node*>(static_cast<std::uint8_t*>(screen) + game::layout::CarSelectList);
    using Alloc = void*(CPA_CDECL*)(std::size_t);
    using Free = void(CPA_CDECL*)(void*);
    const auto alloc = Function<Alloc>(game::address::function::AllocateCarSelectNode);
    const auto free = Function<Free>(game::address::function::FreeCarSelectNode);
    const auto keys = career->PreparePoliceDealerCatalog();
    const auto bin = profile->State().ServiceBin();
    std::array<Node*, kPoliceFleetVehicleCount> nodes{};
    bool ready = true;
    std::size_t availableCount = 0;
    std::uint32_t missingMask = 0;
    for (std::size_t i = 0; i < nodes.size(); ++i)
    {
        if (keys[i] == invalidKey)
        {
            missingMask |= 1u << i;
            continue;
        }
        if (!(nodes[i] = static_cast<Node*>(alloc(sizeof(Node)))))
        {
            ready = false;
            break;
        }
        *nodes[i] = {};
        nodes[i]->key = keys[i];
        nodes[i]->locked = !g_pGame->pCareer->pFleet->IsUnlocked(bin, g_pGame->pCareer->pFleet->Vehicles()[i]);
        ++availableCount;
    }
    while (sentinel->next != sentinel)
    {
        Node* node = sentinel->next;
        sentinel->next = node->next;
        node->next->previous = sentinel;
        free(node);
    }
    Field<void*>(screen, game::layout::CarSelectSelectedNode) = nullptr;
    if (!ready)
    {
        for (auto* node : nodes)
        {
            if (node)
            {
                free(node);
            }
        }
        if (logMessage)
        {
            logMessage("Police dealer unavailable: catalog node allocation failed");
        }
        return;
    }
    // Slot identities are persisted in fleet masks and must stay unchanged.
    // Sort only the dealer's presentation; lower service ranks have higher bins.
    std::array<std::size_t, kPoliceFleetVehicleCount> order{};
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        order[i] = i;
    }
    const auto& vehicles = g_pGame->pCareer->pFleet->Vehicles();
    std::stable_sort(
        order.begin(),
        order.end(),
        [&](std::size_t left, std::size_t right)
        {
            return vehicles[left].unlockAtBin > vehicles[right].unlockAtBin;
        }
    );
    for (const auto index : order)
    {
        auto* node = nodes[index];
        if (!node)
        {
            continue;
        }
        node->previous = sentinel->previous;
        node->next = sentinel;
        sentinel->previous->next = node;
        sentinel->previous = node;
    }
    if (logMessage)
    {
        char message[160]{};
        std::snprintf(
            message,
            sizeof(message),
            "Police dealer catalog: available=%u missingMask=%X serviceBin=%u",
            static_cast<unsigned>(availableCount),
            static_cast<unsigned>(missingMask),
            static_cast<unsigned>(bin)
        );
        logMessage(message);
    }
    // An older profile/previous visit may remember an index beyond this list.
    // Never ask native selection to render an absent node.
    auto& selection = Field<int>(screen, game::layout::CarSelectSelectionIndex);
    if (selection < 0 || static_cast<std::size_t>(selection) >= availableCount)
    {
        selection = 0;
    }
    if (!availableCount)
    {
        return;
    }
    using Select = void(CPA_THISCALL*)(void*, int);
    Function<Select>(game::address::function::SelectCarSelectIndex)(screen, selection);
}

void* CPA_FASTCALL Sms(void* nativeCareer, void*, unsigned id)
{
    if (id >= kFirstPromotionMessageId && id < kPromotionMessageEnd)
    {
        static CPoliceCareerProfile::SPhoneMessage absent{kInvalidPhoneMessageId, 0u, 0u};
        return installed && Active() ? profile->PromotionMessage(id - kFirstPromotionMessageId) : &absent;
    }
    return reinterpret_cast<GetSms>(smsHook.trampoline)(nativeCareer, id);
}

const char* CPA_FASTCALL Localized(void* unused, std::uint32_t key)
{
    // Private SMS IDs never overlap native IDs [0,149]. The text is stable
    // for a historical promotion and does not depend on today's selected car.
    if (installed && profile && profile->HasActivePoliceProfile())
    {
        static char buffers[kPromotionMessageCount][kPhoneTextPartCount][kPhoneTextCapacity]{};
        static const auto keys = []
        {
            std::array<std::array<std::uint32_t, kPhoneTextPartCount>, kPromotionMessageCount> result{};
            for (unsigned i = 0; i < kPromotionMessageCount; ++i)
            {
                for (unsigned part = 0; part < kPhoneTextPartCount; ++part)
                {
                    static constexpr std::size_t kNameCapacity = 64;
                    char name[kNameCapacity]{};
                    std::snprintf(
                        name,
                        sizeof(name),
                        "SMS_MESSAGE_%u%s",
                        kFirstPromotionMessageId + i,
                        part == kPhoneSenderPart ? "_FROM" : part == kPhoneSubjectPart ? "_SUBJECT" : ""
                    );
                    result[i][part] = Hash(name);
                }
            }
            return result;
        }();
        for (unsigned i = 0; i < kPromotionMessageCount; ++i)
        {
            for (unsigned part = 0; part < kPhoneTextPartCount; ++part)
            {
                if (keys[i][part] != key)
                {
                    continue;
                }
                if (part == kPhoneSenderPart)
                {
                    return Text("Police Department", L"Управление полиции", buffers[i][part], kPhoneTextCapacity);
                }
                if (part == kPhoneSubjectPart)
                {
                    return Text("Service promotion", L"Повышение по службе", buffers[i][part], kPhoneTextCapacity);
                }
                const auto bin = static_cast<std::uint8_t>(kPromotionFirstBin - i);
                const auto* definition = g_pGame->pCareer->pProgression->RankForBin(bin);
                if (!definition)
                {
                    return nullptr;
                }
                const char* rank = definition->displayName;
                const wchar_t* rankRu = definition->russianDisplayName;
                static constexpr std::size_t kVehiclesCapacity = 512;
                char vehicles[kVehiclesCapacity]{};
                static constexpr std::size_t kVehiclesRuCapacity = 512;
                wchar_t vehiclesRu[kVehiclesRuCapacity]{};
                const auto unlocked = g_pGame->pCareer->pFleet->NewlyUnlockedVehicleMask(
                    static_cast<std::uint8_t>(bin + 1u),
                    bin
                );
                for (std::size_t j = 0; j < g_pGame->pCareer->pFleet->Vehicles().size(); ++j)
                {
                    if (!(unlocked & (1u << j)))
                    {
                        continue;
                    }
                    const auto& vehicle = g_pGame->pCareer->pFleet->Vehicles()[j];
                    const auto used = std::strlen(vehicles);
                    const auto usedRu = std::wcslen(vehiclesRu);
                    std::snprintf(
                        vehicles + used,
                        sizeof(vehicles) - used,
                        "%s%s",
                        used ? ", " : "",
                        vehicle.displayName
                    );
                    std::swprintf(
                        vehiclesRu + usedRu,
                        std::size(vehiclesRu) - usedRu,
                        L"%ls%ls",
                        usedRu ? L", " : L"",
                        vehicle.russianDisplayName
                    );
                }
                const char* vehicle = unlocked ? vehicles : "No new vehicles at this stage.";
                const wchar_t* vehicleRu = unlocked ? vehiclesRu : L"На этом этапе новые автомобили не открыты.";
                char english[kPhoneTextCapacity]{};
                wchar_t russian[kPhoneTextCapacity]{};
                std::snprintf(
                    english,
                    sizeof(english),
                    "Service promotion: %s.\nVehicles unlocked: %s\nEligible service vehicles are available at the "
                    "dealer for $0.",
                    rank,
                    vehicle
                );
                std::swprintf(
                    russian,
                    kPhoneTextCapacity,
                    L"Повышение по службе: %ls.\nОткрытые автомобили: %ls\nДоступные служебные машины можно "
                    L"получить у дилера за 0.",
                    rankRu,
                    vehicleRu
                );
                return Text(english, russian, buffers[i][part], kPhoneTextCapacity);
            }
        }
    }
    return reinterpret_cast<Lookup>(languageHook.trampoline)(unused, key);
}
} // namespace

bool CPoliceGarage::Install(
    CPoliceCareerMenu& m,
    CPoliceCareerProfile& p,
    CFrontendCareer& c,
    void (*logger)(const char*)
)
{
    if (installed)
    {
        return true;
    }
    menu = &m;
    profile = &p;
    career = &c;
    logMessage = logger;
    const auto supports = [](std::uintptr_t address, const auto& signature)
    {
        auto* code = Function<const std::uint8_t*>(address);
        return g_pGame->pPlatform->pMemory->IsExecutableAddress(code) && g_pGame->pPlatform->pMemory->IsReadable(
                   code,
                   sizeof(signature)
               ) && std::memcmp(code, signature, sizeof(signature)) == 0;
    };
    if (!supports(game::address::function::EncodeFrontendText, profile::kExpectedGarageEncodeFrontendText) || !supports(
            game::address::function::AllocateCarSelectNode,
            profile::kExpectedGarageAllocateCarSelectNode
        ) || !supports(game::address::function::FreeCarSelectNode, profile::kExpectedGarageFreeCarSelectNode) || !
        supports(game::address::function::QueueSmsMessage, profile::kExpectedGarageQueueSmsMessage) || !supports(
            game::address::function::SelectCarSelectIndex,
            profile::kExpectedGarageSelectCarSelectIndex
        ))
    {
        if (logger)
        {
            logger("Police garage adapters unavailable: native dependency signature mismatch");
        }
        return false;
    }
    constexpr std::uint8_t list[] = {0x83, 0xEC, 0x0C, 0x53, 0x8B, 0xD9};
    constexpr std::uint8_t price[] = {0x8B, 0x41, 0x04, 0x83, 0xEC, 0x14};
    constexpr std::uint8_t sms[] = {0x8B, 0x44, 0x24, 0x04, 0x3D, 0x96, 0x00, 0x00, 0x00};
    constexpr std::uint8_t language[] = {0x53, 0x8B, 0x1D, 0x80, 0xCF, 0x91, 0x00};
    constexpr std::uint8_t mailbox[] = {0xBF, 0x95, 0x00, 0x00, 0x00};
    constexpr std::uint8_t extendedMailbox[] = {0xBF, 0xA4, 0x00, 0x00, 0x00};
    if (!listHook.
        Attach(
            game::address::function::BuildDealerCarList,
            reinterpret_cast<void*>(&BuildDealerList),
            list,
            sizeof(list)
        ) || !priceHook.
        Attach(game::address::function::GetDealerCarPrice, reinterpret_cast<void*>(&Price), price, sizeof(price)) || !
        smsHook.Attach(game::address::function::GetSmsMessage, reinterpret_cast<void*>(&Sms), sms, sizeof(sms)) || !
        languageHook.Attach(
            game::address::function::GetLocalizedString,
            reinterpret_cast<void*>(&Localized),
            language,
            sizeof(language)
        ) || !g_pGame->pPlatform->pPatches->Patch(
            game::address::function::MailboxMessageLimitPatch,
            mailbox,
            extendedMailbox,
            sizeof(mailbox),
            false
        ))
    {
        listHook.Restore();
        priceHook.Restore();
        smsHook.Restore();
        languageHook.Restore();
        if (logger)
        {
            logger("Police garage/dealer hooks rejected: executable signature mismatch or patch failure");
        }
        return false;
    }
    g_pGame->pFrontend->pLanguage->SetOriginalLookup(languageHook.trampoline);
    installed = true;
    if (logger)
    {
        logger("Police garage, dealer and phone-mail hooks installed");
    }
    return true;
}

bool CPoliceGarage::IsReady()
{
    return installed;
}

bool CPoliceGarage::OnNotify(void* screen, std::uint32_t message)
{
    if (!installed)
    {
        return false;
    }
    // Only the confirmed sale is destructive. Raw PAD_BUTTON0 also reaches
    // Showcase, so neither that input nor its queued request is a sale guard.
    // Native 0x007C1F45 credits cash and deletes the record before selecting
    // the next car; validate the current list immediately before that branch.
    if (Active() && !Dealer() && Package(screen) && message == game::feng_message::SellCar && !HasReplacementPoliceCar(
            screen
        ))
    {
        if (logMessage)
        {
            logMessage("Police sale blocked: no replacement service car in owned list");
        }
        if (!noticeOpen || noticeScreen != screen)
        {
            static constexpr std::size_t kTextCapacity = 256;
            char text[kTextCapacity]{};
            noticeScreen = screen;
            noticeOpen = g_pGame->pFrontend->pDialog->ShowOk(
                Package(screen),
                Text(
                    "You cannot sell your last police vehicle.",
                    L"Нельзя продать последний полицейский автомобиль.",
                    text,
                    sizeof(text)
                )
            );
        }
        return true;
    }
    if (noticeOpen && noticeScreen == screen && message == nfs::CFrontendDialog::DismissedMessage)
    {
        noticeOpen = false;
        return true;
    }
    if (noticeOpen && noticeScreen == screen && (
            message == game::feng_message::PadAccept || message == game::feng_message::ButtonPressed))
    {
        return true;
    }
    if (message == buyCancelled)
    {
        pendingKey = invalidKey;
        return true;
    }
    if (message == buyAccepted)
    {
        const auto key = pendingKey;
        pendingKey = invalidKey;
        if (!Dealer() || screen != pendingScreen || NativeProfile() != pendingProfile || profile->ActiveIdentity() !=
            pendingIdentity || SelectedKey(screen) != key)
        {
            return true;
        }
        menu->RefreshActiveProfile();
        if (!Dealer() || profile->ActiveIdentity() != pendingIdentity)
        {
            return true;
        }
        const auto index = CFrontendCareer::PoliceVehicleIndex(key);
        const auto state = profile->State();
        if (index >= kPoliceFleetVehicleCount || !g_pGame->pCareer->pFleet->IsUnlocked(
                state.ServiceBin(),
                g_pGame->pCareer->pFleet->Vehicles()[index]
            ))
        {
            return true;
        }
        const auto result = career->IssueUnlockedPoliceFleet(
            state.ServiceBin(),
            state.nSelectedServiceCar,
            state.nSelectedRacerCar,
            index
        );
        profile->SynchronizeSelectedCars(result.racerCar, result.serviceCar);
        static constexpr std::size_t kTextCapacity = 256;
        char text[kTextCapacity]{};
        const bool acquired = !result.profileUnavailable && (
                                  (result.issuedVehicleMask | result.existingVehicleMask) & (1u << index));
        noticeScreen = screen;
        noticeOpen = g_pGame->pFrontend->pDialog->ShowOk(
            Package(screen),
            acquired
                ? Text(
                    "Vehicle added to your garage. Price: $0.",
                    L"Автомобиль доступен в вашем гараже. Стоимость: 0.",
                    text,
                    sizeof(text)
                )
                : Text(
                    "The vehicle could not be acquired. Check garage capacity.",
                    L"Не удалось получить автомобиль. Проверьте наличие места в гараже.",
                    text,
                    sizeof(text)
                )
        );
        OnRefresh(screen);
        return true;
    }
    if (!Dealer() || !Package(screen))
    {
        return false;
    }
    // Never forward native purchase confirmation responses: they call
    // CreateNewCareerCar and debit the racer's cash independently of UI locks.
    if (message == game::feng_message::CarSelectPrevious || message == game::feng_message::CarSelectNext)
    {
        return true;
    }
    if (message != game::feng_message::PadAccept && message != game::feng_message::ButtonPressed)
    {
        return false;
    }
    if (pendingKey != invalidKey)
    {
        return true;
    }
    const auto key = SelectedKey(screen);
    const auto index = CFrontendCareer::PoliceVehicleIndex(key);
    static constexpr std::size_t kTextCapacity = 256;
    char text[kTextCapacity]{};
    if (index >= kPoliceFleetVehicleCount || !g_pGame->pCareer->pFleet->IsUnlocked(
            profile->State().ServiceBin(),
            g_pGame->pCareer->pFleet->Vehicles()[index]
        ))
    {
        noticeScreen = screen;
        noticeOpen = g_pGame->pFrontend->pDialog->ShowOk(
            Package(screen),
            Text(
                "This vehicle requires a service promotion.",
                L"Для получения этого автомобиля необходимо повышение по службе.",
                text,
                sizeof(text)
            )
        );
        return true;
    }
    pendingScreen = screen;
    pendingProfile = NativeProfile();
    pendingIdentity = profile->ActiveIdentity();
    pendingKey = key;
    if (!g_pGame->pFrontend->pDialog->ShowYesNo(
        Package(screen),
        Text("Acquire this service vehicle for $0?", L"Получить этот служебный автомобиль за 0?", text, sizeof(text)),
        buyAccepted,
        buyCancelled
    ))
    {
        pendingKey = invalidKey;
    }
    return true;
}

void CPoliceGarage::PrepareRefresh(void* screen)
{
    if (!installed || !Active() || !Package(screen) || !g_pGame->pPlatform->pMemory->IsReadable(
            screen,
            game::layout::CarSelectSelectedNodeExtent
        ))
    {
        return;
    }
    const auto index = CFrontendCareer::PoliceVehicleIndex(SelectedKey(screen));
    if (index >= kPoliceFleetVehicleCount)
    {
        return;
    }
    auto* node = Field<void*>(screen, game::layout::CarSelectSelectedNode);
    if (!g_pGame->pPlatform->pMemory->IsReadable(node, game::layout::CarSelectNodeSize))
    {
        return;
    }
    // UIQRCarSelect::Refresh reads node+0x0C at 0x7ADD3A before choosing
    // the Blacklist unlock message. Service cars use service ranks instead.
    Field<std::uint8_t>(node, game::layout::CarSelectNodeLocked) = !g_pGame->pCareer->pFleet->IsUnlocked(
        profile->State().ServiceBin(),
        g_pGame->pCareer->pFleet->Vehicles()[index]
    );
}

void CPoliceGarage::OnRefresh(void* screen)
{
    if (!installed)
    {
        return;
    }
    const char* packageName = Package(screen);
    if (!packageName)
    {
        return;
    }
    if (!Active())
    {
        return;
    }
    PresentVehicleArrests(SelectedKey(screen));
    if (noticeScreen != screen)
    {
        noticeOpen = false;
    }
    if (pendingKey != invalidKey && (pendingScreen != screen || NativeProfile() != pendingProfile))
    {
        pendingKey = invalidKey;
    }
    auto package = g_pGame->pFrontend->GetPackage(packageName);
    if (Dealer())
    {
        package.SetLiteralTextNode(game::garage_widget::DealerPrice, "0");
    }
    const auto index = CFrontendCareer::PoliceVehicleIndex(SelectedKey(screen));
    if (index < kPoliceFleetVehicleCount)
    {
        const bool locked = !g_pGame->pCareer->pFleet->IsUnlocked(
            profile->State().ServiceBin(),
            g_pGame->pCareer->pFleet->Vehicles()[index]
        );
        char text[256]{};
        package.SetLiteralTextNode(
            game::garage_widget::DealerUnlockText,
            locked
                ? Text(
                    "Unlocks after a service promotion",
                    L"Открывается после повышения по службе",
                    text,
                    sizeof(text)
                )
                : ""
        );
    }
}

void CPoliceGarage::DeliverPromotionMail()
{
    if (!installed || !Active())
    {
        return;
    }
    static DWORD lastAttempt = 0u;
    const DWORD now = GetTickCount();
    if (now - lastAttempt < kPhoneDeliveryRetryMs)
    {
        return;
    }
    lastAttempt = now;
    auto** context = Function<void**>(game::address::global::SmsContext);
    if (!g_pGame->pPlatform->pMemory->IsReadable(context) || !*context || !NativeProfile())
    {
        return;
    }
    using QueueMessage = void(CPA_THISCALL*)(void*, unsigned);
    const auto queueMessage = Function<QueueMessage>(game::address::function::QueueSmsMessage);
    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<void*>(queueMessage)))
    {
        return;
    }
    const auto before = profile->State().promotionMessages;
    for (unsigned i = 0; i < kPromotionMessageCount; ++i)
    {
        if (before[i].flags != kPhoneMessagePending)
        {
            continue;
        }
        auto* message = profile->PromotionMessage(i);
        if (!message || message->flags != kPhoneMessagePending)
        {
            continue;
        }
        message->flags = 0u;
        // Use the native queued delivery path (stock caller 6202C9h), not
        // 5DDD20h's immediate inbox/ECellCall path. 5EDFE0h waits until the
        // phone can notify, then 5EC160h sets inbox flags and 631420h opens
        // the notification. The context owns the queue at +2A4h and removes
        // duplicate IDs, so retrying while delivery is deferred is safe.
        queueMessage(*context, kFirstPromotionMessageId + i);
        // Keep pending mail durable until the native queue actually delivers
        // it. If a world transition drops the queue, the next HUD requeues it.
        if (message->flags == 0u)
        {
            message->flags = kPhoneMessagePending;
        }
        profile->FlushActive();
    }
    // Native phone controls change flags through SMSDatum pointers. Persist
    // those changes after returning to the HUD, even without a native save.
    static std::uint32_t lastIdentity = 0u;
    static std::array<CPoliceCareerProfile::SPhoneMessage, kPromotionMessageCount> lastMessages{};
    const auto identity = profile->ActiveIdentity();
    const auto messages = profile->State().promotionMessages;
    if (identity != lastIdentity || std::memcmp(messages.data(), lastMessages.data(), sizeof(messages)))
    {
        if (profile->FlushActive())
        {
            lastIdentity = identity;
            lastMessages = messages;
        }
    }
}

std::uint32_t CPoliceGarage::RecordCurrentVehicleArrest(float heat)
{
    if (!installed || !Active())
    {
        return 0u;
    }
    auto* nativeProfile = NativeProfile();
    auto key = invalidKey;
    if (g_pGame->pPlatform->pMemory->IsReadable(
        nativeProfile,
        game::layout::UserProfileCurrentCar + sizeof(std::uint32_t)
    ))
    {
        key = Field<std::uint32_t>(nativeProfile, game::layout::UserProfileCurrentCar);
        if (CFrontendCareer::PoliceVehicleIndex(key) >= kPoliceFleetVehicleCount)
        {
            key = invalidKey;
        }
    }
    // XP belongs to the player even if the current owned-car key is unavailable.
    return profile->RecordVehicleArrest(key, heat);
}

void CPoliceGarage::OnPackageReady(const char* packageName)
{
    if (!packageName || lstrcmpiA(packageName, "Car_Select.fng") != 0)
    {
        return;
    }
    auto* nativeProfile = NativeProfile();
    if (!g_pGame->pPlatform->pMemory->IsReadable(
        nativeProfile,
        game::layout::UserProfileCurrentCar + sizeof(std::uint32_t)
    ))
    {
        return;
    }
    PresentVehicleArrests(Field<std::uint32_t>(nativeProfile, game::layout::UserProfileCurrentCar));
}

void CPoliceGarage::PresentVehicleArrests(std::uint32_t key)
{
    if (!installed || !Active() || Dealer())
    {
        return;
    }
    auto package = g_pGame->pFrontend->GetPackage("Car_Select.fng");
    if (!package.IsLoaded())
    {
        return;
    }
    package.SetObjectVisible(game::garage_widget::HeatGroup, false);    // Heat group.
    package.SetObjectVisible(game::garage_widget::ImpoundGroup, false); // Tow truck and impound crosses.
    // Garage Bounty/Fines nodes are distinct from the dealer Funds/Cost
    // nodes. Native garage refresh writes these at 0x007AE218..0x007AE2B0.
    package.SetObjectVisible(game::garage_widget::FinesLabel, false);   // Fines Due label.
    package.SetObjectVisible(game::garage_widget::FinesValue, false);   // Fines Due value.
    static constexpr std::size_t kLabelCapacity = 128;
    char label[kLabelCapacity]{};
    static constexpr std::size_t kCountCapacity = 24;
    char count[kCountCapacity]{};
    std::snprintf(count, sizeof(count), "%lu", static_cast<unsigned long>(profile->VehicleArrests(key)));
    package.SetLiteralTextNode(game::garage_widget::BountyLabel, Text("Arrests:", L"Аресты:", label, sizeof(label)));
    package.SetLiteralTextNode(game::garage_widget::BountyValue, count);
}
} // namespace cpa::career
