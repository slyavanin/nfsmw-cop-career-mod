#pragma once

namespace cpa::nfs
{

class CIVehicle;

// Non-owning view over the target-specific IPerpetrator secondary interface.
// Heat is authoritative here; GRacerInfo::mSavedHeatLevel is only a snapshot.
class CPerpetrator final
{
public:
    CPerpetrator();
    explicit CPerpetrator(void* pNativePerpetrator);

    static CPerpetrator Find(const CIVehicle& vehicle);

    bool IsValid() const;
    void* GetNativeObject() const;
    float GetHeat() const;
    bool SetHeat(float fHeat) const;
    void* GetEscalationProfile() const;
    void* GetLevelProfile() const;
    void* GetSupportProfile() const;
    bool HasPursuitProfiles() const;

private:
    void* m_pNativePerpetrator = nullptr;
};

} // namespace cpa::nfs
