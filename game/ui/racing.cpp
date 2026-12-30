// The racing championship (PS2 racing.cpp; the PC's file is the one at 0x54d320-0x55997c, docs/game-files.md): the
// best times, the circuits, the championships, the opponents (their driving along the circuit, avoiding other cars and
// recovering) and C_racing, the race itself, in PS2's order (but the PC's StartTimer, AddElapsedTime, CreatePodium and
// DeletePodium; PS2's GetOpponentName and GetOpponentNameIdx are inline in FillOpponentNameModel here).
//
// Also in the range: 0x551a50 (a std::vector constructor the osegment array's constructor iterator takes), the racing
// menus' name functions (0x5564d0, 0x556f30, 0x556f40, 0x556f50, g_m_func.h's in-class copies, after the functions
// that construct the menus) and the file's end (0x559950, 0x559970). C_racing's segments are C_racing_optimal_path.cpp's.

#define GAME_TRAFFIC_TAKEOVER
#define GAME_S_VECTOR_NORMALIZE_SAVED_X
#if defined(_MSC_VER) && _MSC_VER == 1200
#define GAME_S_VECTOR_CTOR_OUTOFLINE
#endif
#include "ui/racing.h"
#include "vc6_inlining.h"

#include "actors/C_actor.h"
#include "actors/C_human.h"
#include "actors/C_player.h"
#include "ai/C_driver.h"
#include "ai/pathweb.h"
#include "ai/road_web.h"
#include "camera/g_camera.h"
#include "collision/g_c_glob.h"
#include "collision/g_colls.h"
#include "I3D_cache.h"
#include "mission/game.h"
#include "mission/Mission.h"
#include "rw_data.h"
#include "ui/g_indicators.h"
#include "ui/g_loadsave.h"
#include "ui/g_m_func.h"
#include "ui/g_m_race.h"
#include "ui/g_textdb.h"
#include "vehicles/C_car.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Texts of tables\textdb_<language>.def that the race flashes
#define RACING_TEXT_DNF 0x21b
#define RACING_TEXT_LAST_LAP 0x320
#define RACING_TEXT_CHECKPOINT 0x321
#define RACING_TEXT_BEST_LAP 0x322
#define RACING_TEXT_LAP_TIME 0x323

// How many times a circuit's list and a championship circuit's list keep
#define CIRCUIT_BEST_TIMES 12
#define CHAMP_CIRCUIT_BEST_TIMES 10

// The opponents' names FillOpponentNameModel chooses from
#define OPPONENT_NAMES 14

// TestGate's result for a racer that is at none of the gate's neighbours
#define GATE_NOT_FOUND -100

// The scene's path web nodes the circuit is read from: the first gate's, and the first node of each side's way points
// (the names are ours)
#define CIRCUIT_FIRST_GATE_NODE 0x27c
#define CIRCUIT_PATH_A_NODE 2
#define CIRCUIT_PATH_B_NODE 3

// The model of a driver (an index in tables\playerindex.def) that a racer has until it gets its own; the car of the
// mission's race's first racer (the names are ours)
#define DEFAULT_DRIVER_MODEL 0x3a
#define MISSION_RACE_CAR 0x2b

// GLOBAL: GAME 0x646dbc
C_racing *CRacing;

// FUNCTION: GAME 0x54d320
C_best_time::C_best_time()
{
    // STRING: GAME 0x636310
    strcpy(name, "mafia test driver");
    time = 100;
    name_index = 0;
}

// FUNCTION: GAME 0x54d350
C_circuit::C_circuit(char *circuit_name, char *mission, uint *a, uint *b)
{
    lock_state = 2;
    strncpy(name, circuit_name, sizeof(name));
    strncpy(mission_name, mission, sizeof(mission_name));
    for (int i = 0; i < 7; i++)
    {
        fast_times[i] = a[i];
        slow_times[i] = b[i];
    }
}

// FUNCTION: GAME 0x54d430
C_circuit::~C_circuit()
{
    for (uint i = 0; i < gates.size(); i++)
        delete gates[i];
    gates.clear();
    for (uint j = 0; j < best_times.size(); j++)
        delete best_times[j];
    best_times.clear();
}

// The gate's constructor, expanded in LoadGatesFromScene: the position is the middle of the node and its side node
inline C_racing_gate::C_racing_gate(C_web_node *node, C_web_node *side_node, bool timed)
{
    this->node = node;
    this->side_node = side_node;
    pos = this->node->GetPos() + 0.5f * (this->side_node->GetPos() - node->GetPos());
    next = NULL;
    prev = NULL;
    this->timed = timed;
    pass_time = 0;
}

// FUNCTION: GAME 0x54d5b0
void C_circuit::LoadGatesFromScene()
{
    C_racing_gate *prev_gate = NULL;
    int first = act_mission->GetWebPath()->FindNodeID(CIRCUIT_FIRST_GATE_NODE);
    C_web_node *node = &act_mission->GetWebPath()->GetNode(first);
    C_web_node *prev_node = NULL;
    while (node)
    {
        C_web_node *side_node = NULL;
        C_web_node *next_node = NULL;
        for (int i = 0; i < node->num_conns; i++)
        {
            C_web_connection *conn = node->GetConn(i);
            if (&act_mission->GetWebPath()->GetNode(conn->node) == prev_node)
                continue;
            C_web_node *conn_node = &act_mission->GetWebPath()->GetNode(conn->node);
            if (conn_node->GetFlags() & WEBF_STOP)
            {
                bool add = true;
                for (uint j = 0; j < race_cams.size(); j++)
                {
                    if (race_cams[j]->node == conn_node)
                        add = false;
                }
                if (add)
                    race_cams.push_back(new S_circuit_race_cam(conn_node));
            } else if (conn_node->NumConns() == 1)
                side_node = conn_node;
            else
                next_node = conn_node;
        }
        bool timed = false;
        if (side_node->GetConn(0)->GetFlags() & WEBF_ONEWAY)
            timed = true;
        C_racing_gate *gate = new C_racing_gate(node, side_node, timed);
        if (prev_gate)
        {
            prev_gate->SetNext(gate);
            gate->SetPrev(prev_gate);
        }
        prev_gate = gate;
        gate->SetNumber(gates.size());
        gates.push_back(gate);
        prev_node = node;
        node = next_node;
    }
    if (prev_gate)
    {
        prev_gate->next = gates[0];
        gates[0]->prev = prev_gate;
    }
    for (uint k = 0; k < gates.size(); k++)
    {
        gates[k]->distance = (gates[k]->next->pos - gates[k]->pos).Magnitude();
    }
}

// FUNCTION: GAME 0x54d950
C_racing_gate *C_circuit::GetFirstGate()
{
    if (gates.size() > 0)
        return gates[0];
    return NULL;
}

// FUNCTION: GAME 0x54d970
void C_circuit::ClearGates()
{
    for (uint i = 0; i < gates.size(); i++)
        delete gates[i];
    gates.clear();
}

// FUNCTION: GAME 0x54d9c0
void C_circuit::ClearPaths()
{
    left_path.clear();
    right_path.clear();
}

// FUNCTION: GAME 0x54da20
void C_circuit::ClearRaceCams()
{
    for (uint i = 0; i < race_cams.size(); i++)
        delete race_cams[i];
    race_cams.clear();
}

// FUNCTION: GAME 0x54da80
void C_circuit::LoadPaths(uint node_id, std::vector<C_web_node *> *paths)
{
    int index = act_mission->GetWebPath()->FindNodeID(node_id);
    if (index == -1)
        return;
    C_web_node *prev = NULL;
    C_web_node *node = &act_mission->GetWebPath()->GetNode(index);
    C_web_node *current = node;
    while (node)
    {
        paths->push_back(current);
        for (int i = 0; i < current->NumConns(); i++)
        {
            node = &act_mission->GetWebPath()->GetNode(current->GetConn(i)->GetNode());
            if (node != prev)
            {
                prev = current;
                current = node;
                break;
            }
            node = NULL;
        }
    }
}

// FUNCTION: GAME 0x54db60
void C_circuit::DetermineRaceCams()
{
    for (uint i = 0; i < race_cams.size(); i++)
    {
        S_circuit_race_cam *cam = race_cams[i];
        C_web_node *node = cam->node;
        if (node->NumConns() == 2)
        {
            C_web_node *first = &act_mission->GetWebPath()->GetNode(node->GetConn(0)->GetNode());
            C_web_node *second = &act_mission->GetWebPath()->GetNode(node->GetConn(1)->GetNode());
            C_racing_gate *gate_a = NULL;
            C_racing_gate *gate_b = NULL;
            for (uint j = 0; j < gates.size(); j++)
            {
                C_racing_gate *gate = gates[j];
                if (first == gate->GetNode())
                    gate_a = gate;
                if (second == gate->GetNode())
                    gate_b = gate;
            }
            if (gate_a && gate_b)
            {
                if (gate_a->GetNumber() > gate_b->GetNumber())
                {
                    C_racing_gate *swap = gate_a;
                    gate_a = gate_b;
                    gate_b = swap;
                }
                cam->gate_from = gate_a;
                race_cams[i]->gate_to = gate_b;
            }
        }
    }
}

