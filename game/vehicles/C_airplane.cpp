// The airplanes (PS2 C_airplane.cpp; the PC's file is the one at 0x409390-0x40df6c, docs/game-files.md), which
// starts with the constructor, in PS2's order but for GetEnginesPosLocal (PC only, after GetEnginesPos). The file also
// holds the out-of-line copies of S_vector's operator*, operator+, operator*=, operator+=, Cross and S_quat's
// operator*, and I3D_frame::UpdateMatrix (see I3d_frame.h), which the budget of NextNode and AI_fly leaves out of line.

// The engine's math first: the original has the vector operators' copies behind NextNode and AI_fly (under /YX they
// came due there), and GetEnginesPos, compiled after them, knows them. Our usual order leaves them for the file's end.
#define GAME_S_VECTOR_MAGNITUDE_STEPWISE
#include "I3D/I3d_math.h"
#include "vehicles/C_airplane.h"

#include "ai/pathweb.h"
#include "C_chunk.h"
#include "collision/g_colls.h"
#include "g_material.h"
#include "mission/C_effects.h"
#include "mission/game.h"
#include "mission/Mission.h"
#include "tools.h"
#include "ui/g_indicators.h"

#include <stdio.h>
#include <string.h>
#include "vc6_inlining.h"

// FUNCTION: GAME 0x409390
C_airplane::C_airplane()
{
    type = ACTOR_AIRPLANE;
    acceleration = 5.0f;
    max_speed = 25.0f;
    start_speed = 0.0f;
    node = NULL;
    turn_factor = 1.0f;
    prev_node = NULL;
    start_node_id = 666;
    turn_progress = 0.0f;
    propeller_angle = 0.0f;
    for (int i = 0; i < AIRPLANE_SOUNDS; i++)
    {
        sound_ids[i] = 0;
        sounds[i] = NULL;
    }
    max_energy = 400.0f;
    engine_energy_left = max_energy;
    engine_energy_right = max_energy;
    sound_ids[AIRPLANE_SOUND_TAKEOFF] = AIRPLANE_SNDID_TAKEOFF;
    sound_ids[AIRPLANE_SOUND_FLIGHT] = AIRPLANE_SNDID_FLIGHT;
    sound_ids[AIRPLANE_SOUND_IDLE] = AIRPLANE_SNDID_IDLE;
    pitch_min = .8f;
    pitch_max = 1.5f;
    propeller_turn_start = .01f;
    propeller_turn_max = .1f;
    propeller_turn_accel = .015f;
    particle_damaged = AIRPLANE_PARTICLE_DAMAGED;
    particle_destroyed = AIRPLANE_PARTICLE_DESTROYED;
    smoke_particle_left = -1;
    smoke_particle_right = -1;
    propeller_speed = 5.0f;
    taxi_speed = 9.0f;
    sound_old = -1;
    sound_new = -1;
    show_on_vrt = false;
    show_vrt = false;
    sound_old_volume = 0.0f;
    sound_new_volume = 0.0f;
    show_damage = false;
}

// FUNCTION: GAME 0x409520
C_airplane::~C_airplane()
{
}

// The version, then the settings
// FUNCTION: GAME 0x409580
bool C_airplane::SaveData(C_chunk *chunk)
{
    uchar version = 1;
    chunk->Write(&version, sizeof(version));
    chunk->Write(&acceleration, sizeof(acceleration));
    chunk->Write(&max_speed, sizeof(max_speed));
    chunk->Write(&start_speed, sizeof(start_speed));
    chunk->Write(&turn_factor, sizeof(turn_factor));
    chunk->Write(&pitch_min, sizeof(pitch_min));
    chunk->Write(&pitch_max, sizeof(pitch_max));
    chunk->Write(sound_ids, sizeof(sound_ids));
    chunk->Write(&propeller_turn_start, sizeof(propeller_turn_start));
    chunk->Write(&propeller_turn_max, sizeof(propeller_turn_max));
    chunk->Write(&propeller_turn_accel, sizeof(propeller_turn_accel));
    chunk->Write(&max_energy, sizeof(max_energy));
    chunk->Write(&particle_damaged, sizeof(particle_damaged));
    chunk->Write(&particle_destroyed, sizeof(particle_destroyed));
    chunk->Write(&propeller_speed, sizeof(propeller_speed));
    chunk->Write(&taxi_speed, sizeof(taxi_speed));
    return true;
}

