// The traffic's cars (PS2 C_trf_c.cpp, C_traffic_car's; the PC's file is the one at 0x4aa490-0x4bc35c,
// docs/game-files.md): the statics and the initializers of the six vectors, then the functions, in PS2's order but
// for PrepareNextDir and ClearBlocking, which come after AI. ClearBlocking is inline: DeactivateElem inlines it, AI
// calls its copy where the budget runs out.

#include "vehicles/C_trf_c.h"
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

#include "stub.h"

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
    unknown_21c = 0;
    names = NULL;
    num_names = 0;
    type = ACTOR_TRAFFIC_CAR;
    unknown_228 = 150.0f;
    unknown_22c = 170.0f;
    unknown_224 = 180.0f;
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
                elems[i]->car->SetDynamicCollsOn(true, elems[i]->car->GetUnknown1fac());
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
                if (act_mission->game->night_mission)
                    elems[i]->car->SetMainLights(false);
                elems[i]->car->SetDynamicCollsOn(false, elems[i]->car->GetUnknown1fac());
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
                if (act_mission->game->night_mission)
                    v_elems[i]->car->SetMainLights(false);
                v_elems[i]->car->SetDynamicCollsOn(false, v_elems[i]->car->GetUnknown1fac());
            }
            else
            {
                v_elems[i]->car->SetMainLights(true);
                v_elems[i]->car->SetDynamicCollsOn(true, v_elems[i]->car->GetUnknown1fac());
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
    unknown_21c = other->unknown_21c;
    unknown_224 = other->unknown_224;
    S_CAR_NAME *old = names;
    unknown_228 = other->unknown_228;
    unknown_22c = other->unknown_22c;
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
    chunk->Write(&unknown_224, sizeof(unknown_224));
    chunk->Write(&unknown_228, sizeof(unknown_228));
    chunk->Write(&unknown_22c, sizeof(unknown_22c));
    chunk->Write(&unknown_21c, sizeof(unknown_21c));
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
        chunk->Read(&unknown_224, sizeof(unknown_224));
        chunk->Read(&unknown_228, sizeof(unknown_228));
        chunk->Read(&unknown_22c, sizeof(unknown_22c));
        chunk->Read(&unknown_21c, sizeof(unknown_21c));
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
            names[i].unknown_1d = saved[i].unknown_1d;
            names[i].weight = saved[i].weight;
            names[i].police = saved[i].police;
            names[i].mafia = false;
        }
        break;
    }
    case 5:
        chunk->Read(&unknown_224, sizeof(unknown_224));
        chunk->Read(&unknown_228, sizeof(unknown_228));
        chunk->Read(&unknown_22c, sizeof(unknown_22c));
        chunk->Read(&unknown_21c, sizeof(unknown_21c));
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

// A car of the traffic taken out of the game (PS2 name; b: the caller keeps the car): the driver's locks and the roads'
// counters of its path given back, the car stopped, the element's lists cleaned, the driver and the models deleted
// where the element owned them
// FUNCTION: GAME 0x4ab140
void C_traffic_car::DeactivateElem(int index, bool b)
{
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
    elems[index]->driver->unknown_224 = -1;
    for (i = elems[index]->driver->lock_crosses.size(); i--;)
        ClearBlocking(index, i);
    elems[index]->driver->lock_crosses.clear();
    if (elems[index]->driver->unknown_18a < 4)
        roads->crossings[elems[index]->driver->unknown_18c]
            .lanes[elems[index]->driver->unknown_18a].count--;
    int last = elems[index]->driver->path.size() - 1;
    for (int j = 0; j < last; j++)
    {
        C_driver *driver = elems[index]->driver;
        S_car_node &node = driver->path[j];
        if (!(node.road_node & NEARNODE_FLAG) && node.road_node != driver->unknown_18c)
        {
            int k = 0;
            ushort next = driver->path[j + 1].road_node;
            S_road_crossing &crossing = roads->crossings[node.road_node];
            for (; k < 4; k++)
            {
                if (crossing.conns[k] == next)
                {
                    crossing.lanes[k].count--;
                    break;
                }
            }
        }
    }
    if (last >= 0)
    {
        C_driver *driver = elems[index]->driver;
        roads->crossings[driver->path[last].road_node].lanes[driver->unknown_188].count--;
    }
    if (!elems[index]->unknown_151)
    {
        elems[index]->car->DeactivateCar(0);
        elems[index]->frame->SetOn(false);
        elems[index]->driver->Reset();
    }
    elems[index]->driver->path.clear();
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
    if (elems[index]->unknown_14c && !elems[index]->unknown_14e)
        elems[index]->anims.model->Release();
    if (elems[index]->unknown_151)
    {
        if (v_elems[index]->driver_model)
            v_elems[index]->driver_model->LinkTo(elems[index]->unknown_8, 0);
        if (!b)
            act_mission->GetGame()->RemoveTemporaryActor(elems[index]->car);
        elems[index]->car = elems[index]->unknown_10;
        elems[index]->frame = elems[index]->unknown_8;
        elems[index]->unknown_151 = false;
    }
    if (act_mission->GetGame()->player)
        ((C_player *)act_mission->GetGame()->player)->InvalidateCarDamage(elems[index]->car);
    elems[index]->car->unknown_2160 = S_vector(0.0f, -900000.0f, 0.0f);
    while ((bool)(elems[index]->car->vehicle_flags & VEHF_LOCKED))
        elems[index]->car->LockVehicle(false);
    elems[index]->car->SetEnterProtect(true);
    elems[index]->unknown_152 = false;
    if (elems[index]->unknown_154)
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
        if (!act_mission->GetGame()->shvestky.FreeTempCar(elems[index]->car))
            act_mission->GetGame()->shvestky.AddDoRiciActor(elems[index]->car);
        delete elems[index];
    }
    elems[index] = NULL;
}

