// The pieces crashes break off (PS2 C_crash_obj.cpp; the PC's file is the one at 0x430ba0-0x43286c, after
// C_cartridge.cpp as the names sort, docs/game-files.md): the helpers that make them first (each S_hlp a local struct
// of the function after which it lies), then the constructor (0x431b40) and PS2's functions in PS2's order.
// GetMaterialID's copy (0x432870, in C_crash_obj.h) follows the file's end marker.

#include "actors/C_crash_obj.h"

#include "I3D_cache.h"
#include "mission/C_effects.h"
#include "mission/Mission.h"
#include "mission/game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// GLOBAL: GAME 0x63d6d4
int C_crash_obj::count;

// PS2 ModelColiisionsOFF: the collisions of a frame and its children off. Its local struct's CollsOff is the
// recursive function the original has out of line (PS2 S_hlp::CollsOff)
// FUNCTION: GAME 0x430ba0
void ModelColiisionsOFF(I3D_frame *frm)
{
    struct S_hlp
    {
        // FUNCTION: GAME 0x430bb0
        static void CollsOff(I3D_frame *frm)
        {
            std::vector<g_collision_header *> colls;
            uint num = gifCollision.FindCollsByFrame(frm, colls);
            for (uint i = 0; i < num; i++)
                colls[i]->flags |= COLLHF_DISABLED;
            for (int c = frm->NumChildren(); c != 0;)
                CollsOff(frm->GetChild(--c));
        }
    };
    S_hlp::CollsOff(frm);
}

// The crash actors of a model (PS2's): the model of the file name, made at the frame's place, then one actor for each of
// its frames, which its local struct's CreateActor makes (PS2 S_hlp::CreateActor; the parameters' names are ours)
// FUNCTION: GAME 0x430c50
bool CreateCrashActors(I3D_frame *frm, S_vector &pos, S_vector &dir, float power, char *name, bool numbered,
    uchar number, int levels, bool all_roots, bool physics)
{
    struct S_hlp
    {
        // The visual's work is a block of its own (the original puts obj in root's dead slot). The zero velocity comes
        // first, where PS2 has the other order, and Init's result goes into a local: both only order the FPU code
        // and the squares' sum as the original does (guesses among equal spellings)
        // FUNCTION: GAME 0x4311d0
        static void CreateActor(I3D_frame *frm, I3D_model *model, S_vector &dir, I3D_frame *root, bool is_root,
            char *name, uchar number, float power, bool physics, std::vector<C_crash_obj *> &objs)
        {
            if (!is_root)
                is_root = frm == root;
            S_vector d = dir;
            if (is_root)
                d *= 0.6f;
            for (int i = frm->NumChildren(); i != 0;)
                CreateActor(frm->GetChild(--i), model, d, root, is_root, name, number, power, physics, objs);
            if (frm->GetType() == FRAME_VISUAL)
            {
                frm->m_RefCount++;
                model->DeleteFrame(frm);
                frm->LinkTo(act_mission->GetScene()->GetPrimarySector(), 1);
                I3D_scene *scene = act_mission->GetScene();
                scene->SetFrameSectorPos(frm, frm->GetWorldPos());
                frm->Update();
                C_crash_obj *obj = new C_crash_obj;
                bool ok = obj->Init(frm);
                if (ok)
                {
                    obj->has_physics &= physics;
                    S_THING_BOX box;
                    float weight = obj->piece_weight;
                    box.weight = weight;
                    box.friction = 0.45f;
                    if (!is_root || !obj->has_physics)
                        box.velocity = S_vector(0.0f, 0.0f, 0.0f);
                    else
                    {
                        box.velocity = dir;
                        box.velocity.Normalize();
                        float f = power * 0.5f;
                        box.velocity *= f;
                        box.velocity /= obj->piece_weight;
                    }
                    obj->InitBox(&box);
                    obj->SetModelFileName(name);
                    obj->crash_number = number;
                    act_mission->GetGame()->AddTemporaryActor(obj);
                    obj->health -= 2.0f;
                    objs.insert(objs.end(), obj);
                }
                else
                {
                    obj->Release();
                    frm->LinkTo(NULL, 0);
                    frm->Release();
                }
            }
        }
    };
    I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    if (!model)
        return false;
    if (model_cache.Open(model, name, 0, NULL, NULL, NULL) != I3D_OK)
    {
        model->Release();
        return false;
    }
    model->SetPos(frm->GetWorldPos());
    model->SetRot(frm->GetWorldRot());
    model->SetScale(frm->GetWorldScale());
    model->Update();
    model->LinkTo(NULL, 0);
    act_mission->GetScene()->SetFrameSector(model);
    char buf[32];
    strcpy(buf, name);
    char *dot = strrchr(buf, '.');
    if (dot)
    {
        if (numbered)
            dot[-1] = 0;
        else
        {
            *dot = 0;
            // STRING: GAME 0x632428
            strcat(buf, "_c");
        }
    }
    I3D_COLLISION col;
    I3D_frame *hit = act_mission->GetScene()->TestColHierarchy(pos, dir, model, col, 0, NULL, 0, NULL);
    if (hit)
    {
        while (hit->GetType() != FRAME_MODEL && hit->GetType() != FRAME_SECTOR && levels > 0)
        {
            hit = hit->GetParent();
            levels--;
        }
    }
    C_actor::DebustizeFrame(model);
    std::vector<C_crash_obj *> objs;
    S_hlp::CreateActor(model, model, dir, hit, all_roots, buf, number, power, physics, objs);
    model->Release();
    for (int i = objs.size(); i != 0;)
        objs[--i]->FindActors();
    return true;
}



