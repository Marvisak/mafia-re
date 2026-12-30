// The pedestrians (PS2 C_person_traffic.cpp): the don's tail, the generators and their pedestrians (C_don_ocas,
// C_traffic_generator, C_traffic_element), the PC's file at 0x44c520-0x459e8c (docs/game-files.md), in PS2's order.
// The vectors' initializers start the file (0x44c520, 0x44c5a0), then last_panic's empty one (0x44c620). Open: the
// vectors' destructors (0x44c560, 0x44c5e0) test and set a guard byte they share (0x63d760), a bit each, as
// C_actor.cpp's do.

#define GAME_S_VECTOR_COLLISION_ZYX
#define GAME_S_VECTOR_LENGTH_XZY
#define GAME_S_VECTOR_NORMALIZE_SAVED_XYZ
#define GAME_I3D_FRAME_WORLD_DIR_XYZ

// The engine's math first: under /YX the vector operators' copies then come due among the file's functions, as the
// original's do, and the functions behind them are compiled knowing them (TryGoToAssHole, RailwayInStation).
// windows.h whole in front of it: lean (as ls3df.h would include it), the caches' Open, whose kept copy of the
// sounds' is this file's, takes other registers.
#include <windows.h>
#include "I3D/I3d_math.h"
#include "vc6_inlining.h"
#include "ai/C_person_traffic.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "actors/C_animations.h"
#include "actors/C_human.h"
#include "actors/C_public_physics.h"
#include "ai/C_shvestky.h"
#include "ai/jp_ai_entity.h"
#include "ai/jp_ai_main.h"
#include "ai/pathweb.h"
#include "ai/road_web.h"
#include "C_chunk.h"
#include "collision/g_colls.h"
#include "g_material.h"
#include "I3D_cache.h"
#include "mission/C_effects.h"
#include "mission/game.h"
#include "mission/Mission.h"
#include "ui/g_indicators.h"
#include "ui/g_loadsave.h"
#include "vehicles/C_car.h"
#include "vehicles/C_railway.h"
#include "vehicles/C_trf_c.h"

// The pedestrians' constants (the names are ours): a model's name in a generator's data and the version of that data;
// the shadow models AddFrameForShadow gives a man and a woman (guesses)
#define TRAFFIC_MODEL_NAME_SIZE 0x11
#define TRAFFIC_DATA_VERSION 1
#define SHADOW_MODEL_MAN 2
#define SHADOW_MODEL_WOMAN 3

// GLOBAL: GAME 0x63d764
std::vector<C_traffic_element *> C_traffic_generator::array;
// GLOBAL: GAME 0x63d750
std::vector<C_animations_machine_de_luxe *> C_traffic_generator::anims;
// GLOBAL: GAME 0x63d740
S_vector C_traffic_generator::last_panic;

// GLOBAL: GAME 0x632638
float C_traffic_generator::ratio_all = 1.0f;
// GLOBAL: GAME 0x63263c
float C_traffic_generator::ratio_police = 1.0f;
// GLOBAL: GAME 0x63d728
bool C_traffic_generator::global_valid_scream;
// GLOBAL: GAME 0x63d729
bool C_traffic_generator::player_in_taxi;
// GLOBAL: GAME 0x63d72a
bool C_traffic_generator::enable_taxi_driver;
// GLOBAL: GAME 0x63d730
bool C_traffic_generator::all_visible;
// GLOBAL: GAME 0x63d738
int C_traffic_generator::t_horn;
// GLOBAL: GAME 0x63d734
int C_traffic_generator::try_do_rici;
// GLOBAL: GAME 0x63d72c
int C_traffic_generator::taxi_timer;
// GLOBAL: GAME 0x63d73c
int C_traffic_generator::t_scream;
// GLOBAL: GAME 0x63d74c
bool C_traffic_generator::first_frame;

// FUNCTION: GAME 0x44c640
C_don_ocas::C_don_ocas()
{
    type = ACTOR_DON_OCAS;
}

// Declared, empty: it stores the vtable again before the base's
// FUNCTION: GAME 0x44c680
C_don_ocas::~C_don_ocas()
{
}

// FUNCTION: GAME 0x44c690
void C_don_ocas::GameInit()
{
    C_actor::GameInit();
    not_saved = true;
}

// Whether the actor at pos moving by dir runs into a pedestrian, a sphere of radius + 1.2 around his chest moving
// by his direction by his animation's speed (the parameters' names are ours): the part of the move where they first
// meet into dist, for the last pedestrian that does. The pedestrian is indexed at each use and the centre and the
// test spelled as PS2's. Keep the constructor for the relative movement out of line.
// FUNCTION: GAME 0x44c6a0
bool C_don_ocas::IsPossibleColl(C_actor *act, S_vector pos, S_vector dir, float radius, float &dist, C_actor **coll)
{
    bool ret = false;
    for (int i = C_traffic_generator::array.size(); i--;)
    {
        C_traffic_element *e = C_traffic_generator::array[i];
        if (!e->IsActive() || !e->GetFrame() || e->IsDead())
            continue;
        S_vector move = e->GetDir();
        move.NormalizeZYX();
        switch (e->GetAnim())
        {
        case ANIM_RUN1:
            move *= 20.0f;
            break;
        case ANIM_WALK1:
            move *= 7.0f;
            break;
        default:
            if (e->GetMachine()->track != -1)
                move = e->GetAnimEnd();
            else
                move *= .1f;
            break;
        }
        if (e->IsHitWait())
            continue;
        const S_vector &epos = e->GetPos();
        S_vector center(epos.x, epos.y + .7f, epos.z);
        S_vector a = center - pos;
#pragma inline_depth(0)
        S_vector b(move.x - dir.x, move.y - dir.y, move.z - dir.z);
#pragma inline_depth()
        float r = radius + 1.2f;
        float c = a.Magnitude2ZYX();
        float r2 = r * r;
        float t;
        if (c <= r2)
            t = 0.0f;
        else
        {
            float aa = b.Magnitude2ZYX();
            if (aa <= 0.0f)
                t = -1.0f;
            else
            {
                float bb = b.Dot(a) * 2.0f;
                float disc = bb * bb - (c - r2) * aa * 4.0f;
                if (disc < 0.0f)
                    t = disc;
                else
                {
                    float s = (float)sqrt(disc);
                    float inv = 1.0f / (aa * 2.0f);
                    float t1 = (s - bb) * inv;
                    t = (-bb - s) * inv;
                    if (t1 < t)
                        t = t1;
                }
            }
        }
        if (t > dist && t >= 0.0f)
        {
            dist = t;
            ret = true;
        }
    }
    return ret;
}

// A pedestrian run into (by a car: a hit by its speed, the police told of its owner's crime), or taken out of the game
// beyond 20 meters
// FUNCTION: GAME 0x44ca50
bool C_don_ocas::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    C_traffic_element *e = C_traffic_generator::GetElemFromFrame(frm);
    if (e)
    {
        e->EndMavaniNaTaxi();
        if (act)
        {
            if (act->GetType() != ACTOR_CAR)
            {
                if (IS_POLICE_KIND(e->GetModelTypeChar(2)))
                    act_mission->GetGame()->GetShvestky()->DalJsemPochuzkariDoDrzky((C_human *)act);
            }
            else if (IS_POLICE_KIND(e->GetModelTypeChar(2)))
                act_mission->GetGame()->GetShvestky()->DalJsemPochuzkariDoDrzky(((C_car *)act)->GetOwner(0));
        }
        bool near_cam = e->IsVisible();
        if (!near_cam)
        {
            I3D_frame *frame = e->GetFrame();
            near_cam = (act_mission->GetScene()->GetActiveCamera()->GetWorldPos() - frame->GetWorldPos()).Magnitude2() <
                400.0f;
        }
        if (near_cam)
        {
            e->Hit(HIT_IN_CAR, v2, HIT_PART_BODY, act,v2.Magnitude() * 4.2f);
            if (v2.Magnitude2() > 25.0f)
            {
                I3D_sound *sound = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
                if (sound)
                {
                    sound->SetPos(S_vector(e->GetPos().x, e->GetPos().y + 1.0f, e->GetPos().z));
                    sound_table.ConstructSound(sound, SOUND_RUN_OVER);
                    sound->SetOn(true);
                    act_mission->GetGame()->Play3DSound(sound);
                }
            }
            if (act && act->GetType() == ACTOR_CAR && e->GetEnergy() <= 0.0f &&
                act_mission->GetGame()->GetShvestky()->GetActive())
                act_mission->GetGame()->GetShvestky()->NextNaSrackySoudruh(((C_car *)act)->GetOwner(0));
        }
        else
            e->Deactivate();
        return true;
    }
    return false;
}

// The pedestrian of the frame hit: a stroke from behind with a bat or a knife kills it, a shot goes to the bone it
// meets (the parameters' names are ours)
// FUNCTION: GAME 0x44ccf0
bool C_don_ocas::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    C_traffic_element *e = C_traffic_generator::GetElemFromFrame(frm);
    if (e)
    {
        e->EndMavaniNaTaxi();
        if (type == HIT_STROKE)
        {
            // The original reads the hand id from memory twice (0x44cd66/0x44cd70); the volatile reads keep VC6
            // from merging them into one register load.
            if (act && (act->GetType() == ACTOR_PLAYER || act->GetType() == ACTOR_ENTITY) &&
                ((C_human *)act)->GetStrikeIndex() == -1 &&
                (*(volatile ushort *)&((C_human *)act)->GetInventory().GetRightHand().id == GAMEITEM_BASEBALL_BAT ||
                    *(volatile ushort *)&((C_human *)act)->GetInventory().GetRightHand().id == GAMEITEM_KNIFE))
            {
                S_vector dir;
                // Keep both direction temporaries alive through AngleTo, as in the original.
                float angle = (dir = e->GetFrame()->GetWorldDir()).AngleTo(act->GetWorldDir());
                // The original evaluates the frame position before the actor position.
                const S_vector &fpos = e->GetFrame()->GetWorldPos();
                S_vector diff = fpos - act->GetWorldPos();
                dir = e->GetFrame()->GetWorldDir();
                float angle_to = dir.AngleTo(diff);
                if (angle < PI * .4f && angle_to < PI * .3f)
                    f = e->GetEnergy() + 1.0f;
            }
            e->Hit(HIT_STROKE, v1, HIT_PART_BODY, act, f);
            if (act_mission->GetOptions().particles >= OPTION_MEDIUM)
                act_mission->GetEffects()->CreateParticle(SHOTPARTICLE_BODY, v2, v3, 0, NULL);
            if (IS_POLICE_KIND(e->GetModelTypeChar(2)))
                act_mission->GetGame()->GetShvestky()->DalJsemPochuzkariDoDrzky((C_human *)act);
            return true;
        }
        C_ShotSkeleton skeleton;
        skeleton.Init(e->GetFrame());
        uint part = skeleton.TestCollision(v2, v1, FLT_MAX);
        if (part)
        {
            e->Hit(type, v1, part, act, f);
            return true;
        }
    }
    return false;
}

// A pedestrian's bounds: the four points .7 around the frame
// FUNCTION: GAME 0x44d1c0
bool C_don_ocas::GetBoundPoints2D(std::vector<S_vector2> &points, I3D_frame *frm)
{
    S_vector pos = frm->GetWorldPos();
    points.push_back(S_vector2(pos.x + .7f, pos.z));
    points.push_back(S_vector2(pos.x - .7f, pos.z));
    points.push_back(S_vector2(pos.x, pos.z + .7f));
    points.push_back(S_vector2(pos.x, pos.z - .7f));
    return true;
}

// C_actor's, then the type and the defaults of a generator that has no models yet
// FUNCTION: GAME 0x44d410
C_traffic_generator::C_traffic_generator()
{
    type = ACTOR_TRAFFIC_GENERATOR;
    elements = NULL;
    activate_min = 50.0f;
    activate_max = 90.0f;
    max_dist = 100.0f;
    unknown_94 = 50.0f;
    range = 100.0f;
    no_range = true;
    models = NULL;
    num_models = 0;
    model_counts = NULL;
    max_active = 10;
}

// The models' names from the last, the array, and the counts
// FUNCTION: GAME 0x44d4a0
C_traffic_generator::~C_traffic_generator()
{
    for (int i = num_models; i--;)
        delete[] models[i];
    delete[] models;
    models = NULL;
    delete[] model_counts;
    model_counts = NULL;
}

// The base's, its result converted again: the linker folded it with C_door's
// FUNCTION: GAME 0x4393a0 FOLDED
bool C_traffic_generator::Init(I3D_frame *frm)
{
    return C_actor::Init(frm) ? true : false;
}

// The base's, then the settings and a copy of the models' names and counts
// FUNCTION: GAME 0x44d510
void C_traffic_generator::DuplicateFrom(C_actor *act)
{
    C_actor::DuplicateFrom(act);
    C_traffic_generator *gen = (C_traffic_generator *)act;
    no_range = gen->no_range;
    range = gen->range;
    max_dist = gen->max_dist;
    activate_min = gen->activate_min;
    activate_max = gen->activate_max;
    unknown_94 = gen->unknown_94;
    for (int i = num_models; i--;)
        delete[] models[i];
    delete[] models;
    models = NULL;
    num_models = gen->num_models;
    if (num_models)
        models = new char *[num_models];
    for (int j = 0; j < num_models; j++)
    {
        models[j] = new char[TRAFFIC_MODEL_NAME_SIZE];
        strcpy(models[j], gen->models[j]);
    }
    delete[] model_counts;
    model_counts = NULL;
    if (num_models)
        model_counts = new int[num_models];
    for (int k = 0; k < num_models; k++)
        model_counts[k] = gen->model_counts[k];
}

// The version, the settings, the models' count, each model's name (0x11 bytes) and a dword for each
// FUNCTION: GAME 0x44d670
bool C_traffic_generator::SaveData(C_chunk *chunk)
{
    int version = TRAFFIC_DATA_VERSION;
    chunk->Write(&version, sizeof(version));
    chunk->Write(&no_range, sizeof(no_range));
    chunk->Write(&range, sizeof(range));
    chunk->Write(&max_dist, sizeof(max_dist));
    chunk->Write(&activate_min, sizeof(activate_min));
    chunk->Write(&activate_max, sizeof(activate_max));
    chunk->Write(&unknown_94, sizeof(unknown_94));
    chunk->Write(&max_active, sizeof(max_active));
    chunk->Write(&num_models, sizeof(num_models));
    for (int i = 0; i < num_models; i++)
        chunk->Write(models[i], TRAFFIC_MODEL_NAME_SIZE);
    if (num_models)
        chunk->Write(model_counts, num_models * sizeof(int));
    return true;
}

// Version 0 had no limit (the sum of the models' dwords is it), 1 has it
// FUNCTION: GAME 0x44d820
bool C_traffic_generator::LoadData(C_chunk *chunk)
{
    int version;
    chunk->Read(&version, sizeof(version));
    switch (version)
    {
    case 0:
    {
        chunk->Read(&no_range, sizeof(no_range));
        chunk->Read(&range, sizeof(range));
        chunk->Read(&max_dist, sizeof(max_dist));
        chunk->Read(&activate_min, sizeof(activate_min));
        chunk->Read(&activate_max, sizeof(activate_max));
        chunk->Read(&unknown_94, sizeof(unknown_94));
        max_active = 0;
        for (int i = num_models; i--;)
            delete[] models[i];
        delete[] models;
        models = NULL;
        chunk->Read(&num_models, sizeof(num_models));
        if (num_models)
            models = new char *[num_models];
        for (int j = 0; j < num_models; j++)
        {
            models[j] = new char[TRAFFIC_MODEL_NAME_SIZE];
            chunk->Read(models[j], TRAFFIC_MODEL_NAME_SIZE);
        }
        delete[] model_counts;
        model_counts = NULL;
        if (num_models)
        {
            model_counts = new int[num_models];
            chunk->Read(model_counts, num_models * sizeof(int));
            for (int k = 0; k < num_models; k++)
                max_active += model_counts[k];
        }
        break;
    }
    case TRAFFIC_DATA_VERSION:
        chunk->Read(&no_range, sizeof(no_range));
        chunk->Read(&range, sizeof(range));
        chunk->Read(&max_dist, sizeof(max_dist));
        chunk->Read(&activate_min, sizeof(activate_min));
        chunk->Read(&activate_max, sizeof(activate_max));
        chunk->Read(&unknown_94, sizeof(unknown_94));
        chunk->Read(&max_active, sizeof(max_active));
        for (int m = num_models; m--;)
            delete[] models[m];
        delete[] models;
        models = NULL;
        chunk->Read(&num_models, sizeof(num_models));
        if (num_models)
            models = new char *[num_models];
        for (int n = 0; n < num_models; n++)
        {
            models[n] = new char[TRAFFIC_MODEL_NAME_SIZE];
            chunk->Read(models[n], TRAFFIC_MODEL_NAME_SIZE);
        }
        delete[] model_counts;
        model_counts = NULL;
        if (num_models)
        {
            model_counts = new int[num_models];
            chunk->Read(model_counts, num_models * sizeof(int));
        }
        return true;
    }
    return true;
}

// The base's, the header and a record for each pedestrian out
// FUNCTION: GAME 0x44de00
int C_traffic_generator::SaveGameGetSize()
{
    int size = C_actor::SaveGameGetSize();
    size += sizeof(S_traffic_generator_savegame);
    return size + num_active * sizeof(S_traffic_element_savegame);
}

// The header, then a record for each pedestrian out
// FUNCTION: GAME 0x44de20
bool C_traffic_generator::SaveGameSave(void **buf)
{
    if (!C_actor::SaveGameSave(buf))
        return false;
    S_traffic_generator_savegame *g = (S_traffic_generator_savegame *)*buf;
    g->version = TRAFFIC_SAVEGAME_VERSION;
    g->active = active;
    g->num_active = num_active;
    g->spawn_timer = spawn_timer;
    *(char **)buf += sizeof(*g);
    for (int i = 0; i < num_elements; i++)
    {
        if (!elements[i].IsActive())
            continue;
        S_traffic_element_savegame *s = (S_traffic_element_savegame *)*buf;
        s->index = i;
        s->dead = elements[i].IsDead();
        s->pos = elements[i].GetPos();
        s->dir = elements[i].GetDir();
        s->velocity = elements[i].GetVelocity();
        s->anim_pos = elements[i].GetAnimPos();
        s->visible = elements[i].IsVisible();
        s->dist = elements[i].GetDist();
        s->keep_alive = elements[i].GetKeepAlive();
        s->node = elements[i].GetNode();
        s->target = elements[i].GetTarget();
        s->node_width = elements[i].GetNodeWidth();
        s->prev_node = elements[i].GetPrevNode();
        for (int j = 0; j < 4; j++)
            s->way[j] = elements[i].GetWay(j);
        s->num_way = elements[i].NumWay();
        s->alpha = elements[i].GetAlpha();
        s->alpha_dir = elements[i].GetAlphaDir();
        s->energy = elements[i].GetEnergy();
        s->anim = elements[i].GetAnim();
        s->anim_after = elements[i].GetAnimAfter();
        s->anim_once = elements[i].IsAnimOnce();
        s->anim_after_once = elements[i].IsAnimAfterOnce();
        s->anim_time = elements[i].GetAnimTime();
        s->ground_timer = elements[i].GetGroundTimer();
        s->wait_time = elements[i].GetWaitTime();
        s->line_walk = elements[i].IsLineWalk();
        s->unknown_198 = elements[i].GetUnknown198();
        s->running = elements[i].IsRunning();
        s->turning = elements[i].IsTurning();
        s->fleeing = elements[i].IsFleeing();
        s->panic_time = elements[i].GetPanicTime();
        s->mega_panic = elements[i].GetMegaPanic();
        s->made_human = elements[i].IsMadeHuman();
        if (elements[i].GetCar())
            s->car = elements[i].GetCar()->GetNumber();
        else
            s->car = -1;
        *(char **)buf += sizeof(*s);
    }
    return true;
}

