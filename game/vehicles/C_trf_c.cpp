// The traffic's cars (PS2 C_trf_c.cpp, C_traffic_car's; the PC's file is the one at 0x4aa490-0x4bc35c,
// docs/game-files.md): the statics and the initializers of the six vectors, then the functions, in PS2's order but
// for PrepareNextDir and ClearBlocking, which come after AI. Both are inline: ActivateElems inlines PrepareNextDir,
// DeactivateElem ClearBlocking, and AI calls their copies.

#define GAME_TRAFFIC_TAKEOVER
#define GAME_I3D_FRAME_GETDIR_YZX
#define GAME_I3D_FRAME_WORLD_DIR_YZX
#define GAME_S_VECTOR_NORMALIZE_YZX
#define GAME_S_VECTOR_TRAFFIC_HEADING
#define GAME_S_VECTOR_MAGNITUDE_STEPWISE
#define GAME_S_VECTOR_COLLISION_ZYX
#define GAME_S_VECTOR_NORMALIZE_STEPWISE
#define GAME_S_VECTOR_LENGTH_XZY
#define GAME_S_VECTOR_NORMALIZE_SEPARATE_FACTOR
#include "vehicles/C_trf_c.h"
#include "vc6_inlining.h"
#include "actors/C_animations.h"
#include "actors/C_bridge.h"
#include "actors/C_human.h"
#include "actors/C_player.h"
#include "ai/C_driver.h"
#include "ai/C_person_traffic.h"
#include "ai/C_shvestky.h"
#include "ai/C_sledovacka.h"
#include "ai/jp_ai_entity.h"
#include "ai/jp_ai_groups.h"
#include "ai/jp_ai_main.h"
#include "ai/road_web.h"
#include "C_chunk.h"
#include "collision/g_colls.h"
#include "g_material.h"
#include "I3D_cache.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "ui/g_indicators.h"
#include "ui/g_loadsave.h"
#include "vehicles/C_car.h"
#include "vehicles/C_railway.h"
#include "vehicles/C_Vehicle.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The radar's colours of the traffic's cars (ARGB; the names are ours)
#define TRAFFIC_RADAR_POLICE 0xff009fff
#define TRAFFIC_RADAR_MAFIA 0xffff9f00
#define TRAFFIC_RADAR_CIVIL 0xffb0e0b0

// GLOBAL: GAME 0x63d810
int C_traffic_car::chlupac_count;
// GLOBAL: GAME 0x63d80c
int C_traffic_car::mafian_count;
// GLOBAL: GAME 0x63d809
bool C_traffic_car::scipni_vcil;
// GLOBAL: GAME 0x63d808
bool C_traffic_car::dame_slofika_vcil;
// GLOBAL: GAME 0x63d804
float C_traffic_car::police_coefff;
// GLOBAL: GAME 0x63d800
float C_traffic_car::mafian_coefff;
// GLOBAL: GAME 0x63d7fc
float C_traffic_car::elems_coefff;
// GLOBAL: GAME 0x63d878
int C_traffic_car::cores_count;

// GLOBAL: GAME 0x63d868
std::vector<C_traffic_car::S_ELEMENT *> C_traffic_car::v_elems_external;
// GLOBAL: GAME 0x63d854
std::vector<C_traffic_car::S_BRIDGE> C_traffic_car::v_bridges;
// GLOBAL: GAME 0x63d844
std::vector<C_traffic_car::S_ELEMENT *> C_traffic_car::v_elems;
// GLOBAL: GAME 0x63d834
std::vector<C_traffic_car::S_ELEMENT *> C_traffic_car::v_elems_parking;
// GLOBAL: GAME 0x63d824
std::vector<C_car *> C_traffic_car::v_car_corovacka;
// GLOBAL: GAME 0x63d814
std::vector<C_traffic_car::S_MAFIAN> C_traffic_car::v_mafian;

// FUNCTION: GAME 0x4aa7a0
C_traffic_car::C_traffic_car()
{
    num_elems = 0;
    data_num_elems = 0;
    names = NULL;
    num_names = 0;
    type = ACTOR_TRAFFIC_CAR;
    reach_min = 150.0f;
    reach_max = 170.0f;
    remove_dist = 180.0f;
    police_coefff = 1.0f;
    mafian_coefff = 1.0f;
    elems_coefff = 1.0f;
}

// FUNCTION: GAME 0x4aa830
C_traffic_car::~C_traffic_car()
{
    delete[] names;
    names = NULL;
}

// The bridges forgotten, then the base's
// FUNCTION: GAME 0x4aa860
bool C_traffic_car::Init(I3D_frame *frm)
{
    v_bridges.clear();
    if (!frm)
        return false;
    return C_actor::Init(frm) ? true : false;
}

// The state's change through the traffic's cars: an active actor's cars are shown with their lights on and their
// collisions in, an inactive actor's hidden, their lights off (at night) and their collisions out
// FUNCTION: GAME 0x4aa8b0
void C_traffic_car::ChangeState()
{
    if (act_state == ACTSTATE_ACTIVE)
    {
        for (int i = num_elems; i--;)
        {
            if (elems[i])
            {
                elems[i]->car->SetMainLights(true);
                elems[i]->car->Update(1);
                elems[i]->frame->SetOn(true);
                elems[i]->frame->Update();
                elems[i]->car->SetDynamicCollsOn(true, elems[i]->car->GetUpperCollOn());
            }
        }
    }
    else if (act_state == ACTSTATE_INACTIVE)
    {
        for (int i = num_elems; i--;)
        {
            if (elems[i])
            {
                elems[i]->frame->SetOn(false);
                elems[i]->frame->Update();
                if (act_mission->GetGame()->IsNightMission())
                    elems[i]->car->SetMainLights(false);
                elems[i]->car->SetDynamicCollsOn(false, elems[i]->car->GetUpperCollOn());
            }
        }
    }
}

// The traffic's cars hidden (hide) or shown again: each element's lights, collisions and frame, as ChangeState's
// FUNCTION: GAME 0x4aaa00
void C_traffic_car::Scipni(bool hide)
{
    scipni_vcil = hide;
    for (int i = v_elems.size(); i--;)
    {
        if (v_elems[i])
        {
            if (hide)
            {
                if (act_mission->GetGame()->IsNightMission())
                    v_elems[i]->car->SetMainLights(false);
                v_elems[i]->car->SetDynamicCollsOn(false, v_elems[i]->car->GetUpperCollOn());
            }
            else
            {
                v_elems[i]->car->SetMainLights(true);
                v_elems[i]->car->SetDynamicCollsOn(true, v_elems[i]->car->GetUpperCollOn());
            }
            v_elems[i]->frame->SetOn(!hide);
            v_elems[i]->frame->Update();
            v_elems[i]->car->Update(1);
        }
    }
}

// FUNCTION: GAME 0x4aab20
void C_traffic_car::DuplicateFrom(C_actor *act)
{
    C_traffic_car *other = (C_traffic_car *)act;
    C_actor::DuplicateFrom(act);
    data_num_elems = other->data_num_elems;
    remove_dist = other->remove_dist;
    S_CAR_NAME *old = names;
    reach_min = other->reach_min;
    reach_max = other->reach_max;
    delete[] old;
    names = NULL;
    num_names = other->num_names;
    if (num_names)
        names = new S_CAR_NAME[num_names];
    for (int i = 0; i < num_names; i++)
        strcpy(names[i].name, other->names[i].name);
}

// The linker's folded empty function of the out-of-line kind (0x4aabe0, this file's copy)
void C_traffic_car::Death()
{
}

// The settings, after their version, and the names
// FUNCTION: GAME 0x4aabf0
bool C_traffic_car::SaveData(C_chunk *chunk)
{
    int version = TRAFFIC_CAR_DATA_VERSION;
    chunk->Write(&version, sizeof(version));
    chunk->Write(&remove_dist, sizeof(remove_dist));
    chunk->Write(&reach_min, sizeof(reach_min));
    chunk->Write(&reach_max, sizeof(reach_max));
    chunk->Write(&data_num_elems, sizeof(data_num_elems));
    chunk->Write(&num_names, sizeof(num_names));
    for (int i = 0; i < num_names; i++)
        chunk->Write(&names[i], sizeof(S_CAR_NAME));
    return true;
}

// The settings by the version they were saved with (4's names have no mafia flag); true
// FUNCTION: GAME 0x4aad20
bool C_traffic_car::LoadData(C_chunk *chunk)
{
    int version;
    chunk->Read(&version, sizeof(version));
    switch (version)
    {
    case 4:
    {
        chunk->Read(&remove_dist, sizeof(remove_dist));
        chunk->Read(&reach_min, sizeof(reach_min));
        chunk->Read(&reach_max, sizeof(reach_max));
        chunk->Read(&data_num_elems, sizeof(data_num_elems));
        delete[] names;
        names = NULL;
        chunk->Read(&num_names, sizeof(num_names));
        S_CAR_NAME *saved;
        if (num_names)
        {
            saved = new S_CAR_NAME[num_names];
            names = new S_CAR_NAME[num_names];
        }
        for (int i = 0; i < num_names; i++)
        {
            chunk->Read(&saved[i], sizeof(S_CAR_NAME));
            strcpy(names[i].name, saved[i].name);
            names[i].max_colors = saved[i].max_colors;
            names[i].no_lane_change = saved[i].no_lane_change;
            names[i].weight = saved[i].weight;
            names[i].police = saved[i].police;
            names[i].mafia = false;
        }
        break;
    }
    case 5:
        chunk->Read(&remove_dist, sizeof(remove_dist));
        chunk->Read(&reach_min, sizeof(reach_min));
        chunk->Read(&reach_max, sizeof(reach_max));
        chunk->Read(&data_num_elems, sizeof(data_num_elems));
        delete[] names;
        names = NULL;
        chunk->Read(&num_names, sizeof(num_names));
        if (num_names)
            names = new S_CAR_NAME[num_names];
        for (int i = 0; i < num_names; i++)
            chunk->Read(&names[i], sizeof(S_CAR_NAME));
        break;
    }
    return true;
}

