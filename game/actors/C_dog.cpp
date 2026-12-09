// The dogs (PS2 C_dog.cpp), file 14 of docs/game-files.md: 0x433fe0-0x43923c, the functions in the original's order,
// which is PS2's but for ChangeSceneInit and ChangeSceneDone (not on the PC). The range starts with five functions of
// C_detector.cpp's (its in-class copies after its end marker); the file's own end is two inline copies the precompiled
// header defers (C_web_node::GetPos, 0x438ee0, which its callers in other files share, and the insert(P, n, x) of the
// blocked ways' vector, 0x438f00, folded with other 16-byte elements') and the initializers of the file's end
// (0x439210, 0x439230). ai_path's destructor copy the dog's delete calls is the next file's first function (0x439240).

#include "actors/C_dog.h"

#include "actors/C_animations.h"
#include "actors/C_door.h"
#include "actors/C_drop_in_weapon.h"
#include "actors/C_human.h"
#include "ai/jp_ai_entity.h"
#include "ai/pathweb.h"
#include "C_chunk.h"
#include "collision/g_colls.h"
#include "g_material.h"
#include "I3D_cache.h"
#include "mission/game.h"
#include "mission/Mission.h"

#include <string.h>

// The notes of the dog's animations that dog_notify_callback takes (the names are ours, by value): the steps, which
// BloodStep follows, and the bark
#define DOG_NOTE_STEP_1 1
#define DOG_NOTE_STEP_2 2
#define DOG_NOTE_STEP_4 4
#define DOG_NOTE_STEP_5 5
#define DOG_NOTE_BARK 90

// FUNCTION: GAME 0x434030
C_dog::C_dog()
{
    type = ACTOR_DOG;
    walk_speed = 1.0f;
    run_speed = 5.5f;
    acceleration = 4.0f;
    speed = 0.0f;
    node = NULL;
    attack_range = 20.0f;
    unknown_88 = true;
    anim = next_anim = 0;
    anim_once = false;
    anim_use_track = false;
    ext_anim = NULL;
    anim_timer.Reset(0);
    max_energy = 100.0f;
    unknown_d8 = 0;
    state = DOG_STATE_12;
    for (int i = 0; i < DOG_NUM_SOUNDS; i++)
    {
        sound_ids[i] = 0;
        sounds[i] = NULL;
    }
    sound_ids[0] = 0x7f;
    sound_ids[1] = 0x7f;
    sound_ids[2] = 0x7e;
    sound_ids[3] = 0x81;
    sound_ids[4] = 0x80;
    goal.x = 0.0f;
    goal.y = 0.0f;
    goal.z = 0.0f;
    damage = 40.0f;
    enemy_timer.Reset(1000);
    path = NULL;
    enemy = NULL;
    blood_timer.Reset(2000);
    blood_drops = 10;
    colls[0] = NULL;
    colls[1] = NULL;
    unknown_89 = false;
    track_steps_max = 10;
    track_steps = 10;
    timer_2ec.Reset(0);
}

// FUNCTION: GAME 0x434250
C_dog::~C_dog()
{
}

// FUNCTION: GAME 0x4342d0
bool C_dog::SaveData(C_chunk *chunk)
{
    uchar version = DOG_DATA_VERSION;
    chunk->Write(&version, sizeof(version));
    chunk->Write(&walk_speed, sizeof(walk_speed));
    chunk->Write(&run_speed, sizeof(run_speed));
    chunk->Write(&acceleration, sizeof(acceleration));
    chunk->Write(&max_energy, sizeof(max_energy));
    chunk->Write(sound_ids, sizeof(sound_ids));
    chunk->Write(&damage, sizeof(damage));
    chunk->Write(&attack_range, sizeof(attack_range));
    chunk->Write(&unknown_88, sizeof(unknown_88));
    return true;
}

// FUNCTION: GAME 0x434410
bool C_dog::LoadData(C_chunk *chunk)
{
    uchar version;
    chunk->Read(&version, sizeof(version));
    chunk->Read(&walk_speed, sizeof(walk_speed));
    chunk->Read(&run_speed, sizeof(run_speed));
    chunk->Read(&acceleration, sizeof(acceleration));
    chunk->Read(&max_energy, sizeof(max_energy));
    chunk->Read(sound_ids, sizeof(sound_ids));
    chunk->Read(&damage, sizeof(damage));
    chunk->Read(&attack_range, sizeof(attack_range));
    chunk->Read(&unknown_88, sizeof(unknown_88));
    return true;
}

// FUNCTION: GAME 0x434630
void C_dog::DuplicateFrom(C_actor *act)
{
    C_dog *dog = (C_dog *)act;
    walk_speed = dog->walk_speed;
    run_speed = dog->run_speed;
    acceleration = dog->acceleration;
    max_energy = dog->max_energy;
    memcpy(sound_ids, dog->sound_ids, sizeof(sound_ids));
    damage = dog->damage;
    attack_range = dog->attack_range;
    unknown_88 = dog->unknown_88;
}

