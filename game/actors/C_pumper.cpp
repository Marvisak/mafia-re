// The petrol pump attendants (PS2 C_pumper.cpp; the PC's file is the one at 0x47c540-0x48192c, docs/game-files.md), in
// PS2's order; PS2's Death, an empty function, isn't on the PC.

#include "actors/C_pumper.h"
#include "actors/C_actor.h"
#include "actors/C_human.h"
#include "actors/C_player.h"
#include "ai/C_person_traffic.h"
#include "ai/C_shvestky.h"
#include "ai/pathweb.h"
#include "C_chunk.h"
#include "collision/g_colls.h"
#include "I3D_cache.h"
#include "mission/C_effects.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "tools.h"
#include "ui/g_dabing.h"
#include "ui/g_indicators.h"
#include "ui/g_textdb.h"
#include "vehicles/C_car.h"

#include <stdio.h>

// What EndPumpFuel takes from the score for the tank (the name is ours)
#define PUMPER_FUEL_PRICE 500

// PS2's order
// FUNCTION: GAME 0x47c540
C_pumper::C_pumper()
{
    type = ACTOR_PUMPER;
    walk_speed = 2.0f;
    unknown_74 = .5f;
    unknown_cc = 0.0f;
    node = NULL;
    last_node = NULL;
    unknown_214 = NULL;
    anim = next_anim = GetAnimIndex(ANIM_BREATH01A);
    anim_once = true;
    anim_use_track = false;
    home_node_id = 666;
    pump_node_id = 667;
    dabing_id = 301004;
    id = 0;
    pump_frame = NULL;
    dabing_channel = 0;
    hadice_anim = NULL;
    hadice = NULL;
    car = NULL;
    hadice_parent = NULL;
    pump_time = 0;
    fuel_rate = 0.0f;
    pumping = false;
    for (int i = 0; i < PUMPER_NUM_SOUNDS; i++)
    {
        sound_ids[i] = PUMPER_SOUND_FIRST + i;
        sounds[i] = NULL;
    }
    sound_ids[0] = PUMPER_SOUND_FIRST_ID;
    repeats = 0;
    wait_timer.Reset(0);
    cigaro = NULL;
    cigaro_box = NULL;
    xcigaro = NULL;
    xcigaro_box = NULL;
    pumpa_pumpa = NULL;
    colls[0] = NULL;
    colls[1] = NULL;
    cigaro_particle = -1;
    breath_particle = -1;
    xcigaro_particle = -1;
}

// FUNCTION: GAME 0x47c700
C_pumper::~C_pumper()
{
}

// The linker folded it with C_dog's, C_irenka's, C_recorder's, C_airplane's and C_turnout's, the same code
// FUNCTION: GAME 0x47c760 FOLDED
bool C_pumper::Init(I3D_frame *frm)
{
    if (!frm)
        return false;
    return C_actor::Init(frm) ? true : false;
}

// A version byte, then the nodes' ids, the speech, the id and the sounds
// FUNCTION: GAME 0x47c780
bool C_pumper::SaveData(C_chunk *chunk)
{
    uchar version = PUMPER_DATA_VERSION;
    chunk->Write(&version, sizeof(version));
    chunk->Write(&home_node_id, sizeof(home_node_id));
    chunk->Write(&pump_node_id, sizeof(pump_node_id));
    chunk->Write(&dabing_id, sizeof(dabing_id));
    chunk->Write(&id, sizeof(id));
    chunk->Write(sound_ids, sizeof(sound_ids));
    return true;
}

// SaveData's, the version read and left alone
// FUNCTION: GAME 0x47c860
bool C_pumper::LoadData(C_chunk *chunk)
{
    uchar version;
    chunk->Read(&version, sizeof(version));
    chunk->Read(&home_node_id, sizeof(home_node_id));
    chunk->Read(&pump_node_id, sizeof(pump_node_id));
    chunk->Read(&dabing_id, sizeof(dabing_id));
    chunk->Read(&id, sizeof(id));
    chunk->Read(sound_ids, sizeof(sound_ids));
    return true;
}

// SaveData's settings but the id
// FUNCTION: GAME 0x47ca60
void C_pumper::DuplicateFrom(C_actor *act)
{
    C_pumper *pumper = (C_pumper *)act;
    home_node_id = pumper->home_node_id;
    pump_node_id = pumper->pump_node_id;
    dabing_id = pumper->dabing_id;
    memcpy(sound_ids, pumper->sound_ids, sizeof(sound_ids));
}

