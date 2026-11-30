// The vehicles' sounds (PS2 C_Vehicle_sounds.cpp; the PC's file is the one at 0x4eac70-0x4efb3c, docs/game-files.md,
// whose functions follow PS2's from InitSounds to SoundOff, then OpenSnd and SoundInit). Written so far: the sounds'
// volume, which the profiles set, and OpenSnd, the class's virtual function; stubs of the sectors' sounds, which
// InternMissionInit calls, and of those C_Vehicle.cpp calls.

#include "vehicles/C_Vehicle.h"
#include "I3D_cache.h"
#include "stub.h"

// GLOBAL: GAME 0x634b00
float C_Vehicle::sound_volume = 1.0f;

// STUB: GAME 0x4eac70
void C_Vehicle::InitSounds(S_CARINIT *init)
{
    StubLog("C_Vehicle::InitSounds", this, init);
}

// STUB: GAME 0x4eb110
void C_Vehicle::AddSoundsToSectors()
{
    StubLog("C_Vehicle::AddSoundsToSectors");
}

// STUB: GAME 0x4eb5e0
void C_Vehicle::DeleteSoundsFromSectors()
{
    StubLog("C_Vehicle::DeleteSoundsFromSectors");
}

// STUB: GAME 0x4ebab0
void C_Vehicle::EngineSnd(bool on)
{
    StubLog("C_Vehicle::EngineSnd", this, on);
}

// STUB: GAME 0x4ed9b0
void C_Vehicle::EngineSndNFS()
{
    StubLog("C_Vehicle::EngineSndNFS", this);
}

// STUB: GAME 0x4edbe0
void C_Vehicle::TyreBreakSnd(int wheel)
{
    StubLog("C_Vehicle::TyreBreakSnd", this);
}

// STUB: GAME 0x4eec80
void C_Vehicle::SoundOff()
{
    StubLog("C_Vehicle::SoundOff", this);
}

// After SoundOff (0x4eec80), before OpenSnd
// FUNCTION: GAME 0x4ef0d0
void C_Vehicle::SetSoundVolume(float volume)
{
    sound_volume = volume;
}

// The PC's only passes the call on to the sound cache (PS2's is 1156 bytes long)
// FUNCTION: GAME 0x4ef0e0
LS3D_RESULT C_Vehicle::OpenSnd(I3D_sound *snd, const char *name, uint flags)
{
    return sound_cache.Open(snd, name, flags, NULL, NULL, NULL);
}

// STUB: GAME 0x4ef530
void C_Vehicle::ReleaseSounds()
{
    StubLog("C_Vehicle::ReleaseSounds", this);
}