// FUNCTION: GAME 0x434690
void C_dog::GameInit()
{
    C_actor::GameInit();
    state = DOG_STATE_12;
    anim_machine.Init(this);
    unknown_e6 = true;
    C_web_path *web = act_mission->web_path;
    int n = web->GetNearNode(pos, -1.0f, 0xffff);
    node = &act_mission->web_path->nodes[n];
    goal = node->GetPos();
    next_anim = DOGANIM_STAND;
    anim = DOGANIM_BREATH;
    anim_once = false;
    anim_use_track = false;
    unknown_e7 = false;
    last_node = NULL;
    energy = max_energy;
    inv_matrix = frame->GetMatrix();
    inv_matrix.Invert();
    // No projector falls on the model's visuals
    for (int i = frame->NumChildren(); i--;)
    {
        if (frame->GetChild(i)->GetType() == FRAME_VISUAL)
        {
            I3D_visual *vis = (I3D_visual *)frame->GetChild(i);
            vis->vis_flags &= ~VISF_PROJECTOR;
        }
    }
    I3D_bvolume bv;
    frame->GetHRBoundVolume(bv);
    colls[0] = new tDynamicCollObject;
    colls[0]->type = DYNCOLL_UNKNOWN_42;
    colls[0]->frame = frame;
    colls[0]->owner = this;
    ((I3D_bsphere &)colls[0]->bsphere).radius = bv.bsphere.radius;
    colls[0]->flags = DYNCOLLF_UNKNOWN_100000 | DYNCOLLF_UPPER;
    colls[0]->matrix = (S_matrix *)&frame->GetMatrix();
    colls[0]->inv_matrix = &inv_matrix;
    colls[1] = new tDynamicCollObject;
    colls[1]->type = DYNCOLL_UNKNOWN_40;
    colls[1]->frame = frame;
    colls[1]->owner = this;
    ((I3D_bsphere &)colls[1]->bsphere).radius = bv.bsphere.radius;
    colls[1]->flags = DYNCOLLF_UNKNOWN_100000 | DYNCOLLF_LOWER;
    colls[1]->bbox = bv.bbox;
    inv_matrix = frame->GetMatrix();
    inv_matrix.Invert();
    colls[1]->matrix = (S_matrix *)&frame->GetMatrix();
    colls[1]->inv_matrix = &inv_matrix;
    ((I3D_bsphere &)colls[0]->bsphere).pos = pos;
    ((I3D_bsphere &)colls[1]->bsphere).pos = pos;
    gifCollision.DynInsert(colls[0]);
    gifCollision.DynInsert(colls[1]);
    SetAnim(0.0f);
    ground(0xe6);
    frame->SetPos(pos);
    move_dir = dir;
    frame->SetDir(move_dir, 0.0f);
    frame->Update();
    // STRING: GAME 0x63244c
    I3D_frame *notify = frame->FindChildFrame("notify", ENUMF_ALL);
    if (notify)
        notify->SetCallback((I3D_CALLBACK *)dog_notify_callback, LS3D_CALLBACK_NOTE);
    enemy = NULL;
    InitSounds();
    blocked_cons.clear();
    if (node)
        UpdatePath(node->GetPos());
    blood_timer.Reset(2000);
    DebustizeFrame(frame);
    {
        S_vector lightness_pos(0.0f, .5f, .5f);
        C_game *game = act_mission->game;
        // STRING: GAME 0x632444
        game->LightnessAdd(this, frame->FindChildFrame("base", ENUMF_ALL), 0, lightness_pos);
    }
    blood_drops = 0;
    unknown_89 = false;
    track_steps_max = 10;
    track_steps = 10;
    unknown_30f = unknown_88;
    timer_2ec.Reset(0);
}

// FUNCTION: GAME 0x434b50
void C_dog::LoadTCK()
{
    // STRING: GAME 0x63246c
    C_animations_machine_de_luxe::LoadTrack("DturnL.tck");
    // STRING: GAME 0x632460
    C_animations_machine_de_luxe::LoadTrack("DturnR.tck");
    // STRING: GAME 0x632454
    C_animations_machine_de_luxe::LoadTrack("Ddeath.tck");
}

// FUNCTION: GAME 0x434b70
void C_dog::GameDone()
{
    if (colls[0])
        gifCollision.DynErase(colls[0]);
    if (colls[1])
        gifCollision.DynErase(colls[1]);
    delete colls[0];
    delete colls[1];
    colls[0] = NULL;
    colls[1] = NULL;
    ReleaseSounds();
    I3D_frame *notify = frame->FindChildFrame("notify", ENUMF_ALL);
    if (notify)
        notify->SetCallback(NULL, LS3D_CALLBACK_NOTE);
    blocked_cons.clear();
    // STRING: GAME 0x632478
    I3D_frame *f = frame->FindChildFrame("f", ENUMF_ALL);
    if (f)
    {
        f->SetScale(S_vector(1.0f, 1.0f, 1.0f));
        f->Update();
    }
    C_actor::GameDone();
}

// The dog's head off: its model is made again in front of the dog's "f" frame, which is scaled to nothing, and thrown
// as a dropped weapon along the hit's direction
// FUNCTION: GAME 0x434cd0
void C_dog::LoseHead(const S_vector &hit_dir)
{
    I3D_model *head = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    // STRING: GAME 0x63247c
    if (model_cache.Open(head, "hlavapsa.I3D", 0, NULL, NULL, NULL) != I3D_OK)
        return;
    I3D_frame *f = frame->FindChildFrame("f", ENUMF_ALL);
    if (f)
    {
        f->SetScale(S_vector(.01f, .01f, .01f));
        f->Update();
    }
    head->SetPos(f->GetMatrix()(3));
    head->SetDir(f->GetDir(), 0.0f);
    head->LinkTo(NULL, 0);
    head->Update();
    act_mission->scene->SetFrameSector(head);
    C_drop_in_weapon *weapon = new C_drop_in_weapon;
    if (weapon->Init(head))
    {
        S_THING_BOX thing_box;
        thing_box.weight = 5.0f;
        thing_box.friction = .45f;
        thing_box.velocity = hit_dir * 5.0f;
        weapon->InitBox(&thing_box);
        weapon->item.id = GAMEITEM_DOG_HEAD;
        weapon->item.ammo_loaded = 0;
        weapon->item.ammo_spare = 0;
        weapon->item.using_object = NULL;
        act_mission->game->AddTemporaryActor(weapon);
    }
    else
    {
        weapon->Release();
        head->Release();
    }
}

// Open: the stack slots of the blood's vectors (the original's direction shares the normalized vector's)
// FUNCTION: GAME 0x4352a0
bool C_dog::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act, uint u,
    I3D_frame *frm)
{
    if (anim_machine.ext_on)
        anim_machine.DelExtendedAnim(4.0f);
    energy -= f;
    unknown_30f = true;
    if (act && act->type == ACTOR_ENTITY)
        ((C_entity *)act)->cbHitInfo(type, f, this);
    if (act_mission->game->player == act)
        enemy = act;
    if (energy > 0.0f)
        ChooseAction(DOG_STATE_14, 0);
    else
        ChooseAction(DOG_STATE_15, 0);
    if (type == HIT_SHOT)
    {
        if (act_mission->options.game_effects > 0)
        {
            float rx = rnd();
            float ry = rnd();
            float rz = rnd();
            S_vector r = S_vector(rx, ry, rz) * 0.3f;
            S_vector n = v1 + r;
            n.Normalize();
            S_vector blood_pos = v2 + n * 0.3f;
            S_vector blood_dir = n * 3.0f;
            blood_drops++;
            if (blood_drops < 10)
                act_mission->game->blood_manager.AddBlood(blood_pos, blood_dir, 0.7f, 0, false);
        }
    }
    else if (type == HIT_EXPLOSION)
        LoseHead(v1);
    if (act_mission->options.game_effects > 0 && energy <= 0.0f && act_mission->options.game_effects > 1)
    {
        S_vector blood_pos = frame->GetWorldPos() + S_vector(0.0f, 0.5f, 0.0f);
        S_vector blood_dir(0.0f, -1.0f, 0.01f);
        blood_drops++;
        if (blood_drops < 10)
            act_mission->game->blood_manager.AddBlood(blood_pos, blood_dir, 1.5f, 0, false);
    }
    SetAnim(0.0f);
    if (sounds[3] && !sounds[3]->IsPlaying(false))
    {
        InitSound(3);
        if (sounds[3])
            sounds[3]->SetOn(true, true);
    }
    return true;
}