// SaveData's, the version read and left alone
// FUNCTION: GAME 0x4097c0
bool C_airplane::LoadData(C_chunk *chunk)
{
    uchar version;
    chunk->Read(&version, sizeof(version));
    chunk->Read(&acceleration, sizeof(acceleration));
    chunk->Read(&max_speed, sizeof(max_speed));
    chunk->Read(&start_speed, sizeof(start_speed));
    chunk->Read(&turn_factor, sizeof(turn_factor));
    chunk->Read(&pitch_min, sizeof(pitch_min));
    chunk->Read(&pitch_max, sizeof(pitch_max));
    chunk->Read(sound_ids, sizeof(sound_ids));
    chunk->Read(&propeller_turn_start, sizeof(propeller_turn_start));
    chunk->Read(&propeller_turn_max, sizeof(propeller_turn_max));
    chunk->Read(&propeller_turn_accel, sizeof(propeller_turn_accel));
    chunk->Read(&max_energy, sizeof(max_energy));
    chunk->Read(&particle_damaged, sizeof(particle_damaged));
    chunk->Read(&particle_destroyed, sizeof(particle_destroyed));
    chunk->Read(&propeller_speed, sizeof(propeller_speed));
    chunk->Read(&taxi_speed, sizeof(taxi_speed));
    return true;
}

// FUNCTION: GAME 0x409a40
void C_airplane::DuplicateFrom(C_actor *act)
{
    C_airplane *src = (C_airplane *)act;
    acceleration = src->acceleration;
    max_speed = src->max_speed;
    start_speed = src->start_speed;
    turn_factor = src->turn_factor;
    pitch_min = src->pitch_min;
    pitch_max = src->pitch_max;
    memcpy(sound_ids, src->sound_ids, sizeof(sound_ids));
    propeller_turn_start = src->propeller_turn_start;
    propeller_turn_max = src->propeller_turn_max;
    propeller_turn_accel = src->propeller_turn_accel;
    max_energy = src->max_energy;
    particle_damaged = src->particle_damaged;
    particle_destroyed = src->particle_destroyed;
    taxi_speed = src->taxi_speed;
}

// FUNCTION: GAME 0x409b00
void C_airplane::GameInit()
{
    VC6_LIMIT_INLINING(1);
    char name[100];
    C_actor::GameInit();
    rot_from = rot = rot_init = frame->GetRot();
    S_quat q;
    q.Make(frame->GetDir(), -0.24f);
    rot_pitch = q;
    rot_to = rot_from;
    show_vrt = true;
    prev_node = NULL;
    propeller_angle = 0.0f;
    show_on_vrt = false;
    propeller_turn = propeller_turn_start;
    speed = start_speed;
    inv_matrix = frame->GetMatrix();
    inv_matrix.Invert();
    coll_engine_left = new tDynamicCollObject;
    coll_engine_left->type = DYNCOLL_SPHERE;
    coll_engine_left->frame = frame;
    coll_engine_left->owner = this;
    ((I3D_bsphere &)coll_engine_left->bsphere).radius = 0.9f;
    coll_engine_left->flags = DYNCOLLF_UPPER;
    coll_engine_right = new tDynamicCollObject;
    coll_engine_right->type = DYNCOLL_SPHERE;
    coll_engine_right->frame = frame;
    coll_engine_right->owner = this;
    ((I3D_bsphere &)coll_engine_right->bsphere).radius = 0.9f;
    coll_engine_right->flags = DYNCOLLF_UPPER;
    S_vector unused;
    GetEnginesPos(((I3D_bsphere &)coll_engine_left->bsphere).pos, ((I3D_bsphere &)coll_engine_right->bsphere).pos, unused);
    gifCollision.DynInsert(coll_engine_left);
    gifCollision.DynInsert(coll_engine_right);
    int i;
    for (i = 0; i < AIRPLANE_PARTS; i++)
    {
        // STRING: GAME 0x632274
        sprintf(name, "Dummy0%i", i + 1);
        part_frames[i] = frame->FindChildFrame(name, ENUMF_ALL);
        if (part_frames[i] && part_frames[i]->GetType() == FRAME_DUMMY)
        {
            part_matrix[i] = part_frames[i]->GetMatrix();
            part_matrix[i](0) /= part_frames[i]->GetWorldScale().x;
            part_matrix[i](1) /= part_frames[i]->GetWorldScale().y;
            part_matrix[i](2) /= part_frames[i]->GetWorldScale().z;
            part_inv[i] = part_matrix[i];
            part_inv[i].Invert();
            I3D_bbox bbox = ((I3D_dummy *)part_frames[i])->bbox;
            float radius = ((bbox.max - bbox.min) * part_frames[i]->GetWorldScale()).Magnitude() * 0.5f;
            bbox.min *= part_frames[i]->GetWorldScale();
            bbox.max *= part_frames[i]->GetWorldScale();
            coll_parts[i] = new tDynamicCollObject;
            coll_parts[i]->type = DYNCOLL_OBB;
            coll_parts[i]->frame = frame;
            coll_parts[i]->owner = this;
            ((I3D_bsphere &)coll_parts[i]->bsphere).radius = radius;
            coll_parts[i]->bbox = bbox;
            ((I3D_bsphere &)coll_parts[i]->bsphere).pos = part_frames[i]->GetWorldPos();
            coll_parts[i]->flags = DYNCOLLF_LOWER;
            coll_parts[i]->matrix = &part_matrix[i];
            coll_parts[i]->inv_matrix = &part_inv[i];
            gifCollision.DynInsert(coll_parts[i]);
        }
        else
            coll_parts[i] = NULL;
    }
    engine_energy_left = max_energy;
    engine_energy_right = max_energy;
    smoke_particle_right = smoke_particle_left = -1;
    smoke_state_right = smoke_state_left = AIRPLANE_SMOKE_NONE;
    vrt.clear();
    on_vrt.clear();
    frame->GetChild(0); // the original calls it and drops the result
    for (i = 0; i < 3; i++)
    {
        // STRING: GAME 0x63226c
        sprintf(name, "vrt%i", i + 1);
        I3D_frame *frm = frame->FindChildFrame(name, ENUMF_ALL);
        if (frm)
        {
            vrt.push_back(frm);
            S_vector axis = frm->GetDir();
            propeller_axis = axis;
        }
        // STRING: GAME 0x632260
        sprintf(name, "on_vrt%i", i + 1);
        frm = frame->FindChildFrame(name, ENUMF_ALL);
        if (frm)
        {
            on_vrt.push_back(frm);
            S_vector axis = frm->GetDir();
            propeller_axis = axis;
        }
    }
    InitVrtule();
    InitSounds();
    state = AIRPLANE_STATE_NONE;
    DebustizeFrame(frame);
    PlaySound(AIRPLANE_SOUND_IDLE);
    ShowDamageIndicator(false);
}

