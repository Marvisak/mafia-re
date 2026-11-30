// The vehicles' physics (PS2 C_Vehicle_kernel.cpp; the PC's file is most likely the one at 0x4df9a0-0x4eac6c,
// docs/game-files.md, which starts with Tick and Update, as PS2's). Nothing written yet: the stubs of the functions
// written code calls.

#include "vehicles/C_Vehicle.h"

#include "stub.h"

// STUB: GAME 0x4df9a0
void C_Vehicle::Tick(uint time)
{
    StubLog("C_Vehicle::Tick", this);
}

// STUB: GAME 0x4e0a70
void C_Vehicle::Update(uint time)
{
    StubLog("C_Vehicle::Update", this);
}

// STUB: GAME 0x4e1830
float C_Vehicle::ComputeMoment(float rpm, float throttle)
{
    StubLog("C_Vehicle::ComputeMoment", this);
    return 0.0f;
}
