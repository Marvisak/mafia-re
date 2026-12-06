// The races' optimal path (PS2 C_racing_optimal_path.cpp, after C_pumper.cpp as the names sort; the PC's file is the
// one at 0x481930-0x48268c, docs/game-files.md): C_racing's segments of the circuit, which the opponents drive along
// and the race times by. Not written yet: stubs of what racing.cpp calls.

#include "ui/racing.h"

#include "stub.h"

// STUB: GAME 0x481930
C_racing_osegment::C_racing_osegment()
{
    StubLog("C_racing_osegment::C_racing_osegment");
}

// STUB: GAME 0x481950
void C_racing::TickSegments(uint time, const S_vector &pos, const S_vector &move, float speed)
{
    StubLog("C_racing::TickSegments");
}

// STUB: GAME 0x481b80
void C_racing::CreateSegments()
{
    StubLog("C_racing::CreateSegments");
}

// STUB: GAME 0x481e70
void C_racing::SaveSegments()
{
    StubLog("C_racing::SaveSegments");
}

// STUB: GAME 0x482030
bool C_racing::LoadSegments(bool load)
{
    StubLog("C_racing::LoadSegments");
    return false;
}

// STUB: GAME 0x482250
void C_racing::ClearSegments()
{
    StubLog("C_racing::ClearSegments");
}

// STUB: GAME 0x4822b0
uint C_racing::GetSegmentIdFromCarId()
{
    StubLog("C_racing::GetSegmentIdFromCarId");
    return 0;
}

// STUB: GAME 0x482460
uint C_racing::GetSegmentTotalTime(uint segment)
{
    StubLog("C_racing::GetSegmentTotalTime");
    return 0;
}