// FUNCTION: GAME 0x435660
void C_dog::Death()
{
    if (colls[0])
        gifCollision.DynErase(colls[0]);
    if (colls[1])
        gifCollision.DynErase(colls[1]);
    delete colls[0];
    delete colls[1];
    colls[0] = NULL;
    colls[1] = NULL;
    // STRING: GAME 0x63248c
    act_mission->GetGame()->LightnessDel(frame->FindChildFrame("body", ENUMF_ALL));
}

// FUNCTION: GAME 0x4356e0
void C_dog::AI(uint time)
{
    switch (state)
    {
    case DOG_STATE_6:
    {
        S_vector to_goal = enemy->GetPos() - goal;
        if (to_goal.Magnitude() > 0.3f)
        {
            if (!UpdatePath(enemy->GetPos()))
            {
                enemy = NULL;
                enemy_timer.Reset(4000);
                ChooseAction(DOG_STATE_5, 0);
                break;
            }
        }
        S_vector to_enemy = pos - enemy->GetPos();
        if (to_enemy.Magnitude() < 1.3f)
        {
            S_vector from = pos + move_dir * 0.5f + S_vector(0.0f, 0.55f, 0.0f);
            gifCollision.DynSetNextCollOwnerMult(colls, 2, NULL);
            int blocked = gifCollision.TestLineH(from, move_dir * 0.7f, NULL, NULL, COLF_ALL, 0);
            gifCollision.DynSetNextCollOwner(NULL, NULL);
            if (!blocked)
                state = DOG_STATE_8;
            else
                ReturnFromAttackAI();
        }
        else
        {
            switch (SolvePath(time))
            {
            case 2:
                enemy = NULL;
                enemy_timer.Reset(4000);
                ReturnFromAttackAI();
                break;
            case 1:
                if (!UpdatePath(enemy->GetPos()))
                {
                    enemy = NULL;
                    enemy_timer.Reset(4000);
                    ReturnFromAttackAI();
                }
                break;
            }
        }
        break;
    }
    case DOG_STATE_8:
        if (AI_turn(time, goal))
        {
            state = DOG_STATE_7;
            next_anim = DOGANIM_ATTACK;
            anim_once = true;
            anim_use_track = false;
            if (rnd(3))
                enemy->Hit(HIT_DOG_BITE, move_dir, S_vector(0.0f, 0.0f, 0.0f), S_vector(0.0f, 0.0f, 0.0f), damage,
                    this, 0, NULL);
            I3D_sound *sound = GetSound(4);
            if (sound && !sound->IsPlaying(false))
            {
                InitSound(4);
                sound = GetSound(4);
                if (sound)
                    sound->SetOn(true, true);
            }
        }
        break;
    case DOG_STATE_7:
    {
        uint anim_time, anim_length;
        anim_machine.GetActiveAnimTime(anim_time, anim_length);
        if (anim_time + 250 > anim_length)
        {
            I3D_sound *sound = GetSound(4);
            if (sound && !sound->IsPlaying(false))
                sound->SetOn(false, true);
            if (enemy->dead)
                ChooseAction(DOG_STATE_3, 0);
            else
                ChooseAction(DOG_STATE_6, 0);
        }
        break;
    }
    case DOG_STATE_9:
        if (timer_22c.Tick(time))
            ChooseAction(DOG_STATE_6, 0);
        break;
    case DOG_STATE_10:
        switch (SolvePath(time))
        {
        case 1:
            TestEnemy();
            break;
        case 2:
            ChooseAction(DOG_STATE_5, 0);
            break;
        }
        break;
    case DOG_STATE_0:
    case DOG_STATE_1:
        switch (SolvePath(time))
        {
        case 1:
            ChooseAction(DOG_STATE_4, 4);
            break;
        case 2:
            ChooseAction(DOG_STATE_5, 0);
            break;
        }
        break;
    case DOG_STATE_2:
    {
        uint anim_time, anim_length;
        anim_machine.GetActiveAnimTime(anim_time, anim_length);
        if (anim_time + 250 > anim_length)
            ChooseAction(DOG_STATE_4, 2);
        break;
    }
    case DOG_STATE_12:
        ChooseAction(DOG_STATE_4, 2);
        break;
    case DOG_STATE_3:
    {
        uint anim_time, anim_length;
        anim_machine.GetActiveAnimTime(anim_time, anim_length);
        if (anim_time + 250 > anim_length)
            ChooseAction(DOG_STATE_16, 0);
        break;
    }
    case DOG_STATE_16:
        if (!unknown_e7)
        {
            if (ext_anim)
                anim_machine.SetExtendedAnim(ext_anim, 0.9f, 4.0f, false);
            unknown_e7 = true;
        }
        else if (anim_timer.Tick(time))
        {
            anim_machine.DelExtendedAnim(4.0f);
            unknown_e7 = false;
            if (ext_anim)
                ext_anim->Release();
            ChooseAction(DOG_STATE_13, 0);
        }
        break;
    case DOG_STATE_17:
    {
        uint anim_time, anim_length;
        anim_machine.GetActiveAnimTime(anim_time, anim_length);
        if (anim_time + 250 > anim_length)
            ChooseAction(DOG_STATE_13, 0);
        break;
    }
    case DOG_STATE_13:
    {
        uint anim_time, anim_length;
        anim_machine.GetActiveAnimTime(anim_time, anim_length);
        if (anim_time + 250 > anim_length)
            ChooseAction(DOG_STATE_4, 2);
        break;
    }
    case DOG_STATE_14:
    {
        uint anim_time, anim_length;
        anim_machine.GetActiveAnimTime(anim_time, anim_length);
        if (anim_time + 250 > anim_length)
            TestEnemy();
        break;
    }
    case DOG_STATE_15:
    {
        uint anim_time, anim_length;
        anim_machine.GetActiveAnimTime(anim_time, anim_length);
        if (anim_time >= anim_length)
        {
            Death();
            SetActState(ACTSTATE_NONE);
        }
        break;
    }
    }
    if (path)
    {
        int result = path->UpdateSpec(pos, false, this);
        if (result == 2)
            path->GetNextSpecWaypoint(pos);
        else if (result == 3)
            ReturnFromAttackAI();
    }
    SetAnim(0.0f);
    if (unknown_e6)
    {
        if (anim_machine.IsActive())
            anim_machine.Tick(time);
        frame->Tick(time);
    }
    else
        unknown_e6 = true;
}

