#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
// Simulation activity is unrelated to career GActivity/script events.
// Objects and intrusive nodes are borrowed for the current callback only.
class AttachableView final
{
public:
    static bool IsUsableObject(native::SimInterface* object);
    static AttachableView Resolve(native::SimInterface* object);
    native::SimAttachable* GetNativeObject() const
    {
        return m_object;
    }

private:
    explicit AttachableView(
    native::SimAttachable* object) :
        m_object(object)
    {
    }
    native::SimAttachable* m_object;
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
    bool Attach(native::SimInterface* object) const;
    bool Detach(native::SimInterface* object) const;

private:
    native::IActivity* m_activity;
};
} // namespace cpa::nfs