// The cigarettes' models of the attendant's frame are taken off, and made again in the hands: PS2 only has the
// scene's own made ones. Then the hose, the animations, the web's nodes and the collisions.
// VC6 puts the name buffer before the bound volume and keeps the two S_vector constructors out of line.
// FUNCTION: GAME 0x47caa0
void C_pumper::GameInit()
{
    char buf[50];
    sprintf(buf, "_pumpa_cigaro%i", id);
    cigaro = (I3D_model *)frame->FindChildFrame(buf, ENUMF_ALL);
    if (cigaro)
        cigaro->SetOn(false);
    cigaro = NULL;
    sprintf(buf, "_pumpa_cigaro_box%i", id);
    cigaro_box = (I3D_model *)frame->FindChildFrame(buf, ENUMF_ALL);
    if (cigaro_box)
        cigaro_box->SetOn(false);
    cigaro_box = NULL;
    sprintf(buf, "_pumpa_xcigaro%i", id);
    xcigaro = (I3D_model *)frame->FindChildFrame(buf, ENUMF_ALL);
    if (xcigaro)
        xcigaro->SetOn(false);
    xcigaro = NULL;
    sprintf(buf, "_pumpa_xcigaro_box%i", id);
    xcigaro_box = (I3D_model *)frame->FindChildFrame(buf, ENUMF_ALL);
    if (xcigaro_box)
        xcigaro_box->SetOn(false);
    xcigaro_box = NULL;

    cigaro = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    // STRING: GAME 0x6344a0
    if (model_cache.OpenFrame(cigaro, "FMVcigareta2.I3D", 0, NULL, NULL, NULL) == I3D_OK)
    {
        I3D_frame *hand = frame->FindChildFrame("r_hand", ENUMF_ALL);
        cigaro->LinkTo(hand, 0);
        cigaro->SetPos(S_vector(.128f, -.027f, .017f));
        cigaro->SetRot(S_quat(.744222f, -.533039f, .267653f, .300608f));
        cigaro->Update();
    }
    else
    {
        cigaro->Release();
        cigaro = NULL;
    }

    cigaro_box = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    // STRING: GAME 0x634490
    if (model_cache.OpenFrame(cigaro_box, "FMVcigara.i3d", 0, NULL, NULL, NULL) == I3D_OK)
    {
        I3D_frame *hand = frame->FindChildFrame("r_hand", ENUMF_ALL);
        cigaro_box->LinkTo(hand, 0);
        cigaro_box->SetPos(S_vector(.096f, -.039f, .02f));
        cigaro_box->SetRot(S_quat(.909755f, .108999f, -.034956f, .399054f));
        cigaro_box->Update();
    }
    else
    {
        cigaro_box->Release();
        cigaro_box = NULL;
    }

    xcigaro = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    if (model_cache.OpenFrame(xcigaro, "FMVcigareta2.I3D", 0, NULL, NULL, NULL) == I3D_OK)
    {
        I3D_frame *hand = frame->FindChildFrame("neck", ENUMF_ALL);
        xcigaro->LinkTo(hand, 0);
        xcigaro->SetPos(S_vector(-.00380068f, .0179283f, .11207f));
        xcigaro->SetRot(S_quat(.00280011f, .420878f, .907085f, -.00711702f));
        xcigaro->Update();
    }
    else
    {
        xcigaro->Release();
        xcigaro = NULL;
    }

    xcigaro_box = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    if (model_cache.OpenFrame(xcigaro_box, "FMVcigara.i3d", 0, NULL, NULL, NULL) == I3D_OK)
    {
        I3D_frame *hand = frame->FindChildFrame("l_hand", ENUMF_ALL);
        xcigaro_box->LinkTo(hand, 0);
        xcigaro_box->SetPos(S_vector(-.0919954f, -.0463112f, .0323453f));
        xcigaro_box->SetRot(S_quat(.841397f, .167613f, .0547205f, -.510845f));
        xcigaro_box->Update();
    }
    else
    {
        xcigaro_box->Release();
        xcigaro_box = NULL;
    }
    // The cigarettes are shown when the attendant smokes
    if (cigaro)
        cigaro->SetOn(false);
    if (xcigaro)
        xcigaro->SetOn(false);
    if (cigaro_box)
        cigaro_box->SetOn(false);
    if (xcigaro_box)
        xcigaro_box->SetOn(false);

    // The hose, a model of the scene, which the pump's animation moves
    // STRING: GAME 0x634478
    sprintf(buf, "_pumpa_hadice%i", id);
    I3D_frame *hose = act_mission->GetScene()->FindFrame(buf, ENUMF_ALL);
    if (hose && hose->GetType() == FRAME_MODEL)
    {
        hadice = (I3D_model *)hose;
        I3D_frame *parent = hose->GetParent();
        if (parent)
        {
            hadice_parent = parent;
            hose->LinkTo(act_mission->GetScene()->GetPrimarySector(), I3DLINK_UPDMATRIX);
            act_mission->GetScene()->SetFrameSector(hadice);
        }
        DebustizeFrame(hadice);
        NoShadowFrame(hadice);
        int hose_anim = GetAnimIndex(ANIM_PUMPAR_HADICE);
        if (hose_anim > -1)
        {
            const char *name = _anim_info_[hose_anim].name;
            if (name)
            {
                anim_cache.Create(name, &hadice_anim, NULL, NULL);
                if (hadice_anim)
                    hadice->SetAnimation(hadice_anim, 0, 1.0f, I3DANIMOP_NONE);
                hadice->Tick(0);
                if (hadice_anim)
                    hadice_anim->Release();
            }
        }
        hadice->SetOn(true);
    }

    C_actor::GameInit();
    state = PUMPER_STATE_IDLE;
    anims.Init(this);
    anim = -1;
    next_anim = GetAnimIndex(ANIM_BREATH01A);
    anim_once = true;
    anim_use_track = false;
    SetAnim(0.0f);

    // STRING: GAME 0x63446c
    sprintf(buf, "_pumpa%i", id);
    pump_frame = act_mission->GetScene()->GetPrimarySector()->FindChildFrame(buf, ENUMF_ALL);
    // STRING: GAME 0x63445c
    sprintf(buf, "_pumpa_camera%i", id);
    camera_frame = act_mission->GetScene()->GetPrimarySector()->FindChildFrame(buf, ENUMF_ALL);

    // The pumping animation's notes say how long it takes
    int note_start = 0;
    int note_end = 0;
    int pump_anim = GetAnimIndex(ANIM_PUMPAR);
    if (pump_anim > -1)
    {
        const char *name = _anim_info_[pump_anim].name;
        if (name)
        {
            I3D_animation_set *set = NULL;
            anim_cache.Create(name, &set, NULL, NULL);
            if (set)
            {
                int link = set->GetAnimIndex("notify");
                int num = set->NumNoteKeys(link, NULL);
                for (int i = 0; i < num; i++)
                {
                    int time;
                    short note;
                    set->GetNoteKey(link, i, time, note);
                    if (note == PUMPER_NOTE_START_FUEL)
                        note_start = time;
                    else if (note == PUMPER_NOTE_END_FUEL)
                        note_end = time;
                }
                set->Release();
            }
        }
    }
    pump_time = note_end - note_start;
    if (pump_time < 1000)
        pump_time = 1000;

    // The web's nodes the attendant stands at and looks to
    int home = act_mission->GetWebPath()->FindNodeID(home_node_id);
    last_node = &act_mission->GetWebPath()->nodes[home];
    if (last_node->NumConns() > 0)
    {
        // At 0x47e113 the 16-bit index is widened before the mission pointer is read again.
        uint dest = last_node->GetConn(0)->node;
        C_mission *mission = (C_mission *const volatile &)act_mission;
        node = &mission->GetWebPath()->nodes[dest];
    }
    if (node && last_node)
    {
        pos = last_node->GetPos();
        S_vector d = node->GetPos() - last_node->GetPos();
        d.Normalize();
        dir = d;
    }

    // The collisions: the lower sphere and the upper one
    I3D_bvolume bv;
    frame->GetHRBoundVolume(bv);
    colls[0] = new tDynamicCollObject;
    colls[0]->type = DYNCOLL_SPHERE;
    colls[0]->frame = frame;
    colls[0]->owner = this;
    ((I3D_bsphere &)colls[0]->bsphere).radius = bv.bsphere.radius;
    colls[0]->flags = DYNCOLLF_DOG_PUMPER | DYNCOLLF_UPPER;
    colls[0]->matrix = (S_matrix *)&frame->GetMatrix();
    inv_matrix = frame->GetMatrix();
    inv_matrix.Invert();
    colls[0]->inv_matrix = &inv_matrix;
    colls[1] = new tDynamicCollObject;
    colls[1]->type = DYNCOLL_OBB;
    colls[1]->frame = frame;
    colls[1]->owner = this;
    ((I3D_bsphere &)colls[1]->bsphere).radius = bv.bsphere.radius;
    colls[1]->flags = DYNCOLLF_DOG_PUMPER | DYNCOLLF_LOWER;
    colls[1]->bbox = bv.bbox;
    colls[1]->matrix = (S_matrix *)&frame->GetMatrix();
    colls[1]->inv_matrix = &inv_matrix;
    S_vector full = bv.bbox.max - bv.bbox.min;
    const S_vector &half = S_vector(full.x * .5f, full.y * .5f, full.z * .5f);
    ((I3D_bsphere &)colls[0]->bsphere).pos = bv.bbox.min + half;
    ((I3D_bsphere &)colls[1]->bsphere).pos = pos;
    gifCollision.DynInsert(colls[0]);
    gifCollision.DynInsert(colls[1]);

    ground_timer.Reset(rnd(100) + 100);
    I3D_frame *notify = frame->FindChildFrame("notify", ENUMF_ALL);
    if (notify)
        notify->SetCallback((I3D_CALLBACK *)pumper_notify_callback, CBM_ANIMNOTE);
    pumping = false;
    InitSounds();
    wait_timer.Reset(rnd(2000) + 2000);
    // STRING: GAME 0x634450
    C_animations_machine_de_luxe::LoadTrack("turn1.tck");
    // STRING: GAME 0x634444
    C_animations_machine_de_luxe::LoadTrack("Nuda01.tck");
    // STRING: GAME 0x634438
    C_animations_machine_de_luxe::LoadTrack("Nuda02.tck");
    // STRING: GAME 0x634428
    sprintf(buf, "_pumpa_pumpa%i", id);
    pumpa_pumpa = act_mission->GetScene()->FindFrame(buf, ENUMF_ALL);
    DebustizeFrame(frame);
    NoShadowFrame(frame);
    xcigaro_particle = breath_particle = cigaro_particle = -1;
    ground();
}