// Follows the path (PS2 name), a step of the dog's AI: returns 1 where the path has ended or a new way round a blocked one
// is found, 2 where there is none, else 0. A closed door at the special point blocks the connection
// before it for three seconds; the walk to each way point goes by AI_walk_run, and a blocked path is rebuilt by
// UnblockPath after its blocked way is put among the dog's.
// FUNCTION: GAME 0x435e60
int C_dog::SolvePath(uint time)
{
    if (!path)
        return 2;
    switch (path->state)
    {
    case AIPATH_NORMAL:
        if (path->special)
        {
            if (!path->special->actor)
                path->special->actor = act_mission->FindActorByName(path->special->name);
            if (((C_door *)path->special->actor)->state != C_door::STATE_OPEN && path->node_index > 0)
            {
                int from = path->nodes[path->node_index - 1].web_node;
                int to = path->nodes[path->node_index].web_node;
                if (from != -1)
                {
                    C_web_node *web_node = &act_mission->GetWebPath()->nodes[from];
                    for (int i = 0; i < web_node->num_conns; i++)
                    {
                        if (web_node->GetConn(i)->node == to)
                        {
                            blocked_con con;
                            con.node = from;
                            con.blocked_node = to;
                            con.conn = i;
                            con.time = act_mission->game->GetGameTime() + 3000;
                            blocked_cons.push_back(con);
                        }
                    }
                    return UnblockPath() ? 1 : 2;
                }
            }
        }
        if (path->isLastNormalWaypoint() || !((pos - path->target).Square() < path->GetReach2()))
        {
            if (!AI_walk_run(time, path->target))
                return 0;
        }
        path->GetNextNormalWaypoint(pos, true);
        switch (path->state)
        {
        case AIPATH_END:
            return 1;
        case AIPATH_NORMAL:
        {
            int result = path->UpdateSpec(pos, true, this);
            if (result == AIPATH_SPECIAL)
                path->GetNextSpecWaypoint(pos);
            else if (result == AIPATH_BLOCKED)
                return 2;
            return 0;
        }
        case AIPATH_BLOCKED:
            blocked_cons.push_back(path->blocked);
            return UnblockPath() ? 1 : 2;
        }
        return 0;
    case AIPATH_SPECIAL:
        if (!AI_walk_run(time, path->target))
            return 0;
        path->GetNextSpecWaypoint(pos);
        if (path->state != AIPATH_END)
            return 0;
        switch (path->UpdateSpec(move_dir * 0.5f + pos, true, this))
        {
        case AIPATH_NORMAL:
            path->GetNormalWaypoint(pos);
            return 0;
        case AIPATH_SPECIAL:
            path->GetNextSpecWaypoint(pos);
            return 2;
        case AIPATH_BLOCKED:
            blocked_cons.push_back(path->blocked);
            return UnblockPath() ? 1 : 2;
        }
        return 0;
    case AIPATH_BLOCKED:
        blocked_cons.push_back(path->blocked);
        return UnblockPath() ? 1 : 2;
    case AIPATH_END:
        return 1;
    }
    return 0;
}

// Walks along the path (PS2 name; PS2's second parameter is a reference): turns to the way point first, then steps
// towards it by the speed, which the state's limit stops and the time raises. True once it is at the way point
// (within a step and 0.3) or the path's special way point took over.
// FUNCTION: GAME 0x4365b0
bool C_dog::AI_walk_run(uint time, S_vector target)
{
    if (!AI_turn(time, target))
        return false;
    if (state == DOG_STATE_1)
        next_anim = DOGANIM_WALK;
    else
        next_anim = DOGANIM_RUN;
    anim_once = false;
    anim_use_track = false;
    S_vector to_target = target - pos;
    S_vector flat = to_target;
    flat.y = 0.0f;
    float step = (time * 0.001f) * speed;
    if (step + 0.3f >= flat.Magnitude())
    {
        pos += flat;
        return true;
    }
    to_target.y = 0.0f;
    to_target.Normalize();
    to_target *= step;
    if (TestCollision(to_target))
    {
        int result = path->UpdateSpec(pos, true, this);
        if (result == AIPATH_SPECIAL)
            path->GetNextSpecWaypoint(pos);
        else if (result != AIPATH_NORMAL)
            return true;
    }
    pos += to_target;
    if (state == DOG_STATE_1)
    {
        if (speed < walk_speed)
            speed += (float)time * acceleration * 0.001f;
        if (speed > walk_speed)
            speed = walk_speed;
    }
    else
    {
        if (speed < run_speed)
            speed += (float)time * acceleration * 0.001f;
        if (speed > run_speed)
            speed = run_speed;
    }
    return false;
}

// Turns the dog's direction towards the target in steps of the time (PS2 name; PS2's second parameter is a reference):
// true once it faces it within 20 degrees, or has turned the whole way
// FUNCTION: GAME 0x436920
bool C_dog::AI_turn(uint time, S_vector target)
{
    bool facing = true;
    S_vector to_target = target - pos;
    to_target.y = 0.0f;
    S_vector cur = move_dir;
    cur.y = 0.0f;
    float angle = AngleTo2(S_vector2(to_target.x, to_target.z), S_vector2(cur.x, cur.z));
    if (angle > 0.34906587f || angle < -0.34906587f)
        facing = false;
    float step = (angle > 0.0f ? -4.0f : 4.0f) * (time * 0.001f);
    if (fabs(step) > fabs(angle))
    {
        move_dir = to_target;
        move_dir.Normalize();
        return true;
    }
    RotateDir(cur, step);
    move_dir = cur;
    move_dir.Normalize();
    return facing;
}