// GameInit's code ends with the `ret` at 0x40a7f6; 0x40a7f7-0x40a7ff are nine 0x90 aligner bytes before the next
// report row 0x40a800 C_airplane::GameDone. No branch of 0x409b00-0x40a7f6 reaches 0x40a7f7 (highest 0x40a7f6),
// and the recompiled body is 0xd0c bytes, so its scored window (min(extent 0xd00, recomp) = 0xd00) carries the
// fill as nine unmatched nops. Boundary annotation only, as accepted for ai_path::StepOne (0x501097) and
// C_railway::Update (0x48a381): no statement, call, type or codegen change.
// GLOBAL: GAME 0x40a7f7
// C_airplane_GameInit_unknown_40a7f7

// FUNCTION: GAME 0x40a800
void C_airplane::GameDone()
{
    C_actor::GameDone();
    ShowDamageIndicator(false);
    if (coll_engine_left)
    {
        gifCollision.DynErase(coll_engine_left);
        delete coll_engine_left;
        coll_engine_left = NULL;
    }
    if (coll_engine_right)
    {
        gifCollision.DynErase(coll_engine_right);
        delete coll_engine_right;
        coll_engine_right = NULL;
    }
    for (int i = 0; i < AIRPLANE_PARTS; i++)
    {
        if (coll_parts[i])
        {
            gifCollision.DynErase(coll_parts[i]);
            delete coll_parts[i];
            coll_parts[i] = NULL;
        }
    }
    ReleaseSounds();
    if (smoke_particle_left != -1)
        act_mission->GetEffects()->DestroyParticle(smoke_particle_left);
    if (smoke_particle_right != -1)
        act_mission->GetEffects()->DestroyParticle(smoke_particle_right);
    act_flags = 0;
}

// The next node of the path: the one the node the plane goes to leads on to (the last of its connections that isn't
// the closed way of a one-way pair), and the turn to it, measured between the nodes' positions with their heights
// zeroed (PS2's copies). No node left ends the plane.
// FUNCTION: GAME 0x40a8e0
void C_airplane::NextNode()
{
    VC6_LIMIT_INLINING(3);
    turn_progress = 0.0f;
    C_web_node *next = NULL;
    int i;
    for (i = node->NumConns(); i--; )
    {
        if (!(node->GetConn(i)->flags & WEBF_ONEWAY))
            next = &act_mission->web_path->nodes[node->GetConn(i)->GetNode()];
    }
    if (!next)
    {
        state = AIRPLANE_STATE_NONE;
        SetActState(ACTSTATE_NONE);
        frame->SetOn(false);
        return;
    }
    prev_node = node;
    node = next;
    C_web_node *after = NULL;
    for (i = node->num_conns; i--; )
    {
        if (!(node->GetConn(i)->flags & WEBF_ONEWAY))
            after = &act_mission->web_path->nodes[node->GetConn(i)->node];
    }
    if (after)
    {
        S_vector node_pos;
        node_pos = node->GetPos();
        S_vector after_pos = S_vector(after->pos.x, after->pos.y, after->pos.z);
        S_vector prev_pos = S_vector(prev_node->pos.x, prev_node->pos.y, prev_node->pos.z);
        node_pos.y = 0.0f;
        prev_pos.y = 0.0f;
        after_pos.y = 0.0f;
        S_vector from_prev = node_pos - prev_pos;
        S_vector to_after = after_pos - node_pos;
        float angle = from_prev.AngleTo(to_after);
        S_vector dir = frame->GetDir();
        frame->SetDir(to_after, 0.0f);
        rot_to = frame->GetRot();
        S_quat turn;
        turn.Make(frame->GetLocalMatrix()(2), angle * turn_factor);
        if (state == AIRPLANE_STATE_FLYING)
            rot_pitch.Make(frame->GetLocalMatrix()(0), -0.24f);
        frame->SetDir(dir, 0.0f);
        if (state != AIRPLANE_STATE_STANDING)
            rot_to = rot_to * rot_pitch * turn;
    }
    rot_from = rot;
}