// FUNCTION: GAME 0x4ab120
bool C_traffic_car::Collision(C_actor *act, S_vector v1, S_vector v2, S_vector v3, float f, I3D_frame *frm)
{
    return false;
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_traffic_car::NetDirect(uint time)
{
}

// A car of the traffic taken out of the game (PS2 name; game_done: the game is over, so the temporary car isn't removed
// from it): the driver's locks and the roads' counters of its path given back, the car stopped, the element's lists
// cleaned, the driver and the models deleted where the element owned them
// FUNCTION: GAME 0x4ab140
void C_traffic_car::DeactivateElem(int index, bool game_done)
{
    // VC6 inlines both ClearBlocking and the range erase in lock_crosses.clear() here.
    VC6_LIMIT_INLINING(1);
    int i;
    for (i = v_car_corovacka.size(); i--;)
    {
        if (v_car_corovacka[i] == elems[index]->car)
        {
            v_car_corovacka.erase(v_car_corovacka.begin() + i);
            break;
        }
    }
    elems[index]->car->SetMainLights(false);
    elems[index]->car->Update(1);
    elems[index]->driver->SetStopNode(-1);
    for (i = elems[index]->driver->GetLockCrosses().size(); i--;)
        ClearBlocking(index, i);
    elems[index]->driver->GetLockCrosses().clear();
    if (elems[index]->driver->GetRoadConn() < 4)
        roads->GetCrossings()[elems[index]->driver->GetRoadCrossing()]
            .lanes[elems[index]->driver->GetRoadConn()].count--;
    int last = elems[index]->driver->path.size() - 1;
    for (int j = 0; j < last; j++)
    {
        C_driver *driver = elems[index]->driver;
        if (!(driver->path[j].road_node & NEARNODE_FLAG) &&
            driver->path[j].road_node != driver->GetRoadCrossing())
        {
            for (int k = 0; k < 4; k++)
            {
                if (roads->crossings[driver->path[j].road_node].conns[k] == driver->path[j + 1].road_node)
                {
                    roads->crossings[driver->path[j].road_node].lanes[k].count--;
                    break;
                }
            }
        }
    }
    if (last >= 0)
    {
        C_driver *driver = elems[index]->driver;
        roads->GetCrossings()[driver->path[last].road_node].lanes[driver->GetEndConn()].count--;
    }
    if (!elems[index]->swapped)
    {
        elems[index]->car->DeactivateCar(0);
        elems[index]->frame->SetOn(false);
        elems[index]->driver->Reset();
    }
    elems[index]->driver->GetPath().clear();
    elems[index]->active = false;
    num_active--;
    for (i = v_elems.size(); i--;)
    {
        if (v_elems[i]->frame == elems[index]->frame)
        {
            v_elems.erase(v_elems.begin() + i);
            break;
        }
    }
    for (i = v_elems_parking.size(); i--;)
    {
        if (v_elems_parking[i]->frame == elems[index]->frame)
        {
            v_elems_parking.erase(v_elems_parking.begin() + i);
            break;
        }
    }
    act_mission->GetGame()->DelFrameForShadow(elems[index]->frame, (E_shadow_type)1);
    if (elems[index]->passenger_model && !elems[index]->police && !elems[index]->mafia)
    {
        act_mission->GetGame()->DelDriverMan(elems[index]->passenger_model);
        elems[index]->passenger_model->LinkTo(NULL, 0);
        elems[index]->passenger_model->Release();
        elems[index]->passenger_model = NULL;
    }
    else
        act_mission->GetGame()->DelDriverMan(elems[index]->driver_model);
    if (elems[index]->door_anim_on && !elems[index]->getting_in)
        elems[index]->anims.GetModel()->Release();
    if (elems[index]->swapped)
    {
        if (v_elems[index]->driver_model)
            v_elems[index]->driver_model->LinkTo(elems[index]->orig_frame, 0);
        if (!game_done)
            act_mission->GetGame()->RemoveTemporaryActor(elems[index]->car);
        elems[index]->car = elems[index]->orig_car;
        elems[index]->frame = elems[index]->orig_frame;
        elems[index]->swapped = false;
    }
    if (act_mission->GetGame()->GetPlayer())
        ((C_player *)act_mission->GetGame()->GetPlayer())->InvalidateCarDamage(elems[index]->car);
    elems[index]->car->entry_pos = S_vector(0.0f, -900000.0f, 0.0f);
    // The original tests the bit through a bool conversion (shr, test cl, 1)
    while ((bool)(elems[index]->car->vehicle_flags & VEHF_LOCKED))
        elems[index]->car->LockVehicle(false);
    elems[index]->car->SetEnterProtect(true);
    elems[index]->taken_over = false;
    if (elems[index]->external)
    {
        delete elems[index]->driver;
        if (elems[index]->driver_model)
        {
            act_mission->GetGame()->DelDriverMan(elems[index]->driver_model);
            elems[index]->driver_model->LinkTo(NULL, 0);
            elems[index]->driver_model->Release();
            elems[index]->driver_model = NULL;
        }
        if (elems[index]->passenger_model)
        {
            elems[index]->passenger_model->LinkTo(NULL, 0);
            elems[index]->passenger_model->Release();
            elems[index]->passenger_model = NULL;
        }
        elems[index]->car->SetOwner(NULL, 0, 0.0f);
        elems[index]->car->SetOwner(NULL, 1, 0.0f);
        elems[index]->car->SetTrafficCar(false);
        if (!act_mission->GetGame()->GetShvestky()->FreeTempCar(elems[index]->car))
            act_mission->GetGame()->GetShvestky()->AddDoRiciActor(elems[index]->car);
        delete elems[index];
    }
    elems[index] = NULL;
}

// Set the speed and initial position of each node, calculate the lanes and distances, then mark the semaphore.
// This helper starts with the entire path. RecompilePath skips the nodes before the first crossing after a cut.
inline void C_traffic_car::SetupLanes(std::vector<S_car_node> *path, C_roads *rn, int slot, int lane_choice)
{
    int i;
    int k;
    for (i = 0; i < path->size(); i++)
    {
        if ((*path)[i].road_node & NEARNODE_FLAG)
            (*path)[i].speed = rn->nodes[(*path)[i].road_node & NEARNODE_INDEX].speed;
        else
            (*path)[i].speed = rn->crossings[(*path)[i].road_node].speed;
        if ((*path)[i].road_node & NEARNODE_FLAG)
            (*path)[i].reach_radius = 1.5f;
        else
            (*path)[i].reach_radius = 3.5f;
        const S_vector *src;
        if ((*path)[i].road_node & NEARNODE_FLAG)
            src = &rn->nodes[(*path)[i].road_node & NEARNODE_INDEX].pos;
        else
            src = &rn->crossings[(*path)[i].road_node].pos;
        (*path)[i].pos[0] = *src;
        (*path)[i].pos[1] = (*path)[i].pos[0];
        (*path)[i].pos[2] = (*path)[i].pos[0];
        (*path)[i].pos[3] = (*path)[i].pos[0];
    }

    bool lane_priority = (*path)[0].priority;
    S_vector2 end_dir;
    for (i = 0; i < path->size(); i++)
    {
        if (i > 0 && !((*path)[i - 1].road_node & NEARNODE_FLAG))
        {
            ushort want = (*path)[i].road_node;
            S_road_crossing &cross = rn->crossings[(*path)[i - 1].road_node];
            for (k = 0; k < 4; k++)
            {
                if (cross.conns[k] == want)
                    break;
            }
            if (k < 4)
                lane_priority = cross.lanes[k].priority;
        }
        (*path)[i].priority = lane_priority;
        S_vector2 pts[2];
        int ends[2];
        if (i == 0)
        {
            ends[0] = i;
            ends[1] = i + 1;
        }
        else if (i == path->size() - 1)
        {
            ends[0] = i - 1;
            ends[1] = i;
        }
        else
        {
            ends[0] = i - 1;
            ends[1] = i + 1;
        }
        if ((*path)[i].road_node & NEARNODE_FLAG)
            (*path)[i].fixed = true;
        if (i == path->size() - 1)
        {
            ushort prev = (*path)[i - 1].road_node & NEARNODE_INDEX;
            ushort nb =
                rn->nodes[prev].conns[0] == (*path)[i].road_node ? rn->nodes[prev].conns[1] : rn->nodes[prev].conns[0];
            S_vector dd = rn->nodes[prev].pos - rn->nodes[nb & NEARNODE_INDEX].pos;
            end_dir = S_vector2(dd.x, dd.z);
        }
        for (k = 0; k < 2; k++)
        {
            const S_vector *src;
            if ((*path)[ends[k]].road_node & NEARNODE_FLAG)
                src = &rn->nodes[(*path)[ends[k]].road_node & NEARNODE_INDEX].pos;
            else
                src = &rn->crossings[(*path)[ends[k]].road_node].pos;
            S_vector p = *src;
            pts[k] = S_vector2(p.x, p.z);
        }
        S_vector2 dv = pts[1] - pts[0];
        S_vector2 n(dv.y, -dv.x);
        n.Normalize();
        S_road_lanes *lanes = (*path)[i].lanes;
        float offset = 0.0f;
        int num_lanes = 0;
        int num_type2 = 0;
        for (k = 0; k < 4; k++)
        {
            if (lanes->lane[k].type == LANE_TRAFFIC || lanes->lane[k].type == LANE_SIDE)
            {
                offset += lanes->lane[k].width * 0.5f;
                S_vector2 off = n * offset;
                (*path)[i].pos[num_lanes].x += off.x;
                (*path)[i].pos[num_lanes].z += off.y;
                (*path)[i].lane[num_lanes++] = k;
                offset += lanes->lane[k].width * 0.5f;
                if (lanes->lane[k].type == LANE_TRAFFIC)
                    num_type2++;
            }
            else
                offset += lanes->lane[k].width;
        }
        (*path)[i].cur_lane = lane_choice;
        (*path)[i].num_lanes = num_lanes;
        (*path)[i].num_type2 = num_type2;
    }
    // The crossings' lanes: each position of the node after a crossing where the line along the previous
    // direction meets the line along the next two nodes
    for (i = 0; i < path->size(); i++)
    {
        if (!(*path)[i].fixed && i < path->size() - 2)
        {
            S_vector2 v[5];
            S_vector p = (*path)[i - 1].pos[(*path)[i - 1].cur_lane];
            v[0] = S_vector2(p.x, p.z);
            v[1] = S_vector2(elems[slot]->driver->end_dir.x, elems[slot]->driver->end_dir.y);
            for (k = 0; k < (*path)[i + 1].num_lanes; k++)
            {
                p = elems[slot]->driver->path[i + 1].pos[k];
                v[2] = S_vector2(p.x, p.z);
                p = (*path)[i + 1].pos[k] - (*path)[i + 2].pos[k];
                v[3] = S_vector2(p.x, p.z);
                float angle = (float)fabs(AngleTo2(v[3], v[1]));
                if (angle < 2.65f && angle > 0.35f)
                {
                    v[4].Intersection(v[0], v[1], v[2], v[3]);
                    if (angle < 1.35f)
                    {
                        v[3] = v[2] - v[4];
                        v[3].x *= 0.55f;
                        v[3].y *= 0.55f;
                        v[1] = v[0] - v[4];
                        v[1].x *= 0.1f;
                        v[1].y *= 0.1f;
                        v[4] += v[1];
                        v[4] += v[3];
                    }
                    p.x = v[4].x;
                    p.z = v[4].y;
                    p.y = (*path)[i].pos[k].y;
                    (*path)[i].pos[k] = p;
                }
            }
            (*path)[i].fixed = true;
            break;  // 0x4acd39 marks just the first eligible crossing.
        }
    }
    elems[slot]->driver->end_dir = end_dir;
    // The semaphore of the last crossing the path reaches
    int n = path->size();
    if (n > 1)
    {
        n -= 2;
        if ((*path)[n].road_node & NEARNODE_FLAG && rn->crossings[(*path)[n + 1].road_node].semaphore)
        {
            int j;
            for (j = v_bridges.size(); j--;)
            {
                if (v_bridges[j].node == (*path)[n + 1].road_node)
                    break;
            }
            if (j < 0)
            {
                // At 0x4ace1c Z is stored as a float while X stays on the FPU.
                float dx = (*path)[n].pos[0].x - (*path)[n + 1].pos[0].x;
                float dz = (*path)[n].pos[0].z - (*path)[n + 1].pos[0].z;
                float abs_dx = (float)fabs(dx);
                if (abs_dx > (float)fabs(dz))
                    (*path)[n].semaphore_phase = &act_mission->GetGame()->semaphore_phase_x;
                else
                    (*path)[n].semaphore_phase = &act_mission->GetGame()->semaphore_phase_z;
            }
            else
                (*path)[n].semaphore_phase = &((C_bridge *)v_bridges[j].bridge)->phase;
        }
    }
    // Each lane's distance from the previous node's position on it
    for (i = 0; i < path->size() - 1; i++)
    {
        for (k = (*path)[i + 1].num_lanes; k--;)
            (*path)[i + 1].distance[k] = ((*path)[i].pos[k] - (*path)[i + 1].pos[k]).Magnitude();
    }
}

// Pick the next free car of this model and enforce the limits for police and gangsters.
inline bool C_traffic_car::ChoosePooledCar(int slot)
{
    int k;
    for (;;)
    {
        int cnt = pool_sizes[name_order[name_order_index]];
        for (k = cnt; k--;)
        {
            if (!pools[name_order[name_order_index]][k].picked &&
                !pools[name_order[name_order_index]][k].active)
                break;
        }
        if (k < 0)
        {
            while (cnt--)
                pools[name_order[name_order_index]][cnt].picked = 0;
            for (k = pool_sizes[name_order[name_order_index]]; k--;)
            {
                if (!pools[name_order[name_order_index]][k].active)
                    break;
            }
            if (k < 0)
            {
                name_order_index++;
                if (name_order_index >= TRAFFIC_NAME_ORDER_SIZE)
                    name_order_index = 0;
                continue;
            }
        }
        break;
    }
    elems[slot] = &pools[name_order[name_order_index]][k];
    name_order_index++;
    if (name_order_index >= TRAFFIC_NAME_ORDER_SIZE)
        name_order_index = 0;
    if (elems[slot]->police && num_active + chlupac_count >= num_elems)
    {
        elems[slot] = NULL;
        return false;
    }
    if (elems[slot]->mafia && num_active + mafian_count >= num_elems)
    {
        elems[slot] = NULL;
        return false;
    }
    return true;
}

// Activate a traffic car from the external list or the pool, then set up its path and place it on the road.
// When the car cannot find a route, free its slot and return false.
// FUNCTION: GAME 0x4ab910
bool C_traffic_car::ActivateElems(bool update, int index)
{
    if (num_active >= num_elems)
        return true;
    int slot;
    for (slot = 0; slot < num_elems; slot++)
    {
        if (!elems[slot])
            break;
    }
    if (slot == num_elems)
        return true;
    if (index < 0)
    {
        int ext = -1;
        if (v_elems_external.size())
        {
            int i;
            for (i = 0; i < v_elems_external.size(); i++)
            {
                if (!v_elems_external[i]->active)
                    break;
            }
            if (i < v_elems_external.size() && i >= 0)
                ext = i;
        }
        if (ext >= 0)
        {
            elems[slot] = v_elems_external[ext];
            index = 0;
            v_elems_external.erase(v_elems_external.begin() + ext);
        }
        else if (!ChoosePooledCar(slot))
            return true;
    }
    else
        slot = index;
    {
        // The reference to the slot and the copy of it keep the original's registers
        S_ELEMENT *&el = elems[slot];
        S_ELEMENT *e = el;
        if ((e->active && index < 0) || !e->frame)
        {
            el = NULL;
            return true;
        }
    }
    reach = rnd() * (reach_max - reach_min) + reach_min;
    ushort node;
    ushort crossing;
    bool ok = true;
    if (index < 0)
        ok = GetNewPosInfo(node, crossing);
    else
    {
        node = roads->GetNearNode(elems[slot]->car->GetPos()) | NEARNODE_FLAG;
        crossing = roads->GetNodes()[node & NEARNODE_INDEX].conns[0];
        if (!(crossing & NEARNODE_FLAG))
            crossing = roads->GetNodes()[node & NEARNODE_INDEX].conns[1];
    }
    if (ok)
    {
        bool swapped = false;
        if (index < 0)
        {
            if (rnd() > 0.65f)
            {
                ushort t = node;
                node = crossing;
                crossing = t;
                swapped = true;
            }
        }
        S_vector pa, pb, pos, dir;
        pa = roads->GetNodes()[node & NEARNODE_INDEX].pos;
        pb = roads->GetNodes()[crossing & NEARNODE_INDEX].pos;
        dir = pa - pb;
        if (index >= 0)
        {
            S_vector cd = elems[slot]->car->GetDir();
            if (dir.z * cd.z + dir.y * cd.y + cd.x * dir.x < 0.0f)
            {
                ushort t = node;
                node = crossing;
                crossing = t;
                dir = -dir;
            }
        }
        dir.NormalizeStepwise();
        elems[slot]->driver->GetPath().clear();
        elems[slot]->driver->next_node = 1;
        elems[slot]->driver->path_ending = false;
        if (!roads->NPC_FindPathFromNodeToCross(crossing & NEARNODE_INDEX, dir, &elems[slot]->driver->GetPath()))
        {
            if (elems[slot]->external)
                DeactivateElem(slot, false);
            elems[slot] = NULL;
            return false;
        }
        int num = 0;
        {
            S_road_lanes *rl = elems[slot]->driver->GetPath()[0].lanes;
            int c;
            for (c = 0; c < 4; c++)
            {
                if (rl->lane[c].type == LANE_TRAFFIC)
                    num++;
            }
        }
        if (!num)
        {
            if (elems[slot]->external)
                DeactivateElem(slot, false);
            elems[slot] = NULL;
            return false;
        }
        int lane_choice = rand() % num;
        if (elems[slot]->driver->GetPath()[elems[slot]->driver->GetPath().size() - 1].road_node ==
            roads->GetNodes()[node & NEARNODE_INDEX].cross0)
            node = roads->GetNodes()[node & NEARNODE_INDEX].cross1;
        else
            node = roads->GetNodes()[node & NEARNODE_INDEX].cross0;
        if (node == NEARNODE_NONE)
        {
            if (elems[slot]->external)
                DeactivateElem(slot, false);
            elems[slot] = NULL;
            return false;
        }
        int lk;
        for (lk = 0; lk < 4; lk++)
        {
            if (roads->crossings[node].lanes[lk].cross ==
                elems[slot]->driver->path[elems[slot]->driver->path.size() - 1].road_node)
                break;
        }
        if (index < 0 && roads->crossings[node].lanes[lk].count >= roads->crossings[node].lanes[lk].capacity)
        {
            if (elems[slot]->external)
                DeactivateElem(slot, false);
            elems[slot] = NULL;
            return false;
        }
        elems[slot]->driver->road_conn = lk;
        elems[slot]->driver->road_crossing = node;
        elems[slot]->driver->path[0].priority = roads->crossings[node].lanes[lk].priority;
        std::vector<S_car_node> *path = &elems[slot]->driver->path;
        if (path)
        {
            C_roads *rn = act_mission->GetRoads();
            SetupLanes(path, rn, slot, lane_choice);
        }
        // Then the lane the car takes at the last crossing (the car isn't counted on its road yet), its place on the path
        // (a new car: the first point of the path, out of the camera's sight), the railway, the chases and the bridges,
        // then the car's setup
        PrepareNextDir(slot, false);
        {
            // Every node of the path drives on the lane of the last but one
            unsigned char lane0 = elems[slot]->driver->path[elems[slot]->driver->path.size() - 2].cur_lane;
            for (uint k = elems[slot]->driver->path.size() - 2; k != 0; k--)
                elems[slot]->driver->path[k - 1].cur_lane = lane0;
            S_vector segment[2];
            segment[0] = elems[slot]->driver->path[0].pos[lane0];
            segment[1] = elems[slot]->driver->path[1].pos[lane0];
            // Keep the segment separate so VC6 uses the unrounded reciprocal for X (0x4adf99).
            S_vector diff = segment[1] - segment[0];
            dir = S_vector(diff.x, diff.y, diff.z);
            if (index < 0)
            {
                // A new car: a place along the first stretch of the path in sight of the camera, and not in anything
                // Both unit vectors sum the squared components in X, Y, Z order.
                S_vector back = dir;
                back.NormalizeStepwise();
                S_vector front = elems[slot]->car->ai_point_front;
                pb = elems[slot]->car->ai_point_back;
                back *= -front.z;
                float total = 0.0f;
                for (uint k = 2; k < elems[slot]->driver->path.size() - 1; k++)
                    total += elems[slot]->driver->path[k].distance[lane0];
                float len = dir.MagnitudeXYZ();
                if (len + total > 5.0f)
                {
                    dir.NormalizeStepwise();
                    float step = len * 0.1f;
                    float t;
                    for (t = 0.0f; t < len; t += step)
                    {
                        if (swapped)
                            pos = segment[1] - dir * t + back;
                        else
                            pos = segment[0] + dir * t + back;
                        // Round each step before checking visibility at the same precision as the original.
                        if (IsInReach(pos, reach))
                            break;
                    }
                    // A negative index means every car in the list was checked without an obstruction.
                    int k;
                    if (t > len)
                        k = 0;
                    else
                    {
                        float rest_len = (pos - segment[1]).Magnitude();
                        if (total + rest_len < front.z + 3.0f)
                            k = 0;
                        else
                        {
                            // Another car of the traffic near the place
                            float clear = front.z > -pb.z ? front.z : -pb.z;
                            clear += 5.0f;
                            float clear_2 = clear * clear;
                            for (k = v_elems.size(); k-- != 0;)
                            {
                                if (v_elems[k]->active && v_elems[k]->frame)
                                {
                                    S_vector off = pos - v_elems[k]->frame->GetPos();
                                    if (off.Magnitude2ZYX() <= clear_2)
                                    {
                                        S_vector local;
                                        // The update and cached paths each transform the point (0x4ae5da, 0x4ae613).
                                        if (update)
                                        {
                                            S_vector point = pos * v_elems[k]->car->GetInvModelMatrix(true);
                                            local = point;
                                        }
                                        else
                                            local = pos * v_elems[k]->car->GetInvModelMatrix(false);
                                        if ((local.x < 3.0f && local.x > -2.0f) || (local.z < 7.0f && local.z > -7.0f))
                                            break;
                                    }
                                }
                            }
                        }
                    }
                    if (k >= 0)
                    {
                        if (elems[slot]->external)
                            DeactivateElem(slot, false);
                        elems[slot] = NULL;
                        return false;
                    }
                    {
                        // The railway's vehicles, the chases' cars and the bridges
                        std::vector<C_railway *> rails = C_railway::rlws;
                        int k;
                        for (k = rails.size(); k-- != 0;)
                        {
                            S_vector off = pos - rails[k]->GetPos();
                            if (off.Magnitude2ZYX() < 49.0f)
                                break;
                        }
                        if (k >= 0)
                        {
                            if (elems[slot]->external)
                                DeactivateElem(slot, false);
                            elems[slot] = NULL;
                            return false;
                        }
                        C_game *game = act_mission->GetGame();
                        for (k = game->sledovacka.elements.size(); k-- != 0;)
                        {
                            S_vector chase = game->sledovacka.elements[k].car->GetPos();
                            S_vector off;
                            off.z = pos.z - chase.z;
                            off.y = pos.y - chase.y;
                            off.x = pos.x - chase.x;
                            if (off.Magnitude2() < 49.0f)
                                break;
                        }
                        if (k >= 0)
                        {
                            if (elems[slot]->external)
                                DeactivateElem(slot, false);
                            elems[slot] = NULL;
                            return false;
                        }
                        for (k = v_bridges.size(); k-- != 0;)
                        {
                            if (((C_bridge *)v_bridges[k].bridge)->GetState())
                            {
                                if (v_bridges[k].node ==
                                        roads->nodes[elems[slot]->driver->path[0].road_node & NEARNODE_INDEX].cross0 ||
                                    v_bridges[k].node ==
                                        roads->nodes[elems[slot]->driver->path[0].road_node & NEARNODE_INDEX].cross1)
                                {
                                    // VC6 takes the first point before GetWorldPos and reads the path again afterwards.
                                    S_vector to_bridge =
                                        v_bridges[k].bridge->GetWorldPos() - elems[slot]->driver->path[0].pos[0];
                                    C_driver *driver = elems[slot]->driver;
                                    S_vector along = driver->path[1].pos[0] - driver->path.begin()[0].pos[0];
                                    if (to_bridge.Dot(along) < 0.0f)
                                    {
                                        if (elems[slot]->external)
                                            DeactivateElem(slot, false);
                                        elems[slot] = NULL;
                                        return false;
                                    }
                                }
                            }
                        }
                    }
                }
                else
                {
                    if (elems[slot]->external)
                        DeactivateElem(slot, false);
                    elems[slot] = NULL;
                    return false;
                }
            }
            // The car comes alive
            elems[slot]->active = true;
            uint driver_flags = elems[slot]->driver->state & (DRIVER_STATE_TURN_LEFT | DRIVER_STATE_TURN_RIGHT);
            elems[slot]->picked = 1;
            elems[slot]->frame->SetOn(true);
            if (index < 0)
            {
                num_active++;
                I3D_frame *frm = elems[slot]->frame;
                frm->SetPos(pos);
                frm->SetDir(dir, 0.0f);
                I3D_frame *fr = elems[slot]->frame;
                act_mission->scene->SetFrameSectorPos(fr, fr->GetWorldPos());
                elems[slot]->frame->Update();
            }
            if (!elems[slot]->external)
            {
                if (index < 0)
                {
                    elems[slot]->car->DeactivateCar(0);
                    elems[slot]->car->Reset(8.0f, true);
                }
            }
            else
            {
                // The external car uses the single-element overload (0x4aec9c).
                std::vector<S_ELEMENT *>::iterator tail = v_elems.end();
                S_ELEMENT *&selected = elems[slot];
#if defined(_MSC_VER) && _MSC_VER == 1200
#pragma inline_depth(0)
#endif
                v_elems.insert(tail, selected);
#if defined(_MSC_VER) && _MSC_VER == 1200
#pragma inline_depth()
#endif
                num_active++;
            }
            elems[slot]->car->SetDriver(true);
            elems[slot]->car->SetEngineOn(true, true);
            if (!elems[slot]->external)
            {
                elems[slot]->car->SetOwner(NULL, 0, 0.0f);
                elems[slot]->car->SetDriver(true);
            }
            elems[slot]->car->SetEnterProtect(false);
            if (index < 0)
            {
                if (!elems[slot]->police && !elems[slot]->mafia)
                    elems[slot]->passenger_model = NULL;
                elems[slot]->getting_in = false;
            }
            elems[slot]->driver->speed_factor_period = (float)(rand() % 8000 + 3000);
            elems[slot]->driver->Reset();
            if (elems[slot]->driver->road_conn < 4)
                roads->crossings[elems[slot]->driver->road_crossing].lanes[elems[slot]->driver->road_conn].count++;
            {
                std::vector<S_car_node> &np = elems[slot]->driver->path;
                roads->crossings[np[np.size() - 1].road_node].lanes[elems[slot]->driver->end_conn].count++;
            }
            elems[slot]->driver->state |= driver_flags >> 16;
            if (index < 0)
            {
                // The second insertion uses the three-argument overload at 0x4aee84.
                std::vector<S_ELEMENT *>::iterator tail = v_elems.end();
                S_ELEMENT *&selected = elems[slot];
#if defined(_MSC_VER) && _MSC_VER == 1200
#pragma inline_depth(0)
#endif
                v_elems.insert(tail, 1, selected);
#if defined(_MSC_VER) && _MSC_VER == 1200
#pragma inline_depth()
#endif
                C_game *game = act_mission->GetGame();
                C_car *car = elems[slot]->car;
                game->AddFrameForShadow(elems[slot]->frame, (E_shadow_type)1, (E_shadow_type)4, car->shadow_frame,
                    (char *)mafiaCarDatabase.GetShadowByModel(car->model_name));
                if (elems[slot]->driver_model)
                {
                    elems[slot]->driver_model->SetOn(true);
                    elems[slot]->driver_model->Update();
                }
                elems[slot]->door_anim_on = false;
                elems[slot]->driver_out = false;
                elems[slot]->car->OpenDoor(0, 0.0f, false);
                act_mission->GetGame()->AddDriverMan(elems[slot]->driver_model, elems[slot]->car, 0, false);
                elems[slot]->car->analog_steer = true;
                elems[slot]->car->analog_power = true;
                elems[slot]->car->analog_brake = true;
                elems[slot]->car->analog_clutch = true;
                elems[slot]->car->SetSteer(0.0f);
            }
            elems[slot]->car->must_steal = true;
            elems[slot]->car->SetUnbreakable(VEHDETAIL_SLAIF | VEHDETAIL_PROJECTOR_LIGHTS);
            elems[slot]->driver->SetStopNode(-1);
            if (act_mission->GetGame()->night_mission)
            {
                elems[slot]->car->lights |= VLIGHT_MAIN;
                if (elems[slot]->car->wake_up)
                    elems[slot]->car->wake_up(elems[slot]->car->callback_context);
            }
            elems[slot]->car->SetSeatMass(0, 10.0f);
            if (elems[slot]->passenger_model)
                elems[slot]->car->SetSeatMass(1, 10.0f);
            elems[slot]->car->entry_pos = S_vector(0.0f, -900000.0f, 0.0f);
            S_CARINIT init;
            elems[slot]->car->GetInit(&init);
            init.steer_speed_slow = 160.0f;
            init.steer_speed_fast = 160.0f;
            init.steer_back_speed_slow = 260.0f;
            init.steer_back_speed_fast = 260.0f;
            init.brake_pct_left[0] = 90.0f;
            init.brake_pct_right[0] = 90.0f;
            init.stability_control = true;
            elems[slot]->car->InitCar(&init, 0);
            elems[slot]->car->SetDynamicCollsOn(true, elems[slot]->car->GetUpperCollOn());
            elems[slot]->car->SetFuel(elems[slot]->car->GetTankSize());
        }
    }
    else
        elems[slot] = NULL;
    return true;
}

// Whether a position is within a traffic car's reach of the camera: its distance is below the radius, which shrinks
// to 0.7 of it towards the heading's opposite (the names are ours)
inline bool C_traffic_car::IsInReach(const S_vector &pos, float radius)
{
    S_vector diff = pos - cam_pos;
    float dist = diff.Magnitude();
    float angle = cam_dir.AngleTo(diff);
    // The factor is a float (its 0.7f stays a float constant) and the compare is made in double
    return radius * (angle < 1.571f ? (float)((1.0f - sin(angle)) * 0.3f + 0.7f) : 0.7f) > (double)dist;
}

// PS2's FindNodesIndex, which the PC inlines into GetNewPosInfo (no copy of its own)
inline bool C_traffic_car::FindNodesIndex(ushort &node, ushort &crossing, int &dir)
{
    node = roads->GetCrossings()[crossing].conns[dir];
    if (node == NEARNODE_NONE)
        return false;
    int second = roads->GetNodes()[node & NEARNODE_INDEX].conns[0] == crossing;
    crossing = node;
    node = roads->GetNodes()[crossing & NEARNODE_INDEX].conns[second];
    for (;;)
    {
        if (IsInReach(roads->GetNodes()[node & NEARNODE_INDEX].pos, reach))
            return true;
        if (IsInReach(roads->GetNodes()[crossing & NEARNODE_INDEX].pos, reach))
            return true;
        ushort first = roads->GetNodes()[node & NEARNODE_INDEX].conns[0];
        if (!(first & NEARNODE_FLAG) || !(roads->GetNodes()[node & NEARNODE_INDEX].conns[1] & NEARNODE_FLAG))
            return false;
        if (first == crossing)
        {
            crossing = node;
            node = roads->GetNodes()[node & NEARNODE_INDEX].conns[1];
        }
        else
        {
            crossing = node;
            node = roads->GetNodes()[node & NEARNODE_INDEX].conns[0];
        }
    }
}

// Where the traffic car's heading takes it: the node nearest to the camera, the crossing at the end of its road the
// heading points to and, past it, the node and crossing the car comes to next, false for none (PS2 name and parameters;
// PS2's returns void). FindNodesIndex (PS2's) is inlined.
// FUNCTION: GAME 0x4af1c0
bool C_traffic_car::GetNewPosInfo(ushort &node, ushort &crossing)
{
    ushort near_node = roads->GetNearNode(cam_pos) & NEARNODE_INDEX;
    // The three vectors are one array (a frame slot of their own, and stores to it end the loads of roads->nodes)
    S_vector v[3];
    v[2] = roads->GetNodes()[near_node].pos;
    if (roads->GetNodes()[near_node].cross0 == NEARNODE_NONE)
        return false;
    v[0] = roads->GetCrossings()[roads->GetNodes()[near_node].cross0].pos;
    v[0] -= v[2];
    if (roads->GetNodes()[near_node].cross1 == NEARNODE_NONE)
        return false;
    v[1] = roads->GetCrossings()[roads->GetNodes()[near_node].cross1].pos;
    v[1] -= v[2];
    ushort cross;
    if (cam_dir.AngleTo(v[0]) < cam_dir.AngleTo(v[1]))
        cross = roads->GetNodes()[near_node].cross0;
    else
        cross = roads->GetNodes()[near_node].cross1;
    int dir;
    if (IsInReach(roads->GetCrossings()[cross].pos, reach))
    {
        if (!FindLastCrossing(cross, dir))
            return false;
    }
    else
    {
        if (roads->GetNodes()[near_node].cross0 == cross)
            node = roads->GetNodes()[near_node].cross1;
        else
            node = roads->GetNodes()[near_node].cross0;
        int i = 4;
        while (i--)
            if (roads->GetCrossings()[cross].lanes[i].cross == node)
                break;
        dir = i;
    }
    if (dir < 0 || dir > 3)
        return false;
    crossing = cross;
    return FindNodesIndex(node, crossing, dir);
}

// This copy of IsInReach adds X and Z first at 0x4afb44. The order can
// change which crossing is just outside the camera radius.
static __forceinline bool CrossingInReach(const S_vector &pos, float radius, const S_vector &cam_pos,
    const S_vector &cam_dir)
{
    S_vector diff = pos - cam_pos;
    float dist = diff.MagnitudeXZY();
    float angle = cam_dir.AngleTo(diff);
    return radius * (angle < 1.571f ? (float)((1.0f - sin(angle)) * 0.3f + 0.7f) : 0.7f) > (double)dist;
}

// Walks the road web from a crossing away from the heading, one crossing at a time, until it is out of reach of the
// camera: crossing becomes the last one and dir the road it was entered by, false for none (PS2 name and parameters;
// PS2's returns void and counts 300 turns)
// FUNCTION: GAME 0x4af6a0
bool C_traffic_car::FindLastCrossing(ushort &crossing, int &dir)
{
    std::vector<ushort> visited;
    // insert, not push_back: the original has only insert's copies (push_back adds more)
    visited.insert(visited.end(), crossing);
    ushort cand_cross[4];
    // The fourth candidate overwrites pos after its last read. A new pos is
    // assigned below before the distance check and the next iteration.
    S_vector cand[4];
    S_vector &pos = cand[3];
    pos = roads->GetCrossings()[crossing].pos;
    for (;;)
    {
        float best_angle = 3.14159f;
        float second_angle = 3.14159f;
        int n = 0;
        ushort c;
        if ((c = roads->GetCrossings()[crossing].lanes[0].cross) != NEARNODE_NONE)
        {
            cand[n] = roads->GetCrossings()[c].pos - pos;
            cand_cross[n] = c;
            n++;
        }
        if ((c = roads->GetCrossings()[crossing].lanes[1].cross) != NEARNODE_NONE)
        {
            cand[n] = roads->GetCrossings()[c].pos - pos;
            cand_cross[n] = c;
            n++;
        }
        if ((c = roads->GetCrossings()[crossing].lanes[2].cross) != NEARNODE_NONE)
        {
            cand[n] = roads->GetCrossings()[c].pos - pos;
            cand_cross[n] = c;
            n++;
        }
        if ((c = roads->GetCrossings()[crossing].lanes[3].cross) != NEARNODE_NONE)
        {
            cand[n] = roads->GetCrossings()[c].pos - pos;
            cand_cross[n] = c;
            n++;
        }
        if (n == 0)
            return false;
        int first_dir = -1;
        int second_dir = -1;
        // Keep the four crossing IDs at the original stack offset for the visited checks.
        const ushort *const &ids = cand_cross;
        int i = n;
        do
        {
            --i;
            float angle = cand[i].AngleTo(cam_dir);
            int j;
            if (angle < best_angle)
            {
                for (j = (int)visited.size(); j--;)
                    if (visited[j] == ids[i])
                        break;
                if (j >= 0)
                    continue;
                second_dir = first_dir;
                first_dir = i;
                best_angle = angle;
            }
            else if (angle < second_angle)
            {
                for (j = (int)visited.size(); j--;)
                    if (visited[j] == ids[i])
                        break;
                if (j >= 0)
                    continue;
                second_dir = i;
                second_angle = angle;
            }
        } while (i);
        if (first_dir < 0)
            return false;
        if (second_dir >= 0 && rnd() > 0.65f)
            first_dir = second_dir;
        ushort old = crossing;
        ushort next = cand_cross[first_dir];
        // The original stores the lane inside the matching iteration (0x4afa8b je -> 0x4afaaa store)
        // and leaves dir untouched on the no-match return.
        int lane;
        for (lane = 4; lane--; )
            if (roads->GetCrossings()[next].lanes[lane].cross == old)
            {
                dir = lane;
                break;
            }
        if (lane < 0)
            return false;
        crossing = next;
        visited.insert(visited.end(), crossing);
        pos = roads->GetCrossings()[crossing].pos;
        if (!CrossingInReach(pos, reach, cam_pos, cam_dir))
            return true;
    }
}
// GLOBAL: GAME 0x63d87c
static int effects_level;

// The distance to the camera of an element's car at pos: the element's camera distance, and the element goes when it is
// farther than the view angle allows (the remove_dist distance, 0.7 to 1.0 of it by the angle to the camera's
// direction). AI's, in the driving branch and the arriving one (the name is a guess).
inline bool C_traffic_car::CheckCameraDistance(int index, const S_vector &pos)
{
    // The driving check calls S_vector's constructor and Magnitude (0x4b0904 and 0x4b0910).
    // The arrival check inlines both, adding the squared Z and Y components first.
    float max_dist = remove_dist;
    S_vector d = pos - cam_pos;
    float dist = d.Magnitude();
    if (index > -1)
        elems[index]->camera_dist = dist;
    float angle = cam_dir.AngleTo(d);
    float factor;
    if (angle < 1.571f)
        factor = (1.0 - sin(angle)) * 0.3f + 0.7f;
    else
        factor = 0.7f;
    // The negated compare is the original's (its x87 test)
    if (!(dist < max_dist * factor))
    {
        DeactivateElem(index, false);
        return false;
    }
    return true;
}

// A driver's path recomputed after AI cut it: the speed, position and lanes of every node, the crossings' lanes, the
// last crossing's semaphore and the distances, as C_sledovacka::RecompilePath does for the chases (the name is ours).
// A function of its own, as the original's AI calls size(), the S_vector and S_vector2 operators and Magnitude out of
// line in it. Not the same helper as ActivateElems' SetupLanes (see there).
inline void C_traffic_car::RecompilePath(int slot)
{
    int lane = elems[slot]->driver->GetEndLane();
    std::vector<S_car_node> *path = &elems[slot]->driver->path;
    if (path)
    {
        C_roads *network = act_mission->GetRoads();
        bool found = false;
        int n;
        for (n = 0; n < path->size(); n++)
        {
            ushort rn = (*path)[n].road_node;
            if (!(rn & NEARNODE_FLAG))
                found = true;
            else if (!found)
                continue;
            if (rn & NEARNODE_FLAG)
                (*path)[n].speed = network->nodes[rn & NEARNODE_INDEX].speed;
            else
                (*path)[n].speed = network->crossings[rn].speed;
            if ((*path)[n].road_node & NEARNODE_FLAG)
                (*path)[n].reach_radius = 1.5f;
            else
                (*path)[n].reach_radius = 3.5f;
            (*path)[n].pos[0] = network->GetPos((*path)[n].road_node);
            (*path)[n].pos[1] = (*path)[n].pos[0];
            (*path)[n].pos[2] = (*path)[n].pos[0];
            (*path)[n].pos[3] = (*path)[n].pos[0];
        }
        S_vector2 heading;
        found = false;
        int first_cross = 0;
        bool lane_flag = (*path)[0].priority;
        for (n = 0; n < path->size(); n++)
        {
            if (!((*path)[n].road_node & NEARNODE_FLAG))
            {
                if (!found)
                    first_cross = n;
                found = true;
            }
            else if (!found)
                continue;
            if (n > 0 && !((*path)[n - 1].road_node & NEARNODE_FLAG))
            {
                ushort to = (*path)[n].road_node;
                S_road_crossing &cross = network->crossings[(*path)[n - 1].road_node];
                int k;
                for (k = 0; k < 4; k++)
                {
                    if (cross.conns[k] == to)
                        break;
                }
                if (k < 4)
                    lane_flag = cross.lanes[k].priority;
            }
            (*path)[n].priority = lane_flag;
            int ends[2];
            if (n == first_cross)
            {
                ends[0] = n;
                ends[1] = n + 1;
                if ((*path)[n].road_node & NEARNODE_FLAG)
                    (*path)[n].fixed = true;
            }
            else
            {
                if (n == path->size() - 1)
                {
                    ends[1] = n;
                    ends[0] = n - 1;
                }
                else
                {
                    ends[1] = n + 1;
                    ends[0] = n - 1;
                }
                if ((*path)[n].road_node & NEARNODE_FLAG)
                    (*path)[n].fixed = true;
            }
            if (n == path->size() - 1)
            {
                ushort prev = (*path)[n - 1].road_node & NEARNODE_INDEX;
                ushort nb =
                    network->nodes[prev].conns[0] == (*path)[n].road_node ?
                    network->nodes[prev].conns[1] : network->nodes[prev].conns[0];
                S_vector d = network->nodes[prev].pos - network->nodes[nb & NEARNODE_INDEX].pos;
                heading = S_vector2(d.x, d.z);
            }
            // AI constructs both endpoints and looks up their positions inline.
            S_vector2 pts[2] = {S_vector2(), S_vector2()};
            int k;
            for (k = 0; k < 2; k++)
            {
                ushort idx = (*path)[ends[k]].road_node;
                const S_vector &p = (idx & NEARNODE_FLAG) ?
                    network->nodes[idx & NEARNODE_INDEX].pos : network->crossings[idx].pos;
                pts[k] = S_vector2(p.x, p.z);
            }
            S_vector2 dir;
            dir = pts[1] - pts[0];
            S_vector2 nrm(dir.y, -dir.x);
            nrm.Normalize();
            S_road_lanes *lanes = (*path)[n].lanes;
            float offset = 0.0f;
            int num = 0;
            int num2 = 0;
            for (k = 0; k < 4; k++)
            {
                if (lanes->lane[k].type == LANE_TRAFFIC || lanes->lane[k].type == LANE_SIDE)
                {
                    // Round the centre at the scale call, then add the second half for the next lane.
                    offset += lanes->lane[k].width * 0.5f;
                    S_vector2 off = nrm * offset;
                    (*path)[n].pos[num].x += off.x;
                    (*path)[n].pos[num].z += off.y;
                    (*path)[n].lane[num++] = k;
                    offset += lanes->lane[k].width * 0.5f;
                    if (lanes->lane[k].type == LANE_TRAFFIC)
                        num2++;
                }
                else
                    offset += lanes->lane[k].width;
            }
            (*path)[n].cur_lane = lane;
            (*path)[n].num_lanes = num;
            (*path)[n].num_type2 = num2;
        }
        for (n = 0; n < path->size(); n++)
        {
            if (!(*path)[n].fixed && n < path->size() - 2)
            {
                S_vector2 v[5];
                S_vector p =
                    elems[slot]->driver->path[n - 1].pos[elems[slot]->driver->path[n - 1].cur_lane];
                v[0] = S_vector2(p.x, p.z);
                // The two words of the saved heading are copied directly at 0x4b28d5.
                v[1] = S_vector2(elems[slot]->driver->end_dir);
                for (int k = 0; k < elems[slot]->driver->path[n + 1].num_lanes; k++)
                {
                    p = elems[slot]->driver->path[n + 1].pos[k];
                    v[2] = S_vector2(p.x, p.z);
                    p = (*path)[n + 1].pos[k] - (*path)[n + 2].pos[k];
                    v[3] = S_vector2(p.x, p.z);
                    float angle = (float)fabs(AngleTo2(v[3], v[1]));
                    if (angle < 2.65f && angle > 0.35f)
                    {
                        v[4].Intersection(v[0], v[1], v[2], v[3]);
                        if (angle < 1.35f)
                        {
                            v[3] = v[2] - v[4];
                            v[3].x *= 0.55f;
                            v[3].y *= 0.55f;
                            v[1] = v[0] - v[4];
                            v[1].x *= 0.1f;
                            v[1].y *= 0.1f;
                            v[4] += v[1];
                            v[4] += v[3];
                        }
                        p.x = v[4].x;
                        p.z = v[4].y;
                        p.y = (*path)[n].pos[k].y;
                        (*path)[n].pos[k] = p;
                    }
                }
                (*path)[n].fixed = true;
                break;  // 0x4b2ba1 marks just the first eligible crossing.
            }
        }
        elems[slot]->driver->end_dir = heading;
        int j = path->size();
        if (j > 1)
        {
            j -= 2;
            if ((*path)[j].road_node & NEARNODE_FLAG &&
                network->crossings[(*path)[j + 1].road_node].semaphore)
            {
                int b;
                for (b = C_traffic_car::v_bridges.size(); b--;)
                {
                    if (C_traffic_car::v_bridges[b].node == (*path)[j + 1].road_node)
                        break;
                }
                if (b < 0)
                {
                    S_vector2 dist((*path)[j].pos[0].x - (*path)[j + 1].pos[0].x,
                        (*path)[j].pos[0].z - (*path)[j + 1].pos[0].z);
                    dist.x = (float)fabs(dist.x);
                    dist.y = (float)fabs(dist.y);
                    if (dist.x > dist.y)
                        (*path)[j].semaphore_phase = &act_mission->GetGame()->semaphore_phase_x;
                    else
                        (*path)[j].semaphore_phase = &act_mission->GetGame()->semaphore_phase_z;
                }
                else
                    (*path)[j].semaphore_phase = &((C_bridge *)C_traffic_car::v_bridges[b].bridge)->phase;
            }
        }
        for (n = 0; n < path->size() - 1; n++)
        {
            for (int k = (*path)[n + 1].num_lanes; k--;)
                (*path)[n + 1].distance[k] = ((*path)[n].pos[k] - (*path)[n + 1].pos[k]).Magnitude();
        }
    }
}

// The crossings an element's car holds on its path (the name is ours): it locks those from the node before its next
// one to its tolerance node (and the crossing a last road node leads into, where it has the right of way there and
// the semaphore lets it go) and gives back the locks it no longer needs; a car that stands gives them all back but on a
// road with the right of way. An inline function of its own: AI calls the inline functions in it out of line (size(),
// ClearBlocking, clear()'s erase, erase), where its code around inlines the same ones.
inline void C_traffic_car::UpdateLockCrosses(int i, S_ELEMENT *elem, C_driver *drv)
{
    int next = drv->next_node;
    int first = next - 1;
    int last = drv->GetToleranceNode();
    std::vector<S_car_node> &path = drv->path;
    ushort locks[6];
    int count;
    int idx;
    if (first < 0)
        first = 0;
    if (first > path.size() - 1)
        return;
    if (last > path.size() - 1)
        return;
    if (last < first)
        return;
    int limit = last;
    if (elem->car->GetSpeed() < 0.5f && path.size() > last + 1)
        limit = last + 1;
    if (drv->max_speed < 0.001f)
    {
        int lane = 4;
        int num_cross;
        if (path[first].priority)
        {
            for (; next <= limit; next++)
            {
                if (!(path[next].road_node & NEARNODE_FLAG))
                {
                    S_road_crossing *cr = &roads->crossings[path[next].road_node];
                    if (path.size() == next + 1)
                        lane = drv->end_conn;
                    else
                    {
                        for (lane = 4; lane--;)
                        {
                            if (cr->conns[lane] == path[next + 1].road_node)
                                break;
                        }
                        if (lane < 0)
                            lane = 4;
                    }
                    if (lane < 4 && lane >= 0)
                    {
                        if (next > path.size() - 1)
                            return;
                        if (cr->lanes[lane].priority)
                        {
                            int e;
                            for (e = 4; e--;)
                            {
                                if (cr->lanes[e].cross != NEARNODE_NONE)
                                    break;
                            }
                            int in;
                            for (in = 4; in--;)
                            {
                                if (cr->conns[in] == path[next - 1].road_node)
                                    break;
                            }
                            if (e == 2)
                            {
                                int nx = in + 1;
                                if (nx > e)
                                    nx = 0;
                                if (nx == lane)
                                {
                                    int p = in - 1;
                                    if (p < 0)
                                        p = 2;
                                    num_cross = roads->crossings.size();
                                    if (cr->lanes[p].cross >= num_cross)
                                        return;
                                    S_road_crossing *cr2 = &roads->crossings[cr->lanes[p].cross];
                                    int a;
                                    for (a = 0; a < 4; a++)
                                    {
                                        if (cr2->lanes[a].cross == path[next].road_node)
                                            break;
                                    }
                                    if (!cr2->lanes[a].priority)
                                        lane = 4;
                                    else if (fabs(cr->lanes[lane].angle - PI) < 0.35f)
                                        lane = 4;
                                    else
                                        lane = 0;
                                }
                                else
                                {
                                    int q = in + 1;
                                    if (q > 2)
                                        q = 0;
                                    num_cross = roads->crossings.size();
                                    if (cr->lanes[q].cross >= num_cross)
                                        return;
                                    S_road_crossing *cr2 = &roads->crossings[cr->lanes[q].cross];
                                    int a;
                                    for (a = 0; a < 4; a++)
                                    {
                                        if (cr2->lanes[a].cross == path[next].road_node)
                                            break;
                                    }
                                    if (!cr2->lanes[a].priority)
                                        lane = 4;
                                    else if (fabs(cr->lanes[q].angle + cr->lanes[lane].angle - PI) < 0.35f)
                                        lane = 4;
                                    else
                                        lane = 0;
                                }
                            }
                            else if (e == 3)
                            {
                                int others[2];
                                int *po = others;
                                int r = in + 1;
                                if (r > e)
                                    r = 0;
                                while (r != in)
                                {
                                    if (r != lane)
                                        *po++ = r;
                                    r++;
                                    if (r > 3)
                                        r = 0;
                                }
                                if (((in - 1) & 3) == lane)
                                {
                                    num_cross = roads->crossings.size();
                                    if (cr->lanes[others[0]].cross >= num_cross)
                                        return;
                                    S_road_crossing *cr2 = &roads->crossings[cr->lanes[others[0]].cross];
                                    int a;
                                    for (a = 0; a < 4; a++)
                                    {
                                        if (cr2->lanes[a].cross == path[next].road_node)
                                            break;
                                    }
                                    if (cr2->lanes[a].priority)
                                        lane = 0;
                                    else
                                        lane = 4;
                                }
                                else if (((in + 1) & 3) == lane)
                                {
                                    num_cross = roads->crossings.size();
                                    if (cr->lanes[others[0]].cross >= num_cross)
                                        return;
                                    S_road_crossing *cr2 = &roads->crossings[cr->lanes[others[0]].cross];
                                    int a;
                                    for (a = 0; a < 4; a++)
                                    {
                                        if (cr2->lanes[a].cross == path[next].road_node)
                                            break;
                                    }
                                    if (cr2->lanes[a].priority)
                                        lane = 0;
                                    else
                                    {
                                        num_cross = roads->crossings.size();
                                        if (cr->lanes[others[1]].cross >= num_cross)
                                            return;
                                        cr2 = &roads->crossings[cr->lanes[others[1]].cross];
                                        for (a = 0; a < 4; a++)
                                        {
                                            if (cr2->lanes[a].cross == path[next].road_node)
                                                break;
                                        }
                                        lane = 0;
                                        if (!cr2->lanes[a].priority)
                                            lane = 4;
                                    }
                                }
                                else
                                    lane = 4;
                            }
                        }
                    }
                    break;
                }
            }
        }
        if (!(path[first].priority && lane >= 4 && !path[drv->next_node].semaphore_phase))
        {
            for (int n = elems[i]->driver->lock_crosses.size(); n;)
                ClearBlocking(i, --n);
            elems[i]->driver->lock_crosses.clear();
            return;
        }
    }
    count = 0;
    if (!(drv->max_speed > 0.0f) && !path[first].priority)
        return;
    for (int k = last; k >= first; k--)
    {
        if (path[k].road_node == NEARNODE_NONE)
            continue;
        if (!(path[k].road_node & NEARNODE_FLAG))
        {
            idx = elems[i]->driver->lock_crosses.size();
            while (idx--)
            {
                if (path[k].road_node == elems[i]->driver->lock_crosses[idx].crossing)
                    break;
            }
            if (idx < 0)
                LockCrossing(i, k);
            locks[count++] = path[k].road_node;
        }
        else if (k == last)
        {
            if (k + 1 < path.size())
            {
                bool next_flag;
                if (k + 2 < path.size())
                    next_flag = path[k + 2].priority;
                else
                    next_flag =
                        roads->crossings[path[k + 1].road_node]
                             .lanes[elems[i]->driver->end_conn].priority;
                S_road_node &nd = roads->nodes[path[k].road_node & NEARNODE_INDEX];
                ushort nn = nd.conns[0];
                if (k > 0)
                {
                    if (nn == path[k - 1].road_node)
                        nn = nd.conns[1];
                }
                else if (nn != path[k + 1].road_node)
                    nn = nd.conns[1];
                if (!(nn & NEARNODE_FLAG) && path[k].priority && next_flag &&
                    (!path[k + 1].semaphore_phase || (*path[k + 1].semaphore_phase & 4)))
                {
                    idx = elems[i]->driver->lock_crosses.size();
                    while (idx--)
                    {
                        if (nn == elems[i]->driver->lock_crosses[idx].crossing)
                            break;
                    }
                    if (idx < 0)
                        LockCrossing(i, k + 1);
                    locks[count++] = nn;
                }
            }
        }
    }
    for (int n = elems[i]->driver->lock_crosses.size(); n--;)
    {
        int m;
        for (m = count; m--;)
        {
            if (elems[i]->driver->lock_crosses[n].crossing == locks[m])
            {
                locks[m] = locks[count - 1];
                count--;
                break;
            }
        }
        if (m < 0)
        {
            ClearBlocking(i, n);
            elems[i]->driver->lock_crosses.erase(elems[i]->driver->lock_crosses.begin() + n);
        }
    }
}

// FUNCTION: GAME 0x4afc40
void C_traffic_car::AI(uint time)
{
    if (!elems || scipni_vcil)
        return;
    float range = 3600.0f;
    if (spawn_enabled)
    {
        cam_pos = act_mission->scene->GetActiveCamera()->GetWorldPos();
        const S_vector heading = act_mission->scene->GetActiveCamera()->GetWorldDirYZX();
        cam_dir = heading;
        spawn_timer += time;
        if (spawn_timer >= 350)
        {
            effects_level = act_mission->GetOptions().game_effects;
            if (effects_level == OPTION_LOW)
                range = 3600.0f;
            else if (effects_level == OPTION_MEDIUM)
                range = 10000.0f;
            else if (effects_level == OPTION_HIGH)
                range = 19600.0f;
            if (v_elems.size() < num_elems)
            {
                if (!dame_slofika_vcil)
                    ActivateElems(false, -1);
            }
            else if (v_elems_external.size())
            {
                int found = -1;
                int j = num_elems;
                while (j--)
                {
                    if (elems[j]->active && elems[j]->frame)
                    {
                        if (elems[j]->orig_car)
                        {
                            if (!elems[j]->orig_car->GetRendered())
                                break;
                            if ((elems[j]->orig_car->GetWorldPos() - cam_pos).Magnitude2() > 0.0f)
                                found = j;
                        }
                        else
                        {
                            if (!elems[j]->car->GetRendered())
                                break;
                            if ((elems[j]->car->GetWorldPos() - cam_pos).Magnitude2() > 0.0f)
                                found = j;
                        }
                    }
                }
                if (j >= 0)
                    DeactivateElem(j, false);
                else if (found >= 0)
                    DeactivateElem(found, false);
            }
            spawn_timer = 0;
        }
    }
    if (!num_active)
        return;
    if (!spawn_enabled)
    {
        cam_pos = act_mission->GetScene()->GetActiveCamera()->GetWorldPos();
        cam_dir = act_mission->GetScene()->GetActiveCamera()->GetWorldDirYZX();
    }
    S_vector player_pos(0.0f, 0.0f, 0.0f);
    if (!player)
        player = act_mission->game->GetPlayer();
    if (player)
        player_pos = player->GetWorldPos();
    lane_change_timer += time;
    bool flag = false;
    if (lane_change_timer > 5000)
        flag = true;
    if (v_elems_parking.size() > num_elems / 3)
        flag = false;
    for (int i = 0; i < num_elems; i++)
    {
        if (!elems[i])
            continue;
        if (elems[i]->taken_over)
        {
            DeactivateElem(i, false);
            continue;
        }
        if (elems[i]->active && elems[i]->frame && !elems[i]->driver_out &&
            ((uint)elems[i]->car->GetOwner(0) < 2 || elems[i]->external))
        {
            if (elems[i]->door_anim_on)
            {
                if (elems[i]->getting_in)
                {
                    if (elems[i]->anims.Tick(time) & ANIMTICK_END)
                    {
                        elems[i]->door_anim_on = false;
                        elems[i]->car->OpenDoor(0, 0.0f, false);
                        elems[i]->passenger_model->LinkTo(elems[i]->frame, 1);
                        act_mission->game->AddDriverMan(elems[i]->passenger_model, elems[i]->car, 0, false);
                        elems[i]->car->SetEngineOn(true, false);
                        elems[i]->car->SetEnterProtect1(0, true);
                        elems[i]->car->LockVehicle(false);
                    }
                    else
                    {
                        elems[i]->anims.GetModel()->Tick(time);
                        bool s1, s2, s3, s4;
                        S_vector place, dir;
                        if (elems[i]->car->GetSeatProperty(0, s1, s2, s3, s4))
                        {
                            C_car *c = elems[i]->car;
                            int id = C_human::GetAnimIDForUseCar(s1, s2, s3, s4, false,
                                c->GetSeats().size() && !c->GetSeats()[0].door);
                            elems[i]->car->GetPlacementFromTCK(0, id, place, dir);
                        }
                        elems[i]->car->entry_pos = place;
                    }
                    continue;
                }
                if (elems[i]->anims.Tick(time) & ANIMTICK_END)
                {
                    elems[i]->door_anim_on = false;
                    elems[i]->car->OpenDoor(0, 0.0f, false);
                    S_vector pos = elems[i]->frame->GetPos();
                    const S_vector &pivot = elems[i]->car->GetVehiclePivotPos(false);
                    const S_vector &size = elems[i]->car->GetVehicleSize(false);
                    // The Z clearance goes through the same vector as the right exit (0x4b052b).
                    S_vector right;
                    right = size - pivot;
                    pos += elems[i]->car->GetModelDir() * (right.z + 1.2f);
                    right = pos;
                    const float exit_offset = 1.7f;
                    pos -= elems[i]->car->GetModelRight() * exit_offset;
                    right += elems[i]->car->GetModelRight() * exit_offset;
                    C_traffic_generator::AddFreePersonFromCar(elems[i]->anims.GetModel(), elems[i]->car, pos, right);
                    elems[i]->car->SetOwner(NULL, 0, 0.0f);
                    act_mission->game->DelDriverMan(elems[i]->driver_model);
                    elems[i]->car->SetTimeParking();
                    v_elems_parking.push_back(elems[i]);
                    elems[i]->car->SetEnterProtect1(0, true);
                    elems[i]->car->LockVehicle(false);
                }
                else
                {
                    elems[i]->anims.GetModel()->Tick(time);
                    bool s1, s2, s3, s4;
                    S_vector place, dir;
                    if (elems[i]->car->GetSeatProperty(0, s1, s2, s3, s4))
                    {
                        C_car *c = elems[i]->car;
                        int id = C_human::GetAnimIDForUseCar(s1, s2, s3, s4, false,
                            c->seats.size() && !c->seats[0].door);
                        elems[i]->car->GetPlacementFromTCK(0, id, place, dir);
                    }
                    elems[i]->car->entry_pos = place;
                }
                continue;
            }
            S_vector off_map;
            off_map = S_vector(0.0f, -900000.0f, 0.0f);
            elems[i]->car->entry_pos = off_map;
            int car_flags = 0;
            if (elems[i]->car->IsVehicleUnstable())
                car_flags = VEHDETAIL_BODY_COLLS;
            S_vector car_pos;
            car_pos = elems[i]->frame->GetPos();
            if (elems[i]->driver->stop_node < 0)
            {
                if (!CheckCameraDistance(i, car_pos))
                    continue;
            }
            if (!elems[i]->driver->Tick(time))
            {
                DeactivateElem(i, false);
                continue;
            }
            elems[i]->driver->traffic_orders &= DRIVER_ORDER_PARK;
            if (elems[i]->driver->GetFlags() & DRIVER_FLAGS_PARK_BLOCKED)
            {
                C_driver *drv = elems[i]->driver;
                S_car_node &node = drv->GetPath()[drv->next_node];
                node.cur_lane--;
                elems[i]->driver->traffic_orders &= ~DRIVER_ORDER_PARK;
            }
            if (elems[i]->driver->flags & DRIVER_FLAGS_PARKED)
            {
                int k = -1;
                if (!elems[i]->door_anim_on)
                {
                    k = v_elems_parking.size();
                    while (k--)
                    {
                        if (v_elems_parking[k]->car == elems[i]->car)
                            break;
                    }
                }
                if (k < 0 && elems[i]->driver_model)
                {
                    I3D_mesh_level *levels[2] = {NULL, NULL};
                    int num_levels = 0;
                    int j = 0;
                    I3D_frame *base = elems[i]->driver_model->FindChildFrame("base", 0xffff);
                    if (base && base->GetType() == FRAME_VISUAL &&
                        ((I3D_visual *)base)->GetVisualType() == I3D_VISUAL_SINGLEMESH)
                    {
                        I3D_object *obj = (I3D_object *)base;
                        for (j = 0; j < obj->GetMesh()->NumLODs(); j++)
                        {
                            if (j > 1)
                                break;
                            num_levels++;
                            levels[j] = obj->GetMesh()->GetLOD(j);
                        }
                    }
                    for (j = 0; j < num_levels; j++)
                    {
                        I3D_mesh_level *level = levels[j];
                        if (level)
                        {
                            for (uint m = 0; m < level->NumFGroups(); m++)
                                level->GetFGroup(j)->material->SetAlpha(1.0f);
                        }
                        ((I3D_object *)base)->UpdateVertices();
                    }
                    I3D_model *human = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                    human->Duplicate(elems[i]->driver_model);
                    human->m_UserData = 0;
                    human->SetPos(elems[i]->driver_model->GetPos());
                    const S_vector direction = elems[i]->driver_model->GetDirYZX();
                    human->SetDir(direction, 0.0f);
                    human->LinkTo(elems[i]->driver_model->GetParent(), 0);
                    human->Update();
                    C_actor::DebustizeFrame(human);
                    C_human::HideLegs(human, false);
                    elems[i]->driver_model->SetOn(false);
                    human->LinkTo(act_mission->scene->GetPrimarySector(), 1);
                    human->SetOn(true);
                    elems[i]->anims.Init(human);
                    bool s1, s2, s3, s4;
                    S_vector place, dir;
                    elems[i]->car->GetSeatProperty(0, s1, s2, s3, s4);
                    C_car *c = elems[i]->car;
                    int anim = GetAnimIndex(C_human::GetAnimIDForUseCar(s1, s2, s3, s4, true,
                        c->seats.size() && !c->seats[0].door));
                    // The original tests the entry's address too (without it AI is worse)
                    if (anim > -1 && &_anim_info_[anim])
                        elems[i]->anims.SetAnim(_anim_info_[anim].name, false, false, true, 4.0f, 0.0f, true,
                            false, NULL, false, -1);
                    else
                        elems[i]->anims.SetAnim("", false, false, true, 4.0f, 0.0f, true, false, NULL, false, -1);
                    elems[i]->car->OpenDoor(0, 1.0f, false);
                    elems[i]->door_anim_on = true;
                    human->Update();
                    elems[i]->car->SetHorn(false);
                    elems[i]->car->SetEnterProtect1(0, false);
                    elems[i]->car->LockVehicle(true);
                }
            }
            if (flag)
            {
                if (!elems[i]->getting_in && !elems[i]->police && !elems[i]->no_lane_change &&
                    !elems[i]->mafia)
                {
                    C_driver *drv = elems[i]->driver;
                    if (!(drv->traffic_orders & DRIVER_ORDER_PARK) && !(drv->state & DRIVER_STATE_LANE_CHANGE))
                    {
                        S_car_node *node = &drv->GetPath()[drv->next_node];
                        if (drv->path[drv->next_node].cur_lane == drv->path[drv->next_node - 1].cur_lane &&
                            (node->road_node & NEARNODE_FLAG) &&
                            (drv->path[drv->next_node - 1].road_node & NEARNODE_FLAG) &&
                            node->cur_lane < node->num_lanes - 1 &&
                            node->lanes->lane[node->lane[node->cur_lane + 1]].type == 3)
                        {
                            const S_vector &d = S_vector(node->pos[node->cur_lane].x - car_pos.x,
                                node->pos[node->cur_lane].y - car_pos.y, node->pos[node->cur_lane].z - car_pos.z);
                            float dist = d.Magnitude();
                            if (dist > 25.0f)
                            {
                                elems[i]->driver->lane_change_distance = (rand() % 40 + 20) * dist * 0.01f;
                                if (elems[i]->driver->lane_change_distance < 25.0f)
                                    elems[i]->driver->lane_change_distance = 25.0f;
                                node->cur_lane++;
                                flag = false;
                                elems[i]->driver->traffic_orders |= DRIVER_ORDER_PARK;
                                lane_change_timer = 0;
                            }
                        }
                    }
                }
            }
            S_ELEMENT *elem = elems[i];
            C_driver *drv = elem->driver;
            if (drv->flags & DRIVER_FLAGS_PARKED)
            {
                for (int n = drv->lock_crosses.size(); n;)
                    ClearBlocking(i, --n);
                elems[i]->driver->lock_crosses.clear();
                elems[i]->car->SetMainLights(false);
            }
            else
                UpdateLockCrosses(i, elem, drv);
            // 0x4b1c80: the car's lane count down where it left a crossing's lane, its lane found again
            if (elems[i]->driver->GetState() & DRIVER_STATE_CROSSING_PASSED)
            {
                if (elems[i]->driver->road_conn < 4)
                    roads->crossings[elems[i]->driver->road_crossing].lanes[elems[i]->driver->road_conn].count--;
                int k = 0;
                C_driver *drv = elems[i]->driver;
                const ushort &from = drv->path[drv->next_node - 2].road_node;
                ushort to = drv->path[drv->next_node - 1].road_node;
                for (k = 0; k < 4; k++)
                {
                    if (roads->crossings[from].conns[k] == to)
                        break;
                }
                drv->SetRoadConn(k);
                elems[i]->driver->road_crossing = elems[i]->driver->path[elems[i]->driver->next_node - 2].road_node;
                uint old_flags = elems[i]->driver->state;
                elems[i]->driver->state &= ~DRIVER_STATE_TURN_LEFT;
                elems[i]->driver->state &= ~DRIVER_STATE_TURN_RIGHT;
                elems[i]->driver->state &= ~DRIVER_STATE_SIGNAL_LEFT;
                elems[i]->driver->state &= ~DRIVER_STATE_SIGNAL_RIGHT;
                elems[i]->driver->state |= (old_flags >> 16) & (DRIVER_STATE_SIGNAL_LEFT | DRIVER_STATE_SIGNAL_RIGHT);
            }
            // 0x4b1e09: near the camera
            {
                float dx = car_pos.x - player_pos.x;
                float dy = car_pos.y - player_pos.y;
                float dz = car_pos.z - player_pos.z;
                if (dx * dx + dy * dy + dz * dz < 64.0f)
                    car_flags |= VEHDETAIL_BODY_COLLS;
            }
            // 0x4b1e66: the car's sounds, by its distance to the camera
            {
                S_vector car_pos = elems[i]->car->GetPos();
                float cx = car_pos.x - cam_pos.x;
                float cy = car_pos.y - cam_pos.y;
                float cz = car_pos.z - cam_pos.z;
                float dist2 = cx * cx + cy * cy + cz * cz;
                I3D_frame *snd = elems[i]->passenger_model;
                if (snd || (snd = elems[i]->driver_model) != NULL)
                    snd->SetOn(dist2 < range && !(elems[i]->driver->flags & DRIVER_FLAGS_PARKED));
            }
            // 0x4b1f23: the path cut after the node the car has passed, and drawn on from there
            if (elems[i]->driver->path_ending)
            {
                elems[i]->driver->path_ending = false;
                C_driver *drv = elems[i]->driver;
                ushort last_node = drv->path[drv->path.size() - 1].road_node;
                ushort prev_node = drv->path[drv->path.size() - 2].road_node;
                if (drv->path.size() > 1)
                {
                    bool passed = drv->next_node > 0;
                    if (passed)
                        drv->next_node--;
                    int count = elems[i]->driver->GetPath().size() - elems[i]->driver->next_node;
                    int j;
                    for (j = 0; j < count; j++)
                        elems[i]->driver->path[j] = elems[i]->driver->path[elems[i]->driver->next_node + j];
                    for (j = elems[i]->driver->next_node; j > 0; j--)
                        elems[i]->driver->path.pop_back();
                    elems[i]->driver->next_node = 0;
                    if (passed)
                        elems[i]->driver->next_node++;
                }
                const uint node_mask = NEARNODE_FLAG;
                if (!(last_node & node_mask) && (prev_node & node_mask) &&
                    act_mission->GetRoads()->NPC_FindPathToNextCross1(last_node, elems[i]->driver->end_conn,
                        &elems[i]->driver->path))
                {
                    RecompilePath(i);
                    PrepareNextDir(i, true);
                }
                else
                    DeactivateElem(i, false);
            }
            elems[i]->car->axis = elems[i]->driver->car_axis | car_flags;
            // 0x4b2e00: two cars that stop for each other
            {
                for (int n = v_elems.size(); n--;)
                {
                    if (elems[i]->frame != v_elems[n]->frame && elems[i]->driver->lane_blocker == v_elems[n]->car &&
                        elems[i]->car == v_elems[n]->driver->lane_blocker)
                    {
                        S_vector rel = v_elems[n]->car->GetPos() * elems[i]->car->GetInvModelMatrix(false);
                        if (rel.z > 0.0f)
                        {
                            if (v_elems[i]->driver->blocking_car == NULL)
                            {
                                v_elems[i]->driver->lane_blocker = NULL;
                                v_elems[i]->driver->traffic_orders |= DRIVER_ORDER_FORCE_LANE_CHANGE;
                            }
                        }
                        else
                        {
                            if (elems[i]->driver->blocking_car == NULL)
                            {
                                elems[i]->driver->lane_blocker = NULL;
                                elems[i]->driver->traffic_orders |= DRIVER_ORDER_FORCE_LANE_CHANGE;
                            }
                        }
                    }
                }
            }
        }
        else if (elems[i]->active && elems[i]->frame && elems[i]->driver_out)
        {
            CheckCameraDistance(i, elems[i]->frame->GetPos());
        }
    }
}

// The next road of an element's car at the crossing it drives to (PS2 name and parameters; count_road: count the car on
// the road): of the crossing's other roads with a lane to drive in the one with the fewest cars (at random among the
// ones not full), the lane the car takes there and the turn signal it gives, set into the driver's path. Inline:
// ActivateElems inlines it (PS2's calls it there), AI calls the copy, which comes after AI where its budget runs out.
// FUNCTION: GAME 0x4b30b0
inline bool C_traffic_car::PrepareNextDir(int index, bool count_road)
{
    std::vector<S_car_node> &path0 = elems[index]->driver->GetPath();
    C_roads *roads = act_mission->GetRoads();
    ushort cross = path0[path0.size() - 1].road_node;
    ushort prev = path0[path0.size() - 2].road_node;
    ushort prev_idx;
    ushort conn_idx[4];
    ushort order[4];
    float angle[4];
    float ratio[4];
    S_road_node *pn = &roads->GetNodes()[prev & NEARNODE_INDEX];
    S_vector delta = roads->GetCrossings()[cross].pos - pn->pos;
    S_vector2 heading[2];
    heading[0] = S_vector2(delta.x, delta.z);
    int n = 0;
    int lane;
    int j;
    int i;
    for (i = 0; i < 4; i++)
    {
        if (roads->GetCrossings()[cross].lanes[i].cross != NEARNODE_NONE &&
            roads->GetCrossings()[cross].conns[i] != prev && roads->GetCrossings()[cross].conns[i] != NEARNODE_NONE)
        {
            int count = 0;
            for (j = 0; j < 4; j++)
            {
                if (roads->GetCrossings()[cross].lanes[i].lane[j].type == LANE_TRAFFIC)
                    count++;
            }
            if (count)
            {
                conn_idx[n] = i;
                delta = roads->GetNodes()[roads->GetCrossings()[cross].conns[i] & NEARNODE_INDEX].pos -
                        roads->GetCrossings()[cross].pos;
                heading[1] = S_vector2(delta.x, delta.z);
                angle[n] = AngleTo2(heading[1], heading[0]);
                S_road_lanes &exit_lanes = roads->GetCrossings()[cross].lanes[i];
                if (exit_lanes.count + 1 > exit_lanes.capacity)
                    ratio[n] = (float)(exit_lanes.count + 1) / exit_lanes.capacity;
                else
                    ratio[n] = 0.0f;
                if (i > 0)
                {
                        for (j = n; j--;)
                    {
                        if (ratio[order[j]] <= ratio[n])
                            break;
                    }
                    // The incoming road leaves at most three exits. The fourth slot holds the insertion index.
                    ushort &insert_at = order[3];
                    insert_at = j + 1;
                    for (int k = n; k > insert_at; k--)
                        order[k] = order[k - 1];
                    order[insert_at] = n;
                }
                else
                    order[0] = 0;
                n++;
            }
        }
        else if (roads->GetCrossings()[cross].conns[i] == prev)
            prev_idx = i;
    }
    if (n == 0)
    {
        for (i = 4; i--;)
        {
            if (roads->GetCrossings()[cross].conns[i] == prev)
                break;
        }
        int count = 0;
        elems[index]->driver->SetEndConn(i);
        lane = elems[index]->driver->path[elems[index]->driver->GetPath().size() - 1].cur_lane;
        S_road_lanes &rl = roads->GetCrossings()[cross].lanes[i];
        for (j = 0; j < 4; j++)
        {
            if (rl.lane[j].type == LANE_TRAFFIC)
                count++;
        }
        if (lane > count - 1)
            lane = count - 1;
        elems[index]->driver->SetEndLane(lane);
        if (count_road)
            roads->GetCrossings()[cross].lanes[elems[index]->driver->GetEndConn()].count++;
        return true;
    }
    int z;
    for (z = 0; z < n; z++)
    {
        if (ratio[order[z]] > 0.0f)
            break;
    }
    if (z == 0)
        i = order[0];
    else
        i = order[rand() % z];
    ushort conn = conn_idx[i];
    elems[index]->driver->end_conn = conn;
    int count = 0;
    lane = elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 1].cur_lane;
    int lane_list[4];
    S_road_lanes &rl2 = roads->GetCrossings()[cross].lanes[conn];
    for (j = 0; j < 4; j++)
    {
        if (rl2.lane[j].type == LANE_TRAFFIC)
            lane_list[count++] = j;
    }
    int score = 0;
    if (n == 3)
    {
        for (j = n; j--;)
        {
            if (j != i)
            {
                if (angle[i] <= angle[j])
                    score--;
                if (angle[i] >= angle[j])
                    score++;
            }
        }
    }
    else if (n == 2)
    {
        int other = 1 - i;
        if (fabs(angle[i]) > fabs(angle[other]))
            score = angle[i] > angle[other] ? 1 : -1;
        else if (fabs(fabs(angle[i]) - fabs(angle[other])) < 0.35f)
            score = angle[i] > 0.0f ? 1 : -1;
    }
    if (score > 0)
    {
        int l = 3;
        if (elems[index]->driver->path[elems[index]->driver->GetPath().size() - 1].num_type2 - 1 < 3)
        {
            l = elems[index]->driver->path[elems[index]->driver->GetPath().size() - 1].num_type2 - 1;
            if (l < 0)
                l = 0;
        }
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].cur_lane = l;
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 1].cur_lane = l;
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].straight_count =
            &roads->GetCrossings()[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].lane[l]].count[1];
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].turn_count =
            &roads->GetCrossings()[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].lane[l]].count[0];
        lane = 3;
        elems[index]->driver->state &= ~DRIVER_STATE_TURN_LEFT;
        elems[index]->driver->state |= DRIVER_STATE_TURN_RIGHT;
    }
    else if (score < 0)
    {
        lane = 0;
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].cur_lane = 0;
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 1].cur_lane = 0;
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].straight_count =
            &roads->GetCrossings()[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].lane[0]].count[1];
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].turn_count =
            &roads->GetCrossings()[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].lane[0]].count[0];
        elems[index]->driver->state &= ~DRIVER_STATE_TURN_RIGHT;
        elems[index]->driver->state |= DRIVER_STATE_TURN_LEFT;
    }
    else
    {
        elems[index]->driver->state &= ~DRIVER_STATE_TURN_RIGHT;
        elems[index]->driver->state &= ~DRIVER_STATE_TURN_LEFT;
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].straight_count =
            &roads->GetCrossings()[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].lane[lane]].count[1];
        elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].turn_count =
            &roads->GetCrossings()[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].lane[lane]].count[0];
        if (elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].lane[lane] > lane_list[lane] &&
            count - 1 > lane)
        {
            for (int k = lane + 1; k < count; k++)
            {
                if (elems[index]->driver->GetPath()[elems[index]->driver->GetPath().size() - 2].lane[lane] ==
                    lane_list[k])
                {
                    lane = k;
                    break;
                }
            }
        }
    }
    if (lane > count - 1)
        lane = count - 1;
    elems[index]->driver->SetEndLane(lane);
    if (count_road)
        roads->GetCrossings()[cross].lanes[elems[index]->driver->GetEndConn()].count++;
    return true;
}

