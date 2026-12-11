// PS2's C_actor_shot (PS2 C_actor_shot.cpp; the PC's file is the one at 0x566f40-0x5674ec, docs/game-files.md),
// which starts with the constructor: a frame that shoots a weapon for the scripts and the cutscenes. Its
// AddToCutscene and PlayRecord are among C_actor.cpp's functions.

#include "actors/C_actor_shot.h"

#include "g_material.h"
#include "mission/C_effects.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "tools.h"

#include <stdlib.h>

// FUNCTION: GAME 0x566f40
C_actor_shot::C_actor_shot()
{
    type = ACTOR_ACTOR_SHOT;
}

// Declared, empty: it stores the vtable again before the base's
// FUNCTION: GAME 0x566f80
C_actor_shot::~C_actor_shot()
{
}

// No records: the origin. The same code as C_dyn_object's, which the linker kept
// FUNCTION: GAME 0x41bae0 FOLDED
S_vector C_actor_shot::GetRecordPos(int time)
{
    return S_vector(0.0f, 0.0f, 0.0f);
}

// No records: a zero quaternion, the same code as C_dyn_object's, which the linker kept
// FUNCTION: GAME 0x41bb00 FOLDED
S_quat C_actor_shot::GetRecordRot(int time)
{
    return S_quat(0.0f, 0.0f, 0.0f, 0.0f);
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_actor_shot::AI(uint time)
{
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_actor_shot::NetDirect(uint time)
{
}

// FUNCTION: GAME 0x566f90
bool C_actor_shot::Init(I3D_frame *frm)
{
    if (!frm)
        return false;
    if (!C_actor::Init(frm))
        return false;
    particle = -1;
    return true;
}

// While the shooting is on (a record's, or the mission's) and the shot's time is up (summed from the weapon's fire
// steps but the reload's): the sound started over (or on), a light at the frame, and a shot along the frame's
// direction or, for a weapon that doesn't shoot, its muzzle's particle
// FUNCTION: GAME 0x566fd0
void C_actor_shot::Update(uint time)
{
    if (!firing || !frame)
        return;
    if (shot_time < 0)
    {
        S_fire_action *fire = gameItemTable[weapon].fire;
        shot_time = 0;
        for (int i = 0; fire[i].action != FIRE_ACTION_END; i++)
        {
            if (fire[i].action != FIRE_ACTION_RELOAD)
                shot_time += fire[i].time;
        }
        if (sound)
        {
            if (sound->IsPlaying(false))
                sound->SetCurrTime(0);
            else
                sound->SetOn(true, true);
        }
        S_vector pos = frame->GetWorldPos();
        act_mission->GetGame()->AddShootLight(pos, 7.0f, 50, 0);
        if (shoots)
        {
            S_vector shot_dir = frame->GetWorldDir();
            S_item_def *item = &gameItemTable[weapon];
            shot_dir *= item->range;
            int shots = (item->flags & ITEMF_CLOSE_RANGE) ? 10 : 1;
            act_mission->GetGame()->NewShoot(NULL, pos, shot_dir, item->power, muzzle, frame, shots);
        }
        else if (muzzle > 0)
            act_mission->GetEffects()->CreateParticle(muzzle, S_vector(0.0f, 0.0f, 0.0f), S_vector(0.0f, 0.0f, 1.0f), 0,
                frame);
    }
    else
        shot_time -= time;
}

// FUNCTION: GAME 0x567330
void C_actor_shot::GameInit()
{
    C_actor::GameInit();
    firing = false;
    weapon = -1;
    shot_time = -1;
    sound = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
    if (sound)
    {
        sound->SetOn(false);
        sound->SetPos(S_vector(0.0f, 0.0f, 0.0f));
        sound->LinkTo(frame, 0);
        sound->Update();
    }
    SetWeapon(0);
    not_saved = true;
}

// FUNCTION: GAME 0x5673f0
void C_actor_shot::GameDone()
{
    C_actor::GameDone();
    if (sound)
    {
        sound->SetOn(false);
        sound->Release();
        sound = NULL;
    }
    if (particle >= 0)
        act_mission->GetEffects()->DestroyParticle(particle);
}

// The linker's folded copy of the out-of-line kind (0x4aa430)
int C_actor_shot::SaveGameGetSize()
{
    return 0;
}

// The linker's folded copies of the out-of-line kind (0x4aa440)
bool C_actor_shot::SaveGameSave(void **buf)
{
    return true;
}

bool C_actor_shot::SaveGameLoad(void **buf)
{
    return true;
}

// FUNCTION: GAME 0x567430
void C_actor_shot::SetWeapon(int new_weapon)
{
    if (weapon == new_weapon)
        return;
    weapon = new_weapon;
    if (sound)
    {
        sound->SetOn(false);
        sound_table.ConstructSound(sound, gameItemTable[weapon].sound);
    }
    if (frame)
    {
        muzzle = atoi(frame->GetProperty());
        if (act_mission->GetGame()->IsNightMission())
            muzzle++;
    }
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x004ea9c0
// $E25

// SYNTHETIC: GAME 0x005995f0
// $E25

// SYNTHETIC: GAME 0x5674c0
// $E25

// SYNTHETIC: GAME 0x00448fd0
// $E24

// SYNTHETIC: GAME 0x0047c320
// $E24

// SYNTHETIC: GAME 0x004ea9e0
// $E24

// SYNTHETIC: GAME 0x0055d1c0
// $E24

// SYNTHETIC: GAME 0x5674e0
// $E24
