#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
// Simulation activity is unrelated to career GActivity/script events.
// Objects and intrusive nodes are borrowed for the current callback only.
class AttachableView final
{
public:
    static bool IsUsableObject(void* object);
    static AttachableView Resolve(void* object);
    void* GetNativeObject() const
    {
        return m_object;
    }

private:
    explicit AttachableView(
    void* object) :
        m_object(object)
    {
    }
    void* m_object;
};
class SimActivityView final
{
public:
    explicit SimActivityView(
    native::IActivity* activity) :
        m_activity(activity)
    {
    }
    bool Contains(AttachableView object) const;
    bool Attach(void* object) const;
    bool Detach(void* object) const;

private:
    native::IActivity* m_activity;
};
} // namespace cpa::nfs
