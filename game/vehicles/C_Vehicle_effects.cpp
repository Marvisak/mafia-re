// The vehicles' effects (PS2 C_Vehicle_effects.cpp; the PC's file is most likely the one at 0x4d34b0-0x4df99c,
// docs/game-files.md, whose functions C_Vehicle.cpp calls are at PS2's places: the skid marks, the deformation and the
// damage, the axles, the doors, the windows, the lights and the wheels' turning). Nothing written yet: the stubs of the
// functions written code calls.

#include "vehicles/C_Vehicle.h"

#include "stub.h"

// STUB: GAME 0x4d4c90
void C_Vehicle::SlaifEnd(int wheel)
{
    StubLog("C_Vehicle::SlaifEnd", this, wheel);
}

// STUB: GAME 0x4d4d30
void C_Vehicle::PrepareDeformZone()
{
    StubLog("C_Vehicle::PrepareDeformZone", this);
}

// STUB: GAME 0x4d5150
void C_Vehicle::InitDeformGlassTexture(const char *a, const char *b)
{
    StubLog("C_Vehicle::InitDeformGlassTexture", this, a, b);
}

// STUB: GAME 0x4d51f0
void C_Vehicle::InitDeform(bool unknown)
{
    StubLog("C_Vehicle::InitDeform", this, unknown);
}

// STUB: GAME 0x4d54e0
void C_Vehicle::InitDamage()
{
    StubLog("C_Vehicle::InitDamage", this);
}

// STUB: GAME 0x4d5610
void C_Vehicle::Deform(const S_vector &pos, const S_vector &dir, float f1, float f2, uint flags, const S_vector *p)
{
    StubLog("C_Vehicle::Deform", this, &pos, &dir, p);
}

// STUB: GAME 0x4d6670
void C_Vehicle::unknown_4d6670(int zone, const S_vector &dir)
{
    StubLog("C_Vehicle::unknown_4d6670", this, &dir);
}

// STUB: GAME 0x4d6720
void C_Vehicle::DamageVehicle(float damage)
{
    StubLog("C_Vehicle::DamageVehicle", this);
}

// STUB: GAME 0x4d6840
void C_Vehicle::UpdateAxis()
{
    StubLog("C_Vehicle::UpdateAxis", this);
}

// STUB: GAME 0x4d7750
void C_Vehicle::DoDoors(float time)
{
    StubLog("C_Vehicle::DoDoors", this);
}

// STUB: GAME 0x4d7a80
void C_Vehicle::OpenWindow(int seat, bool open)
{
    StubLog("C_Vehicle::OpenWindow", this);
}

// STUB: GAME 0x4d7c80
bool C_Vehicle::IsWindowOpen(int seat)
{
    StubLog("C_Vehicle::IsWindowOpen", this);
    return false;
}

// STUB: GAME 0x4d7cd0
void C_Vehicle::DoLights(float time)
{
    StubLog("C_Vehicle::DoLights", this);
}

// STUB: GAME 0x4de020
void C_Vehicle::UpdateRotationWheels(float time)
{
    StubLog("C_Vehicle::UpdateRotationWheels", this);
}