// The collisions, sounds, particles and the cigarettes' models given up, the scene's own models found again by name
// and shown, the hose linked back to hadice_parent and put into its sector
// FUNCTION: GAME 0x47e6e0
void C_pumper::GameDone()
{
    C_actor::GameDone();
    ReleaseColls();
    if (hadice)
        hadice->StopAnimation(0);
    ReleaseSounds();
    I3D_frame *notify = frame->FindChildFrame("notify", ENUMF_ALL);
    if (notify)
        notify->SetCallback(NULL, CBM_ANIMNOTE);
    if (cigaro_particle != -1)
        act_mission->GetEffects()->DestroyParticle(cigaro_particle);
    if (breath_particle != -1)
        act_mission->GetEffects()->DestroyParticle(breath_particle);
    if (xcigaro_particle != -1)
        act_mission->GetEffects()->DestroyParticle(xcigaro_particle);
    if (cigaro)
        cigaro->Release();
    if (xcigaro)
        xcigaro->Release();
    if (cigaro_box)
        cigaro_box->Release();
    if (xcigaro_box)
        xcigaro_box->Release();
    char name[50];
    // STRING: GAME 0x6344f4
    sprintf(name, "_pumpa_cigaro%i", id);
    cigaro = (I3D_model *)act_mission->GetScene()->FindFrame(name, ENUMF_ALL);
    // STRING: GAME 0x6344e0
    sprintf(name, "_pumpa_cigaro_box%i", id);
    cigaro_box = (I3D_model *)act_mission->GetScene()->FindFrame(name, ENUMF_ALL);
    // STRING: GAME 0x6344cc
    sprintf(name, "_pumpa_xcigaro%i", id);
    xcigaro = (I3D_model *)act_mission->GetScene()->FindFrame(name, ENUMF_ALL);
    // STRING: GAME 0x6344b4
    sprintf(name, "_pumpa_xcigaro_box%i", id);
    xcigaro_box = (I3D_model *)act_mission->GetScene()->FindFrame(name, ENUMF_ALL);
    if (cigaro)
        cigaro->SetOn(true);
    if (cigaro_box)
        cigaro_box->SetOn(true);
    if (xcigaro)
        xcigaro->SetOn(true);
    if (xcigaro_box)
        xcigaro_box->SetOn(true);
    if (hadice && hadice_parent)
    {
        hadice->LinkTo(hadice_parent, I3DLINK_UPDMATRIX);
        // The frame and the scene in locals, as the original (the call's inlining)
        I3D_frame *frm = hadice;
        I3D_scene *scene = act_mission->GetScene();
        scene->SetFrameSectorPos(frm, frm->GetWorldPos());
    }
}

// Anything but the car refuelled frightens an attendant not at work, whose panic the game's don_ocas then hears of
// FUNCTION: GAME 0x47e940
bool C_pumper::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    if (state == PUMPER_STATE_PANIC || IsPumping() || act == car)
        return false;
    state = PUMPER_STATE_PANIC;
    I3D_frame *panic = PumperPanic();
    if (panic)
        act_mission->GetGame()->GetDonOcas()->Collision(act, v1, v2, v3, f, panic);
    return true;
}

// FUNCTION: GAME 0x47e9c0
bool C_pumper::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    if (state == PUMPER_STATE_PANIC || IsPumping())
        return false;
    state = PUMPER_STATE_PANIC;
    I3D_frame *panic = PumperPanic();
    if (panic)
        act_mission->GetGame()->GetDonOcas()->Hit(type, v1, v2, v3, f, act, u, panic);
    return true;
}

// The attendant's decisions by state: the timers and the animations end a state (ChooseNextAction picks the next), an
// attendant out of the player's sight is put back where he works. Open: the scheduling in the panic's block (the
// FindNodeID argument's load, the half's products).
// FUNCTION: GAME 0x47ea30
void C_pumper::AI(uint time)
{
    switch (state)
    {
    case PUMPER_STATE_IDLE:
    case PUMPER_STATE_NUDA_WAIT:
    case PUMPER_STATE_SMOKE_LOOP:
        if (wait_timer.Tick(time))
            ChooseNextAction();
        break;
    case PUMPER_STATE_TURN:
    case PUMPER_STATE_UNKNOWN_3:
    case PUMPER_STATE_NUDA_PLAY:
    case PUMPER_STATE_SMOKE_PUFF:
    case PUMPER_STATE_SMOKE_LIGHT:
    case PUMPER_STATE_SMOKE_TOSS:
    {
        uint anim_time, anim_length;
        anims.GetActiveAnimTime(anim_time, anim_length);
        if (anim_time + 250 > anim_length)
            ChooseNextAction();
        break;
    }
    case PUMPER_STATE_WALK:
        AI_walk(time);
        break;
    case PUMPER_STATE_TALK_PREPARE:
    case PUMPER_STATE_AT_PUMP:
        ChooseNextAction();
        break;
    case PUMPER_STATE_PUMP:
    {
        hadice->Tick(time);
        uint anim_length, anim_time;
        anims.GetActiveAnimTime(anim_time, anim_length);
        if (anim_time + 250 > anim_length)
            ChooseNextAction();
        if (pumping)
            car->SetFuel(car->GetTankFuel() + time * fuel_rate);
        break;
    }
    case PUMPER_STATE_TALK:
    case PUMPER_STATE_START:
    case PUMPER_STATE_PLAYER_TALK:
    case PUMPER_STATE_PLAYER_REPLY:
        if (!DabingIsSpeaking(dabing_channel))
            ChooseNextAction();
        break;
    case PUMPER_STATE_PANIC:
    {
        if (!pumpa_pumpa || !pumpa_pumpa->IsOn())
            return;
        S_vector delta = act_mission->GetScene()->GetActiveCamera()->GetWorldPos() - frame->GetWorldPos();
        // The original tests for "not farther" with the compare of `>`
        if (!(delta.Magnitude() > 200.0f))
            return;
        I3D_bvolume bvol;
        frame->GetHRBoundVolume(bvol);
        state = PUMPER_STATE_IDLE;
        next_anim = GetAnimIndex(ANIM_BREATH01A);
        int fid = act_mission->GetWebPath()->FindNodeID(home_node_id);
        last_node = &act_mission->web_path->nodes[fid];
        if (last_node->NumConns() > 0)
            node = &act_mission->web_path->nodes[last_node->GetConn(0)->GetNode()];
        if (node && last_node)
        {
            pos = last_node->GetPos();
            S_vector d = node->GetPos() - last_node->GetPos();
            d.Normalize();
            dir = d;
        }
        frame->SetOn(true);
        frame->SetPos(pos);
        frame->SetDir(dir, 0.0f);
        frame->Update();
        colls[0] = new tDynamicCollObject;
        colls[0]->type = DYNCOLL_SPHERE;
        colls[0]->frame = frame;
        colls[0]->owner = this;
        ((I3D_bsphere &)colls[0]->bsphere).radius = bvol.bsphere.radius;
        colls[0]->flags = DYNCOLLF_DOG_PUMPER | DYNCOLLF_UPPER;
        colls[0]->matrix = (S_matrix *)&frame->GetMatrix();
        inv_matrix = frame->GetMatrix();
        inv_matrix.Invert();
        colls[0]->inv_matrix = &inv_matrix;
        colls[1] = new tDynamicCollObject;
        colls[1]->type = DYNCOLL_OBB;
        colls[1]->frame = frame;
        colls[1]->owner = this;
        ((I3D_bsphere &)colls[1]->bsphere).radius = bvol.bsphere.radius;
        colls[1]->flags = DYNCOLLF_DOG_PUMPER | DYNCOLLF_LOWER;
        colls[1]->bbox = bvol.bbox;
        colls[1]->matrix = (S_matrix *)&frame->GetMatrix();
        colls[1]->inv_matrix = &inv_matrix;
        S_vector half = 0.5f * (bvol.bbox.max - bvol.bbox.min);
        ((I3D_bsphere &)colls[0]->bsphere).pos = bvol.bbox.min + half;
        ((I3D_bsphere &)colls[1]->bsphere).pos = pos;
        gifCollision.DynInsert(colls[0]);
        gifCollision.DynInsert(colls[1]);
        ground_timer.Reset(rnd(100) + 100);
        InitSounds();
        ground();
        return;
    }
    }
    SetAnim(0.0f);
    if (anims.IsActive())
        anims.Tick(time);
    frame->Tick(time);
}

