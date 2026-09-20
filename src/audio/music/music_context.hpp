#pragma once
namespace cpa::nfs
{
// Partial borrowed native music context. Identity is opaque and must be
// resolved through AudioManager again before accessing a retained context.
class MusicContextView final
{
public:
    explicit MusicContextView(
    void* object = nullptr) :
        m_object(object)
    {
    }
    void* GetIdentity() const
    {
        return m_object;
    }
    bool ReadPursuitReferences(int& count) const;
    bool SetPursuitReferences(int count) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