// The flight: along the segment from the previous node to the node the plane goes to, then the next, in the speed's
// direction, with the collision test of the nose and what it hits that is alive pushed aside
// FUNCTION: GAME 0x40ae30
void C_airplane::AI_fly(uint time)
{
    S_vector target = node->GetPos();
    S_vector pos2;

    if (prev_node)
    {
        const float &blend = turn_progress;
        pos2 = prev_node->GetPos() + (node->GetPos() - prev_node->GetPos()) * blend;
        S_vector seg = node->GetPos() - prev_node->GetPos();
        seg.Normalize();
        pos2 = pos2 + (seg * speed * (float)time * 0.001f);
        float next_blend = (pos2 - prev_node->GetPos()).MagnitudeStepwise() /
            (node->GetPos() - prev_node->GetPos()).MagnitudeStepwise();
        turn_progress = next_blend;

        C_web_node *next = NULL;
        for (int i = node->NumConns(); i--; )
        {
            if (node->GetConn(i)->GetFlags() & WEBF_ONEWAY)
                continue;
            next = &act_mission->web_path->nodes[node->GetConn(i)->GetNode()];
        }
        if (next)
        {
            S_vector next_pos;
            next_pos = next->GetPos();
            S_vector node_pos = node->GetPos();
            dir = node_pos + (next_pos - node_pos) * next_blend - pos;
        }
        else
            dir = target - pos;
    }
    else
        dir = target - pos;
    dir.Normalize();

    S_vector disp = dir * speed * (float)time * 0.001f;

    gifCollision.DynSetNextCollOwnerMult(&coll_engine_left, 6, NULL);
    S_vector from = pos + S_vector(0.0f, 0.3f, 4.4f) * frame->GetRot().RotationMatrix();
#pragma inline_depth(0)
    S_vector hit_pos, hit_normal;
#pragma inline_depth()
    tDynamicCollObject *obj;
    g_collision_header *hit = (g_collision_header *)gifCollision.TestSphereB(from, disp, 2.7f, &hit_pos, &hit_normal,
        0, COLF_ALL);
    gifCollision.DynSetNextCollOwner(NULL, NULL);
    if (hit)
    {
        if (hit->flags & DYNCOLL_DYNAMIC)
            obj = (tDynamicCollObject *)hit; // unset for another hit, read below all the same: the original's slip
        C_actor *owner = obj->owner;
        if (owner->GetType() == ACTOR_HUMAN || owner->GetType() == ACTOR_ENTITY || owner->GetType() == ACTOR_PLAYER)
        {
            I3D_frame *frm = owner->frame;
            frm->UpdateWMatrix();
            S_vector actor_pos = frm->m_Matrix(3);
            S_vector2 p(actor_pos.x, actor_pos.z);
            S_vector2 line(from.x, from.z);
            S_vector2 dir2(disp.x, disp.z);
            float dist = p.DistanceToLine(line, dir2);
            S_vector side;
            if (dist < 0.0f)
                side = S_vector(disp.z, disp.y, -disp.x);
            else
                side = S_vector(-disp.z, disp.y, disp.x);
            side.Normalize();
            side *= 5.0f;
            owner->Collision(this, from, side, hit_normal, 4000.0f, frame);
        }
    }
    pos += disp;
}

// FUNCTION: GAME 0x40ba70
void C_airplane::Vrtule(uint time)
{
    if (speed > propeller_speed)
    {
        if (show_vrt)
        {
            show_vrt = false;
            show_on_vrt = true;
            propeller_angle = 0.0f;
            InitVrtule();
        }
    }
    if (show_vrt)
    {
        for (std::vector<I3D_frame *>::iterator it = vrt.begin(); it != vrt.end(); it++)
        {
            I3D_frame *frm = *it;
            propeller_angle += propeller_turn;
            if (propeller_angle > 2 * PI)
                propeller_angle -= 2 * PI;
            frm->SetDir(propeller_axis, propeller_angle);
            frm->Update();
        }
        if (propeller_turn < propeller_turn_max)
            propeller_turn += time * propeller_turn_accel * .001f;
        if (propeller_turn < propeller_turn_max)
            propeller_turn = propeller_turn_max;
    }
    if (show_on_vrt)
    {
        for (std::vector<I3D_frame *>::iterator it = on_vrt.begin(); it != on_vrt.end(); it++)
        {
            I3D_frame *frm = *it;
            propeller_angle += .02f;
            if (propeller_angle > 2 * PI)
                propeller_angle -= 2 * PI;
            frm->SetDir(propeller_axis, propeller_angle);
            frm->Update();
        }
    }
}