// Walks to the node, then chooses the next action. Open: step and Magnitude's square in each other's stack slots.
// FUNCTION: GAME 0x47f170
void C_pumper::AI_walk(uint time)
{
    if (!node)
        return;
    S_vector target = node->GetPos();
    target.y = 0.0f;
    S_vector from = pos;
    from.y = 0.0f;
    if (AI_turn(time, target))
    {
        next_anim = GetAnimIndex(ANIM_WALK1);
        anim_once = false;
        anim_use_track = false;
        S_vector to_node = target - from;
        float dt = time * 0.001f;
        float step = dt * walk_speed;
        if (step >= to_node.Magnitude())
        {
            pos.x = target.x;
            pos.z = target.z;
            ChooseNextAction();
            return;
        }
        to_node.Normalize();
        to_node *= step;
        pos += to_node;
    }
}

// Turns towards the target, in steps of the time: true once it faces it (PS2's second parameter is a reference)
// FUNCTION: GAME 0x47f3e0
bool C_pumper::AI_turn(uint time, S_vector target)
{
    S_vector to_target = target - pos;
    to_target.y = 0.0f;
    bool facing = true;
    S_vector cur = dir;
    cur.y = 0.0f;
    float angle = AngleTo2(S_vector2(to_target.x, to_target.z), S_vector2(cur.x, cur.z));
    if (angle > PI / 4)
    {
        next_anim = GetAnimIndex(ANIM_LEFT1);
        anim_once = false;
        anim_use_track = false;
        facing = false;
    }
    if (angle < -PI / 4)
    {
        next_anim = GetAnimIndex(ANIM_RIGHT1);
        anim_once = false;
        anim_use_track = false;
        facing = false;
    }
    float step = (angle > 0.0f ? -1.0f : 1.0f) * (time * 0.001f);
    if (fabs(step) > fabs(angle))
        dir = to_target;
    else
    {
        RotateDir(cur, step);
        dir = cur;
    }
    return facing;
}

// The pump's "_pumpa_pumpa%i" turned off hides the hose and panics the attendant; else the frame follows him, the
// ground timer puts him onto the ground every 100 to 200 ms, the collisions follow the frame, and the particles' timer
// ends the breath and the second cigarette's smoke
// FUNCTION: GAME 0x47f560
void C_pumper::Update(uint time)
{
    if (pumpa_pumpa && !pumpa_pumpa->IsOn())
    {
        hadice->SetOn(false);
        if (state != PUMPER_STATE_PANIC)
            PumperPanic();
    }
    if (state == PUMPER_STATE_PANIC)
        return;
    frame->SetPos(pos);
    frame->SetDir(dir, 0.0f);
    frame->Update();
    if (ground_timer.Tick(time))
    {
        ground_timer.Reset(rnd(100) + 100);
        ground();
    }
    if (colls[0] && colls[1])
    {
        I3D_bvolume bvol = frame->GetHRBoundVolume();
        S_vector sphere_pos = ((bvol.bbox.max + bvol.bbox.min) * 0.5f) * frame->GetMatrix();
        ((I3D_bsphere &)colls[0]->bsphere).pos = sphere_pos;
        ((I3D_bsphere &)colls[1]->bsphere).pos = sphere_pos;
        inv_matrix = frame->GetMatrix();
        inv_matrix.Invert();
        if (act_state != ACTSTATE_NONE)
        {
            gifCollision.DynUpdate(colls[0]);
            gifCollision.DynUpdate(colls[1]);
        }
    }
    if (breath_particle != -1 && particle_timer.Tick(time))
    {
        act_mission->GetEffects()->DestroyParticle(breath_particle);
        breath_particle = -1;
    }
    if (xcigaro_particle != -1 && particle_timer.Tick(time))
    {
        act_mission->GetEffects()->DestroyParticle(xcigaro_particle);
        xcigaro_particle = -1;
    }
}

// From a metre above, a line 2.5 metres down, the attendant's own collisions left out
// FUNCTION: GAME 0x47f830
void C_pumper::ground()
{
    gifCollision.DynSetNextCollOwnerMult(colls, 2, NULL);
    S_vector hit, normal;
    int coll = gifCollision.TestLineV(pos + S_vector(0.0f, 1.0f, 0.0f), S_vector(0.0f, -2.5f, 0.0f), &hit,
        &normal, COLF_ALL & ~(DYNCOLLF_TRACK | DYNCOLLF_LOWER), 0);
    gifCollision.DynSetNextCollOwner(NULL, NULL);
    if (coll)
        pos = hit;
}

// FUNCTION: GAME 0x47f8e0
void C_pumper::SetAnim(float start)
{
    if (anim == next_anim)
        return;
    const char *name = next_anim < ANIM_INFO_END ? _anim_info_[next_anim].name : GetSpecAnimName(next_anim);
    if (name)
        anims.SetAnim(name, false, false, anim_once, 4.0f, start, anim_use_track, false, NULL, false, (uint)-1);
    anim = next_anim;
}