// The traffic's car comes alive (PS2 ActivateElems): a free slot of elems, a car from the external list or the pool of
// a car name, then its place on the roads and its path, and the car's setup. Returns false where the car found no way
// (it is deactivated and its slot freed).
// FUNCTION: GAME 0x4ab910
bool C_traffic_car::ActivateElems(bool b, int index)
{
    ushort node;
    ushort crossing;
    bool swapped;
    bool ok;
    S_ELEMENT *e;
    S_vector pa, pb, d, dir;
    int num;
    int lane_choice;
    int lk;
    int k;
    std::vector<S_car_node> *path;
    if (num_active >= num_elems)
        goto done;
    int slot;
    for (slot = 0; slot < num_elems; slot++)
    {
        if (!elems[slot])
            break;
    }
    if (slot == num_elems)
        goto done;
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
        else
        {
            for (;;)
            {
                int cnt = pool_sizes[unknown_84[unknown_214]];
                for (k = cnt; k--;)
                {
                    if (!pools[unknown_84[unknown_214]][k].unknown_153 &&
                        !pools[unknown_84[unknown_214]][k].active)
                        break;
                }
                if (k < 0)
                {
                    while (cnt--)
                        pools[unknown_84[unknown_214]][cnt].unknown_153 = 0;
                    for (k = pool_sizes[unknown_84[unknown_214]]; k--;)
                    {
                        if (!pools[unknown_84[unknown_214]][k].active)
                            break;
                    }
                    if (k < 0)
                    {
                        unknown_214++;
                        if (unknown_214 >= 100)
                            unknown_214 = 0;
                        continue;
                    }
                }
                break;
            }
            elems[slot] = &pools[unknown_84[unknown_214]][k];
            unknown_214++;
            if (unknown_214 >= 100)
                unknown_214 = 0;
            if (elems[slot]->police && num_active + chlupac_count >= num_elems)
            {
                elems[slot] = 0;
                goto done;
            }
            if (elems[slot]->mafia && num_active + mafian_count >= num_elems)
            {
                elems[slot] = 0;
                goto done;
            }
        }
    }
    else
        slot = index;
    {
        S_ELEMENT *&el = elems[slot];
        e = el;
        if (e->active && index < 0 || !e->frame)
        {
            el = 0;
            goto done;
        }
    }
    reach = rnd() * (unknown_22c - unknown_228) + unknown_228;
    ok = true;
    if (index < 0)
        ok = GetNewPosInfo(node, crossing);
    else
    {
        node = roads->GetNearNode(elems[slot]->car->pos) | NEARNODE_FLAG;
        crossing = roads->nodes[node & NEARNODE_INDEX].conns[0];
        if (!(crossing & NEARNODE_FLAG))
            crossing = roads->nodes[node & NEARNODE_INDEX].conns[1];
    }
    if (!ok)
    {
        elems[slot] = 0;
        goto done;
    }
    swapped = false;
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
    pa = roads->nodes[node & NEARNODE_INDEX].pos;
    pb = roads->nodes[crossing & NEARNODE_INDEX].pos;
    d = pa - pb;
    dir = d;
    if (index >= 0)
    {
        S_vector cd = elems[slot]->car->dir;
        if (d.z * cd.z + d.y * cd.y + cd.x * d.x < 0.0f)
        {
            ushort t = node;
            node = crossing;
            crossing = t;
            dir = -dir;
        }
    }
    dir.Normalize();
    elems[slot]->driver->path.clear();
    elems[slot]->driver->next_node = 1;
    elems[slot]->driver->unknown_178 = false;
    if (!roads->NPC_FindPathFromNodeToCross(crossing & NEARNODE_INDEX, dir, &elems[slot]->driver->path))
    {
        if (elems[slot]->unknown_154)
            DeactivateElem(slot, false);
        elems[slot] = 0;
        return false;
    }
    num = 0;
    {
        int c;
        for (c = 0; c < 4; c++)
        {
            if (elems[slot]->driver->path[0].lanes->lane[c].type == 2)
                num++;
        }
    }
    if (!num)
    {
        if (elems[slot]->unknown_154)
            DeactivateElem(slot, false);
        elems[slot] = 0;
        return false;
    }
    lane_choice = rand() % num;
    {
        std::vector<S_car_node> &path = elems[slot]->driver->path;
        if (path[path.size() - 1].road_node == roads->nodes[node & NEARNODE_INDEX].cross0)
            node = roads->nodes[node & NEARNODE_INDEX].cross1;
        else
            node = roads->nodes[node & NEARNODE_INDEX].cross0;
    }
    if (node == NEARNODE_NONE)
    {
        if (elems[slot]->unknown_154)
            DeactivateElem(slot, false);
        elems[slot] = 0;
        return false;
    }
    for (lk = 0; lk < 4; lk++)
    {
        if (roads->crossings[node].lanes[lk].cross ==
            elems[slot]->driver->path[elems[slot]->driver->path.size() - 1].road_node)
            break;
    }
    if (index < 0 && roads->crossings[node].lanes[lk].count >= roads->crossings[node].lanes[lk].capacity)
    {
        if (elems[slot]->unknown_154)
            DeactivateElem(slot, false);
        elems[slot] = 0;
        return false;
    }
    elems[slot]->driver->unknown_18a = lk;
    elems[slot]->driver->unknown_18c = node;
    elems[slot]->driver->path[0].unknown_54 = roads->crossings[node].lanes[lk].unknown_c;
    path = &elems[slot]->driver->path;
    if (path)
    {
        C_roads *rn = act_mission->roads;
        uint i;
        for (i = 0; i < path->size(); i++)
        {
            if ((*path)[i].road_node & NEARNODE_FLAG)
                (*path)[i].speed = rn->nodes[(*path)[i].road_node & NEARNODE_INDEX].speed;
            else
                (*path)[i].speed = rn->crossings[(*path)[i].road_node].speed;
            if ((*path)[i].road_node & NEARNODE_FLAG)
                (*path)[i].unknown_4c = 1.5f;
            else
                (*path)[i].unknown_4c = 3.5f;
            (*path)[i].pos[0] = rn->GetPos((*path)[i].road_node);
            (*path)[i].pos[1] = (*path)[i].pos[0];
            (*path)[i].pos[2] = (*path)[i].pos[0];
            (*path)[i].pos[3] = (*path)[i].pos[0];
        }
        uchar prev54 = (*path)[0].unknown_54;
        S_vector2 end_dir;
        for (i = 0; i < path->size(); i++)
        {
            if (i > 0 && !((*path)[i - 1].road_node & NEARNODE_FLAG))
            {
                ushort want = (*path)[i].road_node;
                for (k = 0; k < 4; k++)
                {
                    if (rn->crossings[(*path)[i - 1].road_node].conns[k] == want)
                        break;
                }
                if (k < 4)
                    prev54 = rn->crossings[(*path)[i - 1].road_node].lanes[k].unknown_c;
            }
            (*path)[i].unknown_54 = prev54;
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
                ushort n = (*path)[i].road_node & NEARNODE_INDEX;
                ushort m;
                if (rn->nodes[n].conns[0] == (*path)[i].road_node)
                    m = rn->nodes[n].conns[1];
                else
                    m = rn->nodes[n].conns[0];
                S_vector dd = (*path)[i].pos[0] - rn->nodes[m & NEARNODE_INDEX].pos;
                end_dir = S_vector2(dd.x, dd.z);
            }
            for (k = 0; k < 2; k++)
            {
                S_vector p = rn->GetPos((*path)[ends[k]].road_node);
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
                if (lanes->lane[k].type == 2 || lanes->lane[k].type == 3)
                {
                    offset += lanes->lane[k].width * 0.5f;
                    S_vector2 off = n * offset;
                    (*path)[i].pos[num_lanes].x += off.x;
                    (*path)[i].pos[num_lanes].z += off.y;
                    (*path)[i].lane[num_lanes++] = k;
                    offset += lanes->lane[k].width * 0.5f;
                    if (lanes->lane[k].type == 2)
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
                S_vector p = elems[slot]->driver->path[i - 1].pos[elems[slot]->driver->path[i - 1].cur_lane];
                v[0] = S_vector2(p.x, p.z);
                v[1] = S_vector2(elems[slot]->driver->unknown_190.x, elems[slot]->driver->unknown_190.y);
                for (k = 0; k < elems[slot]->driver->path[i + 1].num_lanes; k++)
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
            }
        }
        elems[slot]->driver->unknown_190 = end_dir;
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
                    float dz = (*path)[n].pos[0].z - (*path)[n + 1].pos[0].z;
                    if ((float)fabs((*path)[n].pos[0].x - (*path)[n + 1].pos[0].x) > (float)fabs(dz))
                        (*path)[n].semaphore_phase = &act_mission->game->semaphore_phase_x;
                    else
                        (*path)[n].semaphore_phase = &act_mission->game->semaphore_phase_z;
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
    // Then the lane the car takes at the last crossing, its place on the path (a new car: the first point of
    // the path, out of the camera's sight), the railway, the chases and the bridges, then the car's setup
    {
        C_roads *rn = act_mission->roads;
        std::vector<S_car_node> &path = elems[slot]->driver->path;
        ushort cur_node = path[path.size() - 1].road_node;
        ushort prev_node = path[path.size() - 2].road_node;
        S_road_crossing &cr = rn->crossings[cur_node];
        S_vector d = cr.pos - rn->nodes[prev_node & NEARNODE_INDEX].pos;
        S_vector2 cand[2];
        S_vector2 fwd(d.x, d.z);
        int found;
        int ncand = 0;
        ushort conn_idx[4];
        ushort order[4];
        float angles[4];
        float weights[4];
        // The roads from the crossing but the one the car came along: their angle to its heading and how full they are
        for (int k = 0; k < 4; k++)
        {
            if (cr.lanes[k].cross == NEARNODE_NONE || cr.conns[k] == prev_node || cr.conns[k] == NEARNODE_NONE)
            {
                if (cr.conns[k] == prev_node)
                    found = k;
            }
            else
            {
                int num_type2 = 0;
                for (int j = 0; j < 4; j++)
                {
                    if (cr.lanes[k].lane[j].type == 2)
                        num_type2++;
                }
                if (num_type2)
                {
                    ushort conn = cr.conns[k];
                    conn_idx[ncand] = k;
                    S_vector to = rn->nodes[conn & NEARNODE_INDEX].pos - cr.pos;
                    cand[0] = S_vector2(to.x, to.z);
                    angles[ncand] = AngleTo2(cand[0], fwd);
                    if (cr.lanes[k].count + 1 > cr.lanes[k].capacity)
                        weights[ncand] = (float)(cr.lanes[k].count + 1) / cr.lanes[k].capacity;
                    else
                        weights[ncand] = 0.0f;
                    // order: the candidates by their weight, the emptiest road first
                    if (k > 0)
                    {
                        ushort ins = ncand;
                        while (ins > 0)
                        {
                            if (weights[order[ins - 1]] <= weights[ncand])
                                break;
                            ins--;
                        }
                        for (int m = ncand; m > ins; m--)
                            order[m] = order[m - 1];
                        order[ins] = ncand;
                        ncand++;
                    }
                    else
                    {
                        order[0] = 0;
                        ncand++;
                    }
                }
            }
        }
        if (ncand == 0)
        {
            // No road to take: back along the one it came by
            int back;
            for (back = 3; back >= 0; back--)
            {
                if (cr.conns[back] == prev_node)
                    break;
            }
            elems[slot]->driver->unknown_188 = back;
            int num_type2 = 0;
            int cur_lane = elems[slot]->driver->path[elems[slot]->driver->path.size() - 1].cur_lane;
            for (int j = 0; j < 4; j++)
            {
                if (cr.lanes[back].lane[j].type == 2)
                    num_type2++;
            }
            if (cur_lane > num_type2 - 1)
                cur_lane = num_type2 - 1;
            elems[slot]->driver->unknown_184 = cur_lane;
        }
        else
        {
            // One of the emptiest roads (the ones without a car coming), else the first
            int pick;
            int empty = 0;
            while (empty < ncand)
            {
                if (weights[order[empty]] > 0.0f)
                    break;
                empty++;
            }
            if (empty == 0)
                pick = order[0];
            else
                pick = order[rand() % empty];
            ushort chosen = conn_idx[pick];
            elems[slot]->driver->unknown_188 = chosen;
            int lane = elems[slot]->driver->path[elems[slot]->driver->path.size() - 1].cur_lane;
            int num_lanes = 0;
            int lane_idx[4];
            for (int j = 0; j < 4; j++)
            {
                if (cr.lanes[chosen].lane[j].type == 2)
                    lane_idx[num_lanes++] = j;
            }
            // Which way it turns by the angles: 1 right (the outer lane), -1 left, 0 straight on
            int turn = 0;
            if (ncand == 3)
            {
                int sum = 0;
                for (int k = ncand - 1; k >= 0; k--)
                {
                    if (k == pick)
                        continue;
                    if (angles[pick] <= angles[k])
                        sum--;
                    if (angles[pick] >= angles[k])
                        sum++;
                }
                if (sum > 0)
                    turn = 1;
                else if (sum < 0)
                    turn = -1;
            }
            else if (ncand == 2)
            {
                if (fabs(angles[pick]) > fabs(angles[1 - pick]))
                {
                    if (angles[pick] > angles[1 - pick])
                        turn = 1;
                    else
                        turn = -1;
                }
                else if (fabs(fabs(angles[pick]) - fabs(angles[1 - pick])) < 0.35f)
                {
                    if (angles[pick] > 0.0f)
                        turn = 1;
                    else
                        turn = -1;
                }
            }
            // The two last nodes' points on the lanes of the road they leave by (S_car_node::unknown_58/5c)
#define NODE_LANE_PTRS(lane_i)                                                                                  \
    {                                                                                                           \
        std::vector<S_car_node> &np = elems[slot]->driver->path;                                            \
        S_car_node &nn = np[np.size() - 2];                                                                     \
        uchar *lp = (uchar *)&cr.lanes[found & 0xffff].lane[np[np.size() - 2].lane[lane_i]];                    \
        nn.unknown_58 = lp + 1;                                                                                 \
        nn.unknown_5c = lp;                                                                                     \
    }
            if (turn > 0)
            {
                lane = 3;
                if (elems[slot]->driver->path[elems[slot]->driver->path.size() - 1].num_type2 - 1 < 3)
                {
                    lane = elems[slot]->driver->path[elems[slot]->driver->path.size() - 1].num_type2 - 1;
                    if (lane < 0)
                        lane = 0;
                }
                elems[slot]->driver->path[elems[slot]->driver->path.size() - 2].cur_lane = lane;
                elems[slot]->driver->path[elems[slot]->driver->path.size() - 1].cur_lane = lane;
                NODE_LANE_PTRS(lane);
                lane = 3;
                elems[slot]->driver->unknown_19c &= ~DRIVER19C_TURN_LEFT;
                elems[slot]->driver->unknown_19c |= DRIVER19C_TURN_RIGHT;
            }
            else if (turn < 0)
            {
                lane = 0;
                elems[slot]->driver->path[elems[slot]->driver->path.size() - 2].cur_lane = 0;
                elems[slot]->driver->path[elems[slot]->driver->path.size() - 1].cur_lane = 0;
                NODE_LANE_PTRS(lane);
                elems[slot]->driver->unknown_19c &= ~DRIVER19C_TURN_RIGHT;
                elems[slot]->driver->unknown_19c |= DRIVER19C_TURN_LEFT;
            }
            else
            {
                elems[slot]->driver->unknown_19c &= ~DRIVER19C_TURN_RIGHT;
                elems[slot]->driver->unknown_19c &= ~DRIVER19C_TURN_LEFT;
                NODE_LANE_PTRS(lane);
                // The lane of the new road the old one leads on to
                if (elems[slot]->driver->path[elems[slot]->driver->path.size() - 2].lane[lane] >
                    lane_idx[lane])
                {
                    if (num_lanes - 1 > lane)
                    {
                        for (int k = lane + 1; k < num_lanes; k++)
                        {
                            if (elems[slot]->driver->path[elems[slot]->driver->path.size() - 2]
                                    .lane[lane] == lane_idx[k])
                            {
                                lane = k;
                                break;
                            }
                        }
                    }
                }
            }
#undef NODE_LANE_PTRS
            if (lane > num_lanes - 1)
                lane = num_lanes - 1;
            elems[slot]->driver->unknown_184 = lane;
        }
    }
    {
        // Every node of the path drives on the lane of the last but one
        unsigned char lane0 = elems[slot]->driver->path[elems[slot]->driver->path.size() - 2].cur_lane;
        for (uint k = elems[slot]->driver->path.size() - 2; k != 0; k--)
            elems[slot]->driver->path[k - 1].cur_lane = lane0;
        S_vector p0 = elems[slot]->driver->path[0].pos[lane0];
        S_vector p1 = elems[slot]->driver->path[1].pos[lane0];
        S_vector dir = p1 - p0;
        S_vector pos;
        if (index < 0)
        {
            // A new car: a place along the first stretch of the path in sight of the camera, and not in anything
            S_vector back = dir;
            back.Normalize();
            S_vector pa = elems[slot]->car->unknown_2010;
            S_vector pb = elems[slot]->car->unknown_201c;
            back = back * -pa.z;
            float total = 0.0f;
            for (uint k = 2; k < elems[slot]->driver->path.size() - 1; k++)
                total += elems[slot]->driver->path[k].distance[lane0];
            float len = dir.Magnitude();
            if (!(len + total > 5.0f))
            {
                if (elems[slot]->unknown_154)
                    DeactivateElem(slot, false);
                elems[slot] = 0;
                return false;
            }
            dir.Normalize();
            float step = len * 0.1f;
            float t;
            float range = reach;
            for (t = 0.0f; t < len; t += step)
            {
                if (swapped)
                    pos = p1 - dir * t + back;
                else
                    pos = p0 + dir * t + back;
                S_vector to_camera = pos - cam_pos;
                float dist = to_camera.Magnitude();
                float ang = cam_dir.AngleTo(to_camera);
                float scale;
                if (ang < 1.571f)
                    scale = (float)((1.0 - sin(ang)) * 0.3f + 0.7f);
                else
                    scale = 0.7f;
                if (dist < range * scale)
                    break;
            }
            bool blocked = t > len;
            if (!blocked)
            {
                S_vector rest = pos - p1;
                float rest_len = rest.Magnitude();
                if (pa.z + 3.0f > total + rest_len)
                    blocked = true;
                else
                {
                    // Another car of the traffic near the place
                    float clear = pa.z > -pb.z ? pa.z : -pb.z;
                    clear += 5.0f;
                    float clear_2 = clear * clear;
                    int k;
                    for (k = v_elems.size() - 1; k >= 0; k--)
                    {
                        if (v_elems[k]->active && v_elems[k]->frame)
                        {
                            S_vector off = pos - v_elems[k]->frame->GetPos();
                            if (off.Square() <= clear_2)
                            {
                                S_vector local;
                                if (b)
                                    local = pos * v_elems[k]->car->GetInvModelMatrix(true);
                                else
                                    local = pos * v_elems[k]->car->GetInvModelMatrix(false);
                                if (local.x < 3.0f && local.x > -2.0f || local.z < 7.0f && local.z > -7.0f)
                                    break;
                            }
                        }
                    }
                    blocked = k >= 0;
                }
            }
            if (blocked)
            {
                if (elems[slot]->unknown_154)
                    DeactivateElem(slot, false);
                elems[slot] = 0;
                return false;
            }
            {
                // The railway's vehicles, the chases' cars and the bridges
                std::vector<C_railway *> rails = C_railway::rlws;
                int k;
                for (k = rails.size() - 1; k >= 0; k--)
                {
                    S_vector off = pos - rails[k]->pos;
                    if (off.Square() < 49.0f)
                        break;
                }
                if (k >= 0)
                {
                    if (elems[slot]->unknown_154)
                        DeactivateElem(slot, false);
                    elems[slot] = 0;
                    return false;
                }
                C_game *game = act_mission->game;
                for (k = game->sledovacka.elements.size() - 1; k >= 0; k--)
                {
                    S_vector off = pos - game->sledovacka.elements[k].car->pos;
                    if (off.Square() < 49.0f)
                        break;
                }
                if (k >= 0)
                {
                    if (elems[slot]->unknown_154)
                        DeactivateElem(slot, false);
                    elems[slot] = 0;
                    return false;
                }
                for (k = v_bridges.size() - 1; k >= 0; k--)
                {
                    if (((C_bridge *)v_bridges[k].bridge)->state)
                    {
                        S_road_node &nd = roads->nodes[elems[slot]->driver->path[0].road_node &
                            NEARNODE_INDEX];
                        if (v_bridges[k].node == nd.cross0 || v_bridges[k].node == nd.cross1)
                        {
                            S_vector bridge_pos = v_bridges[k].bridge->GetWorldPos();
                            S_vector to_bridge = bridge_pos - elems[slot]->driver->path[0].pos[0];
                            S_vector along = elems[slot]->driver->path[1].pos[0] -
                                elems[slot]->driver->path[0].pos[0];
                            if (to_bridge.Dot(along) < 0.0f)
                            {
                                if (elems[slot]->unknown_154)
                                    DeactivateElem(slot, false);
                                elems[slot] = 0;
                                return false;
                            }
                        }
                    }
                }
            }
        }
        // The car comes alive
        elems[slot]->active = 1;
        uint driver_flags = elems[slot]->driver->unknown_19c & (DRIVER19C_TURN_LEFT | DRIVER19C_TURN_RIGHT);
        elems[slot]->unknown_153 = 1;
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
        if (!elems[slot]->unknown_154)
        {
            if (index < 0)
            {
                elems[slot]->car->DeactivateCar(0);
                elems[slot]->car->Reset(8.0f, true);
            }
        }
        else
        {
            v_elems.push_back(elems[slot]);
            num_active++;
        }
        elems[slot]->car->SetDriver(true);
        elems[slot]->car->SetEngineOn(true, true);
        if (!elems[slot]->unknown_154)
        {
            elems[slot]->car->SetOwner(0, 0, 0);
            elems[slot]->car->SetDriver(true);
        }
        elems[slot]->car->SetEnterProtect(false);
        if (index < 0)
        {
            if (!elems[slot]->police && !elems[slot]->mafia)
                elems[slot]->passenger_model = 0;
            elems[slot]->unknown_14e = 0;
        }
        elems[slot]->driver->unknown_1cc = (float)(rand() % 8000 + 3000);
        elems[slot]->driver->Reset();
        if (elems[slot]->driver->unknown_18a < 4)
            roads->crossings[elems[slot]->driver->unknown_18c].lanes[elems[slot]->driver->unknown_18a].count++;
        {
            std::vector<S_car_node> &np = elems[slot]->driver->path;
            roads->crossings[np[np.size() - 1].road_node].lanes[elems[slot]->driver->unknown_188].count++;
        }
        elems[slot]->driver->unknown_19c |= driver_flags >> 16;
        if (index < 0)
        {
            v_elems.insert(v_elems.end(), 1, elems[slot]);
            C_game *game = act_mission->game;
            C_car *car = elems[slot]->car;
            game->AddFrameForShadow(elems[slot]->frame, (E_shadow_type)1, (E_shadow_type)4, car->shadow_frame,
                (char *)mafiaCarDatabase.GetShadowByModel(car->model_name));
            if (elems[slot]->driver_model)
            {
                elems[slot]->driver_model->SetOn(true);
                elems[slot]->driver_model->Update();
            }
            elems[slot]->unknown_14c = 0;
            elems[slot]->unknown_14d = 0;
            elems[slot]->car->OpenDoor(0, 0.0f, false);
            act_mission->game->AddDriverMan(elems[slot]->driver_model, elems[slot]->car, 0, false);
            elems[slot]->car->analog_steer = true;
            elems[slot]->car->analog_power = true;
            elems[slot]->car->analog_brake = true;
            elems[slot]->car->analog_clutch = true;
            elems[slot]->car->SetSteer(0.0f);
        }
        elems[slot]->car->must_steal = true;
        elems[slot]->car->unbreakable = 0x1040;
        elems[slot]->driver->unknown_224 = -1;
        if (act_mission->game->night_mission)
        {
            elems[slot]->car->lights |= VLIGHT_MAIN;
            if (elems[slot]->car->wake_up)
                elems[slot]->car->wake_up(elems[slot]->car->callback_context);
        }
        elems[slot]->car->SetSeatMass(0, 10.0f);
        if (elems[slot]->passenger_model)
            elems[slot]->car->SetSeatMass(1, 10.0f);
        elems[slot]->car->unknown_2160 = S_vector(0.0f, -900000.0f, 0.0f);
        S_CARINIT init;
        elems[slot]->car->GetInit(&init);
        init.unknown_f8 = 160.0f;
        init.unknown_100 = 160.0f;
        init.unknown_fc = 260.0f;
        init.unknown_104 = 260.0f;
        init.unknown_500[0] = 90.0f;
        init.unknown_528[0] = 90.0f;
        init.unknown_5f5 = true;
        elems[slot]->car->InitCar(&init, 0);
        elems[slot]->car->SetDynamicCollsOn(true, elems[slot]->car->GetUnknown1fac());
        elems[slot]->car->SetFuel(elems[slot]->car->GetTankSize());
        return true;
    }
done:
    return true;
}