// FUNCTION: GAME 0x40bc10
void C_airplane::AI(uint time)
{
    if (state != AIRPLANE_STATE_NONE)
    {
        S_vector node_pos = node->GetPos();
        if (turn_progress >= 1.0f || (pos - node_pos).Magnitude2() < 0.5f)
        {
            NextNode();
            if (prev_node->GetId() == start_node_id + 1 && state == AIRPLANE_STATE_STANDING)
            {
                state = AIRPLANE_STATE_NONE;
                speed = 0.0f;
            }
        }
        AI_fly(time);
        rot = rot_from.Slerp(rot_to, turn_progress, false);
        switch (state)
        {
        case AIRPLANE_STATE_FLYING:
            if (speed < max_speed)
                speed += (float)time * acceleration * 0.001f;
            if (sounds[1] && sounds[1]->IsOn())
                sounds[1]->SetFrequency(pitch_min + speed / max_speed * (pitch_max - pitch_min));
            if (speed >= max_speed)
                PlaySound(AIRPLANE_SOUND_FLIGHT);
            break;
        case AIRPLANE_STATE_STANDING:
            if (node->GetId() == start_node_id + 1)
            {
                float seg = (node->GetPos() - prev_node->GetPos()).Magnitude2();
                speed = (node->GetPos() - pos).Magnitude2() / seg * taxi_speed;
            }
            else if (speed < taxi_speed)
                speed += (float)time * acceleration * 0.001f;
            PlaySound(AIRPLANE_SOUND_IDLE);
            break;
        }
    }
    Vrtule(time);
    TickSounds(time);
    ShowDamageIndicator(show_damage);
}

// Places the frame, the collision objects of the body and the parts, and kills what comes close to the engines
// FUNCTION: GAME 0x40bec0
void C_airplane::Update(uint time)
{
    if (act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY))
        return;
    frame->SetPos(pos);
    frame->SetRot(rot);
    frame->Update();
    if (state != AIRPLANE_STATE_NONE)
    {
        inv_matrix = frame->GetMatrix();
        inv_matrix.Invert();
        if (coll_engine_left && coll_engine_right)
        {
            S_vector nose;
            GetEnginesPos(((I3D_bsphere &)coll_engine_left->bsphere).pos, ((I3D_bsphere &)coll_engine_right->bsphere).pos,
                nose);
        }
        gifCollision.DynUpdate(coll_engine_left);
        gifCollision.DynUpdate(coll_engine_right);
        for (int i = 0; i < AIRPLANE_PARTS; i++)
        {
            if (coll_parts[i])
            {
                ((I3D_bsphere &)coll_parts[i]->bsphere).pos = part_frames[i]->GetWorldPos();
                part_matrix[i] = part_frames[i]->GetMatrix();
                part_matrix[i](0) /= part_frames[i]->GetWorldScale().x;
                part_matrix[i](1) /= part_frames[i]->GetWorldScale().y;
                part_matrix[i](2) /= part_frames[i]->GetWorldScale().z;
                part_inv[i] = part_matrix[i];
                part_inv[i].Invert();
                gifCollision.DynUpdate(coll_parts[i]);
            }
        }
    }
    for (uint i = 0; i < act_mission->GetGame()->GetActiveActors().size(); i++)
    {
        C_actor *a = act_mission->GetGame()->GetActiveActors()[i];
        if (a->GetType() == ACTOR_HUMAN || a->GetType() == ACTOR_ENTITY || a->GetType() == ACTOR_PLAYER)
        {
            S_vector l_engine, r_engine, nose; // the names are guesses, which give the original's stack slots
            GetEnginesPos(l_engine, r_engine, nose);
            // The position is taken again for each distance: one local gives other code
            S_vector p1 = a->GetPos();
            float d_left = (l_engine - S_vector(p1.x, p1.y + 1.5f, p1.z)).Magnitude();
            S_vector p2 = a->GetPos();
            float d_right = (r_engine - S_vector(p2.x, p2.y + 1.5f, p2.z)).Magnitude();
            S_vector p3 = a->GetPos();
            float d_front = (nose - S_vector(p3.x, p3.y + 1.5f, p3.z)).Magnitude();
            if (d_left < 1.6f || d_right < 1.6f || d_front < 1.6f)
                a->Hit(HIT_AIRPLANE, pos, a->GetPos() - pos, pos, 100.0f, this, 0, frame);
        }
    }
}

// Puts the plane at the node of the id and faces it to the node it goes to next (the one of the connection of the
// lowest index that isn't one-way): a node without any makes the original read through a null pointer, kept
// FUNCTION: GAME 0x40c610
void C_airplane::Start(uint node_id, float new_speed)
{
    C_web_node *next = NULL;
    SetActState(ACTSTATE_ACTIVE);
    start_node_id = node_id;
    int index = act_mission->GetWebPath()->FindNodeID(start_node_id);
    if (index == -1)
        return;
    speed = new_speed;
    node = &act_mission->web_path->nodes[index];
    prev_node = NULL;
    frame->SetOn(true);
    if (speed > 0.0f)
    {
        pos = node->GetPos();
        for (int i = node->NumConns(); i--; )
        {
            if (!(node->GetConn(i)->GetFlags() & WEBF_ONEWAY))
                next = &act_mission->web_path->nodes[node->GetConn(i)->node];
        }
        if (!next)
        {
            S_vector dir = next->GetPos() - pos;
            rot.SetDir(dir, 0.0f);
            rot_from = rot;
        }
        show_on_vrt = true;
        show_vrt = false;
        PlaySound(AIRPLANE_SOUND_TAKEOFF);
        state = AIRPLANE_STATE_FLYING;
    }
    else
    {
        show_on_vrt = false;
        show_vrt = true;
        PlaySound(AIRPLANE_SOUND_IDLE);
        state = AIRPLANE_STATE_STANDING;
    }
}

