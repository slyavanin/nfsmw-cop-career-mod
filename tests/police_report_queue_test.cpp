#include "audio/speech/police_report_queue.hpp"
#include <cassert>
#include <cstdint>
#include <cstdio>

using cpa::PoliceReportQueue;
using cpa::nfs::PoliceSpeechEvent;

int main()
{
    PoliceReportQueue queue;
    // Busy opening: description precedes chatter, but emergencies precede both.
    queue.Push(PoliceSpeechEvent::Direction, 0, 0, 100, 5000);
    queue.Push(PoliceSpeechEvent::BackupArrived, 0, 0, 100, 8000);
    queue.Push(PoliceSpeechEvent::VehicleDescription, 0, 0, 100, 0);
    queue.Push(PoliceSpeechEvent::UnitDisabled, 1, 0, 100, 12000);
    assert(queue.GetNext(100, false)->event == PoliceSpeechEvent::UnitDisabled);
    queue.Cancel(PoliceSpeechEvent::UnitDisabled);
    assert(queue.GetNext(100, false)->event == PoliceSpeechEvent::VehicleDescription);

    // Lost sight: old observations are discarded, description survives cooldown.
    assert(queue.GetNext(200, true) == nullptr);
    assert(queue.GetNext(20000, false)->event == PoliceSpeechEvent::VehicleDescription);
    queue.Cancel(PoliceSpeechEvent::VehicleDescription);
    assert(queue.GetNext(20000, false) == nullptr);

    // A fresh native event after expiry must get a new delivery window.
    queue.Push(PoliceSpeechEvent::Spin, 3, 0, 100, 500);
    queue.Push(PoliceSpeechEvent::Spin, 3, 0, 700, 500);
    assert(queue.GetNext(800, false));
    queue.Push(PoliceSpeechEvent::Spin, 3, 0, 1100, 500);
    assert(queue.GetNext(1200, false) == nullptr); // repeated calls do not extend it

    // GetTickCount wraps: zero is a valid finite expiry, not infinity.
    queue.Push(PoliceSpeechEvent::Spin, 3, 0, UINT32_MAX - 499, 500);
    assert(queue.GetNext(UINT32_MAX, false));
    assert(queue.GetNext(0, false) == nullptr);
    queue.Push(PoliceSpeechEvent::VehicleDescription, 0, 0, UINT32_MAX, 0);
    assert(queue.GetNext(1, false));

    // Target/world handoff cancels even mandatory undelivered descriptions.
    queue.Clear();
    assert(queue.GetNext(2, false) == nullptr);
    for (unsigned i = 0; i < 32; ++i)
        assert(queue.Push(PoliceSpeechEvent::Spin, i, 0, 10, 5000));
    assert(queue.Push(PoliceSpeechEvent::UnitDisabled, 1, 0, 10, 12000));
    assert(queue.GetNext(10, false)->event == PoliceSpeechEvent::UnitDisabled);
    assert(!queue.Push(PoliceSpeechEvent::Direction, 0, 0, 10, 5000));
    assert(!queue.Push(PoliceSpeechEvent::Count, 0, 0, 10, 5000));
    std::puts("Police report queue scenarios passed");
}
