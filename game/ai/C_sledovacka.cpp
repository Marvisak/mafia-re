// The chases (PS2 C_sledovacka.cpp; the PC's file is the one at 0x4a0320-0x4aa2ac, docs/game-files.md), which starts
// with the constructor, written whole in PS2's order: the constructor, EnableChangeTables, Init and Done, which the
// game's Init and Done call, HoniMiHoNekdoZKanclu, the AI's AddCarHunt, AddCarEscape and AddCarMoveTo, RemoveCar, the
// path's RecompilePath and PreparePath, TickDriver and Tick, which the game's Tick calls, the status' functions,
// VypicujMiToyotu, which C_game::InvalidateActor calls, DevaaateeeZasNeznaCas and the saved game's three. Open:
// RecompilePath's lane loop and register allocation, SaveGameSave's and
// SaveGameLoad's registers, AddCarEscape's (car and this swapped), and the side searches' registers in Tick.

#define GAME_S_VECTOR_NORMALIZE_STEPWISE
#define GAME_S_VECTOR_MAGNITUDE_STEPWISE
#include "ai/C_sledovacka.h"

#include "actors/C_actor.h"
#include "actors/C_bridge.h"
#include "ai/C_driver.h"
#include "ai/road_web.h"
#include "actors/C_human.h"
#include "collision/g_colls.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "ui/g_indicators.h"
#include "vehicles/C_car.h"
#include "vehicles/C_trf_c.h"
#include "vc6_inlining.h"

// The moving objects the chases' lines ahead leave out (the name is ours)
#define CHASE_COLL_FLAGS (DYNCOLLF_UPPER | DYNCOLLF_HUMAN | DYNCOLLF_BOTTLE | DYNCOLLF_PHTHING)

// FUNCTION: GAME 0x4a0320
C_sledovacka::C_sledovacka() :
    road_net(0)
{
}

// The same code as the force feedback's destructor, whose copy the linker kept (0x444670): the marker is that one's
C_sledovacka::~C_sledovacka()
{
}

// GLOBAL: GAME 0x634a18
bool C_sledovacka::change_tables = true;

// FUNCTION: GAME 0x4a0350
void C_sledovacka::EnableChangeTables(bool enable)
{
    change_tables = enable;
}

// The bridges from the mission's last actor, as PS2's: the crossing nearer to the bridge of the two at the ends of the
// road of the node GetNearNode finds. The mission's roads and actors are locals, and the index is masked again where
// the node is taken, as PS2's.
// FUNCTION: GAME 0x4a0360
void C_sledovacka::Init()
{
    C_roads *roads = act_mission->GetRoads();
    std::vector<C_actor *> &actors = act_mission->GetActors();
    for (int i = actors.size(); i--;)
    {
        if (actors[i]->GetType() == ACTOR_BRIDGE)
        {
            S_BRIDGE b;
            b.actor = actors[i];
            ushort n = roads->GetNearNode(actors[i]->GetWorldPos()) & NEARNODE_INDEX;
            S_vector d0 = roads->GetCrossings()[roads->GetNodes()[n].cross0].pos - actors[i]->GetWorldPos();
            S_vector d1 = roads->GetCrossings()[roads->GetNodes()[n].cross1].pos - actors[i]->GetWorldPos();
            if (d0.Magnitude2() < d1.Magnitude2())
                b.node = roads->GetNodes()[n & NEARNODE_INDEX].cross0;
            else
                b.node = roads->GetNodes()[n & NEARNODE_INDEX].cross1;
            bridges.push_back(b);
        }
    }
}

// The cars from the last one, as PS2's
// FUNCTION: GAME 0x4a0660
void C_sledovacka::Done()
{
    for (int i = elements.size(); i--;)
        delete elements[i].driver;
    elements.clear();
    bridges.clear();
}

// Whether the car is in the chases (PS2 name, Czech slang)
// FUNCTION: GAME 0x4a0700
bool C_sledovacka::HoniMiHoNekdoZKanclu(C_car *car)
{
    int i;
    for (i = elements.size(); i--;)
    {
        if (elements[i].car == car)
            break;
    }
    return i >= 0 ? true : false;
}

// A car sent after the target (the player or an entity, its car while it sits in one), or to pos without one, as PS2's:
// false for no car, a car already chased with or a target of another type. Its driver gets the car, the time the
// chase may lose the target for (time, in seconds) and factor; SLEDF_ROADS with flags' bits that carry over. The car
// goes red on the radar, to its highest level where the tables change. A target already within 12 m and in sight ends
// the chase at once (STATUS_DONE), unless its car moves.
// FUNCTION: GAME 0x4a0760
bool C_sledovacka::AddCarHunt(C_car *car, C_actor *target, uint flags, uint time, const S_vector &pos, float factor)
{
    if (!car)
        return false;
    for (int i = elements.size(); i--;)
    {
        if (elements[i].car == car)
            return false;
    }
    if (target && target->GetType() != ACTOR_PLAYER && target->GetType() != ACTOR_ENTITY)
        return false;
    car->SetAxis(VEHDETAIL_BODY_COLLS_EACH_STEP | VEHDETAIL_WHEEL_RAYS);
    car->SetEngineOn(true, true);
    S_ELEMENT e;
    memset(&e, 0, sizeof(e));
    e.car = car;
    e.target = target;
    e.driver = new C_driver;
    if (target)
    {
        e.chased = ((C_human *)target)->GetCar();
        e.driver->SetIgnoredTarget(target);
        e.driver->SetIgnoredChased(((C_human *)target)->GetCar());
    }
    else
        e.target_pos = pos;
    e.driver->SetCar(car);
    e.driver->SetEndSpeed(1000.0f);
    e.driver->SetNextNode(0);
    e.driver->SetPowerFactor(factor);
    e.driver->SetMode(DRIVER_MODE_CHASE);
    e.flags = SLEDF_ROADS;
    e.flags |= flags & (SLEDF_SLEDOVANI | SLEDF_ROBERTEK | SLEDF_BOKOVKA | SLEDF_ZPET_NI_KROK |
        SLEDF_UNKNOWN_1000 | SLEDF_NATVRDO);
    e.status = 0;
    e.vole_mode = target ? VOLE_TARGET : VOLE_PLACE;
    e.limit = time * 1000.0f;
    elements.push_back(e);
    car->SetHandbrakeLock(true);
    mafiaIndicators.RadarRemoveCar(car);
    mafiaIndicators.RadarAddCar(car, 0xffff0000);
    if (!road_net)
        road_net = act_mission->GetRoads();
    if (change_tables && car->GetLevelsCount() > 1)
        car->SetActualLevel(car->GetLevelsCount() - 1);
    // The target 1 m up, or the place
    S_vector dir;
    if (e.target)
        dir = (e.target->GetWorldPos() + S_vector(0.0f, 1.0f, 0.0f)) - e.car->GetVehiclePos();
    else
        dir = (e.target_pos + S_vector(0.0f, 1.0f, 0.0f)) - e.car->GetVehiclePos();
    if (dir.Magnitude() < 12.0f)
    {
        if (!gifCollision.TestLineHStatic(e.car->GetVehiclePos(), dir, NULL, NULL, 0))
        {
            // The element just added (PS2's the same): the target's car standing, or no car
            S_ELEMENT &last = elements.back();
            if (last.target)
            {
                C_car *target_car = ((C_human *)last.target)->GetCar();
                if (target_car)
                {
                    if (target_car->GetType() == ACTOR_CAR)
                    {
                        if (!target_car->IsPowerApplied())
                            last.status = STATUS_DONE;
                    }
                    else
                        last.status = STATUS_DONE;
                }
                else
                    last.status = STATUS_DONE;
            }
            else
                last.status = STATUS_DONE;
        }
    }
    return true;
}

// A car sent away from the target (the player or an entity) to pos along the roads (PS2 name; SLEDF_ESCAPE): false
// for no car or no target, a car already chased with or a target of another type. Further than dist from the target
// and faster than speed (in km/h) the car brakes where it drives away (Tick); its driver gets factor. The roads'
// nodes from the road node nearest to the car to the one nearest to pos (FindPath runs a second time, as PS2's), the
// car's node's other neighbour first, the last road node dropped where pos lies between it and the one before, then
// pos.
// FUNCTION: GAME 0x4a0af0
bool C_sledovacka::AddCarEscape(C_car *car, C_actor *target, const S_vector &pos, bool stop, float speed, float dist,
    float factor)
{
    if (!car || !target)
        return false;
    for (int i = elements.size(); i--;)
    {
        if (elements[i].car == car)
            return false;
    }
    if (target->GetType() != ACTOR_PLAYER && target->GetType() != ACTOR_ENTITY)
        return false;
    car->SetAxis(VEHDETAIL_BODY_COLLS_EACH_STEP | VEHDETAIL_WHEEL_RAYS);
    car->SetEngineOn(true, true);
    S_ELEMENT e;
    memset(&e, 0, sizeof(e));
    e.car = car;
    e.target = target;
    e.limit = dist * dist;
    e.limit2 = speed / 3.6f;
    e.chased = ((C_human *)target)->GetCar();
    e.driver = new C_driver;
    e.driver->SetCar(car);
    e.driver->SetPowerFactor(factor);
    e.driver->SetNextNode(0);
    e.driver->SetEndSpeed(stop ? 0.0f : 1000.0f);
    e.driver->SetMode(DRIVER_MODE_CHASE);
    e.flags = SLEDF_ESCAPE;
    e.status = 0;
    e.vole_mode = VOLE_ESCAPE;
    elements.push_back(e);
    car->SetHandbrakeLock(true);
    if (!road_net)
        road_net = act_mission->GetRoads();
    ushort from = road_net->GetNearNode(car->GetPos()) | NEARNODE_FLAG;
    ushort to = road_net->GetNearNode(pos) | NEARNODE_FLAG;
    if (from != NEARNODE_NONE && to != NEARNODE_NONE)
    {
        std::vector<ushort> path;
        if (from != to)
        {
            if (!road_net->FindPath(from, to, path))
                return false;
        }
        else
            path.push_back(from);
        road_net->FindPath(from, to, path);
        // The car's road node's other neighbour first
        ushort first = road_net->GetNodes()[from & NEARNODE_INDEX].conns[0] == path[1] ?
            road_net->GetNodes()[from & NEARNODE_INDEX].conns[1] : road_net->GetNodes()[from & NEARNODE_INDEX].conns[0];
        path.insert(path.begin(), first);
        // The last road node dropped where pos lies between it and the one before (a crossing or a road node)
        if (path[path.size() - 2] & NEARNODE_FLAG)
        {
            if ((pos - road_net->GetNodes()[path[path.size() - 1] & NEARNODE_INDEX].pos)
                .Dot(pos - road_net->GetNodes()[path[path.size() - 2] & NEARNODE_INDEX].pos) < 0.0f)
                path.pop_back();
        }
        else
        {
            if ((pos - road_net->nodes[path[path.size() - 1] & NEARNODE_INDEX].pos)
                .Dot(pos - road_net->crossings[path[path.size() - 2]].pos) < 0.0f)
                path.pop_back();
        }
        e.driver->path.clear();
        for (uint j = 0; j < path.size(); j++)
        {
            S_car_node node;
            memset(&node, 0, sizeof(node));
            node.road_node = path[j];
            e.driver->path.push_back(node);
        }
        if (PreparePath(elements.size() - 1))
        {
            if (!RecompilePath(elements.size() - 1))
            {
                e.driver->path.clear();
                e.driver->next_node = 0;
            }
        }
        else
        {
            e.driver->path.clear();
            e.driver->SetNextNode(0);
        }
        for (int k = e.driver->path.size(); k--;)
            e.driver->path[k].speed = 1000.0f;
        // pos last
        S_car_node node;
        memset(&node, 0, sizeof(node));
        node.pos[0] = pos;
        node.cur_lane = 0;
        node.num_lanes = 1;
        node.num_type2 = 1;
        node.speed = 1000.0f;
        node.reach_radius = 1.5f;
        node.priority = true;
        node.distance[0] = (node.pos[0] - e.driver->path.back().pos[0]).Magnitude();
        e.driver->path.push_back(node);
    }
    e.driver->next_node = 1;
    if (car->GetLevelsCount() > 1)
        car->SetActualLevel(car->GetLevelsCount() - 1);
    return true;
}