// The pedestrians out are taken back, then the header, and each record puts its pedestrian back where it was: its
// walk goes on from there (anim_next starts the animation again, SetAlpha 1 makes it visible)
// FUNCTION: GAME 0x44e120
bool C_traffic_generator::SaveGameLoad(void **buf)
{
    int i, j;
    for (i = 0; i < num_elements; i++)
    {
        if (elements[i].IsActive())
            elements[i].Deactivate();
    }
    if (!C_actor::SaveGameLoad(buf))
        return false;
    S_traffic_generator_savegame *g = (S_traffic_generator_savegame *)*buf;
    if (g->version != TRAFFIC_SAVEGAME_VERSION)
        return false;
    active = g->active;
    num_active = 0;
    spawn_timer = g->spawn_timer;
    *(char **)buf += sizeof(*g);
    i = 0;
    if (g->num_active <= 0)
        return true;
    for (; i < g->num_active; i++)
    {
        S_traffic_element_savegame *s = (S_traffic_element_savegame *)*buf;
        // The original loads the 16-bit index with a zero-extending 16-bit move (0x44e1c0 mov di,[ebp]);
        // a signed int n makes VC6 sign-extend it instead.
        uint n = s->index;
        if (elements[n].GetFrame())
        {
            elements[n].GetFrame()->SetPos(s->pos);
            elements[n].GetFrame()->SetDir(s->dir, 0.0f);
            elements[n].GetFrame()->Update();
            elements[n].SetWebFlags(WEBF_PEDESTRIAN);
            elements[n].ActivateFree(false, false);
            elements[n].SetDead(s->dead);
            elements[n].SetPos(s->pos);
            elements[n].SetDir(s->dir);
            elements[n].SetVelocity(s->velocity);
            elements[n].SetAnimPos(s->anim_pos);
            // The original copies the saved 0/1 byte straight to the member (0x44e2bf mov [edi+edx+0x50],al);
            // the SetVisible(bool) setter makes VC6 test it and store setne instead.
            *(uchar *)&elements[n].visible = s->visible;
            elements[n].dist = s->dist;
            elements[n].SetKeepAlive(s->keep_alive);
            elements[n].SetNode(s->node);
            elements[n].SetTarget(s->target);
            elements[n].node_width = s->node_width;
            elements[n].SetPrevNode(s->prev_node);
            // The original walks the record's points with a source pointer and a byte offset ending at 0x30
            // (0x44e30b xor eax,eax; 0x44e343 cmp eax,0x30), not with a separate integer counter.
            for (j = 0; j < 4; j++)
                *(S_vector *)((uchar *)elements + n * sizeof(C_traffic_element) + 0x80 + j * sizeof(S_vector)) =
                    s->way[j];
            elements[n].SetNumWay(s->num_way);
            elements[n].alpha = 1.0f;
            elements[n].SetAlphaDir(s->alpha_dir);
            elements[n].energy = s->energy;
            elements[n].anim = 0;
            elements[n].SetAnimNext(s->anim);
            elements[n].SetAnimAfter(s->anim_after);
            elements[n].SetAnimOnce(s->anim_once);
            elements[n].SetAnimAfterOnce(s->anim_after_once);
            elements[n].SetAnimTime(s->anim_time);
            elements[n].SetGroundTimer(s->ground_timer);
            elements[n].SetWaitTime(s->wait_time);
            elements[n].SetLineWalk(s->line_walk);
            elements[n].SetUnknown198(s->unknown_198);
            elements[n].SetRunning(s->running);
            elements[n].SetTurning(s->turning);
            elements[n].SetFleeing(s->fleeing);
            elements[n].SetPanicTime(s->panic_time);
            elements[n].mega_panic = s->mega_panic;
            elements[n].SetMadeHuman(s->made_human);
            C_game *game = act_mission->GetGame();
            C_actor *car = game->GetActorFromGUID(s->car);
            if (car && car->GetType() != ACTOR_CAR)
                car = NULL;
            elements[n].SetCar((C_car *)car);
            elements[n].SetAlpha(1.0f);
        }
        *(char **)buf += sizeof(*s);
    }
    return true;
}

// The pedestrians made: the models' counts as set, scaled by ratio_all, each in a random place of the array, the
// policemen's share scaled by ratio_police
// FUNCTION: GAME 0x44e500
void C_traffic_generator::GameInit()
{
    taxi_timer = 0;
    active = false;
    C_actor::GameInit();
    max_active_orig = max_active;
    max_active = (int)(max_active * ratio_all + 0.5f);
    if (max_active < 1 && ratio_all > 0.05f)
        max_active = 1;
    num_active = 0;
    num_elements = 0;
    t_horn = 0;
    for (int n = 0; n < num_models; n++)
        num_elements += model_counts[n];
    int police = 0;
    if (num_elements)
    {
        int *order = new int[num_elements];
        int i;
        for (i = 0; i < num_elements; i++)
            order[i] = i;
        for (i = num_elements * 10; i; i--)
        {
            int a = rnd(num_elements);
            int b = rnd(num_elements);
            int t = order[a];
            order[a] = order[b];
            order[b] = t;
        }
        elements = new C_traffic_element[num_elements];
        num_elements = 0;
        for (int m = 0; m < num_models; m++)
        {
            for (int k = 0; k < model_counts[m]; k++)
            {
                elements[order[num_elements]].CreateModel(models[m], this);
                elements[order[num_elements]].max_dist = max_dist;
                elements[order[num_elements]].SetMadeHuman(false);
                if (IS_POLICE_KIND(elements[order[num_elements]].GetModelTypeChar(2)))
                    police++;
                num_elements++;
            }
        }
        delete[] order;
    }
    police = (int)(police * ratio_police + 0.5f);
    police_last = -1;
    for (int j = 0; j < num_elements && police >= 1; j++)
    {
        if (IS_POLICE_KIND(elements[j].GetModelTypeChar(2)))
        {
            police_last = j;
            police--;
        }
    }
    if (max_active > num_elements)
        max_active = num_elements;
    next_try = max_active;
    if (next_try >= num_elements)
        next_try = num_elements - 1;
    t_scream = 0;
    first_frame = true;
    try_do_rici = 2123;
    all_visible = true;
}

// The pedestrians' models given back and the array deleted
// FUNCTION: GAME 0x44e7f0
void C_traffic_generator::GameDone()
{
    for (int i = 0; i < num_elements; i++)
        elements[i].DestroyModel();
    delete[] elements;
    elements = NULL;
    num_elements = 0;
    C_actor::GameDone();
    max_active = max_active_orig;
}

// The pedestrian of the frame talked to
// FUNCTION: GAME 0x44e870
void C_traffic_generator::PlayerPromluvilNaTehoChuja(I3D_frame *frm)
{
    C_traffic_element *e = GetElemFromFrame(frm);
    if (e)
        e->PlayerNaMneMluvi();
}

// The player has a weapon out: the active pedestrians within 25 of him that have no neck of another's yet take his
// "neck" frame (look_at), which they look at
// FUNCTION: GAME 0x44e890
void C_traffic_generator::PlayerHoMaVytaseneho()
{
    C_human *player = act_mission->GetGame()->GetPlayer();
    if (!player)
        return;
    S_vector pos = player->GetWorldPos();
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive() && array[i]->GetFrame() && !array[i]->GetLookAt())
        {
            S_vector d = array[i]->GetPos() - pos;
            if (d.Magnitude2() < 625.0f)
                array[i]->SetLookAt(player->GetFrame()->FindChildFrame("neck", ENUMF_ALL));
        }
    }
}

// From the last one, as PS2's, which also gives the shown pedestrians their fake shadows and takes them from the hidden
// ones
// FUNCTION: GAME 0x44e960
void C_traffic_generator::SetVisible(bool visible)
{
    if (all_visible == visible)
        return;
    all_visible = visible;
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive() && array[i]->GetFrame())
            array[i]->GetFrame()->SetOn(visible);
    }
}

// The part of the move from pos by dir after which a sphere of radius 0.6 around center is first met, where the
// sphere moves by move: 0 where it is met already, negative where it isn't
static inline float ElemSphere(S_vector center, const S_vector &pos, const S_vector &move, const S_vector &dir)
{
    S_vector d = center - pos;
    S_vector v = move - dir;
    float rr = 0.36f;
    float t;
    if (d.Dot(d) <= rr)
        t = 0.0f;
    else
    {
        float a = v.Dot(v);
        if (a <= 0.0f)
            t = -1.0f;
        else
        {
            float b = v.Dot(d) * 2.0f;
            float disc = b * b - (d.Dot(d) - rr) * a * 4.0f;
            if (disc < 0.0f)
                t = disc;
            else
            {
                float s = (float)sqrt(disc);
                float inv = 1.0f / (a * 2.0f);
                float t1 = (s - b) * inv;
                t = (-b - s) * inv;
                if (t1 < t)
                    t = t1;
            }
        }
    }
    return t;
}

// The pedestrian e would walk into first: its centre (a metre over the feet) against the centres of the other active
// ones within 10, a sphere of radius 0.6 met by the move of e relative to the other's (as C_human::IsPossibleColl's
// test) within the first fraction of it; NULL for none
// FUNCTION: GAME 0x44e9c0
C_traffic_element *C_traffic_generator::IsPossibleCollElem(C_traffic_element *e)
{
    S_vector pos = e->GetPos() + S_vector(0.0f, 1.0f, 0.0f);
    float best = 1.0f;
    C_traffic_element *ret = NULL;
    for (int i = array.size(); i--;)
    {
        C_traffic_element *o = array[i];
        if (o != e && o->IsActive() && o->GetFrame() && !o->IsDead())
        {
            S_vector oc = o->GetPos() + S_vector(0.0f, 1.0f, 0.0f);
            if ((pos - oc).Magnitude2() < 100.0f)
            {
                float t = ElemSphere(oc, pos, o->GetVelocity(), e->GetVelocity());
                if (t < best && t >= 0.0f)
                {
                    best = t;
                    ret = array[i];
                }
            }
        }
    }
    return ret;
}

// False, as C_actor's: the linker's folded copies of the out-of-line kind (0x4aa450, 0x4bd260)
bool C_traffic_generator::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    return false;
}

bool C_traffic_generator::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    C_actor *act, uint u, I3D_frame *frm)
{
    return false;
}

// The pedestrian into the array, with the animations' machine it uses (made when there is none for its place yet);
// NULL where it is in already
// FUNCTION: GAME 0x44ebe0
C_animations_machine_de_luxe *C_traffic_generator::AddElement(C_traffic_element *e)
{
    for (int i = array.size(); i--;)
    {
        if (array[i] == e)
            return NULL;
    }
    array.push_back(e);
    if (anims.size() < array.size())
    {
        anims.push_back(new C_animations_machine_de_luxe);
        return anims.back();
    }
    return anims[array.size() - 1];
}

// The pedestrian out of the array: its machine goes to the end of the animations, the last pedestrian takes its place
// FUNCTION: GAME 0x44ed00
void C_traffic_generator::DelElement(C_traffic_element *e)
{
    for (int i = array.size(); i--;)
    {
        if (array[i] == e)
        {
            C_animations_machine_de_luxe *machine = anims[i];
            anims[i] = anims[array.size() - 1];
            anims[array.size() - 1] = machine;
            array[i] = array.back();
            array.pop_back();
            return;
        }
    }
}

// Whether the pedestrian at index i may be activated: the policemen's models only up to the last one the generator
// chose (police_last) (the name is ours)
static inline bool CanActivate(C_traffic_element *e, int i, int last_police)
{
    if (IS_POLICE_KIND(e->GetModelTypeChar(2)))
        return i <= last_police;
    return true;
}

// While the pedestrians are shown, and the generator is the active one with some to make: all that may be made at the
// first call, then one from the one after the last made every 112 ms. The generator goes out of use (state 1) once it
// has none out
// FUNCTION: GAME 0x44edb0
void C_traffic_generator::AI(uint time)
{
    if (!all_visible)
        return;
    if (active && num_active < max_active)
    {
        if (first_frame)
        {
            for (int i = 0; i < num_elements; i++)
            {
                C_traffic_element *e = &elements[i];
                if (e->IsActive() || !e->GetFrame() || !CanActivate(e, i, police_last) || e->IsMadeHuman())
                    continue;
                e->Activate(true, activate_min, activate_max);
                if (num_active >= max_active)
                    break;
            }
            first_frame = false;
        }
        else
        {
            spawn_timer += time;
            if (spawn_timer >= 113)
            {
                int i = next_try;
                spawn_timer = 0;
                do
                {
                    if (!elements[i].IsActive() && elements[i].GetFrame() && !elements[i].IsMadeHuman() &&
                        CanActivate(&elements[i], i, police_last) &&
                        elements[i].Activate(false, activate_min, activate_max))
                        break;
                    i++;
                    if (i >= num_elements)
                        i = 0;
                } while (i != next_try);
                next_try++;
                if (next_try >= num_elements)
                    next_try = 0;
            }
        }
    }
    if (num_active == 0 && !active)
        SetActState(ACTSTATE_INACTIVE);
    if (t_scream > 0)
        t_scream -= time;
}

// Nothing while the pedestrians are hidden. The active ones from the last, each with the camera's distance in the
// horizontal plane first (PS2's the same, the height zeroed), then the timers.
// FUNCTION: GAME 0x44ef70
void C_traffic_generator::TickElements(uint time)
{
    if (!all_visible)
        return;
    if (t_horn > 0)
    {
        if (time > t_horn)
            t_horn = 0;
        else
            t_horn -= time;
    }
    S_vector cam = act_mission->GetScene()->GetActiveCamera()->GetWorldPos();
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive())
        {
            S_vector d = cam - array[i]->GetPos();
            d.y = 0.0f;
            array[i]->dist = d.Magnitude2();
            array[i]->Tick(time);
        }
    }
    try_do_rici -= time;
    if (try_do_rici < 0)
    {
        try_do_rici = 2123;
        TryGoToAssHole();
    }
    if (enable_taxi_driver && player_in_taxi)
    {
        if (taxi_timer < 0)
            GeneratePassengerForTaxi();
        else
            taxi_timer -= time;
    }
}

// FUNCTION: GAME 0x44f090
bool C_traffic_generator::IsCarHasOcas(C_car *car)
{
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive() && !array[i]->IsDead() && !array[i]->IsFleeing() && array[i]->GetCar() == car)
            return true;
    }
    return false;
}

// The distance of point from the line through orig along dir, -1e16 for a null dir (the name is ours). PS2 has it
// written in TryGoToAssHole, inlined; a helper keeps its vector calls nested, as the original's are.
static inline float DistToLine(const S_vector &orig, const S_vector &dir, const S_vector &point)
{
    float sq = dir.Dot(dir);
    if (sq < MRG_ZERO)
        return -1e16f;
    return ((orig + dir * (dir.Dot(point - orig) / sq)) - point).Magnitude();
}

// Sends a free pedestrian, from the last one, to the nearest parked car the two masks allow (a car parked longer than 15
// s, nobody in it or stealing it, no other pedestrian walking to it) within 20 m and ahead of it, if the car lies within
// 5 m of the line it walks along: the way to the car's placement and two of its navigation points, each put on the
// ground. One pedestrian at most, as PS2's.
// Read the mask first. Keep the parked position separate from the navigation points.
// The ground test reuses p2 after the waypoints have been copied.
// FUNCTION: GAME 0x44f0e0
void C_traffic_generator::TryGoToAssHole()
{
    if (!all_visible)
        return;
    std::vector<C_traffic_car::S_ELEMENT *> &parking = C_traffic_car::GetParkingCars();
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive() && !array[i]->IsDead() && !array[i]->IsFleeing() && array[i]->GetGenerator() &&
            !array[i]->GetCar())
        {
            float best = FLT_MAX;
            int best_i = -1;
            for (int j = parking.size(); j--;)
            {
                uint mask = mafiaCarDatabase.GetCivilMaskByModel(parking[j]->car->GetModelName());
                const char *name = strrchr(array[i]->GetFrame()->GetFileName(), '\\');
                if (mask &
                    mafiaCarDatabase.GetPlayerCivilMaskByModel(name ? name + 1 : array[i]->GetFrame()->GetFileName()) &&
                    parking[j]->car->GetTimeParking() > 15000 && !C_human::IsThisCarStealing(parking[j]->car) &&
                    !IsCarHasOcas(parking[j]->car))
                {
                    S_vector d = parking[j]->frame->GetWorldPos() - array[i]->GetFrame()->GetWorldPos();
                    float dist = d.Magnitude2();
                    if (dist < best && dist < 400.0f && d.AngleTo(array[i]->GetDir()) < PI / 2)
                    {
                        best_i = j;
                        best = dist;
                    }
                }
            }
            if (best_i > -1)
            {
                S_vector park_pos = parking[best_i]->frame->GetWorldPos();
                S_vector dir = array[i]->target - array[i]->frame->GetWorldPos();
                if (DistToLine(array[i]->target, dir, park_pos) < 5.0f &&
                    parking[best_i]->car->GetPlacementFromTCK1(0, array[i]->way[0], array[i]->way_dir, true))
                {
                    array[i]->car = parking[best_i]->car;
                    S_vector p1, p2, p3, p4;
                    parking[best_i]->car->GetNavigationPoints(0.5f, p1, p2, p3, p4);
                    p1 *= parking[best_i]->car->frame->GetMatrix();
                    p2 *= parking[best_i]->car->frame->GetMatrix();
                    p3 *= parking[best_i]->car->frame->GetMatrix();
                    p4 *= parking[best_i]->car->frame->GetMatrix();
                    if ((p1 - array[i]->GetPos()).Magnitude2() < (p3 - array[i]->GetPos()).Magnitude2())
                    {
                        array[i]->way[2] = p2;
                        array[i]->way[1] = p1;
                    }
                    else
                    {
                        array[i]->way[2] = p4;
                        array[i]->way[1] = p3;
                    }
                    array[i]->num_way = 3;
                    array[i]->detour = false;
                    for (int k = 0; k < 3; k++)
                    {
                        p1 = array[i]->way[k];
                        p1.y += 1.0f;
                        if (gifCollision.TestLineV(p1, S_vector(0.0f, -3.0f, 0.0f), &p2, NULL, 0, 0))
                        {
                            array[i]->way[k] = p2;
                            array[i]->way[k].y += 0.01f;
                        }
                    }
                    array[i]->SetNewNode();
                    return;
                }
            }
        }
    }
}