// The counters of the crossing's roads a lock holds, put back (PS2 name and parameters: the element and the index of
// its driver's lock). Inline: DeactivateElem inlines it, AI calls the copy.
// FUNCTION: GAME 0x4b3e10
inline void C_traffic_car::ClearBlocking(int index, int i)
{
    C_driver *driver = elems[index]->driver;
    S_LOCKCROSS &lock = driver->GetLockCrosses()[i];
    S_road_crossing &crossing = roads->GetCrossings()[lock.crossing];
    for (int j = 4; j--;)
    {
        for (int k = 4; k--;)
        {
            if (lock.first[j][k])
                crossing.lanes[j].lane[k].count[1]--;
            if (lock.second[j][k])
                crossing.lanes[j].lane[k].count[0]--;
        }
    }
}

// Append the lane indices leading to the crossing, from the opposite end of the road. A road without a
// crossing at its other end contributes all four lanes. The caller resets n before each group of alternatives.
// Passing roads by reference makes VC6 reload the crossing table after writes to lane counters.
static inline void AppendRoadLanes(C_roads *const &roads, S_road_crossing *crossing, const S_LOCKCROSS &lock,
    int road, int *list, int &n)
{
    ushort other = crossing->lanes[road].cross;
    if (other == NEARNODE_NONE)
    {
        for (int l = 0; l < 4; l++)
            list[n++] = l;
    }
    else
    {
        S_road_crossing *back = &roads->GetCrossings()[other];
        int j;
        for (j = 0; j < 4; j++)
        {
            if (back->lanes[j].cross == lock.crossing)
                break;
        }
        S_road_lanes *row = &back->lanes[j];
        for (int l = 0; l < 4; l++)
        {
            if (row->lane[l].type == LANE_TRAFFIC)
                list[n++] = l;
        }
    }
}