// A car sent to pos, as PS2's: false for no car or a car already chased with. Backwards (the script's VZAD), it
// drives straight there (SLEDF_MOVE_BACKWARDS: a path of two nodes, its place and pos); else along the roads
// (SLEDF_MOVE_ROADS with SLEDF_NATVRDO from flags). The nodes run between the ones nearest the car and pos, with the
// first and last dropped if the car or pos lies between them and the next. The car's place and pos cap the path.
// FUNCTION: GAME 0x4a1220
bool C_sledovacka::AddCarMoveTo(C_car *car, const S_vector &pos, bool backwards, bool stop, uint flags)
{
    if (!car)
        return false;
    for (int i = elements.size(); i--;)
    {
        if (elements[i].car == car)
            return false;
    }
    car->SetAxis(VEHDETAIL_BODY_COLLS_EACH_STEP | VEHDETAIL_WHEEL_RAYS);
    car->SetEngineOn(true, true);
    S_ELEMENT e;
    memset(&e, 0, sizeof(e));
    e.car = car;
    e.driver = new C_driver;
    e.driver->SetCar(car);
    e.driver->SetNextNode(0);
    e.driver->SetPowerFactor(1.0f);
    e.driver->SetMode(DRIVER_MODE_TRAFFIC);
    e.driver->SetEndSpeed(stop ? 0.0f : 1000.0f);
    e.status = 0;
    e.vole_mode = VOLE_MOVE_TO;
    if (backwards)
    {
        e.flags = SLEDF_MOVE_BACKWARDS;
        elements.push_back(e);
        S_car_node node;
        memset(&node, 0, sizeof(node));
        node.pos[0] = car->world_pos;
        node.cur_lane = 0;
        node.num_lanes = 1;
        node.num_type2 = 1;
        node.speed = 2.5f;
        node.reach_radius = 2.0f;
        node.priority = true;
        e.driver->path.clear();
        e.driver->path.push_back(node);
        node.pos[0] = pos;
        e.driver->path.push_back(node);
        e.driver->SetNextNode(1);
        e.driver->SetState(DRIVER_STATE_REVERSE_TO_NODE);
        return true;
    }
    // A separate mode lets VC6 share the setup for both inserts before the branch at 0x4a1366.
    uint mode = SLEDF_MOVE_ROADS | (flags & SLEDF_NATVRDO);
    e.flags = mode;
    elements.push_back(e);
    e.driver->path.clear();
    if (!road_net)
        road_net = act_mission->GetRoads();
    ushort from = road_net->GetNearNode(car->GetPos()) | NEARNODE_FLAG;
    ushort to = road_net->GetNearNode(pos) | NEARNODE_FLAG;
    if (from != NEARNODE_NONE && to != NEARNODE_NONE)
    {
        S_car_node node;
        memset(&node, 0, sizeof(node));
        node.pos[0] = car->world_pos;
        node.cur_lane = 0;
        node.num_lanes = 1;
        node.num_type2 = 1;
        node.speed = 5.0f;
        node.reach_radius = 1.5f;
        node.priority = true;
        std::vector<ushort> path;
        if (from != to)
        {
            if (!road_net->FindPath(from, to, path))
                return false;
            // The first road node dropped where the car lies between it and the next one, the last where pos does
            if (path[1] & NEARNODE_FLAG)
            {
                if ((node.pos[0] - road_net->GetNodes()[path[0] & NEARNODE_INDEX].pos)
                    .Dot(node.pos[0] - road_net->nodes[path[1] & NEARNODE_INDEX].pos) < 0.0f)
                    path.erase(path.begin());
            }
            else
            {
                if ((node.pos[0] - road_net->nodes[path[0] & NEARNODE_INDEX].pos)
                    .Dot(node.pos[0] - road_net->crossings[path[1]].pos) < 0.0f)
                    path.erase(path.begin());
            }
            if (path.size() > 1)
            {
                if (path[path.size() - 2] & NEARNODE_FLAG)
                {
                    if ((pos - road_net->nodes[path[path.size() - 1] & NEARNODE_INDEX].pos)
                        .Dot(pos - road_net->nodes[path[path.size() - 2] & NEARNODE_INDEX].pos) < 0.0f)
                        path.pop_back();
                }
                else
                {
                    if ((pos - road_net->nodes[path[path.size() - 1] & NEARNODE_INDEX].pos)
                        .Dot(pos - road_net->crossings[path[path.size() - 2]].pos) < 0.0f)
                        path.pop_back();
                }
            }
            else
            {
                if (path[0] & NEARNODE_FLAG)
                {
                    if ((pos - node.pos[0]).Dot(pos - road_net->nodes[path[path.size() - 1] & NEARNODE_INDEX].pos) <
                        0.0f)
                        path.pop_back();
                }
                else
                {
                    if ((pos - node.pos[0]).Dot(pos - road_net->crossings[path[path.size() - 1]].pos) < 0.0f)
                        path.pop_back();
                }
            }
            for (uint j = 0; j < path.size(); j++)
            {
                S_car_node n;
                memset(&n, 0, sizeof(n));
                n.road_node = path[j];
                e.driver->path.push_back(n);
            }
            if (PreparePath(elements.size() - 1))
            {
                if (!RecompilePath(elements.size() - 1))
                {
                    e.driver->path.clear();
                    e.driver->next_node = 0;
                }
            }
            else
            {
                e.driver->path.clear();
                e.driver->next_node = 0;
            }
        }
        // The car's place first, pos last
        e.driver->path.insert(e.driver->path.begin(), node);
        memset(&node, 0, sizeof(node));
        node.pos[0] = pos;
        node.cur_lane = 0;
        node.num_lanes = 1;
        node.num_type2 = 1;
        node.speed = 5.0f;
        node.reach_radius = 1.5f;
        node.priority = true;
        node.distance[0] = (node.pos[0] - e.driver->path.back().pos[0]).Magnitude();
        e.driver->path.push_back(node);
    }
    e.driver->next_node = 1;
    return true;
}

// The ret at 0x4a1c1e ends the 2,561-byte function. The next 15 bytes align RemoveCar.
// GLOBAL: GAME 0x4a1c21
// C_sledovacka_AddCarMoveTo_unknown_4a1c21

// The car let go: what the chase changed back (its horn, its collisions on, the brakes unless its driver died, its
// level where the tables change or in vole modes 3 and 4), then its element and its driver gone (PS2's the same)
// FUNCTION: GAME 0x4a1c30
void C_sledovacka::RemoveCar(C_car *car)
{
    for (int i = elements.size(); i--;)
    {
        if (elements[i].car == car)
        {
            elements[i].car->SetHandbrakeLock(false);
            elements[i].car->SetHorn(false);
            elements[i].car->SetInvisible(false);
            elements[i].car->SetDynamicCollsOff(false);
            if (elements[i].status != STATUS_DRIVER_DEAD)
            {
                elements[i].car->SetPower(0.0f, true);
                elements[i].car->SetBrake(1.0f);
            }
            if (change_tables || elements[i].vole_mode == VOLE_ESCAPE ||
                elements[i].vole_mode == VOLE_MOVE_TO)
            {
                if (elements[i].car->GetActualLevel() > 0)
                    elements[i].car->SetActualLevel(0);
            }
            elements[i].car->SetAxis(0);
            elements[i].car->SetMaxCutTime(1.0f);
            delete elements[i].driver;
            elements.erase(elements.begin() + i);
            return;
        }
    }
}

// What the paths' nodes' semaphore phases index (the name is ours): the semaphores' lights in each of their ten
// phases, C_shvestky.cpp's semaphore_colors
// GLOBAL: GAME 0x624ba4
static const int phase_colors[10] = {
    SEMAPHORE_RED, SEMAPHORE_RED, SEMAPHORE_RED, SEMAPHORE_RED, SEMAPHORE_RED,
    SEMAPHORE_GREEN, SEMAPHORE_GREEN, SEMAPHORE_GREEN, SEMAPHORE_GREEN,
    SEMAPHORE_ORANGE,
};

// The lanes' positions of a path found on the roads (PS2 name), after PreparePath, as PS2's: each node's position from
// road index, its speed and its kind of node (2.5 on a road node, 4.1 at a crossing) and its road's lanes (the positions
// of its lanes beside the line through its neighbours, half the first lane's width beside it where the road has no
// lanes); a crossing's positions moved to where the lanes from the nodes before and after it meet; the semaphores'
// phases of the nodes before a crossing with a semaphore (a bridge's own, or C_game's two by the road's direction);
// and each position's distance from the previous node's. Always true.
// FUNCTION: GAME 0x4a1da0
bool C_sledovacka::RecompilePath(int index)
{
    std::vector<S_car_node> &path = elements[index].driver->GetPath();
    int i;
    uint k, lane;
    for (i = 0; i < path.size(); i++)
    {
        if (path[i].road_node & NEARNODE_FLAG)
            path[i].speed = road_net->GetNodes()[path[i].road_node & NEARNODE_INDEX].speed;
        else
            path[i].speed = road_net->GetCrossings()[path[i].road_node].speed;
        if (path[i].road_node & NEARNODE_FLAG)
            path[i].reach_radius = 2.5f;
        else
            path[i].reach_radius = 4.1f;
        // At 0x4a1e70 the selected position is copied directly into the first lane.
        S_car_node &node = path[i];
        node.pos[0] = (node.road_node & NEARNODE_FLAG)
            ? road_net->GetNodes()[node.road_node & NEARNODE_INDEX].pos
            : road_net->GetCrossings()[node.road_node].pos;
        path[i].pos[1] = path[i].pos[0];
        path[i].pos[2] = path[i].pos[0];
        path[i].pos[3] = path[i].pos[0];
    }
    for (i = 0; i < path.size(); i++)
    {
        path[i].priority = path[i].lanes->priority;
        path[i].fixed = false;
        // The direction along the road at the node: from the previous node to the next
        int ends[2];
        if (i == 0)
        {
            ends[0] = i;
            ends[1] = i + 1;
            if (path[i].road_node & NEARNODE_FLAG)
                path[i].fixed = true;
        }
        else if (i == path.size() - 1)
        {
            ends[0] = i - 1;
            ends[1] = i;
            if (path[i].road_node & NEARNODE_FLAG)
                path[i].fixed = true;
        }
        else
        {
            ends[0] = i - 1;
            ends[1] = i + 1;
            if (path[i].road_node & NEARNODE_FLAG)
                path[i].fixed = true;
        }
        S_vector2 pts[2];
        for (k = 0; (int)k < 2; k++)
        {
            S_vector p = road_net->GetPos(path[ends[k]].road_node);
            pts[k] = S_vector2(p.x, p.z);
        }
        const S_vector2 &dir = pts[1] - pts[0];
        S_vector2 n(dir.y, -dir.x);
        float len = n.Magnitude();
        if (len > MRG_ZERO)
        {
            float r = 1.0f / len;
            n *= r;
        }
        // The lanes to drive on: those of types 2 and 3, else those of type 1
        S_road_lanes *lanes = path[i].lanes;
        float offset = 0.0f;
        int num = 0;
        int num2 = 0;
        volatile bool no_23 = true;
        bool no_lanes = true;
        for (lane = 0; (int)lane < 4; lane++)
        {
            if (lanes->lane[lane].type == LANE_TRAFFIC || lanes->lane[lane].type == LANE_SIDE)
            {
                no_23 = false;
                no_lanes = false;
                break;
            }
            if (lanes->lane[lane].type == LANE_INNER)
                no_lanes = false;
        }
        if (no_lanes)
        {
            S_vector2 off = n * lanes->lane[0].width * 0.5f;
            path[i].pos[0].x += off.x;
            path[i].pos[0].z += off.y;
            path[i].lane[0] = 0;
            num2 = num = 1;
        }
        else
        {
            for (lane = 0; (int)lane < 4; lane++)
            {
                // VC6 saves the lane type at 0x4a21ba before testing the traffic flag.
                const uchar &kind = (uchar)lanes->lane[lane].type;
                volatile uchar saved_kind = kind;
                if (kind == LANE_TRAFFIC || kind == LANE_SIDE || (no_23 && saved_kind == LANE_INNER))
                {
                    offset += lanes->lane[lane].width * 0.5f;
                    S_vector2 off = n * offset;
                    path[i].pos[num].x += off.x;
                    path[i].pos[num].z += off.y;
                    // The lane number is read back from its own slot at 0x4a2208.
                    path[i].lane[num++] = (const volatile uint &)lane;
                    offset += lanes->lane[lane].width * 0.5f;
                    if (lanes->lane[lane].type == LANE_TRAFFIC)
                        num2++;
                }
                else
                    offset += lanes->lane[lane].width;
            }
        }
        path[i].cur_lane = 0;
        path[i].num_lanes = num;
        path[i].num_type2 = num2;
    }
    // A crossing: each lane's position where the line along the previous two nodes meets the line along the next two
    S_vector p;
    // As in the traffic cars, two pairs of points and directions share an array with the intersection.
    {
        S_vector2 v[5];
        for (i = 2; i < path.size(); i++)
        {
            if (!path[i].fixed && i < path.size() - 2)
            {
                p = elements[index].driver->GetPath()[i - 1].pos[elements[index].driver->GetPath()[i - 1].cur_lane];
                v[0] = S_vector2(p.x, p.z);
                p -= elements[index].driver->GetPath()[i - 2].pos[elements[index].driver->GetPath()[i - 2].cur_lane];
                v[1] = S_vector2(p.x, p.z);
                for (k = 0; (int)k < elements[index].driver->GetPath()[i + 1].num_lanes; k++)
                {
                    p = elements[index].driver->GetPath()[i + 1].pos[k];
                    v[2] = S_vector2(p.x, p.z);
                    p = path[i + 1].pos[k] - path[i + 2].pos[k];
                    v[3] = S_vector2(p.x, p.z);
                    float angle = (float)fabs(AngleTo2(v[3], v[1]));
                    if (angle < 2.65f && angle > 0.35f)
                    {
                        v[4].Intersection(v[0], v[1], v[2], v[3]);
                        // A sharp turn: nearer to the lanes' nodes
                        if (angle < 1.35f)
                        {
                            v[3] = v[2] - v[4];
                            v[3] *= 0.55f;
                            v[1] = v[0] - v[4];
                            v[1] *= 0.1f;
                            v[4] += v[1];
                            v[4] += v[3];
                        }
                        p.x = v[4].x;
                        p.z = v[4].y;
                        p.y = path[i].pos[k].y;
                        path[i].pos[k] = p;
                    }
                }
                path[i].fixed = true;
            }
        }
    }
    // The semaphores: the node before v[0] crossing that has one waits at its phase
    for (i = path.size(); i--;)
    {
        if (!(path[i].road_node & NEARNODE_FLAG) && i > 0 && road_net->GetCrossings()[path[i].road_node].semaphore)
        {
            int j;
            for (j = bridges.size(); j--;)
            {
                if (bridges[j].node == path[i].road_node)
                    break;
            }
            if (j < 0)
            {
                S_vector2 dist(path[i - 1].pos[0].x - path[i].pos[0].x, path[i - 1].pos[0].z - path[i].pos[0].z);
                dist.x = (float)fabs(dist.x);
                dist.y = (float)fabs(dist.y);
                if (dist.x > dist.y)
                    path[i - 1].semaphore_phase = &act_mission->GetGame()->semaphore_phase_x;
                else
                    path[i - 1].semaphore_phase = &act_mission->GetGame()->semaphore_phase_z;
            }
            else
                path[i - 1].semaphore_phase = &((C_bridge *)bridges[j].actor)->phase;
        }
    }
    // Each lane's distance from the previous node's position on it
    for (i = 0; i < path.size() - 1; i++)
    {
        for (k = path[i + 1].num_lanes; k--;)
            path[i + 1].distance[k] = (path[i].pos[k] - path[i + 1].pos[k]).Magnitude();
    }
    return true;
}