// The PC's nine taxis, from the last one (PS2 has eleven, from a table of its own)
// FUNCTION: GAME 0x44f740
void C_traffic_generator::PlayerInTaxi(C_car *car)
{
    player_in_taxi = false;
    if (!car)
        return;
    const char *taxis[] = {
        // STRING: GAME 0x6326a8
        "taxi",
        // STRING: GAME 0x63269c
        "hotrodp4",
        // STRING: GAME 0x632690
        "hotrodp5",
        // STRING: GAME 0x632684
        "tbirdold",
        // STRING: GAME 0x63267c
        "fordhot",
        // STRING: GAME 0x632670
        "phantomtaxi",
        // STRING: GAME 0x632664
        "hotrodp2",
        // STRING: GAME 0x632654
        "fordapicktaxi",
        // STRING: GAME 0x632648
        "blackdragon",
    };
    int i = sizeof(taxis) / sizeof(*taxis);
    while (i--)
    {
        if (!_stricmp(car->GetModelName(), taxis[i]))
        {
            player_in_taxi = true;
            return;
        }
    }
}

// A passenger for the player's taxi: a pedestrian of the sidewalk ahead of it waves (the timer set again, at once if
// two wave already)
// FUNCTION: GAME 0x44f7d0
void C_traffic_generator::GeneratePassengerForTaxi()
{
    taxi_timer = rnd(4) * 524 + 500;
    C_game *game = act_mission->GetGame();
    if (!game->GetPlayer())
        return;
    C_car *car = game->GetPlayer()->GetCar();
    if (!car || car->GetType() != ACTOR_CAR)
        return;
    if (mafiaIndicators.IsShown(INDF_TIMER))
        return;
    if (game->GetPlayer()->GetSeat())
        return;
    if (car->GetSpeed() > 20.0f)
        return;
    if (game->GetTaxiPoints().size() < 1)
        return;
    if (act_mission->GetGame()->GetShvestky()->GetActive() &&
        act_mission->GetGame()->GetShvestky()->PocetNasranych(game->GetPlayer()) > 0)
        return;
    for (int s = 1; s < (int)car->GetSeats().size(); s++)
    {
        if (car->GetOwner(s))
            return;
    }
    int waving_count = 0;
    for (int j = array.size(); j--;)
    {
        if (array[j]->IsWaving())
            waving_count++;
    }
    if (waving_count > 1)
    {
        taxi_timer += 4000;
        return;
    }
    S_vector pos = car->GetFrame()->GetWorldPos();
    S_vector dir = car->GetFrame()->GetWorldDir();
    int found = -1;
    for (int i = array.size(); i--;)
    {
        if (!IS_POLICE_KIND(array[i]->GetModelTypeChar(2)) && array[i]->GetModelTypeChar(2) != TRAFFIC_KIND_MAFIOSO &&
            array[i]->IsActive() && !array[i]->IsDead() && !array[i]->IsFleeing() && array[i]->GetGenerator() &&
            !array[i]->GetCar() && !array[i]->IsWaving() && array[i]->GetAnim() == ANIM_WALK1 &&
            array[i]->GetAlpha() >= 1.0f && array[i]->IsOnSidewalk())
        {
            S_vector p = array[i]->GetFrame()->GetWorldPos();
            S_vector d = p - pos;
            float dist = d.Magnitude2();
            if (dist > 400.0f && dist < 8100.0f && dir.AngleTo(d) < PI / 5)
            {
                found = i;
                break;
            }
        }
    }
    if (found != -1)
    {
        array[found]->SetWaving(true);
        taxi_timer += 4000;
        I3D_animation_set *set = NULL;
        const char *name;
        switch (rnd(3))
        {
        case 0:
            // STRING: GAME 0x6326b0
            name = "Mavani01 HPT.i3d";
            break;
        case 1:
            // STRING: GAME 0x6326c4
            name = "Mavani02 HPT.i3d";
            break;
        default:
            // STRING: GAME 0x6326d8
            name = "Mavani03 HPT.i3d";
            break;
        }
        anim_cache.Create(name, &set, NULL, NULL);
        if (set)
        {
            array[found]->GetMachine()->SetExtendedAnim(set, 0.9f, 0.0f, false);
            array[found]->GetMachine()->SetExtId(WAVE_ANIM_ID);
            set->Release();
        }
    }
}

// FUNCTION: GAME 0x44fcf0
void C_traffic_generator::EnableTaxiDriver(bool enable)
{
    if (!enable && enable_taxi_driver)
        ZrusVsechnyMavajici();
    enable_taxi_driver = enable;
}

// Ends the waving at a taxi of every pedestrian (PS2's name, Czech: "cancel all the wavers"), from the last one
// FUNCTION: GAME 0x44fd10
void C_traffic_generator::ZrusVsechnyMavajici()
{
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsWaving())
            array[i]->EndMavaniNaTaxi();
    }
}

// PS2's order: the pedestrians forgotten, their animations freed from the last one
// FUNCTION: GAME 0x44fd50
void C_traffic_generator::ClearElements()
{
    array.clear();
    for (int i = anims.size(); i--;)
        delete anims[i];
    anims.clear();
}

// The human made of a pedestrian: its S_human_traffic made or cleared and the frame marked the pedestrian's (the name
// is ours; inline, this file's three: MavaNaTaxi calls its chunk's _Destroy out of line before it, as with a call
// still to come; C_human.cpp and C_shvestky.cpp write the same block out)
static inline void InitTraffic(C_human *human)
{
    if (!human->GetTraffic())
        human->SetTraffic(new S_human_traffic);
    memset(human->GetTraffic(), 0, sizeof(S_human_traffic));
    human->GetTraffic()->traffic_frame = true;
}

// Pedestrians near the human made policemen, for the police to act on (FizlosNamakatDoAkce, Czech slang): each one in
// range (range, or a cone in front of the pedestrian: in_front) and in sight is replaced by an entity of the police,
// put among actors; then the police are told
// FUNCTION: GAME 0x44fde0
void C_traffic_generator::FizlosNamakatDoAkce(C_human *human, uint mode, std::vector<C_actor *> &actors, bool known,
    float range, bool in_front)
{
    if (all_visible)
    {
        for (int i = array.size(); i--;)
        {
            if (array[i]->IsActive() && !array[i]->IsDead() && !array[i]->IsMadeHuman() &&
                IS_POLICE_KIND(array[i]->GetModelTypeChar(2)))
            {
                S_vector d = human->GetFrame()->GetWorldPos() - array[i]->GetFrame()->GetWorldPos();
                float dist = d.Magnitude();
                float reach = range;
                if (in_front)
                {
                    float ang = d.AngleTo(array[i]->GetFrame()->GetWorldDir());
                    if (ang < PI / 2)
                        reach = cos(ang) * (range - 10.0f) + 10.0;
                    else
                        reach = 0.0f;
                }
                if (dist < reach)
                {
                    if (dist > 1.0f)
                    {
                        S_vector p = array[i]->GetFrame()->GetWorldPos();
                        p.y += 1.2f;
                        if (gifCollision.TestLineH(p, d, NULL, NULL, COLF_ALL, COLF2_SEE_THROUGH))
                            continue;
                    }
                    I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                    array[i]->SetAlpha(1.0f);
                    act_mission->GetGame()->DelFrameForShadow(array[i]->GetFrame(), SHADOW_TYPE_HUMAN);
                    model->Duplicate(array[i]->GetFrame());
                    act_mission->GetGame()->AddFrameForShadow(array[i]->GetFrame(), SHADOW_TYPE_HUMAN,
                        (E_shadow_type)(array[i]->GetModelTypeChar(0) == 1 ? SHADOW_MODEL_WOMAN : SHADOW_MODEL_MAN),
                        NULL, NULL);
                    model->SetPos(array[i]->GetPos());
                    model->SetDir(array[i]->GetDir(), 0.0f);
                    model->Update();
                    model->LinkTo(array[i]->GetFrame()->GetParent(), 0);
                    C_entity *entity = new C_entity;
                    entity->SetVoiceType(rnd(2) + HUMAN_VOICE_POLICE);
                    entity->max_properties[HUMAN_PROPERTY_SPEED] = 1.1f;
                    if (entity->Init(model))
                    {
                        entity->SetHumanType(HUMAN_TYPE_POLICE);
                        entity->SetMaxProperty(HUMAN_PROPERTY_MORALE, 1.0f);
                        entity->SetMaxProperty(HUMAN_PROPERTY_AGGRESIVITY, 1.0f);
                        entity->SetMaxProperty(HUMAN_PROPERTY_SIGHT, 0.6f);
                        entity->SetMaxProperty(HUMAN_PROPERTY_SPEED, 0.9f);
                        act_mission->GetGame()->AddTemporaryActor(entity);
                        // The police's revolver: a S&W M&P with 6 rounds loaded and 30 spare
                        S_GameItem item;
                        item.id = GAMEITEM_SW_MP;
                        item.ammo_loaded = 6;
                        item.ammo_spare = 30;
                        item.using_object = NULL;
                        entity->GetInventory().Insert(&item, false);
                        entity->ChangeWeaponModel();
                        actors.push_back(entity);
                        if (array[i]->generator)
                        {
                            InitTraffic(entity);
                            entity->GetTraffic()->element = array[i];
                        }
                        array[i]->SetMadeHuman(true);
                        array[i]->Deactivate();
                        act_mission->GetGame()->shvestky.AddDoRiciActor(entity);
                    }
                    else
                    {
                        entity->Release();
                        model->Release();
                    }
                }
            }
        }
        if (actors.size())
        {
            float reach = 200.0f;
            AIManager.police.MamProVasAkciHosi(human, mode, actors, known, &reach);
        }
    }
}

// The active pedestrians within range hit, by the distance, where the explosion's line reaches the pedestrian or a
// part of its model
// FUNCTION: GAME 0x450450
void C_traffic_generator::Explosion(S_vector &pos, float range, float power)
{
    if (!all_visible)
        return;
    float range_sq = range * range;
    S_vector hit, normal;
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive())
        {
            S_vector dir = array[i]->GetPos() - pos;
            if (!(dir.Magnitude2() > range_sq))
            {
                if (gifCollision.TestLineHStatic(pos, dir, &hit, &normal, 0))
                {
                    int n = array[i]->GetFrame()->NumChildren();
                    for (int j = 0; j < n; j++)
                    {
                        I3D_frame *part = array[i]->GetFrame()->GetChild(j);
                        const S_vector &wp = part->GetWorldPos();
                        if (!gifCollision.TestLineHStatic(pos, wp - pos, &hit, &normal, 0))
                            goto visible;
                    }
                    continue;
                }
            visible:
                float k = 1.0f - dir.Magnitude() / range;
                if (k < 0.0f)
                    k = 0.0f;
                dir.Normalize();
                array[i]->Hit(HIT_EXPLOSION, dir, HIT_PART_BODY, NULL, k * power);
            }
        }
    }
}

// The active pedestrians within range of the fire hurt
// FUNCTION: GAME 0x450780
void C_traffic_generator::Fire(S_vector &pos, float range_sq, float damage)
{
    if (!all_visible)
        return;
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive())
        {
            S_vector dir = array[i]->GetPos() - pos;
            if (!(dir.Magnitude2() > range_sq))
                array[i]->Hit(HIT_FIRE, dir, HIT_PART_BODY, NULL, damage);
        }
    }
}

// From the last one
// FUNCTION: GAME 0x450830
C_traffic_element *C_traffic_generator::GetElemFromFrame(I3D_frame *frm)
{
    for (int i = array.size(); i--;)
    {
        if (array[i]->GetFrame() == frm)
            return array[i];
    }
    return NULL;
}

// The active pedestrians taken out of the game, from the last one
// FUNCTION: GAME 0x450860
void C_traffic_generator::FreeDynCollElements()
{
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive())
            array[i]->Deactivate();
    }
}

// The squared distance of the nearest active, living pedestrian, 1e30 for none
// FUNCTION: GAME 0x4508a0
float C_traffic_generator::GetNearElementDist2(S_vector &pos)
{
    float best = 1e30f;
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive() && !array[i]->IsDead())
        {
            float d = (pos - array[i]->GetPos()).Magnitude2();
            if (d < best)
                best = d;
        }
    }
    return best;
}