static inline void ReserveFirstLane(S_road_crossing *crossing, S_LOCKCROSS &lock, const int &road, const int &lane)
{
    crossing->lanes[road].lane[lane].count[1]++;
    lock.first[road][lane] = true;
}

static inline void ReserveSecondLane(S_road_crossing *crossing, S_LOCKCROSS &lock, const int &road, const int &lane)
{
    lock.second[road][lane] = true;
    crossing->lanes[road].lane[lane].count[0]++;
}

// Count the lanes held at a three- or four-way crossing and record them in the driver's lock for ClearBlocking.
// The PS2 parameters are the element and the node's index in its driver's path. Keeping the two writes explicit
// in the other branches leaves room for VC6 to inline all 17 calls to AppendRoadLanes. The original still spills
// more of the road indices and lane counts.
// FUNCTION: GAME 0x4b3ea0
void C_traffic_car::LockCrossing(int index, int i)
{
    C_driver *driver = elems[index]->driver;
    int num_lanes = 0;
    S_car_node *const node = &driver->GetPath()[i];
    const ushort &cross = node->road_node;
    S_road_crossing *const crossing = &roads->GetCrossings()[cross];
    S_LOCKCROSS lock;
    int lanes[4];
    int j;
    memset(&lock, 0, sizeof(lock));
    lock.crossing = cross;
    int last;
    for (last = 4; last--;)
    {
        if (crossing->lanes[last].cross != NEARNODE_NONE)
            break;
    }
    if (last < 2)
        return;
    int to;
    int next_lane;
    if (driver->GetPath().size() == i + 1)
    {
        to = driver->GetEndConn();
        next_lane = driver->GetEndLane();
    }
    else
    {
        for (j = 4; j--;)
        {
            if (crossing->conns[j] == node[1].road_node)
            {
                to = j;
                goto found_connection;
            }
        }
        to = -1;
    found_connection:
        next_lane = node[1].cur_lane;
    }
    for (int l = 0; l < 4; l++)
    {
        if (crossing->lanes[to].lane[l].type == LANE_TRAFFIC)
            num_lanes++;
    }
    int n;
    if (last == 2)
    {
        int from;
        for (from = 3; from--;)
        {
            if (crossing->conns[from] == node[-1].road_node)
                break;
        }
        // Keep one side-road index for both turns. VC6 reuses its slot for others[0] at four-way crossings.
        int p = from + 1;
        int next = p;
        if (next > 2)
            next = 0;
        if (next == to)
        {
            p = from - 1;
            if (p < 0)
                p = 2;
            n = 0;
            AppendRoadLanes(roads, crossing, lock, p, lanes, n);
            if (fabs(crossing->lanes[p].angle + crossing->lanes[to].angle - PI) < 0.35f)
            {
                for (j = 0; j < n; j++)
                {
                    crossing->lanes[p].lane[lanes[j]].count[1]++;
                    lock.first[p][lanes[j]] = true;
                    if (j < n - 1 || num_lanes < 2)
                    {
                        lock.second[p][lanes[j]] = true;
                        crossing->lanes[p].lane[lanes[j]].count[0]++;
                    }
                }
            }
            else if (fabs(crossing->lanes[p].angle - PI) < 0.35f)
            {
                for (j = 0; j < n; j++)
                {
                    if (j == 0 || num_lanes < 2)
                    {
                        crossing->lanes[p].lane[lanes[j]].count[1]++;
                        lock.first[p][lanes[j]] = true;
                        lock.second[p][lanes[j]] = true;
                        crossing->lanes[p].lane[lanes[j]].count[0]++;
                    }
                }
            }
            else if (fabs(crossing->lanes[to].angle - PI) < 0.35f)
            {
                for (j = 0; j < n; j++)
                {
                    crossing->lanes[p].lane[lanes[j]].count[1]++;
                    lock.first[p][lanes[j]] = true;
                    if (j < n - 1 || next_lane + 1 == num_lanes)
                    {
                        lock.second[p][lanes[j]] = true;
                        crossing->lanes[p].lane[lanes[j]].count[0]++;
                    }
                }
            }
            else
            {
                for (j = 0; j < n; j++)
                {
                    crossing->lanes[p].lane[lanes[j]].count[1]++;
                    lock.first[p][lanes[j]] = true;
                    if (j < n - 1 || next_lane + 1 == num_lanes)
                    {
                        lock.second[p][lanes[j]] = true;
                        crossing->lanes[p].lane[lanes[j]].count[0]++;
                    }
                }
            }
            // When the remaining road makes a straight pair, the outgoing road also takes every first lock
            // and all but the last second lock (0x4b4348 through 0x4b4423).
            n = 0;
            if (fabs(crossing->lanes[p].angle + crossing->lanes[to].angle - PI) < 0.35f)
            {
                AppendRoadLanes(roads, crossing, lock, to, lanes, n);
                for (j = 0; j < n; j++)
                {
                    crossing->lanes[to].lane[lanes[j]].count[1]++;
                    lock.first[to][lanes[j]] = true;
                    if (j < n - 1)
                    {
                        lock.second[to][lanes[j]] = true;
                        crossing->lanes[to].lane[lanes[j]].count[0]++;
                    }
                }
            }
            else if (fabs(crossing->lanes[p].angle - PI) < 0.35f)
            {
                AppendRoadLanes(roads, crossing, lock, to, lanes, n);
                for (j = 0; j < n; j++)
                {
                    crossing->lanes[to].lane[lanes[j]].count[1]++;
                    lock.first[to][lanes[j]] = true;
                    if (j < n - 1)
                    {
                        lock.second[to][lanes[j]] = true;
                        crossing->lanes[to].lane[lanes[j]].count[0]++;
                    }
                }
            }
            else if (fabs(crossing->lanes[to].angle - PI) < 0.35f)
            {
                AppendRoadLanes(roads, crossing, lock, to, lanes, n);
                if (n != 0)
                {
                    crossing->lanes[to].lane[lanes[0]].count[0]++;
                    lock.second[to][lanes[0]] = true;
                }
            }
            else
            {
                AppendRoadLanes(roads, crossing, lock, to, lanes, n);
                if (n != 0)
                {
                    crossing->lanes[to].lane[lanes[0]].count[0]++;
                    lock.second[to][lanes[0]] = true;
                }
            }
        }
        else
        {
            if (p > 2)
                p = 0;
            n = 0;
            if (fabs(crossing->lanes[p].angle + crossing->lanes[to].angle - PI) < 0.35f)
            {
                AppendRoadLanes(roads, crossing, lock, p, lanes, n);
                for (j = 0; j < n; j++)
                {
                    ReserveFirstLane(crossing, lock, p, lanes[j]);
                    if (j < n - 1 && next_lane == 0)
                        ReserveSecondLane(crossing, lock, p, lanes[j]);
                }
            }
            else if (fabs(crossing->lanes[to].angle - PI) < 0.35f)
            {
                AppendRoadLanes(roads, crossing, lock, p, lanes, n);
                if (n != 0)
                {
                    ReserveFirstLane(crossing, lock, p, lanes[n - 1]);
                }
            }
            else if (fabs(crossing->lanes[p].angle - PI) < 0.35f)
            {
                AppendRoadLanes(roads, crossing, lock, p, lanes, n);
                if (n != 0 && num_lanes < 2)
                    ReserveSecondLane(crossing, lock, p, lanes[0]);
            }
            else
            {
                AppendRoadLanes(roads, crossing, lock, p, lanes, n);
                if (n != 0 && num_lanes < 2)
                    ReserveSecondLane(crossing, lock, p, lanes[0]);
            }
        }
    }
    else if (last == 3)
    {
        int from;
        for (from = 4; from--;)
        {
            if (crossing->conns[from] == node[-1].road_node)
                break;
        }
        int others[2];
        int *other = others;
        int r = from + 1;
        if (r > 3)
            r = 0;
        while (r != from)
        {
            if (r != to)
                *other++ = r;
            r++;
            if (r > 3)
                r = 0;
        }
        if (((from - 1) & 3) == to)
        {
            n = 0;
            AppendRoadLanes(roads, crossing, lock, others[0], lanes, n);
            if (num_lanes > 1)
            {
                if (n != 0)
                {
                    crossing->lanes[others[0]].lane[lanes[n - 1]].count[1]++;
                    lock.first[others[0]][lanes[n - 1]] = true;
                }
            }
            else
            {
                for (j = 0; j < n; j++)
                {
                    crossing->lanes[others[0]].lane[lanes[j]].count[1]++;
                    lock.first[others[0]][lanes[j]] = true;
                }
            }
            n = 0;
            AppendRoadLanes(roads, crossing, lock, others[1], lanes, n);
            if (num_lanes < 2 && n != 0)
            {
                crossing->lanes[others[1]].lane[lanes[0]].count[0]++;
                lock.second[others[1]][lanes[0]] = true;
            }
        }
        else if (((from + 1) & 3) == to)
        {
            n = 0;
            AppendRoadLanes(roads, crossing, lock, others[0], lanes, n);
            if (num_lanes < 2)
            {
                for (j = 0; j < n; j++)
                {
                    crossing->lanes[others[0]].lane[lanes[j]].count[1]++;
                    lock.first[others[0]][lanes[j]] = true;
                    lock.second[others[0]][lanes[j]] = true;
                    crossing->lanes[others[0]].lane[lanes[j]].count[0]++;
                }
            }
            else
            {
                for (j = 0; j < n; j++)
                {
                    crossing->lanes[others[0]].lane[lanes[j]].count[1]++;
                    lock.first[others[0]][lanes[j]] = true;
                    if (j < n - 1)
                    {
                        lock.second[others[0]][lanes[j]] = true;
                        crossing->lanes[others[0]].lane[lanes[j]].count[0]++;
                    }
                }
            }
            n = 0;
            AppendRoadLanes(roads, crossing, lock, others[1], lanes, n);
            if (num_lanes > 1)
            {
                if (n != 0)
                {
                    crossing->lanes[others[1]].lane[lanes[0]].count[1]++;
                    lock.first[others[1]][lanes[0]] = true;
                    crossing->lanes[others[1]].lane[lanes[0]].count[0]++;
                    lock.second[others[1]][lanes[0]] = true;
                }
            }
            else
            {
                for (j = 0; j < n; j++)
                {
                    crossing->lanes[others[1]].lane[lanes[j]].count[1]++;
                    lock.first[others[1]][lanes[j]] = true;
                    if (j == 0)
                    {
                        crossing->lanes[others[1]].lane[lanes[0]].count[0]++;
                        lock.second[others[1]][lanes[0]] = true;
                    }
                }
            }
            n = 0;
            AppendRoadLanes(roads, crossing, lock, to, lanes, n);
            for (j = 0; j < n; j++)
            {
                int lane = lanes[j];
                crossing->lanes[to].lane[lane].count[1]++;
                lock.first[to][lane] = true;
                if (j == 0)
                {
                    crossing->lanes[to].lane[lanes[0]].count[0]++;
                    lock.second[to][lanes[0]] = true;
                }
            }
        }
        else
        {
            n = 0;
            AppendRoadLanes(roads, crossing, lock, others[0], lanes, n);
            for (j = 0; j < n; j++)
            {
                crossing->lanes[others[0]].lane[lanes[j]].count[1]++;
                lock.first[others[0]][lanes[j]] = true;
                if (j == 0 && next_lane == 0)
                {
                    S_road_lanes &row = crossing->lanes[others[0]];
                    row.lane[lanes[0]].count[0]++;
                    lock.second[others[0]][lanes[0]] = true;
                }
            }
            n = 0;
            AppendRoadLanes(roads, crossing, lock, others[1], lanes, n);
            for (j = 0; j < n; j++)
            {
                crossing->lanes[others[1]].lane[lanes[j]].count[1]++;
                lock.first[others[1]][lanes[j]] = true;
                if (j < n - 1 || next_lane == num_lanes - 1)
                {
                    S_road_lanes &row = crossing->lanes[others[1]];
                    row.lane[lanes[j]].count[0]++;
                    lock.second[others[1]][lanes[j]] = true;
                }
            }
            n = 0;
            AppendRoadLanes(roads, crossing, lock, to, lanes, n);
            if (n != 0)
            {
                int lane = lanes[0];
                crossing->lanes[to].lane[lane].count[0]++;
                lock.second[to][lane] = true;
            }
        }
    }
    elems[index]->driver->GetLockCrosses().push_back(lock);
}