// Each node's road from the first one on (PS2 name), the road's lanes towards the next node: the first node's
// crossing found past the road nodes at the path's start, then each node's lanes those of its crossing's road towards
// the next one (a road node keeps the previous node's). False for a path of fewer than two nodes or where a crossing
// doesn't lead to the next one.
// FUNCTION: GAME 0x4a28c0
bool C_sledovacka::PreparePath(int index)
{
    if (elements[index].driver->GetPath().size() < 2)
        return false;
    ushort prev = elements[index].driver->GetPath()[1].road_node;
    ushort n = elements[index].driver->GetPath()[0].road_node;
    while (n & NEARNODE_FLAG)
    {
        ushort next;
        if (road_net->GetNodes()[n & NEARNODE_INDEX].conns[0] == prev)
            next = road_net->GetNodes()[n & NEARNODE_INDEX].conns[1];
        else
            next = road_net->GetNodes()[n & NEARNODE_INDEX].conns[0];
        prev = n;
        n = next;
    }
    int i;
    for (i = 0; i < 4; i++)
    {
        if (road_net->GetCrossings()[n].conns[i] == prev)
            break;
    }
    if (i == 4)
        return false;
    S_road_lanes *lanes = &road_net->GetCrossings()[n].lanes[i];
    for (uint j = 0; j < elements[index].driver->GetPath().size(); j++)
    {
        if (elements[index].driver->GetPath()[j].road_node & NEARNODE_FLAG)
            elements[index].driver->GetPath()[j].lanes = lanes;
        else
        {
            elements[index].driver->GetPath()[j].lanes = lanes;
            int k;
            for (k = 0; k < 4; k++)
            {
                if (road_net->GetCrossings()[elements[index].driver->GetPath()[j].road_node].conns[k] ==
                    elements[index].driver->GetPath()[j + 1].road_node)
                    break;
            }
            if (k == 4)
                return false;
            lanes = &road_net->GetCrossings()[elements[index].driver->GetPath()[j].road_node].lanes[k];
        }
    }
    return true;
}

// Where a line meets the plane: VE_BreakageGlass.cpp's (Insanity3D's Intersection with its IntersectionPosition
// written in), which TickDriver inlines for the line of the car's velocity in the space of the car ahead
inline bool S_plane::Intersection(const S_vector &pos, const S_vector &dir, S_vector &ret) const
{
    float f = normal.Dot(dir);
    if (fabs(f) < MRG_ZERO)
        return false;
    f = -(normal.Dot(pos) + d) / f;
    ret = pos + dir * f;
    return true;
}

// The car's driver, around a car in its way (blocking_car, which follows the driver's while the driver has
// DRIVER_STATE_BLOCKED; without one the driver only ticks): two of the four points that car gives around itself
// (GetNavigationPoints), by where the line of the car's velocity passes it in its own space (its sides' planes when
// the car comes across it, its ends' when along it), and two more 200 m and 400 m on, inserted into the path at the
// next node for the driver's tick, then taken out again; the car in the way is forgotten once the driver is past the
// second point. Then the node to drive to, from the one before the next node: on while the next one is nearer, one
// more once the car is between the two, and back while the line to it from 1 m above the car is blocked (TestLineV),
// the car in the way forgotten where that node is behind the car. Above 30 m/s the car brakes a little. PS2's stops
// the node search after 200 rounds and makes a node 0 node 1 in mise16-mesto.
// Open: the frame's slots (the locals of the inlined normalization share the slot of the car in the way).
// FUNCTION: GAME 0x4a2a80
void C_sledovacka::TickDriver(int index, uint time)
{
    // The first test through a reference: VC6 then reads the driver's flags again for the second, as the original;
    // the element is indexed at each use after it (a reference there changes the inline decisions)
    S_ELEMENT &e = elements[index];
    if (!(e.driver->GetState() & DRIVER_STATE_BLOCKED) && !e.blocking_car)
    {
        e.driver->Tick(time);
        return;
    }
    if (elements[index].driver->GetState() & DRIVER_STATE_BLOCKED &&
        elements[index].driver->GetBlockingCar() != elements[index].blocking_car)
        elements[index].blocking_car = elements[index].driver->GetBlockingCar();
    // The car ahead's points, and the car's position and velocity in its space
    C_car *car = elements[index].blocking_car;
    S_vector p1, p2, p3, p4;
    car->GetNavigationPoints(elements[index].car->GetVehicleSize(false).x + 0.5f, p1, p2, p3, p4);
    float angle = elements[index].car->GetVelocityRef().AngleTo(car->GetDir());
    S_matrix m = car->GetInvModelMatrix(false);
    S_vector from = elements[index].car->GetAIPos(true) * m;
    m(3) = S_vector(0.0f, 0.0f, 0.0f);
    S_vector dir = elements[index].car->GetVelocityRef() * m;
    S_plane pl;
    pl.d = 0.0f;
    S_vector pt;
    if (angle > 1.05f && angle < 2.1f)
    {
        // Across it: the side the line crosses
        if (elements[index].car->GetVelocityRef().Dot(car->GetModelRight()) > 0.0f)
        {
            pl.normal = S_vector(-1.0f, 0.0f, 0.0f);
            if (!pl.Intersection(from, dir, pt))
                pt = S_vector(0.0f, 0.0f, 1.0f);
            if (pt.z < 0.0f)
            {
                p1 = p3;
                p2 = p4;
            }
        }
        else
        {
            pl.normal = S_vector(1.0f, 0.0f, 0.0f);
            if (!pl.Intersection(from, dir, pt))
                pt = S_vector(0.0f, 0.0f, 1.0f);
            if (pt.z > 0.0f)
            {
                p3 = p1;
                p1 = p2;
                p2 = p3;
            }
            else
            {
                p1 = p4;
                p2 = p3;
            }
        }
    }
    else
    {
        // Along it: the end the line comes to
        if (car->GetDir().Dot(elements[index].car->GetVelocityRef()) > 0.0f)
        {
            pl.normal = S_vector(0.0f, 0.0f, -1.0f);
            if (!pl.Intersection(from, dir, pt))
                pt = S_vector(1.0f, 0.0f, 0.0f);
            if (pt.x < 0.0f)
            {
                p2 = p1;
                p1 = p3;
            }
            else
                p1 = p4;
        }
        else
        {
            pl.normal = S_vector(0.0f, 0.0f, 1.0f);
            if (!pl.Intersection(from, dir, pt))
                pt = S_vector(1.0f, 0.0f, 0.0f);
            if (pt.x > 0.0f)
            {
                p1 = p2;
                p2 = p4;
            }
            else
                p2 = p3;
        }
    }
    // In the world, and two more on along them
    p1 *= car->GetFrame()->GetMatrix();
    p2 *= car->GetFrame()->GetMatrix();
    p3 = p2 - p1;
    p3.Normalize();
    p3 *= 200.0f;
    p4 = p3 * 2.0f;
    p3 += p2;
    p4 += p2;
    // Inserted at the next node, last first
    int n = elements[index].driver->GetNextNode();
    S_car_node node;
    memset(&node, 0, sizeof(node));
    node.pos[0] = p4;
    node.cur_lane = 0;
    node.num_lanes = 1;
    node.num_type2 = 1;
    node.speed = 1000.0f;
    node.reach_radius = 0.5f;
    node.priority = true;
    elements[index].driver->GetPath().insert(elements[index].driver->GetPath().begin() + n, node);
    node.pos[0] = p3;
    elements[index].driver->GetPath().insert(elements[index].driver->GetPath().begin() + n, node);
    node.pos[0] = p2;
    elements[index].driver->GetPath().insert(elements[index].driver->GetPath().begin() + n, node);
    node.pos[0] = p1;
    elements[index].driver->GetPath().insert(elements[index].driver->GetPath().begin() + n, node);
    if (n > 0)
        elements[index].driver->GetPath()[n].distance[0] =
            (elements[index].driver->GetPath()[n].pos[0] - elements[index].driver->GetPath()[n - 1].pos[0]).Magnitude();
    else
        elements[index].driver->GetPath()[n].distance[0] = 0.0f;
    elements[index].driver->GetPath()[n + 1].distance[0] =
        (elements[index].driver->GetPath()[n + 1].pos[0] - elements[index].driver->GetPath()[n].pos[0]).Magnitude();
    elements[index].driver->GetPath()[n + 2].distance[0] =
        (elements[index].driver->path[n + 2].pos[0] - elements[index].driver->path[n + 1].pos[0]).Magnitude();
    elements[index].driver->path[n + 3].distance[0] =
        (elements[index].driver->path[n + 3].pos[0] - elements[index].driver->path[n + 2].pos[0]).Magnitude();
    // The first point passed (or near) already: on to the next
    if ((elements[index].car->GetAIPos(true) - p1).Magnitude() < 0.6f ||
        (elements[index].car->GetAIPos(true) - p1).Dot(elements[index].car->GetVelocityRef()) > 0.0f)
        elements[index].driver->next_node++;
    else
        elements[index].driver->follow_path = false;
    elements[index].driver->Tick(time);
    elements[index].driver->follow_path = true;
    if (elements[index].driver->next_node > n + 1)
        elements[index].blocking_car = NULL;
    elements[index].driver->path.erase(elements[index].driver->path.begin() + n);
    elements[index].driver->path.erase(elements[index].driver->path.begin() + n);
    elements[index].driver->path.erase(elements[index].driver->path.begin() + n);
    elements[index].driver->path.erase(elements[index].driver->path.begin() + n);
    // The node to drive to, from the one before the next node: on while the next one is nearer, then one more once
    // the car is between the two
    int k = n - 1;
    if (!n)
        k = 0;
    S_vector a, b;
    while (true)
    {
        a = elements[index].driver->path[k].pos[elements[index].driver->path[k].cur_lane];
        b = elements[index].driver->path[k + 1].pos[elements[index].driver->path[k + 1].cur_lane];
        if ((a - elements[index].car->GetAIPos(true)).Magnitude2() > (b - elements[index].car->GetAIPos(true)).Magnitude2() &&
            k < elements[index].driver->path.size() - 1)
            k++;
        else
            break;
    }
    if ((elements[index].car->GetAIPos(true) - a).Dot(elements[index].car->GetAIPos(true) - b) < 0.0f)
    {
        k++;
        if (k >= elements[index].driver->path.size())
            k = elements[index].driver->path.size() - 1;
    }
    // Back while the line from 1 m above the car to it is blocked
    while (k > n)
    {
        int kk = k;
        S_vector d = elements[index].driver->path[kk].pos[elements[index].driver->path[kk].cur_lane] -
            (elements[index].car->GetAIPos(true) + S_vector(0.0f, 1.0f, 0.0f));
        if (!gifCollision.TestLineV(elements[index].car->GetAIPos(true) + S_vector(0.0f, 1.0f, 0.0f), d, NULL, NULL,
            COLF_ALL, 0))
            break;
        k--;
    }
    if ((elements[index].driver->path[k].pos[elements[index].driver->path[k].cur_lane] -
        elements[index].car->GetAIPos(true)).Dot(elements[index].car->GetVelocityRef()) < 0.0f)
        elements[index].blocking_car = NULL;
    elements[index].driver->next_node = k;
    if (elements[index].car->GetSpeed() > 30.0f)
        elements[index].car->SetBrake(0.3f);
}

