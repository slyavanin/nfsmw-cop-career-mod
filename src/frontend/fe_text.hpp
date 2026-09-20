#pragma once
#include <cstdint>
namespace cpa::nfs
{
// Non-owning wrapper over a type-2 FEng text object. The node remains owned by
// its active .fng package and must be reacquired after every HUD transition.
class CFEText final
{
public:
    CFEText() = default;
    explicit CFEText(void* pNativeText);

    bool IsValid() const;
    void* GetNativeObject() const;
    bool IsVisible() const;
    bool GetCenter(float& fX, float& fY) const;
    bool SetCenter(float fX, float fY) const;
    static bool SetNamedText(const char* package, std::uint32_t hash, const char* text);
    bool SetText(const char* szText) const;
    bool SetVisible(bool bVisible) const;

private:
    void* m_pNativeText = nullptr;
};

} // namespace cpa::nfs