// FUNCTION: GAME 0x436cc0
void C_dog::ChooseAction(E_state new_state, uchar random)
{
    if (random)
        new_state = (E_state)rnd(random);
    state = new_state;
    switch (new_state)
    {
    case DOG_STATE_5:
    {
        last_node = NULL;
        int near_node = act_mission->GetWebPath()->GetNearNode(pos, -1.0f, 0xffff);
        if (near_node != -1)
            node = &act_mission->GetWebPath()->nodes[near_node];
        ChooseAction(DOG_STATE_4, 2);
        break;
    }
    case DOG_STATE_12:
        next_anim = DOGANIM_BREATH;
        anim_once = false;
        anim_use_track = false;
        timer_2ec.Reset(300);
        break;
    case DOG_STATE_0:
        ChooseNextCheckPoint(false);
        next_anim = DOGANIM_RUN;
        anim_once = false;
        anim_use_track = false;
        break;
    case DOG_STATE_1:
        ChooseNextCheckPoint(false);
        next_anim = DOGANIM_WALK;
        anim_once = false;
        anim_use_track = false;
        break;
    case DOG_STATE_3:
        next_anim = DOGANIM_SIT;
        anim_once = true;
        anim_use_track = false;
        break;
    case DOG_STATE_2:
        next_anim = DOGANIM_BARK1;
        anim_once = true;
        anim_use_track = false;
        break;
    case DOG_STATE_9:
        next_anim = DOGANIM_BREATH;
        anim_once = false;
        anim_use_track = true;
        timer_22c.Reset(rnd(1000) + 1000);
        break;
    case DOG_STATE_14:
        StopSound(1);
        StopSound(2);
        StopSound(4);
        StopSound(0);
        next_anim = DOGANIM_HIT;
        anim_once = false;
        anim_use_track = false;
        break;
    case DOG_STATE_15:
        next_anim = DOGANIM_DEATH;
        anim_once = true;
        anim_use_track = true;
        StopSound(1);
        StopSound(2);
        StopSound(4);
        StopSound(0);
        if (act_mission->options.game_effects > 1)
        {
            S_vector blood_pos = frame->GetWorldPos() + S_vector(0.0f, 0.5f, 0.0f);
            S_vector blood_dir(0.0f, -1.0f, 0.01f);
            act_mission->game->blood_manager.AddBlood(blood_pos, blood_dir, 0.45f, 7, true);
        }
        break;
    case DOG_STATE_6:
        anim_once = false;
        next_anim = DOGANIM_BREATH;
        anim_use_track = false;
        break;
    case DOG_STATE_10:
        goal = enemy->GetPos();
        enemy = NULL;
        anim_once = false;
        anim_use_track = false;
        next_anim = DOGANIM_BREATH;
        UpdatePath(goal);
        break;
    case DOG_STATE_13:
        state = DOG_STATE_13;
        next_anim = DOGANIM_STAND;
        anim_once = true;
        anim_use_track = false;
        break;
    case DOG_STATE_16:
        if (rnd(2))
        {
            // STRING: GAME 0x632494
            anim_cache.Create("Dbark3.I3D", &ext_anim, NULL, NULL);
            if (ext_anim)
                anim_timer.Reset(ext_anim->GetEndTime());
            state = DOG_STATE_16;
            next_anim = DOGANIM_SITTING;
            anim_once = false;
            anim_use_track = false;
        }
        else
        {
            state = DOG_STATE_17;
            next_anim = DOGANIM_DRB;
            anim_once = true;
            anim_use_track = false;
        }
        break;
    }
}

// The dog's turn (vtable slot 14): looks for the player, stands on the ground, takes the frame to where the dog is
// and looks (the ground's slope turns the direction), places the collisions with it, lets the path follow, and leaves
// blood where the wounded dog has been (below a third of its energy: up to ten drops, one in two seconds, at the
// higher effect settings)
// FUNCTION: GAME 0x437070
void C_dog::Update(uint time)
{
    if (unknown_30f)
    {
        if (enemy_timer.Tick(time) && state != DOG_STATE_15)
            TestEnemy();
    }
    ground(time);
    frame->SetPos(pos);
    S_vector side = ground_normal.Cross(move_dir);
    dir = side.Cross(ground_normal);
    frame->SetDir(dir, 0.0f);
    move_dir = frame->GetDir();
    frame->Update();
    act_mission->scene->SetFrameSector(frame);
    if (colls[0] && colls[1])
    {
        ((I3D_bsphere &)colls[0]->bsphere).pos = pos;
        ((I3D_bsphere &)colls[1]->bsphere).pos = pos;
        matrix = frame->GetMatrix();
        colls[1]->matrix = (S_matrix *)&frame->GetMatrix();
        colls[0]->matrix = colls[1]->matrix;
        inv_matrix = frame->GetMatrix();
        inv_matrix.Invert();
        colls[1]->inv_matrix = &inv_matrix;
        colls[0]->inv_matrix = colls[1]->inv_matrix;
        if (act_state != ACTSTATE_NONE)
        {
            gifCollision.DynUpdate(colls[0]);
            gifCollision.DynUpdate(colls[1]);
        }
    }
    if ((state == DOG_STATE_1 || state == DOG_STATE_0) && path)
        path->Update(this);
    if (max_energy * (1.0f / 3.0f) > energy && blood_timer.Tick(time) &&
        act_mission->options.game_effects > OPTION_MEDIUM)
    {
        blood_timer.Reset(2000);
        S_vector p = frame->GetWorldPos() + S_vector(0.0f, 0.5f, 0.0f);
        S_vector d(0.0f, -1.0f, 0.01f);
        blood_drops++;
        if (blood_drops < 10)
            act_mission->game->blood_manager.AddBlood(p, d, 1.0f, 0, false);
    }
}

