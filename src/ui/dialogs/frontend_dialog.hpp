#pragma once

#include "ui/frontend/frontend_listener.hpp"
#include "platform/mw05/types.hpp"
#include <cstdint>
#include <functional>
#include <string>

namespace cpa::nfs
{
// Runs on the frontend thread. sender is borrowed for this callback only.
using DialogCallback = std::function<void(void* sender)>;
struct DialogDescription
{
    std::string id;
    std::string ownerPackage;
    std::string text;
    DialogCallback onDismiss;
    // Cleanup only: owner disappeared/restarted; never perform the confirmed action.
    std::function<void()> onInvalidated;
};
struct OkDialog : DialogDescription
{
    DialogCallback onOk;
};
struct YesNoDialog : DialogDescription
{
    DialogCallback onYes;
    DialogCallback onNo;
};

// Owns one modal request and copies descriptions/callbacks. Captured receivers
// must outlive the request. Native response tokens never escape this adapter.
// The owner screen's Notify must forward messages to HandleResponse before
// stock processing and return immediately when it reports a consumed response.
// Button/dismiss callbacks are required; supply an explicit no-op for notices.
class CFrontendDialog final : public IFrontendListener
{
public:
    struct DialogRequest
    {
        std::uint32_t id = 0;
        // Acceptance is not proof that the native window became visible.
        bool IsAccepted() const { return id != 0; }
    };
    bool IsSupported();
    DialogRequest ShowOk(const OkDialog& dialog);
    DialogRequest ShowYesNo(const YesNoDialog& dialog);
    bool HandleResponse(const char* ownerPackage, void* sender, std::uint32_t message);
    void OnFrontendPackageStarting(const char* name) override;
    void OnFrontendPackageReady(const char* name) override;
    void OnFrontendStartupCompleted() override;

private:
    static std::uint32_t CreateOkDialog(const char* ownerPackage, const char* text,
                                      std::uint32_t okResponse, std::uint32_t dismissResponse);
    static std::uint32_t CreateYesNoDialog(const char* ownerPackage, const char* text,
                                         std::uint32_t yesResponse, std::uint32_t noResponse,
                                         std::uint32_t dismissResponse);
    bool Prepare(const DialogDescription& dialog, DialogCallback yes, DialogCallback no);
    bool IsOwnerCurrent() const;
    void Invalidate();
    DialogRequest CompleteRequest(std::uint32_t request);
    struct Pending
    {
        DialogDescription description;
        DialogCallback yes, no;
        native::FEPackage* owner = nullptr;
        std::uint32_t request = 0;
        std::uint32_t yesResponse = 0, noResponse = 0, dismissResponse = 0;
    } m_pending;
    std::uint32_t m_responseSerial = 0;
};
} // namespace cpa::nfs
