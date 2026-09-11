#pragma once

#include "nfs/mw05/types.hpp"

namespace cpa::nfs
{
class IVehicleView;

// Non-owning view over the target-specific IPerpetrator secondary interface.
// Heat is authoritative here; GRacerInfo::mSavedHeatLevel is only a snapshot.
class IPerpetratorView final
{
public:
    using NativeType = NFSPluginSDK::MW05::IPerpetrator;
    IPerpetratorView();
    explicit IPerpetratorView(void* pNativePerpetrator);

    static IPerpetratorView Find(const IVehicleView& vehicle);

    bool IsValid() const;
    NativeType* GetNativeObject() const;
    float GetHeat() const;
    bool SetHeat(float fHeat) const;
    void* GetEscalationProfile() const;
    void* GetLevelProfile() const;
    void* GetSupportProfile() const;
    bool HasPursuitProfiles() const;

private:
    NativeType* m_pNativePerpetrator = nullptr;
};
} // namespace cpa::nfs