// The chases' cars by the time passed, at most 83 ms, from the last one, as PS2's: by their modes (the flags 1, 2
// and 4 chase the target along the roads, straight after it and beside it; 0x100010, 0x40 and 0x20 drive the
// driver's own path), then what ends a chase (the status) and the brakes; a second pass stops the cars whose chase
// ended. The function is too large for VC6's inline budget: from the middle of the chases beside the target on,
// its calls to inline functions are out of line, as the original's.
// FUNCTION: GAME 0x4a3e70
void C_sledovacka::Tick(uint time)
{
    // The first side search at 0x4a76fc calls the vector subtraction out of line.
    VC6_INLINE_BUDGET(53, elements.size());
    if (time > 83)
        time = 83;
    int i;
    for (i = elements.size(); i--;)
    {
        S_ELEMENT &e = elements[i];
        if (e.car->act_state == ACTSTATE_INACTIVE)
            continue;
        if (e.car->act_state == ACTSTATE_NONE)
            e.status = STATUS_FAILED;
        if (e.status)
            continue;
        // The target: its car while it sits in one
        if (e.target)
        {
            if (((C_human *)e.target)->car)
                e.chased = ((C_human *)e.target)->car;
            else
                e.chased = e.target;
        }
        // Along the roads: a path of the roads' nodes to the target, found again once the car has passed its last
        // node but one; every 200 ms a line to the target, which, free within 120 m, switches to mode 2
        bool near_target = false;
        if (e.flags & SLEDF_ROADS)
        {
            if (e.driver->next_node >= e.driver->path.size() - 1 || !e.driver->path.size())
            {
                ushort from = road_net->GetNearNode(e.car->GetPos()) | NEARNODE_FLAG;
                ushort to;
                if (e.chased)
                    to = road_net->GetNearNode(e.chased->GetPos()) | NEARNODE_FLAG;
                else
                    to = road_net->GetNearNode(e.target_pos) | NEARNODE_FLAG;
                if (from != to && from != NEARNODE_NONE && to != NEARNODE_NONE)
                {
                    std::vector<ushort> path;
                    road_net->FindPath(from, to, path);
                    e.driver->path.clear();
                    for (uint j = 0; j < path.size(); j++)
                    {
                        S_car_node node;
                        memset(&node, 0, sizeof(node));
                        std::vector<S_car_node> *nodes = &e.driver->path;
                        node.road_node = path[j];
                        std::vector<S_car_node>::iterator pos = nodes->end();
#pragma inline_depth(0)
                        nodes->insert(pos, node);
#pragma inline_depth()
                    }
                    if (PreparePath(i))
                    {
                        if (!RecompilePath(i))
                        {
                            e.driver->path.clear();
                            e.driver->next_node = 0;
                        }
                    }
                    else
                    {
                        e.driver->path.clear();
                        e.driver->next_node = 0;
                    }
                    for (int k = e.driver->path.size(); k--;)
                        e.driver->path[k].speed = 1000.0f;
                    S_car_node node;
                    memset(&node, 0, sizeof(node));
                    node.pos[0] = e.car->world_pos;
                    node.cur_lane = 0;
                    node.num_lanes = 1;
                    node.num_type2 = 1;
                    node.speed = 1000.0f;
                    node.reach_radius = 1.5f;
                    node.priority = true;
                    e.driver->path.insert(e.driver->path.begin(), node);
                    if (!e.chased)
                    {
                        node.cur_lane = 0;
                        node.num_lanes = 1;
                        node.num_type2 = 1;
                        node.speed = 10.0f;
                        node.reach_radius = 1.5f;
                        node.priority = true;
                        node.pos[0] = e.target_pos;
                        e.driver->path.push_back(node);
                    }
                }
                e.driver->next_node = 1;
                if (e.timer)
                    e.limit2 = -1.0f;
                else
                    e.limit2 = 10000.0f;
                e.timer = 1;
            }
            // The target 1 m up, or the place
            TickDriver(i, time);
            e.timer2 += time;
            if (e.timer2 > 200)
            {
                e.timer2 = 0;
                S_vector dir;
                if (e.chased)
                {
                    if (e.chased->GetType() == ACTOR_CAR)
                        dir = ((C_car *)e.chased)->world_pos - e.car->world_pos;
                    else
                        dir = (e.chased->GetWorldPos() + S_vector(0.0f, 1.0f, 0.0f)) - e.car->world_pos;
                }
                else
                    dir = (e.target_pos + S_vector(0.0f, 1.0f, 0.0f)) - e.car->world_pos;
                if (dir.Magnitude() < 120.0f)
                {
                    if (!gifCollision.TestLineHStatic(e.car->world_pos, dir, NULL, NULL, 0))
                    {
                        if (!(e.driver->flags & DRIVER_FLAGS_INSERTED_NODE))
                        {
                            e.flags = e.flags & ~SLEDF_ROADS | SLEDF_STRAIGHT;
                            S_car_node node;
                            memset(&node, 0, sizeof(node));
                            node.pos[0] = e.car->world_pos;
                            node.cur_lane = 0;
                            node.num_lanes = 1;
                            node.num_type2 = 1;
                            node.speed = 1000.0f;
                            node.reach_radius = 3.0f;
                            node.priority = true;
                            e.driver->path.clear();
                            e.driver->path.push_back(node);
                            if (e.chased)
                            {
                                if (e.chased->GetType() == ACTOR_CAR)
                                    node.pos[0] = ((C_car *)e.chased)->world_pos;
                                else
                                    node.pos[0] = e.chased->GetWorldPos() + S_vector(0.0f, 0.2f, 0.0f);
                            }
                            else
                                node.pos[0] = e.target_pos;
                            node.distance[0] = (node.pos[0] - e.car->world_pos).Magnitude();
                            e.driver->path.push_back(node);
                            e.driver->next_node = 1;
                            e.driver->Tick(time);
                            e.timer2 = 0;
                            e.timer = 0;
                        }
                    }
                    else if (!e.driver->path.size())
                        e.status = STATUS_FAILED;
                }
            }
            // Further than 100 m away the car is invisible, without its dynamic collisions
            if (e.chased)
            {
                if (!e.car->GetRendered() && (e.chased->GetWorldPos() - e.car->world_pos).Magnitude2() > 10000.0f)
                {
                    e.car->invisible = true;
                    e.car->SetDynamicCollsOff(true);
                }
                else
                {
                    e.car->invisible = false;
                    e.car->SetDynamicCollsOff(false);
                }
            }
            else
            {
                if (!e.car->GetRendered() && (e.target_pos - e.car->world_pos).Magnitude2() > 10000.0f)
                {
                    e.car->invisible = true;
                    e.car->SetDynamicCollsOff(true);
                }
                else
                {
                    e.car->invisible = false;
                    e.car->SetDynamicCollsOff(false);
                }
            }
            if (e.chased)
            {
                if ((float)e.driver->next_node > e.limit2)
                    e.timer += time;
                if ((float)e.timer > e.limit)
                    e.status = STATUS_FAILED;
            }
            // What ends the chase: a car without energy (4), a wrecked car, a broken wheel or a car on its roof for
            // 10 s (1 within 50 m of the target, else 2), a driver stuck for 20 s (1)
            int show = e.car->SetShowEnergy(1);
            if (e.car->ShowCarEnergy() == 0.0f)
                e.status = STATUS_NO_ENERGY;
            e.car->SetShowEnergy(show);
            if (e.chased)
            {
                if ((e.chased->GetWorldPos() - e.car->world_pos).Magnitude2() < 2500.0f)
                    near_target = true;
            }
            else
            {
                if ((e.target_pos - e.car->world_pos).Magnitude2() < 2500.0f)
                    near_target = true;
            }
            show = e.car->SetShowEnergy(1);
            if (e.car->ShowCarEnergy() < 0.15f)
                e.status = near_target ? STATUS_DONE : STATUS_FAILED;
            e.car->SetShowEnergy(show);
            for (int n = e.car->GetNumWheels(); n--;)
            {
                if (e.car->GetWheel(n)->flags & WHEELF_DROPPED_OUT)
                {
                    if (near_target)
                        e.status = STATUS_DONE;
                    else
                        e.status = STATUS_FAILED;
                    break;
                }
            }
            if (e.car->GetModelUp().AngleTo(S_vector(0.0f, 1.0f, 0.0f)) > 0.52f)
            {
                if (e.car->GetSpeed() < 3.0f)
                {
                    e.timer2 += time;
                    if (e.timer2 > 10000)
                        e.status = near_target ? STATUS_DONE : STATUS_FAILED;
                }
                else
                    e.timer2 = 0;
            }
            if (e.driver->moving_time > 20000 && (e.car->hit_front_static || e.car->hit_rear_static) &&
                e.car->GetRendered())
                e.status = STATUS_DONE;
        }
        // Straight after the target: its places appended to the path (passed nodes dropped but four), every 500 ms a
        // line to it; near enough (8 m, more by the angle between the two cars' velocities) it switches to mode 4
        else if (e.flags & SLEDF_STRAIGHT)
        {
            if (!(e.driver->flags & DRIVER_FLAGS_INSERTED_NODE))
            {
                while (e.driver->next_node > 4)
                {
                    e.driver->path.erase(e.driver->path.begin());
                    e.driver->next_node--;
                    e.limit2 -= 1.0f;
                }
                float max_dist = 5.0f;
                S_car_node node;
                if (e.chased)
                {
                    if (e.chased->GetType() == ACTOR_CAR && ((C_car *)e.chased)->GetSpeed() > 10.0f)
                        max_dist = ((C_car *)e.chased)->GetSpeed() * 0.3f + 5.0f;
                    node = e.driver->path[e.driver->path.size() - 1];
                    float dist;
                    if (e.chased->GetType() == ACTOR_CAR)
                        dist = (node.pos[0] - ((C_car *)e.chased)->world_pos).Magnitude();
                    else
                        dist = (node.pos[0] - e.chased->GetWorldPos()).MagnitudeXYZ();
                    if (dist > max_dist)
                    {
                        if (e.chased->GetType() == ACTOR_CAR)
                            node.pos[0] = ((C_car *)e.chased)->world_pos;
                        else
                            node.pos[0] = e.chased->GetWorldPos();
                        node.distance[0] = dist;
                        e.driver->path.push_back(node);
                    }
                }
                else
                {
                    node = e.driver->path[e.driver->path.size() - 1];
                    float dist = (node.pos[0] - e.target_pos).Magnitude();
                    if (dist > max_dist)
                    {
                        node.pos[0] = e.target_pos;
                        node.distance[0] = dist;
                        e.driver->path.push_back(node);
                    }
                }
                TickDriver(i, time);
                if (e.chased)
                {
                    e.timer2 += time;
                    if (e.timer2 > 500)
                    {
                        e.timer2 = 0;
                        S_vector dir;
                        if (e.chased->GetType() == ACTOR_CAR)
                            dir = ((C_car *)e.chased)->world_pos - e.car->world_pos;
                        else
                            dir = (e.chased->GetWorldPos() + S_vector(0.0f, 1.0f, 0.0f)) - e.car->world_pos;
                        // At 0x4a4fd0 the distance test adds X and Y before Z.
                        if (dir.MagnitudeXYZ() < 100.0f &&
                            !gifCollision.TestLineHStatic(e.car->world_pos, dir, NULL, NULL, 0))
                        {
                            e.timer = 0;
                            e.limit2 = 100000.0f;
                        }
                        else
                            e.limit2 = -1.0f;
                    }
                }
                else
                {
                    e.timer = 0;
                    e.limit2 = 100000.0f;
                }
                if (e.chased != e.target)
                {
                    e.driver->ignored_target = e.target;
                    e.driver->ignored_chased = e.chased;
                    e.driver->chased = NULL;
                    if (e.chased->GetType() == ACTOR_CAR && ((C_car *)e.chased)->GetSpeed() < 2.0f)
                    {
                        e.driver->ignored_target = NULL;
                        e.driver->ignored_chased = NULL;
                        e.driver->chased = e.chased;
                    }
                }
                else
                {
                    e.driver->ignored_target = NULL;
                    e.driver->ignored_chased = NULL;
                    e.driver->chased = e.chased;
                }
                float dist;
                if (e.chased && e.chased->GetType() == ACTOR_CAR && e.car->GetSpeed() > 8.0f)
                {
                    float angle = e.car->GetVelocityRef().AngleTo(((C_car *)e.chased)->GetVelocityRef());
                    if ((e.chased->GetPos() - e.car->GetPos()).Dot(e.car->GetVelocityRef()) < 0.0f)
                        angle = 0.0f;
                    dist = angle * 40.0f / PI + 8.0f;
                }
                else
                    dist = 8.0f;
                dist *= dist;
                if ((node.pos[0] - e.car->world_pos).Magnitude2() < dist)
                {
                    e.timer = 0;
                    e.timer2 = 0;
                    e.flags = e.flags & ~SLEDF_STRAIGHT | SLEDF_BESIDE;
                    if (e.chased == e.target)
                        e.status = STATUS_DONE;
                }
            }
            else
                e.driver->Tick(time);
            // Further than 100 m away the car is invisible, without its dynamic collisions
            if (e.chased)
            {
                if (!e.car->GetRendered() && (e.chased->GetWorldPos() - e.car->world_pos).Magnitude2() > 10000.0f)
                {
                    e.car->invisible = true;
                    e.car->SetDynamicCollsOff(true);
                }
                else
                {
                    e.car->invisible = false;
                    e.car->SetDynamicCollsOff(false);
                }
            }
            else
            {
                if (!e.car->GetRendered() && (e.target_pos - e.car->world_pos).Magnitude2() > 10000.0f)
                {
                    e.car->invisible = true;
                    e.car->SetDynamicCollsOff(true);
                }
                else
                {
                    e.car->invisible = false;
                    e.car->SetDynamicCollsOff(false);
                }
            }
            if (e.chased)
            {
                if ((float)e.driver->next_node > e.limit2)
                    e.timer += time;
                if ((float)e.timer > e.limit)
                    e.status = STATUS_FAILED;
            }
            int show = e.car->SetShowEnergy(1);
            if (e.car->ShowCarEnergy() == 0.0f)
                e.status = STATUS_NO_ENERGY;
            e.car->SetShowEnergy(show);
            if (e.chased)
            {
                if ((e.chased->GetWorldPos() - e.car->world_pos).Magnitude2() < 2500.0f)
                    near_target = true;
            }
            else
            {
                if ((e.target_pos - e.car->world_pos).Magnitude2() < 2500.0f)
                    near_target = true;
            }
            show = e.car->SetShowEnergy(1);
            if (e.car->ShowCarEnergy() < 0.15f)
                e.status = near_target ? STATUS_DONE : STATUS_FAILED;
            e.car->SetShowEnergy(show);
            for (int n = e.car->GetNumWheels(); n--;)
            {
                if (e.car->GetWheel(n)->flags & WHEELF_DROPPED_OUT)
                {
                    e.status = near_target ? STATUS_DONE : STATUS_FAILED;
                    break;
                }
            }
            if (e.car->GetModelUp().AngleTo(S_vector(0.0f, 1.0f, 0.0f)) > 0.52f)
            {
                if (e.car->GetSpeed() < 3.0f)
                {
                    e.timer2 += time;
                    if (e.timer2 > 10000)
                        e.status = near_target ? STATUS_DONE : STATUS_FAILED;
                }
                else
                    e.timer2 = 0;
            }
            if (e.driver->moving_time > 20000 && (e.car->hit_front_static || e.car->hit_rear_static) &&
                e.car->GetRendered())
                e.status = STATUS_DONE;
        }
        // Beside the target: a path of two nodes, the car's place and the target's half a second ahead
        else if (e.flags & SLEDF_BESIDE)
        {
            if (!(e.driver->flags & DRIVER_FLAGS_INSERTED_NODE))
            {
                S_car_node node;
                memset(&node, 0, sizeof(node));
                node.pos[0] = e.car->world_pos;
                node.cur_lane = 0;
                node.num_lanes = 1;
                node.num_type2 = 1;
                node.speed = 1000.0f;
                node.reach_radius = 2.0f;
                node.priority = true;
                e.driver->path.clear();
                e.driver->path.push_back(node);
                float max_dist;
                if (e.chased && e.chased->GetType() == ACTOR_CAR && e.car->GetSpeed() > 8.0f)
                {
                    float angle = e.car->GetVelocityRef().AngleTo(((C_car *)e.chased)->GetVelocityRef());
                    if ((e.chased->GetPos() - e.car->GetPos()).Dot(e.car->GetVelocityRef()) < 0.0f)
                        angle = 0.0f;
                    max_dist = angle * 40.0f / PI + 10.0f;
                }
                else
                    max_dist = 10.0f;
                float max_dist_sq = max_dist * max_dist;
                if (e.chased)
                {
                    if (e.chased->GetType() == ACTOR_CAR)
                        node.pos[0] = ((C_car *)e.chased)->world_pos;
                    else
                        node.pos[0] = e.chased->GetWorldPos();
                }
                else
                    node.pos[0] = e.target_pos;
                float dist_sq = (node.pos[0] - e.car->world_pos).Magnitude2();
                if (dist_sq > max_dist_sq)
                {
                    e.timer = 0;
                    e.timer2 = 0;
                    e.limit2 = 100000.0f;
                    e.flags = e.flags & ~SLEDF_BESIDE | SLEDF_STRAIGHT;
                }
                else
                {
                    S_vector v;
                    if (e.chased && e.chased->GetType() == ACTOR_CAR)
                        v = ((C_car *)e.chased)->GetVelocityRef() * 0.5f;
                    else
                        v.Zero();
                    node.pos[0] += v;
                }
                node.distance[0] = (node.pos[0] - e.driver->path[0].pos[0]).Magnitude();
                e.driver->path.push_back(node);
                e.driver->next_node = 1;
                if (!(e.flags & (SLEDF_IN_FRONT | SLEDF_TO_SIDE)))
                    e.driver->Tick(time);
                if (e.flags & SLEDF_SLEDOVANI)
                {
                    if ((node.pos[0] - e.car->world_pos).Magnitude2() < 64.0f)
                        e.car->SetBrake(1.0f);
                    e.driver->ignored_target = NULL;
                    e.driver->ignored_chased = NULL;
                    e.driver->chased = e.chased;
                }
                else if ((e.flags & (SLEDF_ROBERTEK | SLEDF_ROBERTEK_ONCE)) &&
                    !(e.flags & (SLEDF_UNKNOWN_4000000 | SLEDF_UNKNOWN_8000000)))
                {
                    C_actor *stopped = e.car->collision_actor;
                    e.car->collision_actor = NULL;
                    if (stopped == e.chased && dist_sq < 64.0f)
                    {
                        e.car->collision_actor = e.chased;
                        e.car->SetBrake(1.0f);
                        e.flags &= ~SLEDF_ROBERTEK_ONCE;
                    }
                    if (e.flags & SLEDF_ROBERTEK)
                    {
                        bool found2 = false;
                        bool found1 = false;
                        bool found3 = false;
                        for (int j = elements.size(); j--;)
                        {
                            if (j != i && elements[j].chased == e.chased)
                            {
                                if ((elements[j].flags & (SLEDF_BOKOVKA | SLEDF_UNKNOWN_1000 |
                                    SLEDF_UNKNOWN_4000000 | SLEDF_UNKNOWN_8000000)) &&
                                    (elements[j].flags & (SLEDF_AT_SIDE | SLEDF_TO_SIDE)))
                                {
                                    if (elements[j].flags & SLEDF_LEFT_SIDE)
                                        found2 = true;
                                    else
                                        found1 = true;
                                }
                                if (elements[j].flags & (SLEDF_ROBERTEK | SLEDF_ROBERTEK_ONCE))
                                    found3 = true;
                            }
                        }
                        if (found3 && (!found2 || !found1) && !(e.flags & SLEDF_NATVRDO))
                        {
                            e.flags |= (rand() % 100 > 50 ? SLEDF_UNKNOWN_4000000 : SLEDF_UNKNOWN_8000000) |
                                (SLEDF_LEFT_SIDE | SLEDF_TO_SIDE);
                            if (!found1)
                                e.flags &= ~SLEDF_LEFT_SIDE;
                        }
                    }
                    e.driver->ignored_target = e.target;
                    e.driver->ignored_chased = e.chased;
                    e.driver->chased = NULL;
                }
                else
                {
                    // The chases after a car (0xc001400) and the cars that follow one (0x800), only after a car.
                    // Their points are the target's navigation points (beside it, a side by 0x1000000), the
                    // driver's path its second node.
                    if (e.flags & (SLEDF_BOKOVKA | SLEDF_UNKNOWN_1000 | SLEDF_UNKNOWN_4000000 |
                        SLEDF_UNKNOWN_8000000))
                    {
                        if (e.chased->GetType() == ACTOR_CAR)
                        {
                            if (e.flags & SLEDF_AT_SIDE)
                            {
                                // Beside the target, until it is behind, too near or turned away (the second change
                                // of the flags by a flag, as PS2's; VC6 threads it away)
                                bool done = false;
                                e.driver->ignored_target = e.target;
                                e.driver->ignored_chased = e.chased;
                                e.driver->chased = NULL;
                                S_vector d = e.car->GetAIPos(true) - ((C_car *)e.chased)->GetAIPos(false);
                                float dist = d.Magnitude2();
                                if (e.flags & SLEDF_BOKOVKA)
                                {
                                    if (d.Dot(e.car->velocity) < 0.0f || dist < 0.36f ||
                                        (dist < 1.0f && d.AngleTo(e.car->model_dir) < 1.3f))
                                    {
                                        e.flags &= ~SLEDF_AT_SIDE;
                                        done = true;
                                    }
                                }
                                else
                                {
                                    C_car *target = (C_car *)e.chased;
                                    S_vector wheel =
                                        target->GetWheel(target->GetNumWheels() - 1)->frame->GetWorldPos();
                                    if ((wheel - e.car->GetAIPos(true)).Dot(e.car->velocity) < 0.0f)
                                        e.car->SetBrake(0.01f);
                                    if (e.car->GetSpeed() - ((C_car *)e.chased)->GetSpeed() > 1.0f)
                                        e.car->SetBrake(1.0f);
                                    if (d.AngleTo(e.car->velocity) > 2.1f || dist < 0.36f ||
                                        (dist < 1.0f && d.AngleTo(e.car->model_dir) < 1.3f))
                                    {
                                        e.flags &= ~SLEDF_AT_SIDE;
                                        done = true;
                                    }
                                }
                                if (done)
                                    e.flags &= ~(SLEDF_UNKNOWN_4000000 | SLEDF_UNKNOWN_8000000);
                            }
                            else if (e.flags & SLEDF_TO_SIDE)
                            {
                                // To the target's side, ahead by the target's velocity, as long as nothing is in
                                // the way; beside it (0x40000000) once there and both go the same way
                                S_vector p1, p2, p3, p4;
                                ((C_car *)e.chased)->GetNavigationPoints(e.car->GetVehicleSize(false).x + 0.15f,
                                    p1, p2, p3, p4);
                                if (!(e.flags & SLEDF_LEFT_SIDE))
                                    p1 = p2;
                                p1 *= e.chased->GetFrame()->GetMatrix();
                                node.pos[0] = p1;
                                S_vector dir = ((C_car *)e.chased)->velocity;
                                dir.Normalize();
                                dir *= e.car->GetVehicleSize(false).z;
                                dir = node.pos[0] + dir - e.car->GetAIPos(true);
                                if (!gifCollision.TestLineH(e.car->GetAIPos(true), dir, NULL, NULL,
                                    CHASE_COLL_FLAGS, 0))
                                {
                                    e.driver->path[1].pos[0] = node.pos[0];
                                    e.driver->path[1].distance[0] =
                                        (node.pos[0] - e.driver->path[0].pos[0]).MagnitudeXYZ();
                                    if (e.flags & SLEDF_BOKOVKA)
                                    {
                                        if ((((C_car *)e.chased)->GetAIPos(true) - e.car->GetAIPos(true))
                                            .AngleTo(e.car->velocity) > 1.2f)
                                        {
                                            e.flags &= ~SLEDF_TO_SIDE;
                                            if (((C_car *)e.chased)->velocity.AngleTo(e.car->velocity) < 0.5f)
                                                e.flags |= SLEDF_AT_SIDE;
                                        }
                                    }
                                    else
                                    {
                                        if ((e.car->GetAIPos(true) - ((C_car *)e.chased)->GetAIPos(false))
                                            .AngleTo(e.car->velocity) < 1.2f)
                                        {
                                            e.flags &= ~SLEDF_TO_SIDE;
                                            if (((C_car *)e.chased)->velocity.AngleTo(e.car->velocity) < 0.5f)
                                                e.flags |= SLEDF_AT_SIDE;
                                        }
                                    }
                                    e.driver->Tick(time);
                                }
                                else
                                {
                                    e.flags &= ~SLEDF_TO_SIDE;
                                    e.car->SetBrake(1.0f);
                                }
                            }
                            else
                            {
                                if (((C_car *)e.chased)->velocity.AngleTo(e.car->velocity) < 0.5f &&
                                    (e.chased->GetPos() - e.car->GetPos()).Dot(e.car->velocity) > 0.0f)
                                {
                                    // The target ahead, going the same way: a side no other chase of it takes
                                    bool found1 = false;
                                    bool found2 = false;
                                    int j = elements.size();
                                    while (j--)
                                    {
                                        if (j != i && (elements[j].flags & (SLEDF_BOKOVKA | SLEDF_UNKNOWN_1000 |
                                            SLEDF_UNKNOWN_4000000 | SLEDF_UNKNOWN_8000000)) &&
                                            (elements[j].flags & (SLEDF_AT_SIDE | SLEDF_TO_SIDE)) &&
                                            elements[j].chased == e.chased)
                                        {
                                            if (elements[j].flags & SLEDF_LEFT_SIDE)
                                                found1 = true;
                                            else
                                                found2 = true;
                                        }
                                    }
                                    // The loop's index after it is -1, as PS2's, so this reads before the vector
                                    if ((found1 || found2) &&
                                        !(elements[j].flags & (SLEDF_UNKNOWN_4000000 | SLEDF_UNKNOWN_8000000)))
                                    {
                                        e.flags = e.flags & ~SLEDF_LEFT_SIDE | SLEDF_TO_SIDE;
                                        if (!found1)
                                            e.flags |= SLEDF_LEFT_SIDE;
                                        else if (found2)
                                        {
                                            e.flags &= ~SLEDF_TO_SIDE;
                                            if (!(e.flags & SLEDF_NATVRDO))
                                                e.flags |= SLEDF_ROBERTEK_ONCE;
                                        }
                                    }
                                    else
                                    {
                                        // The first side if the line 5 m back along model_right is free for
                                        // 4 m, else the second if forward is
                                        S_vector p1, p2, p3, p4;
                                        ((C_car *)e.chased)->GetNavigationPoints(
                                            e.car->GetVehicleSize(false).x + 0.15f, p1, p2, p3, p4);
                                        S_vector dir = e.car->GetModelRight() * -5.0f;
                                        S_vector from = e.car->world_pos;
                                        S_vector hit;       // assigned apart: initialised it costs inline budget
                                        hit = from + dir;
                                        gifCollision.TestLineH(from, dir, &hit, NULL, CHASE_COLL_FLAGS, 0);
                                        if ((from - hit).Magnitude2() > 16.0f)
                                        {
                                            p1 *= e.chased->GetFrame()->GetMatrix();
                                            p3 *= e.chased->GetFrame()->GetMatrix();
                                            dir = p1 - p3;
                                            dir.Normalize();
                                            // A local for the first factor: it stays on the FPU stack, as the
                                            // original's
                                            float speed = e.car->GetSpeed();
                                            dir *= speed * e.car->GetSpeed() * 0.04f;
                                            if (!gifCollision.TestLineH(p3, dir, &hit, NULL, CHASE_COLL_FLAGS, 0))
                                                e.flags |= (SLEDF_LEFT_SIDE | SLEDF_TO_SIDE);
                                        }
                                        else
                                        {
                                            dir = e.car->GetModelRight() * 5.0f;
                                            hit = from + dir;
                                            gifCollision.TestLineH(from, dir, &hit, NULL, CHASE_COLL_FLAGS, 0);
                                            if ((from - hit).Magnitude2() > 16.0f)
                                            {
                                                p2 *= e.chased->GetFrame()->GetMatrix();
                                                p4 *= e.chased->GetFrame()->GetMatrix();
                                                dir = p2 - p4;
                                                dir.Normalize();
                                                float speed = e.car->GetSpeed();
                                                dir *= speed * e.car->GetSpeed() * 0.04f;
                                                if (!gifCollision.TestLineH(p4, dir, &hit, NULL, CHASE_COLL_FLAGS, 0))
                                                    e.flags = e.flags & ~SLEDF_LEFT_SIDE | SLEDF_TO_SIDE;
                                            }
                                        }
                                    }
                                    if (!(e.flags & SLEDF_TO_SIDE) &&
                                        (e.chased->GetWorldPos() - e.car->GetAIPos(true)).Magnitude2() < 25.0f)
                                        e.car->SetBrake(1.0f);
                                }
                                e.driver->ignored_target = NULL;
                                e.driver->ignored_chased = NULL;
                                e.driver->chased = e.chased;
                            }
                        }
                    }
                    else if (e.flags & SLEDF_ZPET_NI_KROK)
                    {
                        if (e.chased->GetType() == ACTOR_CAR)
                        {
                            if (e.flags & SLEDF_IN_FRONT)
                            {
                                // Behind the target, by its velocity; until the car is ahead of it
                                e.driver->ignored_target = e.target;
                                e.driver->ignored_chased = e.chased;
                                e.driver->chased = NULL;
                                S_vector dir = ((C_car *)e.chased)->velocity;
                                dir.Normalize();
                                dir *= e.car->GetVehicleSize(false).z + 5.0f;
                                node.pos[0] = dir + ((C_car *)e.chased)->GetAIPos(true);
                                e.driver->path[1].pos[0] = node.pos[0];
                                e.driver->path[1].distance[0] =
                                    (node.pos[0] - e.driver->path[0].pos[0]).Magnitude();
                                e.driver->Tick(time);
                                if ((e.car->GetPos() - ((C_car *)e.chased)->GetAIPos(true))
                                    .AngleTo(((C_car *)e.chased)->velocity) < 0.25f)
                                    e.car->SetBrake(1.0f);
                                if ((e.chased->GetPos() - e.car->GetAIPos(false)).Dot(e.car->GetVelocityRef())
                                    > 0.0f)
                                    e.flags &= ~SLEDF_IN_FRONT;
                            }
                            else if (e.flags & SLEDF_TO_SIDE)
                            {
                                // To the target's side, as the chases' (no 0x400 here); behind it (0x20000000)
                                // once there
                                S_vector p1, p2, p3, p4;
                                ((C_car *)e.chased)->GetNavigationPoints(e.car->GetVehicleSize(false).x + 0.15f,
                                    p1, p2, p3, p4);
                                if (!(e.flags & SLEDF_LEFT_SIDE))
                                    p1 = p2;
                                p1 *= e.chased->GetFrame()->GetMatrix();
                                S_vector dir = ((C_car *)e.chased)->velocity;
                                dir.NormalizeStepwise();
                                dir *= e.car->GetVehicleSize(false).z;
                                node.pos[0] = p1 + dir;
                                dir = node.pos[0] - e.car->GetAIPos(true);
                                if (!gifCollision.TestLineH(e.car->GetAIPos(true), dir, NULL, NULL,
                                    CHASE_COLL_FLAGS, 0))
                                {
                                    e.driver->path[1].pos[0] = node.pos[0];
                                    e.driver->path[1].distance[0] =
                                        (node.pos[0] - e.driver->path[0].pos[0]).Magnitude();
                                    if ((((C_car *)e.chased)->GetAIPos(true) - e.car->GetAIPos(false))
                                        .Dot(((C_car *)e.chased)->velocity) < 0.0f)
                                    {
                                        e.flags &= ~SLEDF_TO_SIDE;
                                        if (((C_car *)e.chased)->velocity.AngleTo(e.car->velocity) < 0.5f)
                                            e.flags |= SLEDF_IN_FRONT;
                                    }
                                    e.driver->Tick(time);
                                }
                                else
                                {
                                    e.flags &= ~SLEDF_TO_SIDE;
                                    e.car->SetBrake(1.0f);
                                }
                            }
                            else
                            {
                                // The chases' side search without the other cars (PS2 runs the driver after it)
                                if (((C_car *)e.chased)->velocity.AngleTo(e.car->velocity) < 0.5f &&
                                    (e.chased->GetPos() - e.car->GetPos()).Dot(e.car->velocity) > 0.0f)
                                {
                                    S_vector p1, p2, p3, p4;
                                    ((C_car *)e.chased)->GetNavigationPoints(e.car->GetVehicleSize(false).x + 0.15f,
                                        p1, p2, p3, p4);
                                    S_vector dir = e.car->GetModelRight() * -5.0f;
                                    S_vector from = e.car->world_pos;
                                    S_vector hit;
                                    hit = from + dir;
                                    gifCollision.TestLineH(from, dir, &hit, NULL, CHASE_COLL_FLAGS, 0);
                                    if ((from - hit).Magnitude2() > 16.0f)
                                    {
                                        p1 *= e.chased->GetFrame()->GetMatrix();
                                        p3 *= e.chased->GetFrame()->GetMatrix();
                                        dir = p1 - p3;
                                        dir.Normalize();
                                        float speed = e.car->GetSpeed();
                                        dir *= speed * e.car->GetSpeed() * 0.04f;
                                        if (!gifCollision.TestLineH(p3, dir, &hit, NULL, CHASE_COLL_FLAGS, 0))
                                            e.flags |= (SLEDF_LEFT_SIDE | SLEDF_TO_SIDE);
                                    }
                                    else
                                    {
                                        dir = e.car->GetModelRight() * 5.0f;
                                        hit = from + dir;
                                        gifCollision.TestLineH(from, dir, &hit, NULL, CHASE_COLL_FLAGS, 0);
                                        if ((from - hit).Magnitude2() > 16.0f)
                                        {
                                            p2 *= e.chased->GetFrame()->GetMatrix();
                                            p4 *= e.chased->GetFrame()->GetMatrix();
                                            dir = p2 - p4;
                                            dir.Normalize();
                                            float speed = e.car->GetSpeed();
                                            dir *= speed * e.car->GetSpeed() * 0.04f;
                                            if (!gifCollision.TestLineH(p4, dir, &hit, NULL, CHASE_COLL_FLAGS, 0))
                                                e.flags = e.flags & ~SLEDF_LEFT_SIDE | SLEDF_TO_SIDE;
                                        }
                                    }
                                    if (!(e.flags & SLEDF_TO_SIDE) &&
                                        (e.chased->GetWorldPos() - e.car->GetAIPos(true)).Magnitude2() < 25.0f)
                                        e.car->SetBrake(1.0f);
                                }
                                e.driver->ignored_target = NULL;
                                e.driver->ignored_chased = NULL;
                                e.driver->chased = e.chased;
                            }
                        }
                    }
                }
            }
            else
                e.driver->Tick(time);
            int show = e.car->SetShowEnergy(1);
            if (e.car->ShowCarEnergy() == 0.0f)
                e.status = STATUS_NO_ENERGY;
            e.car->SetShowEnergy(show);
            show = e.car->SetShowEnergy(1);
            if (e.car->ShowCarEnergy() < 0.15f)
                e.status = STATUS_DONE;
            e.car->SetShowEnergy(show);
            for (int n = e.car->GetNumWheels(); n--;)
            {
                if (e.car->GetWheel(n)->flags & WHEELF_DROPPED_OUT)
                {
                    e.status = STATUS_DONE;
                    break;
                }
            }
            if (e.car->GetModelUp().AngleTo(S_vector(0.0f, 1.0f, 0.0f)) > 0.52f)
            {
                if (e.car->GetSpeed() < 3.0f)
                {
                    e.timer2 += time;
                    if (e.timer2 > 10000)
                        e.status = STATUS_DONE;
                }
                else
                    e.timer2 = 0;
            }
            if (e.driver->moving_time > 20000 || !e.chased && e.driver->moving_time > 10000)
            {
                if ((e.car->hit_front_static || e.car->hit_rear_static) && e.car->GetRendered())
                    e.status = STATUS_DONE;
            }
            if (e.chased && e.chased->GetType() == ACTOR_CAR)
            {
                if (((C_car *)e.chased)->IsPowerApplied())
                    e.timer = 0;
                else
                {
                    e.timer += time;
                    if (e.timer > 500 && ((C_car *)e.chased)->GetSpeed() < 1.5f)
                        e.status = STATUS_DONE;
                }
            }
            else
                e.status = STATUS_DONE;
        }
        // The driver's path, braking where the target is behind the car and too near
        else if (e.flags & (SLEDF_ESCAPE | SLEDF_PUSH_THROUGH))
        {
            e.driver->mode = DRIVER_MODE_CHASE;
            if (!(e.driver->flags & DRIVER_FLAGS_INSERTED_NODE))
            {
                TickDriver(i, time);
                if (!(e.flags & SLEDF_PUSH_THROUGH))
                {
                    S_vector dir = e.chased->GetWorldPos() - e.car->GetWorldPos();
                    if (dir.Magnitude2() > e.limit && e.car->GetSpeed() > e.limit2 &&
                        e.car->GetVelocityRef().Dot(dir) < 0.0f)
                        e.car->SetBrake(1.0f);
                }
                else
                {
                    e.timer += time;
                    if (e.timer > 15000)
                    {
                        e.flags &= ~SLEDF_PUSH_THROUGH;
                        e.driver->road_speeds = false;
                        e.timer = 0;
                    }
                }
            }
            else
                e.driver->Tick(time);
            if (!e.driver->next_node)
                e.status = STATUS_DONE;
            int show = e.car->SetShowEnergy(1);
            if (e.car->ShowCarEnergy() == 0.0f)
                e.status = STATUS_NO_ENERGY;
            e.car->SetShowEnergy(show);
            show = e.car->SetShowEnergy(1);
            if (e.car->ShowCarEnergy() < 0.15f)
                e.status = STATUS_FAILED;
            e.car->SetShowEnergy(show);
            for (int n = e.car->GetNumWheels(); n--;)
            {
                if (e.car->GetWheel(n)->flags & WHEELF_DROPPED_OUT)
                {
                    e.status = STATUS_FAILED;
                    break;
                }
            }
            if (e.car->GetModelUp().AngleTo(S_vector(0.0f, 1.0f, 0.0f)) > 0.52f)
            {
                if (e.car->GetSpeed() < 3.0f)
                {
                    e.timer2 += time;
                    if (e.timer2 > 10000)
                        e.status = STATUS_FAILED;
                }
                else
                    e.timer2 = 0;
            }
            if (e.driver->moving_time > 20000 && (e.car->hit_front_static || e.car->hit_rear_static) &&
                e.car->GetRendered())
                e.status = STATUS_DONE;
        }
        // The driver's path; a car stopped for 2 s (15 s where its node's table entry has 4) sets 0x100000
        else if ((e.flags & SLEDF_MOVE_ROADS) && !(e.flags & SLEDF_PUSH_THROUGH))
        {
            e.driver->mode = DRIVER_MODE_TRAFFIC;
            e.driver->Tick(time);
            if (!e.driver->next_node)
                e.status = STATUS_DONE;
            if (!(e.flags & SLEDF_NATVRDO))
            {
                if (e.car->GetEngineOn() && e.car->GetSpeed() < 1.0f)
                    e.timer += time;
                else
                    e.timer = 0;
                if (e.timer > 2000)
                {
                    if (e.driver->blocking_car)
                    {
                        if (e.driver->path[e.driver->next_node].semaphore_phase &&
                            !(phase_colors[*e.driver->path[e.driver->next_node].semaphore_phase] & SEMAPHORE_GREEN))
                            e.timer -= time;
                        else if (e.timer > 15000)
                        {
                            e.flags |= SLEDF_PUSH_THROUGH;
                            e.driver->road_speeds = true;
                            e.timer = 0;
                        }
                    }
                    else
                    {
                        e.flags |= SLEDF_PUSH_THROUGH;
                        e.driver->road_speeds = true;
                        e.timer = 0;
                    }
                }
            }
        }
        else if (e.flags & SLEDF_MOVE_BACKWARDS)
        {
            e.driver->Tick(time);
            if (!e.driver->next_node)
                e.status = STATUS_DONE;
        }
        // The horn while horn_time runs, which a traffic car ahead keeps up, unless the siren is on; the brakes near
        // a slow target
        if (!(e.flags & (SLEDF_MOVE_BACKWARDS | SLEDF_MOVE_ROADS)))
        {
            if (!e.car->GetSiren() && !(e.flags & SLEDF_PUSH_THROUGH))
            {
                e.horn_time -= time;
                std::vector<C_traffic_car::S_ELEMENT *> elems = C_traffic_car::GetElems();
                int k;
                for (k = elems.size(); k--;)
                {
                    C_traffic_car::S_ELEMENT *&te = elems[k];
                    S_vector dir = te->car->GetPos() - e.car->GetPos();
                    float f = e.car->GetSpeed() * (1.0f / 28.0f);
                    if (f > 1.0f)
                        f = 1.0f;
                    f *= 2500.0f;
                    if (dir.Magnitude2() < f && dir.AngleTo(e.car->GetVelocityRef()) < 0.5f)
                        break;
                }
                if (e.horn_time > 0)
                    e.car->SetHorn(true);
                else
                {
                    e.car->SetHorn(false);
                    if (k < 0)
                        e.horn_time = -1;
                }
                if (e.car->GetSpeed() > 4.0f && e.horn_time < -200 - rand() % 800)
                    e.horn_time = rand() % 600 + 200;
            }
            if (!(e.flags & SLEDF_ESCAPE))
            {
                if (e.chased != e.target)
                {
                    float dist_sq = (e.car->GetPos() - e.chased->GetPos()).Magnitude2();
                    if (((C_car *)e.chased)->GetSpeed() < 2.0f && dist_sq < 900.0f)
                    {
                        if (dist_sq > 225.0f)
                        {
                            if (e.car->GetSpeed() > 14.0f)
                                e.car->SetBrake(1.0f);
                        }
                        else if (e.car->GetSpeed() > 5.0f)
                            e.car->SetBrake(1.0f);
                    }
                    else if (dist_sq < 400.0f)
                    {
                        if (e.flags & (SLEDF_ROBERTEK | SLEDF_ROBERTEK_ONCE))
                        {
                            if (e.car->GetSpeed() - ((C_car *)e.chased)->GetSpeed() > 15.0f &&
                                e.car->GetSpeed() > 15.0f)
                                e.car->SetBrake(1.0f);
                        }
                        else if (dist_sq < 225.0f)
                        {
                            if (e.car->GetSpeed() - ((C_car *)e.chased)->GetSpeed() > 4.0f)
                                e.car->SetBrake(1.0f);
                        }
                        else if (e.car->GetSpeed() - ((C_car *)e.chased)->GetSpeed() > 4.0f &&
                            e.car->GetSpeed() > 17.0f)
                            e.car->SetBrake(1.0f);
                    }
                }
                else if (e.chased)
                {
                    float dist_sq = (e.car->GetPos() - e.chased->GetPos()).Magnitude2();
                    if (dist_sq < 1600.0f && e.car->GetSpeed() > 14.0f)
                        e.car->SetBrake(1.0f);
                    if (dist_sq < 625.0f)
                    {
                        if (e.car->GetSpeed() > 5.0f)
                            e.car->SetBrake(1.0f);
                    }
                    else if (dist_sq < 225.0f)
                    {
                        if (e.car->GetSpeed() > 2.5f)
                            e.car->SetBrake(1.0f);
                    }
                }
            }
        }
        // A dead driver (seat 0) ends the chase (3) and the loop
        C_human *owner = e.car->GetOwner(0);
        if (owner && owner->GetDead())
        {
            e.status = STATUS_DRIVER_DEAD;
            break;
        }
    }
    // The cars whose chase ended stop, but those of status 3
    for (i = elements.size(); i--;)
    {
        S_ELEMENT &e = elements[i];
        if (e.status && e.status != 3)
        {
            e.car->SetAutoGearing(false);
            e.car->SetBrake(1.0f);
            e.car->SetPower(0.0f, true);
        }
    }
}