// The attendant's next step, where the state's animation or speech has ended (PS2 name): the idle animations and the
// smoking in turn, the walk to the pump's node and the refuelling, the talks, and the way back.
// Ending the wait and tossing the cigarette both return to idle. VC6 shares their timer and animation code.
// FUNCTION: GAME 0x47f950
void C_pumper::ChooseNextAction()
{
    switch (state)
    {
    case PUMPER_STATE_IDLE:
        if (rnd(2))
        {
            state = PUMPER_STATE_NUDA_WAIT;
            anim_once = false;
            anim_use_track = false;
            repeats = rnd(3) + 1;
            wait_timer.Reset(rnd(3000) + 1000);
            next_anim = PUMPER_ANIM_NUDA_STATIV;
        }
        else
        {
            state = PUMPER_STATE_SMOKE_LIGHT;
            anim_once = false;
            anim_use_track = false;
            repeats = rnd(3) + 3;
            wait_timer.Reset(rnd(400));
            next_anim = PUMPER_ANIM_KURAK_ZAPALENI;
        }
        break;
    case PUMPER_STATE_NUDA_WAIT:
        if (!repeats)
        {
            state = PUMPER_STATE_IDLE;
            anim_once = false;
            anim_use_track = false;
            wait_timer.Reset(rnd(3000) + 1000);
            next_anim = GetAnimIndex(ANIM_BREATH01A);
        }
        else
        {
            repeats--;
            state = PUMPER_STATE_NUDA_PLAY;
            anim_once = true;
            switch (rnd(3))
            {
            case 0:
                anim_use_track = true;
                next_anim = PUMPER_ANIM_NUDA01;
                break;
            case 1:
                anim_use_track = true;
                next_anim = PUMPER_ANIM_NUDA02;
                break;
            case 2:
                anim_use_track = false;
                next_anim = PUMPER_ANIM_NUDA03;
                break;
            }
        }
        break;
    case PUMPER_STATE_SMOKE_LOOP:
        anim_use_track = false;
        if (!repeats)
        {
            state = PUMPER_STATE_SMOKE_TOSS;
            anim_once = false;
            next_anim = PUMPER_ANIM_KURAK_ZAHOZENI;
        }
        else
        {
            repeats--;
            state = PUMPER_STATE_SMOKE_PUFF;
            anim_once = true;
            next_anim = PUMPER_ANIM_KURAK_POTAHNUTI;
        }
        break;
    case PUMPER_STATE_NUDA_PLAY:
        state = PUMPER_STATE_NUDA_WAIT;
        anim_once = false;
        anim_use_track = false;
        wait_timer.Reset(rnd(3000) + 1000);
        next_anim = PUMPER_ANIM_NUDA_STATIV;
        break;
    case PUMPER_STATE_SMOKE_PUFF:
    case PUMPER_STATE_SMOKE_LIGHT:
        state = PUMPER_STATE_SMOKE_LOOP;
        anim_once = false;
        anim_use_track = false;
        wait_timer.Reset(7500);
        next_anim = PUMPER_ANIM_KURAK_LOOP;
        break;
    case PUMPER_STATE_SMOKE_TOSS:
        state = PUMPER_STATE_IDLE;
        anim_once = false;
        anim_use_track = false;
        wait_timer.Reset(rnd(3000) + 1000);
        next_anim = GetAnimIndex(ANIM_BREATH01A);
        break;
    case PUMPER_STATE_WALK:
        if (node->GetId() == pump_node_id)
        {
            state = PUMPER_STATE_AT_PUMP;
            anim_once = false;
            anim_use_track = false;
            next_anim = GetAnimIndex(ANIM_BREATH01A);
        }
        else if (node->GetId() == home_node_id)
        {
            state = PUMPER_STATE_IDLE;
            anim_once = false;
            anim_use_track = false;
            next_anim = GetAnimIndex(ANIM_BREATH01A);
            act_mission->GetGame()->GetCamera().PopMode(false);
            C_web_node *t = last_node;
            last_node = node;
            node = t;
            dir = node->GetPos() - last_node->GetPos();
            if (car)
            {
                I3D_frame *frm = car->GetFrame();
                S_vector car_pos = frm->GetPos();
                S_vector right = frm->GetMatrix()(0);
                right.Normalize();
                car_pos += right;
                car->GetFrame()->SetPos(car_pos);
                car->Reset(0.0f, false);
                act_mission->GetGame()->GetCamera().SetCar(car);
                car->SetEngineOn(true, true);
                car->Lock(false);
                C_human *owner = car->GetOwner(0);
                if (owner->GetType() == ACTOR_PLAYER)
                    ((C_player *)owner)->LockControls(false);
            }
            car = NULL;
            ground();
        }
        else
            NextNode();
        break;
    case PUMPER_STATE_AT_PUMP:
        state = PUMPER_STATE_PUMP;
        next_anim = GetAnimIndex(ANIM_PUMPAR);
        anim_once = true;
        anim_use_track = false;
        fuel_rate = (car->GetTankSize() - car->GetTankFuel()) / pump_time;
        if (hadice)
        {
            hadice->SetAnimTime(0, 0);
            hadice->Tick(0);
        }
        break;
    case PUMPER_STATE_PUMP:
        state = PUMPER_STATE_TURN;
        anim_once = false;
        anim_use_track = true;
        next_anim = PUMPER_ANIM_TURN1;
        break;
    case PUMPER_STATE_TALK_PREPARE:
        state = PUMPER_STATE_TALK;
        next_anim = GetAnimIndex(ANIM_BREATH01A);
        anim_once = false;
        anim_use_track = false;
        dabing_channel = DabingGetFreeChanel();
        DabingSetModel(dabing_channel, (I3D_model *)frame);
        DabingSpeak(dabing_channel, dabing_id, false, 0);
        break;
    case PUMPER_STATE_START:
        state = PUMPER_STATE_PLAYER_TALK;
        dabing_channel = DabingGetFreeChanel();
        DabingSetModel(dabing_channel, (I3D_model *)act_mission->GetGame()->GetPlayer()->GetFrame());
        DabingSpeak(dabing_channel, PUMPER_SPEECH_PLAYER_START, false, 0);
        break;
    case PUMPER_STATE_PLAYER_TALK:
        state = PUMPER_STATE_WALK;
        break;
    case PUMPER_STATE_TALK:
        state = PUMPER_STATE_PLAYER_REPLY;
        dabing_channel = DabingGetFreeChanel();
        DabingSetModel(dabing_channel, (I3D_model *)act_mission->GetGame()->GetPlayer()->GetFrame());
        DabingSpeak(dabing_channel, PUMPER_SPEECH_PLAYER_END, false, 0);
        break;
    case PUMPER_STATE_PLAYER_REPLY:
    {
        C_web_node *t = last_node;
        last_node = node;
        state = PUMPER_STATE_WALK;
        anim_once = false;
        anim_use_track = false;
        node = t;
        break;
    }
    case PUMPER_STATE_TURN:
        state = PUMPER_STATE_TALK_PREPARE;
        next_anim = GetAnimIndex(ANIM_BREATH01A);
        anim_once = false;
        anim_use_track = false;
        break;
    }
}

// FUNCTION: GAME 0x480110
void C_pumper::NextNode()
{
    C_web_node *next = NULL;
    for (int i = node->NumConns(); i--; )
    {
        next = &act_mission->web_path->nodes[node->GetConn(i)->GetNode()];
        if (next != last_node && (next->GetFlags() & WEBF_WALK_AREA))
            break;
        next = NULL;
    }
    last_node = node;
    node = next;
}

