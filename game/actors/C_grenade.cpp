// The grenades (PS2 C_grenade.cpp; the PC's file is the one at 0x445260-0x44584c, docs/game-files.md, between
// C_ff_manager.cpp and C_irenka.cpp as the name sorts), in PS2's order: a bottle's physics that goes off once its fuse
// has burnt down or at its first hit, exploding or setting a fire.

#include "actors/C_grenade.h"

#include "mission/Mission.h"
#include "mission/game.h"
#include "mission/C_effects.h"
#include "g_material.h"
#include "tools.h"

// FUNCTION: GAME 0x445260
C_grenade::C_grenade()
{
    type = ACTOR_GRENADE;
    unknown_6d = true;
    unknown_15c = true;
}

// Declared, empty: it stores the vtable again before the base's
// FUNCTION: GAME 0x4452b0
C_grenade::~C_grenade()
{
}

// The base's result converted again, as C_cartridge's, which the linker folded it with
// FUNCTION: GAME 0x430830 FOLDED
bool C_grenade::Init(I3D_frame *frm)
{
    if (!frm)
        return false;
    return C_bottle::Init(frm) ? true : false;
}

// The bottle's step, with the hit material's sound near the camera (game sounds high), then the fuse: where its time
// is up or at its first hit the grenade goes off, the explosion, the fire (and its particles), then out of the game
// FUNCTION: GAME 0x4452c0
void C_grenade::AI(uint time)
{
    C_bottle::AI(time);
    if (hit && hit_material < numOfMaterials)
    {
        S_vector d = act_mission->GetScene()->GetActiveCamera()->GetWorldPos() - pos;
        // written out: d.Square() changes the code
        if (act_mission->GetOptions().game_sounds >= OPTION_HIGH && d.x * d.x + d.y * d.y + d.z * d.z < 400.0f)
        {
            I3D_sound *sound = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
            if (sound)
            {
                sound->SetPos(pos);
                sound->Update();
                if (sound_table.ConstructSound(sound, materialList[hit_material].grenade_sound))
                    act_mission->GetGame()->Play3DSound(sound);
                else
                    sound->Release();
            }
        }
    }
    bool go_off = false;
    if (timer)
    {
        fuse_time -= time;
        if (fuse_time < 0)
            go_off = true;
    }
    if (impact)
        go_off = bounces > 0;
    if (fall_speed > 50.0f)
    {
        act_mission->GetGame()->RemoveTemporaryActor(this);
        return;
    }
    if (!go_off)
        return;
    if (explode)
    {
        S_vector p = frame->GetWorldPos();
        act_mission->GetGame()->NewExplosion(this, p, explosion_radius, explosion_power, true, false, true,
            SOUND_EXPLOSION);
    }
    if (fire)
    {
        S_vector p = frame->GetWorldPos();
        if (act_mission->GetOptions().particles >= OPTION_HIGH)
        {
            act_mission->GetGame()->NewSmallFires(p, 4);
            act_mission->GetEffects()->CreateParticle(PARTICLE_GRENADE_FIRE, p, S_vector(0.0f, 0.0f, 1.0f), 0, NULL);
        }
        I3D_frame *frm = NULL;
        if (hit_actor)
        {
            frm = hit_actor->GetFrame();
            if (frm)
            {
                S_matrix m = frm->GetMatrix();
                m.Invert();
                p *= m;
            }
        }
        act_mission->GetGame()->NewFire(p, frm, fire_time, fire_range, fire_damage, true);
    }
    act_mission->GetGame()->InvalidateActor(this, false);
    act_mission->GetGame()->RemoveTemporaryActor(this);
}

// The base's: the original's jumps there, folded with C_cartridge's
// FUNCTION: GAME 0x430a60 FOLDED
void C_grenade::Update(uint time)
{
    C_bottle::Update(time);
}

// The fuse, the hits and the fire off
// FUNCTION: GAME 0x445620
void C_grenade::GameInit()
{
    C_bottle::GameInit();
    set_states = false;
    impact = false;
    timer = false;
    explode = false;
    fire = false;
}

// The frame unlinked and released: the grenade's model is its own
// FUNCTION: GAME 0x445650
void C_grenade::GameDone()
{
    C_bottle::GameDone();
    frame->LinkTo(NULL, 0);
    frame->Release();
}

// FUNCTION: GAME 0x445670
int C_grenade::SaveGameGetSize()
{
    return C_bottle::SaveGameGetSize() + sizeof(S_grenade_savegame);
}

// FUNCTION: GAME 0x445680
bool C_grenade::SaveGameSave(void **buf)
{
    if (!C_actor::SaveGameSave(buf))
        return false;
    S_grenade_savegame *s = (S_grenade_savegame *)*buf;
    s->version = GRENADE_SAVEGAME_VERSION;
    s->timer = timer;
    s->fuse_time = fuse_time;
    s->impact = impact;
    s->explode = explode;
    s->explosion_radius = explosion_radius;
    s->explosion_power = explosion_power;
    s->fire = fire;
    s->fire_time = fire_time;
    s->fire_range = fire_range;
    s->fire_damage = fire_damage;
    *buf = (uchar *)*buf + sizeof(S_grenade_savegame);
    return true;
}

// FUNCTION: GAME 0x445710
bool C_grenade::SaveGameLoad(void **buf)
{
    if (!C_actor::SaveGameLoad(buf))
        return false;
    S_grenade_savegame *s = (S_grenade_savegame *)*buf;
    if (s->version != GRENADE_SAVEGAME_VERSION)
        return false;
    timer = s->timer;
    fuse_time = s->fuse_time;
    impact = s->impact;
    explode = s->explode;
    explosion_radius = s->explosion_radius;
    explosion_power = s->explosion_power;
    fire = s->fire;
    fire_time = s->fire_time;
    fire_range = s->fire_range;
    fire_damage = s->fire_damage;
    *buf = (uchar *)*buf + sizeof(S_grenade_savegame);
    return true;
}

// FUNCTION: GAME 0x4457a0
bool C_grenade::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    if (impact)
        bounces++;
    if (act_state == ACTSTATE_NONE)
        return false;
    return C_bottle::Collision(act, v1, v2, v3, f, frm);
}

// FUNCTION: GAME 0x4457d0
bool C_grenade::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    if (impact)
        bounces++;
    if (act_state != ACTSTATE_NONE)
        C_bottle::Hit(type, v1, v2, v3, f, act, u, frm);
    return true;
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_grenade::NetDirect(uint time)
{
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x445820
// $E25

// SYNTHETIC: GAME 0x445840
// $E24