// The crash model of a model's frame that a shot or a collision hit (PS2's), which hides the frame and breaks its
// pieces off; false when the frame is in no model
static bool DoChange(I3D_frame *frm, int &levels, bool &physics);

// FUNCTION: GAME 0x431710
bool CreateCrashModel(I3D_frame *frm, S_vector &pos, S_vector &dir, float power)
{
    if (!frm)
        return false;
    int num;
    bool physics = true;
    bool changed = DoChange(frm, num, physics);
    while (frm->GetType() != FRAME_MODEL && frm->GetParent())
        frm = frm->GetParent();
    if (frm->GetType() != FRAME_MODEL)
        return false;
    act_mission->GetGame()->DelSemaphore(frm);
    act_mission->GetGame()->DelTelephones(frm);
    ModelColiisionsOFF(frm);
    char buf[0x80];
    strcpy(buf, ((I3D_model *)frm)->GetFileName());
    char *name = strrchr(buf, '\\');
    if (name)
        name++;
    else
        name = buf;
    if (changed)
    {
        char *dot = strchr(name, '.');
        if (dot)
            *dot = 0;
        // STRING: GAME 0x63242c
        strcat(name, "_c1.i3d");
    }
    CreateCrashActors(frm, pos, dir, power, name, changed, 0, num, false, physics);
    act_mission->GetGame()->GetHiddenFrames().push_back(frm);
    frm->SetOn(false);
    C_actor::DebustizeFrame(frm);
    return true;
}

// What the frame's property string says of its crash model (PS2 DoChange): the frame to read it from is the model's
// first visual (a model's own has none), its first section's letters upper-cased in a copy: a '.' says the pieces
// aren't a model of their own, a Z that they don't move by physics, a P's number how many frames up the hit one's
// parents the crash starts from. True unless a '.'
// FUNCTION: GAME 0x431a00
static bool DoChange(I3D_frame *frm, int &levels, bool &physics)
{
    if (frm->GetType() == FRAME_MODEL)
    {
        for (int i = frm->NumChildren(); i != 0;)
        {
            if (frm->GetChild(--i)->GetType() == FRAME_VISUAL)
            {
                frm = frm->GetChild(i);
                break;
            }
        }
    }
    bool ret = true;
    levels = 0;
    const char *prop = frm->GetProperty();
    char *str = new char[strlen(prop) + 1];
    strcpy(str, prop);
    char *p = strchr(str, ';');
    if (p)
    {
        strupr(p);
        char *end = strchr(p + 1, ';');
        if (end)
            *end = 0;
        strupr(p);
        if (strchr(p, '.'))
            ret = false;
        if (strchr(p, 'Z'))
            physics = false;
        p = strchr(p, 'P');
        if (p)
        {
            char *num = ++p;
            while (*p >= '0' && *p <= '9')
                p++;
            char c = *p;
            *p = 0;
            levels = (int)(float)atoi(num);
            *p = c;
        }
    }
    delete[] str;
    return ret;
}

// FUNCTION: GAME 0x431b40
C_crash_obj::C_crash_obj() :
    piece_weight(10.0f),
    crash_number(0),
    model_name(NULL),
    particle(0),
    material_id(0)
{
    type = ACTOR_CRASH_OBJ;
    crash_pos.Zero();
    crash_dir.Zero();
    power = 0.0f;
}

// Declared, empty: it stores the vtable again before the base's
// FUNCTION: GAME 0x431bd0
C_crash_obj::~C_crash_obj()
{
}