// The pedestrian within half a metre, in the horizontal plane, of the point half a step ahead of e, NULL for none
// FUNCTION: GAME 0x450920
C_traffic_element *C_traffic_generator::IsNearElementBefore(C_traffic_element *e)
{
    S_vector ahead = e->GetPos() + e->GetDir() * 0.5f;
    ahead.y = 0.0f;
    for (int i = array.size(); i--;)
    {
        if (array[i] == e || !array[i]->IsActive() || array[i]->IsDead())
            continue;
        S_vector p = array[i]->GetPos();
        p.y = 0.0f;
        if ((ahead - p).Magnitude2() < 0.25f)
            return array[i];
    }
    return NULL;
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_traffic_generator::Update(uint time)
{
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_traffic_generator::NetDirect(uint time)
{
}

// The pedestrians panic at pos
// FUNCTION: GAME 0x4509d0
void C_traffic_generator::NewPanic(S_vector &pos)
{
    last_panic = pos;
    for (int i = array.size(); i--;)
    {
        array[i]->EndMavaniNaTaxi();
        if (array[i]->IsActive() && !array[i]->IsDead())
            array[i]->SetPanic();
    }
}

// Empty on the PC: its calls go to the empty function the linker folded it into (0x4aabe0)
void C_traffic_generator::DetachMesh(I3D_model *model)
{
}

// The pedestrian of the frame panics
// FUNCTION: GAME 0x450a30
void C_traffic_generator::NewPanic(I3D_frame *frm)
{
    C_traffic_element *e = GetElemFromFrame(frm);
    if (e)
    {
        e->EndMavaniNaTaxi();
        if (e->IsActive() && !e->IsDead())
            e->SetPanic();
    }
}

// Each entry of the rail vehicle at a station takes the nearest pedestrian walking about, which turns into a model
// of the vehicle's: the pedestrian is out of the game once the vehicle has it
// FUNCTION: GAME 0x450a60
void C_traffic_generator::RailwayInStation(C_railway *rail, std::vector<rentry> &entries)
{
    for (int k = entries.size(); k--;)
    {
        S_vector away = -entries[k].dir;
        int best = -1;
        float best_dist2 = 225.0f;
        for (int i = array.size(); i--;)
        {
            if (array[i]->IsActive() && !array[i]->IsDead() && !array[i]->IsFleeing() && array[i]->GetGenerator() &&
                array[i]->NumWay() < 0 && !IS_POLICE_KIND(array[i]->GetModelTypeChar(2)) &&
                array[i]->GetModelTypeChar(2) != TRAFFIC_KIND_MAFIOSO && !array[i]->GetDogHead())
            {
                S_vector d = array[i]->GetPos() - entries[k].pos;
                float dist2 = d.Magnitude2();
                if (dist2 < best_dist2 && (float)fabs(array[i]->GetPos().y - entries[k].pos.y) < 2.0f &&
                    away.AngleTo(d) < 1.3f)
                {
                    best_dist2 = dist2;
                    best = i;
                }
            }
        }
        if (best > -1)
        {
            array[best]->SetAlpha(1.0f);
            I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            act_mission->GetGame()->DelFrameForShadow(array[best]->GetFrame(), SHADOW_TYPE_HUMAN);
            model->Duplicate(array[best]->GetFrame());
            act_mission->GetGame()->AddFrameForShadow(array[best]->GetFrame(), SHADOW_TYPE_HUMAN,
                (E_shadow_type)(array[best]->GetModelTypeChar(0) == 1 ? SHADOW_MODEL_WOMAN : SHADOW_MODEL_MAN), NULL,
                NULL);
            model->m_UserData = 0;
            model->SetPos(array[best]->GetFrame()->GetPos());
            model->SetDir(array[best]->GetFrame()->GetDir(), 0.0f);
            model->LinkTo(array[best]->GetFrame()->GetParent(), 0);
            model->Update();
            if (rail->AddPerson(model, entries[k].wagon, entries[k].entry))
                array[best]->Deactivate();
            else
            {
                model->LinkTo(NULL, 0);
                model->Release();
            }
        }
    }
}

// A pedestrian of that model into the game, walking from where the model stands
// FUNCTION: GAME 0x450f00
void C_traffic_generator::AddFreePerson(I3D_model *model, C_actor *act, bool look_ahead)
{
    C_traffic_element *e = new C_traffic_element;
    if (e->SetModel(model))
        e->ActivateFree(true, look_ahead);
}

// A pedestrian of that model getting out of a car: the model half a metre up, walking to the two points
// FUNCTION: GAME 0x450f80
void C_traffic_generator::AddFreePersonFromCar(I3D_model *model, C_actor *act, S_vector &pos, S_vector &dir)
{
    model->SetPos(model->GetPos() + S_vector(0.0f, 0.5f, 0.0f));
    model->Update();
    C_traffic_element *e = new C_traffic_element;
    if (e->SetModel(model))
    {
        e->ActivateFree(true, false);
        e->SetWay(0, dir);
        e->way[1] = pos;
        e->SetNumWay(2);
        e->SetDetour(false);
        e->SetNewNode();
    }
}

// A pedestrian's scream (the voice id - 2 of voices.def in the voice_type) heard from the camera within far_range
// FUNCTION: GAME 0x4510b0
void C_traffic_generator::ElementNewScream(int voice_type, int id, S_vector &pos, float near_range, float far_range,
    float mid, float mid_vol)
{
    if (!global_valid_scream || !isound || t_scream > 100)
        return;
    S_vector cam = act_mission->GetScene()->GetActiveCamera()->GetWorldPos();
    float dx = cam.x - pos.x;
    float dz = cam.z - pos.z;
    if (dx * dx + dz * dz > far_range * far_range)
        return;
    t_scream += 500;
    id -= 2;
    if ((uint)id >= numOfGameVoices)
        return;
    uint sound = gameVoices[id].sounds[voice_type];
    if (!sound)
        return;
    char name[16];
    sprintf(name, "%08lu.wav", sound);
    I3D_sound *snd = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
    if (!snd)
        return;
    if (sound_cache.Open(snd, name, 0, NULL, NULL, NULL) == I3D_OK)
    {
        snd->SetLoop(false);
        snd->SetPos(pos);
        snd->Update();
        snd->SetSoundType(I3DSOUND_POINT);
        snd->SetRange(near_range, far_range, mid, mid_vol);
        snd->SetVolume(mafiaLoadSave.GetSettings().GetSpeechVolume());
        snd->SetOutVol(0.0f);
        snd->SetOn(true, true);
        act_mission->GetGame()->Play3DSound(snd);
    }
    else
        snd->Release();
}

// The pedestrians walking to the car turn away: each gives up its car and walks on from its last point
// FUNCTION: GAME 0x4512a0
void C_traffic_generator::VyfunOdTeMasiny(C_car *car)
{
    if (!car)
        return;
    for (int i = array.size(); i--;)
    {
        if (array[i]->IsActive() && !array[i]->IsDead() && array[i]->GetCar() == car)
        {
            switch (array[i]->NumWay())
            {
            case 0:
                array[i]->SetWay(0, array[i]->GetWay(2));
                array[i]->SetNumWay(2);
                break;
            case 1:
                array[i]->SetWay(0, array[i]->GetWay(2));
                array[i]->SetNumWay(1);
                break;
            default:
                array[i]->SetNumWay(0);
                break;
            }
            array[i]->SetCar(NULL);
            array[i]->SetNewNode();
        }
    }
}

// FUNCTION: GAME 0x4513a0
C_traffic_element::C_traffic_element()
{
    generator = NULL;
    active = false;
    frame = NULL;
    machine = NULL;
}

// Empty. Out of line at PS2's place: the generator's array new and delete name the linker's folded empty function of
// the out-of-line kind (0x4aabe0)
C_traffic_element::~C_traffic_element()
{
}

// Walks around the actor in the way: two points to either side of the walk, the side nearer the next node's line.
// Open: the original's frame is 0x18 bytes larger and keeps the node's position on the FPU for the line
// FUNCTION: GAME 0x451400
bool C_traffic_element::ObejdiTuPicovinu(C_actor *act, I3D_frame *frm)
{
    if (num_way > -1)
    {
        if (!target_human)
            return car ? false : true;
    }
    else if (act)
    {
        switch (act->GetType())
        {
        case ACTOR_PLAYER:
        case ACTOR_ENTITY:
        {
            S_vector fwd = target - pos;
            fwd.Normalize();
            S_vector side(fwd.z, fwd.y, -fwd.x);
            fwd *= 2.0f;
            side *= 1.5f;
            const S_vector &node_pos = act_mission->GetWebPath()->GetNodes()[prev_node].pos;
            float nx = node_pos.x, nz = node_pos.z;
            S_vector2 left(pos.x + side.x, pos.z + side.z);
            S_vector2 right(pos.x - side.x, pos.z - side.z);
            S_vector2 to_target(target.x - nx, target.z - nz);
            S_vector2 np(nx, nz);
            float dl = (float)fabs(left.DistanceToLine(np, to_target));
            float dr = (float)fabs(right.DistanceToLine(np, to_target));
            if (dr < dl)
                side *= -1.0f;
            way[1] = pos + side;
            way[0] = pos + side + fwd;
            num_way = 2;
            detour = true;
            for (int i = num_way; i--;)
            {
                S_vector hit;
                if (gifCollision.TestLineV(way[i] + S_vector(0.0f, 1.0f, 0.0f), S_vector(0.0f, -3.0f, 0.0f),
                    &hit, NULL, 0, 0))
                {
                    way[i] = hit;
                    way[i].y += 0.05f;
                }
            }
            SetNewNode();
            return true;
        }
        }
    }
    return false;
}

// The pedestrian's next point: along way while num_way counts down (TryGoToAssHole's walk to a car), then what the
// walk's end asks (a human to talk to, the car to board, a fixed node), else from the node it stands at along one of the
// web's connections its flags take: the one turning most away from the last panic if it flees, or a random one but the
// way back, and the target a random way across the node's width
// FUNCTION: GAME 0x451860
bool C_traffic_element::SetNewNode()
{
    if (num_way > -1)
    {
        if (--num_way < 0)
        {
            if (target_human)
            {
                running = false;
                wait_time = 3000;
                if (act_mission->GetGame()->GetShvestky()->DalsiChalpiDoPartie(target_human, POLICEACT_KILL_CAR,
                    200.0f))
                {
                    if (target_human == act_mission->GetGame()->GetPlayer())
                        mafiaIndicators.ConsoleAddTextByID(0x836, 0xffff0000);
                    C_traffic_generator::ElementNewScream(voice, rnd(3) + VOICE_CALL_POLICE, pos, 1.0f, 30.0f, 0.4f,
                        0.5f);
                }
                target_human = NULL;
                return true;
            }
            if (car)
            {
                I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                SetAlpha(1.0f);
                act_mission->GetGame()->DelFrameForShadow(frame, SHADOW_TYPE_HUMAN);
                model->Duplicate(frame);
                act_mission->GetGame()->AddFrameForShadow(frame, SHADOW_TYPE_HUMAN,
                    (E_shadow_type)(model_type[0] == 1 ? SHADOW_MODEL_WOMAN : SHADOW_MODEL_MAN), NULL, NULL);
                model->LinkTo(frame->GetParent(), 0);
                C_traffic_car::ChodDoRici(model, car);
                car = NULL;
                Deactivate();
                return true;
            }
            if (detour)
            {
                C_web_path *wp = act_mission->GetWebPath();
                target = wp->GetNodes()[node].GetPos();
                node_width = (wp->GetNodes()[node].width & 0xffff) / 100.0f;
                return true;
            }
            C_web_path *wp = act_mission->GetWebPath();
            int n = wp->GetNearNode(pos, -1.0f, web_flags);
            if (n != -1)
            {
                node = n;
                target = wp->GetNodes()[n].GetPos();
                node_width = (wp->GetNodes()[n].width & 0xffff) / 100.0f;
                return true;
            }
        }
        else
            target = way[num_way];
        return true;
    }
    C_web_path *wp = act_mission->GetWebPath();
    if (fleeing)
    {
        S_vector away = pos - C_traffic_generator::last_panic;
        float best = 10.0f;
        C_web_node *n = &wp->nodes[node];
        for (int i = n->NumConns(); i--;)
        {
            C_web_connection *c = n->GetConn(i);
            if (web_flags & c->GetFlags())
            {
                float a = (wp->GetNodes()[c->GetNode()].GetPos() - pos).AngleTo(away);
                if (a < best)
                {
                    best = a;
                    prev_node = node;
                    node = c->GetNode();
                    target = wp->GetNodes()[node].GetPos();
                }
            }
        }
        if (best > 5.0f)
        {
            int t = prev_node;
            prev_node = node;
            node = t;
            target = wp->GetNodes()[node].GetPos();
        }
    }
    else
    {
        C_web_node *n = &wp->nodes[node];
        int cnt = 0;
        for (int i = n->NumConns(); i--;)
        {
            C_web_connection *c = n->GetConn(i);
            if ((web_flags & c->GetFlags()) && c->GetNode() != prev_node)
                cnt++;
        }
        if (cnt)
        {
            int r = rnd(cnt);
            for (int i = n->NumConns(); i--;)
            {
                C_web_connection *c = n->GetConn(i);
                if ((web_flags & c->GetFlags()) && c->GetNode() != prev_node)
                {
                    if (r == 0)
                    {
                        prev_node = node;
                        node = c->GetNode();
                        target = wp->GetNodes()[node].GetPos();
                        break;
                    }
                    r--;
                }
            }
        }
        else
        {
            int t = prev_node;
            prev_node = node;
            node = t;
            target = wp->GetNodes()[node].GetPos();
        }
    }
    S_vector d = wp->GetNodes()[node].GetPos() - wp->GetNodes()[prev_node].GetPos();
    S_vector side(-d.z, 0.0f, d.x);
    side.Normalize();
    node_width = (wp->GetNodes()[node].width & 0xffff) / 100.0f;
    side *= rnd() * node_width * 0.9f;
    target += side;
    if (wp->GetNodes()[node].GetFlags() & WEBF_PEDESTRIAN)
        web_flags = WEBF_PEDESTRIAN;
    return true;
}

// A pedestrian waving at the player's taxi: it turns to the car, and once the car is slow and near it gets in as the
// taxi's passenger (an entity made of its model with the taxi passenger's script, which the police's board gets as its
// customer); too far from the generator it is deactivated
// FUNCTION: GAME 0x451ff0
void C_traffic_element::MavaNaTaxi(uint time)
{
    C_human *player = act_mission->GetGame()->GetPlayer();
    C_car *taxi;
    if (!player || !(taxi = player->GetCar()) || taxi->GetType() != ACTOR_CAR)
    {
        EndMavaniNaTaxi();
        return;
    }
    float sec = time * .001f;
    float turn = sec * 3.0f;
    S_vector to_car = taxi->GetWorldPos() - frame->GetWorldPos();
    float angle = AngleTo2(S_vector2(to_car.x, to_car.z), S_vector2(dir.x, dir.z));
    float fa = fabs(angle);
    if (fa <= turn || fa < 0.01)
    {
        dir = to_car;
        dir.y = 0.0f;
        dir.Normalize();
        anim_next = ANIM_BREATH01A;
    }
    else
    {
        if (angle > 0.0f)
        {
            turn *= -1.0f;
            anim_next = ANIM_RIGHT1;
        }
        else
            anim_next = ANIM_LEFT1;
        RotateDir(dir, turn);
    }
    dir = to_car;
    frame->SetDir(dir, 0.0f);
    frame->Update();
    SetAnim();
    frame->Tick(time);
    if (machine->IsActive())
        machine->Tick(time);
    if (taxi->GetSpeed() < 0.5f && to_car.x * to_car.x + to_car.y * to_car.y + to_car.z * to_car.z < 100.0f)
    {
        bool male = true;
        char name[64];
        I3D_frame *back = frame->FindChildFrame("back1", ENUMF_ALL);
        if (back)
        {
            strcpy(name, back->GetProperty());
            if (strlen(name) >= 3)
            {
                uchar kind = (uchar)(name[0] - 'A');
                if (kind == 1)
                    male = false;
            }
        }
        I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
        act_mission->GetGame()->DelFrameForShadow(frame, SHADOW_TYPE_HUMAN);
        model->Duplicate(frame);
        act_mission->GetGame()->AddFrameForShadow(frame, SHADOW_TYPE_HUMAN,
            (E_shadow_type)(model_type[0] == 1 ? SHADOW_MODEL_WOMAN : SHADOW_MODEL_MAN), NULL, NULL);
        model->SetPos(frame->GetPos());
        model->SetRot(frame->GetRot());
        model->LinkTo(frame->GetParent(), 0);
        model->Update();
        model->SetOn(true);
        C_entity *entity = new C_entity;
        if (entity->Init(model))
        {
            entity->voice_type = (male ? HUMAN_VOICE_TRAFFIC_MALE : HUMAN_VOICE_TRAFFIC_FEMALE) + rnd(3);
            entity->SetHumanType(HUMAN_TYPE_CIVILIAN);
            C_chunk chunk;
            // STRING: GAME 0x6326f8
            if (chunk.OpenFile("system\\taxi_pas.dat", false))
            {
                entity->LoadSourceCode(&chunk);
                char *source = entity->GetSource();
                if (source && strlen(source))
                {
                    int index = 0;
                    C_game *game = act_mission->GetGame();
                    if (game->GetTaxiPoints().size())
                    {
                        int tries = 0;
                        S_vector d;
                        do
                        {
                            tries++;
                            index = rnd(game->GetTaxiPoints().size());
                            S_vector p = game->GetTaxiPoints()[index]->GetWorldPos();
                            d = frame->GetWorldPos() - p;
                            if (d.Dot(d) > 250000.0f)
                                break;
                        } while (tries < 10);
                    }
                    ushort from = act_mission->GetRoads()->GetNearNode(game->GetTaxiPoints()[index]->GetWorldPos()) |
                        NEARNODE_FLAG;
                    ushort to = act_mission->GetRoads()->GetNearNode(frame->GetWorldPos()) | NEARNODE_FLAG;
                    std::vector<ushort> path;
                    float total = 1000.0f;
                    if (act_mission->GetRoads()->FindPath(from, to, path) && path.size() > 1)
                    {
                        total = 0.0f;
                        for (int i = path.size() - 1; i--;)
                        {
                            S_vector p1 = act_mission->GetRoads()->GetPos(path[i + 1]);
                            S_vector p2 = act_mission->GetRoads()->GetPos(path[i]);
                            total += (p2 - p1).Magnitude();
                        }
                    }
                    int t = 20 - (int)(total * (-1.0f / 13.8f));
                    int minutes = (t / 60 + 1) * 60;
                    int d2 = ((int)total / 1000 + 1) * 200;
                    char *buf = new char[strlen(source) + 0x80];
                    sprintf(buf, source, game->taxi_points[index]->GetName(), game->taxi_points[index]->GetName(),
                        minutes, d2, d2, 12, 0, 0, minutes);
                    entity->SetSourceCode(buf);
                    delete[] buf;
                }
                chunk.Close();
            }
            act_mission->GetGame()->AddTemporaryActor(entity);
            InitTraffic(entity);
            AIManager.police.TuMasZakaznika(entity);
            act_mission->GetGame()->taxi_passenger = entity;
        }
        else
        {
            entity->Release();
            model->Release();
        }
        C_traffic_generator::ZrusVsechnyMavajici();
        Deactivate();
        C_traffic_generator::taxi_timer = 20000;
    }
    else if (dist > max_dist * max_dist)
        Deactivate();
}

// Ends the waving at the taxi: the waving animation (0xdca9, the machine's extended one) taken off
// FUNCTION: GAME 0x452ca0
void C_traffic_element::EndMavaniNaTaxi()
{
    if (machine->GetExtId() == WAVE_ANIM_ID)
        machine->DelExtendedAnim(4.0f);
    waving = false;
}

// The end of an animation with nothing queued, or of the timed state (Tick, twice): a pedestrian without health is
// taken out of the collision and the shadows and stays lying; the others walk on or go on with the panic
inline void C_traffic_element::EndOfAnim()
{
    if (energy > 0.0f)
    {
        if (!fleeing || !mega_panic)
        {
            anim_once = false;
            anim_next = running ? ANIM_RUN1 : ANIM_WALK1;
            return;
        }
        switch (mega_panic)
        {
        case 1:
            anim_next = ANIM_TRAFFIC_PANIKA_DREP_DOLU;
            anim_after = ANIM_TRAFFIC_PANIKA_DREP_STATIV;
            break;
        case 2:
            anim_next = ANIM_TRAFFIC_PANIKA_NA4_DOLU;
            anim_after = ANIM_TRAFFIC_PANIKA_NA4_STATIV;
            break;
        case 3:
            anim_next = ANIM_TRAFFIC_PANIKA_LEH_DOLU;
            anim_after = ANIM_TRAFFIC_PANIKA_LEH_STATIV;
            break;
        }
        anim_after_once = false;
        anim_once = false;
    }
    else
    {
        gifCollision.DynErase(&coll);
        in_coll = false;
        dead = true;
        act_mission->game->DelFrameForShadow(frame, SHADOW_TYPE_HUMAN);
        anim_once = false;
    }
}

// DistanceToLine for the pedestrian's sidestep. The final length adds X and Z first at 0x45614b.
static __forceinline float SideStepDistance(const S_vector &point, const S_vector &start, const S_vector &seg)
{
    float len = seg.Magnitude2();
    if (len < MRG_ZERO)
        return -1e+16f;
    float u = seg.Dot(point - start) / len;
    return (start + seg * u - point).MagnitudeXZY();
}

// The two neck directions use X, Z, Y at 0x453f35 and 0x45402d.
static __forceinline void NormalizeNeckDirection(S_vector &v)
{
    float sq = v.x * v.x + v.z * v.z;
    sq += v.y * v.y;
    if (fabs(sq - 1.0f) < MRG_ZERO)
        return;
    if (sq < MRG_ZERO) {
        if (v.x != 0.0f)
            v.x = v.x < 0.0f ? -1.0f : 1.0f;
        else if (v.z != 0.0f)
            v.z = v.z < 0.0f ? -1.0f : 1.0f;
        else
            v.y = v.y < 0.0f ? -1.0f : 1.0f;
        return;
    }
    sq = 1.0f / (float)sqrt(sq);
    v.x *= sq;
    v.y *= sq;
    v.z *= sq;
}

// The pedestrian by the time passed: falling, the model's animations and the track's collisions, the panic, the cars
// that come near (a car is driven while its driver's seat has a mass), the walk along the web's nodes with its detours
// around the player, the cars and the other pedestrians
// FUNCTION: GAME 0x452cd0
void C_traffic_element::Tick(uint time)
{
    int actor_index;
    int remaining;
    // The mission's game, scene and web are read as its members here, not through GetGame() and the others: the
    // original's code is worse with the accessors. The shared locals: time in ms and in seconds (set where the pedestrian is alive and not falling), the step the
    // walk takes (a speed of the walk, the scale and the time), and the vector to the point it walks to
    float fms;
    float t;
    float collision_distance;
    float spd;
    S_vector d;
    bool blocked;
    S_matrix m1;

    // The alpha of the pedestrian near the camera is made full
    if (dist < 400.0f && alpha < 1.0f)
    {
        alpha = 1.0f;
        SetAlpha(1.0f);
    }
    if (active && frame)
    {
        // A dead one is taken out once it is out of its range
        if (dead)
        {
            if (dist > max_dist * max_dist)
            {
                Deactivate();
                return;
            }
        }
        else if (fall_speed > 0.0f)
        {
            // Falling (fall_speed, the speed): down onto the ground, a splash and a sound at the water, gone at
            // 50
            float tt = (float)time * .001f;
            fall_speed += 8.9f * tt;
            float dy = fall_speed * tt;
            gifCollision.DynSetNextCollOwner(&coll, 0);
            S_vector hit_pos;
            S_vector hit_normal;
            S_vector line;
            line.x = 0.0f;
            line.y = -dy;
            line.z = 0.0f;
            g_collision_header *hit = (g_collision_header *)gifCollision.TestLineV(pos, line, &hit_pos, &hit_normal,
                COLF_ALL, 0);
            gifCollision.DynSetNextCollOwner(NULL, 0);
            if (hit)
            {
                if (hit->material == MAT_WATER_DEATH)
                {
                    if (act_mission->GetOptions().particles >= OPTION_MEDIUM)
                    {
                        S_vector splash_dir;
                        splash_dir.x = 0.0f;
                        splash_dir.y = 0.0f;
                        splash_dir.z = 1.0f;
                        act_mission->effects->CreateParticle(PARTICLE_WATER_SPLASH, hit_pos, splash_dir, 0, NULL);
                    }
                    if (act_mission->GetOptions().game_sounds >= OPTION_MEDIUM)
                    {
                        const S_vector &fp = frame->GetWorldPos();
                        const S_vector &cp = act_mission->scene->GetActiveCamera()->GetWorldPos();
                        float dx = cp.x - fp.x;
                        float dy2 = cp.y - fp.y;
                        float dz = cp.z - fp.z;
                        if (dy2 * dy2 + dz * dz + dx * dx < 900.0f)
                        {
                            I3D_sound *const &sound = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
                            if (sound)
                            {
                                sound->SetPos(hit_pos);
                                sound_table.ConstructSound(sound, SOUND_WATER_SPLASH);
                                sound->SetVolume(0.6f);
                                sound->SetOn(true);
                                act_mission->game->Play3DSound(sound);
                            }
                        }
                    }
                    pos.y -= dy;
                }
                else
                {
                    fall_speed = -1.0f;
                    pos.y = hit_pos.y;
                    no_ground_count = 0;
                }
            }
            else
                pos.y -= dy;
            frame->SetPos(pos);
            frame->SetDir(dir, 0.0f);
            frame->Update();
            act_mission->scene->SetFrameSectorPos(frame, frame->GetWorldPos());
            const S_vector &world_pos = frame->GetWorldPos();
#pragma inline_depth(0)
            ((I3D_bsphere &)coll.bsphere).pos = world_pos + S_vector(0.0f, 0.9f, 0.0f);
#pragma inline_depth()
            inv_matrix = frame->GetMatrix();
            inv_matrix.Invert();
            if (!coll_wait && in_coll)
                gifCollision.DynUpdate(&coll);
            frame->Tick(time);
            if (machine->IsActive())
                machine->Tick(time);
            if (fall_speed > 50.0f)
            {
                Deactivate();
                return;
            }
        }
        else if (hit_wait)
        {
            // Waiting after a car hit it (wait_time, the time left): once it is over and no car is near any
            // more, it gets up
            if (machine->IsActive())
                machine->Tick(time);
            frame->Tick(time);
            if (wait_time > 0)
            {
                wait_time -= time;
                if (wait_time < 0)
                    wait_time = 0;
                return;
            }
            hit_wait = false;
            for (actor_index = C_actor::global_actors.size(); actor_index--;)
            {
                C_actor *a = C_actor::global_actors[actor_index];
                if (a->type == ACTOR_CAR && a->act_state != ACTSTATE_NONE)
                {
                    const S_vector &cp = a->GetFrame()->GetWorldPos();
                    float dx = cp.x - pos.x;
                    float dy2 = cp.y - pos.y;
                    float dz = cp.z - pos.z;
                    if (dx * dx + dy2 * dy2 + dz * dz < 16.0f)
                    {
                        hit_wait = true;
                        break;
                    }
                }
            }
            if (hit_wait)
                wait_time = rnd(200) + 500;
            else
            {
                anim_after = 0;
                anim_next = ANIM_TRAFFIC_PANIKA_LEH_NAHORU;
                SetAnim();
            }
            float r2 = max_dist * max_dist;
            if (dist > r2)
            {
                Deactivate();
                return;
            }
        }
        else
        {
            // Run over by a car (hit_car): the fall, and the police are told. A wave at the taxi goes on.
            if (!in_coll && energy > 0.0f && hit_car && hit_car->speed < 10.0f)
            {
                const S_vector &cp = hit_car->GetFrame()->GetWorldPos();
                float dx = pos.x - cp.x;
                float dy2 = pos.y - cp.y;
                float dz = pos.z - cp.z;
                if (dx * dx + dy2 * dy2 + dz * dz < 4.0f)
                {
                    anim_next = ANIM_TRAFFIC_PANIKA_LEH_STATIV;
                    machine->prev_track = -1;
                    machine->track = -1;
                    coll_wait = 2;
                    SetAnim();
                    hit_wait = true;
                    wait_time = 1000;
                    C_game *game = act_mission->GetGame();
                    if (!game->GetShvestky()->active)
                        return;
                    game->GetShvestky()->NextNaSrackySoudruh(hit_car->GetOwner(0));
                    return;
                }
            }
            if (waving)
            {
                C_game *game = act_mission->GetGame();
                if (!game->GetShvestky()->active)
                    return;
                if (game->GetShvestky()->PocetNasranych(game->player) > 0)
                {
                    C_traffic_generator::ZrusVsechnyMavajici();
                    return;
                }
                MavaNaTaxi(time);
                return;
            }

            // The car it walks to drives off: a new node. Its alpha fades; out of sight too long or out of its
            // range it is taken out.
            if (car && car->GetSeats()[0].mass > 0.01f)
            {
                car = NULL;
                num_way = 0;
                SetNewNode();
            }
            velocity.x = 0.0f;
            velocity.y = 0.0f;
            velocity.z = 0.0f;
            if (keep_alive)
                keep_alive--;
            if (alpha_dir)
            {
                alpha += (float)alpha_dir * time * .001f;
                if (alpha > 1.0f)
                {
                    alpha = 1.0f;
                    alpha_dir = 0;
                }
                else if (alpha < 0.0f)
                {
                    alpha = 0.0f;
                    alpha_dir = 0;
                    Deactivate();
                    return;
                }
                SetAlpha(alpha);
            }
            visible = act_mission->render_number == frame->m_RenderNumber;
            if (visible)
                invisible_time = 0;
            else
                invisible_time += time;
            if (!visible && !generator && !keep_alive && invisible_time > 10000)
            {
                Deactivate();
                return;
            }
            if (alpha_dir >= 0 && !keep_alive && dist > max_dist * max_dist)
            {
                if (visible)
                    alpha_dir = -1;
                else
                {
                    Deactivate();
                    return;
                }
            }
            if (anim_next != anim)
                SetAnim();

            // The animations' tick: a track moves it, as far as the collisions let it (its move is added to
            // machine->track_offset); the end of an animation gives the next, or EndOfAnim
            if (machine)
            {
                if (machine->IsActive())
                {
                    uint r = machine->Tick(time);
                    if (machine && (machine->track != -1 || machine->prev_track != -1))
                    {
#pragma inline_depth(0)
                        // Both animation paths call the vector helpers out of line.
                        S_vector mv(pos.x - anim_pos.x, pos.y - anim_pos.y, pos.z - anim_pos.z);
                        if (mv.Magnitude2() > 0.0049f)
#pragma inline_depth()
                        {
                            gifCollision.DynSetNextCollOwner(&coll, 0);
                            S_vector hp;
                            S_vector hn;
#pragma inline_depth(0)
                            int h = gifCollision.TestSphereB(anim_pos + S_vector(0.0f, 0.6f, 0.0f), mv, 0.5f, &hp,
                                &hn, DYNCOLLF_UPPER, 0);
#pragma inline_depth()
                            gifCollision.DynSetNextCollOwner(NULL, 0);
                            if (h)
                            {
#pragma inline_depth(0)
                                hp -= S_vector(0.0f, 0.6f, 0.0f);
#pragma inline_depth()
                                S_vector &track_offset = machine->GetTrackOffset();
#pragma inline_depth(0)
                                track_offset += hp - pos;
#pragma inline_depth()
                                pos = hp;
                            }
                        }
                        UpdateModel();
                    }
                    if (r & 1)
                    {
                        const bool no_followup = anim_after == 0;
                        if (no_followup)
                        {
                            EndOfAnim();
                            return;
                        }
                        anim_next = anim_after;
                        anim_after = 0;
                        anim_once = anim_after_once;
                    }
                }
            }

            // The model's tick, while it is seen, moved by a track or in a timed state (anim_once): the neck
            // (dog_head is set) made small; a track again moves it (collisions) and that is all
            if (visible || (GetMachine() && (GetMachine()->track != -1 || GetMachine()->prev_track != -1)) ||
                anim_once)
            {
                frame->Tick(time);
                if (dog_head)
                {
                    I3D_frame *nk = frame->FindChildFrame("neck", ENUMF_ALL);
                    if (nk)
                    {
                        S_vector sc = nk->GetScale();
                        if (sc.x > 0.02f)
                        {
                            nk->SetScale(S_vector(0.01f, 0.01f, 0.01f));
                            nk->Update();
                        }
                    }
                }
            }
            if (GetMachine() && (GetMachine()->track != -1 || GetMachine()->prev_track != -1))
            {
#pragma inline_depth(0)
                S_vector mv(pos.x - anim_pos.x, pos.y - anim_pos.y, pos.z - anim_pos.z);
                if (mv.Magnitude2() > 0.0049f)
#pragma inline_depth()
                {
                    gifCollision.DynSetNextCollOwner(&coll, 0);
                    S_vector hp;
                    S_vector hn;
#pragma inline_depth(0)
                    int h = gifCollision.TestSphereB(anim_pos + S_vector(0.0f, 0.6f, 0.0f), mv, 0.5f, &hp, &hn,
                        DYNCOLLF_UPPER, 0);
#pragma inline_depth()
                    gifCollision.DynSetNextCollOwner(NULL, 0);
                    if (h)
                    {
#pragma inline_depth(0)
                        hp -= S_vector(0.0f, 0.6f, 0.0f);
#pragma inline_depth()
                        S_vector &track_offset = machine->GetTrackOffset();
#pragma inline_depth(0)
                        track_offset += hp - pos;
#pragma inline_depth()
                        pos = hp;
                    }
                }
                UpdateModel();
                return;
            }

            // The timed state (anim_once, anim_time the time left) ends: dead where the health is gone, else
            // the animation of the panic (EndOfAnim, as at the end of an animation)
            if (anim_once)
            {
                anim_time -= time;
                const bool playing = anim_time > 0;
                if (playing)
                    return;
                EndOfAnim();
                return;
            }

            // Fleeing (the panic of last_panic's place): screams and a stronger panic by the distance; it ends
            // with the time (panic_time) or far away; the animation of a state of the panic (mega_panic)
            if (fleeing)
            {
                float dx = C_traffic_generator::last_panic.x - pos.x;
                float dy2 = C_traffic_generator::last_panic.y - pos.y;
                float dz = C_traffic_generator::last_panic.z - pos.z;
                float d2 = dz * dz + dy2 * dy2 + dx * dx;
                if (!mega_panic)
                {
                    if (d2 < 625.0f && rnd(100) == 0)
                        SetMegaPanic(rnd(3) + 1);
                    if (!mega_panic && rnd(100) == 0)
                    {
                        if (rnd(10) == 0)
                            C_traffic_generator::ElementNewScream(voice, rnd(4) + VOICE_PANIC_B3, pos, 1.0f, 45.0f,
                                0.3f, 0.3f);
                        else
                            C_traffic_generator::ElementNewScream(voice, rnd(4) + VOICE_PANIC_42, pos, 1.0f, 55.0f,
                                0.3f, 0.3f);
                    }
                }
                panic_time -= time;
                if (panic_time <= 0 || d2 > 2500.0f)
                {
                    fleeing = false;
                    running = false;
                }
                if (mega_panic)
                {
                    if (!fleeing)
                    {
                        switch (mega_panic)
                        {
                        case 1:
                            anim_next = ANIM_TRAFFIC_PANIKA_DREP_NAHORU;
                            break;
                        case 2:
                            anim_next = ANIM_TRAFFIC_PANIKA_NA4_NAHORU;
                            break;
                        case 3:
                            anim_next = ANIM_TRAFFIC_PANIKA_LEH_NAHORU;
                            break;
                        }
                    }
                    return;
                }
            }

            // The neck turns towards what it looks at (look_at, a frame; neck_reset, it turns back) by the
            // time passed
            if (energy < 0.0f)
                return;
            fms = (float)time;
            t = fms * .001f;
            if (neck_reset || look_at)
            {
                I3D_frame *nk = NULL;
                S_vector look(0.0f, 0.0f, 1.0f);
                if (look_at)
                {
                    nk = frame->FindChildFrame("neck", ENUMF_ALL);
                    if (nk)
                    {
                        look = look_at->GetWorldPos() - nk->GetWorldPos();
                        m1 = frame->GetMatrix();
                        m1(3).x = m1(3).y = m1(3).z = 0.0f;
                        m1.Invert();
                        look *= m1;
                    }
                }
                S_quat neck_rot = neck->GetRot1();
                m1 = neck_rot.RotationMatrix();
                S_vector cur = m1(2);
                bool turn = true;
                float ang = cur.AngleTo(look);
                if (ang < 0.1f)
                {
                    neck->SetDir(look, 0.0f);
                    neck_reset = false;
                    turn = false;
                }
                if (look.AngleTo(S_vector(0.0f, 0.0f, 1.0f)) > 1.3f)
                {
                    look = S_vector(0.0f, 0.0f, 1.0f);
                    look_at = NULL;
                    neck_reset = true;
                    ang = cur.AngleTo(look);
                    if (ang < 0.1f)
                        goto neck_done;
                }
                if (turn)
                {
                    // 0x453f09 scales the elapsed time before dividing by the angle.
                    float f = fms * (PI / 1000.0f);
                    f /= ang;
                    NormalizeNeckDirection(look);
                    NormalizeNeckDirection(cur);
                    float g = 1.0f - f;
                    look = cur * g + look * f;
                    neck->SetDir(look, 0.0f);
                }
            }
neck_done:

            // A car that would run it over (honking or coming near) makes it step aside: an animation by the
            // angle to the car's way and a scream
            {
                C_car *near_car = NULL;
                // Keep the same actor list across callbacks for this scan (0x4541c9).
                std::vector<C_actor *> &actors = act_mission->game->GetActiveActors();
                for (actor_index = actors.size(); actor_index--;)
                {
                    C_actor *a = actors[actor_index];
                    if (a->type == ACTOR_CAR)
                    {
                        collision_distance = 10.0f;
                        if (((C_car *)a)->speed > 1.0f)
                            collision_distance = 50.0f;
                        if (C_traffic_generator::t_horn <= 0)
                            collision_distance = -1.0f;
                        near_car = ((C_car *)a)->ChcesMeSejmout(pos, collision_distance);
                        if (near_car)
                        {
                            if (C_traffic_generator::t_horn)
                                goto check_tracks;
                            float r = 900.0f;
                            // This car uses XYZ for direction and XZY for distance. The traffic car below uses YZX and ZYX.
                            float ca = dir.AngleTo(near_car->GetFrame()->GetWorldDirXYZ());
                            if (ca < PI / 4.0)
                                r = 540.0f;
                            if (ca < PI * 3.0 / 4.0)
                                r *= 0.8f;
                            if (!((near_car->GetFrame()->GetWorldPos() - pos).Magnitude2XZY() > r))
                                goto check_tracks;
                            near_car = NULL;
                        }
                    }
                    else if (a->type == ACTOR_TRAFFIC_CAR)
                    {
                        near_car = ((C_traffic_car *)a)->ChcesMeSejmout(pos);
                        if (near_car)
                        {
                            if (C_traffic_generator::t_horn)
                                goto check_tracks;
                            float r = 400.0f;
                            float ca = dir.AngleTo(near_car->GetFrame()->GetWorldDir());
                            if (ca < PI / 4.0)
                                r = 200.0f;
                            if (ca < PI * 3.0 / 4.0)
                                r *= 0.75f;
                            if (!((near_car->GetFrame()->GetWorldPos() - pos).Magnitude2() > r))
                                goto check_tracks;
                            near_car = NULL;
                        }
                    }
                }
                if (!near_car)
                    goto wait_or_walk;
check_tracks:
                if (machine->track == -1 && machine->prev_track == -1 && !anim_once)
                {
                    const S_vector &cd = near_car->GetVelocity();
                    float ca = dir.AngleTo(cd);
                    if (ca < PI / 4)
                        anim_next = ANIM_USKOK_LEFT_BACK;
                    else if (ca > PI * 3 / 4)
                        anim_next = ANIM_USKOK_RIGHT_FRONT;
                    else
                    {
                        if (AngleTo2(S_vector2(dir.x, dir.z), S_vector2(cd.x, cd.z)) > 0.0f)
                            anim_next = ANIM_USKOK_BACK_RIGHT;
                        else
                            anim_next = ANIM_USKOK_FRONT_LEFT;
                    }
                    S_vector2 pp(pos.x, pos.z);
                    S_vector2 cp2(near_car->GetPos().x, near_car->GetPos().z);
                    S_vector2 side(-cd.z, cd.x);
#pragma inline_depth(0)
                    float length = side.Magnitude();
#pragma inline_depth()
                    if (length > MRG_ZERO)
                    {
                        side.x /= length;
                        side.y /= length;
                    }
                    float projection = side.Dot(pp);
#pragma inline_depth(0)
                    if (projection - cp2.Dot(side) < 0.0f)
#pragma inline_depth()
                        anim_next++;
                    if (anim_next != anim)
                        SetAnim();
                    C_traffic_generator::ElementNewScream(voice, rnd(6) + VOICE_JUMP_ASIDE, pos, 5.0f, 40.0f, 0.5f,
                        0.4f);
                    return;
                }
            }

wait_or_walk:
            // Waiting (wait_time); then the walk along the node's line (line_walk), until it has gone too far
            // from the line (node_width)
            if (wait_time > 0)
            {
                anim_next = ANIM_BREATH01A;
                wait_time -= time;
                if (wait_time < 0)
                    wait_time = 0;
                return;
            }
            if (line_walk)
            {
                anim_next = ANIM_STRAFL1;
                C_web_node *na = &act_mission->web_path->nodes[prev_node];
                C_web_node *nb = &act_mission->web_path->nodes[node];
                S_vector waypoint;
                S_vector seg = nb->GetPos() - na->GetPos();
                S_vector mv = S_vector(-dir.z, 0.0f, dir.x) * t;
                seg.Normalize();
                waypoint = mv + pos;
                // DistanceToLine with the same out-of-line vector operations as 0x454ac8 and 0x454b05.
                S_vector origin;
                origin = na->GetPos();
                float len2 = seg.Magnitude2();
                float dl;
                if (len2 < MRG_ZERO)
                    dl = -1e+16f;
                else
                {
#pragma inline_depth(0)
                    const S_vector delta = waypoint - origin;
#pragma inline_depth()
                    // VC6 adds Z and Y before X here (0x454af6).
                    float u = seg.Dot(delta) / len2;
#pragma inline_depth(0)
                    dl = (origin + seg * u - waypoint).Magnitude();
#pragma inline_depth()
                }
                pos = waypoint;
                if (dl > node_width)
                {
                    // The original 0x454b4b-0x454b61 evaluates rnd(500)+500 and only then stores
                    // line_walk = false (mov [ebp+0x194],0 at 0x454b5a comes after call 0x408450 /
                    // add eax,0x1f4); the donor de7efb780 C_person_traffic.cpp writes wait_time first.
                    wait_time = rnd(500) + 500;
                    line_walk = false;
                    return;
                }
            }

            // Turning in place towards its point (turning), until it faces it: then it waits 10 s
            if (turning)
            {
                float a = AngleTo2(S_vector2(-(target.z - pos.z), target.x - pos.x), S_vector2(dir.x, dir.z));
                float lim = t * 3.0f;
                if (fabs(a) <= lim || fabs(a) < 0.01)
                {
                    wait_time = 10000;
                    return;
                }
                if (a > 0.0f)
                {
                    anim_next = ANIM_RIGHT1;
                    lim = lim * -1.0f;
                }
                else
                    anim_next = ANIM_LEFT1;
                RotateDir(dir, lim);
            }

            // Now and then (ground_timer) the ground is looked for: the place of the line, a splash into water
            // (falls on), or a fast car coming along makes it wait; no ground for 4 times makes it fall
            ground_timer -= time;
            if (ground_timer < 0)
            {
                ground_timer = rnd(100) + 100;
                gifCollision.DynSetNextCollOwner(&coll, 0);
                S_vector hp;
                S_vector hn;
                S_vector from;
                from.x = pos.x;
                from.y = pos.y + 1.0f;
                from.z = pos.z;
                S_vector line;
                line.x = 0.0f;
                line.y = -2.5f;
                line.z = 0.0f;
                g_collision_header *hit = (g_collision_header *)gifCollision.TestLineV(from, line, &hp, &hn,
                    COLF_ALL, 0);
                gifCollision.DynSetNextCollOwner(NULL, 0);
                if (hit)
                {
                    pos = hp;
                    on_sidewalk = hit->material == MAT_SIDEWALK;
                    if (hit->material == MAT_WATER_DEATH)
                    {
                        fall_speed = 0.5f;
                        no_ground_count = 0;
                    }
                    else if (!on_sidewalk)
                    {
                        std::vector<C_actor *> &street_actors = act_mission->game->GetActiveActors();
                        for (actor_index = street_actors.size(); actor_index--;)
                        {
                            C_actor *const &a = street_actors[actor_index];
                            if (a->type != ACTOR_TRAFFIC_CAR)
                                continue;
                            S_vector nd = dir;
                            nd.Normalize();
                            S_vector v2(nd.x * 5.0f, nd.y * 5.0f, nd.z * 5.0f);
                            S_vector v1(pos.x, pos.y + 1.0f, pos.z);
                            collision_distance = -1.0f;
                            C_actor *cact = NULL;
                            if (a->IsPossibleColl(NULL, v1, v2, 0.7f, collision_distance, &cact) && cact &&
                                cact->type == ACTOR_CAR && ((C_car *)cact)->speed > 5.0f)
                            {
                                wait_time = 3000;
                                return;
                            }
                        }
                        no_ground_count = 0;
                    }
                    else
                        no_ground_count = 0;
                }
                else if (++no_ground_count > 3)
                {
                    fall_speed = 0.1f;
                    anim_next = ANIM_PLACHTENI;
                    SetAnim();
                }
            }
            if (!line_walk && !turning)
            {
                // The step of the walk to its point; arrived it turns to a crossing (turning), takes the next
                // node or is taken out
                spd = (running ? 4.0f : 1.4f) * t * scale;
                d.x = target.x - pos.x;
                d.y = target.y - pos.y;
                d.z = target.z - pos.z;
                float tol = num_way > -1 ? 0.3f : node_width;
                // At 0x455023 the X and Y squares are rounded first. The comparison uses the full
                // Z product, then Normalize reuses all three stored squares (0x4550cc).
                const float x2 = d.x * d.x;
                const float y2 = d.y * d.y;
                if (x2 + d.z * d.z + y2 < tol * tol)
                {
                    if (generator && (act_mission->web_path->nodes[node].flags & WEBF_CROSSING) &&
                        !IS_POLICE_KIND(model_type[2]) && model_type[2] != TRAFFIC_KIND_MAFIOSO)
                    {
                        turning = true;
                        return;
                    }
                    if (!SetNewNode())
                        Deactivate();
                    return;
                }

                // It turns towards the point (a step of 3 per second): to it, if it is near
                d.Normalize();
                float lim = t * 3.0f;
                float ang = AngleTo2(S_vector2(d.x, d.z), S_vector2(dir.x, dir.z));
                float aang = (float)fabs(ang);
                if (aang <= lim || aang < 0.01)
                {
                    dir = d;
                    dir.y = 0.0f;
                    dir.Normalize();
                }
                else if (ang > 0.0f)
                {
                    lim = lim * -1.0f;
                    anim_next = ANIM_RIGHT1;
                    RotateDir(dir, lim);
                }
                else
                {
                    anim_next = ANIM_LEFT1;
                    RotateDir(dir, lim);
                }
                if (aang < 1.0f)
                {
                    // The velocity, and the place a bit in front where the player, the railway and the cars
                    // are looked for
                    velocity = d * spd;
                    velocity.Normalize();
                    velocity *= scale * 5.0f;
                    blocked = false;
                    S_vector probe;
                    probe.x = dir.x * 0.5f + pos.x;
                    probe.z = dir.z * 0.5f + pos.z;
                    {
                        // The player and the entities (a detour round them, the neck turned to them) and the
                        // railways in the way (back to the last node), the actors from the last; then the cars
                        for (remaining = C_actor::global_actors.size(); remaining; --remaining)
                        {
                            C_actor *a = C_actor::global_actors[remaining - 1];
                            if (a->act_state != ACTSTATE_ACTIVE)
                                continue;
                            if (a->type == ACTOR_PLAYER || a->type == ACTOR_ENTITY)
                            {
                                const S_vector &ap = a->GetFrame()->GetWorldPos();
                                float dx = probe.x - ap.x;
                                float dz = probe.z - ap.z;
                                float pd2 = dz * dz + dx * dx;
                                if (!(pd2 < 0.25f))
                                    continue;
                                if (fleeing)
                                {
                                    if (mega_panic)
                                        break;
                                    SetMegaPanic(rnd(3) + 1);
                                    return;
                                }
                                if (!look_at)
                                    look_at = a->frame->FindChildFrame("neck", ENUMF_ALL);
                                if (pd2 < 0.09f && detour)
                                {
                                    num_way = 0;
                                    detour = false;
                                    SetNewNode();
                                }
                                // At 0x455969 the skip is taken below 0.04, after the outer 0.25 cutoff.
                                if (!(pd2 < 0.04f))
                                {
                                    if (ObejdiTuPicovinu(a, a->frame))
                                        break;
                                }
                                if (detour)
                                {
                                    num_way = 0;
                                    detour = false;
                                    SetNewNode();
                                }
                                wait_time = 1000;
                                spd = 0.0f;
                                if (!greeted)
                                {
                                    may_greet = false;
                                    if (rnd(10) == 0)
                                    {
                                        if (rnd(3) == 0)
                                            C_traffic_generator::ElementNewScream(voice, rnd(7) + VOICE_BLOCKED_C1, pos,
                                                1.0f, 25.0f, 0.4f, 0.3f);
                                        else
                                            C_traffic_generator::ElementNewScream(voice, rnd(2) + VOICE_BLOCKED_A8, pos,
                                                1.0f, 25.0f, 0.4f, 0.3f);
                                    }
                                }
                                goto walk;
                            }
                            else if (a->type == ACTOR_RAILWAY && !((C_railway *)a)->metro)
                            {
                                const S_vector &rp = a->GetFrame()->GetWorldPos();
                                S_vector rv;
                                rv.x = probe.x - rp.x;
                                rv.y = 0.0f;
                                rv.z = probe.z - rp.z;
                                if (!(rv.z * rv.z + rv.x * rv.x < 25.0f))
                                    continue;
                                S_vector to_target;
                                to_target.x = target.x - pos.x;
                                to_target.y = target.y - pos.y;
                                to_target.z = target.z - pos.z;
                                if (!(rv.AngleTo(to_target) > PI / 2))
                                    continue;
                                if (fleeing)
                                {
                                    if (!mega_panic)
                                    {
                                        SetMegaPanic(rnd(3) + 1);
                                        return;
                                    }
                                    continue;
                                }
                                wait_time = 0;
                                target = act_mission->web_path->nodes[prev_node].pos;
                                int old_node = node;
                                node = prev_node;
                                prev_node = old_node;
                                node_width = (act_mission->web_path->nodes[node].width & 0xffff) / 100.0f;
                            }
                        }
                        for (actor_index = C_actor::global_actors.size(); actor_index--;)
                        {
                            C_actor *a = C_actor::global_actors[actor_index];
                            if (a->act_state == ACTSTATE_NONE || a->type != ACTOR_CAR)
                                continue;
                            S_vector my_pos = S_vector(frame->GetWorldPos());
                            const S_vector &cp = a->GetFrame()->GetWorldPos();
                            S_vector d3(cp.x - my_pos.x, cp.y - my_pos.y, cp.z - my_pos.z);
                            if (car == (C_car *)a)
                                continue;
                            // Sum Y, Z and X in order for the three-metre cutoff.
                            float distance_sq = d3.y * d3.y;
                            distance_sq += d3.z * d3.z;
                            distance_sq += d3.x * d3.x;
                            if (!(distance_sq < 9.0f))
                                continue;
                            // The pedestrian's forward direction uses Y, Z, X for the squared length at 0x455671.
                            S_vector facing = frame->GetMatrix()(2);
                            facing.Normalize();
                            if (!(d3.AngleTo(facing) < 1.5f && aang < 0.5f))
                                continue;
                            my_pos.y += 0.8f;
                            d3.y = 0.0f;
                            d3.Normalize();
                            d3.x *= 0.5f;
                            d3.y *= 0.5f;
                            d3.z *= 0.5f;
                            I3D_COLLISION col;
                            if (!act_mission->scene->TestColHierarchy(my_pos, d3, a->frame, col, 0, NULL, 0, NULL))
                                continue;
                            hit_car = NULL;
                            if (fleeing && !mega_panic)
                            {
                                SetMegaPanic(rnd(3) + 1);
                                return;
                            }
                            if (!IS_POLICE_KIND(model_type[2]))
                            {
                                wait_time = 1000;
                                spd = 0.0f;
                                blocked = true;
                                if (!greeted)
                                {
                                    may_greet = false;
                                    if ((((C_car *)a)->GetOwner(0) || ((C_car *)a)->GetSeats()[0].mass != 0.0f) &&
                                        rnd(10) == 0)
                                        C_traffic_generator::ElementNewScream(voice, rnd(7) + VOICE_BLOCKED_C1, pos, 1.0f,
                                            25.0f, 0.4f, 0.3f);
                                }
                            }
                            // The original's: != 3, where == 3 would be the police's pair
                            if (rnd(3) == 0 || model_type[2] == TRAFFIC_KIND_POLICE_B ||
                                model_type[2] != TRAFFIC_KIND_POLICE_D)
                            {
                                wait_time = 0;
                                target = act_mission->web_path->nodes[prev_node].pos;
                                int old_node = node;
                                node = prev_node;
                                prev_node = old_node;
                                node_width = (act_mission->web_path->nodes[node].width & 0xffff) / 100.0f;
                            }
                            if (blocked)
                                goto walk;
                            break;
                        }
                    }

                    // Another pedestrian just ahead: back to the last node at a crossing, else the walk along the
                    // line; or a pedestrian in the way to step round, the neck turned to it
                    if (C_traffic_generator::IsNearElementBefore(this))
                    {
                        if (act_mission->web_path->nodes[node].flags & WEBF_CROSSING)
                        {
                            target = act_mission->web_path->nodes[prev_node].GetPos();
                            int old_node = node;
                            node = prev_node;
                            prev_node = old_node;
                            node_width = (act_mission->web_path->nodes[node].width & 0xffff) / 100.0f;
                        }
                        else
                        {
                            line_walk = true;
                            spd = 0.0f;
                        }
                    }
                    else
                    {
                        C_traffic_element *e = C_traffic_generator::IsPossibleCollElem(this);
                        if (e)
                        {
                            if (!look_at)
                                look_at = e->frame->FindChildFrame("neck", ENUMF_ALL);
                            S_vector side = S_vector(-d.z, 0.0f, d.x) * (t * 0.5f);
                            const S_vector &la = act_mission->web_path->nodes[prev_node].pos;
                            const S_vector &lb = act_mission->web_path->nodes[node].pos;
                            S_vector seg = lb - la;
                            seg.Normalize();
                            S_vector np = side + pos;
                            if (SideStepDistance(np, la, seg) <= node_width)
                                pos = np;
                        }
                    }
walk:
                    // The step at 0x4561bf rounds Z before adding the position. X and Y stay on the x87 stack.
                    d.x *= spd;
                    d.y *= spd;
                    d.z *= spd;
                    pos.x += d.x;
                    pos.y += d.y;
                    pos.z += d.z;
                    anim_next = running ? ANIM_RUN1 : ANIM_WALK1;
                    if (greet_timer > 0)
                        greet_timer -= time;
                    else
                    {
                        greet_timer = rnd(100) + 1500;
                        if (rnd(10) == 0)
                            Karle_hoj();
                    }
                }

                // The model put at the place, its direction, the sector, the collision's place and matrix
                frame->SetPos(pos);
                frame->SetDir(dir, 0.0f);
                frame->Update();
                act_mission->GetScene()->SetFrameSector(frame);
                {
                    const S_vector &wp = frame->GetWorldPos();
                    ((I3D_bsphere &)coll.bsphere).pos = S_vector(wp.x, wp.y + 0.9f, wp.z);
                }
                inv_matrix = frame->GetMatrix();
                inv_matrix.Invert();
                if (!coll_wait && in_coll)
                    gifCollision.DynUpdate(&coll);
            }
            else
            {
                // The same where it stands still or goes along the line
                frame->SetPos(pos);
                frame->SetDir(dir, 0.0f);
                frame->Update();
                act_mission->GetScene()->SetFrameSector(frame);
                S_vector lift(0.0f, 0.9f, 0.0f);
                const S_vector &world_pos = frame->GetWorldPos();
#pragma inline_depth(0)
                ((I3D_bsphere &)coll.bsphere).pos = world_pos + lift;
#pragma inline_depth()
                inv_matrix = frame->GetMatrix();
                inv_matrix.Invert();
                if (!coll_wait && in_coll)
                    gifCollision.DynUpdate(&coll);
            }
        }
    }
    else
    {
        // Not active or without a model: out of the collisions
        const int &colliding = in_coll != 0;
        if (colliding)
        {
            gifCollision.DynErase(&coll);
            in_coll = false;
        }
    }
}

// The model placed at pos along dir, its collision moved along
// FUNCTION: GAME 0x4564f0
void C_traffic_element::UpdateModel()
{
    frame->SetPos(pos);
    frame->SetDir(dir, 0.0f);
    frame->Update();
    act_mission->GetScene()->SetFrameSector(frame);
    ((I3D_bsphere &)coll.bsphere).pos = frame->GetWorldPos() + S_vector(0.0f, 0.9f, 0.0f);
    inv_matrix = frame->GetMatrix();
    inv_matrix.Invert();
    if (!coll_wait && in_coll)
        gifCollision.DynUpdate(&coll);
}

// A model given: it takes it (false if it has one), makes the frame the don_ocas's, finds the "base" visual and
// the scale in the "back1" frame's name, and makes the collision and the usable object
// FUNCTION: GAME 0x456630
bool C_traffic_element::SetModel(I3D_model *model)
{
    if (frame)
        return false;
    max_dist = 90.0f;
    active = false;
    generator = NULL;
    frame = model;
    C_actor **p = new C_actor *;
    *p = act_mission->GetGame()->GetDonOcas();
    SetFrameActor(frame, p);
    base = NULL;
    I3D_frame *b = frame->FindChildFrame("base", ENUMF_ALL);
    if (b && b->GetType() == FRAME_VISUAL &&
        (((I3D_visual *)b)->GetVisualType() == I3D_VISUAL_SINGLEMESH ||
         ((I3D_visual *)b)->GetVisualType() == I3D_VISUAL_SINGLEMORPH))
        base = (I3D_object *)b;
    neck = driver->CreatePose();
    frame->SetPose("neck", neck);
    scale = 1.0f;
    I3D_frame *back = frame->FindChildFrame("back1", ENUMF_ALL);
    if (back)
    {
        char prop[32];
        strcpy(prop, back->GetProperty());
        model_type[0] = model_type[1] = model_type[2] = 0;
        if (strlen(prop) == 6)
        {
            strupr(prop);
            const float *sc = &scale;
            scale = atoi(&prop[3]) * .01f;
            frame->SetScale(S_vector(*sc, *sc, *sc));
            frame->Update();
            model_type[0] = prop[0] - 'A';
            model_type[1] = prop[1] - 'A';
            model_type[2] = prop[2] - 'A';
        }
    }
    memset(&coll, 0, sizeof(coll));
    coll.type = DYNCOLL_OBB;
    const S_vector &wpos = frame->GetWorldPos();
    ((I3D_bsphere &)coll.bsphere).pos = S_vector(wpos.x, wpos.y + .9f, wpos.z);
    coll.bbox.min = S_vector(-.5f, 0.0f, -.5f);
    ((I3D_bsphere &)coll.bsphere).radius = scale * 1.15f;
    coll.bbox.max = S_vector(.5f, 1.8f, .5f);
    coll.matrix = (S_matrix *)&frame->GetMatrix();
    inv_matrix = frame->GetMatrix();
    S_matrix &t = inv_matrix;
    inv_matrix.Inverse(S_matrix(t));
    coll.inv_matrix = &inv_matrix;
    coll.owner = act_mission->GetGame()->GetDonOcas();
    coll.flags = DYNCOLLF_HUMAN;
    coll.frame = frame;
    using_object.pos = S_vector(0.0f, 1.0f, 0.0f);
    using_object.radius_sq = .7f;
    using_object.matrix = &frame->GetMatrix();
    using_object.flags = 0;
    using_object.frame = frame;
    using_object.actor = act_mission->GetGame()->GetDonOcas();
    using_object.item.id = GAMEITEM_SPECIAL_ACTION;
    using_object.item.ammo_loaded = USING_ACTION_TALK;
    using_object.item.using_object = &using_object;
    return true;
}

// A model from the mission's buffer or made from the file: its frame is the generator's, the rest as SetModel's
// FUNCTION: GAME 0x456a40
bool C_traffic_element::CreateModel(char *name, C_traffic_generator *gen)
{
    active = false;
    generator = gen;
    frame = act_mission->FrmActBuff_GetModel(name);
    if (!frame)
    {
        frame = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
        if (!frame)
            return false;
        if (model_cache.Open(frame, name, 0, NULL, NULL, NULL) != I3D_OK)
        {
            frame->Release();
            frame = NULL;
            return false;
        }
    }
    // STRING: GAME 0x632714
    frame->SetName("p_traff_elem");
    frame->SetOn(false);
    C_actor::DebustizeFrame(frame);
    C_actor::NoShadowFrame(frame);
    C_actor **p = new C_actor *;
    *p = (C_actor *)gen;
    SetFrameActor(frame, p);
    base = NULL;
    I3D_frame *b = frame->FindChildFrame("base", ENUMF_ALL);
    if (b && b->GetType() == FRAME_VISUAL &&
        (((I3D_visual *)b)->GetVisualType() == I3D_VISUAL_SINGLEMESH ||
         ((I3D_visual *)b)->GetVisualType() == I3D_VISUAL_SINGLEMORPH))
        base = (I3D_object *)b;
    neck = driver->CreatePose();
    frame->SetPose("neck", neck);
    scale = 1.0f;
    I3D_frame *back = frame->FindChildFrame("back1", ENUMF_ALL);
    if (back)
    {
        char prop[32];
        strcpy(prop, back->GetProperty());
        if (strlen(prop) == 6)
        {
            strupr(prop);
            // The original stores the scale and reloads the member through an address taken before the store
            // (fstps then three flds [this+0x154]); the captured pointer keeps VC6 from forwarding the product.
            const float *sc = &scale;
            scale = atoi(&prop[3]) / 100.0f;
            frame->SetScale(S_vector(*sc, *sc, *sc));
            frame->Update();
            model_type[0] = prop[0] - 'A';
            model_type[1] = prop[1] - 'A';
            model_type[2] = prop[2] - 'A';
        }
    }
    memset(&coll, 0, sizeof(coll));
    coll.type = DYNCOLL_OBB;
    const S_vector &wpos = frame->GetWorldPos();
    ((I3D_bsphere &)coll.bsphere).pos = S_vector(wpos.x, wpos.y + .9f, wpos.z);
    coll.bbox.min = S_vector(-.5f, 0.0f, -.5f);
    ((I3D_bsphere &)coll.bsphere).radius = scale * 1.15f;
    coll.bbox.max = S_vector(.5f, 1.8f, .5f);
    coll.matrix = (S_matrix *)&frame->GetMatrix();
    inv_matrix = frame->GetMatrix();
    // The original copies the member at this+0x10c into the by-value argument; a named reference keeps the
    // second rep movsl reading this+0x10c instead of folding back to the frame matrix.
    S_matrix &t = inv_matrix;
    inv_matrix.Inverse(S_matrix(t));
    coll.inv_matrix = &inv_matrix;
    coll.owner = act_mission->GetGame()->GetDonOcas();
    coll.flags = DYNCOLLF_HUMAN;
    coll.frame = frame;
    using_object.pos = S_vector(0.0f, 1.0f, 0.0f);
    using_object.radius_sq = .7f;
    using_object.matrix = &frame->GetMatrix();
    using_object.flags = 0;
    using_object.frame = frame;
    using_object.actor = act_mission->GetGame()->GetDonOcas();
    using_object.item.id = GAMEITEM_SPECIAL_ACTION;
    using_object.item.ammo_loaded = USING_ACTION_TALK;
    using_object.item.using_object = &using_object;
    return true;
}

// The "base" visual's alpha
// FUNCTION: GAME 0x456ea0
void C_traffic_element::SetAlpha(float alpha)
{
    if (base)
        base->SetTransparency(alpha);
}

// The model given back to the mission's buffer (a generator's) or released, the usable object taken out
// FUNCTION: GAME 0x456ec0
void C_traffic_element::DestroyModel()
{
    if (frame)
    {
        C_actor **p = GetFrameActor(frame);
        if (p)
            *p = NULL;
        SetFrameActor(frame, p);
        if (neck)
        {
            frame->SetPose("neck", NULL);
            neck->Release();
            neck = NULL;
        }
        frame->StopAnimation(0);
        frame->LinkTo(NULL, 0);
        if (generator)
            act_mission->FrmActBuff_StoreModel(frame);
        else
        {
            frame->Release();
            frame = NULL;
        }
    }
    act_mission->GetGame()->GetUsingObject().DelObject(&using_object);
}

// A free pedestrian (AddFreePerson's, C_human::GameDone's) sets out from where its model stands: both_nets gives it
// both walking nets in GetNearNode's flags, look_ahead looks for the node ahead of it. False where it has no model or
// no node.
// FUNCTION: GAME 0x456fa0
bool C_traffic_element::ActivateFree(bool both_nets, bool look_ahead)
{
    if (!frame)
        return false;
    if (both_nets)
        web_flags = WEBF_PEDESTRIAN | WEBF_WALK_AREA;
    pos = frame->GetPos();
    dir = frame->GetDir();
    dir.y = 0.0f;
    dir.Normalize();
    C_web_path *web = act_mission->GetWebPath();
    if (look_ahead)
    {
        S_vector p = pos + dir * 5.0f;
        node = web->GetNearNode(p, -1.0f, web_flags);
    }
    else
        node = web->GetNearNode(pos, -1.0f, web_flags);
    if (node == -1)
        return false;
    if (web->GetNodes()[node].NumConns() < 1)
        return false;
    dog_head = NULL;
    umbrella = NULL;
    waving = false;
    prev_node = -1;
    C_web_node *n = &web->nodes[node];
    float best = 10.0f;
    int i = n->NumConns();
    while (i)
    {
        i--;
        S_vector from = n->GetPos();
        S_vector to = web->nodes[n->GetConn(i)->GetNode()].GetPos() - from;
        S_vector me = pos - n->GetPos();
        float angle = to.AngleTo(me);
        if (angle < best)
        {
            best = angle;
            prev_node = n->GetConn(i)->GetNode();
        }
    }
    if (prev_node == -1)
        prev_node = web->GetNodes()[node].GetConn(0)->GetNode();
    node_width = (float)(uint)(web->GetNodes()[node].width & 0xffff) / 100.0f;
    target = web->GetNodes()[node].GetPos();
    active = true;
    keep_alive = 2;
    frame->SetOn(true);
    frame->SetPos(pos);
    frame->SetDir(dir, 0.0f);
    frame->Update();
    I3D_frame *f = frame;
    I3D_scene *scene = act_mission->GetScene();
    scene->SetFrameSectorPos(f, f->GetWorldPos());
    frame->Tick(1);
    machine = C_traffic_generator::AddElement(this);
    if (machine)
        machine->Init(this);
    ground_timer = 0;
    running = false;
    anim_next = ANIM_WALK1;
    anim = 0;
    anim_after = 0;
    anim_once = false;
    anim_after_once = true;
    num_way = -1;
    detour = false;
    fall_speed = -1.0f;
    no_ground_count = 0;
    alpha = 1.0f;
    SetAlpha(1.0f);
    alpha_dir = 0;
    energy = (float)(rnd(20) + 60);
    dead = false;
    look_at = NULL;
    neck_reset = false;
    if (neck)
        neck->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
    wait_time = 0;
    line_walk = false;
    turning = false;
    fleeing = false;
    car = NULL;
    target_human = 0;
    invisible_time = 0;
    made_human = false;
    walk = rnd(IS_POLICE_KIND(model_type[2]) ? 2 : 5);
    gifCollision.DynInsert(&coll);
    in_coll = true;
    coll_wait = 0;
    hit_car = 0;
    hit_wait = false;
    if (!IS_POLICE_KIND(model_type[2]))
    {
        voice = rnd(3);
        if (model_type[0] == 1)
            voice += HUMAN_VOICE_TRAFFIC_FEMALE;
        else
            voice += HUMAN_VOICE_TRAFFIC_MALE;
        may_greet = true;
    }
    else
    {
        voice = rnd(2) + HUMAN_VOICE_POLICE;
        may_greet = false;
    }
    greet_timer = 0;
    greeted = false;
    act_mission->GetGame()->AddFrameForShadow(frame, SHADOW_TYPE_HUMAN,
        (E_shadow_type)(model_type[0] == 1 ? SHADOW_MODEL_WOMAN : SHADOW_MODEL_MAN), NULL, NULL);
    act_mission->GetGame()->GetUsingObject().AddObject(&using_object);
    if (generator)
        generator->num_active++;
    I3D_frame *neck_frame = frame->FindChildFrame("neck", ENUMF_ALL);
    if (neck_frame)
    {
        neck_frame->SetScale(S_vector(1.0f, 1.0f, 1.0f));
        neck_frame->Update();
    }
    return true;
}

// The place of Activate's pedestrian (the name is ours): the node near its position, the way from it that its direction
// follows, a point on that way (the pedestrian's pos), and whether no pedestrian, no actor and, unless b, not the camera
// is near it. One inline function: written in Activate, VC6 inlines the vector operations in it, which the original
// leaves out of line.
static inline bool PlaceOk(C_traffic_element *e, bool b)
{
    C_web_path *web = act_mission->GetWebPath();
    int start = web->GetNearNode(e->GetPos(), -1.0f, e->GetWebFlags());
    if (start == -1)
        return false;
    C_web_node *from = &web->nodes[start];
    float best = 10.0f;
    C_web_node *to = NULL;
    int i = from->NumConns();
    while (i)
    {
        i--;
        C_web_connection *conn = from->GetConn(i);
        if (e->GetWebFlags() & conn->GetFlags())
        {
            C_web_node *other = &web->nodes[conn->GetNode()];
            float ang = e->GetDir().AngleTo(other->GetPos() - from->GetPos());
            if (ang < best)
            {
                best = ang;
                to = other;
                const int node = conn->GetNode();
                e->SetNode(node);
                e->SetNodeWidth((web->GetNodes()[node].width & 0xffff) / 100.0f);
            }
        }
    }
    if (!to)
        return false;
    e->SetPrevNode(start);
    e->SetTarget(to->GetPos());
    S_vector way_vec = e->GetPos() - from->GetPos();
    float d1 = way_vec.Magnitude();
    way_vec = to->GetPos() - from->GetPos();
    float t = way_vec.Magnitude();
    if (t > d1)
        t = d1;
    t = rnd() * t;
    way_vec.Normalize();
    e->SetPos(from->GetPos() + way_vec * t);
    if (C_traffic_generator::GetNearElementDist2(e->pos) < 4.0f)
        return false;
    const std::vector<C_actor *> &actors = act_mission->GetGame()->GetActiveActors();
    int count = actors.size();
    if (count)
    {
        std::vector<C_actor *>::const_iterator it = actors.begin() + count;
        while (count--)
        {
            S_vector p = (*--it)->GetPos();
            S_vector delta = p - e->GetPos();
            if (delta.Magnitude2() < 25.0f)
                return false;
        }
    }
    if (!b && e->GetGenerator())
    {
        float sp = act_mission->GetGame()->GetPlayerSpeed();
        if (sp > 30.0f)
            sp = 30.0f;
        else if (sp < 5.0f)
            sp = 0.0f;
        float r = sp / 30.0f;
        float kk = r * 0.3f + 1.0f;
        I3D_frame *cam = act_mission->GetScene()->GetActiveCamera();
        S_vector d = cam->GetWorldPos() - e->GetPos();
        d.y = 0.0f;
        if (d.Magnitude() < kk * e->generator->activate_min)
            return false;
    }
    return true;
}

// Sets a pedestrian out of the generator's AI, from a node of the web near the camera: the place along the way the
// camera looks, turned aside, its distance between the two limits (the player's speed stretches them and narrows the
// turn), the node ahead of it and the place on the way there, which no other pedestrian and no actor is near, and, if
// it is not forced, which is not in the generator's near range. The model is put there, the walk set up, its
// collision, its usable object and its shadow added; the head of a dog and an umbrella, the latter in the rain, are
// models of its own.
// FUNCTION: GAME 0x4577f0
bool C_traffic_element::Activate(bool forced, float near_dist, float far_dist)
{
    web_flags = WEBF_PEDESTRIAN;
    float angle = 1.0 - cos(rnd() * (PI / 2));
    float speed = act_mission->GetGame()->GetPlayerSpeed();
    if (speed > 30.0f)
        speed = 30.0f;
    else if (speed < 5.0f)
        speed = 0.0f;
    float r = speed;
    r /= 30.0f;
    float k = r * 0.3f + 1.0f;
    near_dist *= k;
    far_dist *= k;
    angle = ((30.0f - speed) / 30.0f) * angle * PI;
    angle = (rnd(2) == 0 ? 1.0f : -1.0f) * angle;
    dir = -act_mission->GetScene()->GetActiveCamera()->GetWorldDirXYZ();
    dir.y = 0.0f;
    dir.Normalize();
    S_quat q;
    q.Make(S_vector(0.0f, 1.0f, 0.0f), angle);
    dir *= q.RotationMatrix();
    walk = rnd(IS_POLICE_KIND(model_type[2]) ? 2 : 5);
    pos = act_mission->GetScene()->GetActiveCamera()->GetWorldPos();
    float dist_cam;
    if (forced)
        dist_cam = rnd() * (far_dist - 5.0f) + 5.0f;
    else
        dist_cam = rnd() * (far_dist - near_dist) + near_dist;
    pos -= dir * dist_cam;
    float a = rnd() * (2.0f * PI);
    dir = S_vector((float)cos(a), 0.0f, (float)sin(a));
    dog_head = NULL;
    umbrella = NULL;
    waving = false;
    if (PlaceOk(this, forced))
    {
        active = true;
        keep_alive = 2;
        if (generator)
            generator->num_active++;
        frame->SetOn(true);
        frame->SetPos(pos);
        frame->SetDir(dir, 0.0f);
        frame->Update();
        I3D_scene *scene = act_mission->GetScene();
        I3D_frame *placed = frame;
        scene->SetFrameSectorPos(placed, placed->GetWorldPos());
        frame->Tick(1);
        machine = C_traffic_generator::AddElement(this);
        if (machine)
            machine->Init(this);
        ground_timer = 0;
        running = false;
        anim_next = ANIM_WALK1;
        anim = 0;
        anim_after = 0;
        anim_once = false;
        anim_after_once = true;
        alpha = 0.0f;
        SetAlpha(0.0f);
        alpha_dir = 1;
        energy = (float)(rnd(20) + 60);
        dead = false;
        num_way = -1;
        detour = false;
        invisible_time = 0;
        fall_speed = -1.0f;
        no_ground_count = 0;
        look_at = NULL;
        neck_reset = false;
        neck->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
        wait_time = 0;
        line_walk = false;
        turning = false;
        fleeing = false;
        car = NULL;
        target_human = 0;
        made_human = false;
        gifCollision.DynInsert(&coll);
        in_coll = true;
        coll_wait = 0;
        hit_car = 0;
        hit_wait = false;
        if (!IS_POLICE_KIND(model_type[2]))
        {
            voice = rnd(3);
            if (model_type[0] == 1)
                voice += HUMAN_VOICE_TRAFFIC_FEMALE;
            else
                voice += HUMAN_VOICE_TRAFFIC_MALE;
            may_greet = true;
        }
        else
        {
            voice = rnd(2) + HUMAN_VOICE_POLICE;
            may_greet = false;
        }
        greet_timer = 0;
        greeted = false;
        act_mission->GetGame()->GetUsingObject().AddObject(&using_object);
        I3D_frame *neck_frame = frame->FindChildFrame("neck", ENUMF_ALL);
        if (neck_frame)
        {
            neck_frame->SetScale(S_vector(1.0f, 1.0f, 1.0f));
            if (!IS_POLICE_KIND(model_type[2]) && model_type[2] != TRAFFIC_KIND_MAFIOSO && rnd(5000) == 0)
            {
                dog_head = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                if (dog_head)
                {
                    // STRING: GAME 0x632748
                    if (!model_cache.Open(dog_head, "hlavapsa.i3d", 0, NULL, NULL, NULL))
                    {
                        neck_frame->SetScale(S_vector(0.01f, 0.01f, 0.01f));
                        dog_head->LinkTo(neck_frame, 0);
                        dog_head->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
                        dog_head->SetPos(0.0f, 10.0f, 10.0f);
                        dog_head->SetScale(S_vector(100.0f, 100.0f, 100.0f));
                        dog_head->Update();
                    }
                    else
                    {
                        dog_head->Release();
                        dog_head = NULL;
                    }
                }
            }
            neck_frame->Update();
        }
        if (act_mission->GetScene()->GetWeatherSystemParam(WS_PARAM_ON) && rnd(5))
        {
            // STRING: GAME 0x632740
            I3D_frame *hand = frame->FindChildFrame("r_hand", ENUMF_ALL);
            if (hand && !IS_POLICE_KIND(model_type[2]) && model_type[2] != TRAFFIC_KIND_MAFIOSO)
            {
                umbrella = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                if (umbrella)
                {
                    // STRING: GAME 0x632734
                    if (!model_cache.Open(umbrella, "9dest.i3d", 0, NULL, NULL, NULL))
                    {
                        umbrella->LinkTo(hand, 0);
                        S_quat rot;
                        rot.Make(S_vector(1.0f, 0.0f, 0.0f), -PI / 2);
                        umbrella->SetRot(rot);
                        umbrella->SetPos(0.093f, -0.013f, 0.346f);
                        umbrella->Update();
                    }
                    else
                    {
                        umbrella->Release();
                        umbrella = NULL;
                    }
                    I3D_animation_set *set = NULL;
                    // STRING: GAME 0x632724
                    anim_cache.Create("destnik01.i3d", &set, NULL, NULL);
                    if (set)
                    {
                        machine->SetExtendedAnim(set, 0.9f, 0.0f, false);
                        set->Release();
                    }
                }
            }
        }
        act_mission->GetGame()->AddFrameForShadow(frame, SHADOW_TYPE_HUMAN,
            (E_shadow_type)(model_type[0] == 1 ? SHADOW_MODEL_WOMAN : SHADOW_MODEL_MAN), NULL, NULL);
        return true;
    }
    return false;
}

// Takes the pedestrian out of the game: the model off and its shadow, out of the active ones and the collision grid,
// the usable object and the others' look at its neck gone; a free pedestrian (no generator) deletes itself
// FUNCTION: GAME 0x4587c0
void C_traffic_element::Deactivate()
{
    active = false;
    frame->StopAnimation(0);
    frame->SetOn(false);
    if (machine)
    {
        machine->StopAnims();
        machine = NULL;
    }
    act_mission->GetGame()->DelFrameForShadow(frame, SHADOW_TYPE_HUMAN);
    C_traffic_generator::DelElement(this);
    gifCollision.DynErase(&coll);
    in_coll = false;
    act_mission->GetGame()->GetUsingObject().DelObject(&using_object);
    I3D_frame *neck_frame = frame->FindChildFrame("neck", ENUMF_ALL);
    for (int i = C_traffic_generator::array.size(); i--;)
    {
        if (C_traffic_generator::array[i]->look_at == neck_frame)
            C_traffic_generator::array[i]->look_at = NULL;
    }
    if (dog_head)
    {
        dog_head->Release();
        dog_head = NULL;
    }
    if (umbrella)
    {
        umbrella->Release();
        umbrella = NULL;
    }
    if (generator)
        generator->num_active--;
    else
    {
        DestroyModel();
        delete this;
    }
}

// A pedestrian hit by a shot, a stroke, an explosion, a fire or a car (dir the hit's direction): its health goes, a
// fall, a stroke's or a shot's reaction starts, and it screams
// FUNCTION: GAME 0x4588d0
void C_traffic_element::Hit(int type, const S_vector &hit_dir, uint part, C_actor *act, float hit_damage)
{
    if (energy < 0.0f)
        return;
    if (model_type[2] == TRAFFIC_KIND_MAFIOSO)
    {
        CreateMafianos(type, hit_dir, part, act, hit_damage);
        return;
    }
    may_greet = false;
    bool damage = true;
    if (type == HIT_IN_CAR)
    {
        damage = false;
        if (act && act->GetType() == ACTOR_CAR && ((C_car *)act)->GetOwner(0) == act_mission->GetGame()->GetPlayer())
            damage = true;
    }
    if (damage)
        energy -= hit_damage;
    if (energy < .5f)
    {
        energy = -1.0f;
        if (in_coll)
        {
            gifCollision.DynErase(&coll);
            in_coll = false;
        }
        if (act_mission->GetGame()->IsScoreOn() && act)
        {
            bool by_player = false;
            if (act->GetType() == ACTOR_CAR)
            {
                if (((C_car *)act)->GetOwner(0) == act_mission->GetGame()->GetPlayer())
                    by_player = true;
            }
            else if (act->GetType() == ACTOR_PLAYER && act == act_mission->GetGame()->GetPlayer())
                by_player = true;
            if (by_player)
            {
                if (IS_POLICE_KIND(model_type[2]))
                    act_mission->GetGame()->ScoreSet(act_mission->GetGame()->GetScore());
                else if (model_type[2] == TRAFFIC_KIND_MAFIOSO)
                    act_mission->GetGame()->ScoreSet(act_mission->GetGame()->GetScore() + 500);
                else
                    act_mission->GetGame()->ScoreSet(act_mission->GetGame()->GetScore());
            }
        }
    }
    bool fall = false;
    bool stroke = false;
    switch (type)
    {
    case HIT_IN_CAR:
        if (hit_damage > 16.0f)
        {
            fall = true;
            if (act && act->GetType() == ACTOR_CAR)
                hit_car = (C_car *)act;
        }
        else if (energy > .5f)
        {
            if (machine->track != -1)
                return;
            S_vector dir2 = hit_dir;
            float angle = dir.AngleTo(dir2);
            if (angle < PI / 4)
                anim_next = ANIM_USKOK_LEFT_BACK;
            else if (angle > PI * 3 / 4)
                anim_next = ANIM_USKOK_RIGHT_FRONT;
            else
            {
                S_vector2 look(dir.x, dir.z);
                S_vector2 hit(dir2.x, dir2.z);
                if (AngleTo2(look, hit) > 0.0f)
                    anim_next = ANIM_USKOK_BACK_RIGHT;
                else
                    anim_next = ANIM_USKOK_FRONT_LEFT;
            }
            // The original's stack layout: hp first, then d2, then p's two GetPos temporaries.
            S_vector2 hp(pos.x, pos.z);
            S_vector2 d2(dir2.x, dir2.z);
            S_vector2 p(act->GetPos().x, act->GetPos().z);
            if (hp.DistanceToLine(p, d2) < 0.0f)
                anim_next++;
            if (anim != anim_next)
                SetAnim();
            return;
        }
        break;
    case HIT_STROKE:
        stroke = true;
        break;
    case HIT_EXPLOSION:
        fall = true;
        break;
    case HIT_SHOT:
    {
        S_vector blood_dir = hit_dir + S_vector(rnd(), rnd(), rnd()) * .3f;
        blood_dir.Normalize();
        S_vector blood_pos = pos;
        blood_pos.y += 1.0f;
        blood_dir *= 3.0f;
        if (act_mission->GetOptions().game_effects >= OPTION_MEDIUM)
            act_mission->GetGame()->GetBloodManager().AddBlood(blood_pos, blood_dir, 1.0f, 0, false);
        break;
    }
    }
    if (energy < .05f)
    {
        energy = 0.0f;
        if (act)
        {
            if (act == act_mission->GetGame()->GetPlayer())
                act_mission->GetGame()->Do_NPCKillEvent((char *)frame->GetFileName());
            else if (act->GetType() == ACTOR_CAR &&
                ((C_car *)act)->GetOwner(0) == act_mission->GetGame()->GetPlayer())
                act_mission->GetGame()->Do_NPCKillEvent((char *)frame->GetFileName());
        }
        act_mission->GetGame()->GetUsingObject().DelObject(&using_object);
    }
    anim = 0;
    anim_after = 0;
    if (fall)
        HitFall(hit_dir, part);
    else if (stroke)
        HitStroke(hit_dir, part);
    else
        HitGun(hit_dir, part, false);
}

// The fall the hit throws the pedestrian into, turned to the hit (PS2 name)
inline void C_traffic_element::HitFall(const S_vector &hit_dir, uint part)
{
    DropUmbrella();
    gifCollision.DynErase(&coll);
    in_coll = false;
    float angle = hit_dir.AngleTo(dir);
    if (angle < PI / 4)
    {
        coll_wait = 2;
        dir = hit_dir;
        anim_next = energy > 0.0f ? ANIM_SMRT_PAD_DOPREDU_C :
            rnd(2) ? ANIM_SMRT_PAD_DOPREDU_A : ANIM_SMRT_PAD_DOPREDU_B;
    }
    else
    {
        coll_wait = 3;
        if (angle > PI * 3 / 4)
        {
            dir = -hit_dir;
            anim_next = ANIM_SMRT_PAD_DOZADU;
        }
        else
        {
            S_vector2 look(dir.x, dir.z);
            S_vector2 hit(hit_dir.x, hit_dir.z);
            if (AngleTo2(look, hit) > 0.0f)
                anim_next = ANIM_SMRT_PAD_VLEVO;
            else
                anim_next = ANIM_SMRT_PAD_VPRAVO;
        }
        anim_after = energy > 0.0f ? ANIM_SMRT_PAD_END_VSTAVANI :
            rnd(2) ? ANIM_SMRT_PAD_END_A : ANIM_SMRT_PAD_END_B;
        anim_after_once = true;
    }
    dir.y = 0.0f;
    dir.Normalize();
    frame->SetDir(dir, 0.0f);
    frame->Update();
}

// A stroke's hit (PS2 name)
inline void C_traffic_element::HitStroke(const S_vector &hit_dir, uint part)
{
    if (energy > 0.0f)
    {
        if (part == HIT_PART_HEAD)
        {
            float angle = hit_dir.AngleTo(dir);
            if (angle < PI / 4)
                anim_next = ANIM_ZASAH_SM_HLAVA_B;
            else if (angle > PI * 3 / 4)
                anim_next = ANIM_BOJ_ZASAH_HL_D;
            else
            {
                S_vector2 look(dir.x, dir.z);
                S_vector2 hit(hit_dir.x, hit_dir.z);
                if (AngleTo2(look, hit) > 0.0f)
                    anim_next = ANIM_BOJ_ZASAH_HL_L;
                else
                    anim_next = ANIM_BOJ_ZASAH_HL_R;
            }
        }
        else
        {
            S_vector2 look(dir.x, dir.z);
            S_vector2 hit(hit_dir.x, hit_dir.z);
            if (AngleTo2(look, hit) > 0.0f)
                anim_next = ANIM_BOJ_ZASAH_BR_R;
            else
                anim_next = ANIM_BOJ_ZASAH_BR_L;
        }
    }
    else
    {
        DropUmbrella();
        anim_next = C_human::GetAnimIDForDeath(part, !mega_panic, dir, hit_dir);
    }
    anim_once = true;
    C_traffic_generator::NewPanic(pos);
    C_traffic_generator::ElementNewScream(voice, rnd(7) + VOICE_HIT, pos, 1.0f, 25.0f, .4f, .3f);
}

// A shot's hit (PS2 name), the hit part (HIT_PART_*)
inline void C_traffic_element::HitGun(const S_vector &hit_dir, uint part, bool heavy)
{
    if (energy > 0.0f)
    {
        float angle = hit_dir.AngleTo(dir);
        switch (part)
        {
        case HIT_PART_HAND_R:
            anim_next = angle < PI / 2 ? ANIM_ZASAH_SM_RAMENO_BR : ANIM_ZASAH_SM_RAMENO_FR;
            break;
        case HIT_PART_HAND_L:
            anim_next = angle < PI / 2 ? ANIM_ZASAH_SM_RAMENO_BL : ANIM_ZASAH_SM_RAMENO_FL;
            break;
        case HIT_PART_LEG_R:
            anim_next = ANIM_ZASAH_SM_NOHA_R;
            break;
        case HIT_PART_LEG_L:
            anim_next = ANIM_ZASAH_SM_NOHA_L;
            break;
        case HIT_PART_BODY:
            anim_next = angle < PI / 2 ? ANIM_ZASAH_SM_ZADA : ANIM_ZASAH_SM_BRICHO;
            break;
        case HIT_PART_HEAD:
            anim_next = angle < PI / 2 ? ANIM_ZASAH_SM_HLAVA_B : ANIM_ZASAH_SM_HLAVA_F;
            break;
        }
    }
    else
    {
        DropUmbrella();
        anim_next = C_human::GetAnimIDForDeath(part, !mega_panic, dir, hit_dir);
    }
    anim_once = true;
    C_traffic_generator::ElementNewScream(voice, rnd(7) + VOICE_HIT, pos, 1.0f, 25.0f, .4f, .3f);
}

// The animation for the state started (anim_next): the walk's file by the model and walk, or the state's own from
// _anim_info_, then the track's end and the animation's time
// FUNCTION: GAME 0x459450
void C_traffic_element::SetAnim()
{
    if (!machine || anim_next == anim)
        return;
    if (coll_wait == 1 && !dead && energy > .1f)
    {
        gifCollision.DynInsert(&coll);
        in_coll = true;
        hit_car = 0;
    }
    if (coll_wait)
        coll_wait--;
    anim_pos = pos;
    anim = anim_next;
    const char *name = NULL;
    if (anim_next == ANIM_WALK1)
    {
        if (model_type[0] == 1)
        {
            // STRING: GAME 0x6327c0
            name = "walk woman1.i3d";
        }
        else
        {
            switch (walk)
            {
            case 0:
                // STRING: GAME 0x6327a8
                name = "ChuzeRuceZaZady1.i3d";
                break;
            case 1:
                // STRING: GAME 0x632794
                name = "ChuzeVychazkova.i3d";
                break;
            case 2:
                // STRING: GAME 0x63277c
                name = "ChuzeDelnasTaska.i3d";
                break;
            case 3:
                // STRING: GAME 0x632768
                name = "ChuzeRukaVKapse.i3d";
                break;
            case 4:
                // STRING: GAME 0x632758
                name = "ChuzeSpech.i3d";
                break;
            }
        }
    }
    else
    {
        int index = GetAnimIndex(anim_next);
        if (index <= -1)
            return;
        name = _anim_info_[index].name;
    }
    machine->SetAnim(name, false, false, anim_once, 4.0f, 0.0f, true, false, NULL, true, -1);
    if (machine->track != -1)
    {
        S_vector end;
        C_animations_machine_de_luxe::GetEndPointOfTCK(name, end);
        anim_end = end;
        anim_end *= frame->GetWorldRot().RotationMatrix();
    }
    if (anim_once)
    {
        uint time, length;
        machine->GetActiveAnimTime(time, length);
        anim_time = length > 250 ? length - 250 : length;
    }
}

// The panic takes it away from the last panic's place: it flees the way the panic isn't, turning back to the node it
// came from where the one it walks to lies towards it
// FUNCTION: GAME 0x459650
void C_traffic_element::SetPanic()
{
    if (target_human == 0 && !IS_POLICE_KIND(model_type[2]) && model_type[2] != TRAFFIC_KIND_MAFIOSO)
    {
        running = true;
        panic_time = rnd(5000) + 20000;
        if (!fleeing)
        {
            fleeing = true;
            mega_panic = 0;
            C_web_path *web = act_mission->GetWebPath();
            S_vector next = web->GetNodes()[prev_node].GetPos();
            if ((pos - C_traffic_generator::last_panic).AngleTo(target - next) > PI / 2)
            {
                target = next;
                int node_old = node;
                node = prev_node;
                prev_node = node_old;
                node_width = (web->GetNodes()[node].width & 0xffff) / 100.0f;
            }
        }
    }
}

// A panic at a shot or an explosion near: the pedestrian drops its umbrella and throws itself down (1: crouching, 2: on
// all fours, 3: lying), staying there in the "stativ" animation
// FUNCTION: GAME 0x4597b0
void C_traffic_element::SetMegaPanic(int posture)
{
    if (dead || energy < .1f)
        return;
    DropUmbrella();
    mega_panic = posture;
    switch (mega_panic)
    {
    case 1:
        anim_next = ANIM_TRAFFIC_PANIKA_DREP_DOLU;
        anim_after = ANIM_TRAFFIC_PANIKA_DREP_STATIV;
        break;
    case 2:
        anim_next = ANIM_TRAFFIC_PANIKA_NA4_DOLU;
        anim_after = ANIM_TRAFFIC_PANIKA_NA4_STATIV;
        break;
    case 3:
        anim_next = ANIM_TRAFFIC_PANIKA_LEH_DOLU;
        anim_after = ANIM_TRAFFIC_PANIKA_LEH_STATIV;
        break;
    }
    anim_after_once = false;
}

// The player talks to the pedestrian: it answers with one of the voices of a greeted one, or the first time with a
// greeting of its own
// FUNCTION: GAME 0x459850
void C_traffic_element::PlayerNaMneMluvi()
{
    if (greeted)
        C_traffic_generator::ElementNewScream(voice, rnd(6) + VOICE_HELLO_AA, pos, 1.0f, 15.0f, .4f, .3f);
    else
    {
        C_traffic_generator::ElementNewScream(voice, rnd(7) + VOICE_GREET_BA, pos, 1.0f, 15.0f, .4f, .3f);
        may_greet = false;
    }
}

// A pedestrian that may greet the player does it once the player, on foot in its sector and not wanted, comes within
// 5 m ahead of it: it says hello and looks at the player's neck
// FUNCTION: GAME 0x4598d0
void C_traffic_element::Karle_hoj()
{
    if (!may_greet || fleeing)
        return;
    C_human *player = act_mission->GetGame()->GetPlayer();
    if (!player)
        return;
    if (player->GetFrame()->GetParent() != frame->GetParent())
        return;
    if (act_mission->GetGame()->GetShvestky()->GetActive() &&
        act_mission->GetGame()->GetShvestky()->PocetNasranych(player))
        return;
    if (!AIManager.GetPolice().SemTrefenaLocklaKurva(player))
        return;
    if (player->GetCar())
        return;
    greeted = true;
    S_vector player_pos = player->GetFrame()->GetWorldPos();
    S_vector d = player_pos - pos;
    if (d.Magnitude2() < 25.0f && d.AngleTo(dir) < 2.0f)
    {
        C_traffic_generator::ElementNewScream(voice, rnd(6) + VOICE_HELLO_AA, pos, 1.0f, 15.0f, .4f, .3f);
        look_at = player->GetFrame()->FindChildFrame("neck", ENUMF_ALL);
    }
}

// The umbrella dropped: it goes into the scene as a physical thing and the animation of holding it ends
// FUNCTION: GAME 0x459a50
void C_traffic_element::DropUmbrella()
{
    if (umbrella)
    {
        umbrella->LinkTo(act_mission->GetScene()->GetPrimarySector(), 1);
        act_mission->GetScene()->SetFrameSector(umbrella);
        C_public_physics *phys = new C_public_physics;
        if (phys->Init(umbrella))
        {
            S_THING_BOX box;
            box.weight = 5.0f;
            box.friction = .45f;
            box.velocity = S_vector(0.0f, -.1f, 0.0f);
            phys->InitBox(&box);
            act_mission->GetGame()->AddTemporaryActor(phys);
        }
        else
            phys->Release();
        machine->DelExtendedAnim(0.0f);
        umbrella->Release();
        umbrella = NULL;
    }
}

// The pedestrian hit becomes a mafioso: an entity with a Thompson takes the model's place and the hit goes on to it
// FUNCTION: GAME 0x459b90
void C_traffic_element::CreateMafianos(int type, const S_vector &hit_pos, uint part, C_actor *act, float hit_damage)
{
    I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    SetAlpha(1.0f);
    act_mission->GetGame()->DelFrameForShadow(frame, SHADOW_TYPE_HUMAN);
    model->Duplicate(frame);
    act_mission->GetGame()->AddFrameForShadow(frame, SHADOW_TYPE_HUMAN,
        (E_shadow_type)(model_type[0] != 1 ? SHADOW_MODEL_MAN : SHADOW_MODEL_WOMAN), NULL, NULL);
    model->SetPos(pos);
    model->SetDir(dir, 0.0f);
    model->Update();
    model->LinkTo(frame->GetParent(), 0);
    C_entity *entity = new C_entity;
    entity->SetVoiceType(rnd(5) + 12);
    entity->SetMaxProperty(HUMAN_PROPERTY_SPEED, 1.1f);
    entity->max_properties[HUMAN_PROPERTY_ENERGY] = 200.0f;
    if (entity->Init(model))
    {
        entity->SetHumanType(HUMAN_TYPE_MAFIA);
        entity->SetMaxProperty(HUMAN_PROPERTY_MORALE, 1.0f);
        entity->SetMaxProperty(HUMAN_PROPERTY_AGGRESIVITY, 1.0f);
        act_mission->GetGame()->AddTemporaryActor(entity);
        S_GameItem item;
        item.id = GAMEITEM_THOMPSON;
        item.ammo_loaded = 50;
        item.ammo_spare = 300;
        item.using_object = NULL;
        entity->GetInventory().Insert(&item, false);
        entity->ChangeWeaponModel();
        entity->SetScoreBonus(true);
        if (generator)
        {
            InitTraffic(entity);
            entity->GetTraffic()->element = this;
        }
        made_human = true;
        Deactivate();
        act_mission->GetGame()->GetShvestky()->AddDoRiciActor(entity);
        S_vector p = model->GetWorldPos();
        p.y += 1.0f;
        if (type != HIT_IN_CAR)
            entity->Hit(type, hit_pos, p, -hit_pos, hit_damage, act, HIT_PART_BODY, NULL);
    }
    else
    {
        entity->Release();
        model->Release();
    }
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x005d8ab0
// $E72

// SYNTHETIC: GAME 0x44c550
// $E72

// SYNTHETIC: GAME 0x44c560
// $E70

// SYNTHETIC: GAME 0x44c5d0
// $E77

// SYNTHETIC: GAME 0x004aa530
// $E76

// SYNTHETIC: GAME 0x44c5e0
// $E76

// SYNTHETIC: GAME 0x004864c0
// $E81

// SYNTHETIC: GAME 0x004aa5b0
// $E81

// SYNTHETIC: GAME 0x44c620
// $E81

// SYNTHETIC: GAME 0x44c630
// $E80

// SYNTHETIC: GAME 0x004aa6b0
// $E91

// SYNTHETIC: GAME 0x459e60
// $E94

// SYNTHETIC: GAME 0x459e80
// $E93