// FUNCTION: GAME 0x4375b0
void C_dog::SetAnim(float start)
{
    if (anim == next_anim)
        return;
    const char *name = NULL;
    switch (next_anim)
    {
    case DOGANIM_BREATH:
        // STRING: GAME 0x632534
        name = "Dbreath.i3d";
        break;
    case DOGANIM_RUN:
        // STRING: GAME 0x632528
        name = "Drun.i3d";
        break;
    case DOGANIM_WALK:
        // STRING: GAME 0x63251c
        name = "Dwalk.i3d";
        break;
    case DOGANIM_SIT:
        // STRING: GAME 0x632510
        name = "Dsit.i3d";
        break;
    case DOGANIM_SITTING:
        // STRING: GAME 0x632500
        name = "Dsitting.i3d";
        break;
    case DOGANIM_BARK1:
        // STRING: GAME 0x6324f4
        name = "Dbark1.i3d";
        break;
    case DOGANIM_STAND:
        // STRING: GAME 0x6324e8
        name = "Dstand.i3d";
        break;
    case DOGANIM_HIT:
        // STRING: GAME 0x6324dc
        name = "Dhit.I3D";
        break;
    case DOGANIM_DEATH:
        // STRING: GAME 0x6324d0
        name = "Ddeath.I3D";
        break;
    case DOGANIM_TURN_L:
        // STRING: GAME 0x6324c4
        name = "DturnL.I3D";
        break;
    case DOGANIM_TURN_R:
        // STRING: GAME 0x6324b8
        name = "DturnR.I3D";
        break;
    case DOGANIM_ATTACK:
        // STRING: GAME 0x6324ac
        name = "Datack.I3D";
        break;
    case DOGANIM_DRB:
        // STRING: GAME 0x6324a0
        name = "Ddrb.I3D";
        break;
    }
    if (name)
        anim_machine.SetAnim(name, false, false, anim_once, 4.0f, start, anim_use_track, false, NULL, false, (uint)-1);
    anim = next_anim;
}

// Moves the dog by the vector where the way is free (PS2 name): a sphere test from a step ahead of its middle (0.3 along
// the move's direction on the ground, 0.55 up) along the move and a step more. Where the sphere hits, the move becomes
// the way to the hit, or a small push off the surface where that is nothing. False for no hit.
// FUNCTION: GAME 0x4376b0
bool C_dog::TestCollision(S_vector &move)
{
    S_vector dir = move;
    dir.y = 0.0f;
    dir.Normalize();
    S_vector from = pos + dir * 0.3f + S_vector(0.0f, 0.55f, 0.0f);
    S_vector to = move + dir * 0.3f;
    gifCollision.DynSetNextCollOwnerMult(colls, 2, NULL);
    S_vector hit, normal;
    int coll = gifCollision.TestSphereB(from, to, 0.27f, &hit, &normal, DYNCOLLF_UPPER, 0);
    gifCollision.DynSetNextCollOwner(NULL, NULL);
    if (coll)
    {
        move = hit - from;
        if (move.Square() < 0.0001)
            move = normal * 0.02f;
        return true;
    }
    return false;
}

// FUNCTION: GAME 0x437950
void C_dog::ChooseNextCheckPoint(bool second)
{
    ushort best = 0xffff;
    ushort next = 0xffff;
    float best_angle;
    float next_angle;
    for (int i = 0; i < node->num_conns; i++)
    {
        C_web_connection *conn = node->GetConn(i);
        C_web_node *to = &act_mission->GetWebPath()->nodes[conn->node];
        if (!(conn->flags & WEBF_ONEWAY) && to != last_node && (to->flags & WEBF_UNKNOWN_2) && !IsBlocked(conn->node))
        {
            if (best == 0xffff)
            {
                best = conn->node;
                best_angle = dir.AngleTo(to->GetPos() - pos);
            }
            else
            {
                float angle = dir.AngleTo(to->GetPos() - pos);
                if (angle < best_angle)
                {
                    next = best;
                    best = conn->node;
                    next_angle = best_angle;
                    best_angle = angle;
                }
                else if (next == 0xffff || angle < next_angle)
                {
                    next = conn->node;
                    next_angle = angle;
                }
            }
        }
    }
    if (best == 0xffff)
    {
        if (last_node)
        {
            C_web_node *tmp = node;
            node = last_node;
            last_node = tmp;
        }
    }
    else
    {
        last_node = node;
        if (next == 0xffff)
            node = &act_mission->GetWebPath()->nodes[best];
        else if (rnd(2))
            node = &act_mission->GetWebPath()->nodes[best];
        else
            node = &act_mission->GetWebPath()->nodes[next];
    }
    S_vector d = pos - node->GetPos();
    d.y = 0.0f;
    if (d.Magnitude() < 0.01f)
    {
        if (!second)
            ChooseNextCheckPoint(true);
    }
    else if (node)
        UpdatePath(S_vector(node->pos.x, node->pos.y, node->pos.z));
}

// FUNCTION: GAME 0x437c10
bool C_dog::IsBlocked(uint to)
{
    if (!node)
        return false;
    uint from = node - act_mission->web_path->nodes;
    for (uint i = 0; i < blocked_cons.size(); i++)
    {
        blocked_con &bc = blocked_cons[i];
        if (bc.time > act_mission->game->game_time)
        {
            if (bc.node == to && bc.blocked_node == from || bc.node == from && bc.blocked_node == to)
                return true;
        }
    }
    return false;
}

// Puts the dog on the ground under it every 200 ms (PS2 name): from a metre above, a line 2.5 metres down, the dogs' own
// collisions left out. A dead dog stays where it lies.
// FUNCTION: GAME 0x437cc0
void C_dog::ground(uint time)
{
    if (state == DOG_STATE_15)
        return;
    if (!ground_timer.Tick(time))
        return;
    gifCollision.step_actor = this;
    gifCollision.DynSetNextCollOwnerMult(colls, 2, NULL);
    S_vector hit;
    int coll = gifCollision.TestLineV(pos + S_vector(0.0f, 1.0f, 0.0f), S_vector(0.0f, -2.5f, 0.0f), &hit,
        &ground_normal, COLF_ALL & ~(DYNCOLLF_UNKNOWN_200000 | DYNCOLLF_LOWER), 0);
    gifCollision.DynSetNextCollOwner(NULL, NULL);
    gifCollision.step_actor = NULL;
    if (coll)
        pos = hit;
    ground_timer.Reset(200);
}

// FUNCTION: GAME 0x437dd0
uint __stdcall dog_notify_callback(I3D_frame *frm, LS3D_CALLBACK_MESSAGE message, uint param1, uint param2)
{
    if (!frm)
        return 0;
    C_actor **p = GetFrameActor(frm->GetParent());
    if (p && *p)
    {
        C_dog *dog = (C_dog *)*p;
        if (dog->type == ACTOR_DOG)
        {
            S_vector d = act_mission->scene->GetActiveCamera()->GetWorldPos() - dog->frame->GetWorldPos();
            if (d.x * d.x + d.y * d.y + d.z * d.z < 350.0f)
            {
                switch (param1)
                {
                case DOG_NOTE_STEP_1:
                case DOG_NOTE_STEP_2:
                case DOG_NOTE_STEP_4:
                case DOG_NOTE_STEP_5:
                {
                    I3D_sound *sound;
                    if ((dog->act_flags == 0 || dog->act_flags == 1) && act_mission->options.game_effects > 0)
                        sound = dog->GetSound(0);
                    else
                        sound = NULL;
                    if (act_mission->options.game_effects > 1 && dog->unknown_89)
                        dog->BloodStep(param1);
                    if (sound && !sound->IsPlaying(false))
                        sound->SetOn(true, true);
                    break;
                }
                case DOG_NOTE_BARK:
                {
                    I3D_sound *sound = dog->GetSound(2);
                    if (sound && !sound->IsPlaying(false))
                    {
                        dog->InitSound(2);
                        sound = dog->GetSound(2);
                        if (sound)
                        {
                            sound->SetLoop(false);
                            sound->SetOn(true, true);
                        }
                    }
                    break;
                }
                }
            }
        }
    }
    return 0;
}