// FUNCTION: GAME 0x40c7f0
void C_airplane::Start2()
{
    if (state != AIRPLANE_STATE_FLYING)
    {
        state = AIRPLANE_STATE_FLYING;
        PlaySound(AIRPLANE_SOUND_TAKEOFF);
    }
}

// FUNCTION: GAME 0x40c810
void C_airplane::InitVrtule()
{
    for (int i = vrt.size(); i--; )
        vrt[i]->SetOn(show_vrt);
    for (int j = on_vrt.size(); j--; )
        on_vrt[j]->SetOn(show_on_vrt);
}

// FUNCTION: GAME 0x40c880
bool C_airplane::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    SetActState(ACTSTATE_ACTIVE);
    S_vector pos1, pos2, pos3;
    GetEnginesPos(pos1, pos2, pos3);
    float dist1 = (v2 - pos1).Magnitude();
    float dist2 = (v2 - pos2).Magnitude();
    if (dist1 < dist2)
    {
        engine_energy_left -= f;
        if (engine_energy_left < 0.0f)
            engine_energy_left = 0.0f;
        if (act_mission->GetOptions().game_effects > OPTION_LOW)
        {
            S_FLASH_INIT fi;
            memset(&fi, 0, sizeof(fi));
            fi.pos = &pos1;
            fi.count = rnd(20) + 20;
            fi.dir_spread = 2.0f;
            fi.dir = &v1;
            fi.speed_max = 18.0f;
            fi.speed_min = 8.0f;
            fi.time_max = 0.5f;
            fi.time_min = 0.25f;
            act_mission->GetGame()->GetDebris().GenerateFlash(&fi);
        }
    }
    else
    {
        engine_energy_right -= f;
        if (engine_energy_right < 0.0f)
            engine_energy_right = 0.0f;
        if (act_mission->GetOptions().game_effects > OPTION_LOW)
        {
            S_FLASH_INIT fi;
            memset(&fi, 0, sizeof(fi));
            fi.pos = &pos2;
            fi.count = rnd(20) + 20;
            fi.dir_spread = 2.0f;
            fi.dir = &v1;
            fi.speed_max = 18.0f;
            fi.speed_min = 8.0f;
            fi.time_max = 0.5f;
            fi.time_min = 0.25f;
            act_mission->GetGame()->GetDebris().GenerateFlash(&fi);
        }
    }
    UpdateParticles();
    return true;
}

// FUNCTION: GAME 0x40cb00
void C_airplane::UpdateParticles()
{
    S_vector pos1, pos2, pos3;
    GetEnginesPosLocal(pos1, pos2, pos3);
    if (engine_energy_left == 0.0f)
    {
        if (smoke_state_left != AIRPLANE_SMOKE_DESTROYED)
        {
            if (smoke_particle_left != -1)
                act_mission->GetEffects()->DestroyParticle(smoke_particle_left);
            I3D_frame *frm = frame;
            S_vector dir(0.0f, 0.0f, 1.0f);
            C_effects *fx = act_mission->GetEffects();
            smoke_particle_left = fx->CreateParticle(particle_destroyed, pos1, dir, 0, frm);
            smoke_state_left = AIRPLANE_SMOKE_DESTROYED;
        }
    }
    else if (max_energy * 0.5f > engine_energy_left)
    {
        if (smoke_state_left != AIRPLANE_SMOKE_DAMAGED)
        {
            if (smoke_particle_left != -1)
                act_mission->GetEffects()->DestroyParticle(smoke_particle_left);
            I3D_frame *frm = frame;
            S_vector dir(0.0f, 0.0f, 1.0f);
            C_effects *fx = act_mission->GetEffects();
            smoke_particle_left = fx->CreateParticle(particle_damaged, pos1, dir, 0, frm);
            smoke_state_left = AIRPLANE_SMOKE_DAMAGED;
        }
    }
    if (engine_energy_right == 0.0f)
    {
        if (smoke_state_right != AIRPLANE_SMOKE_DESTROYED)
        {
            if (smoke_particle_right != -1)
                act_mission->GetEffects()->DestroyParticle(smoke_particle_right);
            I3D_frame *frm = frame;
            S_vector dir(0.0f, 0.0f, 1.0f);
            C_effects *fx = act_mission->GetEffects();
            smoke_particle_right = fx->CreateParticle(particle_destroyed, pos2, dir, 0, frm);
            smoke_state_right = AIRPLANE_SMOKE_DESTROYED;
        }
    }
    else if (max_energy * 0.5f > engine_energy_right)
    {
        if (smoke_state_right != AIRPLANE_SMOKE_DAMAGED)
        {
            if (smoke_particle_right != -1)
                act_mission->GetEffects()->DestroyParticle(smoke_particle_right);
            I3D_frame *frm = frame;
            S_vector dir(0.0f, 0.0f, 1.0f);
            C_effects *fx = act_mission->GetEffects();
            smoke_particle_right = fx->CreateParticle(particle_damaged, pos2, dir, 0, frm);
            smoke_state_right = AIRPLANE_SMOKE_DAMAGED;
        }
    }
}

