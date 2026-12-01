// The humans' movement towards a place (PS2 C_movement.cpp; the PC's file is the one at 0x446030-0x446f1c,
// docs/game-files.md), which the AI's entities call. Not written yet: both functions are stubs.

#include "actors/C_movement.h"

#include "stub.h"

// STUB: GAME 0x446030
bool HumanLookTo(C_human *human, const S_vector &pos, uint time, bool unknown, bool unknown2)
{
    StubLog("HumanLookTo");
    return false;
}

// STUB: GAME 0x446470
bool HumanMoveTo(C_human *human, S_vector &pos, uint time, bool run, uint unknown, bool unknown2, bool unknown3)
{
    StubLog("HumanMoveTo");
    return false;
}