// The car's element, searched from the last one in each of these (PS2's the same)
// FUNCTION: GAME 0x4a8670
uint C_sledovacka::ActionStatus(C_car *car)
{
    for (int i = elements.size(); i--;)
    {
        if (elements[i].car == car)
            return elements[i].status;
    }
    return STATUS_DONE;
}

// FUNCTION: GAME 0x4a86d0
bool C_sledovacka::SetActionStatus(C_car *car, E_STATUS status)
{
    for (int i = elements.size(); i--;)
    {
        if (elements[i].car == car)
        {
            elements[i].status = status;
            return true;
        }
    }
    return false;
}

// FUNCTION: GAME 0x4a8730
int C_sledovacka::GetVoleMode(C_car *car)
{
    for (int i = elements.size(); i--;)
    {
        if (elements[i].car == car)
            return elements[i].vole_mode;
    }
    return 0;
}

// The actor is gone: its car taken from the chases, the chases after it done, and the drivers forget it
// FUNCTION: GAME 0x4a8790
void C_sledovacka::VypicujMiToyotu(C_actor *act)
{
    for (int i = elements.size(); i--;)
    {
        if (act == elements[i].car)
        {
            RemoveCar((C_car *)act);
            continue;
        }
        if (act == elements[i].chased)
            elements[i].status = STATUS_DONE;
        if (act == elements[i].target)
            elements[i].status = STATUS_DONE;
        if (act == elements[i].driver->GetBlockingCar())
        {
            elements[i].driver->SetBlockingCar(NULL);
            elements[i].driver->state &= ~DRIVER_STATE_BLOCKED;
        }
        if (act == elements[i].blocking_car)
        {
            elements[i].blocking_car = NULL;
            elements[i].driver->state &= ~DRIVER_STATE_BLOCKED;
        }
        if (act == elements[i].driver->GetLaneBlocker())
        {
            elements[i].driver->SetLaneBlocker(NULL);
            elements[i].driver->state &= ~DRIVER_STATE_BLOCKED;
        }
        if (act == elements[i].driver->GetIgnoredTarget())
            elements[i].driver->SetIgnoredTarget(NULL);
        if (act == elements[i].driver->GetIgnoredChased())
            elements[i].driver->SetIgnoredChased(NULL);
    }
}