// FUNCTION: GAME 0x437fc0
void C_dog::BloodStep(uint note)
{
    const char *foot_name;
    switch (note)
    {
    case DOG_NOTE_STEP_1:
        // STRING: GAME 0x63254c
        foot_name = "v";
        break;
    case DOG_NOTE_STEP_2:
        // STRING: GAME 0x632548
        foot_name = "p";
        break;
    case DOG_NOTE_STEP_4:
        // STRING: GAME 0x632544
        foot_name = "n";
        break;
    case DOG_NOTE_STEP_5:
        // STRING: GAME 0x632540
        foot_name = "j";
        break;
    }
    track_steps--;
    if (!track_steps)
        unknown_89 = false;
    I3D_frame *foot = frame->FindChildFrame(foot_name, ENUMF_ALL);
    if (!foot)
        return;
    const S_vector &foot_pos = foot->GetWorldPos();
    S_vector track_pos(foot_pos.x, foot_pos.y + .3f, foot_pos.z);
    S_vector normal(0.0f, -1.0f, 0.0f);
    S_vector dir = frame->GetWorldDir();
    S_vector size(.05f, .05f, .5f);
    float alpha = (float)(track_steps + 2) / track_steps_max;
    if (alpha > 1.0f)
        alpha = 1.0f;
    act_mission->GetGame()->CreateTrackEffect(track_pos, normal, dir, size, 0.0f, TRACK_TEXTURE_PAW, false, alpha,
        false, false, NULL);
}

// FUNCTION: GAME 0x438270
void C_dog::InitSounds()
{
    for (int i = 0; i < DOG_NUM_SOUNDS; i++)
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
                sounds[i]->SetLoop(false);
                sounds[i]->LinkTo(frame, 0);
            }
        }
    }
}

// FUNCTION: GAME 0x4382e0
void C_dog::InitSound(uint i)
{
    if (i >= DOG_NUM_SOUNDS)
        return;
    if (!sounds[i])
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
            sounds[i]->SetLoop(false);
            sounds[i]->LinkTo(frame, 0);
        }
    }
}

// FUNCTION: GAME 0x438380
void C_dog::ReleaseSounds()
{
    for (int i = 0; i < DOG_NUM_SOUNDS; i++)
    {
        if (sounds[i])
        {
            sounds[i]->Release();
            sounds[i] = NULL;
        }
    }
}

// FUNCTION: GAME 0x4383b0
I3D_sound *C_dog::GetSound(uint i)
{
    if (i < DOG_NUM_SOUNDS)
    {
        if (!sounds[i])
            InitSound(i);
        return sounds[i];
    }
    return NULL;
}

// FUNCTION: GAME 0x4383f0
void C_dog::StopSound(uint i)
{
    if (i < DOG_NUM_SOUNDS && sounds[i])
        sounds[i]->SetOn(false);
}

// FUNCTION: GAME 0x438410
void C_dog::ReturnFromAttackAI()
{
    if (anim_machine.ext_on)
        anim_machine.DelExtendedAnim(4.0f);
    enemy = NULL;
    int near_node = act_mission->GetWebPath()->GetNearNode(pos, -1.0f, 0xffff);
    if (near_node != -1)
        node = &act_mission->GetWebPath()->nodes[near_node];
    ChooseAction(DOG_STATE_4, 4);
}

// Open: the copy of the player's position for the second UpdatePath is scheduled otherwise (loads together)
// FUNCTION: GAME 0x438480
bool C_dog::TestEnemy()
{
    enemy_timer.Reset(2000);
    C_human *player = act_mission->game->player;
    if (player && !player->car && !player->dead)
    {
        S_vector from = pos + dir * 0.5f + S_vector(0.0f, 1.0f, 0.0f) * 0.55f;
        S_vector to = player->GetPos();
        S_vector d = from - to + S_vector(0.0f, 1.5f, 0.0f);
        if (d.Magnitude() < 5.0f)
        {
            enemy = player;
            if (UpdatePath(player->GetPos()))
            {
                if (anim_machine.ext_on)
                    anim_machine.DelExtendedAnim(4.0f);
                ChooseAction(DOG_STATE_6, 0);
                return true;
            }
        }
        if (d.Magnitude() < attack_range)
        {
            gifCollision.DynSetNextCollOwnerMult(colls, 2, NULL);
            S_vector hit;
            int blocked = gifCollision.TestLineH(from, d, &hit, NULL, DYNCOLLF_UPPER, 0);
            gifCollision.DynSetNextCollOwner(NULL, NULL);
            if (blocked)
            {
                if (enemy)
                {
                    ChooseAction(DOG_STATE_10, 0);
                    return true;
                }
            }
            else
            {
                enemy = player;
                if (UpdatePath(player->GetPos()))
                {
                    ChooseAction(DOG_STATE_6, 0);
                    return true;
                }
            }
        }
    }
    ReturnFromAttackAI();
    return false;
}

// A new way to the goal where the blocked ways are left out (PS2 name): the old path goes, the search runs from the
// dog's place, and the node follows the path's first way point. False for no path or a failed one.
// FUNCTION: GAME 0x438760
bool C_dog::UnblockPath()
{
    path->Destroy();
    delete path;
    path = NULL;
    AIManager.wayfind.SetBlockedCons(&blocked_cons);
    AIManager.wayfind.FindWaySHORTEST(pos, goal, 3, true);
    path = AIManager.wayfind.GetOptimalPath();
    if (path)
    {
        path->GetNextNormalWaypoint(pos, true);
        int result = path->UpdateSpec(pos, true, this);
        if (result == AIPATH_SPECIAL)
            path->GetNextSpecWaypoint(pos);
        else if (result == AIPATH_BLOCKED)
            return false;
        int web_node = path->nodes[path->node_index].web_node;
        if (web_node != -1)
        {
            last_node = node;
            node = &act_mission->GetWebPath()->nodes[web_node];
        }
        return true;
    }
    return false;
}

