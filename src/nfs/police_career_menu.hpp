#pragma once

#include <array>
#include <cstdint>

#include "core/calling_conventions.hpp"

namespace cpa::nfs
{

class CPoliceCareerMenu final
{
public:
    using TLog = void(*)(const char* szMessage);
    using TEnsureIconResource = bool(*)();

    bool Install(
        TLog pLog,
        TEnsureIconResource pEnsureIconResource = nullptr);
    bool PrepareMainMenuPackage(
        void* pPackage, std::uint32_t nOptionIndex);
    bool PrepareNextMainMenuPackageSlot(void* pPackage);
    void OnIconResourceReady();
    bool IsInstalled() const { return m_bInstalled; }
    bool HasPoliceCareerIntent() const { return m_bPoliceCareerIntent; }

private:
    using TScreenFactory = void*(CPA_CDECL*)(void* pConstructorData);
    using TOptionReact = std::uint32_t(CPA_THISCALL*)(
        void* pOption, const char* szPackageName,
        std::uint32_t nMessage, void* pObject,
        std::uint32_t nParam1, std::uint32_t nParam2);
    using TScreenNotify = void(CPA_THISCALL*)(
        void* pScreen, std::uint32_t nMessage,
        void* pObject, std::uint32_t nParam1,
        std::uint32_t nParam2);
    using TScreenRefresh = void(CPA_THISCALL*)(void* pScreen);
    using TControllerTick = void(CPA_THISCALL*)(void* pController);
    using TBuildOptions = void(CPA_THISCALL*)(void* pScreen);
    using TGetLastButton = bool(CPA_CDECL*)(void* pPackage);

    static void* CPA_CDECL CreateMainMenu(void* pConstructorData);
    static std::uint32_t CPA_FASTCALL ReactPoliceCareer(
        void* pOption, void* pEdx, const char* szPackageName,
        std::uint32_t nMessage, void* pObject,
        std::uint32_t nParam1, std::uint32_t nParam2);
    static void CPA_FASTCALL NotifyMainMenu(
        void* pScreen, void* pEdx, std::uint32_t nMessage,
        void* pObject, std::uint32_t nParam1,
        std::uint32_t nParam2);
    static void CPA_FASTCALL RefreshMainMenu(
        void* pScreen, void* pEdx);
    static void CPA_FASTCALL TickMainMenuController(
        void* pController, void* pEdx);
    static void CPA_FASTCALL BuildMainMenuOptions(
        void* pScreen, void* pEdx);
    static bool CPA_CDECL FinalizeMainMenuOptions(
        void* pPackage);

    void* OnCreateMainMenu(void* pConstructorData);
    std::uint32_t OnPoliceCareerReact(
        void* pOption, const char* szPackageName,
        std::uint32_t nMessage, void* pObject,
        std::uint32_t nParam1, std::uint32_t nParam2);
    void OnMainMenuNotify(
        void* pScreen, std::uint32_t nMessage,
        void* pObject, std::uint32_t nParam1,
        std::uint32_t nParam2);
    void OnMainMenuRefresh(void* pScreen);
    void OnMainMenuControllerTick(void* pController);
    void OnBuildMainMenuOptions(void* pScreen);
    bool OnBeforeMainMenuFinalize(
        void* pScreen, const char* szPackageName);
    bool PrepareActiveMainMenuPackage(
        std::uint32_t nOptionIndex);
    bool AddPoliceCareerOption(
        void* pScreen, std::uint32_t nOptionIndex);
    bool IsPoliceCareerOption(void* pOption) const;
    void RefreshPoliceCareerPresentation(void* pScreen);
    bool ReplaceMainMenuVTable(void* pScreen);
    bool InstallNativeBuildHooks();
    bool ActivatePoliceCareerRoute(
        void* pOption, const char* szPackageName,
        void* pObject, std::uint32_t nParam1,
        std::uint32_t nParam2);
    bool SwitchToCareerSubMenu();
    void Log(const char* szMessage) const;

    static CPoliceCareerMenu* s_pInstance;

    TLog m_pLog = nullptr;
    TEnsureIconResource m_pEnsureIconResource = nullptr;
    TScreenFactory m_pPreviousFactory = nullptr;
    TScreenNotify m_pPreviousNotify = nullptr;
    TScreenRefresh m_pPreviousRefresh = nullptr;
    TControllerTick m_pPreviousControllerTick = nullptr;
    TBuildOptions m_pPreviousBuildOptions = nullptr;
    TGetLastButton m_pPreviousGetLastButton = nullptr;
    void* m_pPoliceCareerOption = nullptr;
    void* m_pActiveMainMenuScreen = nullptr;
    void* m_pBuildingMainMenuScreen = nullptr;
    std::array<void*, 2> m_optionVTable{};
    std::array<void*, 5> m_mainMenuVTable{};
    std::array<void*, 17> m_controllerVTable{};
    bool m_bInstalled = false;
    bool m_bPoliceCareerIntent = false;
    bool m_bCareerSwitchPending = false;
    bool m_bPolicePresentationLogged = false;
    bool m_bPoliceTextureResolved = false;
    bool m_bPoliceTextureUnavailableLogged = false;
    std::uint32_t m_nPoliceTextureResolvePolls = 0u;
};

} // namespace cpa::nfs