// FUNCTION: GAME 0x4a88c0
uint C_sledovacka::DevaaateeeZasNeznaCas(C_car *car)
{
    uint time = 0;
    int i;
    for (i = elements.size(); i--;)
    {
        if (elements[i].car == car)
            break;
    }
    if (i >= 0 && elements[i].vole_mode == VOLE_TARGET && !(elements[i].flags & SLEDF_BESIDE) && elements[i].chased)
        time = elements[i].timer;
    return time;
}

// The cars whose chase can be saved: the car still in the game, it and the actors the chase and its driver keep (a
// driver's 0x1fc and 0x200 can be 1) not not_saved; a record each and its path's nodes, after the head
// FUNCTION: GAME 0x4a8940
int C_sledovacka::SaveGameGetSize()
{
    int nodes = 0;
    int num = 0;
    for (int i = elements.size(); i--;)
    {
        S_ELEMENT &e = elements[i];
        if (e.car->IsNotSaved() || e.car->GetActState() == ACTSTATE_NONE)
            continue;
        if (e.chased && e.chased->IsNotSaved())
            continue;
        if (e.target && e.target->IsNotSaved())
            continue;
        if (e.driver->GetBlockingCar() && e.driver->GetBlockingCar()->IsNotSaved())
            continue;
        if (e.driver->GetLaneBlocker() && e.driver->GetLaneBlocker()->IsNotSaved())
            continue;
        if ((uint)e.driver->GetIgnoredTarget() > 1 && e.driver->GetIgnoredTarget()->IsNotSaved())
            continue;
        if ((uint)e.driver->GetIgnoredChased() > 1 && e.driver->GetIgnoredChased()->IsNotSaved())
            continue;
        num++;
        nodes += e.driver->GetPath().size() * sizeof(S_car_node);
    }
    return sizeof(S_sledovacka_savegame_head) + num * sizeof(S_sledovacka_savegame) + nodes;
}