// FUNCTION: GAME 0x54dc50
bool C_circuit::SaveBestTimes(int stream)
{
    uint count = best_times.size();
    if (dtaWrite(stream, &count, sizeof(count)) != sizeof(count))
        return false;
    for (uint i = 0; i < count; i++)
    {
        C_best_time *best_time = best_times[i];
        if (dtaWrite(stream, best_time, sizeof(best_time->name)) != sizeof(best_time->name))
            return false;
        if (dtaWrite(stream, &best_time->name_index, sizeof(best_time->name_index)) != sizeof(best_time->name_index))
            return false;
        if (dtaWrite(stream, &best_time->time, sizeof(best_time->time)) != sizeof(best_time->time))
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x54dce0
bool C_circuit::LoadBestTimes(int stream)
{
    uint count;
    if (dtaRead(stream, &count, sizeof(count)) != sizeof(count))
        return false;
    for (uint i = 0; i < count; i++)
    {
        C_best_time *best_time = new C_best_time;
        if (dtaRead(stream, best_time, sizeof(best_time->name)) != sizeof(best_time->name))
            return false;
        if (dtaRead(stream, &best_time->name_index, sizeof(best_time->name_index)) != sizeof(best_time->name_index))
            return false;
        if (dtaRead(stream, &best_time->time, sizeof(best_time->time)) != sizeof(best_time->time))
            return false;
        best_times.push_back(best_time);
    }
    return true;
}

// FUNCTION: GAME 0x54df10
C_champ_circuit::C_champ_circuit(C_circuit *circuit, uint unused)
{
    this->circuit = circuit;
    for (int i = 0; i < CHAMP_RACERS; i++)
        final_positions[i] = 0;
    final_positions_set = false;
    lock_state = ER_LOCK_LOCKED;
    laps = 3;
}

// FUNCTION: GAME 0x54df50
C_champ_circuit::~C_champ_circuit()
{
    for (uint i = 0; i < best_times.size(); i++)
        delete best_times[i];
    best_times.clear();
}

// FUNCTION: GAME 0x54dfc0
bool C_champ_circuit::LoadProfile(int stream, uint count)
{
    if (dtaRead(stream, &lock_state, sizeof(lock_state)) != sizeof(lock_state))
        return false;
    if (lock_state == ER_LOCK_PASSED || lock_state == ER_LOCK_OPEN)
    {
        if (dtaRead(stream, final_positions, (count + 1) * sizeof(uint)) != (count + 1) * sizeof(uint))
            return false;
        if (circuit)
            circuit->SetLockState(lock_state);
    }
    return true;
}

// FUNCTION: GAME 0x54e030
bool C_champ_circuit::SaveProfile(int stream, uint count)
{
    if (dtaWrite(stream, &lock_state, sizeof(lock_state)) != sizeof(lock_state))
        return false;
    if (lock_state == ER_LOCK_PASSED || lock_state == ER_LOCK_OPEN)
    {
        if (dtaWrite(stream, final_positions, (count + 1) * sizeof(uint)) != (count + 1) * sizeof(uint))
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x54e090
void C_champ_circuit::SetLockState(int state)
{
    lock_state = state;
    if (state == ER_LOCK_OPEN || (state == ER_LOCK_PASSED && circuit))
        circuit->SetLockState(state);
}

// FUNCTION: GAME 0x54e0b0
void C_champ_circuit::SetFinalPos(uint index, uint position)
{
    if (index < CHAMP_RACERS)
        final_positions[index] = position;
}

// FUNCTION: GAME 0x54e0d0
void C_champ_circuit::FinalPositionsSet()
{
    final_positions_set = true;
    uint place = 0;
    uint i;
    for (i = 0; i < CRacing->GetOpponentCount(); i++)
    {
        C_opponent *opponent = CRacing->GetChampOpponent(i);
        if (!opponent->IsDead() && place <= opponent->GetId())
            place = opponent->GetId() + 1;
    }
    if (!CRacing->GetHumanOpponent().IsDead() && place <= CRacing->GetHumanOpponent().GetId())
        place = CRacing->GetHumanOpponent().GetId() + 1;
    for (i = 0; i < CRacing->GetOpponentCount(); i++)
    {
        C_opponent *opponent = CRacing->GetChampOpponent(i);
        if (!opponent->IsFinished())
        {
            opponent->SetFinished(true);
            CRacing->GetChampOpponent(i)->SetId(place);
            place++;
        }
        opponent = CRacing->GetChampOpponent(i);
        if (opponent->IsDead())
            final_positions[i] = 0;
        else
            final_positions[i] = opponent->GetId();
    }
    if (CRacing->GetHumanOpponent().IsDead())
        final_positions[i] = 0;
    else
        final_positions[i] = CRacing->GetHumanOpponent().GetId();
}

// FUNCTION: GAME 0x54e1d0
C_championship::C_championship(uint name_text)
{
    name_id = name_text;
    lock_state = ER_LOCK_LOCKED;
    difficulty = RACING_DIFFICULTY_EASY;
}

// FUNCTION: GAME 0x54e230
C_championship::~C_championship()
{
    for (uint i = 0; i < circuits.size(); i++)
        delete circuits[i];
    circuits.clear();
    for (uint j = 0; j < opponents.size(); j++)
        delete opponents[j];
    opponents.clear();
}

// FUNCTION: GAME 0x54e360
void C_championship::AddCircuit(C_champ_circuit *circuit)
{
    circuits.push_back(circuit);
}

// FUNCTION: GAME 0x54e510
bool C_championship::LoadProfile(int stream)
{
    if (dtaRead(stream, &lock_state, sizeof(lock_state)) != sizeof(lock_state))
        return false;
    for (uint i = 0; i < circuits.size(); i++)
    {
        if (!circuits[i]->LoadProfile(stream, opponent_count))
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x54e580
bool C_championship::SaveProfile(int stream)
{
    if (dtaWrite(stream, &lock_state, sizeof(lock_state)) != sizeof(lock_state))
        return false;
    for (uint i = 0; i < circuits.size(); i++)
    {
        if (!circuits[i]->SaveProfile(stream, opponent_count))
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x54e5f0
void C_championship::SetOpponents(uint *car_ids, uint *name_indices)
{
    for (uint i = 0; i < opponent_count; i++)
    {
        S_champ_opponent *opponent = new S_champ_opponent;
        opponent->car_id = car_ids[i];
        opponent->name_index = name_indices[i];
        opponents.push_back(opponent);
    }
}

// FUNCTION: GAME 0x54e7f0
void C_racing::FillChampResults()
{
    C_championship *champ = current_champ;
    uint i;
    for (i = 0; i < champ_opponent_count; i++)
    {
        champ->GetResult(i).opponent = champ_opponents[i];
        champ->GetResult(i).points = 0;
        for (uint j = 0; j < champ->GetCircuits().size(); j++)
        {
            C_champ_circuit *champ_circuit = champ->GetCircuits()[j];
            champ->GetResult(i).points += C_opponent::GetRacePoints(champ_circuit->GetFinalPosition(i));
            if (champ_circuit == current_champ_circuit)
                break;
        }
    }
    champ->GetResult(i).opponent = &human_opponent;
    champ->GetResult(i).points = 0;
    for (uint k = 0; k < champ->GetCircuits().size(); k++)
    {
        C_champ_circuit *champ_circuit = champ->GetCircuits()[k];
        champ->GetResult(i).points += C_opponent::GetRacePoints(champ_circuit->GetFinalPosition(i));
        if (champ_circuit == current_champ_circuit)
            break;
    }
    qsort(champ->results, champ_opponent_count + 1, sizeof(S_champ_result), compareChampPoint);
}

// FUNCTION: GAME 0x54e930
C_opponent::C_opponent()
{
    start_lane_length = 1000;
    track_pos = 1.0f / 3.0f;
    car_id = -1;
    strcpy(name, (char *)mafiaLoadSave.GetProfile().name);
    driver_model = DEFAULT_DRIVER_MODEL;
    qtime = 0;
    position = 0;
    lap = 0;
    gate = NULL;
    best_race_record = NULL;
    best_lap_record = NULL;
    lap_start_time = 0;
    finished = false;
    starting = true;
    is_player = false;
    driver = NULL;
    car_model = NULL;
    human_model = NULL;
    car = NULL;
    human = NULL;
    dead = false;
    lap_started = false;
    gate_progress = 0.0f;
    ojed_state = 0;
    ojed_steps = 0;
    ojed_skipped = 0;
    ojed_end_node = 0;
    ojed_route = 0;
    start_frame = NULL;
    ojed_car = NULL;
    recreate_path = false;
    power_coeff = 1.0f;
    unknown_1a4 = 0;
}

// FUNCTION: GAME 0x54ea00
C_opponent::C_opponent(uint index)
{
    car_id = index;
    // STRING: GAME 0x636324
    strcpy(name, "***");
    qtime = 0;
    position = 0;
    lap = 0;
    gate = NULL;
    best_race_record = NULL;
    best_lap_record = NULL;
    lap_start_time = 0;
    finished = false;
    starting = true;
    is_player = false;
    human = NULL;
    driver = NULL;
    car_model = NULL;
    human_model = NULL;
    car = NULL;
    driver_model = DEFAULT_DRIVER_MODEL;
    dead = false;
    lap_started = false;
    gate_progress = 0.0f;
    ojed_state = 0;
    ojed_end_node = 0;
    ojed_route = 0;
    start_frame = NULL;
    ojed_car = NULL;
    recreate_path = false;
    power_coeff = 1.0f;
}

// FUNCTION: GAME 0x54eab0
void C_opponent::GameDone()
{
    car = NULL;
    if (human_model)
    {
        act_mission->GetGame()->DelDriverMan(human_model);
        act_mission->GetGame()->DelFramePlacement(human_model);
        human_model->LinkTo(NULL, 0);
        human_model->Release();
        human_model = NULL;
    }
    if (car_model)
    {
        act_mission->GetGame()->DelFramePlacement(car_model);
        car_model->Release();
        car_model = NULL;
    }
    if (driver)
    {
        delete driver;
        driver = NULL;
    }
    human = NULL;
}

// FUNCTION: GAME 0x54eb40
void C_opponent::GameInit(I3D_animation_set *anim_set, uint index)
{
    ojed_car = NULL;
    ojed_state = 0;
    int delay = rnd(600);
    dead = false;
    lap_started = false;
    unusable_timer = 0;
    lap_start_time = 0;
    best_lap_time = 0;
    race_time = 0;
    best_race_record = 0;
    start_lane_length = delay + (index * 5 + 10) * 10;
    recover_step = 5;
    char start_name[0x34];
    // STRING: GAME 0x636358
    sprintf(start_name, "start%i", index);
    start_frame = act_mission->GetScene()->GetPrimarySector()->FindChildFrame(start_name, ENUMF_ALL);
    C_web_node *a = CRacing->GetCurrentCircuit()->GetLeftPath()[0];
    S_vector2 origin(a->pos.x, a->pos.z);
    C_web_node *b = CRacing->GetCurrentCircuit()->GetRightPath()[0];
    S_vector2 dv(b->GetPos().x - origin.x, b->GetPos().z - origin.y);
    float pz = CRacing->GetCurrentCircuit()->GetLeftPath()[0]->GetPos().z;
    float px = CRacing->GetCurrentCircuit()->GetLeftPath()[0]->GetPos().x;
    S_vector2 p(px, pz);
    S_vector2 d(dv.x, dv.y);
    S_vector2 n(-dv.y, dv.x);
    S_vector2 q(start_frame->GetPos().x, start_frame->GetPos().z);
    S_vector2 hit;
    float t, s;
    if (PrusecikPrimek(p, d, q, n, hit, t, s))
        track_pos = t;
    else
        track_pos = 0.5f;
    // The car model and the driver use the same flag, saved before CreateFrame (0x54ecf4).
    bool human_car = is_player;
    car_model = (I3D_model *)::driver->CreateFrame(FRAME_MODEL);
    uint car_index, level, variant;
    char model_name[0x20];
    mafiaCarDatabase.GetCarParams(car_id, &car_index, &level, &variant);
    mafiaCarDatabase.GetCarModel(car_id, model_name, !human_car);
    // OpenForTakeover keeps vector::erase out of line at the first lookup.
    LS3D_RESULT result;
    if (model_cache.OpenForTakeover(car_model, model_name, 0, NULL, NULL, NULL) != I3D_OK)
    {
        mafiaCarDatabase.GetCarModel(car_id, model_name, false);
        result = model_cache.OpenRaceFallback(car_model, model_name, 0, NULL, NULL, NULL);
    }
    else
        result = I3D_OK;
    if (result == I3D_OK)
    {
        char car_name[0x14];
        // STRING: GAME 0x636348
        sprintf(car_name, "racing_car%u", index);
        car_model->SetName(car_name);
        car_model->SetOn(true);
        car_model->SetPos(start_frame->GetPos());
        start_pos = start_frame->GetPos();
        car_model->SetRot(start_frame->GetRot());
        car = new C_car;
        car->SetDetailFlags(car->detail_flags & ~(VEHDETAIL_BODY_COLLS_EACH_STEP | VEHDETAIL_WHEEL_RAYS));
        car->EnableSounds(true);
        car->SetTrafficCar(false);
        if (car->Init(car_model))
        {
            float back = -car->GetAiPointFront().z;
            car->frame->SetPos(car->frame->GetPos() + car->frame->GetDir() * back);
            car->frame->Update();
            act_mission->GetGame()->AddTemporaryActor(car);
            car->SetActState(ACTSTATE_ACTIVE);
            car->SetActualLevel(level);
            if (!CRacing->IsDamage())
            {
                C_car *race_car = car;
                race_car->unbreakable = CARF_UNBREAKABLE;
            }
            car->CalmVehicle(20);
            car->SetEngineOn(true, false);
            car->SetShowEnergy(1);
        }
        else
        {
            car->Release();
            car = NULL;
            car_model->Release();
            car_model = NULL;
        }
    }
    else
    {
        car_model->Release();
        car_model = NULL;
        car = NULL;
    }
    C_human *person = NULL;
    I3D_model *person_model = (I3D_model *)::driver->CreateFrame(FRAME_MODEL);
    if (human_car)
        person = new C_player;
    const char *person_name = mafiaCarDatabase.GetPlayerModel(driver_model);
    if (model_cache.Open(person_model, person_name, 0, NULL, NULL, NULL) == I3D_OK)
    {
        if (human_car)
        {
            // STRING: GAME 0x636338
            person_model->SetName("racing_player");
            person_model->SetOn(true);
            person_model->SetPos(start_frame->GetPos());
            person_model->SetRot(start_frame->GetRot());
            person_model->Update();
            if (person->Init(person_model))
            {
                person->SetMaxProperty(HUMAN_PROPERTY_ENERGY, 100.0f);
                act_mission->game->AddTemporaryActor(person);
                person->SetActState(ACTSTATE_ACTIVE);
                if (car)
                    person->Intern_UseCar(car, 0);
                human = person;
                human_model = person_model;
            }
            else
            {
                person->Release();
                person_model->Release();
            }
        }
        else
        {
            char driver_name[0x14];
            // STRING: GAME 0x636328
            sprintf(driver_name, "racing_driver%u", index);
            person_model->SetName(driver_name);
            person_model->SetOn(true);
            C_actor::DebustizeFrame(person_model);
            C_actor::NoShadowFrame(person_model);
            if (car)
            {
                person_model->LinkTo(car->frame, 0);
                person_model->SetPos(car->GetVSeats()[0].pos);
                car->SetDriver(true);
                car->SetSeatMass(0, 10.0f);
            }
            S_vector dir(0.0f, 0.0f, 1.0f);
            person_model->SetDir(dir, 0.0f);
            person_model->Update();
            if (anim_set)
            {
                person_model->SetAnimation(anim_set, 0, 1.0f, I3DANIMOP_NONE);
                person_model->Tick(100);
                person_model->StopAnimation(0);
            }
            human_model = person_model;
            act_mission->game->AddDriverMan(person_model, car, 0,
                car->GetSeats().size() && !car->GetSeats()[0].door);
            CreateDriver(true);
            driver->next_node = 0;
        }
    }
    else
    {
        person_model->Release();
        human_model = NULL;
        human = NULL;
    }
}

// The original stores both through an inline setter (the floats pass through the FPU); the name is ours
static inline void SetDriverPower(C_driver *d, float power_a, float power_b)
{
    d->SetPowerCoeff(power_a);
    d->SetHiddenPowerCoeff(power_b);
}

// FUNCTION: GAME 0x54fc00
void C_opponent::CreateDriver(bool at_start)
{
    if (car)
    {
        driver = new C_driver;
        driver->SetCar(car);
        driver->SetEndSpeed(1000.0f);
        // 2: the races'
        driver->SetMode(2);
        float power, hidden_power;
        CRacing->GetPowerCoeffByDifficulty(power, hidden_power);
        SetDriverPower(driver, power, hidden_power);
        CreateDriverPath(at_start);
    }
}

// FUNCTION: GAME 0x54fcd0
void C_opponent::Recover()
{
    if (recover_step != RECOVER_DONE)
        return;
    C_racing *race = CRacing;
    if (race->GetRaceState() == RACE_STATE_RUN && car && !finished)
    {
        C_racing_gate *cur_gate = gate;
        C_web_node *n0 = cur_gate->GetNode();
        S_vector2 a(n0->GetPos().x, n0->GetPos().z);
        S_vector d1 = cur_gate->GetPrev()->GetNode()->GetPos() - n0->GetPos();
        S_vector2 offset(d1.x, d1.z);
        // Both sides use this factor. VC6 keeps it in the FPU for p1, then reloads the float for p2 (0x54fdcd).
        volatile float weight = 1.0f - gate_progress;
        S_vector2 p1;
        p1 = offset * weight + a;
        C_web_node *n1 = cur_gate->GetSideNode();
        S_vector2 b(n1->GetPos().x, n1->GetPos().z);
        const S_vector &d2 = cur_gate->GetPrev()->GetSideNode()->GetPos() - n1->GetPos();
        S_vector2 p2 = S_vector2(d2.x, d2.z) * weight + b;

        C_web_node *prev = race->GetCurrentCircuit()->GetLeftPath()[0];
        uint i = 1;
        for (; i < CRacing->GetCurrentCircuit()->GetLeftPath().size(); i++)
        {
            C_web_node *cur = CRacing->GetCurrentCircuit()->GetLeftPath()[i];
            S_vector2 q(prev->GetPos().x, prev->GetPos().z);
            S_vector2 r(cur->GetPos().x, cur->GetPos().z);
            C_racing_gate *pg = cur_gate->GetPrev();
            S_vector2 s(pg->GetSideNode()->GetPos().x, pg->GetSideNode()->GetPos().z);
            S_vector2 t;
            t.x = pg->GetNode()->GetPos().x - pg->GetSideNode()->GetPos().x;
            t.y = pg->GetNode()->GetPos().z - pg->GetSideNode()->GetPos().z;
            S_vector2 e;
            if (PrusecikUsecek(q, r - q, s, t, e, 0.0f, 1.0f, 0.0f, 1.0f))
                break;
            prev = cur;
        }

        prev = CRacing->GetCurrentCircuit()->GetLeftPath()[i - 1];
        for (; i < CRacing->GetCurrentCircuit()->GetLeftPath().size(); i++)
        {
            C_web_node *cur = CRacing->GetCurrentCircuit()->GetLeftPath()[i];
            S_vector2 q(prev->GetPos().x, prev->GetPos().z);
            S_vector2 r(cur->GetPos().x, cur->GetPos().z);
            S_vector2 hit;
            if (PrusecikUsecek(q, r - q, p1, p2 - p1, hit, 0.0f, 1.0f, -1.0f, 2.0f))
            {
                C_web_node *prev_b = CRacing->GetCurrentCircuit()->GetRightPath()[i - 1];
                C_web_node *cur_b = CRacing->GetCurrentCircuit()->GetRightPath()[i];
                S_vector2 y(prev_b->GetPos().x, prev_b->GetPos().z);
                S_vector2 z(cur_b->GetPos().x, cur_b->GetPos().z);
                S_vector2 hit_b;
                hit_b.Intersection(y, z - y, p1, p2 - p1);
                S_vector2 centre((hit_b.x - hit.x) * 0.5f + hit.x, (hit_b.y - hit.y) * 0.5f + hit.y);
                S_vector pos(centre.x, car->GetPos().y, centre.y);
                S_vector dir;
                dir.x = r.x - q.x;
                dir.z = r.y - q.y;
                dir.y = car->GetDir().y;
                DoRecover(pos, dir);
                if (driver)
                    driver->SetNextNode(i);
                return;
            }
            prev = cur;
        }

        C_web_node *first = CRacing->GetCurrentCircuit()->GetLeftPath()[0];
        S_vector2 q(prev->GetPos().x, prev->GetPos().z);
        // The closing segment takes z from an inlined copy and x from a separate GetPos (0x550460).
        const S_vector first_pos(first->pos.x, first->pos.y, first->pos.z);
        S_vector2 r(first->GetPos().x, first_pos.z);
        S_vector2 hit;
        if (PrusecikUsecek(q, r - q, p1, p2 - p1, hit, 0.0f, 1.0f, -1.0f, 2.0f))
        {
            C_web_node *prev_b = CRacing->GetCurrentCircuit()->GetRightPath()[i - 1];
            C_web_node *first_b = CRacing->GetCurrentCircuit()->GetRightPath()[0];
            S_vector2 y(prev_b->GetPos().x, prev_b->GetPos().z);
            S_vector2 z(first_b->GetPos().x, first_b->GetPos().z);
            S_vector2 hit_b;
            hit_b.Intersection(y, z - y, p1, p2 - p1);
            S_vector2 centre((hit_b.x - hit.x) * 0.5f + hit.x, (hit_b.y - hit.y) * 0.5f + hit.y);
            S_vector pos(centre.x, car->GetPos().y, centre.y);
            S_vector dir;
            dir.x = r.x - q.x;
            dir.z = r.y - q.y;
            dir.y = car->GetDir().y;
            DoRecover(pos, dir);
            if (driver)
                driver->SetNextNode(i);
        }
    }
}

// FUNCTION: GAME 0x550690
void C_opponent::DoRecover(S_vector &pos, S_vector &dir)
{
    if (car)
    {
        car->Deactivate(0);
        car->GetFrame()->SetPos(pos);
        car->GetFrame()->SetDir(dir, 0.0f);
        car->SetPos(pos);
        car->SetDir(dir);
        car->Reset(0.0f, false);
        car->_RepairPosition(false);
        car->locks++;
        car->SetInvisible(true);
        car->SetDynamicCollsOff(true);
        car->SetTransparency(0.2f);
        recover_timer.Set(1000);
        recover_step = 0;
    }
    if (act_mission->GetGame()->GetCamera().GetCar() == car)
        act_mission->GetGame()->GetCamera().SetCar(car);
}

// FUNCTION: GAME 0x5507c0
void C_opponent::TickRecover(uint time)
{
    if (recover_timer.Tick(time))
    {
        if (this == &CRacing->GetHumanOpponent())
            mafiaIndicators.RaceSetStartFlag(recover_step);
        recover_step++;
        if (recover_step == RACE_START_DONE)
        {
            if (car)
            {
                car->SetInvisible(false);
                car->SetDynamicCollsOff(false);
                car->SetTransparency(1.0f);
                car->locks--;
                recover_step = RECOVER_DONE;
            }
        }
        else
        {
            recover_timer.Set(1000);
        }
    }
    float t = (float)(recover_step * 1000 + recover_timer.GetTime()) / 4000.0f;
    float alpha = t * 0.8f + 0.2f;
    if (alpha > 1.0f)
        alpha = 1.0f;
    car->SetTransparency(alpha);
}

#if defined(_MSC_VER) && _MSC_VER == 1200
// Keep the constructor out of Recover. VC6 needs its definition for the inlined vector
// operations in CreateDriverPath.
inline S_vector::S_vector(float x, float y, float z) : x(x), y(y), z(z) {}
#endif

// At 0x550c12 the node loads all three coordinates before the lane subtraction.
static __forceinline S_vector LanePoint(const C_web_node *node)
{
    const float x = node->pos.x;
    const float y = node->pos.y;
    const float z = node->pos.z;
    S_vector result;
    result.x = x;
    result.y = y;
    result.z = z;
    return result;
}

// Fills the driver's path nodes from the circuit's segments and the two way point lists
// FUNCTION: GAME 0x5508f0
void C_opponent::CreateDriverPath(bool at_start)
{
    // The final distance calculation still calls the vector constructor at 0x551511.
    VC6_LIMIT_INLINING(2);
    driver->GetPath().clear();
    uint half = CRacing->GetCurrentCircuit()->GetGates().size() / 2;
    uint index, level, variant;
    mafiaCarDatabase.GetCarParams(car_id, &index, &level, &variant);
    std::vector<C_racing_osegment *> *segs = &CRacing->GetOsegment(GetSegmentIdFromCarIdG(car_id));
    std::vector<C_web_node *> &pa = CRacing->GetCurrentCircuit()->GetLeftPath();
    std::vector<C_web_node *> &pb = CRacing->GetCurrentCircuit()->GetRightPath();

    // Scoping the path locals preserves the order of the three GetCarParams output slots in VC6.
    {
        S_vector last_pos(0.0f, 0.0f, 0.0f);
        int seg_i = 0;
        uint j = 0;
        float total = 0.0f;
        for (uint i = 0; i < pa.size(); i++)
        {
            S_vector prev_pos(0.0f, 0.0f, 0.0f);
            float prev_width = 0.0f;
            bool first = false;
            if (j == 0)
            {
                first = true;
                int p = seg_i - 1;
                if (p < 0)
                    p = segs->size() - 1;
                C_racing_osegment *ps = (*segs)[p];
                prev_pos = ps->GetPos(ps->GetCount() - 1);
                prev_width = ps->GetWidth(ps->GetCount() - 1);
            }
            C_racing_osegment *seg = (*segs)[seg_i];
            float cur_width = seg->GetWidth(j);
            S_vector cur_pos = seg->GetPos(j);
            j++;
            if (j == seg->GetCount() - 1)
            {
                j = 0;
                seg_i++;
            }
            if (first)
            {
                cur_pos = (prev_pos - cur_pos) * 0.5f + cur_pos;
                cur_width = (prev_width - cur_width) * 0.5f + cur_width;
            }
            S_car_node node;
            memset(&node, 0, sizeof(node));
            if (at_start && i == 0)
            {
                node.pos[0] = pa[i]->GetPos() + track_pos * (LanePoint(pb[i]) - pa[i]->GetPos());
                node.pos[0].y = cur_pos.y;
            }
            else if (at_start && i == pa.size() - 1)
            {
                node.pos[0] = LanePoint(pa[i]) + track_pos * (LanePoint(pb[i]) - pa[i]->GetPos());
                node.pos[0].y = cur_pos.y;
            }
            else if (lap <= 1 && gate->GetNumber() < half && (float)(uint)start_lane_length > total)
            {
                node.pos[0] = LanePoint(pa[i]) + track_pos * (LanePoint(pb[i]) - pa[i]->GetPos());
                node.pos[0].y = cur_pos.y;
                total += (node.pos[0] - last_pos).Magnitude2();
            }
            else if (lap <= 1 && gate->GetNumber() < half && (float)(uint)(start_lane_length + 500) > total)
            {
                float k = (total - (float)(uint)start_lane_length) / 500.0f;
                S_vector mid = LanePoint(pa[i]) + track_pos * (pb[i]->GetPos() - pa[i]->GetPos());
                node.pos[0] = (cur_pos - mid) * k + mid;
                node.pos[0].y = cur_pos.y;
                total += (node.pos[0] - last_pos).Magnitude2();
            }
            else
            {
                node.pos[0] = cur_pos;
            }
            node.speed = cur_width;
            if (i != 0)
                node.distance[0] = (last_pos - node.pos[0]).Magnitude();
            last_pos = node.pos[0];
            if (pa.size() > i)
                node.pos[1] = pa[i]->GetPos();
            if (pb.size() > i)
                node.pos[2] = pb[i]->GetPos();
            node.cur_lane = 0;
            node.num_lanes = 1;
            node.num_type2 = 1;
            node.reach_radius = 3.0f;
            node.priority = false;
            driver->GetPath().push_back(node);
        }
        driver->GetPath()[0].distance[0] = (last_pos - driver->GetPath()[0].pos[0]).Magnitude();
    }
    if (driver->GetNextNode() == driver->GetPath().size())
        driver->SetNextNode(0);
}

// FUNCTION: GAME 0x5515e0
void C_racing::SetRCamIndex(uint index)
{
    if (index >= opponent_count)
        rcam_index = 0;
    else
        rcam_index = index;
    if (opponents[rcam_index]->IsDead())
        rcam_timer.Set(1000);
    else
        rcam_timer.Set(10000);
    act_mission->GetGame()->GetCamera().SetCar(opponents[rcam_index]->GetCar());
    act_mission->GetGame()->GetCamera().SetMode(CAMERA_C_RACING, true);
}

// FUNCTION: GAME 0x551670
uint C_opponent::GetRacePoints()
{
    if (!dead)
    {
        switch (id)
        {
        case 1: return 10;
        case 2: return 8;
        case 3: return 7;
        case 4: return 5;
        case 5: return 4;
        case 6: return 3;
        case 7: return 2;
        case 8: return 1;
        }
    }
    return 0;
}

// FUNCTION: GAME 0x5516e0
uint C_opponent::GetRacePoints(uint place)
{
    switch (place)
    {
    case 1: return 10;
    case 2: return 8;
    case 3: return 7;
    case 4: return 5;
    case 5: return 4;
    case 6: return 3;
    case 7: return 2;
    case 8: return 1;
    }
    return 0;
}

// FUNCTION: GAME 0x551750
void C_opponent::SetDeath(bool dead)
{
    if (!finished)
    {
        this->dead = dead;
        if (dead)
        {
            finished = true;
            int i;
            for (i = CRacing->GetRacerCount(); i--;)
            {
                C_opponent *o = CRacing->GetOpponents()[i];
                if (!o->dead || o == this)
                    break;
            }
            uint place = i + 1;
            id = place;
            qsort(CRacing->GetOpponents(), CRacing->GetRacerCount(), sizeof(C_opponent *), comparePos);
            char text[40];
            // STRING: GAME 0x636360
            sprintf(text, "%u %s %s", place, name, textDatabase.GetText(RACING_TEXT_DNF));
            if (!CRacing->GetHumanOpponent().finished)
                mafiaIndicators.RaceFlashText(text, 2.0f);
            race_time = 0;
        }
    }
}

// FUNCTION: GAME 0x551830
C_racing::C_racing()
{
    damage = true;
    LoadCircuits();
    LoadChamps();
    if (!LoadBestTimes())
        SaveBestTimes();
    if (champs.size() > 0)
    {
        champs[0]->SetLockState(1);
        if (champs[0]->GetCircuits().size() > 0)
            champs[0]->GetCircuits()[0]->SetLockState(1);
    }
    for (int i = 0; i < MAX_OPPONENTS; i++)
    {
        champ_opponents[i] = NULL;
        opponents[i] = NULL;
    }
    unknown_288 = 0;
    champ_opponent_count = 0;
    opponent_count = 0;
    num_opponents = 0;
    race_mode = 0;
    mirror = true;
    laps = 3;
    saved_laps = 3;
    current_champ = NULL;
    current_circuit = NULL;
    current_champ_circuit = NULL;
    difficulty = RACING_DIFFICULTY_NORMAL;
    if (!LoadChampsProfile())
        SaveChampsProfile();
    race_time = 0;
    pause_time = 0;
    mirror = false;
    repeat_race = false;
    replay = false;
    if (champs[0]->GetCircuits().size() > 0 && circuits.size() > 0)
        SetCurrentCircuit(champs[0]->GetCircuits()[0]->GetCircuit());
    mission_race = false;
    damage_asked = false;
    human_opponent.SetDriverModel(DEFAULT_DRIVER_MODEL);
    keep_best_segments = false;
}

// FUNCTION: GAME 0x551a70
C_racing::~C_racing()
{
    for (uint i = 0; i < circuits.size(); i++)
        delete circuits[i];
    circuits.clear();
    for (uint j = 0; j < champs.size(); j++)
        delete champs[j];
    champs.clear();
    ClearOpponents();
}

// One record of tables\circuits.def, 0x88 bytes: the circuit's names and what its constructor and LoadCircuits keep
struct S_circuit_def
{
    char name[0x20];                    // 0x0, the circuit's title ("Central Island")
    char mission_name[0x20];            // 0x20, the mission's folder ("trat01")
    int racer_count;                    // 0x40, 7 in all of them
    uint unknown_44;                    // 0x44, 0 in all of them, nothing reads it
    uint fast_times[8];                 // 0x48, times in ms, one for each car class (the names are guesses)
    uint slow_times[8];                 // 0x68, the same, longer ones
};

// FUNCTION: GAME 0x551bb0
bool C_racing::LoadCircuits()
{
    char *buffer;
    uint size;
    int count = 0;
    // STRING: GAME 0x63636c
    int file = dtaOpen("tables\\circuits.def", false);
    if (file < 0)
        size = -1;
    else
    {
        size = dtaSeek(file, 0, SEEK_END);
        dtaSeek(file, 0, SEEK_SET);
        buffer = new char[size];
        dtaRead(file, buffer, size);
        dtaClose(file);
        count = size / sizeof(S_circuit_def);
    }
    // The original's slip: buffer is unset when the file is missing, and deleted then
    if (size != count * sizeof(S_circuit_def))
    {
        delete[] buffer;
        return false;
    }
    S_circuit_def *def = (S_circuit_def *)buffer;
    for (int i = 0; i < count; i++, def++)
    {
        C_circuit *circuit = new C_circuit(def->name, def->mission_name, def->fast_times, def->slow_times);
        circuit->SetRacerCount(def->racer_count);
        circuits.push_back(circuit);
    }
    delete[] buffer;
    return true;
}

// One record of tables\championship.def, 0xb8 bytes
struct S_champ_def
{
    uint name_text;                     // 0x0, the championship's name in the textdb ("Classic Designs")
    uint count;                         // 0x4, the opponents' count
    uint difficulty;                    // 0x8
    uint car_classes;                   // 0xc, the car classes the championship allows (one bit each)
    uint bonus_car;                     // 0x10, the car the winner gets
    uint circuit_count;                 // 0x14
    uint circuits[10];                  // 0x18, the circuits' numbers
    uint laps[10];                      // 0x40
    uint opponent_cars[10];             // 0x68, the opponents' cars' ids
    uint opponent_names[10];            // 0x90, the indices of their names (FillOpponentNameModel's)
};

// FUNCTION: GAME 0x551e30
bool C_racing::LoadChamps()
{
    char *buffer;
    uint size;
    int count = 0;
    // STRING: GAME 0x636380
    int file = dtaOpen("tables\\championship.def", false);
    if (file < 0)
        size = -1;
    else
    {
        size = dtaSeek(file, 0, SEEK_END);
        dtaSeek(file, 0, SEEK_SET);
        buffer = new char[size];
        dtaRead(file, buffer, size);
        dtaClose(file);
        count = size / sizeof(S_champ_def);
    }
    // The original's slip, as in LoadCircuits: buffer is unset when the file is missing
    if (size != count * sizeof(S_champ_def))
    {
        delete[] buffer;
        return false;
    }
    S_champ_def *defs = (S_champ_def *)buffer;
    for (int i = 0; i < count; i++)
    {
        C_championship *champ = new C_championship(defs[i].name_text);
        champ->SetOpponentCount(defs[i].count);
        champ->SetOpponents(defs[i].opponent_cars, defs[i].opponent_names);
        champ->SetCarClasses(defs[i].car_classes);
        champ->SetBonusCar(defs[i].bonus_car);
        champ->SetDifficulty(defs[i].difficulty);
        for (uint j = 0; j < defs[i].circuit_count; j++)
        {
            C_circuit *circuit = GetCircuit(defs[i].circuits[j]);
            if (circuit)
            {
                C_champ_circuit *champ_circuit = new C_champ_circuit(circuit, defs[i].count);
                champ_circuit->SetLaps(defs[i].laps[j]);
                champ->AddCircuit(champ_circuit);
            }
        }
        champs.push_back(champ);
    }
    delete[] buffer;
    return true;
}

// FUNCTION: GAME 0x552160
C_circuit *C_racing::GetCircuit(uint index)
{
    if (index >= circuits.size())
        return NULL;
    return circuits[index];
}

// FUNCTION: GAME 0x552190
C_circuit *C_racing::GetCurrentCircuit()
{
    return current_circuit;
}

// FUNCTION: GAME 0x5521a0
void C_racing::SetCurrentChamp(C_championship *champ)
{
    current_champ = champ;
    difficulty = champ->GetDifficulty();
    ClearOpponents();
    for (uint i = 0; i < champ->GetOpponentCount(); i++)
        AddOpponent(current_champ->GetOpponents()[i]->car_id, current_champ->GetOpponents()[i]->name_index);
    human_opponent.SetCarId(-1);
}

// FUNCTION: GAME 0x552200
void C_racing::SetCurrentChampCircuit(C_champ_circuit *circuit)
{
    current_champ_circuit = circuit;
    laps = circuit->GetLaps();
    current_circuit = circuit->GetCircuit();
    for (uint i = 0; i < champ_opponent_count; i++)
        champ_opponents[i]->SetId(0);
    human_opponent.SetId(0);
    human_opponent.SetQtime(-1);
    FillChampResults();
    circuit->SetFinalPositionsSet(false);
}

// FUNCTION: GAME 0x552260
void C_racing::AddOpponents(uint *car_ids, uint count)
{
    champ_opponent_count = 0;
    for (uint i = 0; i < count; i++)
    {
        if (car_ids[i])
        {
            uint n = champ_opponent_count;
            if (champ_opponents[n])
                delete champ_opponents[n];
            C_opponent *opponent = new C_opponent(car_ids[i]);
            FillOpponentNameModel(opponent, -1);
            champ_opponents[n] = opponent;
            champ_opponent_count++;
        }
    }
}

// FUNCTION: GAME 0x5522f0
void C_racing::AddOpponent(uint car_id, uint name_index)
{
    uint n = champ_opponent_count;
    if (champ_opponents[n])
        delete champ_opponents[n];
    C_opponent *o = new C_opponent(car_id);
    FillOpponentNameModel(o, name_index);
    champ_opponents[n] = o;
    champ_opponent_count++;
}

// FUNCTION: GAME 0x552360
void C_racing::GenerateOpponents(uint count)
{
    C_opponent **race_cars = champ_opponents;
    uint i, color;
    mafiaCarDatabase.LoadDetails();
    if (count == -1)
    {
        if (!current_circuit)
            return;
        count = current_circuit->GetRacerCount();
    }
    if (human_opponent.car_id == -1 || !human_opponent.car_id)
        goto unload_details;
    {
        std::vector<uint> list;
        std::vector<uint> cars;
        champ_opponent_count = 0;
        if (mafiaCarDatabase.GetCarDetails(human_opponent.car_id)->carcyclopedia_mask != 0x2000000)
            cars.push_back(human_opponent.car_id);
        else
        {
            uint car_class = mafiaCarDatabase.GetCarClass(human_opponent.car_id);
            uint mask = car_class;
            for (i = 0; i < 0x20; i++)
            {
                if (car_class & (1u << i))
                {
                    mask = 1u << i;
                    break;
                }
            }
            mafiaCarDatabase.GetCarsByClass(mask, &list, NULL);
            bool any;
            color = 0;
            do
            {
                any = false;
                for (i = 0; i < list.size(); i++)
                {
                    if (color > mafiaCarDatabase.GetCarMaxColor(list[i]))
                        continue;
                    any = true;
                    cars.push_back(mafiaCarDatabase.GetIDByParams(list[i], 0, color));
                }
                color++;
            } while (any);
        }
        for (i = 0; i < count; i++)
        {
            if (race_cars[i])
                delete race_cars[i];
            uint car = cars[i % cars.size()];
            if (mission_race && i == 0)
                car = MISSION_RACE_CAR;
            else if (!car)
                continue;
            C_opponent *opponent = new C_opponent(car);
            if (mission_race && i == 0)
                FillOpponentNameModel(opponent, i);
            else
                FillOpponentNameModel(opponent, -1);
            race_cars[i] = opponent;
            champ_opponent_count++;
        }
    }
unload_details:
    mafiaCarDatabase.UnloadDetails();
}

// FUNCTION: GAME 0x5525d0
void C_racing::ClearOpponents()
{
    for (int i = 0; i < MAX_OPPONENTS; i++)
    {
        if (champ_opponents[i])
        {
            delete champ_opponents[i];
            champ_opponents[i] = NULL;
        }
    }
    champ_opponent_count = 0;
    opponent_count = 0;
    num_opponents = 0;
}

// FUNCTION: GAME 0x552620
uint C_racing::GetOpponentCount()
{
    return champ_opponent_count;
}

// FUNCTION: GAME 0x552630
uint C_racing::FillOpponentNameModel(C_opponent *opponent, uint index)
{
    const char *names[OPPONENT_NAMES];
    uint models[OPPONENT_NAMES];
    float speeds[OPPONENT_NAMES];
    // STRING: GAME 0x636454
    names[0] = "Martin Lichtenberg";
    models[0] = 0x3d;
    speeds[0] = 1.05f;
    // STRING: GAME 0x636444
    names[1] = "Mark Greenway";
    models[1] = 0x3b;
    speeds[1] = 1.04f;
    // STRING: GAME 0x636434
    names[2] = "David Vincent";
    models[2] = 0x3c;
    speeds[2] = 1.03f;
    // STRING: GAME 0x636424
    names[3] = "Peter T\344gtgren";
    models[3] = 0x3d;
    speeds[3] = 1.02f;
    // STRING: GAME 0x636418
    names[4] = "Bill Steer";
    models[4] = 0x3a;
    speeds[4] = 1.01f;
    // STRING: GAME 0x636408
    names[5] = "Chris Barnes";
    models[5] = 0x39;
    speeds[5] = 1.0f;
    // STRING: GAME 0x6363f8
    names[6] = "Kirk Windstein";
    models[6] = 0x3b;
    speeds[6] = 1.0f;
    // STRING: GAME 0x6363e8
    names[7] = "Thomas Warrior";
    models[7] = 0x3c;
    speeds[7] = 1.0f;
    // STRING: GAME 0x6363d8
    names[8] = "Page Hamilton";
    models[8] = 0x3d;
    speeds[8] = 0.99f;
    // STRING: GAME 0x6363cc
    names[9] = "Mick Harris";
    models[9] = 0x3a;
    speeds[9] = 0.98f;
    // STRING: GAME 0x6363c0
    names[10] = "Will Rahmer";
    models[10] = 0x39;
    speeds[10] = 0.97f;
    // STRING: GAME 0x6363b4
    names[11] = "Ron Royce";
    models[11] = 0x3b;
    speeds[11] = 0.96f;
    // STRING: GAME 0x6363a4
    names[12] = "Georgio Popino";
    models[12] = 0x3c;
    speeds[12] = 1.05f;
    // STRING: GAME 0x636398
    names[13] = "John Perez";
    models[13] = 0x3d;
    speeds[13] = 0.95f;
    uint i = rnd(OPPONENT_NAMES);
    if (index == -1)
    {
        bool restart;
        do
        {
            restart = false;
            for (uint j = 0; j < champ_opponent_count; j++)
            {
                if (champ_opponents[j] && !strncmp(champ_opponents[j]->GetName(), names[i], 14))
                {
                    i++;
                    if (i == OPPONENT_NAMES)
                        i = 0;
                    restart = true;
                    break;
                }
            }
        } while (restart);
    }
    else
        i = index;
    strncpy(opponent->GetName(), names[i], 30);
    opponent->SetDriverModel(models[i]);
    opponent->power_coeff = speeds[i];
    return i;
}

// FUNCTION: GAME 0x552830
void C_racing::PlaceCars()
{
    I3D_animation_set *anim_set = NULL;
    int index = GetAnimIndex(ANIM_AUTO_RIDIC_STATIV);
    if (index > -1)
        anim_cache.Create(_anim_info_[index].name, &anim_set, NULL, NULL);
    index = GetAnimIndex(ANIM_AUTO_RIDIC_STATIV);
    if (index > -1)
        anim_cache.Create(_anim_info_[index].name, &anim_set, NULL, NULL);
    for (uint i = 0; i < opponent_count; i++)
        opponents[i]->GameInit(anim_set, i);
    if (anim_set)
        anim_set->Release();
}

// FUNCTION: GAME 0x5528e0
void C_racing::InitRacers()
{
    opponent_count = 1;
    num_opponents = 1;
    opponents[0] = &human_opponent;
    human_opponent.SetPlayer(true);
    human_opponent.SetFinished(false);
    human_opponent.SetDeath(false);
    if (race_mode == RACE_MODE_RACE || race_mode == RACE_MODE_QUALIFYING)
        num_opponents = champ_opponent_count + 1;
    if (race_mode == RACE_MODE_RACE)
    {
        opponent_count = champ_opponent_count + 1;
        for (uint i = 0; i < champ_opponent_count; i++)
        {
            opponents[i + 1] = champ_opponents[i];
            opponents[i + 1]->SetFinished(false);
            opponents[i + 1]->SetDeath(false);
            if (mission_race)
                opponents[i + 1]->SetQtime(i);
        }
        if (mission_race)
            human_opponent.SetQtime(5);
        qsort(opponents, opponent_count, sizeof(C_opponent *), compareQtime);
    }
    else
        human_opponent.SetQtime(-1);
    C_racing_gate *gate = current_circuit->GetFirstGate();
    for (uint i = 0; i < opponent_count; i++)
    {
        opponents[i]->SetLap(0);
        opponents[i]->SetPosition(i + 1);
        opponents[i]->SetGate(gate);
        opponents[i]->best_lap_record = 0;
        opponents[i]->SetBestRaceRecord(NULL);
        opponents[i]->SetFinished(false);
        opponents[i]->SetStarting(true);
        opponents[i]->SetLapStartTime(0);
        opponents[i]->best_lap_record = 0;
        opponents[i]->SetRaceTime(0);
        opponents[i]->SetId(0);
    }
    wrong_way_time = 0;
}

// FUNCTION: GAME 0x552a20
int __cdecl compareQtime(const void *a, const void *b)
{
    if (!a || !b)
        return 0;
    C_opponent *x = *(C_opponent **)a;
    if (x->IsDead() && (*(C_opponent **)b)->IsDead())
        return 0;
    if (x->IsDead())
        return 1;
    C_opponent *y = *(C_opponent **)b;
    if (y->IsDead())
        return -1;
    int xt = x->GetQtime();
    int yt = y->GetQtime();
    if (xt == -1)
        return yt != -1;
    if (yt == -1)
        return -1;
    return xt - yt;
}

// FUNCTION: GAME 0x552a80
int __cdecl compareChampPoint(const void *a, const void *b)
{
    S_champ_result *x = (S_champ_result *)a;
    S_champ_result *y = (S_champ_result *)b;
    if (!x || !y)
        return 0;
    return y->points - x->points;
}

// FUNCTION: GAME 0x552aa0
int __cdecl comparePos(const void *a, const void *b)
{
    if (!a || !b)
        return 0;
    C_opponent *x = *(C_opponent **)a;
    C_opponent *y = *(C_opponent **)b;
    if (x->IsDead() && y->IsDead())
        return x->GetId() - y->GetId();
    if (x->IsDead())
        return 1;
    if (y->IsDead())
        return -1;
    int py = y->GetLap();
    int px = x->GetLap();
    if (px != py)
        return py - px;
    if (!y->IsStarting() && x->IsStarting())
        return 1;
    if (y->IsStarting() && !x->IsStarting())
        return -1;
    uint gy = y->GetGate()->GetNumber();
    uint gx = x->GetGate()->GetNumber();
    if (gx != gy)
    {
        if (gy == 0 && !y->IsStarting())
            return 1;
        if (gx == 0 && !x->IsStarting())
            return -1;
        return gy - gx;
    }
    if (x->GetGateProgress() - y->GetGateProgress() < 0.0f)
        return 1;
    else
        return -1;
}

// FUNCTION: GAME 0x552b80
bool C_racing::LoadChampsProfile()
{
    char name[0x28];
    // STRING: GAME 0x636468
    sprintf(name, "savegame\\mr%03u.sav", mafiaLoadSave.GetProfile().number);
    int file = dtaOpen(name, false);
    if (file == DTA_INVALID_HANDLE)
        return false;
    for (uint i = 0; i < champs.size(); i++)
    {
        if (!champs[i]->LoadProfile(file))
        {
            dtaClose(file);
            return false;
        }
    }
    dtaClose(file);
    return true;
}

// FUNCTION: GAME 0x552c10
bool C_racing::SaveChampsProfile()
{
    char name[0x28];
    sprintf(name, "savegame\\mr%03u.sav", mafiaLoadSave.GetProfile().number);
    int file = dtaOpenWrite(name, DTA_CREATE_FILE);
    if (file == DTA_INVALID_HANDLE)
        return false;
    for (uint i = 0; i < champs.size(); i++)
    {
        if (!champs[i]->SaveProfile(file))
        {
            dtaClose(file);
            return false;
        }
    }
    dtaClose(file);
    return true;
}

// FUNCTION: GAME 0x552ca0
bool C_racing::LoadBestTimes()
{
    // STRING: GAME 0x636494
    int file = dtaOpen("savegame\\mrtimes.sav", false);
    if (file == DTA_INVALID_HANDLE)
        return false;
    for (uint i = 0; i < circuits.size(); i++)
    {
        if (!circuits[i]->LoadBestTimes(file))
        {
            dtaClose(file);
            return false;
        }
    }
    dtaClose(file);
    // STRING: GAME 0x63647c
    file = dtaOpen("savegame\\mrtimesch.sav", false);
    if (file == DTA_INVALID_HANDLE)
        return false;
    for (uint j = 0; j < champs.size(); j++)
    {
        if (!champs[j]->LoadBestTimes(file))
        {
            dtaClose(file);
            return false;
        }
    }
    dtaClose(file);
    return true;
}

// FUNCTION: GAME 0x552d50
bool C_racing::SaveBestTimes()
{
    int file = dtaOpenWrite("savegame\\mrtimes.sav", DTA_CREATE_FILE);
    if (file == DTA_INVALID_HANDLE)
        return false;
    for (uint i = 0; i < circuits.size(); i++)
    {
        if (!circuits[i]->SaveBestTimes(file))
        {
            dtaClose(file);
            return false;
        }
    }
    dtaClose(file);
    file = dtaOpenWrite("savegame\\mrtimesch.sav", DTA_CREATE_FILE);
    if (file == DTA_INVALID_HANDLE)
        return false;
    for (uint j = 0; j < champs.size(); j++)
    {
        if (!champs[j]->SaveBestTimes(file))
        {
            dtaClose(file);
            return false;
        }
    }
    dtaClose(file);
    return true;
}

// FUNCTION: GAME 0x552e00
bool C_racing::CanRunRace()
{
    if (race_type == RACE_TYPE_SINGLE)
    {
        if (human_opponent.GetCarId() == -1 || !current_circuit)
            return false;
        return champ_opponent_count ? true : false;
    }
    if (race_type == RACE_TYPE_CHAMPIONSHIP)
    {
        if (human_opponent.GetCarId() == -1 || !current_champ_circuit)
            return false;
        return current_champ ? true : false;
    }
    return false;
}

// FUNCTION: GAME 0x552e40
void C_racing::GameInit()
{
    power_timer.Set(2000);
    for (int i = 0; i < PODIUM_PLACES * 2; i++)
    {
        podium_actors[i] = NULL;
        podium_frames[i] = NULL;
    }
    rcam_timer.Set(0);
    act_mission->GetWebPath()->Resize(15000);
    current_circuit->LoadGatesFromScene();
    current_circuit->LoadPaths(CIRCUIT_PATH_A_NODE, &current_circuit->GetLeftPath());
    current_circuit->LoadPaths(CIRCUIT_PATH_B_NODE, &current_circuit->GetRightPath());
    current_circuit->DetermineRaceCams();
    act_mission->GetGame()->GetCamera().InitRaceCameras();
    tick_timer.Set(500);
    race_time = 0;
    start_step = 0;
    race_state = RACE_STATE_START;
    repeat_race = false;
    bonus_car = 0;
    if (!LoadSegments(false))
    {
        ClearSegments();
        CreateSegments();
    }
    current_segment.SetTime(0);
    segment_index = 0;
    point_index = 0;
    InitRacers();
    PlaceCars();
    ActivateRacers();
    current_segment = *osegments[GetSegmentIdFromCarId()][0];
    prev_car_pos = human_opponent.GetCar()->GetPos();
}

// FUNCTION: GAME 0x552f90
void C_racing::GameDone()
{
    SaveSegments();
    current_circuit->ClearGates();
    current_circuit->ClearRaceCams();
    human_opponent.GameDone();
    for (uint i = 0; i < champ_opponent_count; i++)
        champ_opponents[i]->GameDone();
    for (int k = 0; k < RACING_SEGMENT_IDS; k++)
    {
        for (uint j = 0; j < osegments[k].size(); j++)
            delete osegments[k][j];
        osegments[k].clear();
    }
    current_circuit->ClearPaths();
}

// FUNCTION: GAME 0x553040
void C_racing::ActivateRacers()
{
    for (uint i = 0; i < opponent_count; i++)
        opponents[i]->SetPosition(i + 1);
    act_mission->GetGame()->SetHuman(human_opponent.GetHuman());
    C_game *game = act_mission->GetGame();
    C_human *player = human_opponent.GetHuman();
    game->SetPlayer(game->camera_human = player);
    game->GetCamera().SetPlayer(player);
    act_mission->GetGame()->GetCamera().SetCar(human_opponent.GetCar());
    human_opponent.GetCar()->RefreshActivePlayer();
    act_mission->GetGame()->GetCamera().SetModeChanged();
    if (current_circuit && current_circuit->GetBestTimes().size() > 0)
        mafiaIndicators.RaceSetBestTime(current_circuit->GetBestTimes()[0]->GetTime());
    else
        mafiaIndicators.RaceSetBestTime(0);
    mafiaIndicators.RaceSetLaps(human_opponent.GetLap() + 1, laps);
    mafiaIndicators.RaceSetPosition(human_opponent.GetPosition(), opponent_count);
    mafiaIndicators.RaceSetTime(race_time);
    mafiaIndicators.RaceSetLapTime(race_time - human_opponent.GetLapStartTime());
    mafiaIndicators.RadarClear();
    mafiaIndicators.RadarSetPlayerCar(human_opponent.GetCar());
    for (uint j = 0; j < opponent_count; j++)
    {
        mafiaIndicators.RadarAddCar(opponents[j]->GetCar(), -1);
        if (opponents[j]->GetCar())
            opponents[j]->GetCar()->locks++;
    }
    if (CRacing && CRacing->GetCurrentCircuit())
    {
        mafiaIndicators.RadarSetLeftEdge(&CRacing->GetCurrentCircuit()->GetLeftPath());
        mafiaIndicators.RadarSetRightEdge(&CRacing->GetCurrentCircuit()->GetRightPath());
    }
    mafiaIndicators.AddFlags(INDF_TACHOMETR | INDF_PLAYER | INDF_RADAR | INDF_RACE);
    mafiaIndicators.RemoveFlags(INDF_CROSSHAIR);
    if (CRacing->IsDamage())
    {
        mafiaIndicators.AddFlags(INDF_CAR_DAMAGE);
        mafiaIndicators.SetCarDamage(0.0f);
    }
    else
        mafiaIndicators.RemoveFlags(INDF_CAR_DAMAGE);
}

// FUNCTION: GAME 0x553240
void C_opponent::PlayDeath()
{
    if (human)
    {
        S_vector v3(0.0f, 0.0f, 0.0f);
        S_vector v2(0.0f, 0.0f, 0.0f);
        S_vector v1(0.0f, 0.0f, 0.0f);
        human->HitInCar(HIT_IN_CAR, v1, v2, v3, human->GetProperty(HUMAN_PROPERTY_ENERGY) + 1.0f, NULL,
            HIT_PART_BODY, NULL);
        uint time, length;
        human->GetAnimMachine().GetActiveAnimTime(time, length);
        human->GetAnimMachine().Tick(length);
        human->GetFrame()->Tick(length);
    }
}

// FUNCTION: GAME 0x553310
void C_opponent::Tick(uint time)
{
    if (car)
        car->SetFuel(car->GetTankSize());
    if (driver)
    {
        TickObjizdecka(time);
        driver->Tick(time);
        if (car && !car->IsCarUsable(1))
        {
            delete driver;
            driver = NULL;
            SetDeath(true);
            PlayDeath();
        }
        if (car)
        {
            if (!car->IsCarUsable(2))
                unusable_timer += time;
            else
                unusable_timer = 0;
            if (unusable_timer > 5000)
            {
                unusable_timer = 0;
                if (!car->GetRendered())
                    car->_RepairPosition(false);
            }
        }
        if (recover_step == RECOVER_DONE)
        {
            if (driver->GetMovingTime() > 15000)
            {
                Recover();
                driver->SetMovingTime(0);
            }
            S_vector p = car->GetPos();
            S_vector d = p - start_pos;
            if (d.x * d.x + d.y * d.y + d.z * d.z > 1.0f)
            {
                start_pos = car->GetPos();
                still_timer = 0;
            }
            else
            {
                still_timer += time;
                if (still_timer > 15000)
                {
                    Recover();
                    still_timer = 0;
                }
            }
        }
    }
    if (recover_step != RECOVER_DONE)
        TickRecover(time);
}

// FUNCTION: GAME 0x5534b0
void C_opponent::TickObjizdecka(uint time)
{
    C_car *blocker = driver->blocking_car;
    if (blocker && blocker->GetType() == ACTOR_CAR)
    {
        if (ojed_car)
        {
            S_vector a = ojed_car->GetPos();
            S_vector b = car->GetPos();
            S_vector d1 = b - a;
            S_vector c = ojed_car->GetPos();
            S_vector e = blocker->GetPos();
            S_vector d2 = e - c;
            if (d2.Magnitude2() <= d1.Magnitude2())
            {
                ojed_car = blocker;
                driver->SetIgnoredTarget(ojed_car);
            }
        }
        else
        {
            ojed_car = blocker;
            driver->SetIgnoredTarget(ojed_car);
        }
    }
    if (driver->GetFlags() & DRIVER_FLAGS_INSERTED_NODE)
        return;
    switch (ojed_state)
    {
    case OJED_NONE:
        if (recreate_path)
        {
            CreateDriverPath(starting);
            recreate_path = false;
        }
        if (driver->GetBlockingCar() && driver->GetBlockingCar()->type == ACTOR_CAR)
        {
            float dist = (car->GetPos() - driver->blocking_car->GetPos()).Magnitude();
            float speed = (car->GetVelocityRef() - driver->blocking_car->GetVelocityRef()).Magnitude();
            if (speed == 0.0f)
                return;
            if (dist / speed < 2.7f)
            {
                if (driver->next_node == driver->path.size())
                    driver->next_node = 0;
                if (driver->next_node == -1)
                    driver->next_node = driver->path.size() - 1;
                ojed_route = driver->next_node;
                ojed_skipped = 0;
                ojed_test_node = driver->next_node;
                Ojed(driver->blocking_car);
                // (GetPos here compares worse than the plain copies)
                S_vector f = car->pos;
                S_vector g = driver->blocking_car->pos;
                S_vector d = g - f;
                ojed_dist_sq = d.Magnitude2();
            }
        }
        break;
    case OJED_BEHIND_LEFT:
    case OJED_BEHIND_RIGHT:
    case OJED_FRONT_LEFT:
    case OJED_FRONT_RIGHT:
    case OJED_LEFT_REAR:
    case OJED_RIGHT_REAR:
    case OJED_LEFT_FRONT:
    case OJED_RIGHT_FRONT:
        driver->path.erase(driver->path.begin() + ojed_route, driver->GetPath().begin() + (ojed_route + 2));
        uint prev = GetPrevDriverRoute(ojed_route);
        driver->GetPath()[ojed_route].distance[0] =
            (driver->GetPath()[ojed_route].pos[0] - driver->GetPath()[prev].pos[0]).Magnitude();
        if (recreate_path)
        {
            CreateDriverPath(starting);
            recreate_path = false;
        }
        if (driver->GetNextNode() > ojed_route + 1)
        {
            EndOjed();
            return;
        }
        driver->SetNextNode(ojed_route);
        if (!driver->GetBlockingCar())
        {
            S_vector a = car->GetPos();
            S_vector b = ojed_car->GetPos();
            S_vector d(b.x - a.x, b.y - a.y, b.z - a.z);
            if (d.Magnitude2() > 16.0f && !ojed_steps && car->GetSpeed() < ojed_car->GetSpeed() * 1.2f)
            {
                EndOjed();
                return;
            }
        }
        Ojed(ojed_car);
        break;
    }
}

// FUNCTION: GAME 0x553b70
void C_opponent::EndOjed()
{
    ojed_state = OJED_NONE;
    ojed_car = NULL;
    driver->SetNextNode(ojed_route);
    driver->SetFollowPath(true);
    driver->SetIgnoredTarget(NULL);
    float best = (driver->GetPath()[driver->GetNextNode()].pos[0] - car->GetAIPos(true)).Magnitude2();
    uint best_node = driver->GetNextNode();
    uint node = GetPrevDriverRoute();
    for (int i = 0; i < ojed_skipped; i++)
    {
        float dist = (driver->GetPath()[node].pos[0] - car->GetAIPos(true)).Magnitude2();
        if (dist < best)
        {
            best = dist;
            best_node = node;
        }
        node = GetPrevDriverRoute(node);
    }
    driver->SetNextNode(best_node);
    uint next = GetNextDriverRoute();
    S_vector dir = driver->GetPath()[driver->GetNextNode()].pos[0] - driver->GetPath()[next].pos[0];
    if (dir.Dot(driver->GetPath()[driver->GetNextNode()].pos[0] - car->GetAIPos(true)) > 0.0f)
        driver->next_node = next;
}

// FUNCTION: GAME 0x553d50
void C_opponent::ObjzTestNodeValidCars(S_car_node &node)
{
    for (uint i = 0; i < C_actor::global_actors.size(); i++)
    {
        C_actor *actor = C_actor::global_actors[i];
        if (actor->GetType() == ACTOR_CAR && car != actor && actor != ojed_car)
        {
            const S_matrix &m = actor->GetFrame()->GetMatrix();
            S_matrix inv = m;
            inv.Inverse(S_matrix(m));
            S_vector p = node.pos[0] * inv;
            I3D_bvolume bvol;
            actor->GetFrame()->GetHRBoundVolume(bvol);
            float margin = car->GetVehicleSize(true).x * 1.2f;
            if (bvol.bbox.min.x - margin < p.x && bvol.bbox.max.x + margin > p.x && bvol.bbox.min.z - margin < p.z &&
                bvol.bbox.max.z + margin > p.z)
            {
                ojed_flags |= ojed_state;
                return;
            }
        }
    }
}

// FUNCTION: GAME 0x553ec0
void C_opponent::ObjzTestNodeValid(S_car_node &node, uint index)
{
    if (!driver)
        return;
    S_vector2 pos(driver->GetPath()[index].pos[0].x, driver->GetPath()[index].pos[0].z);
    S_vector2 rel(node.pos[0].x - driver->GetPath()[index].pos[0].x, node.pos[0].z - driver->GetPath()[index].pos[0].z);
    uint prev = GetPrevDriverRoute(index);
    S_vector a1 = CRacing->GetCurrentCircuit()->GetLeftPath()[index]->GetPos();
    S_vector a2 = CRacing->GetCurrentCircuit()->GetLeftPath()[prev]->GetPos();
    S_vector b1 = CRacing->GetCurrentCircuit()->GetRightPath()[index]->GetPos();
    S_vector b2 = CRacing->GetCurrentCircuit()->GetRightPath()[prev]->GetPos();
    S_vector2 start(a1.x, a1.z);
    S_vector2 dir(a2.x - a1.x, a2.z - a1.z);
    S_vector2 hit;
    if (PrusecikUsecek(pos, rel, start, dir, hit, -0.1f, 1.1f, 0.0f, 1.0f))
        ojed_flags |= ojed_state;
    else
    {
        start.x = b1.x;
        start.y = b1.z;
        dir.x = b2.x - b1.x;
        dir.y = b2.z - b1.z;
        if (PrusecikUsecek(pos, rel, start, dir, hit, -0.1f, 1.1f, 0.0f, 1.0f))
            ojed_flags |= ojed_state;
    }
}

// FUNCTION: GAME 0x554050
void C_opponent::OjedMeZePredu(C_car *other)
{
    S_vector p1, p2, p3, p4;

    float width = max(other->GetSpeed(), driver->GetPath()[ojed_route].speed);
    ojed_car->GetNavigationPoints(car->GetVehicleSize(true).x + 0.3f, p1, p2, p3, p4);
    p1 *= ojed_car->GetFrame()->GetMatrix();
    p2 *= ojed_car->GetFrame()->GetMatrix();
    p3 *= ojed_car->GetFrame()->GetMatrix();
    p4 *= ojed_car->GetFrame()->GetMatrix();
    if ((ojed_flags & OJED_FRONT_LEFT) && (ojed_flags & OJED_FRONT_RIGHT))
    {
        EndOjed();
        return;
    }
    S_vector2 me(car->GetPos().x, car->GetPos().z);
    S_vector2 pos(other->GetPos().x, other->GetPos().z);
    S_vector2 dir(other->GetDir().x, other->GetDir().z);
    if ((me.DistanceToLine(pos, dir) > 0.0f && !(ojed_flags & OJED_FRONT_LEFT)) || (ojed_flags & OJED_FRONT_RIGHT))
    {
        ojed_state = OJED_FRONT_LEFT;
        FillObjzNode(p1, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p3, width, p1, &ojed_node2);
    }
    else
    {
        ojed_state = OJED_FRONT_RIGHT;
        FillObjzNode(p2, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p4, width, p2, &ojed_node2);
    }
}

// FUNCTION: GAME 0x554360
void C_opponent::OjedMeZleva(C_car *other)
{
    S_vector p1, p2, p3, p4;

    float width = max(other->GetSpeed(), driver->GetPath()[ojed_route].speed);
    ojed_car->GetNavigationPoints(car->GetVehicleSize(true).x + 0.3f, p1, p2, p3, p4);
    p1 *= ojed_car->GetFrame()->GetMatrix();
    p2 *= ojed_car->GetFrame()->GetMatrix();
    p3 *= ojed_car->GetFrame()->GetMatrix();
    p4 *= ojed_car->GetFrame()->GetMatrix();
    if ((ojed_flags & OJED_LEFT_REAR) && (ojed_flags & OJED_LEFT_FRONT))
    {
        EndOjed();
        return;
    }
    S_vector2 me(car->GetPos().x, car->GetPos().z);
    S_vector2 pos(other->GetPos().x, other->GetPos().z);
    S_vector2 dir(other->GetDir().z, -other->GetDir().x);
    if ((me.DistanceToLine(pos, dir) < 0.0f && !(ojed_flags & OJED_LEFT_REAR)) || (ojed_flags & OJED_LEFT_FRONT))
    {
        ojed_state = OJED_LEFT_REAR;
        FillObjzNode(p3, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p4, width, p3, &ojed_node2);
    }
    else
    {
        ojed_state = OJED_LEFT_FRONT;
        FillObjzNode(p1, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p2, width, p1, &ojed_node2);
    }
}

// FUNCTION: GAME 0x554680
void C_opponent::OjedMeZprava(C_car *other)
{
    S_vector p1, p2, p3, p4;

    float width = max(other->GetSpeed(), driver->GetPath()[ojed_route].speed);
    ojed_car->GetNavigationPoints(car->GetVehicleSize(true).x + 0.3f, p1, p2, p3, p4);
    p1 *= ojed_car->GetFrame()->GetMatrix();
    p2 *= ojed_car->GetFrame()->GetMatrix();
    p3 *= ojed_car->GetFrame()->GetMatrix();
    p4 *= ojed_car->GetFrame()->GetMatrix();
    if ((ojed_flags & OJED_RIGHT_FRONT) && (ojed_flags & OJED_RIGHT_REAR))
    {
        EndOjed();
        return;
    }
    S_vector2 me(car->GetPos().x, car->GetPos().z);
    S_vector2 pos(other->GetPos().x, other->GetPos().z);
    S_vector2 dir(other->GetDir().z, -other->GetDir().x);
    if ((me.DistanceToLine(pos, dir) > 0.0f && !(ojed_flags & OJED_RIGHT_FRONT)) || (ojed_flags & OJED_RIGHT_REAR))
    {
        ojed_state = OJED_RIGHT_FRONT;
        FillObjzNode(p2, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p1, width, p2, &ojed_node2);
    }
    else
    {
        ojed_state = OJED_RIGHT_REAR;
        FillObjzNode(p4, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p3, width, p4, &ojed_node2);
    }
}

// FUNCTION: GAME 0x5549a0
void C_opponent::OjedMeZeZadu(C_car *other)
{
    S_vector p1, p2, p3, p4;

    float width = max(other->GetSpeed(), driver->GetPath()[ojed_route].speed);
    ojed_car->GetNavigationPoints(car->GetVehicleSize(true).x + 0.3f, p1, p2, p3, p4);
    p1 *= ojed_car->GetFrame()->GetMatrix();
    p2 *= ojed_car->GetFrame()->GetMatrix();
    p3 *= ojed_car->GetFrame()->GetMatrix();
    p4 *= ojed_car->GetFrame()->GetMatrix();
    if ((ojed_flags & OJED_BEHIND_RIGHT) && (ojed_flags & OJED_BEHIND_LEFT))
    {
        EndOjed();
        return;
    }
    S_vector2 me(car->GetPos().x, car->GetPos().z);
    S_vector2 pos(other->GetPos().x, other->GetPos().z);
    S_vector2 dir(other->GetDir().x, other->GetDir().z);
    if ((me.DistanceToLine(pos, dir) < 0.0f && !(ojed_flags & OJED_BEHIND_RIGHT)) || (ojed_flags & OJED_BEHIND_LEFT))
    {
        ojed_state = OJED_BEHIND_RIGHT;
        FillObjzNode(p4, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p2, width, p4, &ojed_node2);
    }
    else
    {
        ojed_state = OJED_BEHIND_LEFT;
        FillObjzNode(p3, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p1, width, p3, &ojed_node2);
    }
}

// Keep the two ground-plane components as arguments so the position reads precede both stores.
static inline void SetOjedDir(S_vector2 &dir, float x, float z)
{
    dir.x = x;
    dir.y = z;
}

// FUNCTION: GAME 0x554cc0
void C_opponent::Ojed(C_car *other)
{
    ojed_flags = 0;
    ojed_car = other;
    // Use v first for the displacement and then for our heading.
    S_vector2 v;
    S_vector2 other_dir;
    do {
        SetOjedDir(v, ojed_car->GetPos().x - car->GetPos().x, ojed_car->GetPos().z - car->GetPos().z);
        SetOjedDir(other_dir, ojed_car->GetDir().x, ojed_car->GetDir().z);
        float angle1 = AngleTo2(other_dir, v);
        if (angle1 < 0.0f)
            angle1 += 2 * PI;
        v.x = car->GetDir().x;
        v.y = car->GetDir().z;
        float angle2 = AngleTo2(other_dir, v);
        if (angle2 < 0.0f)
            angle2 += 2 * PI;

        if (angle1 < PI / 4 || angle1 > PI * 7 / 4)
        {
            if (angle2 > PI * 5 / 4 && angle2 < PI * 7 / 4)
            {
                EndOjed();
                return;
            } else if (angle2 > PI / 4 && angle2 < PI * 3 / 4)
                OjedMeZprava(other);
            else if (angle2 > PI * 5 / 4 && angle2 < PI * 7 / 4)
                OjedMeZleva(other);
            else
                OjedMeZeZadu(other);
        }
        else if (angle1 > PI / 4 && angle1 < PI * 3 / 4)
        {
            if (angle2 < PI / 4 || angle2 > PI * 7 / 4)
                OjedMeZeZadu(other);
            else if (angle2 > PI / 4 && angle2 < PI * 3 / 4)
                OjedMeZprava(other);
            else if (angle2 > PI * 3 / 4 && angle2 < PI * 5 / 4)
                OjedMeZePredu(other);
            else
            {
                EndOjed();
                return;
            }
        }
        else if (angle1 > PI * 3 / 4 && angle1 < PI * 5 / 4)
        {
            if (angle2 < PI / 4 || angle2 > PI * 7 / 4)
            {
                EndOjed();
                return;
            } else if (angle2 > PI / 4 && angle2 < PI * 3 / 4)
                OjedMeZprava(other);
            else if (angle2 > PI * 5 / 4 && angle2 < PI * 7 / 4)
                OjedMeZleva(other);
            else
                OjedMeZePredu(other);
        }
        else
        {
            if (angle2 < PI / 4 || angle2 > PI * 7 / 4)
                OjedMeZeZadu(other);
            else if (angle2 > PI * 3 / 4 && angle2 < PI * 5 / 4)
                OjedMeZePredu(other);
            else if (angle2 > PI / 4 && angle2 < PI * 3 / 4)
            {
                EndOjed();
                return;
            } else
                OjedMeZleva(other);
        }
        if (!ojed_state)
            return;

        // Keep the displacement before the route lookup. VC6 adds the X and Z products before Y in the
        // first projection (0x555200), which can change the sign near a perpendicular segment.
        float dot;
        {
            const S_vector delta = driver->path[driver->next_node].pos[0] - ojed_node2.pos[0];
            const S_car_node *road = &driver->path[0];
            const uint next = GetNextDriverRoute();
            const S_vector &from = road[driver->next_node].pos[0];
            dot = (driver->path[next].pos[0] - from).Dot(delta);
        }
        float node_dist2 = (driver->path[driver->next_node].pos[0] - ojed_node2.pos[0]).Magnitude2();
        float car_dist2 = (driver->path[driver->next_node].pos[0] - car->GetPos()).Magnitude2()
                          - (ojed_car->GetPos() - car->GetPos()).Magnitude2();
        while ((dot < 0.0f || node_dist2 < 64.0f) && car_dist2 < 400.0f)
        {
            driver->next_node = GetNextDriverRoute();
            {
                const S_vector delta = driver->path[driver->next_node].pos[0] - ojed_node2.pos[0];
                const S_car_node *road = &driver->path[0];
                const uint next = GetNextDriverRoute();
                const S_vector &from = road[driver->next_node].pos[0];
                dot = (driver->path[next].pos[0] - from).Dot(delta);
            }
            node_dist2 = (driver->path[driver->next_node].pos[0] - ojed_node2.pos[0]).Magnitude2();
            car_dist2 = (driver->path[driver->next_node].pos[0] - car->GetPos()).Magnitude2()
                        - (ojed_car->GetPos() - car->GetPos()).Magnitude2();
            ojed_skipped++;
        }

        // Each candidate advances independently. As with the driver above, the first test and the loop
        // use separate vector temporaries in VC6.
        uint k = ojed_test_node;
        dot = (driver->path[GetNextDriverRoute(k)].pos[0] - driver->path[k].pos[0])
                  .Dot(driver->path[k].pos[0] - ojed_node2.pos[0]);
        while (dot < 0.0f)
        {
            k = GetNextDriverRoute(k);
            dot = (driver->path[GetNextDriverRoute(k)].pos[0] - driver->path[k].pos[0])
                      .Dot(driver->path[k].pos[0] - ojed_node2.pos[0]);
        }
        uint m = ojed_test_node;
        dot = (driver->path[GetNextDriverRoute(m)].pos[0] - driver->path[m].pos[0])
                  .Dot(driver->path[m].pos[0] - ojed_node1.pos[0]);
        while (dot < 0.0f)
        {
            m = GetNextDriverRoute(m);
            dot = (driver->path[GetNextDriverRoute(m)].pos[0] - driver->path[m].pos[0])
                      .Dot(driver->path[m].pos[0] - ojed_node1.pos[0]);
        }
        ojed_test_node = m;
        ObjzTestNodeValid(ojed_node1, m);
        ObjzTestNodeValid(ojed_node2, k);
        ObjzTestNodeValidCars(ojed_node1);
        ObjzTestNodeValidCars(ojed_node2);
    } while (ojed_flags & ojed_state);

    driver->ignored_target = driver->GetBlockingCar();
    driver->path.insert(driver->path.begin() + driver->next_node, ojed_node2);
    driver->path.insert(driver->path.begin() + driver->next_node, ojed_node1);
    ojed_end_node = driver->next_node + 2;
    driver->follow_path = false;
    ojed_route = driver->next_node;
    driver->path[ojed_end_node].distance[0] =
        (driver->path[ojed_end_node].pos[0] - ojed_node2.pos[0]).Magnitude();
    driver->path[ojed_route].distance[0]
        = (driver->path[GetPrevDriverRoute(ojed_route)].pos[0] - driver->path[ojed_route].pos[0]).Magnitude();

    S_car_node *node = &driver->path[driver->next_node];
    float dist2 = (node->pos[0] - car->GetAIPos(true)).Magnitude2();
    S_vector to_node = driver->path[driver->next_node].pos[0] - car->GetPos();
    ojed_steps = 0;
    const float radius = driver->path[driver->next_node].reach_radius;
    // The reference keeps VC6's temporary and the two initializer names at the end of the file.
    const float &reach2 = radius * radius;
    while (dist2 < reach2 || to_node.Dot(car->GetVelocityRef()) < 0.0f)
    {
        driver->next_node++;
        bool at_end = driver->next_node == driver->path.size();
        if (at_end)
            driver->next_node = 0;
        dist2 = (driver->path[driver->next_node].pos[0] - car->GetAIPos(true)).Magnitude2();
        to_node = driver->path[driver->next_node].pos[0] - car->GetAIPos(true);
        ojed_steps++;
        if (ojed_steps == 2)
            break;
    }
}

// FUNCTION: GAME 0x555c40
void C_opponent::FillObjzNode(S_vector &pos, float speed, S_vector &dir, S_car_node *node)
{
    memset(node, 0, sizeof(S_car_node));
    node->pos[0] = pos;
    node->speed = speed;
    node->distance[0] = (pos - dir).Magnitude();
    node->cur_lane = 0;
    node->num_lanes = 1;
    node->num_type2 = 1;
    node->reach_radius = 0.7f;
    node->priority = true;
}

// FUNCTION: GAME 0x555d00
uint C_opponent::GetNextDriverRoute()
{
    uint result = 0;
    if (driver)
    {
        result = driver->GetNextNode() + 1;
        if (result == driver->GetPath().size())
            result = 0;
    }
    return result;
}

// FUNCTION: GAME 0x555d50
uint C_opponent::GetPrevDriverRoute()
{
    uint result = 0;
    if (driver)
    {
        result = driver->GetNextNode() - 1;
        if (result == -1)
            result = driver->GetPath().size() - 1;
    }
    return result;
}

// FUNCTION: GAME 0x555da0
uint C_opponent::GetNextDriverRoute(uint index)
{
    uint result = index;
    if (driver)
    {
        result = index + 1;
        if (result == driver->GetPath().size())
            result = 0;
    }
    return result;
}

// FUNCTION: GAME 0x555df0
uint C_opponent::GetPrevDriverRoute(uint index)
{
    if (driver)
    {
        index--;
        if (index == -1)
            index = driver->GetPath().size() - 1;
    }
    return index;
}

// FUNCTION: GAME 0x555e40
void C_racing::Tick(uint time)
{
    uint i;

    if (race_mode == RACE_MODE_QUALIFYING)
        human_opponent.Tick(time);
    else
    {
        for (i = 0; i < opponent_count; i++)
            opponents[i]->Tick(time);
    }
    switch (race_state)
    {
    case RACE_STATE_START:
        if (mission_race && !damage_asked)
        {
            GM_Menu::ExecuteMenu(new GM_DamageDifficulty, false, true);
            damage_asked = true;
            for (i = 0; i < num_opponents; i++)
            {
                C_car *car = opponents[i]->GetCar();
                if (car && !CRacing->damage)
                    car->SetUnbreakable(CARF_UNBREAKABLE);
            }
            if (CRacing->damage)
            {
                mafiaIndicators.show_flags |= INDF_CAR_DAMAGE;
                mafiaIndicators.SetCarDamage(0.0f);
            } else
                mafiaIndicators.show_flags &= ~INDF_CAR_DAMAGE;
        }
        if (tick_timer.Tick(time))
        {
            mafiaIndicators.RaceSetStartFlag(start_step);
            start_step++;
            if (start_step == RACE_START_DONE)
            {
                for (i = 0; i < opponent_count; i++)
                {
                    C_car *car = opponents[i]->GetCar();
                    if (car)
                        car->locks--;
                }
                race_state = RACE_STATE_RUN;
                start_time = timeGetTime();
                if (mission_race)
                {
                    if (opponents[0]->GetDriver())
                    {
                        delete opponents[0]->GetDriver();
                        opponents[0]->SetDriver(NULL);
                        act_mission->GetGame()->DelDriverMan(opponents[0]->GetHumanModel());
                        opponents[0]->GetCar()->SetPower(0.0f, true);
                        opponents[0]->GetCar()->SetBrake(0.0f);
                    }
                    opponents[0]->SetDeath(true);
                }
            }
            tick_timer.Set(1000);
        }
        break;
    case RACE_STATE_RUN:
        race_time = timeGetTime() - start_time;
        mafiaIndicators.RaceSetTime(race_time);
        mafiaIndicators.RaceSetLapTime(race_time - human_opponent.GetLapStartTime());
        if (tick_timer.Tick(time))
        {
            tick_timer.Set(500);
            if (race_mode == RACE_MODE_QUALIFYING)
            {
                DoGates(&human_opponent);
                human_opponent.SetPosition(1);
                mafiaIndicators.RaceSetPosition(1, opponent_count);
                if (human_opponent.GetHuman() && !human_opponent.IsDead())
                {
                    if (human_opponent.GetHuman()->GetDead() || human_opponent.GetCar()->GetActState() == ACTSTATE_NONE)
                        human_opponent.SetDeath(true);
                }
            }
            else
            {
                for (i = 0; i < opponent_count; i++)
                    DoGates(opponents[i]);
                qsort(opponents, opponent_count, sizeof(C_opponent *), comparePos);
                for (i = 0; i < opponent_count; i++)
                {
                    opponents[i]->SetPosition(i + 1);
                    if (opponents[i] == &human_opponent)
                        mafiaIndicators.RaceSetPosition(human_opponent.GetPosition(), opponent_count);
                }
                for (i = 0; i < opponent_count; i++)
                {
                    C_opponent *opponent = opponents[i];
                    if (opponent->GetHuman() && !opponent->IsDead() &&
                        (opponent->GetHuman()->GetDead() || opponent->GetCar()->GetActState() == ACTSTATE_NONE) &&
                        !opponent->IsFinished())
                    {
                        opponent->SetDeath(true);
                        i = 0;
                    }
                    opponent = opponents[i];
                    if (opponent->GetDriver() && !opponent->IsDead() &&
                        opponent->GetCar()->GetActState() == ACTSTATE_NONE && !opponent->IsFinished())
                    {
                        opponent->SetDeath(true);
                        i = 0;
                    }
                }
            }
            if ((human_opponent.GetGate()->GetPos() -
                human_opponent.GetCar()->GetPos()).Dot(human_opponent.GetCar()->GetVelocityRef()) < 0.0f)
            {
                if (!wrong_way_time)
                    wrong_way_time = race_time;
            } else
                wrong_way_time = 0;
            if (wrong_way_time && race_time - wrong_way_time > 5000 && !human_opponent.IsFinished())
                mafiaIndicators.show_flags |= INDF_RACE_WRONG;
            else
                mafiaIndicators.show_flags &= ~INDF_RACE_WRONG;
            if (CRacing->damage && human_opponent.GetCar())
                mafiaIndicators.SetCarDamage(1.0f - human_opponent.GetCar()->ShowCarEnergy());
        }
        if (power_timer.Tick(time))
        {
            power_timer.Set(500);
            UpdateDriverPowerC();
        }
        break;
    }
    if (!human_opponent.IsFinished())
    {
        float speed = human_opponent.GetCar()->GetSpeed();
        S_vector movement = prev_car_pos - human_opponent.GetCar()->GetPos();
        TickSegments(time, human_opponent.GetCar()->GetPos(), movement, speed);
    }
    // the original's loop: without it the function compiles worse (PS2 has no such code)
    for (i = 0; i < opponent_count; i++)
        prev_car_pos = human_opponent.GetCar()->GetPos();
    if (rcam_timer.GetPeriod())
    {
        if (rcam_timer.Tick(time))
            CRacing->SetRCamIndex(CRacing->rcam_index + 1);
    }
}

// FUNCTION: GAME 0x5564e0
void C_opponent::Finish(uint place, uint time)
{
    char text[0x28];

    finished = true;
    id = place;
    race_time = time;
    // STRING: GAME 0x6364c0
    sprintf(text, "%u %s", place, name);
    if (CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP && CRacing->GetRaceMode() == RACE_MODE_RACE)
    {
        uint i = 0;
        while (i < CRacing->GetOpponentCount() && CRacing->GetChampOpponent(i) != this)
            i++;
        if (dead)
            CRacing->GetCurrentChampCircuit()->SetFinalPos(i, 0);
        else
            CRacing->GetCurrentChampCircuit()->SetFinalPos(i, place);
        CRacing->FillChampResults();
    }
    if (!CRacing->GetHumanOpponent().finished)
        mafiaIndicators.RaceFlashText(text, 2.0f);
}

// FUNCTION: GAME 0x556590
void C_racing::FlushText(char *text, uint text_id, uint time)
{
    if (text)
    {
        char buffer[0x34];
        // STRING: GAME 0x6364d8
        sprintf(buffer, "%s~%s %d:%02d:%03d", text, textDatabase.GetText(text_id), time / 1000 / 60, time / 1000 % 60, time % 1000);
        if (!CRacing->human_opponent.IsFinished())
            mafiaIndicators.RaceFlashText(buffer, 2.0f);
    }
    else
    {
        char buffer[0x34];
        // STRING: GAME 0x6364c8
        sprintf(buffer, "%s %d:%02d:%03d", textDatabase.GetText(text_id), time / 1000 / 60, time / 1000 % 60, time % 1000);
        if (!CRacing->human_opponent.IsFinished())
            mafiaIndicators.RaceFlashText(buffer, 2.0f);
    }
}

// The lap's time among the circuit's best times; open: the time and this (the new times) swap ebx and ebp
// FUNCTION: GAME 0x556640
bool C_racing::TestBestLap(C_opponent *opponent, uint now)
{
    uint time = now - opponent->GetLapStartTime();
    if (time < opponent->GetBestLapTime() || !opponent->GetBestLapTime())
        opponent->SetBestLapTime(time);
    char *text = NULL;
    if (opponent->GetLap() == laps - 1)
        text = textDatabase.GetText(RACING_TEXT_LAST_LAP);
    std::vector<C_best_time *> &times = GetCurrentCircuit()->GetBestTimes();
    if (times.size() == 0)
    {
        C_best_time *best = new C_best_time(opponent->GetName(), time, opponent->GetCarId());
        times.push_back(best);
        opponent->SetBestLapRecord(best);
        if (opponent == &human_opponent && !opponent->IsFinished())
            FlushText(text, RACING_TEXT_BEST_LAP, best->GetTime());
        mafiaIndicators.RaceSetBestTime(current_circuit->GetBestTimes()[0]->GetTime());
        return true;
    }
    for (std::vector<C_best_time *>::iterator it = times.begin(); it != times.end(); it++)
    {
        if (time < (*it)->GetTime())
        {
            C_best_time *best = new C_best_time(opponent->GetName(), time, opponent->GetCarId());
            if (opponent == &human_opponent)
            {
                if (it == times.begin() && !opponent->IsFinished())
                    FlushText(text, RACING_TEXT_BEST_LAP, best->GetTime());
                else
                    FlushText(text, RACING_TEXT_LAP_TIME, best->GetTime());
            }
            times.insert(it, best);
            if (times.size() > CIRCUIT_BEST_TIMES)
                times.pop_back();
            opponent->SetBestLapRecord(best);
            mafiaIndicators.RaceSetBestTime(current_circuit->GetBestTimes()[0]->GetTime());
            return true;
        }
    }
    if (times.size() < CIRCUIT_BEST_TIMES)
    {
        C_best_time *best = new C_best_time(opponent->GetName(), time, opponent->GetCarId());
        opponent->SetBestLapRecord(best);
        times.push_back(best);
        mafiaIndicators.RaceSetBestTime(current_circuit->GetBestTimes()[0]->GetTime());
        if (opponent == &human_opponent)
            FlushText(text, RACING_TEXT_LAP_TIME, best->GetTime());
        return true;
    }
    if (opponent == &human_opponent && !opponent->IsFinished())
        FlushText(text, RACING_TEXT_LAP_TIME, time);
    return false;
}

// FUNCTION: GAME 0x556960
bool C_racing::TestBestRace(C_opponent *opponent)
{
    std::vector<C_best_time *> &times = current_champ_circuit->GetBestTimes();
    if (times.size() == 0)
    {
        C_best_time *best = new C_best_time(opponent->GetName(), race_time, opponent->GetCarId());
        times.push_back(best);
        opponent->SetBestRaceRecord(best);
        return true;
    }
    for (std::vector<C_best_time *>::iterator it = times.begin(); it != times.end(); it++)
    {
        if (race_time < (*it)->GetTime())
        {
            C_best_time *best = new C_best_time(opponent->name, race_time, opponent->car_id);
            times.insert(it, best);
            if (times.size() > CHAMP_CIRCUIT_BEST_TIMES)
                times.pop_back();
            opponent->SetBestRaceRecord(best);
            return true;
        }
    }
    if (times.size() < CHAMP_CIRCUIT_BEST_TIMES)
    {
        C_best_time *best = new C_best_time(opponent->name, race_time, opponent->car_id);
        times.push_back(best);
        opponent->SetBestRaceRecord(best);
        return true;
    }
    return false;
}





// FUNCTION: GAME 0x556b20
bool C_racing::EndRace()
{
    uint i;

    if (CRacing->opponents[0]->GetCar())
        CRacing->SetRCamIndex(0);
    if (human_opponent.GetCar())
    {
        if (!human_opponent.IsDead())
        {
            human_opponent.CreateDriver(false);
            human_opponent.GetDriver()->next_node = 1;
        }
        ((C_player *)human_opponent.GetHuman())->LockControls(true);
        human_opponent.GetCar()->SetOwner(NULL, 0, 0.0f);
        human_opponent.GetCar()->SetOwner(NULL, 1, 10.0f);
    }
    replay = false;
    SaveBestTimes();
    switch (race_mode)
    {
    case RACE_MODE_PRACTICE:
    {
        const int saved = saved_laps;
        laps = saved;
        repeat_race = false;
        return true;
    }
    case RACE_MODE_QUALIFYING:
        GenerateQualification();
        if (human_opponent.IsDead())
            human_opponent.SetQtime(-1);
        num_opponents = champ_opponent_count + 1;
        qsort(opponents, num_opponents, sizeof(C_opponent *), compareQtime);
        for (i = 0; i < num_opponents; i++)
        {
            opponents[i]->SetPosition(i + 1);
            opponents[i]->SetId(i + 1);
            opponents[i]->SetFinished(true);
        }
        break;
    case RACE_MODE_RACE:
        if (race_type == RACE_TYPE_CHAMPIONSHIP && (uint)human_opponent.GetId() < 4)
        {
            current_champ_circuit->SetLockState(ER_LOCK_PASSED);
            for (i = 0; i < current_champ->GetCircuits().size(); i++)
            {
                const std::vector<C_champ_circuit *> &circuits = current_champ->GetCircuits();
                if (current_champ_circuit == circuits[i])
                {
                    if (i + 1 < circuits.size())
                    {
                        C_champ_circuit *next = current_champ->GetCircuits()[i + 1];
                        const int &lock = next->GetLockState();
                        if (lock)
                            next->SetLockState(ER_LOCK_OPEN);
                    }
                    else
                    {
                        if (current_champ->GetResult(0).opponent == &human_opponent)
                        {
                            uint j;
                            for (j = 0; j < champs.size(); j++)
                            {
                                if (champs[j] != current_champ)
                                    continue;
                                if (j + 1 < champs.size())
                                {
                                    if (champs[j + 1]->GetLockState())
                                        champs[j + 1]->SetLockState(ER_LOCK_OPEN);
                                    if (champs[j + 1]->GetCircuits().size())
                                    {
                                        if (champs[j + 1]->GetCircuits()[0]->GetLockState())
                                            champs[j + 1]->GetCircuits()[0]->SetLockState(ER_LOCK_OPEN);
                                    }
                                }
                                champs[j]->SetLockState(ER_LOCK_PASSED);
                                int reward = champs[j]->GetBonusCar();
                                bonus_car = reward;
                                break;
                            }
                        }
                        break;
                    }
                }
            }
        }
        break;
    }
    GM_Menu *menu = new GM_SingleRaceResults;
    while (menu)
    {
        // The jump at 0x556dff uses the six entries at 0x556f18 through 0x556f2f.
        switch (GM_Menu::ExecuteMenu(menu, true, true))
        {
        case RACEMENU_RESULT_CONTINUE:
        {
            const int saved = saved_laps;
            laps = saved;
            if (race_mode == RACE_MODE_QUALIFYING)
            {
                race_mode = RACE_MODE_RACE;
                repeat_race = true;
                return true;
            }
            if (race_type == RACE_TYPE_SINGLE || race_mode == RACE_MODE_PRACTICE)
            {
                repeat_race = false;
                return true;
            }
            menu = new GM_ChampionshipResults;
            break;
        }
        case RACEMENU_RESULT_RETRY:
            repeat_race = true;
            return true;
        case RACEMENU_RESULT_CHAMP_CONTINUE:
            current_champ_circuit->FinalPositionsSet();
            FillChampResults();
            SaveChampsProfile();
            if (bonus_car && bonus_car != -1)
            {
                mafiaLoadSave.RaceCarsAddWin(bonus_car);
                menu = new GM_BonusCar(bonus_car);
                break;
            }
            repeat_race = false;
            return true;
        case RACEMENU_RESULT_BONUS_CAR:
            repeat_race = false;
            return true;
        default:
            return true;
        }
    }
    return true;
}

// FUNCTION: GAME 0x556f60
void C_racing::SetCurrentCircuit(C_circuit *circuit)
{
    current_circuit = circuit;
    human_opponent.SetQtime(-1);
}

// FUNCTION: GAME 0x556f80
void C_racing::GenerateQualification()
{
    mafiaCarDatabase.LoadDetails();
    for (uint i = 0; i < champ_opponent_count; i++)
    {
        uint time = GetSegmentTotalTime(GetSegmentIdFromCarIdG(champ_opponents[i]->GetCarId()));
        float spread = GetDifficulty2() * .15f;
        spread += rnd() * .15f;
        time = (uint)((spread + .85) * time);
        champ_opponents[i]->SetQtime(time);
        champ_opponents[i]->SetRaceTime(time);
        opponents[i + 1] = champ_opponents[i];
    }
    mafiaCarDatabase.UnloadDetails();
}

// FUNCTION: GAME 0x557030
float C_racing::GetDifficulty2()
{
    switch (difficulty)
    {
    case RACING_DIFFICULTY_VERY_EASY:
        return 0.0f;
    case RACING_DIFFICULTY_EASY:
        return 0.2f;
    case RACING_DIFFICULTY_NORMAL:
        return 0.5f;
    case RACING_DIFFICULTY_HARD:
        return 0.8f;
    case RACING_DIFFICULTY_EXTREME:
        return 1.0f;
    }
    return 1.0f;
}

// FUNCTION: GAME 0x557080
void C_racing::GetPowerCoeffByDifficulty(float &power, float &hidden_power)
{
    switch (difficulty)
    {
    case RACING_DIFFICULTY_VERY_EASY:
        power = 0.6f;
        hidden_power = 0.6f;
        break;
    case RACING_DIFFICULTY_EASY:
        power = 0.8f;
        hidden_power = 0.8f;
        break;
    case RACING_DIFFICULTY_NORMAL:
        power = 1.0f;
        hidden_power = 1.0f;
        break;
    case RACING_DIFFICULTY_HARD:
        power = 1.2f;
        hidden_power = 1.3f;
        break;
    case RACING_DIFFICULTY_EXTREME:
        power = 1.3f;
        hidden_power = 1.4f;
        break;
    }
}

// FUNCTION: GAME 0x557120
void C_racing::StartTimer()
{
    pause_time = timeGetTime();
}

// FUNCTION: GAME 0x557140
void C_racing::AddElapsedTime()
{
    pause_time = timeGetTime() - pause_time;
    start_time += pause_time;
}

// FUNCTION: GAME 0x557170
void C_racing::GMenuTogleResultsVisibility()
{
    results_visible = !results_visible;
}

// FUNCTION: GAME 0x557180
bool C_racing::GMenuGetResultsVisibility()
{
    return results_visible;
}

// FUNCTION: GAME 0x557190
uint C_championship::GetResults(C_opponent *opponent)
{
    for (int i = 0; i < CHAMP_RACERS; i++)
    {
        if (results[i].opponent == opponent)
            return results[i].points;
    }
    return 0;
}

// FUNCTION: GAME 0x5571b0
uint C_championship::GetChampionshipPos(C_opponent *opponent)
{
    for (int i = 0; i < CHAMP_RACERS; i++)
    {
        if (results[i].opponent == opponent)
            return i + 1;
    }
    return 0;
}

// FUNCTION: GAME 0x5571d0
void C_racing::LoadReplay(uint size, void *data)
{
    // The data: the laps and the race mode, then the racers' records of 0x24 bytes (the human's first): the car's id,
    // the driver's model (written back below) and 7 more dwords, copied at a byte offset (PS2's memcpys)
    uint count = (size - 8) / 0x24 - 1;
    uint pos = 0;
    memcpy(&laps, (uchar *)data, sizeof(laps));
    memcpy(&race_mode, (uchar *)data + 4, sizeof(race_mode));
    memcpy(&human_opponent.car_id, (uchar *)data + 8, sizeof(human_opponent.car_id));
    memcpy(&human_opponent.driver_model, (uchar *)data + 0xc, sizeof(human_opponent.driver_model));
    ClearOpponents();
    pos += 0x2c;
    for (uint i = 0; i < count; i++)
    {
        uint car;
        memcpy(&car, (uchar *)data + pos, sizeof(car));
        pos += sizeof(car);
        C_opponent *opponent = new C_opponent(car);
        FillOpponentNameModel(opponent, -1);
        champ_opponents[i] = opponent;
        champ_opponent_count++;
        memcpy((uchar *)data + pos, &champ_opponents[i]->driver_model, sizeof(champ_opponents[i]->driver_model));
        pos += 0x20;
    }
}

// FUNCTION: GAME 0x557280
int C_racing::GetCurrentCircuitID()
{
    for (uint i = 0; i < circuits.size(); i++)
    {
        if (circuits[i] == current_circuit)
            return i;
    }
    return -1;
}

// FUNCTION: GAME 0x5572b0
int C_racing::GetCurrentChampID()
{
    for (uint i = 0; i < champs.size(); i++)
    {
        if (champs[i] == current_champ)
            return i;
    }
    return -1;
}

// FUNCTION: GAME 0x5572e0
uint GetSegmentIdFromCarIdG(uint car_id)
{
    return mafiaCarDatabase.GetCar(car_id)->segment_id;
}

// The intersection of two lines, p + t * p_dir and q + s * q_dir; the segments' (below) limits t and s
// FUNCTION: GAME 0x557300
bool PrusecikPrimek(S_vector2 &p, S_vector2 &p_dir, S_vector2 &q, S_vector2 &q_dir, S_vector2 &hit, float &t, float &s)
{
    float cross = p_dir.x * q_dir.y - p_dir.y * q_dir.x;
    if (IsAbsMrgZero(cross))
        return false;
    t = ((p.y - q.y) * q_dir.x - (p.x - q.x) * q_dir.y) / cross;
    hit.x = p.x + p_dir.x * t;
    hit.y = p.y + p_dir.y * t;
    if (q_dir.x != 0.0f)
    {
        s = (hit.x - q.x) / q_dir.x;
        return true;
    }
    if (q_dir.y != 0.0f)
    {
        s = (hit.y - q.y) / q_dir.y;
        return true;
    }
    return false;
}

// The intersection of two segments, p + t * p_dir and q + s * q_dir, with t and s inside the limits
// FUNCTION: GAME 0x5573d0
bool PrusecikUsecek(const S_vector2 &p, const S_vector2 &p_dir, const S_vector2 &q, const S_vector2 &q_dir, S_vector2 &hit,
    float t_min, float t_max, float s_min, float s_max)
{
    float cross = q_dir.y * p_dir.x - q_dir.x * p_dir.y;
    if (IsAbsMrgZero(cross))
        return false;
    float t = ((p.y - q.y) * q_dir.x - (p.x - q.x) * q_dir.y) / cross;
    if (t > t_min && t < t_max)
    {
        hit.x = p.x + p_dir.x * t;
        hit.y = p.y + p_dir.y * t;
        float s;
        if (q_dir.x != 0.0f)
            s = (hit.x - q.x) / q_dir.x;
        else if (q_dir.y != 0.0f)
            s = (hit.y - q.y) / q_dir.y;
        else
            return false;
        if (s > s_min && s < s_max)
            return true;
    }
    return false;
}

// FUNCTION: GAME 0x5574d0
void C_racing::SetDamage(bool damage)
{
    this->damage = damage;
}

// FUNCTION: GAME 0x5574e0
void C_racing::CreatePodium()
{
    uint i;
    int slot, place;
    for (slot = 0, place = 1; slot < PODIUM_PLACES; slot++, place++)
    {
        for (i = 0; i < opponent_count; i++)
        {
            if (opponents[i]->GetId() != place)
                continue;
            podium_frames[slot] = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            const char *name = opponents[i]->GetHumanModel()->GetFileName();
            const char *file = strrchr(name, '\\');
            if (file)
                file++;
            if (model_cache.Open(podium_frames[slot], file, 0, NULL, NULL, NULL) == I3D_OK)
            {
                C_human *human = new C_human;
                C_actor **holder = new C_actor *;
                *holder = human;
                SetFrameActor(podium_frames[slot], holder);
                char buf[0x100];
                // STRING: GAME 0x63652c
                sprintf(buf, "FMVZavod0%i", place);
                podium_frames[slot]->SetName(buf);
                if (human->Init(podium_frames[slot]))
                {
                    act_mission->GetGame()->AddTemporaryActor(human);
                    act_mission->AddActor(human, true);
                    podium_actors[slot] = human;
                }
                else
                {
                    human->Release();
                    podium_frames[slot]->Release();
                    podium_frames[slot] = NULL;
                }
            }
            else
            {
                podium_frames[slot]->Release();
                podium_frames[slot] = NULL;
            }
            break;
        }
    }
    for (slot = PODIUM_PLACES, place = 1; slot < PODIUM_PLACES * 2; slot++, place++)
    {
        for (i = 0; i < opponent_count; i++)
        {
            if (opponents[i]->GetId() != place)
                continue;
            podium_frames[slot] = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            const char *name = opponents[i]->car_model->GetFileName();
            const char *file = strrchr(name, '\\');
            if (file)
                file++;
            if (model_cache.Open(podium_frames[slot], file, 0, NULL, NULL, NULL) == I3D_OK)
            {
                C_car *car = new C_car;
                C_actor **holder = new C_actor *;
                *holder = car;
                SetFrameActor(podium_frames[slot], holder);
                char buf[0x100];
                // STRING: GAME 0x636520
                sprintf(buf, "FMVcar0%i", place);
                podium_frames[slot]->SetName(buf);
                if (car->Init(podium_frames[slot]))
                {
                    act_mission->GetGame()->AddTemporaryActor(car);
                    act_mission->AddActor(car, true);
                    podium_actors[slot] = car;
                }
                else
                {
                    car->Release();
                    podium_frames[slot]->Release();
                    podium_frames[slot] = NULL;
                }
            }
            else
            {
                podium_frames[slot]->Release();
                podium_frames[slot] = NULL;
            }
            break;
        }
    }
}

// FUNCTION: GAME 0x557d00
void C_racing::DeletePodium()
{
    for (int i = 0; i < PODIUM_PLACES * 2; i++)
    {
        if (podium_actors[i])
        {
            act_mission->GetGame()->InvalidateActor(podium_actors[i], false);
            act_mission->GetGame()->InternTempActDel(podium_actors[i]);
            podium_actors[i]->GameDone();
            act_mission->DelActor(podium_actors[i]);
            podium_actors[i] = NULL;
        }
        if (podium_frames[i])
        {
            podium_frames[i]->Release();
            podium_frames[i] = NULL;
        }
    }
}

// FUNCTION: GAME 0x557d70
void C_racing::FakeFinalPositions()
{
    uint place = 0;
    for (uint i = 0; i < opponent_count; i++)
    {
        if (!opponents[i]->IsDead())
        {
            if (place <= opponents[i]->GetId())
                place = opponents[i]->GetId() + 1;
        }
    }
    for (uint j = 0; j < opponent_count; j++)
    {
        if (!opponents[j]->IsFinished())
        {
            opponents[j]->SetFinished(true);
            opponents[j]->SetId(place);
            place++;
        }
    }
}

// FUNCTION: GAME 0x557dd0
int C_racing::TestGate(C_opponent *opponent)
{
    S_vector pos = opponent->GetCar()->GetAIPos(true);
    if (opponent->GetCar())
    {
        C_racing_gate *gate = opponent->GetGate();
        if (InternTestGate(gate, pos, opponent->gate_progress))
            return 0;
        gate = opponent->GetGate();
        if (InternTestGate(gate->GetNext(), pos, opponent->gate_progress))
            return 1;
        gate = opponent->GetGate();
        if (InternTestGate(gate->GetPrev(), pos, opponent->gate_progress))
            return -1;
    }
    return GATE_NOT_FOUND;
}

// FUNCTION: GAME 0x557e80
int C_racing::TestAllGates(C_opponent *opponent)
{
    S_vector pos = opponent->GetCar()->GetAIPos(true);
    for (uint i = 0; i < current_circuit->GetGates().size(); i++)
    {
        C_racing_gate *gate = current_circuit->GetGates()[i];
        if (InternTestGate(gate, pos, opponent->gate_progress))
            return i;
    }
    return -1;
}

// FUNCTION: GAME 0x557f00
bool C_racing::InternTestGate(C_racing_gate *gate, S_vector &pos, float &t)
{
    C_racing_gate *prev = gate->GetPrev();
    C_web_node *prev_to = prev->GetSideNode();
    S_vector2 a(prev_to->GetPos().x, prev_to->GetPos().z);
    C_web_node *from = gate->GetNode();
    S_vector2 b(from->GetPos().x, from->GetPos().z);
    S_vector dir = prev_to->GetPos() - prev->GetNode()->GetPos();
    S_vector2 n1(dir.z, -dir.x);
    float len = n1.Magnitude();
    if (len > MRG_ZERO)
    {
        n1.x /= len;
        n1.y /= len;
    }
    dir = gate->GetSideNode()->GetPos() - from->GetPos();
    S_vector2 n2(-dir.z, dir.x);
    n2.Normalize();
    S_vector2 p(pos.x, pos.z);
    S_vector2 da = p - a;
    float r = n1.Dot(da) / (n1.Dot(da) + n2.Dot(p - b));
    if (r >= 0.0f && r <= 1.0f)
    {
        t = r;
        return true;
    }
    return false;
}

// FUNCTION: GAME 0x558190
void C_racing::DoGates(C_opponent *opponent)
{
    char text[0x34];
    C_racing_gate *gate;
    switch (TestGate(opponent))
    {
    case GATE_NOT_FOUND:
    {
        int index = TestAllGates(opponent);
        if (index != -1)
            opponent->SetGate(current_circuit->GetGates()[index]);
        return;
    }
    case -1:
    {
        C_racing_gate *prev = opponent->GetGate()->GetPrev();
        if (prev == GetCurrentCircuit()->GetFirstGate())
        {
            opponent->lap--;
            if (opponent == &human_opponent)
                mafiaIndicators.RaceSetLaps(human_opponent.GetLap() + 1, laps);
            opponent->SetStarting(false);
            opponent->SetLapStarted(false);
        }
        opponent->SetGate(prev);
        return;
    }
    case 1:
        break;
    default:
        return;
    }

    gate = opponent->GetGate();
    if (gate->GetNumber() == GetCurrentCircuit()->GetGates().size() / 2)
        opponent->SetRecreatePath(true);
    if (opponent->GetGate() == GetCurrentCircuit()->GetFirstGate())
    {
        if (!opponent->IsStarting())
        {
            opponent->lap++;
            if (opponent == &human_opponent)
                mafiaIndicators.RaceSetLaps(human_opponent.GetLap() + 1, laps);
            if (opponent->IsLapStarted())
                TestBestLap(opponent, race_time);
            else
                opponent->SetLapStarted(true);
            if (race_mode == RACE_MODE_QUALIFYING && opponent == &human_opponent)
                opponent->SetQtime(race_time - opponent->GetLapStartTime());
            opponent->SetLapStartTime(race_time);
            if (opponent->GetLap() == laps)
            {
                if (race_mode == RACE_MODE_RACE && race_type == RACE_TYPE_CHAMPIONSHIP)
                    TestBestRace(opponent);
                opponent->Finish(opponent->GetPosition(), race_time);
            }
        }
    }
    for (uint i = 0; i < current_circuit->GetGates().size(); i++)
        current_circuit->GetGates()[i]->SetPassTime(0);
    if (opponent->GetGate()->IsTimed())
    {
        if (opponent->GetGate()->GetPassTime() == 0)
        {
            const uint lap = (opponent->GetGate()->PassTime() = race_time - opponent->GetLapStartTime());
            if (opponent == &human_opponent && !opponent->IsFinished())
            {
                sprintf(text, "%s %d:%02d:%03d", textDatabase.GetText(RACING_TEXT_CHECKPOINT), lap / 1000 / 60, lap / 1000 % 60, lap % 1000);
                if (!CRacing->human_opponent.IsFinished())
                    mafiaIndicators.RaceFlashText(text, 2.0f);
            }
            opponent->GetGate()->SetPassTime(lap);
        }
        else if (opponent == &human_opponent && !opponent->IsFinished())
        {
            uint lap = race_time - opponent->GetLapStartTime();
            uint diff = abs((int)(opponent->GetGate()->GetPassTime() - lap));
            uint ms = lap % 1000;
            // STRING: GAME 0x636538
            sprintf(text, "%s %d:%02d:%03d  -%d:%02d:%03d", textDatabase.GetText(RACING_TEXT_CHECKPOINT), lap / 1000 / 60, lap / 1000 % 60, ms, diff / 1000 / 60, diff / 1000 % 60, ms);
            if (!CRacing->human_opponent.IsFinished())
                mafiaIndicators.RaceFlashText(text, 2.0f);
        }
    }
    opponent->SetGate(gate->GetNext());
    if (opponent->GetGate() == GetCurrentCircuit()->GetFirstGate()->GetNext()->GetNext())
    {
        opponent->SetStarting(false);
        opponent->SetLapStarted(true);
        if (opponent->GetDriver())
            opponent->SetRecreatePath(true);
    }
}

// FUNCTION: GAME 0x5584d0
bool C_racing::IsLastChampCircuit()
{
    C_championship *champ = current_champ;
    if (champ->GetCircuits().size() && current_champ_circuit == champ->GetCircuits()[champ->GetCircuits().size() - 1])
        return true;
    return false;
}

// The levels a distance case leaves as they are have cases of their own: the original's jump tables reach
// RACING_DIFFICULTY_EXTREME, which a case of only `break;` doesn't give. Their `*= 1.0f` compiles to nothing; any body
// that does gives the same tables
// FUNCTION: GAME 0x558520
void C_racing::UpdateDriverPowerC()
{
    float power, hidden_power;
    for (uint i = 0; i < opponent_count; i++)
    {
        C_opponent *opponent = opponents[i];
        if (opponent->GetDriver())
        {
            CRacing->GetPowerCoeffByDifficulty(power, hidden_power);
            float distance = GetDistanceByGates(&human_opponent, opponent);
            opponent = opponents[i];
            if (opponent->GetPosition() < human_opponent.GetPosition())
            {
                int d = abs((int)distance);
                if (d > 150)
                {
                    switch (difficulty)
                    {
                    case RACING_DIFFICULTY_VERY_EASY:
                        power *= 0.3f;
                        hidden_power *= 0.3f;
                        break;
                    case RACING_DIFFICULTY_EASY:
                        power *= 0.6f;
                        hidden_power *= 0.6f;
                        break;
                    case RACING_DIFFICULTY_NORMAL:
                        power *= 0.8f;
                        hidden_power *= 0.8f;
                        break;
                    case RACING_DIFFICULTY_HARD:
                        power *= 0.9f;
                        hidden_power *= 0.9f;
                        break;
                    case RACING_DIFFICULTY_EXTREME:
                        power *= 1.0f;
                        hidden_power *= 1.0f;
                        break;
                    }
                }
                else if (d > 100)
                {
                    switch (difficulty)
                    {
                    case RACING_DIFFICULTY_VERY_EASY:
                        power *= 0.4f;
                        hidden_power *= 0.4f;
                        break;
                    case RACING_DIFFICULTY_EASY:
                        power *= 0.8f;
                        hidden_power *= 0.8f;
                        break;
                    case RACING_DIFFICULTY_NORMAL:
                        power *= 0.9f;
                        hidden_power *= 0.9f;
                        break;
                    case RACING_DIFFICULTY_HARD:
                    case RACING_DIFFICULTY_EXTREME:
                        power *= 1.0f;
                        hidden_power *= 1.0f;
                        break;
                    }
                }
            }
            else
            {
                int d = abs((int)distance);
                if (d > 300)
                {
                    switch (difficulty)
                    {
                    case RACING_DIFFICULTY_VERY_EASY:
                        power *= 0.9f;
                        hidden_power *= 0.9f;
                        break;
                    case RACING_DIFFICULTY_NORMAL:
                        power *= 1.1f;
                        hidden_power *= 1.1f;
                        break;
                    case RACING_DIFFICULTY_HARD:
                        power *= 1.05f;
                        hidden_power *= 1.05f;
                        break;
                    case RACING_DIFFICULTY_EXTREME:
                        power *= 1.1f;
                        hidden_power *= 1.1f;
                        break;
                    }
                }
                else if (d > 150)
                {
                    switch (difficulty)
                    {
                    case RACING_DIFFICULTY_VERY_EASY:
                        power *= 0.9f;
                        hidden_power *= 0.9f;
                        break;
                    case RACING_DIFFICULTY_NORMAL:
                        power *= 1.05f;
                        hidden_power *= 1.05f;
                        break;
                    case RACING_DIFFICULTY_HARD:
                        power *= 1.06f;
                        hidden_power *= 1.06f;
                        break;
                    case RACING_DIFFICULTY_EXTREME:
                        power *= 1.07f;
                        hidden_power *= 1.07f;
                        break;
                    }
                }
            }
            power *= opponent->GetPowerCoeff();
            hidden_power *= opponent->GetPowerCoeff();
            SetDriverPower(opponent->GetDriver(), power, hidden_power);
        }
    }
}

// FUNCTION: GAME 0x558790
float C_racing::GetDistanceByGates(C_opponent *racer, C_opponent *other)
{
    float result = 0.0f;
    C_circuit *circuit = current_circuit;
    uint i;
    if (circuit && racer && other)
    {
        if (racer->GetLap() == other->GetLap())
        {
            uint from = racer->GetGate()->GetNumber();
            uint to = other->GetGate()->GetNumber();
            if (to > from)
            {
                for (i = from; i < to; i++)
                    result += circuit->GetGates()[i]->GetDistance();
            }
            else if (to < from)
            {
                for (i = to; i < from; i++)
                    result -= circuit->GetGates()[i]->GetDistance();
            }
        }
        else if (racer->GetLap() >= other->GetLap())
        {
            for (i = other->GetGate()->GetNumber(); i < circuit->GetGates().size(); i++)
                result -= circuit->GetGates()[i]->GetDistance();
            for (i = 0; i < racer->GetGate()->GetNumber(); i++)
                result -= circuit->GetGates()[i]->GetDistance();
        }
        else
        {
            for (i = racer->GetGate()->GetNumber(); i < circuit->GetGates().size(); i++)
                result += circuit->GetGates()[i]->GetDistance();
            for (i = 0; i < other->GetGate()->GetNumber(); i++)
                result -= circuit->GetGates()[i]->GetDistance();
        }
    }
    return result;
}

// PS2 name; no out-of-line copy on the PC
inline C_opponent *C_racing::GetOpponentFromCar(C_car *car)
{
    C_opponent *result = NULL;
    uint i = opponent_count;
    while (i)
    {
        i--;
        if (opponents[i]->GetCar() == car)
        {
            result = opponents[i];
            break;
        }
    }
    return result;
}

// Both passes look up the driver in reverse opponent order. A driver already passing this car is skipped
// before either curve test (0x558abd, 0x558da4).
// FUNCTION: GAME 0x5588a0
C_car *C_racing::TestniPredvidaciKolize(C_car *car, C_driver *driver)
{
    float best = FLT_MAX;
    C_car *result = NULL;
    C_actor *previous = car->GetCollisionActor();
    car->SetCollisionActor(NULL);
    if (previous && previous->GetType() == ACTOR_CAR && car->IsHitFront())
        return (C_car *)previous;
    gifCollision.DynSetNextCollOwner(NULL, NULL);
    C_game *game = act_mission->GetGame();
    std::vector<g_collision::gcol_CurveSphereStruct> own_curve;
    std::vector<g_collision::gcol_CurveSphereStruct> other_curve;
    FillDriverCurve(car, driver, &own_curve, true, 0.95f);
    uint i = game->GetActiveActors().size();
    while (i)
    {
        C_actor *actor = game->GetActiveActors()[--i];
        if (actor->GetType() == ACTOR_CAR && car != actor)
        {
            float car_speed = car->GetSpeed() * 3.6f;
            float other_speed = ((C_car *)actor)->GetSpeed() * 3.6f;
            S_vector other_pos = actor->GetPos();
            S_vector car_pos = car->GetPos();
            if ((car_pos - other_pos).Magnitude() < other_speed + car_speed)
            {
                C_driver *other_driver = NULL;
                for (uint n = opponent_count; n--;)
                {
                    if (opponents[n]->GetCar() == (C_car *)game->GetActiveActors()[i])
                    {
                        C_opponent *opponent = opponents[n];
                        other_driver = opponent->GetDriver();
                        if (other_driver && opponent->GetOjedCar() == car)
                            goto next_active;
                        break;
                    }
                }
                float radius = 0.95f;
                if (((C_car *)game->GetActiveActors()[i])->GetSpeed() < 0.5f)
                    radius = 1.1f;
                FillDriverCurve((C_car *)game->GetActiveActors()[i], other_driver, &other_curve, false, radius);
                float t = gifCollision.TestCurveCurve(&own_curve, 0.95f, &other_curve, radius);
                if (t != FLT_MAX && t >= 0.0f && t < 1.0f && t < best)
                {
                    best = t;
                    result = (C_car *)game->GetActiveActors()[i];
                }
                FillDriverCurve((C_car *)game->GetActiveActors()[i], other_driver, &other_curve, true, radius);
                t = gifCollision.TestCurveCurve(&own_curve, 0.95f, &other_curve, radius);
                if (t != FLT_MAX && t >= 0.0f && t < 1.0f && t < best)
                {
                    best = t;
                    result = (C_car *)game->GetActiveActors()[i];
                }
            }
        }
next_active:;
    }
    std::vector<C_actor *> &inactive = act_mission->GetGame()->GetInactiveActors();
    FillDriverCurve(car, driver, &own_curve, true, 0.95f);
    i = inactive.size();
    while (i)
    {
        C_actor *actor = inactive[--i];
        if (actor->GetType() == ACTOR_CAR && car != actor)
        {
            float car_speed = car->GetSpeed() * 3.6f;
            float other_speed = ((C_car *)actor)->GetSpeed() * 3.6f;
            S_vector other_pos = actor->GetPos();
            S_vector car_pos = car->GetPos();
            if ((car_pos - other_pos).Magnitude() < other_speed + car_speed)
            {
                C_driver *other_driver = NULL;
                for (uint n = opponent_count; n--;)
                {
                    if (opponents[n]->GetCar() == (C_car *)inactive[i])
                    {
                        C_opponent *opponent = opponents[n];
                        other_driver = opponent->GetDriver();
                        if (other_driver && opponent->GetOjedCar() == car)
                            goto next_inactive;
                        break;
                    }
                }
                FillDriverCurve((C_car *)inactive[i], other_driver, &other_curve, false, 1.1f);
                float t = gifCollision.TestCurveCurve(&own_curve, 0.95f, &other_curve, 1.1f);
                if (t != FLT_MAX && t >= 0.0f && t < 1.0f && t < best)
                {
                    best = t;
                    result = (C_car *)inactive[i];
                }
                FillDriverCurve((C_car *)inactive[i], other_driver, &other_curve, true, 1.1f);
                t = gifCollision.TestCurveCurve(&own_curve, 0.95f, &other_curve, 1.1f);
                if (t != FLT_MAX && t >= 0.0f && t < 1.0f && t < best)
                {
                    best = t;
                    result = (C_car *)inactive[i];
                }
            }
        }
next_inactive:;
    }
    return result;
}

// Both path lengths in FillDriverCurve accumulate the squares in Z, Y, X order.
static inline float CurveLength(const S_vector &v)
{
    float sq = v.z * v.z;
    sq += v.y * v.y;
    sq += v.x * v.x;
    if (IsMrgZeroLess(sq))
        return 0.0f;
    if (fabs(sq - 1.0f) < MRG_ZERO)
        return 1.0f;
    return (float)sqrt(sq);
}

// The curve of spheres of the car's way in the next seconds: its front or rear (an AI position moved by its direction,
// margin out) at time 0, then each node of the driver's path it reaches within its speed's distance at the share of
// that distance, and the end of it, which goes on in the direction of the last stretch, or of the velocity for a car
// without a driver
// FUNCTION: GAME 0x558f10
void C_racing::FillDriverCurve(C_car *car, C_driver *driver, std::vector<g_collision::gcol_CurveSphereStruct> *curve, bool from_rear, float margin)
{
    curve->clear();
    float reach = car->GetSpeed() * 3.6f;
    g_collision::gcol_CurveSphereStruct pt;
    if (!from_rear)
    {
        pt.pos = car->GetAIPos(false);
        pt.pos += car->GetDir() * margin;
    }
    else
    {
        pt.pos = car->GetAIPos(true);
        pt.pos -= car->GetDir() * margin;
    }
    pt.t = 0.0f;
    curve->push_back(pt);
    if (driver)
    {
        uint idx = driver->GetNextNode();
        float rem = reach;
        S_vector np = driver->GetPath()[idx].pos[0];
        S_vector d;
        d = np - pt.pos;
        float dist = CurveLength(d);
        while (dist < rem)
        {
            rem -= dist;
            pt.pos = np;
            pt.t = 1.0f / (reach / (reach - rem));
            curve->push_back(pt);
            idx++;
            if (idx == driver->GetPath().size())
                idx = 0;
            np = driver->GetPath()[idx].pos[0];
            d = np - pt.pos;
            dist = CurveLength(d);
        }
        d = np - pt.pos;
        d.Normalize();
        d *= (float)fabs(rem + 0.01f);
        pt.pos += d;
        pt.t = 1.0f;
        curve->push_back(pt);
    }
    else
    {
        S_vector v;
        v = car->GetVelocityRef();
        v.NormalizeWithSavedX();
        v *= (float)fabs(reach + 0.1f);
        pt.pos += v;
        pt.t = 1.0f;
        curve->insert(curve->end(), 1, pt);
    }
}

// FillDriverCurve returns at 0x5595e3. Ten alignment bytes separate its return from SaveBestTimes.
// GLOBAL: GAME 0x5595e6
// C_racing_FillDriverCurve_unknown_5595e6

// FUNCTION: GAME 0x5595f0
bool C_championship::SaveBestTimes(int stream)
{
    for (uint i = 0; i < circuits.size(); i++)
    {
        if (!circuits[i]->SaveBestTimes(stream))
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x559640
bool C_championship::LoadBestTimes(int stream)
{
    for (uint i = 0; i < circuits.size(); i++)
    {
        if (!circuits[i]->LoadBestTimes(stream))
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x559690
bool C_champ_circuit::SaveBestTimes(int stream)
{
    uint count = best_times.size();
    if (dtaWrite(stream, &count, sizeof(count)) != sizeof(count))
        return false;
    for (uint i = 0; i < count; i++)
    {
        C_best_time *best_time = best_times[i];
        if (dtaWrite(stream, best_time, sizeof(best_time->name)) != sizeof(best_time->name))
            return false;
        if (dtaWrite(stream, &best_time->name_index, sizeof(best_time->name_index)) != sizeof(best_time->name_index))
            return false;
        if (dtaWrite(stream, &best_time->time, sizeof(best_time->time)) != sizeof(best_time->time))
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x559720
bool C_champ_circuit::LoadBestTimes(int stream)
{
    uint count;
    if (dtaRead(stream, &count, sizeof(count)) != sizeof(count))
        return false;
    for (uint i = 0; i < count; i++)
    {
        C_best_time *best_time = new C_best_time;
        if (dtaRead(stream, best_time, sizeof(best_time->name)) != sizeof(best_time->name))
            return false;
        if (dtaRead(stream, &best_time->name_index, sizeof(best_time->name_index)) != sizeof(best_time->name_index))
            return false;
        if (dtaRead(stream, &best_time->time, sizeof(best_time->time)) != sizeof(best_time->time))
            return false;
        best_times.push_back(best_time);
    }
    return true;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x004aa4a0
// $E74

// SYNTHETIC: GAME 0x559950
// $E77

// SYNTHETIC: GAME 0x559970
// $E76