// FUNCTION: GAME 0x40cd40
void C_airplane::GetEnginesPos(S_vector &engine_left, S_vector &engine_right, S_vector &nose)
{
    S_vector side(1.0f, 0.0f, 0.0f);
    S_vector up(0.0f, 1.0f, 0.0f);
    S_vector dir(0.0f, 0.0f, 1.0f);
    S_matrix m = frame->GetRot().RotationMatrix();
    side = side * m;
    side.Normalize();
    up = up * m;
    up.Normalize();
    dir = dir * m;
    dir.Normalize();
    engine_left = (pos - side * 2.9f) + dir * 4.0f;
    engine_right = (pos + side * 2.9f) + dir * 4.0f;
    nose = (pos + up * 0.7f) + dir * 7.5f;
}

// The third local point is centered between the engines. Only GetEnginesPos
// uses the higher, farther forward nose position in world space.
// FUNCTION: GAME 0x40d3a0
void C_airplane::GetEnginesPosLocal(S_vector &engine_left, S_vector &engine_right, S_vector &nose)
{
    S_vector side(1.0f, 0.0f, 0.0f);
    S_vector up(0.0f, 1.0f, 0.0f);
    S_vector dir(0.0f, 0.0f, 1.0f);
    engine_left = ((-side) * 2.9f + up * 0.0f) + dir * 4.0f;
    engine_right = (side * 2.9f + up * 0.0f) + dir * 4.0f;
    nose = (side * 0.0f + up * 0.0f) + dir * 4.0f;
}

// FUNCTION: GAME 0x40d5c0
void C_airplane::InitSounds()
{
    sound_old = -1;
    sound_new = -1;
    sound_old_volume = 0.0f;
    sound_new_volume = 0.0f;
    for (int i = 0; i < AIRPLANE_SOUNDS; i++)
    {
        sounds[i] = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
        if (sounds[i])
        {
            if (!sound_table.ConstructSound(sounds[i], sound_ids[i]))
            {
                sounds[i]->Release();
                sounds[i] = NULL;
            }
            else
            {
                sounds[i]->SetOn(false);
                sounds[i]->SetLoop(true);
                sounds[i]->LinkTo(frame, 0);
                act_mission->GetScene()->GetPrimarySector()->AddSound(sounds[i]);
            }
        }
    }
}

// FUNCTION: GAME 0x40d680
void C_airplane::ReleaseSounds()
{
    for (int i = 0; i < AIRPLANE_SOUNDS; i++)
    {
        if (sounds[i])
        {
            act_mission->GetScene()->GetPrimarySector()->DeleteSound(sounds[i]);
            sounds[i]->Release();
            sounds[i] = NULL;
        }
    }
}

// FUNCTION: GAME 0x40d6c0
bool C_airplane::IsDestroyed()
{
    // The result goes through a local: returned directly it compiles to other code
    bool destroyed = engine_energy_right < 0.01 && engine_energy_left < 0.01;
    return destroyed;
}

// FUNCTION: GAME 0x40d6f0
int C_airplane::SaveGameGetSize()
{
    return C_actor::SaveGameGetSize() + sizeof(S_airplane_savegame);
}

// The actor's, then the airplane's state (the buffer isn't stepped over, as in the other actors')
// FUNCTION: GAME 0x40d700
bool C_airplane::SaveGameSave(void **buf)
{
    if (!C_actor::SaveGameSave(buf))
        return false;
    S_airplane_savegame *s = (S_airplane_savegame *)*buf;
    s->version = AIRPLANE_SAVEGAME_VERSION;
    s->state = state;
    s->pos = pos;
    s->speed = speed;
    s->turn_progress = turn_progress;
    s->rot = rot;
    s->rot_init = rot_init;
    s->node = node - act_mission->GetWebPath()->GetNodes();
    s->prev_node = prev_node - act_mission->GetWebPath()->GetNodes();
    s->propeller_angle = propeller_angle;
    s->propeller_turn = propeller_turn;
    s->show_on_vrt = show_on_vrt;
    s->show_vrt = show_vrt;
    s->engine_energy_left = engine_energy_left;
    s->engine_energy_right = engine_energy_right;
    s->sound_new = sound_new;
    return true;
}