// FUNCTION: GAME 0x4b5270
void C_traffic_car::Update(uint time)
{
    if (!elems || scipni_vcil)
        return;
    if (num_active)
    {
        for (int i = 0; i < num_elems; i++)
        {
            S_ELEMENT *elem = elems[i];
            if (elem && elem->active && !elem->swapped && elem->car->GetActState() == ACTSTATE_ACTIVE &&
                !elem->external)
            {
                if (elem->car->GetDead())
                    DeactivateElem(i, false);
                else
                    elem->car->C_actor::Tick(time);
            }
        }
    }
    int n = v_mafian.size();
    if (n)
    {
        int i = n;
        for (int count = n; count; count--)
        {
            if (act_mission->GetGame()->GetSledovacka()->ActionStatus(v_mafian[--i].car))
            {
                C_car *car = v_mafian[i].car;
                if (car->GetSpeed() < 0.5f || car->GetActState() == ACTSTATE_NONE)
                {
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(v_mafian[i].car);
                    if (!v_mafian[i].human1->GetDead())
                        v_mafian[i].human1->Use_Actor(v_mafian[i].car, HUMAN_USE_OUT, 0, 0);
                    if (v_mafian[i].human2 && !v_mafian[i].human2->GetDead())
                        v_mafian[i].human2->Use_Actor(v_mafian[i].car, HUMAN_USE_OUT, 0, 0);
                    act_mission->GetGame()->GetShvestky()->AddDoRiciActor(v_mafian[i].human1);
                    if (v_mafian[i].human2)
                        act_mission->GetGame()->GetShvestky()->AddDoRiciActor(v_mafian[i].human2);
                    act_mission->GetGame()->GetShvestky()->AddDoRiciActor(v_mafian[i].car);
                    v_mafian[i] = v_mafian.back();
                    v_mafian.pop_back();
                }
            }
        }
    }
}

