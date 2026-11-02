// Compile-time boundary check: built with sdk/ as the only project include root,
// so any mod include or missing self-containment in the SDK fails this target.
#include <NFSMWSDK/Game.MW05/MW05.h>

int main()
{
    return sizeof(NFSMWSDK::MW05::ActionData) == 0x0C ? 0 : 1;
}