// The attendant starts to refuel the car: the car is put by the pump, its engine off and its doors locked, and the
// camera looks at the pump's frame. Open: the original computes the fuel cap's x offset first and keeps both offsets
// on the FPU stack, ours z first through memory.
// FUNCTION: GAME 0x480190
bool C_pumper::Start(C_car *car)
{
    if (CanPump(car))
    {
        state = PUMPER_STATE_START;
        next_anim = GetAnimIndex(ANIM_BREATH01A);
        anim_once = false;
        anim_use_track = false;
        dabing_channel = DabingGetFreeChanel();
        DabingSetModel(dabing_channel, (I3D_model *)frame);
        DabingSpeak(dabing_channel, PUMPER_SPEECH_SERVE, false, 0);
        if (cigaro)
            cigaro->SetOn(false);
        if (cigaro_box)
            cigaro_box->SetOn(false);
        if (xcigaro)
            xcigaro->SetOn(false);
        if (xcigaro_box)
            xcigaro_box->SetOn(false);
        if (cigaro_particle != -1)
            act_mission->GetEffects()->DestroyParticle(cigaro_particle);
        if (breath_particle != -1)
            act_mission->GetEffects()->DestroyParticle(breath_particle);
        if (xcigaro_particle != -1)
            act_mission->GetEffects()->DestroyParticle(xcigaro_particle);
        car->Deactivate(0);
        car->GetFrame()->SetDir(pump_frame->GetDir(), 0.0f);
        car->GetFrame()->Update();
        car->Reset(0.0f, false);
        car->Deactivate(0);
        S_vector fuel_offset;
        fuel_offset = car->GetFuelPos() * car->GetModelMatrix();
        const S_vector &pump_pos = pump_frame->GetPos();
        fuel_offset.x -= pump_pos.x;
        fuel_offset.z -= pump_pos.z;
        const S_vector &pos = car->GetFrame()->GetPos();
        S_vector place(pos.x - fuel_offset.x, pos.y, pos.z - fuel_offset.z);
        car->GetFrame()->SetPos(place);
        car->Reset(0.0f, false);
        car->SetActState(ACTSTATE_ACTIVE);
        car->locks++;
        car->SetEngineOn(false, true);
        C_human *owner = car->GetOwner(0);
        if (owner->GetType() == ACTOR_PLAYER)
            ((C_player *)owner)->LockControls(true);
        act_mission->GetGame()->GetCamera().PushMode();
        C_game *game = act_mission->GetGame();
        game->GetCamera().SetLookTo(camera_frame->GetPos(), frame->FindChildFrame("base", ENUMF_ALL));
        this->car = car;
        return true;
    }
    return false;
}

// Whether the attendant can serve the car, PUMPER_*: 0 for a car whose fuel cap isn't within six metres of the pump's
// frame; PUMPER_BUSY, with a text on the HUD, while the police or a chase are after the player, or where the car isn't
// parked by the pump (within four metres of it, standing still, facing its way within 45 degrees).
// FUNCTION: GAME 0x4805d0
int C_pumper::CanPump(C_car *car)
{
    if (!pump_frame || state == PUMPER_STATE_PANIC)
        return 0;
    S_vector p = pump_frame->GetPos();
    S_vector q;
    q = car->GetFuelPos() * car->GetModelMatrix();
    // The original tests "within" with `<=` and negates it
    if (!((p - q).Magnitude() <= PUMPER_FUEL_RANGE))
        return 0;
    if (car->GetOwner(0) && act_mission->GetGame()->GetShvestky()->IdePoliciePoPlayeroviBoPumper())
    {
        mafiaIndicators.RaceFlashText(textDatabase.GetText(PUMPER_TEXT_POLICE), 4.0f);
        return PUMPER_BUSY;
    }
    if (act_mission->GetGame()->GetSledovacka()->HoniMiHoNekdoZKanclu(car))
    {
        mafiaIndicators.RaceFlashText(textDatabase.GetText(PUMPER_TEXT_POLICE), 4.0f);
        return PUMPER_BUSY;
    }
    S_vector car_pos = car->GetPos();
    if ((p - car_pos).Magnitude() <= PUMPER_CAR_RANGE) {
        if (car->GetSpeed() <= PUMPER_CAR_SPEED) {
            if (car->GetDir().AngleTo(pump_frame->GetDir()) <= PUMPER_CAR_ANGLE)
                return PUMPER_CAN_PUMP;
        } else
            return PUMPER_BUSY;
    }
    mafiaIndicators.RaceFlashText(textDatabase.GetText(PUMPER_TEXT_PARK), 4.0f);
    return PUMPER_BUSY;
}

// The notes of the attendant's animations, which the model's "notify" frame gets (PS2 name): the fuel's and the
// cigarette's sounds, the cigarettes' models and smoke, the smoker's breath.
// FUNCTION: GAME 0x4809c0
uint __stdcall pumper_notify_callback(I3D_frame *frm, LS3D_CALLBACK_MESSAGE message, uint param1, uint param2)
{
    if (!frm)
        return 0;
    C_actor **p = GetFrameActor(frm->GetParent());
    if (p && *p)
    {
        C_pumper *pumper = (C_pumper *)*p;
        if (pumper->GetType() == ACTOR_PUMPER)
        {
            // The effects through the mission's accessor, as the original (its inlining)
            switch (param1)
            {
            case PUMPER_NOTE_START_FUEL:
                pumper->StartPumpFuel();
                break;
            case PUMPER_NOTE_END_FUEL:
                pumper->EndPumpFuel();
                break;
            case PUMPER_NOTE_SOUND_2:
                pumper->PlaySound(2, true);
                break;
            case PUMPER_NOTE_SOUND_4:
                pumper->PlaySound(4, true);
                break;
            case PUMPER_NOTE_SOUND_1:
                pumper->PlaySound(1, true);
                break;
            case PUMPER_NOTE_SOUND_5:
                pumper->PlaySound(5, true);
                break;
            case PUMPER_NOTE_STEP_R:
            case PUMPER_NOTE_STEP_L:
                pumper->PlaySound(0, true);
                break;
            case PUMPER_NOTE_CIGARO_BOX_ON:
                if (pumper->GetCigaroBox())
                    pumper->GetCigaroBox()->SetOn(true);
                break;
            case PUMPER_NOTE_CIGARO_ON:
                if (pumper->GetCigaro())
                    pumper->GetCigaro()->SetOn(true);
                break;
            case PUMPER_NOTE_SMOKE:
                if (pumper->GetCigaro())
                    pumper->SetCigaroParticle(act_mission->GetEffects()->CreateParticle(PUMPER_PARTICLE_CIGARO,
                        S_vector(0.0f, 0.0f, -.1f), S_vector(0.0f, 1.0f, 0.0f), 0, pumper->GetCigaro()));
                if (pumper->GetXcigaro())
                    pumper->SetXcigaroParticle(act_mission->GetEffects()->CreateParticle(PUMPER_PARTICLE_XCIGARO,
                        S_vector(0.0f, 0.0f, -.1f), S_vector(0.0f, 1.0f, 0.0f), 0, pumper->GetXcigaro()));
                pumper->GetParticleTimer().Reset(1000);
                break;
            case PUMPER_NOTE_CIGARO_BOX_OFF:
                if (pumper->GetCigaroBox())
                    pumper->GetCigaroBox()->SetOn(false);
                break;
            case PUMPER_NOTE_CIGARO_OFF:
                if (pumper->GetCigaro())
                {
                    pumper->GetCigaro()->SetOn(false);
                    if (pumper->GetCigaroParticle() != -1)
                        act_mission->GetEffects()->DestroyParticle(pumper->GetCigaroParticle());
                }
                break;
            case PUMPER_NOTE_BREATH:
            {
                I3D_frame *neck = pumper->GetFrame()->FindChildFrame("neck", ENUMF_ALL);
                pumper->SetBreathParticle(act_mission->GetEffects()->CreateParticle(PUMPER_PARTICLE_BREATH,
                    S_vector(0.0f, 0.0f, 0.0f), S_vector(0.0f, 0.0f, 1.0f), 0, neck));
                pumper->GetParticleTimer().Reset(6500);
                break;
            }
            case PUMPER_NOTE_CIGARO_BOX_TO_X:
                if (pumper->GetCigaroBox())
                    pumper->GetCigaroBox()->SetOn(false);
                if (pumper->GetXcigaroBox())
                    pumper->GetXcigaroBox()->SetOn(true);
                break;
            case PUMPER_NOTE_X_TO_CIGARO_BOX:
                if (pumper->GetXcigaroBox())
                    pumper->GetXcigaroBox()->SetOn(false);
                if (pumper->GetCigaroBox())
                    pumper->GetCigaroBox()->SetOn(true);
                break;
            case PUMPER_NOTE_CIGARO_TO_X:
                if (pumper->GetCigaro())
                    pumper->GetCigaro()->SetOn(false);
                if (pumper->GetXcigaro())
                    pumper->GetXcigaro()->SetOn(true);
                break;
            case PUMPER_NOTE_X_TO_CIGARO:
                if (pumper->GetXcigaro())
                    pumper->GetXcigaro()->SetOn(false);
                if (pumper->GetCigaro())
                    pumper->GetCigaro()->SetOn(true);
                break;
            }
        }
    }
    return 0;
}