// The traffic taken into the game (PS2 name): the cars of each name in the quantities the weights ask for, each with
// its frame, car and driver, then the roads' bookkeeping, the bridges and the cores' count.
// FUNCTION: GAME 0x4b54a0
void C_traffic_car::GameInit()
{
    int slot;
    spawn_enabled = true;
    C_actor::GameInit();
    elems = NULL;
    pools = NULL;
    unknown_78 = 0;
    pool_sizes = NULL;
    name_order_index = 0;
    chlupac_count = 0;
    mafian_count = 0;
    num_active = 0;
    I3D_animation_set *as1 = NULL;
    int index = GetAnimIndex(ANIM_AUTO_RIDIC_STATIV);
    if (index > -1)
        anim_cache.Create(_anim_info_[index].name, &as1, NULL, NULL);
    I3D_animation_set *as2 = NULL;
    index = GetAnimIndex(ANIM_AUTO_SPOL_STATIV);
    if (index > -1)
        anim_cache.Create(_anim_info_[index].name, &as2, NULL, NULL);
    float total = 0.0f;
    for (int n = num_names; n--;)
    {
        if (names[n].police)
            total += police_coefff * names[n].weight;
        else if (names[n].mafia)
            total += mafian_coefff * names[n].weight;
        else
            total += names[n].weight;
    }
    const bool &no_weight = total == 0.0f;
    if (no_weight)
        return;
    num_elems = (int)(data_num_elems * elems_coefff);
    if (elems_coefff > 0.05f && !num_elems)
        num_elems = 1;
    if (!num_elems)
        return;
    pools = new S_ELEMENT *[num_names];
    if (!pools)
        return;
    elems = new S_ELEMENT *[num_elems];
    if (!elems)
        return;
    memset(elems, 0, num_elems * sizeof(S_ELEMENT *));
    memset(pools, 0, num_names * sizeof(S_ELEMENT *));
    float *acc = new float[num_names];
    memset(acc, 0, num_names * sizeof(float));
    {
        float scale = 1.0f / total;
        int k = 0;
        slot = 0;
        for (;;)
        {
            float x = scale * names[k].weight;
            if (names[k].police)
                x *= police_coefff;
            else if (names[k].mafia)
                x *= mafian_coefff;
            // VC6 must round the accumulator to float before the threshold test.
            float &weight = acc[k];
            weight += x;
            // The negated compare is the original's (its x87 test)
            if (!(acc[k] >= 1.0f))
            {
                if (++k >= num_names)
                    k = 0;
                continue;
            }
            acc[k] -= 1.0f;
            name_order[slot] = k;
            if (++k >= num_names)
                k = 0;
            if (++slot >= TRAFFIC_NAME_ORDER_SIZE)
                break;
        }
    }
    pool_sizes = new int[num_names];
    memset(pool_sizes, 0, num_names * sizeof(int));
    for (int p = 0; p < TRAFFIC_NAME_ORDER_SIZE; p++)
    {
        memset(acc, 0, num_names * sizeof(float));
        for (int c = 0; c < num_elems; c++)
        {
            int at = p + c;
            if (at > TRAFFIC_NAME_ORDER_SIZE - 1)
                at -= TRAFFIC_NAME_ORDER_SIZE;
            acc[name_order[at]] += 1.0f;
        }
        for (int n = 0; n < num_names; n++)
        {
            if (pool_sizes[n] < acc[n])
                pool_sizes[n] = (int)acc[n];
        }
    }
    mafiaCarDatabase.LoadDetails();
    for (int i = 0; i < num_names; i++)
    {
        bool colors[10];
        for (int k1 = 10; k1--;)
            colors[k1] = false;
        int ncolors = mafiaCarDatabase.GetCarMaxColor(mafiaCarDatabase.GetIDByModel(names[i].name, 0, 0) & 0xffff) + 1;
        for (int k2 = ncolors; k2--;)
            colors[k2] = true;
        for (slot = 10; slot--;)
        {
            if (colors[slot])
                break;
        }
        if (slot < 0)
        {
            if (as1)
                as1->Release();
            if (as2)
                as2->Release();
            player = act_mission->GetGame()->GetPlayer();
            roads = act_mission->GetRoads();
            unknown_25c = true;
            dame_slofika_vcil = false;
            GameDone();
            return;
        }
        const int max_colors = names[i].max_colors;
        if (ncolors > max_colors)
        {
            if (i % 2)
            {
                for (int c = max_colors; c < 10; c++)
                    colors[c] = false;
            }
            else
            {
                for (int k3 = ncolors - max_colors; k3--;)
                    colors[k3] = false;
            }
        }
        pools[i] = new S_ELEMENT[pool_sizes[i]];
        memset(pools[i], 0, pool_sizes[i] * sizeof(S_ELEMENT));
        int color = 0;
        int j = 0;
        while (j < pool_sizes[i])
        {
            if (!colors[color])
            {
                if (++color > 9)
                    color = 0;
                continue;
            }
            char buff[0x20];
            // STRING: GAME 0x634a80
            sprintf(buff, "%s1%d.i3d", names[i].name, color);
            if (++color > 9)
                color = 0;
            bool created = false;
            pools[i][j].car = (C_car *)act_mission->FrmActBuff_GetActor(buff, ACTOR_CAR);
            if (pools[i][j].car)
                pools[i][j].frame = pools[i][j].car->GetFrame();
            else
            {
                pools[i][j].frame = driver->CreateFrame(FRAME_MODEL);
                model_cache.OpenTrafficModel((I3D_model *)pools[i][j].frame, buff, 0, NULL, NULL, NULL);
                created = true;
            }
            pools[i][j].police = names[i].police;
            pools[i][j].mafia = false;
            if (!names[i].police)
                pools[i][j].mafia = names[i].mafia;
            pools[i][j].external = false;
            pools[i][j].no_lane_change = names[i].no_lane_change;
            // STRING: GAME 0x634a70
            pools[i][j].frame->SetName("traffic_element");
            pools[i][j].frame->SetOn(false);
            C_actor **p = new C_actor *;
            *p = pools[i][j].car;
            SetFrameActor(pools[i][j].frame, p);
            if (created)
            {
                pools[i][j].car = new C_car;
                pools[i][j].car->SetInitFlags(VEHINITF_NO_SLAIFS);
                pools[i][j].car->Init(pools[i][j].frame);
                pools[i][j].car->GameInit();
            }
            pools[i][j].car->SetNotSaved(true);
            pools[i][j].car->SetCutTime(42);
            pools[i][j].car->SetDetailFlags(0);
            pools[i][j].car->EnableSounds(true);
            pools[i][j].car->SetTrafficCar(true);
            pools[i][j].car->SetEnterProtect(true);
            pools[i][j].car->DeactivateCar(0);
            pools[i][j].active = false;
            act_mission->GetGame()->DelFrameForShadow(pools[i][j].frame, (E_shadow_type)1);
            pools[i][j].driver = new C_driver;
            pools[i][j].driver->SetCar(pools[i][j].car);
            // The car's driver models. Police: the two policemen "pol01" and "pol11"; the
            // mafia's cars: the models by the mafia's mask; the others': by the car's own civil mask.
            if (pools[i][j].police)
            {
                pools[i][j].car->SetPoliceCar(true);
                pools[i][j].driver_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                // STRING: GAME 0x634a64
                if (model_cache.OpenTrafficModel(pools[i][j].driver_model, "pol01.i3d", 0, NULL, NULL, NULL) == I3D_OK)
                {
                    C_actor::DebustizeFrame(pools[i][j].driver_model);
                    C_actor::NoShadowFrame(pools[i][j].driver_model);
                    // STRING: GAME 0x634a54
                    pools[i][j].driver_model->SetName("trf_car_driver1");
                    pools[i][j].driver_model->SetOn(true);
                    pools[i][j].driver_model->LinkTo(pools[i][j].frame, 0);
                    pools[i][j].driver_model->SetPos(pools[i][j].car->GetVSeats()[0].pos);
                    pools[i][j].driver_model->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
                    pools[i][j].driver_model->Update();
                    if (as1)
                    {
                        pools[i][j].driver_model->SetAnimation(as1, 0, 1.0f, I3DANIMOP_NONE);
                        pools[i][j].driver_model->Tick(100);
                        pools[i][j].driver_model->StopAnimation(0);
                    }
                }
                else
                {
                    pools[i][j].driver_model->Release();
                    pools[i][j].driver_model = NULL;
                }
                if (pools[i][j].car->GetNumSeats() > 1)
                {
                    pools[i][j].passenger_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                    if (model_cache.OpenTrafficModel(
                            pools[i][j].passenger_model, "pol11.i3d", 0, NULL, NULL, NULL) == I3D_OK)
                    {
                        C_actor::DebustizeFrame(pools[i][j].passenger_model);
                        C_actor::NoShadowFrame(pools[i][j].passenger_model);
                        // STRING: GAME 0x634a44
                        pools[i][j].passenger_model->SetName("trf_car_driver2");
                        pools[i][j].passenger_model->SetOn(true);
                        pools[i][j].passenger_model->LinkTo(pools[i][j].frame, 0);
                        pools[i][j].passenger_model->SetPos(pools[i][j].car->v_seats[1].pos);
                        pools[i][j].passenger_model->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
                        pools[i][j].passenger_model->Update();
                        if (as2)
                        {
                            pools[i][j].passenger_model->SetAnimation(as2, 0, 1.0f, I3DANIMOP_NONE);
                            pools[i][j].passenger_model->Tick(100);
                            pools[i][j].passenger_model->StopAnimation(0);
                        }
                    }
                    else
                    {
                        pools[i][j].passenger_model->Release();
                        pools[i][j].passenger_model = NULL;
                    }
                }
            }
            else if (pools[i][j].mafia)
            {
                pools[i][j].car->mafia_driven = true;
                pools[i][j].driver_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                std::vector<char *> models;
                mafiaCarDatabase.GetPlayersByCivilMask(TRAFFIC_CIVILMASK_MAFIA, &models);
                int num_models = models.size();
                const char *model_name;
                if (num_models)
                    model_name = models[rand() % num_models];
                else
                    model_name = "czena06.i3d";
                if (model_cache.OpenTrafficDriver(
                        pools[i][j].driver_model, model_name, 0, NULL, NULL, NULL) == I3D_OK)
                {
                    C_actor::DebustizeFrame(pools[i][j].driver_model);
                    C_actor::NoShadowFrame(pools[i][j].driver_model);
                    // STRING: GAME 0x634a28
                    pools[i][j].driver_model->SetName("trf_car_driver");
                    pools[i][j].driver_model->SetOn(true);
                    pools[i][j].driver_model->LinkTo(pools[i][j].frame, 0);
                    pools[i][j].driver_model->SetPos(pools[i][j].car->v_seats[0].pos);
                    pools[i][j].driver_model->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
                    pools[i][j].driver_model->Update();
                    if (as1)
                    {
                        pools[i][j].driver_model->SetAnimation(as1, 0, 1.0f, I3DANIMOP_NONE);
                        pools[i][j].driver_model->Tick(100);
                        pools[i][j].driver_model->StopAnimation(0);
                    }
                }
                else
                {
                    pools[i][j].driver_model->Release();
                    pools[i][j].driver_model = NULL;
                }
                if (pools[i][j].car->GetNumSeats() > 1)
                {
                    // Pick the passenger before CreateFrame, as at 0x4b7271.
                    if (num_models)
                        model_name = models[rand() % num_models];
                    else
                        model_name = "czena06.i3d";
                    pools[i][j].passenger_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                    if (model_cache.OpenTrafficModel(
                            pools[i][j].passenger_model, model_name, 0, NULL, NULL, NULL) == I3D_OK)
                    {
                        C_actor::DebustizeFrame(pools[i][j].passenger_model);
                        C_actor::NoShadowFrame(pools[i][j].passenger_model);
                        pools[i][j].passenger_model->SetName("trf_car_driver2");
                        pools[i][j].passenger_model->SetOn(true);
                        pools[i][j].passenger_model->LinkTo(pools[i][j].frame, 0);
                        pools[i][j].passenger_model->SetPos(pools[i][j].car->v_seats[1].pos);
                        pools[i][j].passenger_model->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
                        pools[i][j].passenger_model->Update();
                        if (as2)
                        {
                            pools[i][j].passenger_model->SetAnimation(as2, 0, 1.0f, I3DANIMOP_NONE);
                            pools[i][j].passenger_model->Tick(100);
                            pools[i][j].passenger_model->StopAnimation(0);
                        }
                    }
                    else
                    {
                        pools[i][j].passenger_model->Release();
                        pools[i][j].passenger_model = NULL;
                    }
                }
            }
            else
            {
                pools[i][j].driver_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                std::vector<char *> models;
                const uint civil_mask = mafiaCarDatabase.GetCivilMaskByModel(pools[i][j].car->GetModelName());
                mafiaCarDatabase.GetPlayersByCivilMask(civil_mask, &models);
                int num_models = models.size();
                const char *model_name;
                if (num_models)
                    model_name = models[rand() % num_models];
                else
                    model_name = "czena06.i3d";
                if (model_cache.OpenTrafficDriver(
                        pools[i][j].driver_model, model_name, 0, NULL, NULL, NULL) == I3D_OK)
                {
                    C_actor::DebustizeFrame(pools[i][j].driver_model);
                    C_actor::NoShadowFrame(pools[i][j].driver_model);
                    pools[i][j].driver_model->SetName("trf_car_driver");
                    pools[i][j].driver_model->SetOn(true);
                    pools[i][j].driver_model->LinkTo(pools[i][j].frame, 0);
                    pools[i][j].driver_model->SetPos(pools[i][j].car->v_seats[0].pos);
                    pools[i][j].driver_model->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
                    pools[i][j].driver_model->Update();
                    if (as1)
                    {
                        pools[i][j].driver_model->SetAnimation(as1, 0, 1.0f, I3DANIMOP_NONE);
                        pools[i][j].driver_model->Tick(100);
                        pools[i][j].driver_model->StopAnimation(0);
                    }
                }
                else
                {
                    pools[i][j].driver_model->Release();
                    pools[i][j].driver_model = NULL;
                }
            }
            if (pools[i][j].police)
                mafiaIndicators.RadarAddCar(pools[i][j].car, TRAFFIC_RADAR_POLICE);
            else if (pools[i][j].mafia)
                mafiaIndicators.RadarAddCar(pools[i][j].car, TRAFFIC_RADAR_MAFIA);
            else
                mafiaIndicators.RadarAddCar(pools[i][j].car, TRAFFIC_RADAR_CIVIL);
            j++;
        }
    }
    mafiaCarDatabase.UnloadDetails();
    if (as1)
        as1->Release();
    if (as2)
        as2->Release();
    player = act_mission->GetGame()->GetPlayer();
    roads = act_mission->GetRoads();
    for (int c = roads->crossings.size(); c--;)
    {
        for (int l = 4; l--;)
        {
            roads->crossings[(ushort)c].lanes[l].count = 0;
            for (int s = 4; s--;)
            {
                roads->crossings[(ushort)c].lanes[l].lane[s].count[1] = 0;
                roads->crossings[(ushort)c].lanes[l].lane[s].count[0] = 0;
            }
        }
    }
    if (v_bridges.size() < 1)
    {
        std::vector<C_actor *> &all = act_mission->GetActors();
        for (int n2 = all.size(); n2--;)
        {
            if (all[n2]->GetType() == ACTOR_BRIDGE)
            {
                S_BRIDGE bridge;
                C_actor *const *list = all.begin();
                bridge.bridge = list[n2];
                ushort node = roads->GetNearNode(list[n2]->GetWorldPos()) & NEARNODE_INDEX;
                // Reload the actors after GetNearNode. Keep a reference to the crossing so
                // GetWorldPos runs before its coordinates are read (0x4b7de1).
                list = all.begin();
                const S_vector &point = roads->crossings[roads->nodes[node].cross0].pos;
                const S_vector d0 = point - list[n2]->GetWorldPos();
                const S_vector d1 = roads->crossings[roads->nodes[node].cross1].pos - all[n2]->GetWorldPos();
                // Group X with Z before adding Y (0x4b7e4d). The nearer crossing can change on a tie.
                if ((d0.z * d0.z + d0.x * d0.x) + d0.y * d0.y <
                    (d1.z * d1.z + d1.x * d1.x) + d1.y * d1.y)
                    bridge.node = roads->nodes[node & NEARNODE_INDEX].cross0;
                else
                    bridge.node = roads->nodes[node & NEARNODE_INDEX].cross1;
                v_bridges.push_back(bridge);
            }
        }
    }
    for (int n3 = C_actor::GetGlobalActors().size(); n3--;)
    {
        std::vector<C_actor *> &roster = C_actor::GetGlobalActors();
        if (roster[n3]->GetType() == ACTOR_CAR)
        {
            // STRING: GAME 0x634a1c
            if (!strncmp("Corle auto", roster[n3]->GetFrame()->GetName(), 10))
            {
                const int &v = atoi(C_actor::GetGlobalActors()[n3]->GetFrame()->GetName() + 10);
                if (v > cores_count)
                    cores_count = v + 1;
            }
        }
    }
    unknown_25c = true;
    dame_slofika_vcil = false;
    scipni_vcil = false;
}