// FUNCTION: GAME 0x431be0
void C_crash_obj::AI(uint time)
{
    if (flags & CRASHF_DESTROY)
    {
        act_mission->GetGame()->InvalidateActor(this, false);
        act_mission->GetGame()->RemoveTemporaryActor(this);
        return;
    }
    if ((flags & CRASHF_HEALTH) && health < 0.0f)
    {
        S_vector pos = frame->GetWorldPos();
        if (flags & CRASHF_FIRE)
            act_mission->GetGame()->NewFire(pos, NULL, 5000, 2.0f, 100.0f, true);
        if (flags & CRASHF_EXPLODE)
            act_mission->GetGame()->NewExplosion(this, pos, 10.0f, 50.0f, true, false, true, SOUND_EXPLOSION);
        if (flags & CRASHF_GLASS)
        {
            S_vector dir(0.0f, 0.0f, 0.0f);
            act_mission->GetGame()->GetGlass().BreakGlass(frame, &dir, "lustr1.wav", false);
        }
        if (flags & CRASHF_SPARKS)
        {
            S_vector dir(0.0f, 1.0f, 0.0f);
            S_FLASH_INIT init;
            memset(&init, 0, sizeof(init));
            init.pos = &pos;
            init.count = rnd(10) + 20;
            init.dir_spread = 1.0f;
            init.dir = &dir;
            init.speed_max = 8.0f;
            init.speed_min = 4.0f;
            init.time_max = 0.25f;
            init.time_min = 0.1f;
            act_mission->GetGame()->GetDebris().GenerateFlash(&init);
        }
        if (flags & CRASHF_DEBRIS)
        {
            S_vector dir(0.5f, 0.5f, 0.5f);
            act_mission->GetGame()->GetDebris().GenerateDebris(pos, 20, 0.05f, 0.9f, 6.0f, &dir);
        }
        if ((flags & CRASHF_MODEL) && model_name)
        {
            char number[0x10];
            char name[0x40];
            crash_number++;
            // STRING: GAME 0x632434
            sprintf(number, "%i.i3d", crash_number);
            strcpy(name, model_name);
            strcat(name, number);
            CreateCrashActors(frame, crash_pos, crash_dir, power, name, true, crash_number, 0, false, true);
        }
        if (act_mission->GetOptions().particles >= OPTION_HIGH && (flags & CRASHF_PARTICLE))
        {
            S_vector dir = frame->GetWorldDir();
            act_mission->GetEffects()->CreateParticle(particle, frame->GetWorldPos(), dir, 0, NULL);
        }
        act_mission->GetGame()->InvalidateActor(this, false);
        act_mission->GetGame()->RemoveTemporaryActor(this);
    }
    else
        C_PhThing::AI(time);
}

// The base's: the original's jumps there (C_public_physics's vtable shares the copy)
// FUNCTION: GAME 0x432090 FOLDED
void C_crash_obj::Update(uint time)
{
    C_PhThing::Update(time);
}

// The base's: the original's jumps there, a copy the linker folded
// FUNCTION: GAME 0x443860 FOLDED
void C_crash_obj::NetDirect(uint time)
{
    C_PhThing::NetDirect(time);
}

// The base's: the original's jumps there
// FUNCTION: GAME 0x4320a0
int C_crash_obj::SaveGameGetSize()
{
    return C_actor::SaveGameGetSize();
}

// FUNCTION: GAME 0x4320b0
bool C_crash_obj::SaveGameSave(void **buf)
{
    return C_actor::SaveGameSave(buf) ? true : false;
}

// FUNCTION: GAME 0x4320d0
bool C_crash_obj::SaveGameLoad(void **buf)
{
    return C_actor::SaveGameLoad(buf) ? true : false;
}

