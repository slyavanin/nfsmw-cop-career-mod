#pragma once
#include "nfs/mw05/types.hpp"
#include <cstddef>
#include <cstdint>
namespace cpa::nfs
{
// Borrowed Speech::SoundAI primary and its secondary Sim::IActivity.
class SoundAIView final
{
public:
    explicit SoundAIView(
    void* object = nullptr) :
        m_object(object)
    {
    }
    static SoundAIView FromActivity(native::IActivity* activity);
    static bool IsSupportedActivity(native::IActivity* activity);
    bool IsValid() const;
    void* GetNativeObject() const
    {
        return IsValid() ? m_object : nullptr;
    }
    native::IActivity* GetActivity() const;

private:
    void* m_object;
};
class EAXCopView final
{
public:
    explicit EAXCopView(
    void* object) :
        m_object(object)
    {
    }
    bool IsValid() const;
    std::uintptr_t GetMethodAddress(std::size_t slot) const;
    bool SetupBullhorn() const;

private:
    void* m_object;
};
} // namespace cpa::nfs