// FUNCTION: GAME 0x4b8010
void C_traffic_car::GameDone()
{
    v_bridges.clear();
    if (elems)
    {
        v_elems_parking.clear();
        for (int i = num_elems; i--;)
        {
            S_ELEMENT *elem = elems[i];
            if (elem && elem->active)
                DeactivateElem(i, true);
        }
        if (pool_sizes && pools)
        {
            for (int name = num_names; name--;)
            {
                int n = pool_sizes[name];
                if (n)
                {
                    for (int idx = n; idx--;)
                    {
                        if (pools[name] && pools[name][idx].frame)
                        {
                            I3D_frame *frame = pools[name][idx].frame;
                            for (int k = v_elems.size(); k--;)
                            {
                                if (v_elems[k]->frame == frame)
                                {
                                    v_elems.erase(v_elems.begin() + k);
                                    break;
                                }
                            }
                            delete pools[name][idx].driver;
                            act_mission->FrmActBuff_StoreActor(pools[name][idx].car, true);
                            if (pools[name][idx].driver_model)
                            {
                                pools[name][idx].driver_model->LinkTo(NULL, 0);
                                pools[name][idx].driver_model->Release();
                            }
                            if (pools[name][idx].passenger_model)
                            {
                                pools[name][idx].passenger_model->LinkTo(NULL, 0);
                                pools[name][idx].passenger_model->Release();
                            }
                        }
                        if (pools[name])
                            pools[name][idx].frame = NULL;
                    }
                }
                if (pools[name])
                {
                    delete[] pools[name];
                    pools[name] = NULL;
                }
            }
        }
    }
    if (pools)
    {
        delete[] pools;
        pools = NULL;
    }
    if (pool_sizes)
    {
        delete[] pool_sizes;
        pool_sizes = NULL;
    }
    if (elems)
    {
        delete[] elems;
        elems = NULL;
    }
    for (int ext = v_elems_external.size(); ext--;)
    {
        if (v_elems_external[ext]->driver)
            delete v_elems_external[ext]->driver;
        if (v_elems_external[ext]->driver_model)
        {
            act_mission->GetGame()->DelDriverMan(v_elems_external[ext]->driver_model);
            v_elems_external[ext]->driver_model->LinkTo(NULL, 0);
            v_elems_external[ext]->driver_model->Release();
            v_elems_external[ext]->driver_model = NULL;
        }
        if (v_elems_external[ext]->passenger_model)
        {
            act_mission->GetGame()->DelDriverMan(v_elems_external[ext]->passenger_model);
            v_elems_external[ext]->passenger_model->LinkTo(NULL, 0);
            v_elems_external[ext]->passenger_model->Release();
            v_elems_external[ext]->passenger_model = NULL;
        }
        if (!act_mission->GetGame()->GetShvestky()->FreeTempCar(v_elems_external[ext]->car))
        {
            act_mission->GetGame()->AddTemporaryActor(v_elems_external[ext]->car);
            act_mission->GetGame()->RemoveTemporaryActor(v_elems_external[ext]->car);
            ChlupatejVystrik();
        }
        delete v_elems_external[ext];
    }
    for (int m = v_mafian.size(); m--;)
        act_mission->GetGame()->GetSledovacka()->RemoveCar(v_mafian[m].car);
    v_mafian.clear();
    v_elems_external.clear();
    C_actor::GameDone();
}

// The model of a traffic car's driver the player throws out of the car (PS2 name, Czech), which the traffic gives up
// (the element's driver model out of the cache, the car's owner cleared): NULL for a car not of the traffic's
// FUNCTION: GAME 0x4b8480
I3D_frame *C_traffic_car::Corovacka(C_car *car)
{
    int i = v_elems.size();
    while (i--)
    {
        if (v_elems[i]->car == car)
            break;
    }
    if (i >= 0)
    {
        v_car_corovacka.push_back(car);
        S_ELEMENT *elem = v_elems[i];
        I3D_model *model = elem->passenger_model;
        if (model)
            elem->passenger_model = NULL;
        else
            model = elem->driver_model;
        act_mission->GetGame()->DelDriverMan(model);
        model->SetOn(false);
        model->Update();
        v_elems[i]->driver_out = true;
        v_elems[i]->car->SetOwner(NULL, 0, 0.0f);
        return model;
    }
    return NULL;
}

// FUNCTION: GAME 0x4b8540
std::vector<C_traffic_car::S_ELEMENT *> &C_traffic_car::GetParkingCars()
{
    return v_elems_parking;
}

// The model of a pedestrian walks to the car (PS2 name, Czech): the traffic's car of the model's becomes its, false
// where the car isn't one of the traffic's
// FUNCTION: GAME 0x4b8550
bool C_traffic_car::ChodDoRici(I3D_model *model, C_car *car)
{
    int index = v_elems.size();
    while (index--)
    {
        if (v_elems[index]->car == car)
            break;
    }
    if (index >= 0)
    {
        int parking = v_elems_parking.size();
        while (parking--)
        {
            if (v_elems_parking[parking]->car == car)
                break;
        }
        if (parking < 0)
        {
            int taken = v_car_corovacka.size();
            while (taken--)
            {
                if (v_car_corovacka[taken] == car)
                    break;
            }
            if (taken < 0)
                return false;
            v_car_corovacka.erase(v_car_corovacka.begin() + taken);
        }
        else
            v_elems_parking.erase(v_elems_parking.begin() + parking);
        v_elems[index]->getting_in = true;
        v_elems[index]->driver_out = false;
        if (v_elems[index]->passenger_model)
        {
            act_mission->GetGame()->DelDriverMan(v_elems[index]->passenger_model);
            v_elems[index]->passenger_model->LinkTo(NULL, 0);
            v_elems[index]->passenger_model->Release();
            v_elems[index]->passenger_model = NULL;
        }
        v_elems[index]->passenger_model = model;
        v_elems[index]->car->SetOwner(NULL, 0, 0.0f);
        v_elems[index]->car->SetSeatMass(0, 10.0f);
        v_elems[index]->driver->traffic_orders &= ~DRIVER_ORDER_PARK;
        v_elems[index]->driver->flags &= ~DRIVER_FLAGS_PARKED;
        if (v_elems[index]->driver->GetPath()[v_elems[index]->driver->GetNextNode()].cur_lane > 0)
            v_elems[index]->driver->path[v_elems[index]->driver->next_node].cur_lane--;
        if (v_elems[index]->driver->path[v_elems[index]->driver->next_node - 1].cur_lane > 0)
            v_elems[index]->driver->path[v_elems[index]->driver->next_node - 1].cur_lane--;
        bool b1, b2, b3, b4;
        if (v_elems[index]->car->GetSeatProperty(0, b1, b2, b3, b4))
        {
            int id = C_human::GetAnimIDForUseCar(b1, b2, b3, b4, false, false);
            S_vector pos, dir;
            v_elems[index]->car->GetPlacementFromTCK(0, id, pos, dir);
            model->SetPos(pos);
            model->SetDir(dir, 0.0f);
            model->Update();
            v_elems[index]->anims.Init(model);
            int anim = GetAnimIndex(id);
            S_anim_info *info = NULL;
            if (anim > -1)
                info = &_anim_info_[anim];
            if (info)
            {
                v_elems[index]->anims.SetAnim(info->name, false, false, true, 4.0f, 0.0f, true, false, NULL,
                    false, -1);
                v_elems[index]->car->OpenDoor(0, 1.0f, false);
                v_elems[index]->door_anim_on = true;
            }
            v_elems[index]->car->SetEnterProtect1(0, false);
            v_elems[index]->car->LockVehicle(true);
            v_elems[index]->car->SetDriver(true);
        }
        return true;
    }
    return false;
}

// The traffic's cars put the police's (PS2 name, Czech slang; static, the actor in ecx, the vector in edx): for up to
// max_cars of them, the last first (only car's where given) that are within range_sq (a square) of the
// actor, with in_front also ahead of the car, and in the clear, a free car of the road blocks of the same model, or a
// new one of its model, takes the place and the speed; each is added to cars and counted in chlupac_count
// FUNCTION: GAME 0x4b8940
void C_traffic_car::HulaaaaaMuf(C_actor *act, std::vector<C_car *> &cars, int max_cars, bool in_front, C_car *car,
    float range_sq)
{
    int index = v_elems.size();
    while (index-- && max_cars > 0)
    {
        if (car && v_elems[index]->car != car && !v_elems[index]->car->driver_killed)
            continue;
        if (!v_elems[index]->police)
            continue;
        if (!v_elems[index]->active)
            continue;
        if (!v_elems[index]->frame)
            continue;
        if (act)
        {
            if (in_front)
            {
                S_vector p = v_elems[index]->car->GetPos();
                const S_vector &d = act->GetWorldPos() - p;
                float distance_sq = d.Magnitude2();
                if (distance_sq > range_sq)
                    continue;
                const S_vector &dir = v_elems[index]->car->GetModelDir();
                if ((d.y * dir.y + d.z * dir.z) + d.x * dir.x < 0.0f)
                    continue;
                // Keep the front vector constructor at 0x4b8a54 out of line without splitting cars.push_back.
                VC6_LIMIT_INLINING(1);
                if (gifCollision.TestLineHStatic(v_elems[index]->car->GetVehiclePos(), d, NULL, NULL, 0))
                    continue;
            }
            else
            {
                S_vector p = v_elems[index]->car->GetPos();
                const S_vector &d = act->GetWorldPos() - p;
                if (d.Magnitude2() > range_sq)
                    continue;
                if (gifCollision.TestLineHStatic(v_elems[index]->car->GetVehiclePos(), d, NULL, NULL, 0))
                    continue;
            }
        }
        C_car *new_car = act_mission->GetGame()->GetShvestky()->MasVolnouPlecku(v_elems[index]->car->GetModelName());
        if (!new_car)
        {
            new_car = new C_car;
            if (!new_car)
                continue;
            I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            if (model)
            {
                char name[128];
                // STRING: GAME 0x634a9c
                sprintf(name, "%s0%d.i3d", v_elems[index]->car->GetModelName(), v_elems[index]->car->GetColor());
                if (model_cache.Open(model, name, 0, NULL, NULL, NULL) == I3D_OK)
                {
                    char car_name[128];
                    // STRING: GAME 0x634a8c
                    sprintf(car_name, "Police auto%d", cores_count++);
                    model->SetName(car_name);
                    if (!new_car->Init(model))
                    {
                        new_car->Release();
                        new_car = NULL;
                        model->Release();
                    }
                    else
                    {
                        model->LinkTo(act_mission->GetScene()->GetPrimarySector(), 0);
                        model->SetPos(v_elems[index]->frame->GetWorldPos());
                        model->SetRot(v_elems[index]->frame->GetWorldRot());
                        act_mission->GetGame()->AddTemporaryActor(new_car);
                        new_car->not_saved = true;
                        model->Release();
                        new_car->DeactivateCar(0);
                        new_car->SetTemporary(true);
                    }
                }
                else
                {
                    new_car->Release();
                    new_car = NULL;
                    model->Release();
                }
            }
            else
            {
                new_car->Release();
                new_car = NULL;
            }
        }
        else
        {
            if (new_car->GetActState() == ACTSTATE_NONE)
                MessageBeep(-1);
            new_car->GetFrame()->SetOn(true);
            new_car->GetFrame()->LinkTo(act_mission->GetScene()->GetPrimarySector(), 0);
            new_car->GetFrame()->SetPos(v_elems[index]->frame->GetWorldPos());
            new_car->GetFrame()->SetRot(v_elems[index]->frame->GetWorldRot());
        }
        if (new_car)
        {
            new_car->Reset(0.0f, true);
            new_car->SetFuel(new_car->GetTankSize());
            new_car->SetVelocity(v_elems[index]->car->GetVelocityRef());
            new_car->SetAngularVelocity(v_elems[index]->car->GetAngularVelocity());
            new_car->reset_at_rest = false;
            new_car->SetEngineOn(true, true);
            v_elems[index]->taken_over = true;
            v_elems[index]->car->SetMainLights(false);
            chlupac_count++;
            cars.push_back(new_car);
            max_cars--;
        }
    }
}

// The traffic car's driver gets angry at the car that hit it (PS2 name, Czech slang): the police are told where the
// element is a parked one, not yet angry
// FUNCTION: GAME 0x4b9460
void C_traffic_car::CoDelasTyCuraku(C_car *car, C_actor *act, float f)
{
    int i = v_elems.size();
    while (i--)
    {
        S_ELEMENT *elem = v_elems[i];
        if (elem->car == car && elem->police && !elem->taken_over)
        {
            act_mission->GetGame()->GetShvestky()->StrcilJsemHoPoldumDoVyfuku(act, car, f);
            break;
        }
    }
}

// PS2 name, the second one: the same car, hit by the player's car (or the player's), and hard enough, is given
// to Krles
// FUNCTION: GAME 0x4b94d0
void C_traffic_car::CoDelasTyCuraku1(C_car *car, C_actor *act, float f)
{
    int i = v_elems.size();
    while (i--)
    {
        S_ELEMENT *elem = v_elems[i];
        if (elem->car == car)
        {
            bool player;
            if (act->GetType() == ACTOR_CAR)
                player = ((C_car *)act)->IsDrivenByPlayer();
            else
                player = (C_human *)act == act_mission->GetGame()->GetPlayer();
            if (elem->mafia && player && !elem->taken_over)
            {
                if (f > 5.0f)
                    Krles(car, act);
                break;
            }
        }
    }
}

// A count of the traffic's down by one, at least 0 (PS2 name, Czech slang)
// FUNCTION: GAME 0x4b9560
void C_traffic_car::ChlupatejVystrik()
{
    chlupac_count--;
    if (chlupac_count < 0)
        chlupac_count = 0;
}

// The traffic's other count down by one, at least 0 (PS2 name)
// FUNCTION: GAME 0x4b9580
void C_traffic_car::MafianVystrik()
{
    mafian_count--;
    if (mafian_count < 0)
        mafian_count = 0;
}

// A traffic car the actor hit is taken over by the mafia (PS2 name; static, the car in ecx, the actor in edx): a new
// car of the same model stands in its place with its speed (named "Mafian car<n>", a temporary actor), with the
// element's first and second driver models made two mafiosi in its seats ("mafian0" and "mafian1"; the elements
// without a second one have one), armed from a roll of the weapons, in one group, told of the attack (the car's driver
// where the actor is a car); the old car's dynamic collisions and lights go off and its element is marked. The new
// car and its mafiosi go on the list of the mafia's (S_MAFIAN) and the car hunts the actor. Nothing happens to a car
// whose driver is dead.
// FUNCTION: GAME 0x4b95a0
void C_traffic_car::Krles(C_actor *act1, C_actor *act2)
{
    for (int i = v_elems.size(); i--;)
    {
        if (v_elems.begin()[i]->car != act1)
            continue;
        if (v_elems.begin()[i]->car->IsDriverKilled())
            return;
        C_car *car = new C_car;
        if (car)
        {
            I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            if (model)
            {
                char model_file[128];
                sprintf(model_file, "%s0%d.i3d", v_elems.begin()[i]->car->GetModelName(), v_elems.begin()[i]->car->GetColor());
                if (model_cache.OpenForTakeover(model, model_file, 0, NULL, NULL, NULL) == I3D_OK)
                {
                    char car_name[128];
                    // STRING: GAME 0x634ab8
                    sprintf(car_name, "Mafian car%d", cores_count++);
                    model->SetName(car_name);
                    if (!car->Init(model))
                    {
                        car->Release();
                        model->Release();
                        continue;
                    }
                    model->LinkTo(act_mission->GetScene()->GetPrimarySector(), 0);
                    car->DeactivateCar(0);
                    model->SetPos(v_elems.begin()[i]->frame->GetWorldPos());
                    model->SetRot(v_elems.begin()[i]->frame->GetWorldRot());
                    act_mission->GetGame()->AddTemporaryActor(car);
                    car->not_saved = true;
                    car->temporary = true;
                    car->Reset(0.0f, true);
                    float fuel = car->tank_size;
                    car->SetFuel(fuel);
                    car->SetVelocity(v_elems.begin()[i]->car->velocity);
                    car->SetAngularVelocity(v_elems.begin()[i]->car->angular_velocity);
                    car->reset_at_rest = false;
                    car->SetEngineOn(true, true);
                    car->mafia_car = true;
                    v_elems.begin()[i]->taken_over = true;
                    v_elems.begin()[i]->car->SetDynamicCollsOff(true);
                    v_elems.begin()[i]->car->SetMainLights(false);
                    S_MAFIAN mafian;
                    mafian.car = car;
                    S_GameItem item;
                    item.using_object = NULL;
                    C_actor *attacker;
                    if (act2->type == ACTOR_CAR)
                        attacker = ((C_car *)act2)->GetOwner(0);
                    else
                        attacker = act2;
                    float damage = 1000.0f;
                    I3D_model *human_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                    human_model->Duplicate(v_elems.begin()[i]->driver_model);
                    // STRING: GAME 0x634ab0
                    human_model->SetName("mafian0");
                    human_model->SetOn(true);
                    C_entity *human = new C_entity;
                    human->voice_type = rnd(2) + HUMAN_VOICE_POLICE;
                    human->max_properties[HUMAN_PROPERTY_SPEED] = 1.1f;
                    human->Init(human_model);
                    human->traffic = new S_human_traffic;
                    memset(human->traffic, 0, sizeof(S_human_traffic));
                    human->traffic->traffic_frame = true;
                    human->human_type = HUMAN_TYPE_MAFIA;
                    human->max_properties[HUMAN_PROPERTY_MORALE] = 1.0f;
                    human->max_properties[HUMAN_PROPERTY_AGGRESIVITY] = 1.0f;
                    human->max_properties[HUMAN_PROPERTY_SHOOTING] = 0.9f;
                    act_mission->GetGame()->AddTemporaryActor(human);
                    int roll = rand() % 100;
                    if (roll < 30)
                    {
                        item.id = GAMEITEM_SW_MP;
                        item.ammo_loaded = 6;
                        item.ammo_spare = 30;
                    }
                    else if (roll < 60)
                    {
                        item.id = GAMEITEM_COLT_1911;
                        item.ammo_loaded = 7;
                        item.ammo_spare = 35;
                    }
                    else if (roll < 80)
                    {
                        item.id = GAMEITEM_SW_MAGNUM;
                        item.ammo_loaded = 6;
                        item.ammo_spare = 30;
                    }
                    else if (roll < 90)
                    {
                        item.id = GAMEITEM_THOMPSON;
                        item.ammo_loaded = 50;
                        item.ammo_spare = 200;
                    }
                    else
                    {
                        item.id = GAMEITEM_SAWED_OFF;
                        item.ammo_loaded = 8;
                        item.ammo_spare = 32;
                    }
                    human->inventory.Insert(&item, false);
                    human->inventory.Holster(NULL, true, false);
                    human->ChangeWeaponModel();
                    human->not_saved = true;
                    human->ResetState();
                    human->Intern_UseCar(car, 0);
                    human->frame->SetOn(true);
                    human_model->Release();
                    car->SetOwner(human, 0, 80.0f);
                    ai_group *group = AIManager.groups.GetGroup(AIManager.groups.NewGroup());
                    group->Add(human, 0);
                    mafian.human1 = human;
                    human->score_bonus = true;
                    human->Event(attacker, ENTITY_EVENT_UNDER_ATTACK, &damage);
                    if (v_elems.begin()[i]->passenger_model)
                    {
                        human_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                        human_model->Duplicate(v_elems.begin()[i]->passenger_model);
                        // STRING: GAME 0x634aa8
                        human_model->SetName("mafian1");
                        human_model->SetOn(true);
                        human = new C_entity;
                        human->voice_type = rnd(2) + HUMAN_VOICE_POLICE;
                        human->max_properties[HUMAN_PROPERTY_SPEED] = 1.1f;
                        human->Init(human_model);
                        human->traffic = new S_human_traffic;
                        memset(human->traffic, 0, sizeof(S_human_traffic));
                        human->traffic->traffic_frame = true;
                        human->human_type = HUMAN_TYPE_MAFIA;
                        human->max_properties[HUMAN_PROPERTY_MORALE] = 1.0f;
                        human->max_properties[HUMAN_PROPERTY_AGGRESIVITY] = 1.0f;
                        human->max_properties[HUMAN_PROPERTY_SHOOTING] = 0.9f;
                        act_mission->GetGame()->AddTemporaryActor(human);
                        roll = rand() % 100;
                        if (roll < 30)
                        {
                            item.id = GAMEITEM_SW_MP;
                            item.ammo_loaded = 6;
                            item.ammo_spare = 30;
                        }
                        else if (roll < 60)
                        {
                            item.id = GAMEITEM_COLT_1911;
                            item.ammo_loaded = 7;
                            item.ammo_spare = 35;
                        }
                        else if (roll < 80)
                        {
                            item.id = GAMEITEM_SW_MAGNUM;
                            item.ammo_loaded = 6;
                            item.ammo_spare = 30;
                        }
                        else if (roll < 90)
                        {
                            item.id = GAMEITEM_THOMPSON;
                            item.ammo_loaded = 50;
                            item.ammo_spare = 200;
                        }
                        else
                        {
                            item.id = GAMEITEM_SAWED_OFF;
                            item.ammo_loaded = 8;
                            item.ammo_spare = 32;
                        }
                        human->inventory.Insert(&item, false);
                        human->inventory.Holster(NULL, true, false);
                        human->ChangeWeaponModel();
                        human->not_saved = true;
                        human->ResetState();
                        human->Intern_UseCar(car, 1);
                        human->frame->SetOn(true);
                        human_model->Release();
                        car->SetOwner(human, 1, 80.0f);
                        group->Add(human, 0);
                        mafian.human2 = human;
                        human->score_bonus = true;
                        human->Event(attacker, ENTITY_EVENT_UNDER_ATTACK, &damage);
                    }
                    else
                        mafian.human2 = NULL;
                    v_mafian.push_back(mafian);
                    act_mission->GetGame()->GetSledovacka()->AddCarHunt(car, attacker, SLEDF_ROBERTEK, 20,
                        S_vector(0.0f, 0.0f, 0.0f), 1.0f);
                    mafian_count++;
                    model->Release();
                }
                else
                {
                    car->Release();
                    model->Release();
                }
            }
            else
                car->Release();
        }
    }
}