// The way to a new goal (PS2 name), as UnblockPath's but for the node: false for no path or a failed one.
// FUNCTION: GAME 0x438870
bool C_dog::UpdatePath(const S_vector &new_goal)
{
    goal = new_goal;
    AIManager.wayfind.SetBlockedCons(&blocked_cons);
    AIManager.wayfind.FindWaySHORTEST(pos, goal, 3, true);
    if (path)
    {
        path->Destroy();
        delete path;
        path = NULL;
    }
    path = AIManager.wayfind.GetOptimalPath();
    if (path)
    {
        path->GetNextNormalWaypoint(pos, true);
        int result = path->UpdateSpec(pos, true, this);
        if (result == AIPATH_SPECIAL)
        {
            path->GetNextSpecWaypoint(pos);
            return true;
        }
        if (result != AIPATH_BLOCKED)
            return true;
    }
    return false;
}

// FUNCTION: GAME 0x438960
int C_dog::SaveGameGetSize()
{
    return C_actor::SaveGameGetSize() + sizeof(S_dog_savegame);
}

// The actor's, then the dog's state, which it doesn't step over in the buffer (as the original)
// FUNCTION: GAME 0x438970
bool C_dog::SaveGameSave(void **buf)
{
    if (!C_actor::SaveGameSave(buf))
        return false;
    S_dog_savegame *s = (S_dog_savegame *)*buf;
    s->version = DOG_SAVEGAME_VERSION;
    s->pos = pos;
    s->dir = dir;
    s->goal = goal;
    s->energy = energy;
    s->anim = anim;
    s->state = state;
    s->anim_once = anim_once;
    s->anim_use_track = anim_use_track;
    s->unknown_e7 = unknown_e7;
    uint time, length;
    anim_machine.GetActiveAnimTime(time, length);
    s->anim_time = (float)time / length;
    if (s->anim_time > 1.0f)
        s->anim_time = 0.999f;
    s->enemy_period = enemy_timer.period;
    s->enemy_time = enemy_timer.time;
    s->ground_time = ground_timer.time;
    s->ground_normal = ground_normal;
    s->blood_time = blood_timer.time;
    s->blood_drops = blood_drops;
    if (node)
        s->node = node - act_mission->web_path->nodes;
    else
        s->node = -1;
    if (last_node)
        s->last_node = last_node - act_mission->web_path->nodes;
    else
        s->last_node = -1;
    s->unknown_30f = unknown_30f;
    return true;
}

// The actor's, then the dog's state; a dead dog's death animation is put on its frame again
// FUNCTION: GAME 0x438b50
bool C_dog::SaveGameLoad(void **buf)
{
    if (!C_actor::SaveGameLoad(buf))
        return false;
    S_dog_savegame *s = (S_dog_savegame *)*buf;
    if (s->version != DOG_SAVEGAME_VERSION)
        return false;
    pos = s->pos;
    dir = s->dir;
    goal = s->goal;
    energy = s->energy;
    next_anim = s->anim;
    state = (E_state)s->state;
    anim_once = s->anim_once;
    anim_use_track = s->anim_use_track;
    unknown_e7 = s->unknown_e7;
    anim = 0;
    if (s->node < act_mission->web_path->num_nodes)
        node = &act_mission->web_path->nodes[s->node];
    else
        node = NULL;
    if (s->last_node < act_mission->web_path->num_nodes)
        last_node = &act_mission->web_path->nodes[s->last_node];
    else
        last_node = NULL;
    enemy_timer.Reset(s->enemy_period);
    enemy_timer.Tick(s->enemy_time);
    ground_timer.Reset(200);
    ground_timer.Tick(199);
    ground_normal = s->ground_normal;
    blood_timer.Reset(2000);
    blood_timer.Tick(s->blood_time);
    blood_drops = s->blood_drops;
    unknown_30f = s->unknown_30f;
    if (state == DOG_STATE_15)
    {
        I3D_animation_set *set = NULL;
        anim_cache.Create("Ddeath.I3D", &set, NULL, NULL);
        if (set)
        {
            set->SetOptions(I3DANIMOP_ONCE);
            I3D_model *model = (I3D_model *)frame;
            model->StopAnimation(0);
            model->StopAnimation(1);
            model->StopAnimation(2);
            model->SetAnimation(set, 0, 1.0f, 0);
            model->SetAnimBlend(0, 1.0f);
            model->SetAnimBlend(1, 0.0f);
            model->SetAnimBlend(2, 0.0f);
            model->SetAnimTime(0, set->GetEndTime() - 1);
            model->Tick(0);
            model->Update();
            model->StopAnimation(0);
            set->Release();
        }
        Death();
    }
    else
        SetAnim(s->anim_time);
    if (state == DOG_STATE_6 || state == DOG_STATE_7)
        enemy = act_mission->game->player;
    UpdatePath(goal);
    Update(2);
    return true;
}

// Only a car or a train hurts it: 100 off its energy, and the hit or death state
// FUNCTION: GAME 0x438e20
bool C_dog::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    if (act->type != ACTOR_CAR && act->type != ACTOR_RAILWAY)
        return false;
    energy -= 100.0f;
    if (energy > 0.0f)
        ChooseAction(DOG_STATE_14, 0);
    else
        ChooseAction(DOG_STATE_15, 0);
    SetAnim(0.0f);
    if (sounds[3])
    {
        if (!sounds[3]->IsPlaying(false))
        {
            if (sounds[3])
                sounds[3]->SetOn(true, true);
        }
    }
    return true;
}

// FUNCTION: GAME 0x438eb0
void C_dog::cbCollTester(tDynamicCollObject *obj)
{
    if (!track_steps)
    {
        track_steps = 10;
        track_steps_max = 10;
    }
    else
    {
        unknown_89 = true;
        track_steps_max = track_steps;
    }
}

// The linker folded it with C_pumper's, the same code
// FUNCTION: GAME 0x47c760 FOLDED
bool C_dog::Init(I3D_frame *frm)
{
    if (!frm)
        return false;
    return C_actor::Init(frm) ? true : false;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x439210
// $E28

// SYNTHETIC: GAME 0x439230
// $E27