// FUNCTION: GAME 0x480da0
void C_pumper::StartPumpFuel()
{
    pumping = true;
    if (sounds[PUMPER_SOUND_FUEL])
    {
        sounds[PUMPER_SOUND_FUEL]->SetLoop(true);
        sounds[PUMPER_SOUND_FUEL]->SetOn(true);
    }
}

// The tank filled, for 500 of the score
// FUNCTION: GAME 0x480dd0
void C_pumper::EndPumpFuel()
{
    pumping = false;
    if (car)
    {
        car->SetFuel(car->GetTankSize());
        act_mission->GetGame()->ScoreSet(act_mission->GetGame()->GetScore() - PUMPER_FUEL_PRICE);
    }
    PlaySound(PUMPER_SOUND_FUEL, false);
}

// FUNCTION: GAME 0x480e20
void C_pumper::InitSounds()
{
    for (int i = 0; i < PUMPER_NUM_SOUNDS; i++)
        InitSound(i);
}

// FUNCTION: GAME 0x480e40
void C_pumper::InitSound(uint i)
{
    if (i >= PUMPER_NUM_SOUNDS || sounds[i])
        return;
    sounds[i] = act_mission->FrmActBuff_GetActorSound(this, i);
    if (sounds[i])
        return;
    sounds[i] = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
    if (sounds[i] && !sound_table.ConstructSound(sounds[i], sound_ids[i]))
    {
        sounds[i]->Release();
        sounds[i] = NULL;
    }
    if (sounds[i])
    {
        sounds[i]->SetOn(false);
        sounds[i]->SetLoop(false);
        sounds[i]->LinkTo(frame, 0);
    }
}

// FUNCTION: GAME 0x480f00
void C_pumper::ReleaseSounds()
{
    for (int i = 0; i < PUMPER_NUM_SOUNDS; i++)
    {
        if (sounds[i])
        {
            act_mission->FrmActBuff_StoreActorSound(this, i, sounds[i]);
            sounds[i] = NULL;
        }
    }
}

// FUNCTION: GAME 0x480f40
const char *C_pumper::GetSpecAnimName(uint id)
{
    switch (id)
    {
    case PUMPER_ANIM_NUDA01:
        // STRING: GAME 0x634584
        return "Nuda01.I3D";
    case PUMPER_ANIM_NUDA02:
        // STRING: GAME 0x634578
        return "Nuda02.I3D";
    case PUMPER_ANIM_NUDA03:
        // STRING: GAME 0x63456c
        return "Nuda03.I3D";
    case PUMPER_ANIM_NUDA_STATIV:
        // STRING: GAME 0x63455c
        return "NudaStativ.I3D";
    case PUMPER_ANIM_KURAK_ZAPALENI:
        // STRING: GAME 0x634548
        return "KurakZapaleni.I3D";
    case PUMPER_ANIM_KURAK_ZAHOZENI:
        // STRING: GAME 0x634534
        return "KurakZahozeni.I3D";
    case PUMPER_ANIM_KURAK_POTAHNUTI:
        // STRING: GAME 0x634520
        return "KurakPotahnuti.I3D";
    case PUMPER_ANIM_KURAK_LOOP:
        // STRING: GAME 0x634510
        return "KurakLoop.I3D";
    case PUMPER_ANIM_TURN1:
        // STRING: GAME 0x634504
        return "turn1.I3D";
    }
    return NULL;
}

// The attendant becomes a panicking pedestrian: the cigarettes' models and the particles gone, a copy of his model
// (put where he is) given to the traffic generators, who make it panic, he himself out of the scene and out of the
// collisions and sounds. The copy is the result, which Collision and Hit pass on to the game's don_ocas; NULL while
// he pumps.
// FUNCTION: GAME 0x480fd0
I3D_frame *C_pumper::PumperPanic()
{
    if (IsPumping())
        return NULL;
    state = PUMPER_STATE_PANIC;
    if (cigaro)
        cigaro->SetOn(false);
    if (cigaro_box)
        cigaro_box->SetOn(false);
    if (xcigaro)
        xcigaro->SetOn(false);
    if (xcigaro_box)
        xcigaro_box->SetOn(false);
    if (cigaro_particle != -1)
        act_mission->GetEffects()->DestroyParticle(cigaro_particle);
    if (breath_particle != -1)
        act_mission->GetEffects()->DestroyParticle(breath_particle);
    if (xcigaro_particle != -1)
        act_mission->GetEffects()->DestroyParticle(xcigaro_particle);
    I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    model->Duplicate(frame);
    model->m_UserData = 0;
    model->SetPos(frame->GetPos());
    model->SetRot(frame->GetRot());
    C_traffic_generator::DetachMesh(model);
    C_traffic_generator::AddFreePerson(model, NULL, false);
    C_traffic_generator::NewPanic(model);
    frame->SetOn(false);
    ReleaseColls();
    ReleaseSounds();
    return model;
}

// FUNCTION: GAME 0x481190
int C_pumper::SaveGameGetSize()
{
    return C_actor::SaveGameGetSize() + sizeof(S_pumper_savegame);
}