// Whether a position is within a traffic car's reach of the camera: its distance is below the radius, which shrinks
// to 0.7 of it towards the heading's opposite (the names are ours)
inline bool C_traffic_car::IsInReach(const S_vector &pos, float radius)
{
    S_vector diff = pos - cam_pos;
    float dist = diff.Magnitude();
    float angle = cam_dir.AngleTo(diff);
    return radius * (angle < 1.571f ? (1.0f - sin(angle)) * 0.3f + 0.7f : 0.7f) > dist;
}

// PS2's FindNodesIndex, which the PC inlines into GetNewPosInfo (no copy of its own)
inline bool C_traffic_car::FindNodesIndex(ushort &node, ushort &crossing, int &dir)
{
    node = roads->crossings[crossing].conns[dir];
    if (node == NEARNODE_NONE)
        return false;
    int second = roads->nodes[node & NEARNODE_INDEX].conns[0] == crossing;
    crossing = node;
    node = roads->nodes[node & NEARNODE_INDEX].conns[second];
    for (;;)
    {
        if (IsInReach(roads->nodes[node & NEARNODE_INDEX].pos, reach))
            return true;
        if (IsInReach(roads->nodes[crossing & NEARNODE_INDEX].pos, reach))
            return true;
        ushort first = roads->nodes[node & NEARNODE_INDEX].conns[0];
        if (!(first & NEARNODE_FLAG) || !(roads->nodes[node & NEARNODE_INDEX].conns[1] & NEARNODE_FLAG))
            return false;
        if (first == crossing)
        {
            crossing = node;
            node = roads->nodes[node & NEARNODE_INDEX].conns[1];
        }
        else
        {
            crossing = node;
            node = roads->nodes[node & NEARNODE_INDEX].conns[0];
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
    S_vector from = roads->nodes[near_node].pos;
    if (roads->nodes[near_node].cross0 == NEARNODE_NONE)
        return false;
    S_vector to_first = roads->crossings[roads->nodes[near_node].cross0].pos;
    to_first -= from;
    if (roads->nodes[near_node].cross1 == NEARNODE_NONE)
        return false;
    S_vector to_second = roads->crossings[roads->nodes[near_node].cross1].pos;
    to_second -= from;
    ushort cross;
    if (cam_dir.AngleTo(to_first) < cam_dir.AngleTo(to_second))
        cross = roads->nodes[near_node].cross0;
    else
        cross = roads->nodes[near_node].cross1;
    int dir;
    if (IsInReach(roads->crossings[cross].pos, reach))
    {
        if (!FindLastCrossing(cross, dir))
            return false;
    }
    else
    {
        if (roads->nodes[near_node].cross0 == cross)
            node = roads->nodes[near_node].cross1;
        else
            node = roads->nodes[near_node].cross0;
        int i = 4;
        while (i--)
            if (roads->crossings[cross].lanes[i].cross == node)
                break;
        dir = i;
    }
    if (dir < 0 || dir > 3)
        return false;
    crossing = cross;
    return FindNodesIndex(node, crossing, dir);
}

// Walks the road web from a crossing away from the heading, one crossing at a time, until it is out of reach of the
// camera: crossing becomes the last one and dir the road it was entered by, false for none (PS2 name and parameters;
// PS2's returns void and counts 300 turns)
// FUNCTION: GAME 0x4af6a0
bool C_traffic_car::FindLastCrossing(ushort &crossing, int &dir)
{
    std::vector<ushort> visited;
    visited.insert(visited.end(), crossing);
    S_vector pos = roads->crossings[crossing].pos;
    for (;;)
    {
        float best = 3.14159f, second = 3.14159f;
        ushort cross[4];
        S_vector to[3];
        int count = 0;
        if (roads->crossings[crossing].lanes[0].cross != NEARNODE_NONE)
        {
            cross[count] = roads->crossings[crossing].lanes[0].cross;
            to[count++] = roads->crossings[roads->crossings[crossing].lanes[0].cross].pos - pos;
        }
        if (roads->crossings[crossing].lanes[1].cross != NEARNODE_NONE)
        {
            cross[count] = roads->crossings[crossing].lanes[1].cross;
            to[count++] = roads->crossings[roads->crossings[crossing].lanes[1].cross].pos - pos;
        }
        if (roads->crossings[crossing].lanes[2].cross != NEARNODE_NONE)
        {
            cross[count] = roads->crossings[crossing].lanes[2].cross;
            to[count++] = roads->crossings[roads->crossings[crossing].lanes[2].cross].pos - pos;
        }
        if (roads->crossings[crossing].lanes[3].cross != NEARNODE_NONE)
        {
            cross[count] = roads->crossings[crossing].lanes[3].cross;
            to[count++] = roads->crossings[roads->crossings[crossing].lanes[3].cross].pos - pos;
        }
        if (!count)
            return false;
        int first_dir = -1, second_dir = -1;
        int i = count;
        do
        {
            i--;
            float angle = cam_dir.AngleTo(to[i]);
            if (angle < best)
            {
                int j;
                for (j = visited.size(); j--;)
                    if (visited[j] == cross[i])
                        break;
                if (j < 0)
                {
                    second_dir = first_dir;
                    first_dir = i;
                    best = angle;
                }
            }
            else if (angle < second)
            {
                int j;
                for (j = visited.size(); j--;)
                    if (visited[j] == cross[i])
                        break;
                if (j < 0)
                {
                    second = angle;
                    second_dir = i;
                }
            }
        } while (i);
        if (first_dir < 0)
            return false;
        if (second_dir >= 0 && rnd() > 0.65f)
            first_dir = second_dir;
        ushort old = crossing;
        ushort next = cross[first_dir];
        int k = 4;
        while (k--)
            if (roads->crossings[next].lanes[k].cross == old)
                break;
        dir = k;
        if (dir < 0)
            return false;
        crossing = next;
        visited.insert(visited.end(), crossing);
        pos = roads->crossings[crossing].pos;
        if (!IsInReach(pos, reach))
            return true;
    }
}

// GLOBAL: GAME 0x63d87c
static int effects_level;

// FUNCTION: GAME 0x4afc40
void C_traffic_car::AI(uint time)
{
    // Function-scope locals (the frame's slots: esp+0x10 i, esp+0x32 flag, esp+0x70 range, esp+0xe8 player_pos)
    float range = 3600.0f;
    int i;
    bool flag;
    S_vector player_pos;
    S_vector car_pos;   // esp+0x90, the element's frame position
    int car_flags;      // esp+0x8c
    if (!elems || scipni_vcil)
        return;
    if (unknown_70)
    {
        cam_pos = act_mission->GetScene()->GetActiveCamera()->GetWorldPos();
        cam_dir = act_mission->GetScene()->GetActiveCamera()->GetWorldDir();
        unknown_260 += time;
        if (unknown_260 >= 350)
        {
            effects_level = act_mission->options.game_effects;
            if (effects_level == 0)
                range = 3600.0f;
            else if (effects_level == 1)
                range = 10000.0f;
            else if (effects_level == 2)
                range = 19600.0f;
            if (v_elems.size() < num_elems)
            {
                if (!dame_slofika_vcil)
                    ActivateElems(false, -1);
            }
            else if (v_elems_external.size())
            {
                int found = -1;
                int stop = -1;
                int j = num_elems;
                if (j)
                {
                    do
                    {
                        j--;
                        S_ELEMENT *el = elems[j];
                        if (el->active && el->frame)
                        {
                            S_vector far_pos;
                            if (el->unknown_10)
                            {
                                if (!el->unknown_10->rendered)
                                {
                                    stop = j;
                                    break;
                                }
                                far_pos = el->unknown_10->GetWorldPos();
                            }
                            else
                            {
                                if (!el->car->rendered)
                                {
                                    stop = j;
                                    break;
                                }
                                far_pos = el->car->GetWorldPos();
                            }
                            S_vector off = far_pos - cam_pos;
                            if (off.Square() > 0.0f)
                                found = j;
                        }
                    } while (j);
                }
                if (stop >= 0)
                    DeactivateElem(stop, false);
                else if (found >= 0)
                    DeactivateElem(found, false);
            }
            unknown_260 = 0;
        }
    }
    if (!num_active)
        return;
    if (!unknown_70)
    {
        cam_pos = act_mission->GetScene()->GetActiveCamera()->GetWorldPos();
        cam_dir = act_mission->GetScene()->GetActiveCamera()->GetWorldDir();
    }
    player_pos = S_vector(0.0f, 0.0f, 0.0f);
    if (!player)
        player = act_mission->GetGame()->player;
    if (player)
        player_pos = player->GetWorldPos();
    unknown_268 += time;
    flag = false;
    if (unknown_268 > 5000)
        flag = true;
    if (v_elems_parking.size() > num_elems / 3)
        flag = false;
    for (i = 0; i < num_elems; i++)
    {
        if (!elems[i])
            continue;
        if (elems[i]->unknown_152)
        {
            DeactivateElem(i, false);
            continue;
        }
        if (elems[i]->active && elems[i]->frame && !elems[i]->unknown_14d &&
            ((uint)elems[i]->car->GetOwner(0) < 2 || elems[i]->unknown_154))
        {
            if (elems[i]->unknown_14c)
            {
                if (elems[i]->unknown_14e)
                {
                    if (elems[i]->anims.Tick(time) & ANIMTICK_END)
                    {
                        elems[i]->unknown_14c = false;
                        elems[i]->car->OpenDoor(0, 0.0f, false);
                        elems[i]->passenger_model->LinkTo(elems[i]->frame, 1);
                        act_mission->GetGame()->AddDriverMan(elems[i]->passenger_model, elems[i]->car, 0, false);
                        elems[i]->car->SetEngineOn(true, false);
                        elems[i]->car->SetEnterProtect1(0, true);
                        elems[i]->car->LockVehicle(false);
                    }
                    else
                    {
                        elems[i]->anims.model->Tick(time);
                        bool s1, s2, s3, s4;
                        S_vector place, dir;
                        if (elems[i]->car->GetSeatProperty(0, s1, s2, s3, s4))
                        {
                            C_car *c = elems[i]->car;
                            int id = C_human::GetAnimIDForUseCar(s1, s2, s3, s4, false,
                                c->seats.size() && !c->seats[0].door);
                            c->GetPlacementFromTCK(0, id, place, dir);
                        }
                        elems[i]->car->unknown_2160 = place;
                    }
                    continue;
                }
                if (elems[i]->anims.Tick(time) & ANIMTICK_END)
                {
                    elems[i]->unknown_14c = false;
                    elems[i]->car->OpenDoor(0, 0.0f, false);
                    S_vector pos = elems[i]->frame->GetPos();
                    const S_vector &pivot = elems[i]->car->GetVehiclePivotPos(false);
                    const S_vector &size = elems[i]->car->GetVehicleSize(false);
                    S_vector d = size - pivot;
                    S_vector at = pos + elems[i]->car->unknown_c3c * (d.z + 1.2f);
                    S_vector side = elems[i]->car->unknown_c48 * 1.7f;
                    S_vector right = at + side;
                    S_vector left = at - side;
                    C_traffic_generator::AddFreePersonFromCar(elems[i]->anims.model, elems[i]->car, left, right);
                    elems[i]->car->SetOwner(NULL, 0, 0.0f);
                    act_mission->GetGame()->DelDriverMan(elems[i]->driver_model);
                    elems[i]->car->SetTimeParking();
                    v_elems_parking.push_back(elems[i]);
                    elems[i]->car->SetEnterProtect1(0, true);
                    elems[i]->car->LockVehicle(false);
                }
                else
                {
                    elems[i]->anims.model->Tick(time);
                    bool s1, s2, s3, s4;
                    S_vector place, dir;
                    if (elems[i]->car->GetSeatProperty(0, s1, s2, s3, s4))
                    {
                        C_car *c = elems[i]->car;
                        int id = C_human::GetAnimIDForUseCar(s1, s2, s3, s4, false,
                            c->seats.size() && !c->seats[0].door);
                        c->GetPlacementFromTCK(0, id, place, dir);
                    }
                    elems[i]->car->unknown_2160 = place;
                }
                continue;
            }
            elems[i]->car->unknown_2160 = S_vector(0.0f, -900000.0f, 0.0f);
            car_flags = 0;
            if (elems[i]->car->IsVehicleUnstable())
                car_flags = 0x10;
            car_pos = elems[i]->frame->GetPos();
            if (elems[i]->driver->unknown_224 < 0)
            {
                S_vector d(car_pos.x - cam_pos.x, car_pos.y - cam_pos.y, car_pos.z - cam_pos.z);
                float max_dist = unknown_224;
                float dist = d.Magnitude();
                if (i > -1)
                    elems[i]->camera_dist = dist;
                float angle = cam_dir.AngleTo(d);
                float factor;
                if (angle < 1.571f)
                    factor = (1.0 - sin(angle)) * 0.3 + 0.7;
                else
                    factor = 0.7f;
                if (!(dist < max_dist * factor))
                {
                    DeactivateElem(i, false);
                    continue;
                }
            }
            if (!elems[i]->driver->Tick(time))
            {
                DeactivateElem(i, false);
                continue;
            }
            elems[i]->driver->unknown_1d8 &= 2;
            if (elems[i]->driver->flags & 1)
            {
                C_driver *drv = elems[i]->driver;
                drv->path[drv->next_node].cur_lane--;
                elems[i]->driver->unknown_1d8 &= ~2;
            }
            if (elems[i]->driver->flags & 2)
            {
                bool in_parking = false;
                if (!elems[i]->unknown_14c)
                {
                    int k = v_elems_parking.size();
                    while (k)
                    {
                        k--;
                        if (v_elems_parking[k]->car == elems[i]->car)
                        {
                            in_parking = true;
                            break;
                        }
                    }
                }
                if (!in_parking && elems[i]->driver_model)
                {
                    I3D_frame *base = elems[i]->driver_model->FindChildFrame("base", 0xffff);
                    I3D_mesh_level *levels[2];
                    int num_levels = 0;
                    int j;
                    if (base && base->m_Type == FRAME_VISUAL &&
                        ((I3D_visual *)base)->visual_type == I3D_VISUAL_SINGLEMESH)
                    {
                        I3D_object *obj = (I3D_object *)base;
                        for (j = 0; j < obj->mesh->num_lods; j++)
                        {
                            if (j > 1)
                                break;
                            num_levels++;
                            levels[j] = obj->mesh->GetLOD(j);
                        }
                    }
                    for (j = 0; j < num_levels; j++)
                    {
                        I3D_mesh_level *level = levels[j];
                        if (level)
                        {
                            for (uint k = 0; k < level->num_fgroups; k++)
                                level->GetFGroup(j)->material->SetAlpha(1.0f);
                        }
                        ((I3D_object *)base)->UpdateVertices();
                    }
                    I3D_model *human = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                    human->Duplicate(elems[i]->driver_model);
                    human->m_UserData = 0;
                    human->SetPos(elems[i]->driver_model->GetPos());
                    human->SetDir(elems[i]->driver_model->GetDir(), 0.0f);
                    human->LinkTo(elems[i]->driver_model->m_pParent, 0);
                    human->Update();
                    C_actor::DebustizeFrame(human);
                    C_human::HideLegs(human, false);
                    elems[i]->driver_model->SetOn(false);
                    human->LinkTo(act_mission->GetScene()->GetPrimarySector(), 1);
                    human->SetOn(true);
                    elems[i]->anims.Init(human);
                    bool s1, s2, s3, s4;
                    S_vector place, dir;
                    elems[i]->car->GetSeatProperty(0, s1, s2, s3, s4);
                    C_car *c = elems[i]->car;
                    int anim = GetAnimIndex(C_human::GetAnimIDForUseCar(s1, s2, s3, s4, true,
                        c->seats.size() && !c->seats[0].door));
                    if (anim > -1 && &_anim_info_[anim])
                        elems[i]->anims.SetAnim(_anim_info_[anim].name, false, false, true, 4.0f, 0.0f, true,
                            false, NULL, false, -1);
                    else
                        elems[i]->anims.SetAnim("", false, false, true, 4.0f, 0.0f, true, false, NULL, false, -1);
                    elems[i]->car->OpenDoor(0, 1.0f, false);
                    elems[i]->unknown_14c = true;
                    human->Update();
                    elems[i]->car->horn = false;
                    elems[i]->car->SetEnterProtect1(0, false);
                    elems[i]->car->LockVehicle(true);
                }
            }
            if (flag)
            {
                if (!elems[i]->unknown_14e && !elems[i]->police && !elems[i]->unknown_14f &&
                    !elems[i]->mafia)
                {
                    C_driver *drv = elems[i]->driver;
                    if (!(drv->unknown_1d8 & DRIVER1D8_UNKNOWN_2) && !(drv->unknown_19c & DRIVER19C_UNKNOWN_2))
                    {
                        S_car_node *node = &drv->path[drv->next_node];
                        if (drv->path[drv->next_node].cur_lane == drv->path[drv->next_node - 1].cur_lane &&
                            (node->road_node & NEARNODE_FLAG) &&
                            (drv->path[drv->next_node - 1].road_node & NEARNODE_FLAG) &&
                            node->cur_lane < node->num_lanes - 1 &&
                            node->lanes->lane[node->lane[node->cur_lane + 1]].type == 3)
                        {
                            S_vector d(node->pos[node->cur_lane].x - car_pos.x, node->pos[node->cur_lane].y - car_pos.y,
                                node->pos[node->cur_lane].z - car_pos.z);
                            float sq = d.Dot(d);
                            float dist;
                            if (IsMrgZeroLess(sq))
                                dist = 0.0f;
                            else if (fabs(sq - 1.0f) < MRG_ZERO)
                                dist = 1.0f;
                            else
                                dist = (float)sqrt(sq);
                            if (dist > 25.0f)
                            {
                                elems[i]->driver->unknown_1d4 = (rand() % 40 + 20) * dist * 0.01f;
                                if (elems[i]->driver->unknown_1d4 < 25.0f)
                                    elems[i]->driver->unknown_1d4 = 25.0f;
                                node->cur_lane++;
                                flag = false;
                                elems[i]->driver->unknown_1d8 |= DRIVER1D8_UNKNOWN_2;
                                unknown_268 = 0;
                            }
                        }
                    }
                }
            }
            S_ELEMENT *elem = elems[i];
            C_driver *drv = elem->driver;
            if (drv->flags & DRIVER_FLAGS_UNKNOWN_2)
            {
                int n;
                for (n = drv->lock_crosses.size(); n;)
                    ClearBlocking(i, --n);
                elems[i]->driver->lock_crosses.clear();
                elems[i]->car->SetMainLights(false);
            }
            else
            {
                int next = drv->next_node;
                int first = next - 1;
                int last = drv->unknown_1bc;
                std::vector<S_car_node> &path = drv->path;
                ushort locks[6];
                int count;
                if (first < 0)
                    first = 0;
                if (first > path.size() - 1)
                    goto ai2_done;
                if (last > path.size() - 1)
                    goto ai2_done;
                if (last < first)
                    goto ai2_done;
                int limit = last;
                if (elem->car->speed < 0.5f && path.size() > last + 1)
                    limit = last + 1;
                if (drv->unknown_1c0 < 0.001f)
                {
                    int lane = 4;
                    int num_cross;
                    if (path[first].unknown_54)
                    {
                        for (int j = next; j <= limit; j++)
                        {
                            if (!(path[j].road_node & NEARNODE_FLAG))
                            {
                                S_road_crossing *cr = &roads->crossings[path[j].road_node];
                                if (path.size() == j + 1)
                                    lane = drv->unknown_188;
                                else
                                {
                                    for (lane = 4; lane--;)
                                    {
                                        if (cr->conns[lane] == path[j + 1].road_node)
                                            break;
                                    }
                                    if (lane < 0)
                                        lane = 4;
                                }
                                if (lane < 4 && lane >= 0)
                                {
                                    if (j > path.size() - 1)
                                        goto ai2_done;
                                    if (cr->lanes[lane].unknown_c)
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
                                            if (cr->conns[in] == path[j - 1].road_node)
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
                                                    goto ai2_done;
                                                S_road_crossing *cr2 = &roads->crossings[cr->lanes[p].cross];
                                                int a;
                                                for (a = 0; a < 4; a++)
                                                {
                                                    if (cr2->lanes[a].cross == path[j].road_node)
                                                        break;
                                                }
                                                if (!cr2->lanes[a].unknown_c)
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
                                                    goto ai2_done;
                                                S_road_crossing *cr2 = &roads->crossings[cr->lanes[q].cross];
                                                int a;
                                                for (a = 0; a < 4; a++)
                                                {
                                                    if (cr2->lanes[a].cross == path[j].road_node)
                                                        break;
                                                }
                                                if (!cr2->lanes[a].unknown_c)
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
                                                    goto ai2_done;
                                                S_road_crossing *cr2 = &roads->crossings[cr->lanes[others[0]].cross];
                                                int a;
                                                for (a = 0; a < 4; a++)
                                                {
                                                    if (cr2->lanes[a].cross == path[j].road_node)
                                                        break;
                                                }
                                                lane = cr2->lanes[a].unknown_c ? 0 : 4;
                                            }
                                            else if (((in + 1) & 3) == lane)
                                            {
                                                num_cross = roads->crossings.size();
                                                if (cr->lanes[others[0]].cross >= num_cross)
                                                    goto ai2_done;
                                                S_road_crossing *cr2 = &roads->crossings[cr->lanes[others[0]].cross];
                                                int a;
                                                for (a = 0; a < 4; a++)
                                                {
                                                    if (cr2->lanes[a].cross == path[j].road_node)
                                                        break;
                                                }
                                                if (cr2->lanes[a].unknown_c)
                                                    lane = 0;
                                                else
                                                {
                                                    num_cross = roads->crossings.size();
                                                    if (cr->lanes[others[1]].cross >= num_cross)
                                                        goto ai2_done;
                                                    cr2 = &roads->crossings[cr->lanes[others[1]].cross];
                                                    for (a = 0; a < 4; a++)
                                                    {
                                                        if (cr2->lanes[a].cross == path[j].road_node)
                                                            break;
                                                    }
                                                    lane = cr2->lanes[a].unknown_c ? 0 : 4;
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
                    if (path[first].unknown_54 && lane >= 4 && !path[drv->next_node].semaphore_phase)
                        goto ai2_locks;
                    for (int n = elems[i]->driver->lock_crosses.size(); n;)
                        ClearBlocking(i, --n);
                    elems[i]->driver->lock_crosses.clear();
                    goto ai2_done;
                }
            ai2_locks:
                count = 0;
                if (!(drv->unknown_1c0 > 0.0f) && !path[first].unknown_54)
                    goto ai2_done;
                for (int k = last; k >= first; k--)
                {
                    if (path[k].road_node == NEARNODE_NONE)
                        continue;
                    if (!(path[k].road_node & NEARNODE_FLAG))
                    {
                        int idx = elems[i]->driver->lock_crosses.size();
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
                                next_flag = path[k + 2].unknown_54;
                            else
                                next_flag =
                                    roads->crossings[path[k + 1].road_node]
                                         .lanes[elems[i]->driver->unknown_188].unknown_c;
                            S_road_node &nd = roads->nodes[path[k].road_node & NEARNODE_INDEX];
                            ushort nn = nd.conns[0];
                            if (k > 0)
                            {
                                if (nn == path[k - 1].road_node)
                                    nn = nd.conns[1];
                            }
                            else if (nn != path[k + 1].road_node)
                                nn = nd.conns[1];
                            if (!(nn & NEARNODE_FLAG) && path[k].unknown_54 && next_flag &&
                                (!path[k + 1].semaphore_phase || (*path[k + 1].semaphore_phase & 4)))
                            {
                                int idx = elems[i]->driver->lock_crosses.size();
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
                            locks[m] = locks[--count];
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
        ai2_done:;
            // 0x4b1c80: the car's lane count down where it left a crossing's lane, its lane found again
            if (elems[i]->driver->unknown_19c & DRIVER19C_UNKNOWN_10000)
            {
                if (elems[i]->driver->unknown_18a < 4)
                    roads->crossings[elems[i]->driver->unknown_18c].lanes[elems[i]->driver->unknown_18a].count--;
                int k = 0;
                C_driver *drv = elems[i]->driver;
                ushort from = drv->path[drv->next_node - 2].road_node;
                ushort to = drv->path[drv->next_node - 1].road_node;
                for (k = 0; k < 4; k++)
                {
                    if (roads->crossings[from].conns[k] == to)
                        break;
                }
                drv->unknown_18a = k;
                elems[i]->driver->unknown_18c = elems[i]->driver->path[elems[i]->driver->next_node - 2].road_node;
                uint old_flags = elems[i]->driver->unknown_19c;
                elems[i]->driver->unknown_19c &= ~0x1000000;
                elems[i]->driver->unknown_19c &= ~0x2000000;
                elems[i]->driver->unknown_19c &= ~0x100;
                elems[i]->driver->unknown_19c &= ~0x200;
                elems[i]->driver->unknown_19c |= (old_flags >> 16) & 0x300;
            }
            // 0x4b1e09: near the camera
            {
                float dx = car_pos.x - player_pos.x;
                float dy = car_pos.y - player_pos.y;
                float dz = car_pos.z - player_pos.z;
                if (dx * dx + dy * dy + dz * dz < 64.0f)
                    car_flags |= 0x10;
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
                {
                    if (dist2 < range && !(elems[i]->driver->flags & 2))
                        snd->SetOn(true);
                    else
                        snd->SetOn(false);
                }
            }
            // 0x4b1f23: the path cut after the node the car has passed, and drawn on from there
            if (elems[i]->driver->unknown_178)
            {
                elems[i]->driver->unknown_178 = false;
                C_driver *drv = elems[i]->driver;
                ushort last_node = drv->path[drv->path.size() - 1].road_node;
                ushort prev_node = drv->path[drv->path.size() - 2].road_node;
                if (drv->path.size() > 1)
                {
                    bool passed = drv->next_node > 0;
                    if (passed)
                        drv->next_node--;
                    int count = elems[i]->driver->path.size() - elems[i]->driver->next_node;
                    int j;
                    for (j = 0; j < count; j++)
                        elems[i]->driver->path[j] = elems[i]->driver->path[elems[i]->driver->next_node + j];
                    for (j = elems[i]->driver->next_node; j > 0; j--)
                        elems[i]->driver->path.pop_back();
                    elems[i]->driver->next_node = 0;
                    if (passed)
                        elems[i]->driver->next_node++;
                }
                if (!(last_node & NEARNODE_FLAG) && (prev_node & NEARNODE_FLAG) &&
                    act_mission->GetRoads()->NPC_FindPathToNextCross1(last_node, elems[i]->driver->unknown_188,
                        &elems[i]->driver->path))
                {
                    int lane = elems[i]->driver->unknown_184;
                    std::vector<S_car_node> *path = &elems[i]->driver->path;
                    if (path)
                    {
                        C_roads *roads = act_mission->roads;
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
                                (*path)[n].speed = roads->nodes[rn & NEARNODE_INDEX].speed;
                            else
                                (*path)[n].speed = roads->crossings[rn].speed;
                            if ((*path)[n].road_node & NEARNODE_FLAG)
                                (*path)[n].unknown_4c = 1.5f;
                            else
                                (*path)[n].unknown_4c = 3.5f;
                            (*path)[n].pos[0] = roads->GetPos((*path)[n].road_node);
                            (*path)[n].pos[1] = (*path)[n].pos[0];
                            (*path)[n].pos[2] = (*path)[n].pos[0];
                            (*path)[n].pos[3] = (*path)[n].pos[0];
                        }
                        S_vector2 heading;
                        found = false;
                        int first_cross = 0;
                        bool lane_flag = (*path)[0].unknown_54;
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
                                S_road_crossing &cross = roads->crossings[(*path)[n - 1].road_node];
                                int k;
                                for (k = 0; k < 4; k++)
                                {
                                    if (cross.conns[k] == to)
                                        break;
                                }
                                if (k < 4)
                                    lane_flag = cross.lanes[k].unknown_c;
                            }
                            (*path)[n].unknown_54 = lane_flag;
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
                                    roads->nodes[prev].conns[0] == (*path)[n].road_node ?
                                    roads->nodes[prev].conns[1] : roads->nodes[prev].conns[0];
                                S_vector d = roads->nodes[prev].pos - roads->nodes[nb & NEARNODE_INDEX].pos;
                                heading = S_vector2(d.x, d.z);
                            }
                            S_vector2 pts[2];
                            int k;
                            for (k = 0; k < 2; k++)
                            {
                                S_vector p = roads->GetPos((*path)[ends[k]].road_node);
                                pts[k] = S_vector2(p.x, p.z);
                            }
                            S_vector2 dir = pts[1] - pts[0];
                            S_vector2 nrm(dir.y, -dir.x);
                            nrm.Normalize();
                            S_road_lanes *lanes = (*path)[n].lanes;
                            float offset = 0.0f;
                            int num = 0;
                            int num2 = 0;
                            for (k = 0; k < 4; k++)
                            {
                                if (lanes->lane[k].type == 2 || lanes->lane[k].type == 3)
                                {
                                    S_vector2 off = nrm * (lanes->lane[k].width * 0.5f + offset);
                                    (*path)[n].pos[num].x += off.x;
                                    (*path)[n].pos[num].z += off.y;
                                    (*path)[n].lane[num++] = k;
                                    offset += lanes->lane[k].width * 0.5f + offset;
                                    if (lanes->lane[k].type == 2)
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
                                S_vector2 a, b, c, d, r;
                                S_vector p = (*path)[n - 1].pos[(*path)[n - 1].cur_lane];
                                a = S_vector2(p.x, p.z);
                                b = S_vector2(elems[i]->driver->unknown_190.x, elems[i]->driver->unknown_190.y);
                                for (int k = 0; k < (*path)[n + 1].num_lanes; k++)
                                {
                                    p = (*path)[n + 1].pos[k];
                                    c = S_vector2(p.x, p.z);
                                    p = (*path)[n + 1].pos[k] - (*path)[n + 2].pos[k];
                                    d = S_vector2(p.x, p.z);
                                    float angle = (float)fabs(AngleTo2(d, b));
                                    if (angle < 2.65f && angle > 0.35f)
                                    {
                                        r.Intersection(a, b, c, d);
                                        if (angle < 1.35f)
                                        {
                                            d = c - r;
                                            d.x *= 0.55f;
                                            d.y *= 0.55f;
                                            b = a - r;
                                            b.x *= 0.1f;
                                            b.y *= 0.1f;
                                            r += b;
                                            r += d;
                                        }
                                        p.x = r.x;
                                        p.z = r.y;
                                        p.y = (*path)[n].pos[k].y;
                                        (*path)[n].pos[k] = p;
                                    }
                                }
                                (*path)[n].fixed = true;
                            }
                        }
                        elems[i]->driver->unknown_190 = heading;
                        int j = path->size();
                        if (j > 1)
                        {
                            j -= 2;
                            if ((*path)[j].road_node & NEARNODE_FLAG &&
                                roads->crossings[(*path)[j + 1].road_node].semaphore)
                            {
                                int b;
                                for (b = v_bridges.size(); b--;)
                                {
                                    if (v_bridges[b].node == (*path)[j + 1].road_node)
                                        break;
                                }
                                if (b < 0)
                                {
                                    S_vector2 dist((*path)[j].pos[0].x - (*path)[j + 1].pos[0].x,
                                        (*path)[j].pos[0].z - (*path)[j + 1].pos[0].z);
                                    dist.x = (float)fabs(dist.x);
                                    dist.y = (float)fabs(dist.y);
                                    if (dist.x > dist.y)
                                        (*path)[j].semaphore_phase = &act_mission->game->semaphore_phase_x;
                                    else
                                        (*path)[j].semaphore_phase = &act_mission->game->semaphore_phase_z;
                                }
                                else
                                    (*path)[j].semaphore_phase = &((C_bridge *)v_bridges[b].bridge)->phase;
                            }
                        }
                        for (n = 0; n < path->size() - 1; n++)
                        {
                            for (int k = (*path)[n + 1].num_lanes; k--;)
                                (*path)[n + 1].distance[k] = ((*path)[n].pos[k] - (*path)[n + 1].pos[k]).Magnitude();
                        }
                    }
                    PrepareNextDir(i, true);
                }
                else
                    DeactivateElem(i, false);
            }
            elems[i]->car->axis = elems[i]->driver->unknown_1c4 | car_flags;
            // 0x4b2e00: two cars that stop for each other
            {
                int n;
                for (n = v_elems.size(); n--;)
                {
                    if (elems[i]->frame != v_elems[n]->frame && elems[i]->driver->unknown_1a4 == v_elems[n]->car &&
                        elems[i]->car == v_elems[n]->driver->unknown_1a4)
                    {
                        S_vector rel = v_elems[n]->car->GetPos() * elems[i]->car->GetInvModelMatrix(false);
                        if (rel.z > 0.0f)
                        {
                            if (v_elems[i]->driver->blocking_car == NULL)
                            {
                                v_elems[i]->driver->unknown_1a4 = NULL;
                                v_elems[i]->driver->unknown_1d8 |= 1;
                            }
                        }
                        else
                        {
                            if (elems[i]->driver->blocking_car == NULL)
                            {
                                elems[i]->driver->unknown_1a4 = NULL;
                                elems[i]->driver->unknown_1d8 |= 1;
                            }
                        }
                    }
                }
            }
        }
        else if (elems[i]->active && elems[i]->frame && elems[i]->unknown_14d)
        {
            S_vector d = elems[i]->frame->GetPos() - cam_pos;
            float max_dist = unknown_224;
            float sq = d.Square();
            float dist;
            if (sq < 1e-8f)
                dist = 0.0f;
            else if (fabs(sq - 1.0f) < 1e-8)
                dist = 1.0f;
            else
                dist = sqrtf(sq);
            if (i > -1)
                elems[i]->camera_dist = dist;
            float angle = cam_dir.AngleTo(d);
            float factor;
            if (angle < 1.571f)
                factor = (1.0 - sin(angle)) * 0.3 + 0.7;
            else
                factor = 0.7f;
            if (!(dist < max_dist * factor))
            {
                DeactivateElem(i, false);
            }
        }
    }
}



// The next road of an element's car at the crossing it drives to (PS2 name and parameters; b: count the car on the
// road): of the crossing's other roads with a lane to drive in the one with the fewest cars (at random among the ones
// not full), the lane the car takes there and the turn signal it gives, set into the driver's path. AI's (on the PC
// after it: PS2's ActivateElems calls it too, where the PC's has the same code written out).
// FUNCTION: GAME 0x4b30b0
bool C_traffic_car::PrepareNextDir(int index, bool b)
{
    std::vector<S_car_node> &path0 = elems[index]->driver->path;
    ushort cross = path0[path0.size() - 1].road_node;
    ushort prev = path0[path0.size() - 2].road_node;
    C_roads *roads = act_mission->GetRoads();
    ushort prev_idx;
    ushort conn_idx[4];
    ushort order[3];
    ushort pos;
    float angle[4];
    S_vector2 dir;
    S_vector2 v;
    float ratio[4];
    dir = S_vector2(roads->crossings[cross].pos.x - roads->nodes[prev & NEARNODE_INDEX].pos.x,
                    roads->crossings[cross].pos.z - roads->nodes[prev & NEARNODE_INDEX].pos.z);
    int n = 0;
    for (int i = 0; i < 4; i++)
    {
        if (roads->crossings[cross].lanes[i].cross != NEARNODE_NONE && roads->crossings[cross].conns[i] != prev &&
            roads->crossings[cross].conns[i] != NEARNODE_NONE)
        {
            int count = 0;
            for (int j = 0; j < 4; j++)
            {
                if (roads->crossings[cross].lanes[i].lane[j].type == 2)
                    count++;
            }
            if (count)
            {
                conn_idx[n] = i;
                v = S_vector2(
                    roads->nodes[roads->crossings[cross].conns[i] & NEARNODE_INDEX].pos.x -
                        roads->crossings[cross].pos.x,
                    roads->nodes[roads->crossings[cross].conns[i] & NEARNODE_INDEX].pos.z -
                        roads->crossings[cross].pos.z);
                angle[n] = AngleTo2(v, dir);
                int used = roads->crossings[cross].lanes[i].count + 1;
                int capacity = roads->crossings[cross].lanes[i].capacity;
                if (used > capacity)
                    ratio[n] = (float)used / capacity;
                else
                    ratio[n] = 0;
                if (i > 0)
                {
                    int j;
                    for (j = n; j--;)
                    {
                        if (ratio[order[j]] <= ratio[n])
                            break;
                    }
                    pos = j + 1;
                    for (int k = n; k > pos; k--)
                        order[k] = order[k - 1];
                    order[pos] = n;
                }
                else
                    order[0] = 0;
                n++;
            }
        }
        else if (roads->crossings[cross].conns[i] == prev)
            prev_idx = i;
    }
    if (n == 0)
    {
        int k;
        for (k = 4; k--;)
        {
            if (roads->crossings[cross].conns[k] == prev)
                break;
        }
        int count = 0;
        elems[index]->driver->unknown_188 = k;
        int lane = elems[index]->driver->path[elems[index]->driver->path.size() - 1].cur_lane;
        S_road_lanes &rl = roads->crossings[cross].lanes[k];
        for (int j = 0; j < 4; j++)
        {
            if (rl.lane[j].type == 2)
                count++;
        }
        if (lane > count - 1)
            lane = count - 1;
        elems[index]->driver->unknown_184 = lane;
        if (b)
            roads->crossings[cross].lanes[elems[index]->driver->unknown_188].count++;
        return true;
    }
    int z;
    for (z = 0; z < n; z++)
    {
        if (ratio[order[z]] > 0.0f)
            break;
    }
    int choice;
    if (z == 0)
        choice = order[0];
    else
        choice = order[rand() % z];
    ushort conn = conn_idx[choice];
    int count = 0;
    elems[index]->driver->unknown_188 = conn;
    int lane = elems[index]->driver->path[elems[index]->driver->path.size() - 1].cur_lane;
    int lane_list[4];
    S_road_lanes &rl2 = roads->crossings[cross].lanes[conn];
    for (int j = 0; j < 4; j++)
    {
        if (rl2.lane[j].type == 2)
            lane_list[count++] = j;
    }
    int score = 0;
    if (n == 3)
    {
        for (int j = n; j--;)
        {
            if (j != choice)
            {
                if (angle[choice] <= angle[j])
                    score--;
                if (angle[choice] >= angle[j])
                    score++;
            }
        }
    }
    else if (n == 2)
    {
        int other = 1 - choice;
        if (fabs(angle[choice]) > fabs(angle[other]))
            score = angle[choice] > angle[other] ? 1 : -1;
        else if (fabs(fabs(angle[choice]) - fabs(angle[other])) < 0.35f)
            score = angle[choice] > 0.0f ? 1 : -1;
    }
    if (score > 0)
    {
        int l = 3;
        if (elems[index]->driver->path[elems[index]->driver->path.size() - 1].num_type2 - 1 < 3)
        {
            l = elems[index]->driver->path[elems[index]->driver->path.size() - 1].num_type2 - 1;
            if (l < 0)
                l = 0;
        }
        elems[index]->driver->path[elems[index]->driver->path.size() - 2].cur_lane = l;
        elems[index]->driver->path[elems[index]->driver->path.size() - 1].cur_lane = l;
        elems[index]->driver->path[elems[index]->driver->path.size() - 2].unknown_58 =
            &roads->crossings[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->path[elems[index]->driver->path.size() - 2].lane[l]].count[1];
        elems[index]->driver->path[elems[index]->driver->path.size() - 2].unknown_5c =
            &roads->crossings[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->path[elems[index]->driver->path.size() - 2].lane[l]].count[0];
        lane = 3;
        elems[index]->driver->unknown_19c &= ~DRIVER19C_TURN_LEFT;
        elems[index]->driver->unknown_19c |= DRIVER19C_TURN_RIGHT;
    }
    else if (score < 0)
    {
        lane = 0;
        elems[index]->driver->path[elems[index]->driver->path.size() - 2].cur_lane = 0;
        elems[index]->driver->path[elems[index]->driver->path.size() - 1].cur_lane = 0;
        elems[index]->driver->path[elems[index]->driver->path.size() - 2].unknown_58 =
            &roads->crossings[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->path[elems[index]->driver->path.size() - 2].lane[0]].count[1];
        elems[index]->driver->path[elems[index]->driver->path.size() - 2].unknown_5c =
            &roads->crossings[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->path[elems[index]->driver->path.size() - 2].lane[0]].count[0];
        elems[index]->driver->unknown_19c &= ~DRIVER19C_TURN_RIGHT;
        elems[index]->driver->unknown_19c |= DRIVER19C_TURN_LEFT;
    }
    else
    {
        elems[index]->driver->unknown_19c &= ~DRIVER19C_TURN_RIGHT;
        elems[index]->driver->unknown_19c &= ~DRIVER19C_TURN_LEFT;
        elems[index]->driver->path[elems[index]->driver->path.size() - 2].unknown_58 =
            &roads->crossings[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->path[elems[index]->driver->path.size() - 2].lane[lane]].count[1];
        elems[index]->driver->path[elems[index]->driver->path.size() - 2].unknown_5c =
            &roads->crossings[cross].lanes[prev_idx]
                 .lane[elems[index]->driver->path[elems[index]->driver->path.size() - 2].lane[lane]].count[0];
        if (elems[index]->driver->path[elems[index]->driver->path.size() - 2].lane[lane] > lane_list[lane] &&
            count - 1 > lane)
        {
            for (int k = lane + 1; k < count; k++)
            {
                if (elems[index]->driver->path[elems[index]->driver->path.size() - 2].lane[lane] == lane_list[k])
                {
                    lane = k;
                    break;
                }
            }
        }
    }
    if (lane > count - 1)
        lane = count - 1;
    elems[index]->driver->unknown_184 = lane;
    if (b)
        roads->crossings[cross].lanes[elems[index]->driver->unknown_188].count++;
    return true;
}

// The counters of the crossing's roads a lock holds, put back (PS2 name and parameters: the element and the index of
// its driver's lock). Inline: DeactivateElem inlines it, AI calls the copy.
// FUNCTION: GAME 0x4b3e10
inline void C_traffic_car::ClearBlocking(int index, int i)
{
    C_driver *driver = elems[index]->driver;
    S_LOCKCROSS &lock = driver->lock_crosses[i];
    S_road_crossing &crossing = roads->crossings[lock.crossing];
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

// The lanes of a road of a crossing that lead to the crossing (the name is ours): their indices into list, and how
// many. A road without a crossing at its end counts all four lanes.
static __forceinline int GetRoadLanes(C_roads *roads, S_road_crossing *crossing, const S_LOCKCROSS &lock, int road,
    int *list)
{
    int n = 0;
    ushort other = crossing->lanes[road].cross;
    if (other == NEARNODE_NONE)
    {
        for (int l = 0; l < 4; l++)
            list[n++] = l;
    }
    else
    {
        S_road_crossing *back = &roads->crossings[other];
        int j;
        for (j = 0; j < 4; j++)
        {
            if (back->lanes[j].cross == lock.crossing)
                break;
        }
        for (int l = 0; l < 4; l++)
        {
            if (back->lanes[j].lane[l].type == 2)
                list[n++] = l;
        }
    }
    return n;
}

// A lane of a road the lock holds, counted in the lane and kept in the lock (the names are ours)
static inline void LockFirst(S_road_crossing *crossing, S_LOCKCROSS &lock, int road, int lane)
{
    crossing->lanes[road].lane[lane].count[1]++;
    lock.first[road][lane] = true;
}

static inline void LockSecond(S_road_crossing *crossing, S_LOCKCROSS &lock, int road, int lane)
{
    lock.second[road][lane] = true;
    crossing->lanes[road].lane[lane].count[0]++;
}

// The lanes of the crossing at a node of the car's path that the car holds while it drives through (PS2 name and
// parameters: the element and the node's index in its driver's path): counted in the crossing's lanes and kept as a
// lock of the driver, which ClearBlocking puts back. Only for crossings of three or four roads.
// FUNCTION: GAME 0x4b3ea0
void C_traffic_car::LockCrossing(int index, int i)
{
    C_driver *driver = elems[index]->driver;
    int num_lanes = 0;
    S_car_node *node = &driver->path[i];
    ushort cross = node->road_node;
    S_road_crossing *crossing = &roads->crossings[cross];
    S_LOCKCROSS lock;
    int lanes[4];
    int j;
    memset(&lock, 0, sizeof(S_LOCKCROSS));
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
    if (driver->path.size() == i + 1)
    {
        to = driver->unknown_188;
        next_lane = driver->unknown_184;
    }
    else
    {
        for (to = 4; to--;)
        {
            if (crossing->conns[to] == node[1].road_node)
                break;
        }
        next_lane = node[1].cur_lane;
    }
    for (int l = 0; l < 4; l++)
    {
        if (crossing->lanes[to].lane[l].type == 2)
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
        int next = from + 1;
        if (next > 2)
            next = 0;
        if (next == to)
        {
            int p = from - 1;
            if (p < 0)
                p = 2;
            n = GetRoadLanes(roads, crossing, lock, p, lanes);
            if (fabs(crossing->lanes[p].angle + crossing->lanes[to].angle - PI) < 0.35f)
            {
                for (j = 0; j < n; j++)
                {
                    LockFirst(crossing, lock, p, lanes[j]);
                    if (j < n - 1 || num_lanes < 2)
                        LockSecond(crossing, lock, p, lanes[j]);
                }
            }
            else if (fabs(crossing->lanes[p].angle - PI) < 0.35f)
            {
                for (j = 0; j < n; j++)
                {
                    if (j == 0 || num_lanes < 2)
                    {
                        LockFirst(crossing, lock, p, lanes[j]);
                        LockSecond(crossing, lock, p, lanes[j]);
                    }
                }
            }
            else if (fabs(crossing->lanes[to].angle - PI) < 0.35f)
            {
                for (j = 0; j < n; j++)
                {
                    LockFirst(crossing, lock, p, lanes[j]);
                    if (j < n - 1 || next_lane + 1 == num_lanes)
                        LockSecond(crossing, lock, p, lanes[j]);
                }
            }
            else
            {
                for (j = 0; j < n; j++)
                {
                    LockFirst(crossing, lock, p, lanes[j]);
                    if (j < n - 1 || next_lane + 1 == num_lanes)
                        LockSecond(crossing, lock, p, lanes[j]);
                }
            }
            if (fabs(crossing->lanes[p].angle + crossing->lanes[to].angle - PI) < 0.35f)
            {
                n = GetRoadLanes(roads, crossing, lock, to, lanes);
                for (j = 0; j < n; j++)
                {
                    LockFirst(crossing, lock, to, lanes[j]);
                    if (j < n - 1)
                        LockSecond(crossing, lock, to, lanes[j]);
                }
            }
            else if (fabs(crossing->lanes[p].angle - PI) < 0.35f)
            {
                n = GetRoadLanes(roads, crossing, lock, to, lanes);
                if (n != 0)
                    LockSecond(crossing, lock, to, lanes[0]);
            }
            else if (fabs(crossing->lanes[to].angle - PI) < 0.35f)
            {
                n = GetRoadLanes(roads, crossing, lock, to, lanes);
                if (n != 0)
                    LockSecond(crossing, lock, to, lanes[0]);
            }
            else
            {
                n = GetRoadLanes(roads, crossing, lock, to, lanes);
                if (n != 0)
                    LockSecond(crossing, lock, to, lanes[0]);
            }
        }
        else
        {
            int p = from + 1;
            if (p > 2)
                p = 0;
            if (fabs(crossing->lanes[p].angle + crossing->lanes[to].angle - PI) < 0.35f)
            {
                n = GetRoadLanes(roads, crossing, lock, p, lanes);
                for (j = 0; j < n; j++)
                {
                    LockFirst(crossing, lock, p, lanes[j]);
                    if (j < n - 1 && next_lane == 0)
                        LockSecond(crossing, lock, p, lanes[j]);
                }
            }
            else if (fabs(crossing->lanes[to].angle - PI) < 0.35f)
            {
                n = GetRoadLanes(roads, crossing, lock, p, lanes);
                if (n != 0)
                    LockFirst(crossing, lock, p, lanes[n - 1]);
            }
            else if (fabs(crossing->lanes[p].angle - PI) < 0.35f)
            {
                n = GetRoadLanes(roads, crossing, lock, p, lanes);
                if (n != 0 && num_lanes < 2)
                    LockSecond(crossing, lock, p, lanes[0]);
            }
            else
            {
                n = GetRoadLanes(roads, crossing, lock, p, lanes);
                if (n != 0 && num_lanes < 2)
                    LockSecond(crossing, lock, p, lanes[0]);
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
        if ((from - 1 & 3) == to)
        {
            n = GetRoadLanes(roads, crossing, lock, others[0], lanes);
            if (num_lanes > 1)
            {
                if (n != 0)
                    LockFirst(crossing, lock, others[0], lanes[n - 1]);
            }
            else
            {
                for (j = 0; j < n; j++)
                    LockFirst(crossing, lock, others[0], lanes[j]);
            }
            n = GetRoadLanes(roads, crossing, lock, others[1], lanes);
            if (num_lanes < 2 && n != 0)
                LockSecond(crossing, lock, others[1], lanes[0]);
        }
        else if ((from + 1 & 3) == to)
        {
            n = GetRoadLanes(roads, crossing, lock, others[0], lanes);
            if (num_lanes < 2)
            {
                for (j = 0; j < n; j++)
                {
                    LockFirst(crossing, lock, others[0], lanes[j]);
                    LockSecond(crossing, lock, others[0], lanes[j]);
                }
            }
            else
            {
                for (j = 0; j < n; j++)
                {
                    LockFirst(crossing, lock, others[0], lanes[j]);
                    if (j < n - 1)
                        LockSecond(crossing, lock, others[0], lanes[j]);
                }
            }
            n = GetRoadLanes(roads, crossing, lock, others[1], lanes);
            if (num_lanes > 1)
            {
                if (n != 0)
                {
                    LockFirst(crossing, lock, others[1], lanes[0]);
                    LockSecond(crossing, lock, others[1], lanes[0]);
                }
            }
            else
            {
                for (j = 0; j < n; j++)
                {
                    LockFirst(crossing, lock, others[1], lanes[j]);
                    if (j == 0)
                        LockSecond(crossing, lock, others[1], lanes[0]);
                }
            }
            n = GetRoadLanes(roads, crossing, lock, to, lanes);
            for (j = 0; j < n; j++)
            {
                LockFirst(crossing, lock, to, lanes[j]);
                if (j == 0)
                    LockSecond(crossing, lock, to, lanes[0]);
            }
        }
        else
        {
            n = GetRoadLanes(roads, crossing, lock, others[0], lanes);
            for (j = 0; j < n; j++)
            {
                LockFirst(crossing, lock, others[0], lanes[j]);
                if (j == 0 && next_lane == 0)
                    LockSecond(crossing, lock, others[0], lanes[0]);
            }
            n = GetRoadLanes(roads, crossing, lock, others[1], lanes);
            for (j = 0; j < n; j++)
            {
                LockFirst(crossing, lock, others[1], lanes[j]);
                if (j < n - 1 || next_lane == num_lanes - 1)
                    LockSecond(crossing, lock, others[1], lanes[j]);
            }
            n = GetRoadLanes(roads, crossing, lock, to, lanes);
            if (n != 0)
                LockSecond(crossing, lock, to, lanes[0]);
        }
    }
    elems[index]->driver->lock_crosses.push_back(lock);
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
            if (elem && elem->active && !elem->unknown_151 && elem->car->act_state == ACTSTATE_ACTIVE &&
                !elem->unknown_154)
            {
                if (elem->car->dead)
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
                if (car->speed < 0.5f || car->act_state == ACTSTATE_NONE)
                {
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(v_mafian[i].car);
                    if (!v_mafian[i].human1->dead)
                        v_mafian[i].human1->Use_Actor(v_mafian[i].car, 2, 0, 0);
                    if (v_mafian[i].human2 && !v_mafian[i].human2->dead)
                        v_mafian[i].human2->Use_Actor(v_mafian[i].car, 2, 0, 0);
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
    unknown_70 = true;
    C_actor::GameInit();
    elems = NULL;
    pools = NULL;
    unknown_78 = 0;
    pool_sizes = NULL;
    unknown_214 = 0;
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
    if (total == 0.0f)
        return;
    num_elems = (int)(unknown_21c * elems_coefff);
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
    memset(elems, 0, num_elems * 4);
    memset(pools, 0, num_names * 4);
    float *acc = new float[num_names];
    memset(acc, 0, num_names * 4);
    {
        float scale = 1.0f / total;
        int k = 0;
        int m = 0;
        while (m < 100)
        {
            float x = scale * names[k].weight;
            if (names[k].police)
                x *= police_coefff;
            else if (names[k].mafia)
                x *= mafian_coefff;
            acc[k] += x;
            if (acc[k] < 1.0f)
            {
                if (++k >= num_names)
                    k = 0;
                continue;
            }
            acc[k] -= 1.0f;
            unknown_84[m] = k;
            if (++k >= num_names)
                k = 0;
            m++;
        }
    }
    pool_sizes = new int[num_names];
    memset(pool_sizes, 0, num_names * 4);
    for (int p = 0; p < 100; p++)
    {
        memset(acc, 0, num_names * 4);
        for (int c = 0; c < num_elems; c++)
        {
            int at = p + c;
            if (at > 99)
                at -= 100;
            acc[unknown_84[at]] += 1.0f;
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
        for (int k1 = 0; k1 < 10; k1++)
            colors[k1] = false;
        int ncolors = mafiaCarDatabase.GetCarMaxColor(mafiaCarDatabase.GetIDByModel(names[i].name, 0, 0) & 0xffff) + 1;
        for (int k2 = 0; k2 < ncolors; k2++)
            colors[k2] = true;
        int last = 9;
        while (last >= 0 && !colors[last])
            last--;
        if (last < 0)
        {
            if (as1)
                as1->Release();
            if (as2)
                as2->Release();
            player = act_mission->GetGame()->player;
            unknown_25c[0] = 1;
            roads = act_mission->GetRoads();
            dame_slofika_vcil = false;
            GameDone();
            return;
        }
        if (ncolors > names[i].max_colors)
        {
            if (i % 2)
                memset(colors + names[i].max_colors, 0, 10 - names[i].max_colors);
            else
            {
                for (int k3 = 0; k3 < ncolors - names[i].max_colors; k3++)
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
                pools[i][j].frame = pools[i][j].car->frame;
            else
            {
                pools[i][j].frame = driver->CreateFrame(FRAME_MODEL);
                model_cache.Open((I3D_model *)pools[i][j].frame, buff, 0, NULL, NULL, NULL);
                created = true;
            }
            pools[i][j].police = names[i].police;
            pools[i][j].mafia = false;
            if (!names[i].police)
                pools[i][j].mafia = names[i].mafia;
            pools[i][j].unknown_154 = false;
            pools[i][j].unknown_14f = names[i].unknown_1d;
            // STRING: GAME 0x634a70
            pools[i][j].frame->SetName("traffic_element");
            pools[i][j].frame->SetOn(false);
            C_actor **p = new C_actor *;
            *p = pools[i][j].car;
            SetFrameActor(pools[i][j].frame, p);
            if (created)
            {
                pools[i][j].car = new C_car;
                pools[i][j].car->unknown_c70 = 1;
                pools[i][j].car->Init(pools[i][j].frame);
                pools[i][j].car->GameInit();
            }
            pools[i][j].car->unknown_65 = true;
            pools[i][j].car->SetCutTime(0x2a);
            pools[i][j].car->SetDetailFlags(0);
            pools[i][j].car->EnableSounds(true);
            pools[i][j].car->SetTrafficCar(true);
            pools[i][j].car->SetEnterProtect(true);
            pools[i][j].car->DeactivateCar(0);
            pools[i][j].active = 0;
            act_mission->GetGame()->DelFrameForShadow(pools[i][j].frame, (E_shadow_type)1);
            pools[i][j].driver = new C_driver;
            pools[i][j].driver->SetCar(pools[i][j].car);
            // The car's driver models. Police: the two policemen "pol01" and "pol11"; the
            // mafia's cars: the models by the mafia's mask; the others': by the car's own civil mask.
            if (pools[i][j].police)
            {
                pools[i][j].car->police_car = true;
                pools[i][j].driver_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                // STRING: GAME 0x634a64
                if (model_cache.Open(pools[i][j].driver_model, "pol01.i3d", 0, NULL, NULL, NULL) == I3D_OK)
                {
                    C_actor::DebustizeFrame(pools[i][j].driver_model);
                    C_actor::NoShadowFrame(pools[i][j].driver_model);
                    // STRING: GAME 0x634a54
                    pools[i][j].driver_model->SetName("trf_car_driver1");
                    pools[i][j].driver_model->SetOn(true);
                    pools[i][j].driver_model->LinkTo(pools[i][j].frame, 0);
                    pools[i][j].driver_model->SetPos(pools[i][j].car->v_seats[0].pos);
                    pools[i][j].driver_model->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
                    pools[i][j].driver_model->Update();
                    if (as1)
                    {
                        pools[i][j].driver_model->SetAnimation(as1, 0, 1.0f, 0);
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
                    // STRING: GAME 0x634990
                    if (model_cache.Open(pools[i][j].passenger_model, "pol11.i3d", 0, NULL, NULL, NULL) == I3D_OK)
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
                            pools[i][j].passenger_model->SetAnimation(as2, 0, 1.0f, 0);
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
                pools[i][j].car->unknown_2105 = true;
                pools[i][j].driver_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                std::vector<char *> models;
                mafiaCarDatabase.GetPlayersByCivilMask(TRAFFIC_CIVILMASK_MAFIA, &models);
                int num_models = models.size();
                const char *model_name;
                if (num_models)
                    model_name = models[rand() % num_models];
                else
                    model_name = "czena06.i3d";
                if (model_cache.Open(pools[i][j].driver_model, model_name, 0, NULL, NULL, NULL) == I3D_OK)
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
                        pools[i][j].driver_model->SetAnimation(as1, 0, 1.0f, 0);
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
                    if (num_models)
                        model_name = models[rand() % num_models];
                    else
                        model_name = "czena06.i3d";
                    if (model_cache.Open(pools[i][j].passenger_model, model_name, 0, NULL, NULL, NULL) == I3D_OK)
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
                            pools[i][j].passenger_model->SetAnimation(as2, 0, 1.0f, 0);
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
                mafiaCarDatabase.GetPlayersByCivilMask(
                    mafiaCarDatabase.GetCivilMaskByModel(pools[i][j].car->model_name), &models);
                int num_models = models.size();
                const char *model_name;
                if (num_models)
                    model_name = models[rand() % num_models];
                else
                    model_name = "czena06.i3d";
                if (model_cache.Open(pools[i][j].driver_model, model_name, 0, NULL, NULL, NULL) == I3D_OK)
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
                        pools[i][j].driver_model->SetAnimation(as1, 0, 1.0f, 0);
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
                mafiaIndicators.RadarAddCar(pools[i][j].car, 0xff009fff);
            else if (pools[i][j].mafia)
                mafiaIndicators.RadarAddCar(pools[i][j].car, 0xffff9f00);
            else
                mafiaIndicators.RadarAddCar(pools[i][j].car, 0xffb0e0b0);
            j++;
        }
    }
    mafiaCarDatabase.UnloadDetails();
    if (as1)
        as1->Release();
    if (as2)
        as2->Release();
    player = act_mission->GetGame()->player;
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
        std::vector<C_actor *> &all = act_mission->actors;
        for (int n2 = all.size(); n2--;)
        {
            if (all[n2]->type != ACTOR_BRIDGE)
                continue;
            ushort node = roads->GetNearNode(all[n2]->GetWorldPos()) & NEARNODE_INDEX;
            S_vector d0 = roads->crossings[roads->nodes[node].cross0].pos - all[n2]->GetWorldPos();
            S_vector d1 = roads->crossings[roads->nodes[node].cross1].pos - all[n2]->GetWorldPos();
            S_BRIDGE bridge;
            bridge.bridge = all[n2];
            if (d0.x * d0.x + d0.z * d0.z + d0.y * d0.y < d1.x * d1.x + d1.z * d1.z + d1.y * d1.y)
                bridge.node = roads->nodes[node].cross0;
            else
                bridge.node = roads->nodes[node].cross1;
            v_bridges.push_back(bridge);
        }
    }
    for (int n3 = C_actor::global_actors.size(); n3--;)
    {
        if (C_actor::global_actors[n3]->type == ACTOR_CAR)
        {
            // STRING: GAME 0x634a1c
            if (!strncmp("Corle auto", C_actor::global_actors[n3]->frame->GetName(), 10))
            {
                int v = atoi(C_actor::global_actors[n3]->frame->GetName() + 10);
                if (v > cores_count)
                    cores_count = v + 1;
            }
        }
    }
    unknown_25c[0] = 1;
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
        int i = num_elems;
        if (i)
        {
            do
            {
                S_ELEMENT *elem = elems[--i];
                if (elem && elem->active)
                    DeactivateElem(i, true);
            } while (i);
        }
        if (pool_sizes && pools)
        {
            int name = num_names;
            if (name)
            {
                do
                {
                    int n = pool_sizes[--name];
                    if (n)
                    {
                        int idx = n;
                        for (int j = n; j; j--)
                        {
                            idx--;
                            if (pools[name] && pools[name][idx].frame)
                            {
                                I3D_frame *frame = pools[name][idx].frame;
                                int k = v_elems.size();
                                if (k)
                                {
                                    do
                                    {
                                        S_ELEMENT *e = v_elems[--k];
                                        if (e->frame == frame)
                                        {
                                            v_elems.erase(v_elems.begin() + k);
                                            break;
                                        }
                                    } while (k);
                                }
                                C_driver *driver = pools[name][idx].driver;
                                if (driver)
                                    delete driver;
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
                } while (name);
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
    int ext = v_elems_external.size();
    if (ext)
    {
        do
        {
            S_ELEMENT *elem = v_elems_external[--ext];
            C_driver *driver = elem->driver;
            if (driver)
                delete driver;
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
        } while (ext);
    }
    int mafian = v_mafian.size();
    if (mafian)
    {
        int m = mafian;
        for (int c = mafian; c; c--)
            act_mission->GetGame()->GetSledovacka()->RemoveCar(v_mafian[--m].car);
    }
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
        act_mission->game->DelDriverMan(model);
        model->SetOn(false);
        model->Update();
        v_elems[i]->unknown_14d = true;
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

// The model of a pedestrian walks to the car (PS2 name, Czech: "walk to the tail"): the traffic's car of the model's
// becomes its, false where the car isn't one of the traffic's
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
        v_elems[index]->unknown_14e = true;
        v_elems[index]->unknown_14d = false;
        if (v_elems[index]->passenger_model)
        {
            act_mission->game->DelDriverMan(v_elems[index]->passenger_model);
            v_elems[index]->passenger_model->LinkTo(NULL, 0);
            v_elems[index]->passenger_model->Release();
            v_elems[index]->passenger_model = NULL;
        }
        v_elems[index]->passenger_model = model;
        v_elems[index]->car->SetOwner(NULL, 0, 0.0f);
        v_elems[index]->car->SetSeatMass(0, 10.0f);
        v_elems[index]->driver->unknown_1d8 &= ~2;
        v_elems[index]->driver->flags &= ~2;
        if (v_elems[index]->driver->path[v_elems[index]->driver->next_node].cur_lane > 0)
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
                    false, (uint)-1);
                v_elems[index]->car->OpenDoor(0, 1.0f, false);
                v_elems[index]->unknown_14c = true;
            }
            v_elems[index]->car->SetEnterProtect1(0, false);
            v_elems[index]->car->LockVehicle(true);
            v_elems[index]->car->SetDriver(true);
        }
        return true;
    }
    return false;
}

// The traffic's cars put the police's (PS2 name, Czech slang, roughly "move your arse"; static, the actor in ecx, the
// vector in edx): for up to i of them, the last first (only car's where given) that are within f (a square) of the
// actor, with b also ahead of the car, and in the clear, a free car of the road blocks of the same model, or a new
// one of its model, takes the place and the speed; each is added to cars and counted in chlupac_count
// FUNCTION: GAME 0x4b8940
void C_traffic_car::HulaaaaaMuf(C_actor *act, std::vector<C_car *> &cars, int i, bool b, C_car *car, float f)
{
    int index = v_elems.size();
    while (index-- && i > 0)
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
            if (b)
            {
                S_vector p = v_elems[index]->car->GetPos();
                S_vector d = act->GetWorldPos() - p;
                if (d.Square() > f)
                    continue;
                if (d.y * v_elems[index]->car->unknown_c3c.y + d.z * v_elems[index]->car->unknown_c3c.z +
                    d.x * v_elems[index]->car->unknown_c3c.x < 0.0f)
                    continue;
                if (gifCollision.TestLineHStatic(v_elems[index]->car->world_pos, d, NULL, NULL, 0))
                    continue;
            }
            else
            {
                S_vector p = v_elems[index]->car->GetPos();
                S_vector d = act->GetWorldPos() - p;
                if (d.Square() > f)
                    continue;
                if (gifCollision.TestLineHStatic(v_elems[index]->car->world_pos, d, NULL, NULL, 0))
                    continue;
            }
        }
        C_car *new_car = act_mission->game->shvestky.MasVolnouPlecku(v_elems[index]->car->GetModelName());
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
                        model->LinkTo(act_mission->scene->primary_sector, 0);
                        model->SetPos(v_elems[index]->frame->GetWorldPos());
                        model->SetRot(v_elems[index]->frame->GetWorldRot());
                        act_mission->game->AddTemporaryActor(new_car);
                        new_car->unknown_65 = true;
                        model->Release();
                        new_car->DeactivateCar(0);
                        new_car->temporary = true;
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
            if (new_car->act_state == ACTSTATE_NONE)
                MessageBeep(-1);
            new_car->frame->SetOn(true);
            new_car->frame->LinkTo(act_mission->scene->primary_sector, 0);
            new_car->frame->SetPos(v_elems[index]->frame->GetWorldPos());
            new_car->frame->SetRot(v_elems[index]->frame->GetWorldRot());
        }
        if (new_car)
        {
            new_car->Reset(0.0f, true);
            new_car->SetFuel(new_car->GetTankSize());
            new_car->SetVelocity(v_elems[index]->car->velocity);
            new_car->SetAngularVelocity(v_elems[index]->car->angular_velocity);
            new_car->unknown_2218 = false;
            new_car->SetEngineOn(true, true);
            v_elems[index]->unknown_152 = true;
            v_elems[index]->car->SetMainLights(false);
            chlupac_count++;
            cars.push_back(new_car);
            i--;
        }
    }
}

// The traffic car's driver gets angry at the car that hit it (PS2 name, Czech, roughly "what are you doing, you
// driver"): the police are told where the element is a parked one, not yet angry
// FUNCTION: GAME 0x4b9460
void C_traffic_car::CoDelasTyCuraku(C_car *car, C_actor *act, float f)
{
    int i = v_elems.size();
    while (i--)
    {
        S_ELEMENT *elem = v_elems[i];
        if (elem->car == car && elem->police && !elem->unknown_152)
        {
            act_mission->game->shvestky.StrcilJsemHoPoldumDoVyfuku(act, car, f);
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
            if (act->type == ACTOR_CAR)
                player = ((C_car *)act)->driven_by_player;
            else
                player = (C_human *)act == act_mission->game->player;
            if (elem->mafia && player && !elem->unknown_152)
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
        if (v_elems[i]->car != act1)
            continue;
        if (v_elems[i]->car->driver_killed)
            return;
        C_car *car = new C_car;
        if (car)
        {
            I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            if (model)
            {
                char model_file[128];
                sprintf(model_file, "%s0%d.i3d", v_elems[i]->car->model_name, v_elems[i]->car->GetColor());
                if (model_cache.Open(model, model_file, 0, NULL, NULL, NULL) == I3D_OK)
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
                    model->LinkTo(act_mission->scene->primary_sector, 0);
                    car->DeactivateCar(0);
                    model->SetPos(v_elems[i]->frame->GetWorldPos());
                    model->SetRot(v_elems[i]->frame->GetWorldRot());
                    act_mission->GetGame()->AddTemporaryActor(car);
                    car->unknown_65 = true;
                    car->temporary = true;
                    car->Reset(0.0f, true);
                    float fuel = car->tank_size;
                    car->SetFuel(fuel);
                    car->SetVelocity(v_elems[i]->car->velocity);
                    car->SetAngularVelocity(v_elems[i]->car->angular_velocity);
                    car->unknown_2218 = false;
                    car->SetEngineOn(true, true);
                    car->mafia_car = true;
                    v_elems[i]->unknown_152 = true;
                    v_elems[i]->car->SetDynamicCollsOff(true);
                    v_elems[i]->car->SetMainLights(false);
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
                    human_model->Duplicate(v_elems[i]->driver_model);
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
                    human->human_type = HUMAN_TYPE_UNKNOWN_10;
                    human->max_properties[HUMAN_PROPERTY_15] = 1.0f;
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
                    human->unknown_65 = true;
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
                    if (v_elems[i]->passenger_model)
                    {
                        human_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                        human_model->Duplicate(v_elems[i]->passenger_model);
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
                        human->human_type = HUMAN_TYPE_UNKNOWN_10;
                        human->max_properties[HUMAN_PROPERTY_15] = 1.0f;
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
                        human->unknown_65 = true;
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
                    act_mission->GetGame()->sledovacka.AddCarHunt(car, attacker, SLEDF_UNKNOWN_200, 20,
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
// speed and fuel (PS2 name, Czech slang: "they took my car, the swine"; the car in ecx)
// FUNCTION: GAME 0x4ba300
C_car *C_traffic_car::SebraliMiKaaaruSvine(C_car *car)
{
    int i = v_elems.size();
    if (i)
    {
        do
        {
            i--;
            S_ELEMENT *e = v_elems[i];
            if (e->car != car)
                continue;
            if (e->unknown_151)
            {
                float t = car->tank_size;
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
                    if (model_cache.Open(model, name, 0, NULL, NULL, NULL) == I3D_OK)
                    {
                        char model_name[128];
                        // STRING: GAME 0x634ac8
                        sprintf(model_name, "Corle auto%d", cores_count++);
                        model->SetName(model_name);
                        model->LinkTo(act_mission->scene->primary_sector, 0);
                        model->SetPos(v_elems[i]->frame->GetWorldPos());
                        model->SetRot(v_elems[i]->frame->GetWorldRot());
                        if (copy->Init(model))
                        {
                            copy->InitCar(&v_elems[i]->car->init, 0);
                            act_mission->game->AddTemporaryActor(copy);
                            copy->SetTemporary(true);
                            copy->SetVelocity(v_elems[i]->car->velocity);
                            copy->SetAngularVelocity(v_elems[i]->car->angular_velocity);
                            copy->unknown_2218 = false;
                            copy->SetEngineOn(v_elems[i]->car->engine_on, true);
                            v_elems[i]->unknown_152 = true;
                            v_elems[i]->car->SetMainLights(false);
                            v_elems[i]->frame->SetOn(false);
                            v_elems[i]->car->SetEnterProtect(true);
                            model->Release();
                            float t = copy->tank_size;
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
        } while (i);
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
            uint next = driver->next_node;
            if (driver->path[next].road_node == node || (next > 0 && driver->path[next - 1].road_node == node))
                count++;
        }
    }
    return count;
}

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

// PS2 name (Czech, roughly "so now I buy them all from you"): the elements that are parked are all given up
// FUNCTION: GAME 0x4bad80
void C_traffic_car::TakATedSiVasKupim_Vsecky()
{
    for (int i = 0; i < num_elems; i++)
    {
        S_ELEMENT *elem;
        if (elems && (elem = elems[i]) && elem->active && elem->unknown_154)
            DeactivateElem(i, false);
    }
}

// A traffic car hit by a tile (PS2 name, Czech "I got hit by a tile"): its driver's model dies where the tile hit it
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
            act_mission->game->DelDriverMan(model);
            v_elems[i]->anims.Init(model);
            // STRING: GAME 0x634ad8
            v_elems[i]->anims.SetAnim("smrt auto ridic01.I3D", false, false, true, 4.0f, 0.0f, false, false, NULL,
                false, -1);
            uint time, length;
            v_elems[i]->anims.GetActiveAnimTime(time, length);
            v_elems[i]->anims.Tick(length);
            elem = v_elems[i];
            if (elem->driver_model == frm)
                elem->car->driver_killed = true;
            break;
        }
    }
}

// PS2 name (Czech, roughly "so give me the plate then, I'll take her away"): the player's driving car is taken over
// by the traffic as one of its own, its seats' humans put out of the game. False where the traffic has none or no road
// leads the car on.
// FUNCTION: GAME 0x4baec0
bool C_traffic_car::NoTakMiTedaDajTuPleckuJaJuOdvezu(C_car *car)
{
    if (!v_elems.size())
        return false;
    int n = v_elems_external.size();
    if (n)
        do
        {
            if (v_elems_external[--n]->car == car)
                return true;
        } while (n);
    n = v_elems.size();
    if (n)
        do
        {
            S_ELEMENT *e = v_elems[--n];
            if (e->car == car || e->unknown_10 == car)
                return true;
        } while (n);
    ChlupatejVystrik();
    C_driver *drv = new C_driver;
    C_roads *roads = act_mission->GetRoads();
    ushort node = roads->GetNearNode(car->pos) | NEARNODE_FLAG;
    ushort next = roads->nodes[node & NEARNODE_INDEX].conns[0];
    if (!(next & NEARNODE_FLAG))
        next = roads->nodes[node & NEARNODE_INDEX].conns[1];
    S_vector from = roads->nodes[node & NEARNODE_INDEX].pos;
    S_vector to = roads->nodes[next & NEARNODE_INDEX].pos;
    S_vector dir;
    dir = from - to;
    if (car->GetDir().Dot(dir) < 0.0f)
    {
        dir = -dir;
        ushort tmp = node;
        node = next;
        next = tmp;
    }
    dir.Normalize();
    drv->next_node = 1;
    drv->unknown_178 = false;
    if (!roads->NPC_FindPathFromNodeToCross(next & NEARNODE_INDEX, dir, &drv->path))
    {
        delete drv;
        return false;
    }
    S_road_lanes *lanes = drv->path[0].lanes;
    int type2 = 0;
    for (int l = 0; l < 4; l++)
    {
        if (lanes->lane[l].type == 2)
            type2++;
    }
    if (!type2)
    {
        delete drv;
        return false;
    }
    rand();
    ushort cross = drv->path[drv->path.size() - 1].road_node == roads->nodes[node & NEARNODE_INDEX].cross0 ?
        roads->nodes[node & NEARNODE_INDEX].cross1 : roads->nodes[node & NEARNODE_INDEX].cross0;
    if (cross == NEARNODE_NONE)
    {
        delete drv;
        return false;
    }
    delete drv;
    S_ELEMENT *elem = new S_ELEMENT;
    memset(elem, 0, sizeof(S_ELEMENT));
    elem->frame = car->frame;
    elem->unknown_14f = 1;
    elem->car = car;
    elem->car->SetCutTime(42);
    elem->driver = new C_driver;
    elem->driver->SetCar(elem->car);
    elem->unknown_154 = 1;
    elem->police = 1;
    elem->car->police_car = true;
    elem->car->SetTrafficCar(true);
    mafiaIndicators.RadarAddCar(elem->car, 0xff009fff);
    act_mission->GetGame()->GetShvestky()->DelDoRiciActor(car);
    for (n = car->seats.size(); n; )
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
        elem->driver_model->Duplicate(car->GetOwner(0)->frame);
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
            elem->driver_model->SetAnimation(set1, 0, 1.0f, 0);
            elem->driver_model->Tick(100);
            elem->driver_model->StopAnimation(0);
        }
    }
    if (car->GetOwner(1))
    {
        elem->car->SetSeatMass(1, 10.0f);
        elem->passenger_model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
        elem->passenger_model->Duplicate(car->GetOwner(1)->frame);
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
            elem->passenger_model->SetAnimation(set2, 0, 1.0f, 0);
            elem->passenger_model->Tick(100);
            elem->passenger_model->StopAnimation(0);
        }
    }
    if (set1)
        set1->Release();
    if (set2)
        set2->Release();
    for (n = car->seats.size(); n; )
    {
        n--;
        C_human *human = car->GetOwner(n);
        if (human)
        {
            human->Intern_FromCar(act_mission->GetScene()->GetPrimarySector());
            if (!act_mission->GetGame()->GetShvestky()->FreeMyTempActor(human))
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

// A traffic car taken out of the traffic (PS2 name, Czech slang: "he'll beat the car up"): its element's driver,
// models and the element itself are deleted, from the external cars or from this actor's, and the car leaves the
// traffic's cars
// FUNCTION: GAME 0x4bbe90
void C_traffic_car::VypraskeeeKaaaru(C_actor *act)
{
    int i = v_elems_external.size();
    while (i)
    {
        i--;
        if (v_elems_external[i]->car == act)
        {
            delete v_elems_external[i]->driver;
            v_elems_external[i]->driver = NULL;
            if (v_elems_external[i]->driver_model)
            {
                act_mission->game->DelDriverMan(v_elems_external[i]->driver_model);
                v_elems_external[i]->driver_model->LinkTo(NULL, 0);
                v_elems_external[i]->driver_model->Release();
                v_elems_external[i]->driver_model = NULL;
            }
            if (v_elems_external[i]->passenger_model)
            {
                act_mission->game->DelDriverMan(v_elems_external[i]->passenger_model);
                v_elems_external[i]->passenger_model->LinkTo(NULL, 0);
                v_elems_external[i]->passenger_model->Release();
                v_elems_external[i]->passenger_model = NULL;
            }
            delete v_elems_external[i];
            v_elems_external[i] = v_elems_external.back();
            v_elems_external.erase(v_elems_external.end() - 1);
            return;
        }
    }
    int j = num_elems;
    while (j)
    {
        j--;
        if (elems && elems[j] && elems[j]->car == act)
        {
            if (elems[j]->driver)
            {
                delete elems[j]->driver;
                elems[j]->driver = NULL;
                if (elems[j]->driver_model)
                {
                    act_mission->game->DelDriverMan(elems[j]->driver_model);
                    elems[j]->driver_model->LinkTo(NULL, 0);
                    elems[j]->driver_model->Release();
                    elems[j]->driver_model = NULL;
                }
                if (elems[j]->passenger_model)
                {
                    act_mission->game->DelDriverMan(elems[j]->passenger_model);
                    elems[j]->passenger_model->LinkTo(NULL, 0);
                    elems[j]->passenger_model->Release();
                    elems[j]->passenger_model = NULL;
                }
                delete elems[j];
            }
            elems[j] = NULL;
            int k = v_elems.size();
            while (k)
            {
                k--;
                if (v_elems[k]->car == act)
                {
                    v_elems[k] = v_elems.back();
                    v_elems.erase(v_elems.end() - 1);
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
