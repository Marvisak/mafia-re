// The racing championship (PS2 racing.cpp; the PC's file is the one at 0x54d320-0x55997c, docs/game-files.md): the
// best times, the circuits, the championships, the opponents (their driving along the circuit, avoiding other cars and
// recovering) and C_racing, the race itself, in PS2's order (but the PC's StartTimer, AddElapsedTime, CreatePodium and
// DeletePodium; PS2's GetOpponentName and GetOpponentNameIdx are inline in FillOpponentNameModel here).
//
// Also in the range: 0x551a50 (a std::vector constructor the osegment array's constructor iterator takes), the racing
// menus' name functions (0x5564d0, 0x556f30, 0x556f40, 0x556f50, g_m_func.h's in-class copies, after the functions
// that construct the menus) and the file's end (0x559950, 0x559970). C_racing's segments are C_racing_optimal_path.cpp's.

#include "ui/racing.h"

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
C_circuit::C_circuit(char *circuit_name, char *circuit_name2, uint *a, uint *b)
{
    lock_state = 2;
    strncpy(name, circuit_name, sizeof(name));
    strncpy(name2, circuit_name2, sizeof(name2));
    for (int i = 0; i < 7; i++)
    {
        unknown_6c[i] = a[i];
        unknown_8c[i] = b[i];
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
    C_web_node *prev_node = NULL;
    C_web_node *node = &act_mission->web_path->nodes[act_mission->web_path->FindNodeID(0x27c)];
    while (node)
    {
        C_web_node *side_node = NULL;
        C_web_node *next_node = NULL;
        for (int i = 0; i < node->num_conns; i++)
        {
            ushort id = node->GetConn(i)->node;
            if (&act_mission->web_path->nodes[id] == prev_node)
                continue;
            C_web_node *conn_node = &act_mission->web_path->nodes[id];
            if (conn_node->flags & WEBF_STOP)
            {
                bool add = true;
                for (uint j = 0; j < race_cams.size(); j++)
                {
                    if (race_cams[j]->node == conn_node)
                        add = false;
                }
                if (add)
                    race_cams.push_back(new S_circuit_race_cam(conn_node));
            } else if (conn_node->num_conns == 1)
                side_node = conn_node;
            else
                next_node = conn_node;
        }
        bool timed = false;
        if (side_node->GetConn(0)->flags & WEBF_ONEWAY)
            timed = true;
        C_racing_gate *gate = new C_racing_gate(node, side_node, timed);
        if (prev_gate)
        {
            prev_gate->next = gate;
            gate->prev = prev_gate;
        }
        gate->number = gates.size();
        gates.push_back(gate);
        prev_gate = gate;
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
    paths_a.clear();
    paths_b.clear();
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
    int index = act_mission->web_path->FindNodeID(node_id);
    if (index == -1)
        return;
    C_web_node *prev = NULL;
    C_web_node *node = &act_mission->web_path->nodes[index];
    while (node)
    {
        paths->push_back(node);
        C_web_node *current = node;
        for (int i = 0; i < current->num_conns; i++)
        {
            node = &act_mission->web_path->nodes[current->GetConn(i)->node];
            if (node != prev)
            {
                prev = current;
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
        if (node->num_conns == 2)
        {
            C_web_node *first = &act_mission->web_path->nodes[node->GetConn(0)->node];
            C_web_node *second = &act_mission->web_path->nodes[node->GetConn(1)->node];
            C_racing_gate *gate_a = NULL;
            C_racing_gate *gate_b = NULL;
            for (uint j = 0; j < gates.size(); j++)
            {
                C_racing_gate *gate = gates[j];
                if (first == gate->node)
                    gate_a = gate;
                if (second == gate->node)
                    gate_b = gate;
            }
            if (gate_a && gate_b)
            {
                if (gate_a->number > gate_b->number)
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
    if (dtaWrite(stream, &count, 4) != 4)
        return false;
    for (uint i = 0; i < count; i++)
    {
        C_best_time *best_time = best_times[i];
        if (dtaWrite(stream, best_time, sizeof(best_time->name)) != sizeof(best_time->name))
            return false;
        if (dtaWrite(stream, &best_time->name_index, 4) != 4)
            return false;
        if (dtaWrite(stream, &best_time->time, 4) != 4)
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x54dce0
bool C_circuit::LoadBestTimes(int stream)
{
    uint count;
    if (dtaRead(stream, &count, 4) != 4)
        return false;
    for (uint i = 0; i < count; i++)
    {
        C_best_time *best_time = new C_best_time;
        if (dtaRead(stream, best_time, sizeof(best_time->name)) != sizeof(best_time->name))
            return false;
        if (dtaRead(stream, &best_time->name_index, 4) != 4)
            return false;
        if (dtaRead(stream, &best_time->time, 4) != 4)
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
    unknown_4 = false;
    lock_state = ER_LOCK_LOCKED;
    unknown_60 = 3;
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
    if (dtaRead(stream, &lock_state, 4) != 4)
        return false;
    if (lock_state == ER_LOCK_PASSED || lock_state == ER_LOCK_OPEN)
    {
        if (dtaRead(stream, final_positions, (count + 1) * 4) != (count + 1) * 4)
            return false;
        if (circuit)
            circuit->lock_state = lock_state;
    }
    return true;
}

// FUNCTION: GAME 0x54e030
bool C_champ_circuit::SaveProfile(int stream, uint count)
{
    if (dtaWrite(stream, &lock_state, 4) != 4)
        return false;
    if (lock_state == ER_LOCK_PASSED || lock_state == ER_LOCK_OPEN)
    {
        if (dtaWrite(stream, final_positions, (count + 1) * 4) != (count + 1) * 4)
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x54e090
void C_champ_circuit::SetLockState(int state)
{
    lock_state = state;
    if (state == ER_LOCK_OPEN || (state == ER_LOCK_PASSED && circuit))
        circuit->lock_state = state;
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
    unknown_4 = true;
    uint place = 0;
    uint i;
    for (i = 0; i < CRacing->GetOpponentCount(); i++)
    {
        C_opponent *opponent = CRacing->champ_opponents[i];
        if (!opponent->dead && place <= opponent->id)
            place = opponent->id + 1;
    }
    if (!CRacing->human_opponent.dead && place <= CRacing->human_opponent.id)
        place = CRacing->human_opponent.id + 1;
    for (i = 0; i < CRacing->GetOpponentCount(); i++)
    {
        C_opponent *opponent = CRacing->champ_opponents[i];
        if (!opponent->finished)
        {
            opponent->finished = true;
            CRacing->champ_opponents[i]->id = place;
            place++;
        }
        opponent = CRacing->champ_opponents[i];
        if (opponent->dead)
            final_positions[i] = 0;
        else
            final_positions[i] = opponent->id;
    }
    if (CRacing->human_opponent.dead)
        final_positions[i] = 0;
    else
        final_positions[i] = CRacing->human_opponent.id;
}

// FUNCTION: GAME 0x54e1d0
C_championship::C_championship(uint unknown)
{
    unknown_a8 = unknown;
    lock_state = ER_LOCK_LOCKED;
    difficulty = 1;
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
    if (dtaRead(stream, &lock_state, 4) != 4)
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
    if (dtaWrite(stream, &lock_state, 4) != 4)
        return false;
    for (uint i = 0; i < circuits.size(); i++)
    {
        if (!circuits[i]->SaveProfile(stream, opponent_count))
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x54e5f0
void C_championship::SetOpponents(uint *opponent_ids, uint *cars)
{
    for (uint i = 0; i < opponent_count; i++)
    {
        S_champ_opponent *opponent = new S_champ_opponent;
        opponent->opponent = opponent_ids[i];
        opponent->car = cars[i];
        opponents.push_back(opponent);
    }
}

// FillChampResults's qsort callback (C_racing's, below)
int __cdecl compareChampPoint(const void *a, const void *b);

// FUNCTION: GAME 0x54e7f0
void C_racing::FillChampResults()
{
    C_championship *champ = current_champ;
    uint i;
    for (i = 0; i < champ_opponent_count; i++)
    {
        champ->results[i].opponent = champ_opponents[i];
        champ->results[i].points = 0;
        for (uint j = 0; j < champ->circuits.size(); j++)
        {
            C_champ_circuit *champ_circuit = champ->circuits[j];
            champ->results[i].points += C_opponent::GetRacePoints(champ_circuit->final_positions[i]);
            if (champ_circuit == current_champ_circuit)
                break;
        }
    }
    champ->results[i].opponent = &human_opponent;
    champ->results[i].points = 0;
    for (uint k = 0; k < champ->circuits.size(); k++)
    {
        C_champ_circuit *champ_circuit = champ->circuits[k];
        champ->results[i].points += C_opponent::GetRacePoints(champ_circuit->final_positions[i]);
        if (champ_circuit == current_champ_circuit)
            break;
    }
    qsort(champ->results, champ_opponent_count + 1, sizeof(S_champ_result), compareChampPoint);
}

bool PrusecikPrimek(S_vector2 &a, S_vector2 &b, S_vector2 &c, S_vector2 &d, S_vector2 &e, float &f, float &g);

// FUNCTION: GAME 0x54e930
C_opponent::C_opponent()
{
    unknown_90 = 0;
    unknown_94 = 200;
    unknown_1a8 = 1000;
    unknown_1a0 = 1.0f / 3.0f;
    car_id = -1;
    strcpy(name, (char *)mafiaLoadSave.profile.name);
    driver_model = 0x3a;
    qtime = 0;
    unknown_5c = 0;
    unknown_64 = 0;
    gate = NULL;
    best_race_record = 0;
    best_lap_record = 0;
    unknown_3c = 0;
    finished = false;
    unknown_45 = true;
    is_player = false;
    driver = NULL;
    car_model = NULL;
    human_model = NULL;
    car = NULL;
    human = NULL;
    dead = false;
    unknown_46 = false;
    unknown_4c = 0;
    ojed_state = 0;
    ojed_steps = 0;
    ojed_skipped = 0;
    ojed_end_node = 0;
    ojed_route = 0;
    start_frame = NULL;
    ojed_car = NULL;
    unknown_47 = false;
    unknown_50 = 1.0f;
    unknown_1a4 = 0;
}

// FUNCTION: GAME 0x54ea00
C_opponent::C_opponent(uint index)
{
    unknown_90 = 0;
    unknown_94 = 200;
    car_id = index;
    // STRING: GAME 0x636324
    strcpy(name, "***");
    qtime = 0;
    unknown_5c = 0;
    unknown_64 = 0;
    gate = NULL;
    best_race_record = 0;
    best_lap_record = 0;
    unknown_3c = 0;
    finished = false;
    unknown_45 = true;
    is_player = false;
    human = NULL;
    driver = NULL;
    car_model = NULL;
    human_model = NULL;
    car = NULL;
    driver_model = 0x3a;
    dead = false;
    unknown_46 = false;
    unknown_4c = 0;
    ojed_state = 0;
    ojed_end_node = 0;
    ojed_route = 0;
    start_frame = NULL;
    ojed_car = NULL;
    unknown_47 = false;
    unknown_50 = 1.0f;
}

// FUNCTION: GAME 0x54eab0
void C_opponent::GameDone()
{
    car = NULL;
    if (human_model)
    {
        act_mission->game->DelDriverMan(human_model);
        act_mission->game->DelFramePlacement(human_model);
        human_model->LinkTo(NULL, 0);
        human_model->Release();
        human_model = NULL;
    }
    if (car_model)
    {
        act_mission->game->DelFramePlacement(car_model);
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
    unknown_46 = false;
    unknown_7c = 0;
    unknown_3c = 0;
    best_lap_time = 0;
    race_time = 0;
    best_race_record = 0;
    unknown_1a8 = delay + (index * 5 + 10) * 10;
    unknown_98 = 5;
    char start_name[0x20];
    // STRING: GAME 0x636358
    sprintf(start_name, "start%i", index);
    start_frame = act_mission->scene->GetPrimarySector()->FindChildFrame(start_name, ENUMF_ALL);
    C_circuit *c1 = CRacing->GetCurrentCircuit();
    float ax = c1->paths_a[0]->pos.x;
    float az = c1->paths_a[0]->pos.z;
    C_circuit *c2 = CRacing->GetCurrentCircuit();
    C_web_node *b = c2->paths_b[0];
    S_vector2 d(b->pos.x - ax, b->pos.z - az);
    C_circuit *c3 = CRacing->GetCurrentCircuit();
    float pz = c3->paths_a[0]->pos.z;
    C_circuit *c4 = CRacing->GetCurrentCircuit();
    S_vector2 p(c4->paths_a[0]->pos.x, pz);
    S_vector2 n(-d.y, d.x);
    S_vector2 q(start_frame->GetPos().x, start_frame->GetPos().z);
    S_vector2 hit;
    float t, s;
    if (PrusecikPrimek(p, d, q, n, hit, t, s))
        unknown_1a0 = t;
    else
        unknown_1a0 = 0.5f;
    bool human_car = is_player;
    car_model = (I3D_model *)::driver->CreateFrame(FRAME_MODEL);
    uint car_index, level, variant;
    char model_name[0x20];
    mafiaCarDatabase.GetCarParams(car_id, &car_index, &level, &variant);
    mafiaCarDatabase.GetCarModel(car_id, model_name, !human_car);
    LS3D_RESULT res = model_cache.Open(car_model, model_name, 0, NULL, NULL, NULL);
    if (res != I3D_OK)
    {
        mafiaCarDatabase.GetCarModel(car_id, model_name, false);
        res = model_cache.Open(car_model, model_name, 0, NULL, NULL, NULL);
    }
    if (res == I3D_OK)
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
        car->SetDetailFlags(car->detail_flags & ~(VEHDETAIL_UNKNOWN_400 | VEHDETAIL_UNKNOWN_800));
        car->EnableSounds(true);
        car->SetTrafficCar(false);
        if (car->Init(car_model))
        {
            I3D_frame *frm = car->frame;
            float back = -car->unknown_2010.z;
            frm->SetPos(frm->GetPos() + frm->GetDir() * back);
            frm->Update();
            act_mission->game->AddTemporaryActor(car);
            car->SetActState(ACTSTATE_ACTIVE);
            car->SetActualLevel(level);
            if (!CRacing->damage)
                car->unbreakable = CARF_UNBREAKABLE;
            car->CalmVehicle(20);
            car->SetEngineOn(true, false);
            car->show_energy = 1;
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
                person->max_properties[HUMAN_PROPERTY_ENERGY] = 100.0f;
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
                person_model->SetPos(car->v_seats[0].pos);
                car->SetDriver(true);
                car->SetSeatMass(0, 10.0f);
            }
            S_vector dir(0.0f, 0.0f, 1.0f);
            person_model->SetDir(dir, 0.0f);
            person_model->Update();
            if (anim_set)
            {
                person_model->SetAnimation(anim_set, 0, 1.0f, 0);
                person_model->Tick(100);
                person_model->StopAnimation(0);
            }
            human_model = person_model;
            act_mission->game->AddDriverMan(person_model, car, 0, car->IsFormula());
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

// FUNCTION: GAME 0x54fc00
void C_opponent::CreateDriver(bool player)
{
    if (car)
    {
        driver = new C_driver;
        driver->SetCar(car);
        driver->end_speed = 1000.0f;
        // 2: the races'
        driver->mode = 2;
        float a, b;
        CRacing->GetPowerCoeffByDifficulty(a, b);
        float t = a;
        float u = b;
        C_driver *d = driver;
        d->unknown_7c = t;
        d->unknown_80 = u;
        CreateDriverPath(player);
    }
}

// The car's state while it recovers (C_opponent::unknown_98; the names are ours): TickRecover counts 0 to
// RACE_START_DONE - 1 a second each, the car is solid again at the end and the opponent drives (RECOVER_DONE)
#define RECOVER_DONE 5

// Declared here until the header has it: defined further on (fastcall: the first two arguments in registers)
bool PrusecikUsecek(const S_vector2 &a, const S_vector2 &b, const S_vector2 &c, const S_vector2 &d, S_vector2 &e, float f, float g, float h, float i);


// FUNCTION: GAME 0x54fcd0
void C_opponent::Recover()
{
    if (unknown_98 == RECOVER_DONE && CRacing->unknown_2b4 == 1 && car && !finished)
    {
        C_racing_gate *cur_gate = gate;
        C_web_node *n0 = cur_gate->node;
        S_vector2 a(n0->GetPos().x, n0->GetPos().z);
        S_vector d1 = cur_gate->prev->node->GetPos() - n0->GetPos();
        S_vector2 p1 = S_vector2(d1.x, d1.z) * (1.0f - unknown_4c) + a;
        C_web_node *n1 = cur_gate->side_node;
        S_vector2 b(n1->GetPos().x, n1->GetPos().z);
        S_vector d2 = cur_gate->prev->side_node->GetPos() - n1->GetPos();
        S_vector2 p2 = S_vector2(d2.x, d2.z) * (1.0f - unknown_4c) + b;

        C_web_node *prev = CRacing->GetCurrentCircuit()->paths_a[0];
        uint i = 1;
        for (; i < CRacing->GetCurrentCircuit()->paths_a.size(); i++)
        {
            C_web_node *cur = CRacing->GetCurrentCircuit()->paths_a[i];
            S_vector2 q(prev->GetPos().x, prev->GetPos().z);
            S_vector2 r(cur->GetPos().x, cur->GetPos().z);
            C_racing_gate *pg = cur_gate->prev;
            S_vector2 s(pg->side_node->GetPos().x, pg->side_node->GetPos().z);
            S_vector2 t;
            t.x = pg->node->GetPos().x - pg->side_node->GetPos().x;
            t.y = pg->node->GetPos().z - pg->side_node->GetPos().z;
            S_vector2 e;
            if (PrusecikUsecek(q, r - q, s, t, e, 0.0f, 1.0f, 0.0f, 1.0f))
                break;
            prev = cur;
        }

        S_vector2 hit;
        prev = CRacing->GetCurrentCircuit()->paths_a[i - 1];
        for (; i < CRacing->GetCurrentCircuit()->paths_a.size(); i++)
        {
            C_web_node *cur = CRacing->GetCurrentCircuit()->paths_a[i];
            S_vector2 q(prev->GetPos().x, prev->GetPos().z);
            S_vector2 r(cur->GetPos().x, cur->GetPos().z);
            if (PrusecikUsecek(q, r - q, p1, p2 - p1, hit, 0.0f, 1.0f, -1.0f, 2.0f))
            {
                C_web_node *prev_b = CRacing->GetCurrentCircuit()->paths_b[i - 1];
                C_web_node *cur_b = CRacing->GetCurrentCircuit()->paths_b[i];
                S_vector2 y(prev_b->GetPos().x, prev_b->GetPos().z);
                S_vector2 z(cur_b->GetPos().x, cur_b->GetPos().z);
                S_vector2 hit_b;
                hit_b.Intersection(y, z - y, p1, p2 - p1);
                S_vector pos((hit_b.x - hit.x) * 0.5f + hit.x, car->GetPos().y, (hit_b.y - hit.y) * 0.5f + hit.y);
                S_vector dir(r.x - q.x, car->GetDir().y, r.y - q.y);
                DoRecover(pos, dir);
                if (driver)
                    driver->next_node = i;
                return;
            }
            prev = cur;
        }

        C_web_node *first = CRacing->GetCurrentCircuit()->paths_a[0];
        S_vector2 q(prev->GetPos().x, prev->GetPos().z);
        S_vector2 r(first->GetPos().x, first->pos.z);
        if (PrusecikUsecek(q, r - q, p1, p2 - p1, hit, 0.0f, 1.0f, -1.0f, 2.0f))
        {
            C_web_node *prev_b = CRacing->GetCurrentCircuit()->paths_b[i - 1];
            C_web_node *first_b = CRacing->GetCurrentCircuit()->paths_b[0];
            S_vector2 y(prev_b->pos.x, prev_b->pos.z);
            S_vector2 z(first_b->pos.x, first_b->pos.z);
            S_vector2 hit_b;
            hit_b.Intersection(y, z - y, p1, p2 - p1);
            S_vector pos((hit_b.x - hit.x) * 0.5f + hit.x, car->GetPos().y, (hit_b.y - hit.y) * 0.5f + hit.y);
            S_vector dir(r.x - q.x, car->GetDir().y, r.y - q.y);
            DoRecover(pos, dir);
            if (driver)
                driver->next_node = i;
        }
    }
}

// FUNCTION: GAME 0x550690
void C_opponent::DoRecover(S_vector &pos, S_vector &dir)
{
    if (car)
    {
        car->Deactivate(0);
        car->frame->SetPos(pos);
        car->frame->SetDir(dir, 0.0f);
        car->SetPos(pos);
        car->SetDir(dir);
        car->Reset(0.0f, false);
        car->_RepairPosition(false);
        car->locks++;
        car->invisible = true;
        car->SetDynamicCollsOff(true);
        car->SetTransparency(0.2f);
        unknown_90 = 0;
        unknown_94 = 1000;
        unknown_98 = 0;
    }
    if (act_mission->game->camera.car == car)
        act_mission->game->camera.SetCar(car);
}

// FUNCTION: GAME 0x5507c0
void C_opponent::TickRecover(uint time)
{
    unknown_90 += time;
    if (unknown_90 > unknown_94)
    {
        unknown_90 -= unknown_94;
        if (this == &CRacing->human_opponent)
            mafiaIndicators.RaceSetStartFlag(unknown_98);
        unknown_98++;
        if (unknown_98 == RACE_START_DONE)
        {
            if (car)
            {
                car->invisible = false;
                car->SetDynamicCollsOff(false);
                car->SetTransparency(1.0f);
                car->locks--;
                unknown_98 = RECOVER_DONE;
            }
        }
        else
        {
            unknown_90 = 0;
            unknown_94 = 1000;
        }
    }
    float t = (float)(unknown_98 * 1000 + unknown_90) * 0.00025f;
    float alpha = t * 0.8f + 0.2f;
    if (alpha > 1.0f)
        alpha = 1.0f;
    car->SetTransparency(alpha);
}

// Fills the driver's path nodes from the circuit's segments and the two way point lists
// FUNCTION: GAME 0x5508f0
void C_opponent::CreateDriverPath(bool a)
{
    driver->path.clear();
    uint half = CRacing->GetCurrentCircuit()->gates.size() / 2;
    uint index, level, variant;
    mafiaCarDatabase.GetCarParams(car_id, &index, &level, &variant);
    std::vector<C_racing_osegment *> *segs = &CRacing->osegments[GetSegmentIdFromCarIdG(car_id)];
    std::vector<C_web_node *> &pa = CRacing->GetCurrentCircuit()->paths_a;
    std::vector<C_web_node *> &pb = CRacing->GetCurrentCircuit()->paths_b;
    S_vector last_pos(0.0f, 0.0f, 0.0f);
    float total = 0.0f;
    int seg_i = 0;
    uint j = 0;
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
            prev_pos = ps->pos[ps->count - 1];
            prev_width = ps->width[ps->count - 1];
        }
        C_racing_osegment *seg = (*segs)[seg_i];
        float cur_width = seg->width[j];
        S_vector cur_pos = seg->pos[j];
        j++;
        if (j == seg->count - 1)
        {
            seg_i++;
            j = 0;
        }
        if (first)
        {
            cur_pos = (prev_pos - cur_pos) * 0.5f + cur_pos;
            cur_width = (prev_width - cur_width) * 0.5f + cur_width;
        }
        S_car_node node;
        memset(&node, 0, sizeof(node));
        if (a && i == 0)
        {
            node.pos[0] = pa[i]->GetPos() + (pb[i]->pos - pa[i]->GetPos()) * unknown_1a0;
            node.pos[0].y = cur_pos.y;
        }
        else if (a && i == pa.size() - 1)
        {
            node.pos[0] = pa[i]->GetPos() + (pb[i]->pos - pa[i]->GetPos()) * unknown_1a0;
            node.pos[0].y = cur_pos.y;
        }
        else if ((uint)unknown_64 <= 1 && gate->number < half && (float)(uint)unknown_1a8 > total)
        {
            node.pos[0] = pa[i]->pos + (pb[i]->pos - pa[i]->GetPos()) * unknown_1a0;
            node.pos[0].y = cur_pos.y;
            total += (node.pos[0] - last_pos).Square();
        }
        else if ((uint)unknown_64 <= 1 && gate->number < half && (float)(uint)(unknown_1a8 + 500) > total)
        {
            float k = (total - (float)(uint)unknown_1a8) * 0.002f;
            S_vector mid = pa[i]->pos + (pb[i]->GetPos() - pa[i]->GetPos()) * unknown_1a0;
            node.pos[0] = (cur_pos - mid) * k + mid;
            node.pos[0].y = cur_pos.y;
            total += (node.pos[0] - last_pos).Square();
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
        node.unknown_54 = false;
        driver->path.push_back(node);
    }
    driver->path[0].distance[0] = (last_pos - driver->path[0].pos[0]).Magnitude();
    if (driver->next_node == driver->path.size())
        driver->next_node = 0;
}

// FUNCTION: GAME 0x5515e0
void C_racing::SetRCamIndex(uint index)
{
    if (index >= (uint)opponent_count)
        rcam_index = 0;
    else
        rcam_index = index;
    unknown_2cc = 0;
    if (opponents[rcam_index]->dead)
        unknown_2d0 = 1000;
    else
        unknown_2d0 = 10000;
    act_mission->game->GetCamera().SetCar(opponents[rcam_index]->car);
    act_mission->game->GetCamera().SetMode(CAMERA_C_RACING, true);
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

int __cdecl comparePos(const void *a, const void *b);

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
            for (i = CRacing->opponent_count; i--;)
            {
                C_opponent *o = CRacing->opponents[i];
                if (!o->dead || o == this)
                    break;
            }
            uint place = i + 1;
            id = place;
            qsort(CRacing->opponents, CRacing->opponent_count, sizeof(C_opponent *), comparePos);
            char text[40];
            // STRING: GAME 0x636360
            sprintf(text, "%u %s %s", place, name, textDatabase.GetText(0x21b));
            if (!CRacing->human_opponent.finished)
                mafiaIndicators.RaceFlashText(text, 2.0f);
            race_time = 0;
        }
    }
}

// FUNCTION: GAME 0x551830
C_racing::C_racing()
    : unknown_2ac(0), unknown_2b0(200), unknown_2cc(0), unknown_2d0(200), unknown_680(0), unknown_684(200)
{
    damage = true;
    LoadCircuits();
    LoadChamps();
    if (!LoadBestTimes())
        SaveBestTimes();
    if (champs.size() > 0)
    {
        champs[0]->lock_state = 1;
        if (champs[0]->circuits.size() > 0)
            champs[0]->circuits[0]->SetLockState(1);
    }
    for (int i = 0; i < 20; i++)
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
    unknown_290 = 3;
    current_champ = NULL;
    current_circuit = NULL;
    current_champ_circuit = NULL;
    difficulty = 2;
    if (!LoadChampsProfile())
        SaveChampsProfile();
    unknown_2a0 = 0;
    unknown_2a4 = 0;
    mirror = false;
    repeat_race = false;
    replay = false;
    if (champs[0]->circuits.size() > 0 && circuits.size() > 0)
        SetCurrentCircuit(champs[0]->circuits[0]->circuit);
    mission_race = false;
    unknown_2 = false;
    human_opponent.driver_model = 0x3a;
    unknown_2c6 = false;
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
    char name[0x20];                    // 0x0
    char name2[0x20];                   // 0x20
    int unknown_40;                     // 0x40, C_circuit's racer_count
    uint unknown_44;                    // 0x44
    uint a[7];                          // 0x48
    uint unknown_64;                    // 0x64
    uint b[7];                          // 0x68
    uint unknown_84;                    // 0x84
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
    if (size != count * sizeof(S_circuit_def))
    {
        delete buffer;
        return false;
    }
    S_circuit_def *def = (S_circuit_def *)buffer;
    for (int i = 0; i < count; i++, def++)
    {
        C_circuit *circuit = new C_circuit(def->name, def->name2, def->a, def->b);
        circuit->racer_count = def->unknown_40;
        circuits.push_back(circuit);
    }
    delete buffer;
    return true;
}

// One record of tables\championship.def, 0xb8 bytes
struct S_champ_def
{
    uint unknown_0;                     // 0x0, C_championship's constructor's argument
    uint count;                         // 0x4, the opponents' count
    uint difficulty;                    // 0x8
    uint unknown_c;                     // 0xc
    uint unknown_10;                    // 0x10
    uint circuit_count;                 // 0x14
    uint circuits[10];                  // 0x18, the circuits' numbers
    uint laps[10];                      // 0x40
    uint opponents[10];                 // 0x68
    uint cars[10];                      // 0x90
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
    if (size != count * sizeof(S_champ_def))
    {
        delete buffer;
        return false;
    }
    S_champ_def *def = (S_champ_def *)buffer;
    for (int i = 0; i < count; i++, def++)
    {
        C_championship *champ = new C_championship(def->unknown_0);
        champ->opponent_count = def->count;
        champ->SetOpponents(def->opponents, def->cars);
        champ->car_classes = def->unknown_c;
        champ->unknown_dc = def->unknown_10;
        champ->difficulty = def->difficulty;
        for (uint j = 0; j < def->circuit_count; j++)
        {
            C_circuit *circuit = GetCircuit(def->circuits[j]);
            if (circuit)
            {
                C_champ_circuit *champ_circuit = new C_champ_circuit(circuit, def->count);
                champ_circuit->unknown_60 = ((uint *)buffer)[i * 0x2e + 0x10 + j];
                champ->AddCircuit(champ_circuit);
            }
        }
        champs.push_back(champ);
    }
    delete buffer;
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
    difficulty = champ->difficulty;
    ClearOpponents();
    for (uint i = 0; i < champ->opponent_count; i++)
        AddOpponent(current_champ->opponents[i]->opponent, current_champ->opponents[i]->car);
    human_opponent.car_id = -1;
}

// FUNCTION: GAME 0x552200
void C_racing::SetCurrentChampCircuit(C_champ_circuit *circuit)
{
    current_champ_circuit = circuit;
    laps = circuit->unknown_60;
    current_circuit = circuit->circuit;
    for (uint i = 0; i < champ_opponent_count; i++)
        champ_opponents[i]->id = 0;
    human_opponent.id = 0;
    human_opponent.qtime = -1;
    FillChampResults();
    circuit->unknown_4 = false;
}

// FUNCTION: GAME 0x552260
void C_racing::AddOpponents(uint *opponent_ids, uint count)
{
    champ_opponent_count = 0;
    for (uint i = 0; i < count; i++)
    {
        if (opponent_ids[i])
        {
            uint n = champ_opponent_count;
            if (champ_opponents[n])
                if (champ_opponents[n])
        delete champ_opponents[n];
            C_opponent *opponent = new C_opponent(opponent_ids[i]);
            FillOpponentNameModel(opponent, -1);
            champ_opponents[n] = opponent;
            champ_opponent_count++;
        }
    }
}

// FUNCTION: GAME 0x5522f0
void C_racing::AddOpponent(uint opponent, uint car)
{
    uint n = champ_opponent_count;
    if (champ_opponents[n])
        delete champ_opponents[n];
    C_opponent *o = new C_opponent(opponent);
    FillOpponentNameModel(o, car);
    champ_opponents[n] = o;
    champ_opponent_count++;
}

// FUNCTION: GAME 0x552360
void C_racing::GenerateOpponents(uint count)
{
    mafiaCarDatabase.LoadDetails();
    if (count == -1)
    {
        if (!current_circuit)
            return;
        count = current_circuit->racer_count;
    }
    if (human_opponent.car_id != -1 && human_opponent.car_id != 0)
    {
        std::vector<uint> cars;
        std::vector<uint> list;
        champ_opponent_count = 0;
        if (mafiaCarDatabase.GetCarDetails(human_opponent.car_id)->carcyclopedia_mask != 0x2000000)
            cars.push_back(human_opponent.car_id);
        else
        {
            uint car_class = mafiaCarDatabase.GetCarClass(human_opponent.car_id);
            for (uint bit = 0; bit < 0x20; bit++)
            {
                if (car_class & (1 << bit))
                {
                    car_class = 1 << bit;
                    break;
                }
            }
            mafiaCarDatabase.GetCarsByClass(car_class, &list, NULL);
            uint color = 0;
            bool found;
            do
            {
                found = false;
                for (uint i = 0; i < list.size(); i++)
                {
                    if (color <= mafiaCarDatabase.GetCarMaxColor(list[i]))
                    {
                        found = true;
                        uint id = mafiaCarDatabase.GetIDByParams(list[i], 0, color);
                        cars.push_back(id);
                    }
                }
                color++;
            } while (found);
        }
        for (uint i = 0; i < count; i++)
        {
            if (champ_opponents[i])
                delete champ_opponents[i];
            uint car = cars[i % cars.size()];
            if (mission_race && i == 0)
                car = 0x2b;
            else if (!car)
                continue;
            C_opponent *opponent = new C_opponent(car);
            FillOpponentNameModel(opponent, mission_race && i == 0 ? i : -1);
            champ_opponents[i] = opponent;
            champ_opponent_count++;
        }
    }
    mafiaCarDatabase.UnloadDetails();
}

// FUNCTION: GAME 0x5525d0
void C_racing::ClearOpponents()
{
    for (int i = 0; i < 20; i++)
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
    const char *names[14];
    uint models[14];
    float speeds[14];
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
    uint i = rnd(14);
    if (index == -1)
    {
        bool restart;
        do
        {
            restart = false;
            for (uint j = 0; j < champ_opponent_count; j++)
            {
                if (champ_opponents[j] && !strncmp(champ_opponents[j]->name, names[i], 14))
                {
                    i++;
                    if (i == 14)
                        i = 0;
                    restart = true;
                    break;
                }
            }
        } while (restart);
    }
    else
        i = index;
    strncpy(opponent->name, names[i], 0x1e);
    opponent->driver_model = models[i];
    opponent->unknown_50 = speeds[i];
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
    human_opponent.is_player = true;
    human_opponent.finished = false;
    human_opponent.SetDeath(false);
    if (race_mode == RACE_MODE_RACE || race_mode == RACE_MODE_QUALIFYING)
        num_opponents = champ_opponent_count + 1;
    if (race_mode == RACE_MODE_RACE)
    {
        opponent_count = champ_opponent_count + 1;
        for (uint i = 0; i < champ_opponent_count; i++)
        {
            opponents[i + 1] = champ_opponents[i];
            opponents[i + 1]->finished = false;
            opponents[i + 1]->SetDeath(false);
            if (mission_race)
                opponents[i + 1]->qtime = i;
        }
        if (mission_race)
            human_opponent.qtime = 5;
        qsort(opponents, opponent_count, sizeof(C_opponent *), compareQtime);
    }
    else
        human_opponent.qtime = -1;
    C_racing_gate *gate = current_circuit->GetFirstGate();
    for (uint i = 0; i < opponent_count; i++)
    {
        opponents[i]->unknown_64 = 0;
        opponents[i]->unknown_5c = i + 1;
        opponents[i]->gate = gate;
        opponents[i]->best_lap_record = 0;
        opponents[i]->best_race_record = 0;
        opponents[i]->finished = false;
        opponents[i]->unknown_45 = true;
        opponents[i]->unknown_3c = 0;
        opponents[i]->best_lap_record = 0;
        opponents[i]->race_time = 0;
        opponents[i]->id = 0;
    }
    unknown_2bc = 0;
}

// FUNCTION: GAME 0x552a20
int __cdecl compareQtime(const void *a, const void *b)
{
    if (!a || !b)
        return 0;
    C_opponent *x = *(C_opponent **)a;
    if (x->dead && (*(C_opponent **)b)->dead)
        return 0;
    if (x->dead)
        return 1;
    C_opponent *y = *(C_opponent **)b;
    if (y->dead)
        return -1;
    int xt = x->qtime;
    int yt = y->qtime;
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
    if (x->dead && y->dead)
        return x->id - y->id;
    if (x->dead)
        return 1;
    if (y->dead)
        return -1;
    int py = y->unknown_64;
    int px = x->unknown_64;
    if (px != py)
        return py - px;
    if (!y->unknown_45 && x->unknown_45)
        return 1;
    if (y->unknown_45 && !x->unknown_45)
        return -1;
    uint gy = y->gate->number;
    uint gx = x->gate->number;
    if (gx != gy)
    {
        if (gy == 0 && !y->unknown_45)
            return 1;
        if (gx == 0 && !x->unknown_45)
            return -1;
        return gy - gx;
    }
    if (x->unknown_4c - y->unknown_4c < 0.0f)
        return 1;
    return -1;
}

// FUNCTION: GAME 0x552b80
bool C_racing::LoadChampsProfile()
{
    char name[0x28];
    // STRING: GAME 0x636468
    sprintf(name, "savegame\\mr%03u.sav", mafiaLoadSave.profile.number);
    int file = dtaOpen(name, false);
    if (file == -1)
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
    sprintf(name, "savegame\\mr%03u.sav", mafiaLoadSave.profile.number);
    int file = dtaOpenWrite(name, DTA_CREATE_FILE);
    if (file == -1)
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
    if (file == -1)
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
    if (file == -1)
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
    if (file == -1)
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
    if (file == -1)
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
        if (human_opponent.car_id == -1 || !current_circuit)
            return false;
        return champ_opponent_count ? true : false;
    }
    if (race_type == RACE_TYPE_CHAMPIONSHIP)
    {
        if (human_opponent.car_id == -1 || !current_champ_circuit)
            return false;
        return current_champ ? true : false;
    }
    return false;
}

// FUNCTION: GAME 0x552e40
void C_racing::GameInit()
{
    unknown_680 = 0;
    unknown_684 = 2000;
    for (int i = 0; i < 6; i++)
    {
        podium_actors[i] = NULL;
        podium_frames[i] = NULL;
    }
    unknown_2cc = 0;
    unknown_2d0 = 0;
    act_mission->web_path->Resize(0x3a98);
    current_circuit->LoadGatesFromScene();
    current_circuit->LoadPaths(2, &current_circuit->paths_a);
    current_circuit->LoadPaths(3, &current_circuit->paths_b);
    current_circuit->DetermineRaceCams();
    act_mission->game->camera.InitRaceCameras();
    unknown_2ac = 0;
    unknown_2b0 = 500;
    unknown_2a0 = 0;
    unknown_2b8 = 0;
    unknown_2b4 = 0;
    repeat_race = false;
    unknown_2c0 = 0;
    if (!LoadSegments(false))
    {
        ClearSegments();
        CreateSegments();
    }
    current_segment.time = 0;
    segment_index = 0;
    point_index = 0;
    InitRacers();
    PlaceCars();
    ActivateRacers();
    current_segment = *osegments[GetSegmentIdFromCarId()][0];
    unknown_644 = human_opponent.car->pos;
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
    for (int k = 0; k < 0x2c; k++)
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
        opponents[i]->unknown_5c = i + 1;
    act_mission->game->SetHuman(human_opponent.human);
    C_game *game = act_mission->game;
    game->player = game->camera_human = human_opponent.human;
    game->camera.SetPlayer(human_opponent.human);
    act_mission->game->camera.SetCar(human_opponent.car);
    human_opponent.car->RefreshActivePlayer();
    act_mission->game->camera.mode_changed = true;
    mafiaIndicators.RaceSetBestTime(current_circuit && current_circuit->best_times.size() > 0 ? current_circuit->best_times[0]->time : 0);
    mafiaIndicators.RaceSetLaps(human_opponent.unknown_64 + 1, laps);
    mafiaIndicators.RaceSetPosition(human_opponent.unknown_5c, opponent_count);
    mafiaIndicators.RaceSetTime(unknown_2a0);
    mafiaIndicators.RaceSetLapTime(unknown_2a0 - human_opponent.unknown_3c);
    mafiaIndicators.RadarClear();
    mafiaIndicators.RadarSetPlayerCar(human_opponent.car);
    for (uint j = 0; j < opponent_count; j++)
    {
        mafiaIndicators.RadarAddCar(opponents[j]->car, -1);
        if (opponents[j]->car)
            opponents[j]->car->locks++;
    }
    if (CRacing && CRacing->GetCurrentCircuit())
    {
        mafiaIndicators.RadarSetLeftEdge(&CRacing->GetCurrentCircuit()->paths_a);
        mafiaIndicators.RadarSetRightEdge(&CRacing->GetCurrentCircuit()->paths_b);
    }
    mafiaIndicators.show_flags |= INDF_TACHOMETR | INDF_PLAYER | INDF_RADAR | INDF_RACE;
    mafiaIndicators.show_flags &= ~INDF_CROSSHAIR;
    if (CRacing->damage)
    {
        mafiaIndicators.show_flags |= INDF_CAR_DAMAGE;
        mafiaIndicators.car_damage = 0.0f;
    }
    else
        mafiaIndicators.show_flags &= ~INDF_CAR_DAMAGE;
}

// FUNCTION: GAME 0x553240
void C_opponent::PlayDeath()
{
    if (human)
    {
        S_vector v3(0.0f, 0.0f, 0.0f);
        S_vector v2(0.0f, 0.0f, 0.0f);
        S_vector v1(0.0f, 0.0f, 0.0f);
        human->HitInCar(HIT_IN_CAR, v1, v2, v3, human->properties[HUMAN_PROPERTY_ENERGY] + 1.0f, NULL, 5, NULL);
        uint time, length;
        human->anim_machine.GetActiveAnimTime(time, length);
        human->anim_machine.Tick(length);
        human->frame->Tick(length);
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
                unknown_7c += time;
            else
                unknown_7c = 0;
            if (unknown_7c > 5000)
            {
                unknown_7c = 0;
                if (!car->rendered)
                    car->_RepairPosition(false);
            }
        }
        if (unknown_98 == RECOVER_DONE)
        {
            if (driver->moving_time > 15000)
            {
                Recover();
                driver->moving_time = 0;
            }
            S_vector p = car->pos;
            S_vector d = p - start_pos;
            if (d.x * d.x + d.y * d.y + d.z * d.z > 1.0f)
            {
                start_pos = car->pos;
                unknown_80 = 0;
            }
            else
            {
                unknown_80 += time;
                if (unknown_80 > 15000)
                {
                    Recover();
                    unknown_80 = 0;
                }
            }
        }
    }
    if (unknown_98 != RECOVER_DONE)
        TickRecover(time);
}

// FUNCTION: GAME 0x5534b0
void C_opponent::TickObjizdecka(uint time)
{
    C_car *blocker = driver->blocking_car;
    if (blocker && blocker->type == ACTOR_CAR)
    {
        if (ojed_car)
        {
            S_vector a = ojed_car->pos;
            S_vector b = car->pos;
            S_vector d1 = b - a;
            S_vector c = ojed_car->pos;
            S_vector e = blocker->pos;
            S_vector d2 = e - c;
            if (d2.x * d2.x + d2.y * d2.y + d2.z * d2.z <= d1.x * d1.x + d1.y * d1.y + d1.z * d1.z)
            {
                ojed_car = blocker;
                driver->unknown_1fc = ojed_car;
            }
        }
        else
        {
            ojed_car = blocker;
            driver->unknown_1fc = ojed_car;
        }
    }
    if (driver->flags & DRIVER_FLAGS_UNKNOWN_10000000)
        return;
    switch (ojed_state)
    {
    case OJED_NONE:
        if (unknown_47)
        {
            CreateDriverPath(unknown_45);
            unknown_47 = false;
        }
        if (driver->blocking_car && driver->blocking_car->type == ACTOR_CAR)
        {
            S_vector a = driver->blocking_car->pos;
            S_vector b = car->pos;
            float dist = (b - a).Magnitude();
            float speed = (car->GetVelocityRef() - driver->blocking_car->GetVelocityRef()).Magnitude();
            if (speed == 0.0f)
                return;
            if (dist / speed < 2.7f)
            {
                if (driver->next_node == driver->path.size())
                    driver->next_node = 0;
                if (driver->next_node == -1)
                    driver->next_node = driver->path.size() - 1;
                ojed_skipped = 0;
                ojed_route = driver->next_node;
                ojed_test_node = driver->next_node;
                Ojed(driver->blocking_car);
                S_vector f = car->pos;
                S_vector g = driver->blocking_car->pos;
                S_vector d = g - f;
                unknown_194 = d.x * d.x + d.y * d.y + d.z * d.z;
            }
        }
        break;
    case OJED_UNKNOWN_1:
    case OJED_UNKNOWN_20:
    case OJED_UNKNOWN_40:
    case OJED_UNKNOWN_80:
    case OJED_UNKNOWN_100:
    case OJED_UNKNOWN_200:
    case OJED_UNKNOWN_400:
    case OJED_UNKNOWN_800:
        driver->path.erase(driver->path.begin() + ojed_route, driver->path.begin() + (ojed_route + 2));
        uint prev = GetPrevDriverRoute(ojed_route);
        driver->path[ojed_route].distance[0] = (driver->path[ojed_route].pos[0] - driver->path[prev].pos[0]).Magnitude();
        if (unknown_47)
        {
            CreateDriverPath(unknown_45);
            unknown_47 = false;
        }
        if (driver->next_node > ojed_route + 1)
        {
            EndOjed();
            return;
        }
        driver->next_node = ojed_route;
        if (!driver->blocking_car)
        {
            S_vector a = car->pos;
            S_vector b = ojed_car->pos;
            S_vector d = b - a;
            if (d.x * d.x + d.y * d.y + d.z * d.z > 16.0f && !ojed_steps && ojed_car->speed * 1.2f > car->speed)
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
    driver->next_node = ojed_route;
    driver->follow_path = true;
    driver->unknown_1fc = NULL;
    float best = (driver->path[driver->next_node].pos[0] - car->GetAIPos(true)).Square();
    uint best_node = driver->next_node;
    uint node = GetPrevDriverRoute();
    for (int i = 0; i < ojed_skipped; i++)
    {
        float dist = (driver->path[node].pos[0] - car->GetAIPos(true)).Square();
        if (dist < best)
        {
            best = dist;
            best_node = node;
        }
        node = GetPrevDriverRoute(node);
    }
    driver->next_node = best_node;
    uint next = GetNextDriverRoute();
    S_vector dir = driver->path[driver->next_node].pos[0] - driver->path[next].pos[0];
    if (dir.Dot(driver->path[driver->next_node].pos[0] - car->GetAIPos(true)) > 0.0f)
        driver->next_node = next;
}

// FUNCTION: GAME 0x553d50
void C_opponent::ObjzTestNodeValidCars(S_car_node &node)
{
    for (uint i = 0; i < C_actor::global_actors.size(); i++)
    {
        C_actor *actor = C_actor::global_actors[i];
        if (actor->type == ACTOR_CAR && car != actor && actor != ojed_car)
        {
            const S_matrix &m = actor->frame->GetMatrix();
            S_matrix inv = m;
            inv.Inverse(S_matrix(m));
            S_vector p = node.pos[0] * inv;
            I3D_bvolume bvol;
            actor->frame->GetHRBoundVolume(bvol);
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
void C_opponent::ObjzTestNodeValid(S_car_node &node, uint a)
{
    if (!driver)
        return;
    S_vector2 pos(driver->path[a].pos[0].x, driver->path[a].pos[0].z);
    S_vector2 rel(node.pos[0].x - driver->path[a].pos[0].x, node.pos[0].z - driver->path[a].pos[0].z);
    uint prev = GetPrevDriverRoute(a);
    S_vector a1 = CRacing->GetCurrentCircuit()->paths_a[a]->GetPos();
    S_vector a2 = CRacing->GetCurrentCircuit()->paths_a[prev]->GetPos();
    S_vector b1 = CRacing->GetCurrentCircuit()->paths_b[a]->GetPos();
    S_vector b2 = CRacing->GetCurrentCircuit()->paths_b[prev]->GetPos();
    S_vector2 start(a1.x, a1.z);
    S_vector2 dir(a2.x - a1.x, a2.z - a1.z);
    S_vector2 hit;
    if (PrusecikUsecek(pos, rel, start, dir, hit, -0.1f, 1.1f, 0.0f, 1.0f) ||
        PrusecikUsecek(pos, rel, S_vector2(b1.x, b1.z), S_vector2(b2.x - b1.x, b2.z - b1.z), hit, -0.1f, 1.1f, 0.0f, 1.0f))
        ojed_flags |= ojed_state;
}

// FUNCTION: GAME 0x554050
void C_opponent::OjedMeZePredu(C_car *other)
{
    S_vector p1, p2, p3, p4;

    float width = max(other->speed, driver->path[ojed_route].speed);
    ojed_car->GetNavigationPoints(car->GetVehicleSize(true).x + 0.3f, p1, p2, p3, p4);
    p1 *= ojed_car->frame->GetMatrix();
    p2 *= ojed_car->frame->GetMatrix();
    p3 *= ojed_car->frame->GetMatrix();
    p4 *= ojed_car->frame->GetMatrix();
    if ((ojed_flags & OJED_UNKNOWN_40) && (ojed_flags & OJED_UNKNOWN_80))
    {
        EndOjed();
        return;
    }
    S_vector2 me(car->GetPos().x, car->GetPos().z);
    S_vector2 pos(other->GetPos().x, other->GetPos().z);
    S_vector2 dir(other->GetDir().x, other->GetDir().z);
    if ((me.DistanceToLine(pos, dir) > 0.0f && !(ojed_flags & OJED_UNKNOWN_40)) || (ojed_flags & OJED_UNKNOWN_80))
    {
        ojed_state = OJED_UNKNOWN_40;
        FillObjzNode(p1, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p3, width, p1, &ojed_node2);
    }
    else
    {
        ojed_state = OJED_UNKNOWN_80;
        FillObjzNode(p2, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p4, width, p2, &ojed_node2);
    }
}

// FUNCTION: GAME 0x554360
void C_opponent::OjedMeZleva(C_car *other)
{
    S_vector p1, p2, p3, p4;

    float width = max(other->speed, driver->path[ojed_route].speed);
    ojed_car->GetNavigationPoints(car->GetVehicleSize(true).x + 0.3f, p1, p2, p3, p4);
    p1 *= ojed_car->frame->GetMatrix();
    p2 *= ojed_car->frame->GetMatrix();
    p3 *= ojed_car->frame->GetMatrix();
    p4 *= ojed_car->frame->GetMatrix();
    if ((ojed_flags & OJED_UNKNOWN_100) && (ojed_flags & OJED_UNKNOWN_400))
    {
        EndOjed();
        return;
    }
    S_vector2 me(car->GetPos().x, car->GetPos().z);
    S_vector2 pos(other->GetPos().x, other->GetPos().z);
    S_vector2 dir(other->GetDir().z, -other->GetDir().x);
    if ((me.DistanceToLine(pos, dir) < 0.0f && !(ojed_flags & OJED_UNKNOWN_100)) || (ojed_flags & OJED_UNKNOWN_400))
    {
        ojed_state = OJED_UNKNOWN_100;
        FillObjzNode(p3, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p4, width, p3, &ojed_node2);
    }
    else
    {
        ojed_state = OJED_UNKNOWN_400;
        FillObjzNode(p1, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p2, width, p1, &ojed_node2);
    }
}

// FUNCTION: GAME 0x554680
void C_opponent::OjedMeZprava(C_car *other)
{
    S_vector p1, p2, p3, p4;

    float width = max(other->speed, driver->path[ojed_route].speed);
    ojed_car->GetNavigationPoints(car->GetVehicleSize(true).x + 0.3f, p1, p2, p3, p4);
    p1 *= ojed_car->frame->GetMatrix();
    p2 *= ojed_car->frame->GetMatrix();
    p3 *= ojed_car->frame->GetMatrix();
    p4 *= ojed_car->frame->GetMatrix();
    if ((ojed_flags & OJED_UNKNOWN_800) && (ojed_flags & OJED_UNKNOWN_200))
    {
        EndOjed();
        return;
    }
    S_vector2 me(car->GetPos().x, car->GetPos().z);
    S_vector2 pos(other->GetPos().x, other->GetPos().z);
    S_vector2 dir(other->GetDir().z, -other->GetDir().x);
    if ((me.DistanceToLine(pos, dir) > 0.0f && !(ojed_flags & OJED_UNKNOWN_800)) || (ojed_flags & OJED_UNKNOWN_200))
    {
        ojed_state = OJED_UNKNOWN_800;
        FillObjzNode(p2, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p1, width, p2, &ojed_node2);
    }
    else
    {
        ojed_state = OJED_UNKNOWN_200;
        FillObjzNode(p4, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p3, width, p4, &ojed_node2);
    }
}

// FUNCTION: GAME 0x5549a0
void C_opponent::OjedMeZeZadu(C_car *other)
{
    S_vector p1, p2, p3, p4;

    float width = max(other->speed, driver->path[ojed_route].speed);
    ojed_car->GetNavigationPoints(car->GetVehicleSize(true).x + 0.3f, p1, p2, p3, p4);
    p1 *= ojed_car->frame->GetMatrix();
    p2 *= ojed_car->frame->GetMatrix();
    p3 *= ojed_car->frame->GetMatrix();
    p4 *= ojed_car->frame->GetMatrix();
    if ((ojed_flags & OJED_UNKNOWN_20) && (ojed_flags & OJED_UNKNOWN_1))
    {
        EndOjed();
        return;
    }
    S_vector2 me(car->GetPos().x, car->GetPos().z);
    S_vector2 pos(other->GetPos().x, other->GetPos().z);
    S_vector2 dir(other->GetDir().x, other->GetDir().z);
    if ((me.DistanceToLine(pos, dir) < 0.0f && !(ojed_flags & OJED_UNKNOWN_20)) || (ojed_flags & OJED_UNKNOWN_1))
    {
        ojed_state = OJED_UNKNOWN_20;
        FillObjzNode(p4, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p2, width, p4, &ojed_node2);
    }
    else
    {
        ojed_state = OJED_UNKNOWN_1;
        FillObjzNode(p3, width, driver->path[GetPrevDriverRoute(ojed_route)].pos[0], &ojed_node1);
        FillObjzNode(p1, width, p3, &ojed_node2);
    }
}

// FUNCTION: GAME 0x554cc0
void C_opponent::Ojed(C_car *other)
{
    ojed_flags = 0;
    ojed_car = other;
    do {
        S_vector2 v(ojed_car->GetPos().x - car->GetPos().x, ojed_car->GetPos().z - car->GetPos().z);
        S_vector2 other_dir(ojed_car->GetDir().x, ojed_car->GetDir().z);
        float angle1 = AngleTo2(other_dir, v);
        if (angle1 < 0.0f)
            angle1 += 2 * PI;
        v = S_vector2(car->GetDir().x, car->GetDir().z);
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

        float dot = (driver->path[GetNextDriverRoute()].pos[0] - driver->path[driver->next_node].pos[0])
                        .Dot(driver->path[driver->next_node].pos[0] - ojed_node2.pos[0]);
        float node_dist2 = (driver->path[driver->next_node].pos[0] - ojed_node2.pos[0]).Square();
        float car_dist2 = (driver->path[driver->next_node].pos[0] - car->GetPos()).Square()
                          - (ojed_car->GetPos() - car->GetPos()).Square();
        while ((dot < 0.0f || node_dist2 < 64.0f) && car_dist2 < 400.0f)
        {
            driver->next_node = GetNextDriverRoute();
            dot = (driver->path[GetNextDriverRoute()].pos[0] - driver->path[driver->next_node].pos[0])
                      .Dot(driver->path[driver->next_node].pos[0] - ojed_node2.pos[0]);
            node_dist2 = (driver->path[driver->next_node].pos[0] - ojed_node2.pos[0]).Square();
            ojed_skipped++;
            car_dist2 = (driver->path[driver->next_node].pos[0] - car->GetPos()).Square()
                        - (ojed_car->GetPos() - car->GetPos()).Square();
        }

        uint k = ojed_test_node;
        while ((driver->path[GetNextDriverRoute(k)].pos[0] - driver->path[k].pos[0])
                   .Dot(driver->path[k].pos[0] - ojed_node2.pos[0])
               < 0.0f)
            k = GetNextDriverRoute(k);
        uint m = ojed_test_node;
        while ((driver->path[GetNextDriverRoute(m)].pos[0] - driver->path[m].pos[0])
                   .Dot(driver->path[m].pos[0] - ojed_node1.pos[0])
               < 0.0f)
            m = GetNextDriverRoute(m);
        ojed_test_node = m;
        ObjzTestNodeValid(ojed_node1, m);
        ObjzTestNodeValid(ojed_node2, k);
        ObjzTestNodeValidCars(ojed_node1);
        ObjzTestNodeValidCars(ojed_node2);
    } while (ojed_flags & ojed_state);

    driver->unknown_1fc = driver->blocking_car;
    driver->path.insert(driver->path.begin() + driver->next_node, ojed_node2);
    driver->path.insert(driver->path.begin() + driver->next_node, ojed_node1);
    ojed_end_node = driver->next_node + 2;
    driver->follow_path = false;
    ojed_route = driver->next_node;
    driver->path[ojed_end_node].distance[0] = (driver->path[ojed_end_node].pos[0] - ojed_node2.pos[0]).Magnitude();
    driver->path[ojed_route].distance[0]
        = (driver->path[GetPrevDriverRoute(ojed_route)].pos[0] - driver->path[ojed_route].pos[0]).Magnitude();

    S_car_node *node = &driver->path[driver->next_node];
    float dist2 = (node->pos[0] - car->GetAIPos(true)).Square();
    S_vector to_node = node->pos[0] - car->GetPos();
    ojed_steps = 0;
    float reach2 = driver->path[driver->next_node].reach_radius * driver->path[driver->next_node].reach_radius;
    while (dist2 < reach2 || to_node.Dot(car->velocity) < 0.0f)
    {
        driver->next_node++;
        if (driver->next_node == driver->path.size())
            driver->next_node = 0;
        dist2 = (driver->path[driver->next_node].pos[0] - car->GetAIPos(true)).Square();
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
    node->unknown_54 = true;
}

// FUNCTION: GAME 0x555d00
uint C_opponent::GetNextDriverRoute()
{
    uint result = 0;
    if (driver)
    {
        result = driver->next_node + 1;
        if (result == driver->path.size())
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
        result = driver->next_node - 1;
        if (result == -1)
            result = driver->path.size() - 1;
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
        if (result == driver->path.size())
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
            index = driver->path.size() - 1;
    }
    return index;
}

// Whether a counter that grows by the frame's time has passed its period, which it then leaves
static inline bool TimerPassed(uint &counter, const uint &period, uint time)
{
    counter += time;
    if (counter > period)
    {
        counter -= period;
        return true;
    }
    return false;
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
    switch (unknown_2b4)
    {
    case 0:
        if (mission_race && !unknown_2)
        {
            GM_Menu::ExecuteMenu(new GM_DamageDifficulty, false, true);
            unknown_2 = true;
            for (i = 0; i < num_opponents; i++)
            {
                C_car *car = opponents[i]->car;
                if (car && !CRacing->damage)
                    car->unbreakable = CARF_UNBREAKABLE;
            }
            if (CRacing->damage)
            {
                mafiaIndicators.show_flags |= INDF_CAR_DAMAGE;
                mafiaIndicators.car_damage = 0.0f;
            } else
                mafiaIndicators.show_flags &= ~INDF_CAR_DAMAGE;
        }
        if (TimerPassed(unknown_2ac, unknown_2b0, time))
        {
            mafiaIndicators.RaceSetStartFlag(unknown_2b8);
            unknown_2b8++;
            if (unknown_2b8 == 4)
            {
                for (i = 0; i < opponent_count; i++)
                {
                    C_car *car = opponents[i]->car;
                    if (car)
                        car->locks--;
                }
                unknown_2b4 = 1;
                unknown_2a8 = timeGetTime();
                if (mission_race)
                {
                    if (opponents[0]->driver)
                    {
                        delete opponents[0]->driver;
                        opponents[0]->driver = NULL;
                        act_mission->game->DelDriverMan(opponents[0]->human_model);
                        opponents[0]->car->SetPower(0.0f, true);
                        opponents[0]->car->SetBrake(0.0f);
                    }
                    opponents[0]->SetDeath(true);
                }
            }
            unknown_2ac = 0;
            unknown_2b0 = 1000;
        }
        break;
    case 1:
        unknown_2a0 = timeGetTime() - unknown_2a8;
        mafiaIndicators.RaceSetTime(unknown_2a0);
        mafiaIndicators.RaceSetLapTime(unknown_2a0 - human_opponent.unknown_3c);
        if (TimerPassed(unknown_2ac, unknown_2b0, time))
        {
            unknown_2ac = 0;
            unknown_2b0 = 500;
            if (race_mode == RACE_MODE_QUALIFYING)
            {
                DoGates(&human_opponent);
                human_opponent.unknown_5c = 1;
                mafiaIndicators.RaceSetPosition(1, opponent_count);
                if (human_opponent.human && !human_opponent.dead)
                {
                    if (human_opponent.human->dead || human_opponent.car->act_state == ACTSTATE_NONE)
                        human_opponent.SetDeath(true);
                }
            }
            else
            {
                for (i = 0; i < opponent_count; i++)
                    DoGates(opponents[i]);
                qsort(opponents, opponent_count, 4, comparePos);
                for (i = 0; i < opponent_count; i++)
                {
                    opponents[i]->unknown_5c = i + 1;
                    if (opponents[i] == &human_opponent)
                        mafiaIndicators.RaceSetPosition(human_opponent.unknown_5c, opponent_count);
                }
                for (i = 0; i < opponent_count; i++)
                {
                    C_opponent *opponent = opponents[i];
                    if (opponent->human && !opponent->dead
                        && (opponent->human->dead || opponent->car->act_state == ACTSTATE_NONE) && !opponent->finished)
                    {
                        opponent->SetDeath(true);
                        i = 0;
                    }
                    opponent = opponents[i];
                    if (opponent->driver && !opponent->dead && opponent->car->act_state == ACTSTATE_NONE
                        && !opponent->finished)
                    {
                        opponent->SetDeath(true);
                        i = 0;
                    }
                }
            }
            if ((human_opponent.gate->pos - human_opponent.car->GetPos()).Dot(human_opponent.car->velocity) < 0.0f)
            {
                if (!unknown_2bc)
                    unknown_2bc = unknown_2a0;
            } else
                unknown_2bc = 0;
            if (unknown_2bc && unknown_2a0 - unknown_2bc > 5000 && !human_opponent.finished)
                mafiaIndicators.show_flags |= INDF_RACE_WRONG;
            else
                mafiaIndicators.show_flags &= ~INDF_RACE_WRONG;
            if (CRacing->damage && human_opponent.car)
                mafiaIndicators.car_damage = 1.0f - human_opponent.car->ShowCarEnergy();
        }
        if (TimerPassed(unknown_680, unknown_684, time))
        {
            unknown_680 = 0;
            unknown_684 = 500;
            UpdateDriverPowerC();
        }
        break;
    }
    if (!human_opponent.finished)
    {
        C_car *car = human_opponent.car;
        float speed = car->speed;
        TickSegments(time, car->GetPos(), unknown_644 - car->GetPos(), speed);
    }
    for (i = 0; i < opponent_count; i++)
        unknown_644 = human_opponent.car->GetPos();
    if (unknown_2d0)
    {
        if (TimerPassed(unknown_2cc, unknown_2d0, time))
            CRacing->SetRCamIndex(CRacing->rcam_index + 1);
    }
}

// FUNCTION: GAME 0x5564e0
void C_opponent::Finish(uint a, uint b)
{
    char text[0x28];

    finished = true;
    id = a;
    race_time = b;
    sprintf(text, "%u %s", a, name);
    if (CRacing->race_type == RACE_TYPE_CHAMPIONSHIP && CRacing->race_mode == RACE_MODE_RACE)
    {
        uint i = 0;
        while (i < CRacing->GetOpponentCount() && CRacing->champ_opponents[i] != this)
            i++;
        if (dead)
            CRacing->current_champ_circuit->SetFinalPos(i, 0);
        else
            CRacing->current_champ_circuit->SetFinalPos(i, a);
        CRacing->FillChampResults();
    }
    if (!CRacing->human_opponent.finished)
        mafiaIndicators.RaceFlashText(text, 2.0f);
}

// FUNCTION: GAME 0x556590
void C_racing::FlushText(char *text, uint a, uint b)
{
    char buffer[0x34];

    if (text)
        sprintf(buffer, "%s~%s %d:%02d:%03d", text, textDatabase.GetText(a), b / 1000 / 60, b / 1000 % 60, b % 1000);
    else
        sprintf(buffer, "%s %d:%02d:%03d", textDatabase.GetText(a), b / 1000 / 60, b / 1000 % 60, b % 1000);
    if (!CRacing->human_opponent.finished)
        mafiaIndicators.RaceFlashText(buffer, 2.0f);
}

// FUNCTION: GAME 0x556640
bool C_racing::TestBestLap(C_opponent *opponent, uint time)
{
    time -= opponent->unknown_3c;
    if (time < opponent->best_lap_time || !opponent->best_lap_time)
        opponent->best_lap_time = time;
    char *text = NULL;
    if (opponent->unknown_64 == laps - 1)
        text = textDatabase.GetText(0x320);
    std::vector<C_best_time *> &times = GetCurrentCircuit()->best_times;
    if (times.size() == 0)
    {
        C_best_time *best = new C_best_time(opponent->name, time, opponent->car_id);
        times.push_back(best);
        if (!opponent->best_lap_record || opponent->best_lap_record->time > best->time)
            opponent->best_lap_record = best;
        if (opponent == &human_opponent && !opponent->finished)
            FlushText(text, 0x322, best->time);
        mafiaIndicators.RaceSetBestTime(current_circuit->best_times[0]->time);
        return true;
    }
    std::vector<C_best_time *>::iterator it = times.begin();
    while (it != times.end())
    {
        if (time < (*it)->time)
        {
            C_best_time *best = new C_best_time(opponent->name, time, opponent->car_id);
            if (opponent == &human_opponent)
            {
                if (it == times.begin() && !opponent->finished)
                    FlushText(text, 0x322, best->time);
                else
                    FlushText(text, 0x323, best->time);
            }
            times.insert(it, best);
            if (times.size() > 12)
                times.pop_back();
            if (!opponent->best_lap_record || opponent->best_lap_record->time > best->time)
                opponent->best_lap_record = best;
            mafiaIndicators.RaceSetBestTime(current_circuit->best_times[0]->time);
            return true;
        }
        it++;
    }
    if (times.size() < 12)
    {
        C_best_time *best = new C_best_time(opponent->name, time, opponent->car_id);
        if (!opponent->best_lap_record || opponent->best_lap_record->time > best->time)
            opponent->best_lap_record = best;
        times.push_back(best);
        mafiaIndicators.RaceSetBestTime(current_circuit->best_times[0]->time);
        if (opponent == &human_opponent)
            FlushText(text, 0x323, best->time);
        return true;
    }
    if (opponent == &human_opponent && !opponent->finished)
        FlushText(text, 0x323, time);
    return false;
}

// FUNCTION: GAME 0x556960
bool C_racing::TestBestRace(C_opponent *opponent)
{
    std::vector<C_best_time *> &times = current_champ_circuit->best_times;
    if (times.size() == 0)
    {
        C_best_time *best = new C_best_time(opponent->name, unknown_2a0, opponent->car_id);
        times.push_back(best);
        opponent->best_race_record = best;
        return true;
    }
    std::vector<C_best_time *>::iterator it = times.begin();
    while (it != times.end())
    {
        if (unknown_2a0 < (*it)->time)
        {
            C_best_time *best = new C_best_time(opponent->name, unknown_2a0, opponent->car_id);
            times.insert(it, best);
            if (times.size() > 10)
                times.pop_back();
            opponent->best_race_record = best;
            return true;
        }
        it++;
    }
    if (times.size() < 10)
    {
        C_best_time *best = new C_best_time(opponent->name, unknown_2a0, opponent->car_id);
        times.push_back(best);
        opponent->best_race_record = best;
        return true;
    }
    return false;
}





// FUNCTION: GAME 0x556b20
bool C_racing::EndRace()
{
    uint i;

    if (CRacing->opponents[0]->car)
        CRacing->SetRCamIndex(0);
    if (human_opponent.car)
    {
        if (!human_opponent.dead)
        {
            human_opponent.CreateDriver(false);
            human_opponent.driver->next_node = 1;
        }
        ((C_player *)human_opponent.human)->LockControls(true);
        human_opponent.car->SetOwner(NULL, 0, 0.0f);
        human_opponent.car->SetOwner(NULL, 1, 10.0f);
    }
    replay = false;
    SaveBestTimes();
    switch (race_mode)
    {
    case 1:
        laps = unknown_290;
        repeat_race = false;
        return true;
    case 2:
        GenerateQualification();
        if (human_opponent.dead)
            human_opponent.qtime = -1;
        num_opponents = champ_opponent_count + 1;
        qsort(opponents, num_opponents, 4, compareQtime);
        for (i = 0; i < num_opponents; i++)
        {
            opponents[i]->unknown_5c = i + 1;
            opponents[i]->id = i + 1;
            opponents[i]->finished = true;
        }
        break;
    case 3:
        if (race_type == RACE_TYPE_CHAMPIONSHIP && (uint)human_opponent.id < 4)
        {
            current_champ_circuit->SetLockState(ER_LOCK_PASSED);
            for (i = 0; i < current_champ->circuits.size(); i++)
            {
                if (current_champ_circuit == current_champ->circuits[i])
                {
                    if (i + 1 < current_champ->circuits.size())
                    {
                        C_champ_circuit *next = current_champ->circuits[i + 1];
                        if (next->lock_state)
                            next->SetLockState(ER_LOCK_OPEN);
                    }
                    else
                    {
                        if (current_champ->results[0].opponent == &human_opponent)
                        {
                            uint j;
                            for (j = 0; j < champs.size(); j++)
                            {
                                if (champs[j] == current_champ)
                                    break;
                            }
                            if (j < champs.size())
                            {
                                if (j + 1 < champs.size())
                                {
                                    if (champs[j + 1]->lock_state)
                                        champs[j + 1]->lock_state = ER_LOCK_OPEN;
                                    if (champs[j + 1]->circuits.size())
                                    {
                                        if (champs[j + 1]->circuits[0]->lock_state)
                                            champs[j + 1]->circuits[0]->SetLockState(ER_LOCK_OPEN);
                                    }
                                }
                                champs[j]->lock_state = ER_LOCK_PASSED;
                                unknown_2c0 = champs[j]->unknown_dc;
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
        switch (GM_Menu::ExecuteMenu(menu, true, true))
        {
        case RACEMENU_RESULT_CONTINUE:
            laps = unknown_290;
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
        case RACEMENU_RESULT_RETRY:
            repeat_race = true;
            return true;
        case RACEMENU_RESULT_33:
            current_champ_circuit->FinalPositionsSet();
            FillChampResults();
            SaveChampsProfile();
            if (unknown_2c0 && unknown_2c0 != -1)
            {
                mafiaLoadSave.RaceCarsAddWin(unknown_2c0);
                menu = new GM_BonusCar(unknown_2c0);
                break;
            }
            repeat_race = false;
            return true;
        case RACEMENU_RESULT_34:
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
    human_opponent.qtime = -1;
}

// FUNCTION: GAME 0x556f80
void C_racing::GenerateQualification()
{
    mafiaCarDatabase.LoadDetails();
    for (uint i = 0; i < champ_opponent_count; i++)
    {
        uint time = GetSegmentTotalTime(GetSegmentIdFromCarIdG(champ_opponents[i]->car_id));
        float spread = GetDifficulty2() * .15f;
        spread += rnd() * .15f;
        time = (uint)((spread + .85) * time);
        champ_opponents[i]->qtime = time;
        champ_opponents[i]->race_time = time;
        opponents[i + 1] = champ_opponents[i];
    }
    mafiaCarDatabase.UnloadDetails();
}

// FUNCTION: GAME 0x557030
float C_racing::GetDifficulty2()
{
    switch (difficulty)
    {
    case 0:
        return 0.0f;
    case 1:
        return 0.2f;
    case 2:
        return 0.5f;
    case 3:
        return 0.8f;
    case 4:
        return 1.0f;
    }
    return 1.0f;
}

// FUNCTION: GAME 0x557080
void C_racing::GetPowerCoeffByDifficulty(float &a, float &b)
{
    switch (difficulty)
    {
    case 0:
        a = 0.6f;
        b = 0.6f;
        break;
    case 1:
        a = 0.8f;
        b = 0.8f;
        break;
    case 2:
        a = 1.0f;
        b = 1.0f;
        break;
    case 3:
        a = 1.2f;
        b = 1.3f;
        break;
    case 4:
        a = 1.3f;
        b = 1.4f;
        break;
    }
}

// FUNCTION: GAME 0x557120
void C_racing::StartTimer()
{
    unknown_2a4 = timeGetTime();
}

// FUNCTION: GAME 0x557140
void C_racing::AddElapsedTime()
{
    unknown_2a4 = timeGetTime() - unknown_2a4;
    unknown_2a8 += unknown_2a4;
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
    for (int i = 0; i < 21; i++)
    {
        if (results[i].opponent == opponent)
            return results[i].points;
    }
    return 0;
}

// FUNCTION: GAME 0x5571b0
uint C_championship::GetChampionshipPos(C_opponent *opponent)
{
    for (int i = 0; i < 21; i++)
    {
        if (results[i].opponent == opponent)
            return i + 1;
    }
    return 0;
}

// FUNCTION: GAME 0x5571d0
void C_racing::LoadReplay(uint size, void *data)
{
    uint count = (size - 8) / 0x24 - 1;
    uint *p = (uint *)data;
    laps = p[0];
    race_mode = p[1];
    human_opponent.car_id = p[2];
    human_opponent.driver_model = p[3];
    ClearOpponents();
    uint *s = p + 0xb;
    for (uint i = 0; i < count; i++)
    {
        uint car = *s++;
        C_opponent *opponent = new C_opponent(car);
        FillOpponentNameModel(opponent, -1);
        champ_opponents[i] = opponent;
        champ_opponent_count++;
        *s = champ_opponents[i]->driver_model;
        s += 8;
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
    return mafiaCarDatabase.GetCar(car_id)->unknown_a4;
}

// FUNCTION: GAME 0x557300
bool PrusecikPrimek(S_vector2 &a, S_vector2 &b, S_vector2 &c, S_vector2 &d, S_vector2 &e, float &f, float &g)
{
    float cross = b.x * d.y - b.y * d.x;
    if (IsAbsMrgZero(cross))
        return false;
    f = ((a.y - c.y) * d.x - (a.x - c.x) * d.y) / cross;
    e.x = a.x + b.x * f;
    e.y = a.y + b.y * f;
    if (d.x != 0.0f)
    {
        g = (e.x - c.x) / d.x;
        return true;
    }
    if (d.y != 0.0f)
    {
        g = (e.y - c.y) / d.y;
        return true;
    }
    return false;
}

// FUNCTION: GAME 0x5573d0
bool PrusecikUsecek(const S_vector2 &a, const S_vector2 &b, const S_vector2 &c, const S_vector2 &d, S_vector2 &e, float f, float g, float h, float i)
{
    float cross = d.y * b.x - d.x * b.y;
    if (IsAbsMrgZero(cross))
        return false;
    float t = ((a.y - c.y) * d.x - (a.x - c.x) * d.y) / cross;
    if (t > f && t < g)
    {
        e.x = a.x + b.x * t;
        e.y = a.y + b.y * t;
        float s;
        if (d.x != 0.0f)
            s = (e.x - c.x) / d.x;
        else if (d.y != 0.0f)
            s = (e.y - c.y) / d.y;
        else
            return false;
        if (s > h && s < i)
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
    int place;
    for (place = 1; place <= 3; place++)
    {
        for (uint i = 0; i < (uint)opponent_count; i++)
        {
            if (opponents[i]->id != place)
                continue;
            podium_frames[place - 1] = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            const char *name = opponents[i]->human_model->GetFileName();
            const char *file = strrchr(name, '\\');
            if (file)
                file++;
            if (model_cache.Open(podium_frames[place - 1], file, 0, NULL, NULL, NULL) == I3D_OK)
            {
                C_human *human = new C_human;
                C_actor **holder = new C_actor *;
                *holder = human;
                SetFrameActor(podium_frames[place - 1], holder);
                char buf[0x100];
                // STRING: GAME 0x63652c
                sprintf(buf, "FMVZavod0%i", place);
                podium_frames[place - 1]->SetName(buf);
                if (human->Init(podium_frames[place - 1]))
                {
                    act_mission->game->AddTemporaryActor(human);
                    act_mission->AddActor(human, true);
                    podium_actors[place - 1] = human;
                }
                else
                {
                    human->Release();
                    podium_frames[place - 1]->Release();
                    podium_frames[place - 1] = NULL;
                }
            }
            else
            {
                podium_frames[place - 1]->Release();
                podium_frames[place - 1] = NULL;
            }
            break;
        }
    }
    for (place = 1; place <= 3; place++)
    {
        for (uint i = 0; i < (uint)opponent_count; i++)
        {
            if (opponents[i]->id != place)
                continue;
            podium_frames[place + 2] = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            const char *name = opponents[i]->car_model->GetFileName();
            const char *file = strrchr(name, '\\');
            if (file)
                file++;
            if (model_cache.Open(podium_frames[place + 2], file, 0, NULL, NULL, NULL) == I3D_OK)
            {
                C_car *car = new C_car;
                C_actor **holder = new C_actor *;
                *holder = car;
                SetFrameActor(podium_frames[place + 2], holder);
                char buf[0x100];
                // STRING: GAME 0x636520
                sprintf(buf, "FMVcar0%i", place);
                podium_frames[place + 2]->SetName(buf);
                if (car->Init(podium_frames[place + 2]))
                {
                    act_mission->game->AddTemporaryActor(car);
                    act_mission->AddActor(car, true);
                    podium_actors[place + 2] = car;
                }
                else
                {
                    car->Release();
                    podium_frames[place + 2]->Release();
                    podium_frames[place + 2] = NULL;
                }
            }
            else
            {
                podium_frames[place + 2]->Release();
                podium_frames[place + 2] = NULL;
            }
            break;
        }
    }
}

// FUNCTION: GAME 0x557d00
void C_racing::DeletePodium()
{
    for (int i = 0; i < 6; i++)
    {
        if (podium_actors[i])
        {
            act_mission->game->InvalidateActor(podium_actors[i], false);
            act_mission->game->InternTempActDel(podium_actors[i]);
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
        if (!opponents[i]->dead)
        {
            if (place <= opponents[i]->id)
                place = opponents[i]->id + 1;
        }
    }
    for (uint j = 0; j < opponent_count; j++)
    {
        if (!opponents[j]->finished)
        {
            opponents[j]->finished = true;
            opponents[j]->id = place;
            place++;
        }
    }
}

// FUNCTION: GAME 0x557dd0
int C_racing::TestGate(C_opponent *opponent)
{
    S_vector pos = opponent->car->GetAIPos(true);
    if (opponent->car)
    {
        C_racing_gate *gate = opponent->gate;
        if (InternTestGate(gate, pos, opponent->unknown_4c))
            return 0;
        gate = opponent->gate;
        if (InternTestGate(gate->next, pos, opponent->unknown_4c))
            return 1;
        gate = opponent->gate;
        if (InternTestGate(gate->prev, pos, opponent->unknown_4c))
            return -1;
    }
    return -100;
}

// FUNCTION: GAME 0x557e80
int C_racing::TestAllGates(C_opponent *opponent)
{
    S_vector pos = opponent->car->GetAIPos(true);
    for (uint i = 0; i < current_circuit->gates.size(); i++)
    {
        C_racing_gate *gate = current_circuit->gates[i];
        if (InternTestGate(gate, pos, opponent->unknown_4c))
            return i;
    }
    return -1;
}

// FUNCTION: GAME 0x557f00
bool C_racing::InternTestGate(C_racing_gate *gate, S_vector &pos, float &t)
{
    C_racing_gate *prev = gate->prev;
    C_web_node *prev_to = prev->side_node;
    S_vector2 a(prev_to->GetPos().x, prev_to->GetPos().z);
    C_web_node *from = gate->node;
    S_vector2 b(from->GetPos().x, from->GetPos().z);
    S_vector dir = prev_to->GetPos() - prev->node->GetPos();
    S_vector2 n1(dir.z, -dir.x);
    float len = n1.Magnitude();
    if (len > MRG_ZERO)
    {
        n1.x /= len;
        n1.y /= len;
    }
    dir = gate->side_node->GetPos() - from->GetPos();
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
    char text[0x24];
    switch (TestGate(opponent))
    {
    case 1:
    {
        C_racing_gate *old_gate = opponent->gate;
        if (old_gate->number == GetCurrentCircuit()->gates.size() / 2)
            opponent->unknown_47 = true;
        if (opponent->gate == GetCurrentCircuit()->GetFirstGate() && !opponent->unknown_45)
        {
            opponent->unknown_64++;
            if (opponent == &human_opponent)
                mafiaIndicators.RaceSetLaps(human_opponent.unknown_64 + 1, laps);
            if (opponent->unknown_46)
                TestBestLap(opponent, unknown_2a0);
            else
                opponent->unknown_46 = true;
            if (race_mode == RACE_MODE_QUALIFYING && opponent == &human_opponent)
                opponent->qtime = unknown_2a0 - opponent->unknown_3c;
            opponent->unknown_3c = unknown_2a0;
            if (opponent->unknown_64 == laps)
            {
                if (race_mode == RACE_MODE_RACE && race_type == RACE_TYPE_CHAMPIONSHIP)
                    TestBestRace(opponent);
                opponent->Finish(opponent->unknown_5c, unknown_2a0);
            }
        }
        for (uint i = 0; i < current_circuit->gates.size(); i++)
            current_circuit->gates[i]->pass_time = 0;
        C_racing_gate *gate = opponent->gate;
        if (gate->timed)
        {
            if (gate->pass_time == 0)
            {
                uint lap = unknown_2a0 - opponent->unknown_3c;
                gate->pass_time = lap;
                if (opponent == &human_opponent && !opponent->finished)
                {
                    // STRING: GAME 0x6364c8
                    sprintf(text, "%s %d:%02d:%03d", textDatabase.GetText(0x321), lap / 1000 / 60, lap / 1000 % 60, lap % 1000);
                    if (!CRacing->human_opponent.finished)
                        mafiaIndicators.RaceFlashText(text, 2.0f);
                }
                opponent->gate->pass_time = lap;
            }
            else if (opponent == &human_opponent && !opponent->finished)
            {
                uint lap = unknown_2a0 - opponent->unknown_3c;
                uint diff = abs((int)(gate->pass_time - lap));
                uint ms = lap % 1000;
                // STRING: GAME 0x636538
                sprintf(text, "%s %d:%02d:%03d  -%d:%02d:%03d", textDatabase.GetText(0x321), lap / 1000 / 60, lap / 1000 % 60, ms, diff / 1000 / 60, diff / 1000 % 60, ms);
                if (!CRacing->human_opponent.finished)
                    mafiaIndicators.RaceFlashText(text, 2.0f);
            }
        }
        C_racing_gate *next = old_gate->next;
        opponent->gate = next;
        if (next == GetCurrentCircuit()->GetFirstGate()->next->next)
        {
            opponent->unknown_45 = false;
            opponent->unknown_46 = true;
            if (opponent->driver)
                opponent->unknown_47 = true;
        }
        break;
    }
    case -1:
    {
        C_racing_gate *prev = opponent->gate->prev;
        if (prev == GetCurrentCircuit()->GetFirstGate())
        {
            opponent->unknown_64--;
            if (opponent == &human_opponent)
                mafiaIndicators.RaceSetLaps(human_opponent.unknown_64 + 1, laps);
            opponent->unknown_45 = false;
            opponent->unknown_46 = false;
        }
        opponent->gate = prev;
        break;
    }
    case -100:
    {
        int index = TestAllGates(opponent);
        if (index != -1)
            opponent->gate = current_circuit->gates[index];
        break;
    }
    }
}

// FUNCTION: GAME 0x5584d0
bool C_racing::IsLastChampCircuit()
{
    C_championship *champ = current_champ;
    if (champ->circuits.size() && current_champ_circuit == champ->circuits[champ->circuits.size() - 1])
        return true;
    return false;
}

// FUNCTION: GAME 0x558520
void C_racing::UpdateDriverPowerC()
{
    float a, b;
    for (uint i = 0; i < opponent_count; i++)
    {
        C_opponent *opponent = opponents[i];
        if (opponent->driver)
        {
            CRacing->GetPowerCoeffByDifficulty(a, b);
            float distance = GetDistanceByGates(&human_opponent, opponent);
            opponent = opponents[i];
            if (opponent->unknown_5c < human_opponent.unknown_5c)
            {
                int d = abs((int)distance);
                if (d > 150)
                {
                    switch (difficulty)
                    {
                    case 0:
                        a *= 0.3f;
                        b *= 0.3f;
                        break;
                    case 1:
                        a *= 0.6f;
                        b *= 0.6f;
                        break;
                    case 2:
                        a *= 0.8f;
                        b *= 0.8f;
                        break;
                    case 3:
                        a *= 0.9f;
                        b *= 0.9f;
                        break;
                    // The original's jump table reaches difficulty 4, so this switch has a label for
                    // it; VC6 folds the neutral multiplications away.
                    case 4:
                        a *= 1.0f;
                        b *= 1.0f;
                        break;
                    }
                }
                else if (d > 100)
                {
                    switch (difficulty)
                    {
                    case 0:
                        a *= 0.4f;
                        b *= 0.4f;
                        break;
                    case 1:
                        a *= 0.8f;
                        b *= 0.8f;
                        break;
                    case 2:
                        a *= 0.9f;
                        b *= 0.9f;
                        break;
                    // Likewise reaching 4; both the levels it leaves out are neutral.
                    case 3:
                    case 4:
                        a *= 1.0f;
                        b *= 1.0f;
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
                    case 0:
                        a *= 0.9f;
                        b *= 0.9f;
                        break;
                    case 2:
                        a *= 1.1f;
                        b *= 1.1f;
                        break;
                    case 3:
                        a *= 1.05f;
                        b *= 1.05f;
                        break;
                    case 4:
                        a *= 1.1f;
                        b *= 1.1f;
                        break;
                    }
                }
                else if (d > 150)
                {
                    switch (difficulty)
                    {
                    case 0:
                        a *= 0.9f;
                        b *= 0.9f;
                        break;
                    case 2:
                        a *= 1.05f;
                        b *= 1.05f;
                        break;
                    case 3:
                        a *= 1.06f;
                        b *= 1.06f;
                        break;
                    case 4:
                        a *= 1.07f;
                        b *= 1.07f;
                        break;
                    }
                }
            }
            a *= opponent->unknown_50;
            b *= opponent->unknown_50;
            // The copies make VC6 spill both products and reload them for the stores, as the original does;
            // with `driver->unknown_7c = a;` it keeps the first product on the FPU stack (fst/fxch) instead.
            float ca = a;
            float cb = b;
            C_driver *driver = opponent->driver;
            driver->unknown_7c = ca;
            driver->unknown_80 = cb;
        }
    }
}

// FUNCTION: GAME 0x558790
float C_racing::GetDistanceByGates(C_opponent *a, C_opponent *b)
{
    float result = 0.0f;
    C_circuit *circuit = current_circuit;
    uint i;
    if (circuit && a && b)
    {
        if (a->unknown_64 == b->unknown_64)
        {
            uint from = a->gate->number;
            uint to = b->gate->number;
            if (to > from)
            {
                for (i = from; i < to; i++)
                    result += circuit->gates[i]->distance;
            }
            else if (to < from)
            {
                for (i = to; i < from; i++)
                    result -= circuit->gates[i]->distance;
            }
        }
        else if (a->unknown_64 >= b->unknown_64)
        {
            for (i = b->gate->number; i < circuit->gates.size(); i++)
                result -= circuit->gates[i]->distance;
            for (i = 0; i < a->gate->number; i++)
                result -= circuit->gates[i]->distance;
        }
        else
        {
            for (i = a->gate->number; i < circuit->gates.size(); i++)
                result += circuit->gates[i]->distance;
            for (i = 0; i < b->gate->number; i++)
                result -= circuit->gates[i]->distance;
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
        if (opponents[i]->car == car)
        {
            result = opponents[i];
            break;
        }
    }
    return result;
}

// FUNCTION: GAME 0x5588a0
C_car *C_racing::TestniPredvidaciKolize(C_car *car, C_driver *driver)
{
    float best = FLT_MAX;
    C_car *result = NULL;
    C_actor *previous = car->unknown_20cc;
    car->unknown_20cc = NULL;
    if (previous && previous->type == ACTOR_CAR && car->unknown_2216)
        return (C_car *)previous;
    gifCollision.DynSetNextCollOwner(NULL, NULL);
    C_game *game = act_mission->game;
    std::vector<g_collision::gcol_CurveSphereStruct> own_curve;
    std::vector<g_collision::gcol_CurveSphereStruct> other_curve;
    FillDriverCurve(car, driver, &own_curve, true, 0.95f);
    uint i = game->active_actors.size();
    while (i)
    {
        C_actor *actor = game->active_actors[--i];
        if (actor->type == ACTOR_CAR && actor != car)
        {
            float car_speed = car->speed * 3.6f;
            float other_speed = ((C_car *)actor)->speed * 3.6f;
            S_vector other_pos = actor->pos;
            S_vector car_pos = car->pos;
            if ((car_pos - other_pos).Magnitude() < other_speed + car_speed)
            {
                C_driver *other_driver = NULL;
                C_opponent *opponent = GetOpponentFromCar((C_car *)actor);
                if (opponent)
                {
                    other_driver = opponent->driver;
                    if (other_driver && opponent->ojed_car == car)
                        continue;
                }
                float radius = 0.95f;
                if (((C_car *)actor)->speed < 0.5f)
                    radius = 1.1f;
                FillDriverCurve((C_car *)game->active_actors[i], other_driver, &other_curve, false, radius);
                float t = gifCollision.TestCurveCurve(&own_curve, 0.95f, &other_curve, radius);
                if (t != FLT_MAX && t >= 0.0f && t < 1.0f && t < best)
                {
                    best = t;
                    result = (C_car *)game->active_actors[i];
                }
                FillDriverCurve((C_car *)game->active_actors[i], other_driver, &other_curve, true, radius);
                t = gifCollision.TestCurveCurve(&own_curve, 0.95f, &other_curve, radius);
                if (t != FLT_MAX && t >= 0.0f && t < 1.0f && t < best)
                {
                    best = t;
                    result = (C_car *)game->active_actors[i];
                }
            }
        }
    }
    std::vector<C_actor *> &inactive = act_mission->game->inactive_actors;
    FillDriverCurve(car, driver, &own_curve, true, 0.95f);
    i = inactive.size();
    while (i)
    {
        C_actor *actor = inactive[--i];
        if (actor->type == ACTOR_CAR && actor != car)
        {
            float car_speed = car->speed * 3.6f;
            float other_speed = ((C_car *)actor)->speed * 3.6f;
            S_vector other_pos = actor->pos;
            S_vector car_pos = car->pos;
            if ((car_pos - other_pos).Magnitude() < other_speed + car_speed)
            {
                C_driver *other_driver = NULL;
                C_opponent *opponent = GetOpponentFromCar((C_car *)actor);
                if (opponent)
                {
                    other_driver = opponent->driver;
                    if (other_driver && opponent->ojed_car == car)
                        continue;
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
    }
    return result;
}

// The curve of spheres of the car's way in the next seconds: its front (an AI position moved by its direction) at
// time 0, then each node of the driver's path it reaches within its speed's distance at the share of that distance, and
// the end of it, which goes on in the direction of the last stretch, or of the velocity for a car without a driver
// FUNCTION: GAME 0x558f10
void C_racing::FillDriverCurve(C_car *car, C_driver *driver, std::vector<g_collision::gcol_CurveSphereStruct> *curve, bool a, float b)
{
    curve->clear();
    float reach = car->speed * 3.6f;
    g_collision::gcol_CurveSphereStruct pt;
    if (!a)
    {
        pt.pos = car->GetAIPos(false);
        pt.pos += car->GetDir() * b;
    }
    else
    {
        pt.pos = car->GetAIPos(true);
        pt.pos -= car->GetDir() * b;
    }
    pt.t = 0.0f;
    curve->push_back(pt);
    if (driver)
    {
        uint idx = driver->next_node;
        float rem = reach;
        S_vector np = driver->path[idx].pos[0];
        S_vector d = np - pt.pos;
        float dist = d.Magnitude();
        while (dist < rem)
        {
            rem -= dist;
            pt.pos = np;
            pt.t = 1.0f / (reach / (reach - rem));
            curve->push_back(pt);
            idx++;
            if (idx == driver->path.size())
                idx = 0;
            np = driver->path[idx].pos[0];
            d = np - pt.pos;
            dist = d.Magnitude();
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
        S_vector v = car->velocity;
        v.Normalize();
        v *= (float)fabs(reach + 0.1f);
        pt.pos += v;
        pt.t = 1.0f;
        curve->insert(curve->end(), 1, pt);
    }
}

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
    if (dtaWrite(stream, &count, 4) != 4)
        return false;
    for (uint i = 0; i < count; i++)
    {
        C_best_time *best_time = best_times[i];
        if (dtaWrite(stream, best_time, sizeof(best_time->name)) != sizeof(best_time->name))
            return false;
        if (dtaWrite(stream, &best_time->name_index, 4) != 4)
            return false;
        if (dtaWrite(stream, &best_time->time, 4) != 4)
            return false;
    }
    return true;
}

// FUNCTION: GAME 0x559720
bool C_champ_circuit::LoadBestTimes(int stream)
{
    uint count;
    if (dtaRead(stream, &count, 4) != 4)
        return false;
    for (uint i = 0; i < count; i++)
    {
        C_best_time *best_time = new C_best_time;
        if (dtaRead(stream, best_time, sizeof(best_time->name)) != sizeof(best_time->name))
            return false;
        if (dtaRead(stream, &best_time->name_index, 4) != 4)
            return false;
        if (dtaRead(stream, &best_time->time, 4) != 4)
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
// $E74

// SYNTHETIC: GAME 0x559970
// $E73