// The actor's, then the airplane's state; the sound is played again from the saved one
// FUNCTION: GAME 0x40d830
bool C_airplane::SaveGameLoad(void **buf)
{
    if (!C_actor::SaveGameLoad(buf))
        return false;
    S_airplane_savegame *s = (S_airplane_savegame *)*buf;
    if (s->version != AIRPLANE_SAVEGAME_VERSION)
        return false;
    state = s->state;
    pos = s->pos;
    speed = s->speed;
    turn_progress = s->turn_progress;
    rot = s->rot;
    rot_init = s->rot_init;
    if (s->node < act_mission->GetWebPath()->NumNodes())
        node = &act_mission->GetWebPath()->nodes[s->node];
    else
        node = NULL;
    if (s->prev_node < act_mission->GetWebPath()->NumNodes())
        prev_node = &act_mission->GetWebPath()->nodes[s->prev_node];
    else
        prev_node = NULL;
    propeller_angle = s->propeller_angle;
    propeller_turn = s->propeller_turn;
    show_on_vrt = s->show_on_vrt;
    show_vrt = s->show_vrt;
    engine_energy_left = s->engine_energy_left;
    engine_energy_right = s->engine_energy_right;
    PlaySound((E_AIRPLANE_SOUND)s->sound_new);
    InitVrtule();
    Update(0);
    UpdateParticles();
    return true;
}

// FUNCTION: GAME 0x40d980
void C_airplane::PlaySound(E_AIRPLANE_SOUND sound)
{
    if (sound < AIRPLANE_SOUNDS && sound != sound_new)
    {
        sound_old = sound_new;
        sound_old_volume = sound_new_volume;
        sound_new = sound;
        sound_new_volume = 0.0f;
        if (sounds[sound])
        {
            sounds[sound]->SetVolume(0.0f);
            sounds[sound_new]->SetOn(true, true);
        }
    }
}

// FUNCTION: GAME 0x40d9f0
void C_airplane::TickSounds(uint time)
{
    if (sound_old != -1)
    {
        sound_old_volume -= time / 6000.0f;
        if (sound_old_volume <= 0.0f)
        {
            if (sounds[sound_old])
                sounds[sound_old]->SetOn(false);
            sound_old = -1;
            sound_old_volume = 0.0f;
        }
        else if (sounds[sound_old])
            sounds[sound_old]->SetVolume(sound_old_volume);
    }
    if (sound_new != -1 && sound_new_volume != 1.0f)
    {
        sound_new_volume += time / 6000.0f;
        if (sound_new_volume > 1.0f)
            sound_new_volume = 1.0f;
        if (sounds[sound_new])
            sounds[sound_new]->SetVolume(sound_new_volume);
    }
    S_vector velocity = frame->GetDir() * speed;
    if (sound_old != -1 && sounds[sound_old])
        sounds[sound_old]->SetVelocity(velocity);
    if (sound_new != -1 && sounds[sound_new])
        sounds[sound_new]->SetVelocity(velocity);
}

// FUNCTION: GAME 0x40dce0
void C_airplane::ChangeState()
{
    if (act_state == ACTSTATE_NONE)
    {
        ShowDamageIndicator(false);
        if (coll_engine_left)
        {
            gifCollision.DynErase(coll_engine_left);
            delete coll_engine_left;
            coll_engine_left = NULL;
        }
        if (coll_engine_right)
        {
            gifCollision.DynErase(coll_engine_right);
            delete coll_engine_right;
            coll_engine_right = NULL;
        }
        for (int i = 0; i < AIRPLANE_PARTS; i++)
        {
            if (coll_parts[i])
            {
                gifCollision.DynErase(coll_parts[i]);
                delete coll_parts[i];
                coll_parts[i] = NULL;
            }
        }
        ReleaseSounds();
        if (smoke_particle_left != -1)
            act_mission->GetEffects()->DestroyParticle(smoke_particle_left);
        if (smoke_particle_right != -1)
            act_mission->GetEffects()->DestroyParticle(smoke_particle_right);
    }
}

// FUNCTION: GAME 0x40ddd0
void C_airplane::ShowDamageIndicator(bool show)
{
    show_damage = show;
    if (show)
    {
        mafiaIndicators.RefullingIndicatorSetValue((engine_energy_left + engine_energy_right) / (2 * max_energy));
        mafiaIndicators.show_flags |= INDF_REFULLING;
    }
    else
        mafiaIndicators.show_flags &= ~INDF_REFULLING;
}

// FUNCTION: GAME 0x40df30
int C_airplane::GetMaterialID(I3D_frame *frm)
{
    return MAT_METAL_STRUCTURE;
}

// The linker folded it with C_pumper's, the same code
// FUNCTION: GAME 0x47c760 FOLDED
bool C_airplane::Init(I3D_frame *frm)
{
    if (!frm)
        return false;
    return C_actor::Init(frm) ? true : false;
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_airplane::NetDirect(uint time)
{
}

// The same (0x4aabe0, C_actor's Death's slot)
void C_airplane::Death()
{
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x40df40
// $E25

// SYNTHETIC: GAME 0x40df60
// $E24