// The frame's property string after its first ';' sets the object (CRASHF_*): its letters and the numbers behind
// some of them
// FUNCTION: GAME 0x4320f0
bool C_crash_obj::Init(I3D_frame *frm)
{
    if (!C_PhThing::Init(frm))
        return false;
    flags = 0;
    health = 0.0f;
    has_physics = true;
    const char *property = frm->GetProperty();
    char *prop = new char[strlen(property) + 1];
    strcpy(prop, property);
    char *s = strchr(prop, ';');
    if (s)
    {
        char *end = strchr(s + 1, ';');
        if (end)
            *end = 0;
        strupr(s);
        if (strchr(s, 'G'))
            flags |= CRASHF_GLASS;
        if (strchr(s, 'D'))
            flags |= CRASHF_DEBRIS;
        if (strchr(s, 'F'))
            flags |= CRASHF_FIRE;
        if (strchr(s, 'S'))
            flags |= CRASHF_SPARKS;
        if (strchr(s, 'E'))
            flags |= CRASHF_EXPLODE;
        if (strchr(s, '+'))
            flags |= CRASHF_MODEL;
        if (strchr(s, 'H'))
            act_mission->GetGame()->AddHydrant(frm);
        if (strchr(s, 'Z'))
            has_physics = false;
        char *num = strchr(s, 'X');
        if (num)
        {
            flags |= CRASHF_HEALTH;
            char *start = ++num;
            while (*num >= '0' && *num <= '9')
                num++;
            char c = *num;
            *num = 0;
            health = (float)atof(start);
            *num = c;
        }
        num = strchr(s, 'M');
        if (num)
        {
            char *start = ++num;
            while (*num >= '0' && *num <= '9')
                num++;
            char c = *num;
            *num = 0;
            piece_weight = (float)atof(start);
            *num = c;
        }
        num = strchr(s, 'N');
        if (num)
        {
            char *start = ++num;
            while (*num >= '0' && *num <= '9')
                num++;
            char c = *num;
            *num = 0;
            material_id = atoi(start);
            *num = c;
        }
        num = strchr(s, 'L');
        if (num)
        {
            flags |= CRASHF_PARTICLE;
            char *start = ++num;
            while (*num >= '0' && *num <= '9')
                num++;
            char c = *num;
            *num = 0;
            particle = atoi(start);
            *num = c;
        }
        num = strchr(s, 'I');
        if (num)
        {
            char *start = ++num;
            while (*num >= '0' && *num <= '9')
                num++;
            char c = *num;
            *num = 0;
            hit_sound = atoi(start);
            *num = c;
        }
        num = strchr(s, 'V');
        if (num)
        {
            char *start = ++num;
            while (*num >= '0' && *num <= '9')
                num++;
            char c = *num;
            *num = 0;
            material = atoi(start);
            *num = c;
        }
        num = strchr(s, 'T');
        if (num)
        {
            char *start = ++num;
            while (*num >= '0' && *num <= '9')
                num++;
            char c = *num;
            *num = 0;
            hit_sound_restart = atoi(start) != 0;
            *num = c;
        }
    }
    delete[] prop;
    frame->SetProperty(NULL);
    return true;
}

// The base's: the original's jumps there, a copy the linker folded
// FUNCTION: GAME 0x443860 FOLDED
void C_crash_obj::DuplicateFrom(C_actor *act)
{
    C_PhThing::DuplicateFrom(act);
}

// FUNCTION: GAME 0x432460
void C_crash_obj::GameInit()
{
    C_PhThing::GameInit();
    count++;
}

// FUNCTION: GAME 0x432470
void C_crash_obj::GameDone()
{
    C_PhThing::GameDone();
    if (model_name)
    {
        delete[] model_name;
        model_name = NULL;
    }
    frame->LinkTo(NULL, 0);
    frame->Release();
    count--;
}

// FUNCTION: GAME 0x4324c0
bool C_crash_obj::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    float length = v2.Magnitude();
    if (flags & CRASHF_HEALTH)
        health -= length;
    crash_dir = v2;
    crash_pos = -v2;
    power = length;
    if (has_physics)
        return C_PhThing::Collision(act, v1, v2, v3, f, frm);
    if ((flags & CRASHF_HEALTH) && health < 0.0f)
        SetActState(ACTSTATE_ACTIVE);
    return false;
}

// FUNCTION: GAME 0x4325f0
bool C_crash_obj::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    if (flags & CRASHF_HEALTH)
        health -= f;
    crash_dir = v1;
    crash_pos = v2 - v1;
    power = f;
    if (has_physics)
        return C_PhThing::Hit(type, v1, v2, v3, f, act, u, frm);
    if ((flags & CRASHF_HEALTH) && health < 0.0f)
        SetActState(ACTSTATE_ACTIVE);
    return true;
}

// FUNCTION: GAME 0x4326d0
void C_crash_obj::SetModelFileName(char *name)
{
    if (model_name)
    {
        delete[] model_name;
        model_name = NULL;
    }
    if (name && (flags & CRASHF_MODEL))
    {
        model_name = new char[strlen(name) + 1];
        strcpy(model_name, name);
    }
}

// FUNCTION: GAME 0x432740
void C_crash_obj::DestroyOuterMostCrashObject()
{
    if (!count)
        return;
    S_vector cam_pos = act_mission->GetScene()->GetActiveCamera()->GetWorldPos();
    C_crash_obj *farthest = NULL;
    float farthest_dist = -1.0f;
    std::vector<C_actor *> &actors = act_mission->GetGame()->GetTemporaryActors();
    int i = actors.size();
    while (i--)
    {
        C_actor *act = actors[i];
        if (act->GetType() != ACTOR_CRASH_OBJ)
            continue;
        float dist = (cam_pos - act->GetFrame()->GetWorldPos()).Magnitude2();
        if (dist > farthest_dist)
        {
            farthest_dist = dist;
            farthest = (C_crash_obj *)actors[i];
        }
    }
    if (farthest)
        farthest->flags |= CRASHF_DESTROY;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x432840
// $E26

// SYNTHETIC: GAME 0x432860
// $E25