// The actor's, then the attendant's state, which it doesn't step over in the buffer (as the original)
// FUNCTION: GAME 0x4811a0
bool C_pumper::SaveGameSave(void **buf)
{
    if (!C_actor::SaveGameSave(buf))
        return false;
    S_pumper_savegame *s = (S_pumper_savegame *)*buf;
    s->version = PUMPER_SAVEGAME_VERSION;
    s->unknown_cc = unknown_cc;
    s->state = state;
    s->pos = pos;
    s->dir = dir;
    s->next_anim = next_anim;
    s->anim_once = anim_once;
    s->anim_use_track = anim_use_track;
    uint time, length;
    anims.GetActiveAnimTime(time, length);
    s->anim_time = (float)time / length;
    s->model_anim_time = hadice->GetAnimTime(0);
    if (node)
        s->node = node - act_mission->GetWebPath()->GetNodes();
    else
        s->node = -1;
    if (last_node)
        s->last_node = last_node - act_mission->GetWebPath()->GetNodes();
    else
        s->last_node = -1;
    if (unknown_214)
        s->unknown_214 = unknown_214 - act_mission->GetWebPath()->GetNodes();
    else
        s->unknown_214 = -1;
    if (car)
        s->car = car->GetNumber();
    else
        s->car = -1;
    s->pump_time = pump_time;
    s->fuel_rate = fuel_rate;
    s->pumping = pumping;
    s->timer_period = wait_timer.period;
    s->timer_time = wait_timer.time;
    s->repeats = repeats;
    if (cigaro)
        s->cigaro_on = cigaro->IsOn();
    else
        s->cigaro_on = false;
    if (cigaro_box)
        s->cigaro_box_on = cigaro_box->IsOn();
    else
        s->cigaro_box_on = false;
    if (xcigaro)
        s->xcigaro_on = xcigaro->IsOn();
    else
        s->xcigaro_on = false;
    if (xcigaro_box)
        s->xcigaro_box_on = xcigaro_box->IsOn();
    else
        s->xcigaro_box_on = false;
    return true;
}

// The actor's, then the attendant's state (the buffer isn't stepped over, as in SaveGameSave). The cigarettes' third
// and fourth switch the first and second (the original's slip, kept), and the state puts the car and the camera back.
// FUNCTION: GAME 0x4813e0
bool C_pumper::SaveGameLoad(void **buf)
{
    if (!C_actor::SaveGameLoad(buf))
        return false;
    S_pumper_savegame *s = (S_pumper_savegame *)*buf;
    if (s->version != PUMPER_SAVEGAME_VERSION)
        return false;
    unknown_cc = s->unknown_cc;
    state = s->state;
    pos = s->pos;
    dir = s->dir;
    next_anim = s->next_anim;
    anim_once = s->anim_once;
    anim_use_track = s->anim_use_track;
    SetAnim(s->anim_time);
    hadice->SetAnimTime(0, s->model_anim_time);
    // node twice, as the original
    if (s->node < act_mission->GetWebPath()->NumNodes())
        node = &act_mission->web_path->nodes[s->node];
    else
        node = NULL;
    if (s->node < act_mission->GetWebPath()->NumNodes())
        node = &act_mission->web_path->nodes[s->node];
    else
        node = NULL;
    if (s->last_node < act_mission->GetWebPath()->NumNodes())
        last_node = &act_mission->web_path->nodes[s->last_node];
    else
        last_node = NULL;
    if (s->unknown_214 < act_mission->GetWebPath()->NumNodes())
        unknown_214 = &act_mission->web_path->nodes[s->unknown_214];
    else
        unknown_214 = NULL;
    if (s->car != -1)
        car = (C_car *)act_mission->GetGame()->GetActorFromGUID(s->car);
    else
        car = NULL;
    fuel_rate = s->fuel_rate;
    pumping = s->pumping;
    wait_timer.Reset(s->timer_period);
    wait_timer.Tick(s->timer_time);
    repeats = s->repeats;
    if (cigaro)
        cigaro->SetOn(s->cigaro_on);
    if (cigaro_box)
        cigaro_box->SetOn(s->cigaro_box_on);
    if (xcigaro)
        cigaro->SetOn(s->xcigaro_on);
    if (xcigaro_box)
        cigaro_box->SetOn(s->xcigaro_box_on);
    switch (state)
    {
    case PUMPER_STATE_WALK:
    case PUMPER_STATE_TURN:
    case PUMPER_STATE_PUMP:
    case PUMPER_STATE_TALK:
    case PUMPER_STATE_AT_PUMP:
        if (car)
        {
            car->SetActState(ACTSTATE_ACTIVE);
            car->locks++;
            C_human *owner = car->GetOwner(0);
            if (owner->GetType() == ACTOR_PLAYER)
                ((C_player *)owner)->LockControls(true);
            act_mission->GetGame()->GetCamera().PushMode();
            act_mission->GetGame()->GetCamera().SetLookTo(camera_frame->GetPos(), frame);
        }
        break;
    case PUMPER_STATE_SMOKE_LOOP:
    case PUMPER_STATE_SMOKE_PUFF:
    case PUMPER_STATE_SMOKE_LIGHT:
    case PUMPER_STATE_SMOKE_TOSS:
    {
        S_vector particle_dir(0.0f, 1.0f, 0.0f);
        S_vector particle_pos(0.0f, 0.0f, 0.0f);
        cigaro_particle = act_mission->GetEffects()->CreateParticle(PUMPER_PARTICLE_CIGARO, particle_pos, particle_dir,
            0, GetCigaro());
        break;
    }
    case PUMPER_STATE_PANIC:
        frame->SetOn(false);
        ReleaseColls();
        break;
    }
    if (pumpa_pumpa && !pumpa_pumpa->IsOn())
        hadice->SetOn(false);
    Update(0);
    return true;
}

// FUNCTION: GAME 0x481770
void C_pumper::PlaySound(uint i, bool on)
{
    if (i < PUMPER_NUM_SOUNDS && sounds[i])
        sounds[i]->SetOn(on);
}

// FUNCTION: GAME 0x4817a0
void C_pumper::ReleaseColls()
{
    if (colls[0])
    {
        gifCollision.DynErase(colls[0]);
        delete colls[0];
        colls[0] = NULL;
    }
    if (colls[1])
    {
        gifCollision.DynErase(colls[1]);
        delete colls[1];
        colls[1] = NULL;
    }
}

// FUNCTION: GAME 0x481810
bool C_pumper::IsPumping()
{
    switch (state)
    {
    case PUMPER_STATE_WALK:
    case PUMPER_STATE_TURN:
    case PUMPER_STATE_UNKNOWN_3:
    case PUMPER_STATE_TALK_PREPARE:
    case PUMPER_STATE_PUMP:
    case PUMPER_STATE_TALK:
    case PUMPER_STATE_START:
    case PUMPER_STATE_PLAYER_TALK:
    case PUMPER_STATE_PLAYER_REPLY:
    case PUMPER_STATE_AT_PUMP:
        return true;
    }
    return false;
}

// FUNCTION: GAME 0x481830
bool C_pumper::IsInPanic()
{
    return state == PUMPER_STATE_PANIC ? true : false;
}

// FUNCTION: GAME 0x481840
int C_pumper::ScriptCanPump(uint id)
{
    for (uint i = 0; i < act_mission->GetActors().size(); i++)
    {
        C_actor *act = act_mission->GetActors()[i];
        if (act->GetType() == ACTOR_PUMPER && ((C_pumper *)act)->id == id)
            return ((C_pumper *)act)->IsInPanic() ? 0 : 1;
    }
    return -1;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x481900
// $E59

// SYNTHETIC: GAME 0x0051adb0
// $E57

// SYNTHETIC: GAME 0x005d8920
// $E57

// SYNTHETIC: GAME 0x005dd7a0
// $E57

// SYNTHETIC: GAME 0x481920
// $E58