// The records first, then the nodes of the first num elements' paths (from the last of those), which are the saved
// cars' only where none was left out
// Take the record base from *buf after advancing past the header, as at 0x4a8a6e.
// FUNCTION: GAME 0x4a8a50
bool C_sledovacka::SaveGameSave(void **buf)
{
    int num = 0;
    S_sledovacka_savegame_head *head = (S_sledovacka_savegame_head *)*buf;
    head->version = SLEDOVACKA_SAVEGAME_VERSION;
    *buf = (uchar *)*buf + sizeof(S_sledovacka_savegame_head);
    uchar *const &p = (uchar *)*buf;
    S_sledovacka_savegame *rec = (S_sledovacka_savegame *)p;
    int i;
    for (i = elements.size(); i--;)
    {
        if (elements[i].car->IsNotSaved() || elements[i].car->GetActState() == ACTSTATE_NONE)
            continue;
        if (elements[i].chased && elements[i].chased->IsNotSaved())
            continue;
        if (elements[i].target && elements[i].target->IsNotSaved())
            continue;
        if (elements[i].driver->GetBlockingCar() && elements[i].driver->GetBlockingCar()->IsNotSaved())
            continue;
        if (elements[i].driver->GetLaneBlocker() && elements[i].driver->GetLaneBlocker()->IsNotSaved())
            continue;
        if ((uint)elements[i].driver->GetIgnoredTarget() > 1 && elements[i].driver->GetIgnoredTarget()->IsNotSaved())
            continue;
        if ((uint)elements[i].driver->GetIgnoredChased() > 1 && elements[i].driver->GetIgnoredChased()->IsNotSaved())
            continue;
        memset(rec, 0, sizeof(*rec));
        rec->car = elements[i].car->GetNumber();
        if (elements[i].chased)
            rec->chased = elements[i].chased->GetNumber();
        if (elements[i].target)
            rec->target = elements[i].target->GetNumber();
        rec->flags = elements[i].flags;
        rec->status = elements[i].status;
        rec->vole_mode = elements[i].vole_mode;
        rec->timer = elements[i].timer;
        rec->timer2 = elements[i].timer2;
        rec->driver_prev_pos = elements[i].driver->GetPrevPos();
        S_DRIVER_FLASH_LIGHTS &lights = elements[i].driver->GetLightsFlash();
        memcpy(rec->driver_lights_flash, &lights, sizeof(rec->driver_lights_flash));
        S_DRIVER_FLASH_HORN &horn = elements[i].driver->GetHornFlash();
        memcpy(rec->driver_horn_flash, &horn, sizeof(rec->driver_horn_flash));
        rec->next_node = elements[i].driver->GetNextNode();
        rec->driver_prev_node = elements[i].driver->GetPrevNode();
        rec->driver_speed_limit = elements[i].driver->GetSpeedLimit();
        rec->driver_180 = elements[i].driver->GetUnknown180();
        rec->driver_end_lane = elements[i].driver->GetEndLane();
        rec->driver_end_conn = elements[i].driver->GetEndConn();
        rec->driver_road_conn = elements[i].driver->GetRoadConn();
        rec->driver_road_crossing = elements[i].driver->GetRoadCrossing();
        rec->driver_end_dir = elements[i].driver->GetEndDir();
        rec->driver_state = elements[i].driver->GetState();
        if (elements[i].driver->GetBlockingCar())
            rec->driver_blocking_car = elements[i].driver->GetBlockingCar()->GetNumber();
        if (elements[i].driver->GetLaneBlocker())
            rec->driver_lane_blocker = elements[i].driver->GetLaneBlocker()->GetNumber();
        rec->driver_tolerance_node = elements[i].driver->GetToleranceNode();
        rec->driver_car_axis = elements[i].driver->GetCarAxis();
        rec->driver_traffic_orders = elements[i].driver->GetTrafficOrders();
        rec->driver_flags = elements[i].driver->GetFlags();
        rec->driver_steer = elements[i].driver->GetSteer();
        rec->driver_end_speed = elements[i].driver->GetEndSpeed();
        if ((uint)elements[i].driver->GetIgnoredTarget() > 1)
            rec->driver_ignored_target = elements[i].driver->GetIgnoredTarget()->GetNumber();
        if ((uint)elements[i].driver->GetIgnoredChased() > 1)
            rec->driver_ignored_chased = elements[i].driver->GetIgnoredChased()->GetNumber();
        rec->driver_mode = elements[i].driver->GetMode();
        rec->num_nodes = elements[i].driver->GetPath().size();
        rec->limit = elements[i].limit;
        rec->limit2 = elements[i].limit2;
        num++;
        rec++;
    }
    head->num = num;
    *buf = (uchar *)*buf + num * sizeof(S_sledovacka_savegame);
    for (i = head->num; i--;)
    {
        if (elements[i].car->IsNotSaved())
            continue;
        if (elements[i].chased && elements[i].chased->IsNotSaved())
            continue;
        if (elements[i].target && elements[i].target->IsNotSaved())
            continue;
        if (elements[i].driver->GetBlockingCar() && elements[i].driver->GetBlockingCar()->IsNotSaved())
            continue;
        if (elements[i].driver->GetLaneBlocker() && elements[i].driver->GetLaneBlocker()->IsNotSaved())
            continue;
        if ((uint)elements[i].driver->GetIgnoredTarget() > 1 && elements[i].driver->GetIgnoredTarget()->IsNotSaved())
            continue;
        if ((uint)elements[i].driver->GetIgnoredChased() > 1 && elements[i].driver->GetIgnoredChased()->IsNotSaved())
            continue;
        memcpy(*buf, elements[i].driver->GetPath().begin(), elements[i].driver->GetPath().size() * sizeof(S_car_node));
        *buf = (uchar *)*buf + elements[i].driver->GetPath().size() * sizeof(S_car_node);
    }
    return true;
}