// The car the human gets into: a traffic car is replaced by a new car of the same model, which takes over its place,
// speed and fuel (PS2 name, Czech slang; the car in ecx)
// FUNCTION: GAME 0x4ba300
C_car *C_traffic_car::SebraliMiKaaaruSvine(C_car *car)
{
    for (int i = v_elems.size(); i--;)
    {
        if (v_elems[i]->car != car)
            continue;
        if (v_elems[i]->swapped)
        {
            float t = car->GetTankSize();
            car->SetFuel(t * (rnd() * 0.8f) + 0.02f);
            car->SetActualLevel(car->GetActualLevel());
            return car;
        }
        C_car *copy = new C_car;
        if (copy)
        {
            I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            if (model)
            {
                char name[128];
                sprintf(name, "%s0%d.i3d", v_elems[i]->car->GetModelName(), v_elems[i]->car->GetColor());
                if (model_cache.OpenFrame(model, name, 0, NULL, NULL, NULL) == I3D_OK)
                {
                    char model_name[128];
                    // STRING: GAME 0x634ac8
                    sprintf(model_name, "Corle auto%d", cores_count++);
                    model->SetName(model_name);
                    model->LinkTo(act_mission->GetScene()->GetPrimarySector(), 0);
                    model->SetPos(v_elems[i]->frame->GetWorldPos());
                    model->SetRot(v_elems[i]->frame->GetWorldRot());
                    if (copy->Init(model))
                    {
                        copy->InitCar(&v_elems[i]->car->init, 0);
                        act_mission->GetGame()->AddTemporaryActor(copy);
                        copy->SetTemporary(true);
                        copy->SetVelocity(v_elems[i]->car->GetVelocityRef());
                        copy->SetAngularVelocity(v_elems[i]->car->GetAngularVelocity());
                        copy->SetResetAtRest(false);
                        copy->SetEngineOn(v_elems[i]->car->GetEngineOn(), true);
                        v_elems[i]->taken_over = true;
                        v_elems[i]->car->SetMainLights(false);
                        v_elems[i]->frame->SetOn(false);
                        v_elems[i]->car->SetEnterProtect(true);
                        model->Release();
                        float t = copy->GetTankSize();
                        copy->SetFuel(t * (rnd() * 0.8f) + 0.02f);
                        return copy;
                    }
                }
                model->Release();
                copy->Release();
                return NULL;
            }
            copy->Release();
            return NULL;
        }
    }
    return car;
}

// The traffic's cars on the bridge (PS2 name): those whose driver's path is at the bridge's road node, or just
// after it
// FUNCTION: GAME 0x4ba930
int C_traffic_car::GetBridgeCarCount(C_actor *bridge)
{
    int count = 0;
    int i = v_bridges.size();
    while (i--)
    {
        if (v_bridges[i].bridge == bridge)
            break;
    }
    if (i >= 0)
    {
        ushort node = v_bridges[i].node;
        int j = v_elems.size();
        while (j--)
        {
            C_driver *driver = v_elems[j]->driver;
            uint next = driver->GetNextNode();
            if (driver->GetPath()[next].road_node == node ||
                (next > 0 && driver->GetPath()[next - 1].road_node == node))
                count++;
        }
    }
    return count;
}

// The final jump at 0x4ba926 returns to the shared epilogue at 0x4ba39a.
// Five alignment bytes separate the 0x62b-byte body from GetBridgeCarCount.
// GLOBAL: GAME 0x4ba92b
// C_traffic_car_SebraliMiKaaaruSvine_unknown_4ba92b

// FUNCTION: GAME 0x4ba9c0
bool C_traffic_car::IsPossibleColl(C_actor *act, S_vector v1, S_vector v2, float f, float &dist, C_actor **coll)
{
    dist = FLT_MAX;
    bool result = false;
    C_actor *hit;
    float d;
    int i = v_elems.size();
    while (i--)
    {
        if (v_elems[i]->active && v_elems[i]->car != act)
        {
            hit = NULL;
            bool res = v_elems[i]->car->IsPossibleColl(act, v1, v2, f, d, &hit);
            if (res && d > 1.0f)
                res = false;
            result |= res;
            if (res && d < dist)
            {
                dist = d;
                if (coll)
                    *coll = hit;
            }
        }
    }
    return result;
}

// An explosion's (or any hit's) range: the traffic's cars within v3's x of v2 are hit, the nearer the harder
// FUNCTION: GAME 0x4baad0
bool C_traffic_car::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    int i = v_elems.size();
    while (i--)
    {
        if (v_elems[i]->active)
        {
            S_vector d = v_elems[i]->car->GetPos() - v2;
            float mag = d.Magnitude();
            if (mag < v3.x)
            {
                d.Normalize();
                v_elems[i]->car->Hit(type, d, v2, v2, (1.0f - mag / v3.x) * f, act, u, frm);
            }
        }
    }
    return true;
}

// PS2 name: the car of the parking cars that would run the point over (this isn't read)
// FUNCTION: GAME 0x4bad30
C_car *C_traffic_car::ChcesMeSejmout(const S_vector &pos)
{
    int i = v_elems.size();
    while (i--)
    {
        if (v_elems[i]->active)
        {
            C_car *car = v_elems[i]->car->ChcesMeSejmout(pos, 0.0f);
            if (car)
                return car;
        }
    }
    return NULL;
}

// PS2 name (Czech): the elements that are parked are all given up
// FUNCTION: GAME 0x4bad80
void C_traffic_car::TakATedSiVasKupim_Vsecky()
{
    for (int i = 0; i < num_elems; i++)
    {
        S_ELEMENT *elem;
        if (elems && (elem = elems[i]) && elem->active && elem->external)
            DeactivateElem(i, false);
    }
}

// A traffic car hit by a tile (PS2 name, Czech): its driver's model dies where the tile hit it
// FUNCTION: GAME 0x4badd0
void C_traffic_car::DostalJsemRanuKachlou(C_car *car, I3D_frame *frm)
{
    int i = v_elems.size();
    while (i--)
    {
        if (v_elems[i]->car == car)
        {
            S_ELEMENT *elem = v_elems[i];
            I3D_model *model = elem->driver_model;
            if (model != frm)
            {
                if (elem->passenger_model != frm)
                    return;
                model = elem->passenger_model;
            }
            act_mission->GetGame()->DelDriverMan(model);
            v_elems[i]->anims.Init(model);
            // STRING: GAME 0x634ad8
            v_elems[i]->anims.SetAnim("smrt auto ridic01.I3D", false, false, true, 4.0f, 0.0f, false, false, NULL,
                false, -1);
            uint time, length;
            v_elems[i]->anims.GetActiveAnimTime(time, length);
            v_elems[i]->anims.Tick(length);
            elem = v_elems[i];
            if (elem->driver_model == frm)
                elem->car->SetDriverKilled(true);
            break;
        }
    }
}

// PS2 name (Czech): the player's driving car is taken over
// by the traffic as one of its own, its seats' humans put out of the game. False where the traffic has none or no road
// leads the car on.
// FUNCTION: GAME 0x4baec0
bool C_traffic_car::NoTakMiTedaDajTuPleckuJaJuOdvezu(C_car *car)
{
    if (!v_elems.size())
        return false;
    for (int i = v_elems_external.size(); i--;)
    {
        if (v_elems_external[i]->car == car)
            return true;
    }
    for (int j = v_elems.size(); j--;)
    {
        if (v_elems[j]->car == car || v_elems[j]->orig_car == car)
            return true;
    }
    ChlupatejVystrik();
    C_driver *drv = new C_driver;
    C_roads *roads = act_mission->GetRoads();
    ushort node = roads->GetNearNode(car->GetPos()) | NEARNODE_FLAG;
    ushort next = roads->GetNodes()[node & NEARNODE_INDEX].conns[0];
    if (!(next & NEARNODE_FLAG))
        next = roads->GetNodes()[node & NEARNODE_INDEX].conns[1];
    S_vector pos[2];
    pos[0] = roads->GetNodes()[node & NEARNODE_INDEX].pos;
    pos[1] = roads->GetNodes()[next & NEARNODE_INDEX].pos;
    S_vector dir;
    dir = pos[0] - pos[1];
    S_vector cd = car->GetDir();
    if (dir.Dot(cd) < 0.0f)
    {
        ushort tmp = node;
        node = next;
        next = tmp;
        dir = -dir;
    }
    dir.Normalize();
    drv->SetNextNode(1);
    drv->SetPathEnding(false);
    if (!roads->NPC_FindPathFromNodeToCross(next & NEARNODE_INDEX, dir, &drv->GetPath()))
    {
        delete drv;
        return false;
    }
    S_road_lanes *lanes = drv->GetPath()[0].lanes;
    int type2 = 0;
    for (int l = 0; l < 4; l++)
    {
        if (lanes->lane[l].type == LANE_TRAFFIC)
            type2++;
    }
    if (!type2)
    {
        delete drv;
        return false;
    }
    rand();
    ushort cross = drv->GetPath()[drv->GetPath().size() - 1].road_node ==
        roads->GetNodes()[node & NEARNODE_INDEX].cross0 ? roads->GetNodes()[node & NEARNODE_INDEX].cross1 :
        roads->GetNodes()[node & NEARNODE_INDEX].cross0;
    if (cross == NEARNODE_NONE)
    {
        delete drv;
        return false;
    }
    delete drv;
    S_ELEMENT *elem = new S_ELEMENT;
    memset(elem, 0, sizeof(S_ELEMENT));
    elem->frame = car->GetFrame();
    elem->no_lane_change = true;
    elem->car = car;
    elem->car->SetCutTime(42);
    elem->driver = new C_driver;
    elem->driver->SetCar(elem->car);
    elem->external = true;
    elem->police = true;
    elem->car->SetPoliceCar(true);
    elem->car->SetTrafficCar(true);
    mafiaIndicators.RadarAddCar(elem->car, TRAFFIC_RADAR_POLICE);
    act_mission->GetGame()->GetShvestky()->DelDoRiciActor(car);
    int n;
    for (n = car->GetSeats().size(); n; )
    {
        n--;
        if (car->GetOwner(n))
            act_mission->GetGame()->GetShvestky()->DelDoRiciActor(car->GetOwner(n));
    }
    I3D_animation_set *set1 = NULL;
    int index = GetAnimIndex(ANIM_AUTO_RIDIC_STATIV);
    if (index > -1)
        anim_cache.Create(_anim_info_[index].name, &set1, NULL, NULL);
    I3D_animation_set *set2 = NULL;
    ushort index2 = GetAnimIndex(ANIM_AUTO_SPOL_STATIV);
    if (index2 > -1)
        anim_cache.Create(_anim_info_[index2].name, &set2, NULL, NULL);
    if (car->GetOwner(0))
    {
        elem->car->SetSeatMass(0, 10.0f);
        elem->driver_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
        elem->driver_model->Duplicate(car->GetOwner(0)->GetFrame());
        C_actor::DebustizeFrame(elem->driver_model);
        C_actor::NoShadowFrame(elem->driver_model);
        elem->driver_model->SetName("trf_car_driver1");
        elem->driver_model->SetOn(true);
        elem->driver_model->LinkTo(elem->frame, 0);
        elem->driver_model->SetPos(elem->car->v_seats[0].pos);
        S_vector fwd(0.0f, 0.0f, 1.0f);
        elem->driver_model->SetDir(fwd, 0.0f);
        elem->driver_model->Update();
        if (set1)
        {
            elem->driver_model->SetAnimation(set1, 0, 1.0f, I3DANIMOP_NONE);
            elem->driver_model->Tick(100);
            elem->driver_model->StopAnimation(0);
        }
    }
    if (car->GetOwner(1))
    {
        elem->car->SetSeatMass(1, 10.0f);
        elem->passenger_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
        elem->passenger_model->Duplicate(car->GetOwner(1)->GetFrame());
        C_actor::DebustizeFrame(elem->passenger_model);
        C_actor::NoShadowFrame(elem->passenger_model);
        elem->passenger_model->SetName("trf_car_driver2");
        elem->passenger_model->SetOn(true);
        elem->passenger_model->LinkTo(elem->frame, 0);
        elem->passenger_model->SetPos(elem->car->v_seats[1].pos);
        S_vector fwd(0.0f, 0.0f, 1.0f);
        elem->passenger_model->SetDir(fwd, 0.0f);
        elem->passenger_model->Update();
        if (set2)
        {
            elem->passenger_model->SetAnimation(set2, 0, 1.0f, I3DANIMOP_NONE);
            elem->passenger_model->Tick(100);
            elem->passenger_model->StopAnimation(0);
        }
    }
    if (set1)
        set1->Release();
    if (set2)
        set2->Release();
    for (n = car->GetSeats().size(); n; )
    {
        n--;
        C_human *human = car->GetOwner(n);
        if (human)
        {
            human->Intern_FromCar(act_mission->GetScene()->GetPrimarySector());
            if (!act_mission->GetGame()->GetShvestky()->FreeTempEnemy((C_entity *)human))
            {
                act_mission->GetGame()->InternTempActAdd(human);
                act_mission->GetGame()->RemoveTemporaryActor(human);
            }
            else
                AIManager.police.ZinvalidujAktora(human);
        }
        car->SetOwner(NULL, n, 0.0f);
        if (human)
            car->SetSeatMass(n, 10.0f);
    }
    AIManager.police.ZinvalidujAktora(car);
    v_elems_external.push_back(elem);
    return true;
}

// A traffic car taken out of the traffic (PS2 name, Czech slang): its element's driver,
// models and the element itself are deleted, from the external cars or from this actor's, and the car leaves the
// traffic's cars
// FUNCTION: GAME 0x4bbe90
void C_traffic_car::VypraskeeeKaaaru(C_actor *act)
{
    for (int i = v_elems_external.size(); i--;)
    {
        if (v_elems_external[i]->car == act)
        {
            delete v_elems_external[i]->driver;
            v_elems_external[i]->driver = NULL;
            if (v_elems_external[i]->driver_model)
            {
                act_mission->GetGame()->DelDriverMan(v_elems_external[i]->driver_model);
                v_elems_external[i]->driver_model->LinkTo(NULL, 0);
                v_elems_external[i]->driver_model->Release();
                v_elems_external[i]->driver_model = NULL;
            }
            if (v_elems_external[i]->passenger_model)
            {
                act_mission->GetGame()->DelDriverMan(v_elems_external[i]->passenger_model);
                v_elems_external[i]->passenger_model->LinkTo(NULL, 0);
                v_elems_external[i]->passenger_model->Release();
                v_elems_external[i]->passenger_model = NULL;
            }
            delete v_elems_external[i];
            v_elems_external[i] = v_elems_external.back();
            v_elems_external.pop_back();
            return;
        }
    }
    for (int j = num_elems; j--;)
    {
        if (elems && elems[j] && elems[j]->car == act)
        {
            if (elems[j]->driver)
            {
                delete elems[j]->driver;
                elems[j]->driver = NULL;
                if (elems[j]->driver_model)
                {
                    act_mission->GetGame()->DelDriverMan(elems[j]->driver_model);
                    elems[j]->driver_model->LinkTo(NULL, 0);
                    elems[j]->driver_model->Release();
                    elems[j]->driver_model = NULL;
                }
                if (elems[j]->passenger_model)
                {
                    act_mission->GetGame()->DelDriverMan(elems[j]->passenger_model);
                    elems[j]->passenger_model->LinkTo(NULL, 0);
                    elems[j]->passenger_model->Release();
                    elems[j]->passenger_model = NULL;
                }
                delete elems[j];
            }
            elems[j] = NULL;
            for (int k = v_elems.size(); k--;)
            {
                if (v_elems[k]->car == act)
                {
                    v_elems[k] = v_elems.back();
                    v_elems.pop_back();
                }
            }
            return;
        }
    }
}

// FUNCTION: GAME 0x4bc150
int C_traffic_car::SaveGameGetSize()
{
    return C_actor::SaveGameGetSize() + 2;
}

// The actor's, then the version
// FUNCTION: GAME 0x4bc160
bool C_traffic_car::SaveGameSave(void **buf)
{
    if (!C_actor::SaveGameSave(buf))
        return false;
    *(ushort *)*buf = TRAFFIC_CAR_SAVEGAME_VERSION;
    *buf = (uchar *)*buf + sizeof(ushort);
    return true;
}

// The actor's, then the version, which has to be the one SaveGameSave wrote
// FUNCTION: GAME 0x4bc190
bool C_traffic_car::SaveGameLoad(void **buf)
{
    if (!C_actor::SaveGameLoad(buf))
        return false;
    if (*(ushort *)*buf != TRAFFIC_CAR_SAVEGAME_VERSION)
        return false;
    *buf = (uchar *)*buf + sizeof(ushort);
    return true;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4aa4b0
// $E70

// SYNTHETIC: GAME 0x4aa4d0
// $E73

// SYNTHETIC: GAME 0x4aa4e0
// $E71

// SYNTHETIC: GAME 0x4aa550
// $E78

// SYNTHETIC: GAME 0x4aa560
// $E77

// SYNTHETIC: GAME 0x4aa5d0
// $E83

// SYNTHETIC: GAME 0x4aa5e0
// $E82

// SYNTHETIC: GAME 0x4aa650
// $E88

// SYNTHETIC: GAME 0x4aa660
// $E87

// SYNTHETIC: GAME 0x4aa6d0
// $E93

// SYNTHETIC: GAME 0x4aa6e0
// $E92

// SYNTHETIC: GAME 0x4aa750
// $E98

// SYNTHETIC: GAME 0x4aa760
// $E97

// SYNTHETIC: GAME 0x4bc330
// $E115

// SYNTHETIC: GAME 0x4bc350
// $E114
