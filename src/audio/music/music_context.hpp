#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
// Partial borrowed native music context. Identity is opaque and must be
// resolved through AudioManager again before accessing a retained context.
class MusicContextView final
{
public:
    explicit MusicContextView(
    native::MusicContext* object = nullptr) :
        m_object(object)
    {
    }
    native::MusicContext* GetIdentity() const
    {
        return m_object;
    }
    bool ReadPursuitReferences(int& count) const;
    bool SetPursuitReferences(int count) const;

private:
    native::MusicContext* m_object;
};
} // namespace cpa::nfs