// The chases there are let go; each record's car chases again with a new driver (whose actors are looked up only
// where the new driver has them already, and the chased one where the record has a car: the original's), then the
// paths' nodes and their roads' lanes, as PreparePath, for the chases along the roads. The nodes' counts aren't freed.
// FUNCTION: GAME 0x4a8fa0
bool C_sledovacka::SaveGameLoad(void **buf)
{
    S_sledovacka_savegame_head *head = (S_sledovacka_savegame_head *)*buf;
    if (head->version != SLEDOVACKA_SAVEGAME_VERSION)
        return false;
    *buf = (uchar *)*buf + sizeof(S_sledovacka_savegame_head);
    int i;
    for (i = elements.size(); i--;)
        RemoveCar(elements[i].car);
    ushort *nodes = new ushort[head->num];
    // The record base is the byte pointer *buf advanced through, so the compiler keeps that pointer
    // across the allocation instead of reloading *buf (the original's store at 0x4a9043).
    uchar *record = (uchar *)*buf;
    S_sledovacka_savegame *rec = (S_sledovacka_savegame *)record;
    for (i = 0; i < head->num; i++, rec++)
    {
        S_ELEMENT e;
        // The original loads rec->car into edx before the inlined memset and act_mission into ecx
        // after it (0x4a9053/0x4a9063); reading the GUID into a local ahead of the memset keeps
        // that order.
        int guid_car = rec->car;
        memset(&e, 0, sizeof(e));
        e.car = (C_car *)act_mission->game->GetActorFromGUID(guid_car);
        if (rec->car)
            e.chased = act_mission->game->GetActorFromGUID(rec->chased);
        if (rec->target)
            e.target = act_mission->game->GetActorFromGUID(rec->target);
        e.flags = rec->flags;
        e.status = rec->status;
        e.vole_mode = rec->vole_mode;
        e.timer = rec->timer;
        e.timer2 = rec->timer2;
        e.car->SetDetailFlags(-1);
        e.car->SetHandbrakeLock(true);
        e.driver = new C_driver;
        e.driver->SetCar(e.car);
        e.driver->SetPrevPos(rec->driver_prev_pos);
        memcpy(&e.driver->GetLightsFlash(), rec->driver_lights_flash, sizeof(rec->driver_lights_flash));
        memcpy(&e.driver->GetHornFlash(), rec->driver_horn_flash, sizeof(rec->driver_horn_flash));
        e.driver->SetNextNode(rec->next_node);
        e.driver->SetPrevNode(rec->driver_prev_node);
        e.driver->speed_limit = rec->driver_speed_limit;
        e.driver->SetUnknown180(rec->driver_180);
        e.driver->SetEndLane(rec->driver_end_lane);
        e.driver->SetEndConn(rec->driver_end_conn);
        e.driver->SetRoadConn(rec->driver_road_conn);
        e.driver->SetRoadCrossing(rec->driver_road_crossing);
        e.driver->GetEndDir().x = rec->driver_end_dir.x;
        e.driver->GetEndDir().y = rec->driver_end_dir.y;
        e.driver->SetState(rec->driver_state);
        // The original loads [act_mission] before the record's GUID at this site and the three below
        // (0x4a9225/0x4a922b); binding the game first keeps that order.
        if (e.driver->GetBlockingCar())
        {
            C_game *g = act_mission->game;
            e.driver->SetBlockingCar((C_car *)g->GetActorFromGUID(rec->driver_blocking_car));
        }
        if (e.driver->GetLaneBlocker())
        {
            C_game *g = act_mission->game;
            e.driver->SetLaneBlocker(g->GetActorFromGUID(rec->driver_lane_blocker));
        }
        e.driver->SetToleranceNode(rec->driver_tolerance_node);
        e.driver->SetCarAxis(rec->driver_car_axis);
        e.driver->SetTrafficOrders(rec->driver_traffic_orders);
        e.driver->SetFlags(rec->driver_flags);
        e.driver->steer = rec->driver_steer;
        e.driver->end_speed = rec->driver_end_speed;
        if (e.driver->GetIgnoredTarget())
        {
            C_game *g = act_mission->game;
            e.driver->SetIgnoredTarget(g->GetActorFromGUID(rec->driver_ignored_target));
        }
        if (e.driver->GetIgnoredChased())
        {
            C_game *g = act_mission->game;
            e.driver->SetIgnoredChased(g->GetActorFromGUID(rec->driver_ignored_chased));
        }
        e.driver->SetMode(rec->driver_mode);
        nodes[i] = rec->num_nodes;
        e.limit = rec->limit;
        e.limit2 = rec->limit2;
        elements.push_back(e);
        mafiaIndicators.RadarRemoveCar(e.car);
        mafiaIndicators.RadarAddCar(e.car, 0xffff0000);
    }
    *buf = (uchar *)*buf + head->num * sizeof(S_sledovacka_savegame);
    for (i = head->num; i--;)
    {
        elements[i].driver->path.resize(nodes[i]);
        memcpy(elements[i].driver->path.begin(), *buf, nodes[i] * sizeof(S_car_node));
        *buf = (uchar *)*buf + nodes[i] * sizeof(S_car_node);
    }
    if (!road_net)
        road_net = act_mission->GetRoads();
    for (i = head->num; i--;)
    {
        if (elements[i].flags & (SLEDF_STRAIGHT | SLEDF_BESIDE | SLEDF_MOVE_BACKWARDS))
            continue;
        if (elements[i].driver->path.size() < 2)
            continue;
        ushort prev = elements[i].driver->path[1].road_node;
        ushort n = elements[i].driver->path[0].road_node;
        while (n & NEARNODE_FLAG)
        {
            ushort next;
            if (road_net->nodes[n & NEARNODE_INDEX].conns[0] == prev)
                next = road_net->nodes[n & NEARNODE_INDEX].conns[1];
            else
                next = road_net->nodes[n & NEARNODE_INDEX].conns[0];
            prev = n;
            n = next;
        }
        int k;
        for (k = 0; k < 4; k++)
        {
            if (road_net->crossings[n].conns[k] == prev)
                break;
        }
        if (k == 4)
            continue;
        S_road_lanes *lanes = &road_net->crossings[n].lanes[k];
        for (uint j = 0; j < elements[i].driver->path.size(); j++)
        {
            if (elements[i].driver->path[j].road_node & NEARNODE_FLAG || j == elements[i].driver->path.size() - 1)
                elements[i].driver->path[j].lanes = lanes;
            else
            {
                elements[i].driver->path[j].lanes = lanes;
                for (k = 0; k < 4; k++)
                {
                    if (road_net->crossings[elements[i].driver->path[j].road_node].conns[k] ==
                        elements[i].driver->path[j + 1].road_node)
                        break;
                }
                if (k == 4)
                    break;
                lanes = &road_net->crossings[elements[i].driver->path[j].road_node].lanes[k];
            }
        }
    }
    return true;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x0051adc0
// $E56

// SYNTHETIC: GAME 0x00596530
// $E56

// SYNTHETIC: GAME 0x005d8930
// $E56

// SYNTHETIC: GAME 0x005dd7b0
// $E56

// SYNTHETIC: GAME 0x4aa280
// $E58

// SYNTHETIC: GAME 0x0041bb50
// $E55

// SYNTHETIC: GAME 0x4aa2a0
// $E57
