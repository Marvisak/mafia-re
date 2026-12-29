// The police (PS2 C_shvestky.cpp; the PC's file is the one at 0x499b40-0x4a031c, docs/game-files.md), in the original's
// order, which is PS2's but for the road blocks' functions (PC only) after CreateCar and GetTempIris after GetFreeEnemy.

// The engine's math first (behind windows.h whole, which keeps the other headers' code as it is): under /YX the
// copies of the vectors' inline functions then come due where the original has them, behind Tick.
#include <windows.h>
#include "I3D/I3d_math.h"
#include "ai/C_shvestky.h"
#include "actors/C_actor.h"
#include "actors/C_human.h"
#include "actors/C_irenka.h"
#include "ai/C_person_traffic.h"
#include "ai/jp_ai_entity.h"
#include "ai/jp_ai_main.h"
#include "ai/road_web.h"
#include "collision/g_colls.h"
#include "g_material.h"
#include "I3D_cache.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "ui/g_indicators.h"
#include "ui/g_m_func.h"
#include "vehicles/C_car.h"
#include "vehicles/C_trf_c.h"
#include "vc6_inlining.h"

#include <stdio.h>

// The texts of the police's console messages (tables\textdb_en.def; the names are ours): the alert, the policemen and
// the patrol car that join the pursuit, and by SHVREASON_* from the first the reason that brought the policemen and
// the patrol cars
#define SHVTEXT_ALERTED 0x898           // "All Cops have been alerted!"
#define SHVTEXT_COP_JOINED 0x899        // "Another Cop has joined the pursuit."
#define SHVTEXT_CAR_JOINED 0x89a        // "Another Patrol Car has joined the pursuit."
#define SHVTEXT_COP_REASON 0x834        // "Police! Weapon seen!" ...
#define SHVTEXT_CAR_REASON 0x866

// FUNCTION: GAME 0x499b40
C_shvestky::C_shvestky()
{
}

// FUNCTION: GAME 0x499c00
C_shvestky::~C_shvestky()
{
}

// PS2's order, with the PC's values for speed_limit and speed_limit_arrest. The periods are milliseconds most likely;
// the timers are set through S_timer::Reset, whose inline calls leave the first clear's _Destroy out of line, as the
// original.
// FUNCTION: GAME 0x499cd0
void C_shvestky::GameInit()
{
    active = false;
    records_timer.Reset(330);
    speed_limit = 17.0f;
    speed_limit_arrest = 28.0f;
    records.clear();
    red_light_timer.Reset(217);
    unknown_24.Reset(4013);
    unknown_2c = 0;
    unknown_30 = 0;
    road_block_cars.clear();
    road_block_irises.clear();
    do_rici_timer.Reset(913);
    do_rici_actors.clear();
}

// The police's records deleted, the next mission's actors kept out of its lists, its temporary cars taken from the game
// and the radar, the road blocks' cars, policemen and enemies ended and released but those the next mission keeps
// (PS2's order)
// FUNCTION: GAME 0x499dc0
void C_shvestky::GameDone()
{
    int i, j;
    for (i = records.size(); i--;)
        delete records[i];
    records.clear();
    for (j = 0; j < 2; j++)
    {
        C_actor *act = NewMissionActors[j];
        if (!act)
            continue;
        for (i = do_rici_actors.size(); i--;)
        {
            if (do_rici_actors[i] == act)
            {
                do_rici_actors[i] = do_rici_actors.back();
                do_rici_actors.pop_back();
                break;
            }
        }
    }
    for (i = temp_cars.size(); i--;)
    {
        if (NewMissionActors[0] == temp_cars[i])
            act_mission->GetGame()->InternTempActDel(temp_cars[i]);
        else
        {
            act_mission->GetGame()->InvalidateActor(temp_cars[i], false);
            mafiaIndicators.RadarRemoveCar(temp_cars[i]);
            act_mission->GetGame()->RemoveTemporaryActor(temp_cars[i]);
        }
    }
    temp_cars.clear();
    TickDoRiciActors(true);
    for (i = road_block_cars.size(); i--;)
    {
        for (j = C_actor::global_actors.size(); j--;)
        {
            // The original reloads the actor pointer for the call after testing its type.
            C_actor *volatile &entry = C_actor::global_actors[j];
            if (entry->type == ACTOR_TRAFFIC_CAR)
                ((C_traffic_car *)C_actor::global_actors[j])->VypraskeeeKaaaru(road_block_cars[i].car);
        }
        if (road_block_cars[i].car)
        {
            char name[32];
            // STRING: GAME 0x634974
            sprintf(name, "road_bl_C_%i", i);
            C_car *car = road_block_cars[i].car;
            car->frame->SetName(name);   // direct: GetFrame() and GetGame() lower this function
        }
        if (!road_block_cars[i].free)
            act_mission->GetGame()->InternTempActDel(road_block_cars[i].car);
        if (NewMissionActors[0] != road_block_cars[i].car && NewMissionActors[1] != road_block_cars[i].car &&
            !act_mission->FrmActBuff_StoreActor(road_block_cars[i].car, false))
        {
            road_block_cars[i].car->GameDone();
            road_block_cars[i].car->Release();
        }
    }
    road_block_cars.clear();
    for (i = road_block_irises.size(); i--;)
    {
        if (!road_block_irises[i].free)
            act_mission->GetGame()->InternTempActDel(road_block_irises[i].actor);
        road_block_irises[i].actor->GameDone();
        road_block_irises[i].actor->Release();
    }
    road_block_irises.clear();
    for (i = road_block_enemies.size(); i--;)
    {
        if (!road_block_enemies[i].free)
            act_mission->GetGame()->InternTempActDel(road_block_enemies[i].actor);
        if (!act_mission->FrmActBuff_StoreActor(road_block_enemies[i].actor, false))
        {
            road_block_enemies[i].actor->GameDone();
            road_block_enemies[i].actor->Release();
        }
    }
    road_block_enemies.clear();
}

// The record's angry ones freed: nasrany's inline destructor (PC only, out of line where GameDone's delete calls it)
// FUNCTION: GAME 0x49a120
C_shvestky::S_shvestky::~S_shvestky()
{
}

// The car the human takes from another driver, kept among the police's temporary cars (PS2 name, Czech, roughly "he took
// the tyres and the radio")
// FUNCTION: GAME 0x49a140
void C_shvestky::DezoSebralGumyIRadio(C_car *car)
{
    if (!car)
        return;
    for (int i = temp_cars.size(); i--;)
    {
        if (temp_cars[i] == car)
            return;
    }
    temp_cars.push_back(car);
}

// The semaphores' lights in each of their ten phases as numbers, the table game.cpp has as bitfields (red for five,
// green for four, then orange): TestOverRed's test of a red light (the name is ours)
// GLOBAL: GAME 0x624b60
static const int semaphore_colors[10] = {
    SEMAPHORE_RED, SEMAPHORE_RED, SEMAPHORE_RED, SEMAPHORE_RED, SEMAPHORE_RED,
    SEMAPHORE_GREEN, SEMAPHORE_GREEN, SEMAPHORE_GREEN, SEMAPHORE_GREEN,
    SEMAPHORE_ORANGE,
};

// The police by the time passed (PS2's order): the do_rici_actors at do_rici_timer's periods, at
// most five temporary cars, the failure's menu once the player is in the cooler (as C_game::Tick's); then, while the
// manager is on, the red lights at red_light_timer's periods (TestOverRed) and the records at records_timer's: their
// times, the road blocks (PC only) and their states (CreateShvestkyTest); last the player's bar on the HUD. The
// members are read through their classes' accessors: as inline calls still to come, they leave the nested calls the
// original calls out of line there (the temporary cars' std::copy, the angry ones' erase in pop_back, the sizes in
// TestOverRed and CreateShvestkyTest).
// FUNCTION: GAME 0x49a300
void C_shvestky::Tick(uint time)
{
    if (do_rici_timer.Tick(time))
        TickDoRiciActors(false);
    while (temp_cars.size() > 5)
    {
        act_mission->GetGame()->InvalidateActor(temp_cars[0], false);
        mafiaIndicators.RadarRemoveCar(temp_cars[0]);
        act_mission->GetGame()->RemoveTemporaryActor(temp_cars[0]);
        temp_cars.erase(temp_cars.begin());
    }
    // The player in the cooler: once the screen has faded out, the failure's menu, as C_game::Tick's
    if (AIManager.GetPolice().PlukovnikuMasVChladkuPlajeraFrafera() && mafiaIndicators.FadeInOutGetState())
    {
        if (mafiaIndicators.FadeInOutIsDark())
        {
            act_mission->GetGame()->StopAllSounds();
            switch (GM_Menu::ExecuteMenu(new GM_GameFailed(arrest_text), false, true))
            {
            case GAMEFAILED_RESULT_EXIT:
                act_mission->GetGame()->SetMissionEnd(MISSION_END_EXIT);
                break;
            case GAMEFAILED_RESULT_4FC:
                act_mission->GetGame()->SetMissionEnd(MISSION_END_4FC);
                break;
            case MAINMENU_LOAD_GAME:
            case GAMEFAILED_RESULT_RETRY:
                act_mission->GetGame()->SetMissionEnd(MISSION_END_RETRY);
                break;
            }
            mafiaIndicators.FadeInOut(false, 0, 0);
        }
        else
            mafiaIndicators.FadeInOut(true, 1000, 0);
    }
    if (!active)
        return;
    if (act_mission->GetGame()->GetCheatsBit6())
        return;
    int i;
    if (act_mission->GetGame()->GetInitFrames() < 10)
    {
        for (i = records.size(); i--;)
        {
            records[i]->flags &= SHVF_HIT_POLICEMAN | SHVF_FORCE_ARREST;
            records[i]->collision_time = 0;
            records[i]->flags2 = 0;
            records[i]->crash_time = 0;
        }
        return;
    }
    if (AIManager.GetPolice().PanoveHrajeteSiNaPoldy())
    {
        DobreMiPokuril_MuzeJitDom(act_mission->GetGame()->GetPlayer(), false);
        return;
    }
    if (red_light_timer.Tick(time))
        TestOverRed();
    if (records_timer.Tick(time))
    {
        // The records' times
        for (i = records.size(); i--;)
        {
            int item = records[i]->human->GetInventory().GetItemInRightHand(NULL);
            if (item >= SHVITEM_FIRST && item <= SHVITEM_LAST)
            {
                records[i]->flags |= SHVF_WEAPON;
                if (!records[i]->human->GetCar())
                    C_traffic_generator::PlayerHoMaVytaseneho();
            }
            else
                records[i]->flags &= ~SHVF_WEAPON;
            if (records[i]->car && records[i]->car->GetSpeed() > speed_limit)
                records[i]->flags |= SHVF_SPEEDING;
            else
                records[i]->flags &= ~SHVF_SPEEDING;
            if (records[i]->collision_time > 0)
            {
                records[i]->collision_time -= records_timer.period;
                if (records[i]->collision_time <= 0)
                {
                    records[i]->collision_time = 0;
                    records[i]->flags &= ~SHVF_CRASH;
                }
            }
            if (records[i]->crash_time > 0)
            {
                records[i]->crash_time -= records_timer.period;
                if (records[i]->crash_time <= 0)
                {
                    records[i]->crash_time = 0;
                    records[i]->flags2 &= ~SHVF2_CRASH;
                }
            }
            if (records[i]->flags & SHVF_ILLEGAL_PATH)
            {
                if (records[i]->car && records[i]->car->GetSpeed() > 11.0f)
                {
                    records[i]->illegal_path_time += records_timer.period;
                    if (!records[i]->car->IsIllegalPath())
                        records[i]->flags &= ~SHVF_ILLEGAL_PATH;
                    if (records[i]->illegal_path_time > 5000)
                        records[i]->illegal_path_time = 5000;
                }
                else
                {
                    records[i]->flags &= ~SHVF_ILLEGAL_PATH;
                    records[i]->illegal_path_time = 0;
                }
            }
            if (records[i]->boxing_time > 0)
            {
                records[i]->boxing_time -= records_timer.period;
                if (records[i]->boxing_time <= 0)
                {
                    records[i]->boxing_time = 0;
                    records[i]->flags &= ~SHVF_BOXING;
                }
            }
            if (records[i]->signal_time > 0)
            {
                records[i]->signal_time -= records_timer.period;
                if (records[i]->signal_time <= 0)
                {
                    records[i]->signal_time = 0;
                    records[i]->flags &= ~(SHVF_RED_LIGHT | SHVF_SIGNAL_MARK);
                }
            }
            if (records[i]->car_steal_time > 0)
            {
                records[i]->car_steal_time -= records_timer.period;
                if (records[i]->car_steal_time <= 0)
                {
                    records[i]->car_steal_time = 0;
                    records[i]->flags &= ~SHVF_CAR_STEAL;
                }
            }
            if (records[i]->fire_time > 0)
            {
                records[i]->fire_time -= records_timer.period;
                if (records[i]->fire_time <= 0)
                {
                    records[i]->fire_time = 0;
                    records[i]->flags &= ~SHVF_FIRE;
                }
            }
            // The dead out of the angry ones
            if (records[i]->nasrany.size())
            {
                for (uint j = 0; j < records[i]->nasrany.size();)
                {
                    if (records[i]->nasrany[j]->GetDead())
                    {
                        records[i]->nasrany[j] = records[i]->nasrany.back();
                        records[i]->nasrany.pop_back();
                    }
                    else
                        j++;
                }
            }
            if (records[i]->hits_time > 0)
            {
                records[i]->hits_time -= records_timer.period;
                if (records[i]->hits_time < 0)
                    records[i]->hits = 0;
            }
            if (records[i]->state > SHVSTATE_NONE)
            {
                if (!records[i]->nasrany.size())
                {
                    records[i]->wanted_time -= records_timer.period;
                    if (!records[i]->alerted)
                        records[i]->wanted_time = -1;
                    if (records[i]->wanted_time < 0)
                        DobreMiPokuril_MuzeJitDom(records[i]->human, true);
                    else
                    {
                        if (records[i]->fire_time > 2000)
                            records[i]->fire_time = 2000;
                        if (records[i]->collision_time > 2000)
                            records[i]->collision_time = 2000;
                        if (records[i]->boxing_time > 2000)
                            records[i]->boxing_time = 2000;
                    }
                }
                else if (records[i]->alerted)
                {
                    switch (records[i]->state)
                    {
                    case SHVSTATE_FINE:
                        records[i]->wanted_time = 20000;
                        break;
                    case SHVSTATE_ARREST:
                        records[i]->wanted_time = 40000;
                        break;
                    case SHVSTATE_KILL:
                        records[i]->wanted_time = 60000;
                        break;
                    }
                    records[i]->wanted_time_start = records[i]->wanted_time;
                    if (records[i]->human == act_mission->GetGame()->GetPlayer() && records[i]->alerted)
                        mafiaIndicators.SetProgress(1.0f);
                }
            }
            if (records[i]->human == act_mission->GetGame()->GetPlayer())
            {
                if (records[i]->state && records[i]->alerted)
                    mafiaIndicators.AddFlags(INDF_PROGRESS);
                else
                    mafiaIndicators.RemoveFlags(INDF_PROGRESS);
            }
        }
        // The road blocks (PC only): one comes up for the first record whose police car comes near enough to it, and
        // goes once none is near, its actors handed to TickDoRiciActors
        std::vector<C_game::S_RoadBlock> &road_blocks = act_mission->GetGame()->GetRoadBlocks();
        for (int j = road_blocks.size(); j--;)
        {
            C_human *human = NULL;
            bool near_block = false;
            for (i = records.size(); i--;)
            {
                if (records[i]->car && records[i]->block_way && !records[i]->nevi)
                {
                    S_vector d = records[i]->car->GetFrame()->GetWorldPos() -
                        act_mission->roads->GetNodes()[road_blocks[j].node].pos;
                    float dist = d.Magnitude2();
                    if (!road_blocks[j].active && dist < 150.0f * 150.0f)
                        continue;
                    if (dist < 200.0f * 200.0f)
                    {
                        near_block = true;
                        human = records[i]->human;
                        break;
                    }
                }
            }
            if (road_blocks[j].active && !near_block)
            {
                road_blocks[j].active = false;
                for (int k = road_blocks[j].actors.size(); k--;)
                {
                    C_actor *act = (C_actor *)road_blocks[j].actors[k];
                    if (act->GetType() == ACTOR_ENTITY)
                        ((C_entity *)act)->Event(NULL, ENTITY_EVENT_DISMISS, NULL);
                    AddDoRiciActor((C_actor *)road_blocks[j].actors[k]);
                }
                road_blocks[j].actors.clear();
            }
            else if (!road_blocks[j].active && near_block)
            {
                road_blocks[j].active = true;
                CreateRoadBlock(j, human);
            }
        }
        CreateShvestkyTest();
    }
    // The player's record: the HUD's bar of the time left
    for (i = records.size(); i--;)
    {
        if (records[i]->human == act_mission->GetGame()->GetPlayer())
        {
            if (records[i]->alerted)
            {
                if (records[i]->wanted_time_start > 0 && records[i]->wanted_time < records[i]->wanted_time_start)
                {
                    int left = records[i]->wanted_time - records_timer.time;
                    if (left > records[i]->wanted_time)
                        left = records[i]->wanted_time;
                    int total = records[i]->wanted_time_start - records_timer.period;
                    if (total < 1)
                        total = 1;
                    float f = (float)left / total;
                    if (f > 1.0f)
                        f = 1.0f;
                    else if (f < 0.0f)
                        f = 0.0f;
                    mafiaIndicators.SetProgress(f);
                }
                else
                    mafiaIndicators.SetProgress(1.0f);
            }
            break;
        }
    }
}

// The police cars' drivers who run a red light (PS2 name; PS2 has it out of line, the PC's Tick inlines it): of the two
// neighbours of the road node a car is at, the one ahead of it, a semaphore's; a red light in the road's direction
// where the car, within 15 of the line along the road, crossed the line across it 1.5 from the node's position towards
// that end between its last position and this one. The lines come from the first end's position even after the swap,
// and p1 takes the node's position, as PS2's (the same slot in both builds).
inline void C_shvestky::TestOverRed()
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->car)
        {
            S_vector pos = records[i]->car->GetWorldPos();
            S_vector dir = records[i]->car->GetVelocity();
            ushort node = act_mission->GetRoads()->GetNearNode(records[i]->car->GetFrame()->GetWorldPos());
            if (node != NEARNODE_NONE && !dir.IsNull())
            {
                dir.Normalize();
                ushort ends[2];
                ends[0] = act_mission->GetRoads()->GetNodes()[node].conns[0];
                ends[1] = act_mission->roads->GetNodes()[node].conns[1];
                if (ends[0] != NEARNODE_NONE && ends[1] != NEARNODE_NONE)
                {
                    S_vector p0 = act_mission->roads->GetPos(ends[0]);
                    S_vector p1 = act_mission->roads->GetPos(ends[1]);
                    if (dir.AngleTo(p0 - pos) > dir.AngleTo(p1 - pos))
                    {
                        ushort t = ends[0];
                        ends[0] = ends[1];
                        ends[1] = t;
                    }
                    bool ok = !(ends[0] & NEARNODE_FLAG) && act_mission->roads->GetCrossings()[ends[0]].semaphore;
                    if (ok)
                    {
                        for (int j = bridge_nodes.size(); j--;)
                        {
                            if ((bridge_nodes[j] & NEARNODE_INDEX) == (ends[0] & NEARNODE_INDEX))
                            {
                                ok = false;
                                break;
                            }
                        }
                    }
                    if (ok)
                    {
                        p1 = act_mission->GetRoads()->GetNodes()[node].pos;
                        S_vector2 d(p0.x - p1.x, p0.z - p1.z);
                        S_vector2 n(d.y, -d.x);
                        S_vector2 line_pos(p1.x, p1.z);
                        S_vector2 car_pos(pos.x, pos.z);
                        // Unused: PS2 computes it too
                        S_vector2 moved = records[i]->pos - car_pos;
                        S_vector2 dn = d;
                        dn.Normalize();
                        line_pos += dn * 1.5f;
                        if ((float)fabs(car_pos.DistanceToLine(line_pos, d)) < 15.0f)
                        {
                            float side = car_pos.DistanceToLine(line_pos, n);
                            if (records[i]->pos.DistanceToLine(line_pos, n) * side <= 0.0f)
                            {
                                int *phase = (float)fabs(d.x) > (float)fabs(d.y) ?
                                    &act_mission->GetGame()->semaphore_phase_x : &act_mission->GetGame()->semaphore_phase_z;
                                // The pointer's test is the original's (it is never NULL)
                                if (phase && semaphore_colors[*phase] == SEMAPHORE_RED)
                                {
                                    records[i]->flags |= SHVF_RED_LIGHT;
                                    records[i]->signal_time += 4000;
                                    if (records[i]->signal_time > 10000)
                                        records[i]->signal_time = 10000;
                                    if (records[i]->new_state < SHVSTATE_FINE)
                                    {
                                        records[i]->new_state = SHVSTATE_FINE;
                                        records[i]->reason = SHVREASON_RED_LIGHT;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            records[i]->pos = S_vector2(pos.x, pos.z);
        }
    }
}

// The records' new states from their flags (PS2 name; PS2 has it out of line, the PC's Tick inlines it), the police
// told of a change, and the player's on the HUD with more policemen at its states 5 and 6
inline void C_shvestky::CreateShvestkyTest()
{
    for (int i = records.size(); i--;)
    {
        if ((records[i]->flags & SHVF_SPEEDING) && records[i]->car)
        {
            if (records[i]->car->GetSpeed() > speed_limit_arrest)
            {
                if (records[i]->new_state < SHVSTATE_ARREST)
                {
                    records[i]->new_state = SHVSTATE_ARREST;
                    records[i]->reason = SHVREASON_SPEEDING;
                }
            }
            else
            {
                if (records[i]->new_state < SHVSTATE_FINE)
                {
                    records[i]->new_state = SHVSTATE_FINE;
                    records[i]->reason = SHVREASON_SPEEDING;
                }
            }
        }
        if (records[i]->flags & SHVF_FORCE_ARREST)
        {
            if (records[i]->new_state < SHVSTATE_ARREST)
                records[i]->new_state = SHVSTATE_ARREST;
        }
        if (records[i]->flags & SHVF_HIT_POLICEMAN)
        {
            if (records[i]->new_state < SHVSTATE_KILL)
            {
                records[i]->new_state = SHVSTATE_KILL;
                records[i]->reason = SHVREASON_HIT_POLICEMAN;
            }
        }
        if (records[i]->flags & SHVF_RAM_POLICE_CAR)
        {
            if (records[i]->hard_ram)
            {
                if (records[i]->new_state < SHVSTATE_ARREST)
                {
                    records[i]->new_state = SHVSTATE_ARREST;
                    records[i]->reason = SHVREASON_RAM_POLICE_CAR;
                }
            }
            else
            {
                if (records[i]->new_state < SHVSTATE_FINE)
                {
                    records[i]->new_state = SHVSTATE_FINE;
                    records[i]->reason = SHVREASON_RAM_POLICE_CAR;
                }
            }
        }
        if (records[i]->new_state < SHVSTATE_FINE && (records[i]->flags & SHVF_WEAPON))
        {
            if (records[i]->human->GetCar() && records[i]->human->GetCar()->GetType() == ACTOR_CAR)
            {
                if (records[i]->human->IsAimed())
                {
                    int item = records[i]->human->GetInventory().GetItemInRightHand(NULL);
                    if (records[i]->human->GetSeat())
                    {
                        if (item >= SHVITEM_CAR_FIRST && item <= SHVITEM_CAR_LAST)
                        {
                            records[i]->new_state = SHVSTATE_ARREST;
                            records[i]->reason = SHVREASON_WEAPON;
                        }
                    }
                    else
                    {
                        if (item >= SHVITEM_CAR_FIRST && item <= SHVITEM_DRIVER_LAST)
                        {
                            records[i]->new_state = SHVSTATE_ARREST;
                            records[i]->reason = SHVREASON_WEAPON;
                        }
                    }
                }
            }
            else if (!records[i]->human->GetCar())
            {
                records[i]->new_state = SHVSTATE_ARREST;
                records[i]->reason = SHVREASON_WEAPON;
            }
        }
        if ((records[i]->flags & SHVF_CAR_STEAL) && records[i]->new_state < SHVSTATE_ARREST)
        {
            records[i]->new_state = SHVSTATE_ARREST;
            records[i]->reason = SHVREASON_CAR_STEAL;
        }
        if ((records[i]->flags & SHVF_ILLEGAL_PATH) && records[i]->illegal_path_time > 5800 &&
            records[i]->new_state < SHVSTATE_FINE)
        {
            records[i]->new_state = SHVSTATE_FINE;
            records[i]->reason = SHVREASON_ILLEGAL_PATH;
        }
        if (records[i]->new_state == SHVSTATE_FINE && records[i]->state < SHVSTATE_ARREST && records[i]->car &&
            records[i]->car->IsPoliceModel())
            records[i]->new_state = SHVSTATE_NONE;
        if (records[i]->new_state == SHVSTATE_FINE && records[i]->offenses >= 3)
            records[i]->new_state = SHVSTATE_ARREST;
        if (records[i]->new_state > records[i]->state)
        {
            bool seen = true;
            if (records[i]->nevi)
                seen = AIManager.GetPolice().PanoveMateOciNaZmrdoviNeboCumitePoBabach(records[i]->human);
            if (records[i]->nasrany.size())
            {
                if (seen)
                {
                    switch (records[i]->new_state)
                    {
                    case SHVSTATE_ARREST:
                        AIManager.GetPolice().PanoveZmenaZatkneteHoZmrda(records[i]->human);
                        break;
                    case SHVSTATE_KILL:
                        AIManager.GetPolice().PanoveZmenaZabijteHoZmrda(records[i]->human);
                        break;
                    }
                    records[i]->state = records[i]->new_state;
                }
            }
            else
                records[i]->state = records[i]->new_state;
        }
        else if (records[i]->new_state && records[i]->nasrany.size() && records[i]->nevi &&
            AIManager.GetPolice().PanoveMateOciNaZmrdoviNeboCumitePoBabach(records[i]->human))
            AIManager.GetPolice().PanoveVytahneteBlokyAZapisteSiZmrda(records[i]->human);
        bool gone = !records[i]->nasrany.size() && records[i]->wanted_time < 0;
        int time_left = records[i]->wanted_time;
        uint count = records[i]->nasrany.size();
        if (records[i]->alerted && records[i]->nevi)
        {
            if (records[i]->new_state > SHVSTATE_NONE && records[i]->state > SHVSTATE_NONE)
                VasekSelChlastatNaOslavu(records[i]->human, records[i]->human->GetWorldPos(), 150.0f, false,
                    records[i]->new_state < SHVSTATE_FINE);
        }
        // The casts are the original's (the plain compares compile differently)
        else if (records[i]->alerted ? (bool)(records[i]->state > SHVSTATE_NONE) :
            (bool)(records[i]->new_state > SHVSTATE_NONE))
            VasekSelChlastatNaOslavu(records[i]->human, records[i]->human->GetWorldPos(), 150.0f, false, false);
        if (gone && !records[i]->nasrany.size())
        {
            records[i]->state = SHVSTATE_NONE;
            records[i]->wanted_time = -1;
        }
        if (count == records[i]->nasrany.size())
            records[i]->wanted_time = time_left;
        else
            mafiaIndicators.SetProgress(1.0f);
        if (records[i]->human == act_mission->GetGame()->GetPlayer())
        {
            ushort flags = records[i]->flags;
            int level = records[i]->state;
            if ((flags & SHVF_FORCE_ARREST) && records[i]->alerted && level < SHVSTATE_ARREST)
                level = SHVSTATE_ARREST;
            if ((flags & SHVF_HIT_POLICEMAN) && level < SHVSTATE_KILL)
                level = SHVSTATE_KILL;
            if (level > SHVSTATE_NONE)
            {
                if (records[i]->alerted)
                    level += 3;
                mafiaIndicators.AddFlags(INDF_SYMBOL);
                float alpha = 1.0f;
                if (PocetNasranychZivych(records[i]->human))
                {
                    if (AIManager.GetPolice().PanoveJdeteNekdoPoZmrdovi(records[i]->human))
                        records[i]->nevi = !AIManager.GetPolice().PanoveViditeZmrdaNeboSteTupci(records[i]->human);
                    else
                        records[i]->nevi = false;
                }
                else if (records[i]->human->GetCar())
                    records[i]->nevi = records[i]->known_car != records[i]->human->GetCar();
                else
                    records[i]->nevi = !records[i]->known_on_foot;
                int symbol = level;
                if (level > 3)
                    symbol = level - 3;
                if (records[i]->nevi && !arresting_player)
                    symbol = 4;
                if (!AIManager.GetPolice().PanoveMateOciNaZmrdoviNeboCumitePoBabach(records[i]->human))
                    alpha = .4f;
                mafiaIndicators.SetSymbol(symbol, alpha);
                if (level == 5)
                {
                    if (records[i]->support_level < 1)
                    {
                        records[i]->support_level = 1;
                        act_mission->GetGame()->GetShvestky()->DalsiChalpiDoPartie(records[i]->human, POLICEACT_ARREST_CAR, 200.0f);
                    }
                }
                else if (level == 6)
                {
                    if (records[i]->support_level < 2)
                    {
                        records[i]->support_level = 2;
                        act_mission->GetGame()->GetShvestky()->DalsiChalpiDoPartie(records[i]->human, POLICEACT_KILL_CAR, 200.0f);
                        act_mission->GetGame()->GetShvestky()->DalsiChalpiDoPartie(records[i]->human, POLICEACT_KILL_CAR, 200.0f);
                    }
                }
            }
            else
                mafiaIndicators.RemoveFlags(INDF_SYMBOL);
        }
        records[i]->new_state = SHVSTATE_NONE;
    }
}

// The police manager on or off (PS2 name): POLICEMANAGER_ON's. On, it takes the player and makes the road blocks'
// cars, policemen and enemies (PS2's too: the cars from the models of the "pol" files, the policemen and the enemies
// of the three "pol1x" ones); both ways it finds the nodes next to the mission's bridges, which TestOverRed leaves
// out. The driver's fast find tree is off while it makes the models (RS_FAST_FIND, put back at the end).
// FUNCTION: GAME 0x49b860
void C_shvestky::SetActive(bool on, int text, bool modern)
{
    if (on && active)
        return;
    if (!on && !active)
        return;
    active = on;
    arrest_text = text;
    arresting_player = false;
    modern_cars = modern;
    temp_cars.clear();
    int fast_find = driver->GetState(RS_FAST_FIND);
    driver->SetState(RS_FAST_FIND, 0);
    bridge_nodes.clear();
    C_roads *roads = act_mission->GetRoads();
    std::vector<C_actor *> &actors = act_mission->GetActors();
    for (int i = actors.size(); i--;)
    {
        if (actors[i]->GetType() == ACTOR_BRIDGE)
        {
            ushort node = roads->GetNearNode(actors[i]->GetWorldPos());
            S_vector d0 = roads->GetCrossings()[roads->GetNodes()[node].cross0].pos - actors[i]->GetWorldPos();
            S_vector d1 = roads->GetCrossings()[roads->GetNodes()[node].cross1].pos - actors[i]->GetWorldPos();
            if (d0.Magnitude2() < d1.Magnitude2())
                bridge_nodes.push_back(roads->GetNodes()[node & NEARNODE_INDEX].cross0);
            else
                bridge_nodes.push_back(roads->GetNodes()[node & NEARNODE_INDEX].cross1);
        }
    }
    if (on)
    {
        C_human *player = act_mission->GetGame()->GetPlayer();
        if (player)
            AddPerson(player);
        else
        {
            for (int i = 0; i < 2; i++)
            {
                if (NewMissionActors[i] && NewMissionActors[i]->GetType() == ACTOR_PLAYER)
                {
                    AddPerson((C_human *)NewMissionActors[i]);
                    break;
                }
            }
        }
        if (road_block_cars.size() == 0)
        {
            for (int i = 0; i < 16; i++)
            {
                S_road_block_car item;
                item.free = true;
                bool big = false;
                const char *name = NULL;
                if (modern_cars)
                {
                    switch (rnd(5))
                    {
                    case 0:
                    case 1:
                        // STRING: GAME 0x6349f8
                        name = "polimFor00.i3d";
                        break;
                    case 2:
                    case 3:
                        // STRING: GAME 0x6349cc
                        name = "polimTud00.i3d";
                        break;
                    case 4:
                        // STRING: GAME 0x6349e8
                        name = "polCad00.i3d";
                        big = true;
                        break;
                    }
                }
                else
                {
                    switch (rnd(5))
                    {
                    case 0:
                    case 1:
                    case 2:
                        // STRING: GAME 0x6349dc
                        name = "poli00.i3d";
                        break;
                    case 3:
                        name = "polimFor00.i3d";
                        big = true;
                        break;
                    case 4:
                        big = true;
                        name = "polimTud00.i3d";
                        break;
                    }
                }
                item.car = (C_car *)act_mission->FrmActBuff_GetActor(name, ACTOR_CAR);
                if (!item.car)
                {
                    I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                    if (model)
                    {
                        if (model_cache.OpenFrame(model, name, 0, NULL, NULL, NULL) == I3D_OK)
                        {
                            char buf[32];
                            sprintf(buf, "road_bl_C_%i", i);
                            model->SetName(buf);
                            item.car = new C_car;
                            item.big = big;
                            if (item.car)
                            {
                                item.car->init_flags = VEHINITF_NO_SLAIFS | VEHINITF_NO_RUNNING_GEAR;
                                if (item.car->Init(model))
                                {
                                    item.car->SetTemporary(true);
                                    item.car->GameInit();
                                    item.car->DeactivateCar(0);
                                }
                                else
                                {
                                    item.car->Release();
                                    item.car = NULL;
                                }
                            }
                        }
                        model->Release();
                    }
                }
                else
                    item.car->DeactivateCar(0);
                if (item.car)
                {
                    item.car->SetNotSaved(true);
                    item.car->GetFrame()->SetOn(false);
                    road_block_cars.push_back(item);
                }
            }
        }
        if (road_block_irises.size() == 0)
        {
            for (int n = 0; n < 8; n++)
            {
                S_road_block_iris item;
                item.free = true;
                item.actor = NULL;
                I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                if (model)
                {
                    // STRING: GAME 0x6349c0
                    if (model_cache.OpenFrame(model, "barrier.i3d", 0, NULL, NULL, NULL) == I3D_OK)
                    {
                        // STRING: GAME 0x6349b4
                        model->SetName("road_bl_I");
                        item.actor = new C_irenka;
                        if (item.actor)
                        {
                            if (item.actor->Init(model))
                            {
                                item.actor->GameInit();
                                item.actor->SetNotSaved(true);
                                item.actor->road_block = true;
                                item.actor->Deactivate();
                            }
                            else
                            {
                                item.actor->Release();
                                item.actor = NULL;
                            }
                        }
                    }
                    else
                        model->Release();
                }
                if (item.actor)
                    road_block_irises.push_back(item);
            }
        }
        // Keep the directory size and path conversion calls in the three model loads out of line in VC6.
        VC6_LIMIT_INLINING(3);
        if (road_block_enemies.size() == 0)
        {
            for (int n = 0; n < 36; n++)
            {
                S_road_block_enemy item;
                item.free = true;
                const char *name = NULL;
                switch (rnd(3))
                {
                case 0:
                    // STRING: GAME 0x634990
                    name = "pol11.i3d";
                    break;
                case 1:
                    // STRING: GAME 0x63499c
                    name = "pol12.i3d";
                    break;
                case 2:
                    // STRING: GAME 0x6349a8
                    name = "pol13.i3d";
                    break;
                }
                item.actor = (C_entity *)act_mission->FrmActBuff_GetActor(name, ACTOR_ENTITY);
                if (!item.actor)
                {
                    I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                    if (model)
                    {
                        if (model_cache.OpenFrame(model, name, 0, NULL, NULL, NULL) == I3D_OK)
                        {
                            // STRING: GAME 0x634984
                            model->SetName("road_bl_E");
                            C_entity *ent = new C_entity;
                            item.actor = ent;
                            if (ent)
                            {
                                ent->voice_type = rnd(2) + 10;
                                item.actor->max_properties[HUMAN_PROPERTY_SPEED] = 1.1f;
                                if (item.actor->Init(model))
                                {
                                    item.actor->traffic = new S_human_traffic;
                                    memset(item.actor->traffic, 0, sizeof(S_human_traffic));
                                    item.actor->traffic->traffic_frame = true;
                                    item.actor->human_type = HUMAN_TYPE_POLICE;
                                    item.actor->max_properties[HUMAN_PROPERTY_MORALE] = 1.0f;
                                    item.actor->max_properties[HUMAN_PROPERTY_AGGRESIVITY] = 1.0f;
                                    item.actor->max_properties[HUMAN_PROPERTY_SHOOTING] = .9f;
                                    item.actor->max_properties[HUMAN_PROPERTY_SIGHT] = .65f;
                                    item.actor->max_properties[HUMAN_PROPERTY_SPEED] = .9f;
                                    item.actor->GameInit();
                                    item.actor->Deactivate();
                                    item.actor->ResetState();
                                }
                                else
                                {
                                    item.actor->Release();
                                    item.actor = NULL;
                                }
                            }
                        }
                        model->Release();
                    }
                }
                else
                    ((C_human *)item.actor)->Deactivate();
                if (item.actor)
                {
                    item.actor->human_type = HUMAN_TYPE_POLICE;
                    item.actor->max_properties[HUMAN_PROPERTY_MORALE] = 1.0f;
                    item.actor->max_properties[HUMAN_PROPERTY_AGGRESIVITY] = 1.0f;
                    item.actor->max_properties[HUMAN_PROPERTY_SHOOTING] = .9f;
                    item.actor->max_properties[HUMAN_PROPERTY_SIGHT] = .65f;
                    item.actor->SetNotSaved(true);
                    road_block_enemies.push_back(item);
                }
            }
        }
    }
    driver->SetState(RS_FAST_FIND, fast_find);
}

// The human the police are to watch (PS2 name): a new record, its car the human's where it is a car
// FUNCTION: GAME 0x49c7e0
void C_shvestky::AddPerson(C_human *human)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
            return;
    }
    S_shvestky *rec = new S_shvestky;
    rec->human = human;
    rec->state = SHVSTATE_NONE;
    rec->new_state = SHVSTATE_NONE;
    rec->wanted_time = -1;
    rec->hits_time = -1;
    rec->hits = 0;
    rec->run_over = 0;
    rec->alerted = false;
    rec->nevi = false;
    rec->support_level = 0;
    if (human->GetCar() && human->GetCar()->GetType() == ACTOR_CAR)
        rec->car = human->GetCar();
    records.push_back(rec);
}

// The human's record taken out (PS2 name): the actors angry at him are handed to TickDoRiciActors first
// FUNCTION: GAME 0x49ca50
void C_shvestky::DelPerson(C_human *human)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            for (int j = records[i]->nasrany.size(); j--;)
                AddDoRiciActor(records[i]->nasrany[j]);
            delete records[i];
            records[i] = records.back();
            records.pop_back();
            return;
        }
    }
}

// The human firing: SHVSTATE_KILL for the reason SHVREASON_FIRE, SHVF_FIRE set and fire_time 5000 more, at most 60000
// FUNCTION: GAME 0x49cb20
void C_shvestky::Firing(C_human *human)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (records[i]->new_state < SHVSTATE_KILL)
            {
                records[i]->new_state = SHVSTATE_KILL;
                records[i]->reason = SHVREASON_FIRE;
            }
            records[i]->flags |= SHVF_FIRE;
            records[i]->fire_time += 5000;
            if (records[i]->fire_time > 60000)
                records[i]->fire_time = 60000;
            return;
        }
    }
}

// The human gets into the car or out of it (PS2 name): the record's car, and its position where it is one
// FUNCTION: GAME 0x49cbb0
void C_shvestky::DriveCar(C_human *human, C_car *car)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (car)
            {
                car->SetPoliceWatched(true);
                S_vector pos = car->GetWorldPos();
                records[i]->pos = S_vector2(pos.x, pos.z);
            }
            else if (records[i]->car)
                records[i]->car->SetPoliceWatched(false);
            records[i]->car = car;
            return;
        }
    }
}

// The car ran into something (PS2 name; C_car::Call_Collision's, with the collision and the force of the hit): the
// police's record of the car gets the hit's bit, a state by the force (a human's, a car's, anything else's) and the
// hit's time, which the strongest sets, and its crash time, which all of them add up to
// FUNCTION: GAME 0x49cc90
void C_shvestky::CarCollision(C_car *car, uint *coll, float force)
{
    if (act_mission->GetGame()->GetInitFrames() < 10)
        return;
    if (!car || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->car == car)
        {
            float time = 0.0f;
            if (!coll)
            {
                records[i]->flags |= SHVF_CRASH_OBJECT;
                records[i]->flags2 |= SHVF_CRASH_OBJECT;
                time = (int)force;
            }
            else if ((((g_collision_header *)coll)->flags & COLLHF_DYNAMIC) && ((g_collision_header *)coll)->owner)
            {
                switch (((g_collision_header *)coll)->owner->GetType())
                {
                case ACTOR_PLAYER:
                case ACTOR_DON_OCAS:
                case ACTOR_ENTITY:
                    if (force > 2.8f)
                    {
                        records[i]->flags |= SHVF_CRASH_HUMAN;
                        records[i]->flags2 |= SHVF_CRASH_HUMAN;
                        if (records[i]->new_state < SHVSTATE_KILL)
                        {
                            if (records[i]->run_over > 5)
                                records[i]->new_state = SHVSTATE_KILL;
                            else if (force < 8.3f)
                                records[i]->new_state = SHVSTATE_FINE;
                            else
                                records[i]->new_state = SHVSTATE_ARREST;
                            if (records[i]->hits_time < 0)
                            {
                                records[i]->hits_time = 5000;
                                records[i]->hits = 1;
                            }
                            else
                                records[i]->hits++;
                            records[i]->reason = SHVREASON_CRASH;
                        }
                        time = 2000.0f;
                    }
                    break;
                case ACTOR_CAR:
                    if (force > 4.2f)
                    {
                        records[i]->flags |= SHVF_CRASH_CAR;
                        records[i]->flags2 |= SHVF_CRASH_CAR;
                        if (force > 13.9f)
                        {
                            if (records[i]->new_state < SHVSTATE_ARREST)
                            {
                                records[i]->new_state = SHVSTATE_ARREST;
                                records[i]->reason = SHVREASON_CRASH;
                            }
                        }
                        else if (records[i]->new_state < SHVSTATE_FINE)
                        {
                            records[i]->new_state = SHVSTATE_FINE;
                            records[i]->reason = SHVREASON_CRASH;
                        }
                        time = 1000.0f;
                    }
                    break;
                default:
                    if (force > 8.3f)
                    {
                        records[i]->flags |= SHVF_CRASH_OBJECT;
                        records[i]->flags2 |= SHVF_CRASH_OBJECT;
                        if (force > 19.4f)
                        {
                            if (records[i]->new_state < SHVSTATE_ARREST)
                            {
                                records[i]->new_state = SHVSTATE_ARREST;
                                records[i]->reason = SHVREASON_CRASH;
                            }
                        }
                        else if (records[i]->new_state < SHVSTATE_FINE)
                        {
                            records[i]->new_state = SHVSTATE_FINE;
                            records[i]->reason = SHVREASON_CRASH;
                        }
                        time = 500.0f;
                    }
                    break;
                }
            }
            else
            {
                records[i]->flags |= SHVF_CRASH_OBJECT;
                records[i]->flags2 |= SHVF_CRASH_OBJECT;
                time = (int)force;
            }
            if (time > (float)records[i]->collision_time)
                records[i]->collision_time = (int)time;
            if (records[i]->collision_time > 4000)
                records[i]->collision_time = 4000;
            records[i]->crash_time = (int)(time + time + records[i]->crash_time);
            if (records[i]->crash_time > 20000)
                records[i]->crash_time = 20000;
            return;
        }
    }
}

// The car on a surface it mustn't drive on: SHVF_ILLEGAL_PATH set, illegal_path_time started over by its first call
// FUNCTION: GAME 0x49cfd0
void C_shvestky::CarIllegalPath(C_car *car)
{
    if (!car || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->car == car)
        {
            if (!(records[i]->flags & SHVF_ILLEGAL_PATH))
                records[i]->illegal_path_time = 0;
            records[i]->flags |= SHVF_ILLEGAL_PATH;
            return;
        }
    }
}

// The human boxing: SHVSTATE_ARREST for the reason SHVREASON_BOXING, SHVF_BOXING set and boxing_time 5000 more
// FUNCTION: GAME 0x49d030
void C_shvestky::HumanBoxing(C_human *human)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (records[i]->new_state < SHVSTATE_ARREST)
            {
                records[i]->new_state = SHVSTATE_ARREST;
                records[i]->reason = SHVREASON_BOXING;
            }
            records[i]->flags |= SHVF_BOXING;
            records[i]->boxing_time += 5000;
            return;
        }
    }
}

// The human steals a car (or no more): SHVF_CAR_STEAL set with car_steal_time 5000 if timed, else cleared
// FUNCTION: GAME 0x49d0b0
void C_shvestky::CarSteal(C_human *human, bool steal, bool timed)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (steal)
            {
                records[i]->flags |= SHVF_CAR_STEAL;
                records[i]->car_steal_time = timed ? 5000 : 0;
            }
            else
            {
                records[i]->flags &= ~SHVF_CAR_STEAL;
                records[i]->car_steal_time = 0;
            }
            return;
        }
    }
}

// POLICEMANAGER_FORCEARREST's: SHVF_FORCE_ARREST set (or cleared), and the police alerted if alert
// FUNCTION: GAME 0x49d130
void C_shvestky::ForceArrest(C_human *human, bool on, bool alert)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (on)
            {
                records[i]->flags |= SHVF_FORCE_ARREST;
                if (alert)
                    records[i]->alerted = true;
            }
            else
                records[i]->flags &= ~SHVF_FORCE_ARREST;
            return;
        }
    }
}

// A traffic sign the human destroyed: SHVSTATE_FINE for the reason SHVREASON_SIGNAL_MARK, SHVF_SIGNAL_MARK set, signal_time
// 4000 more, at most 20000
// FUNCTION: GAME 0x49d1a0
void C_shvestky::DestroySignalMark(C_human *human)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (records[i]->new_state < SHVSTATE_FINE)
            {
                records[i]->new_state = SHVSTATE_FINE;
                records[i]->reason = SHVREASON_SIGNAL_MARK;
            }
            records[i]->signal_time += 4000;
            if (records[i]->signal_time > 20000)
                records[i]->signal_time = 20000;
            records[i]->flags |= SHVF_SIGNAL_MARK;
        }
    }
}

// FUNCTION: GAME 0x49d220
void C_shvestky::NextNaSrackySoudruh(C_human *human)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
            records[i]->run_over++;
    }
}

// The human at a police car whose policemen are after somebody: the car's first occupant is told to leave it
// FUNCTION: GAME 0x49d260
void C_shvestky::CorujuPoldumMasinu(C_human *human, C_car *car)
{
    if (!car || !human || !active)
        return;
    if (PocetNasranych(human) < 1)
        return;
    for (int i = car->GetNumSeats(); i--;)
    {
        if (car->GetOwner(i))
        {
            AIManager.GetPolice().PanoveKokotPremistujePrdel(human, NULL, true);
            return;
        }
    }
}

// The police action at SHVSTATE_KILL gets in the alerted human's way (PS2 name, Czech, rude): the police's action calls
// it, and Tick's road blocks come up for him
// FUNCTION: GAME 0x49d2e0
void C_shvestky::SerSeMuDoCesty(C_human *human)
{
    if (!human || !active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (records[i]->alerted && records[i]->state > SHVSTATE_ARREST)
                records[i]->block_way = true;
            return;
        }
    }
}

// FUNCTION: GAME 0x49d340
uint C_shvestky::GetHumanStatus(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
            return records[i]->flags | records[i]->flags2;
    }
    return 0;
}

// FUNCTION: GAME 0x49d390
int C_shvestky::JakPicusNaTomJest(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
            return records[i]->state;
    }
    return 0;
}

// FUNCTION: GAME 0x49d3e0
uint C_shvestky::GetCrashTime(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
            return records[i]->crash_time;
    }
    return 0;
}

// FUNCTION: GAME 0x49d420
uint C_shvestky::GetFireTime(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
            return records[i]->fire_time;
    }
    return 0;
}

// FUNCTION: GAME 0x49d460
int C_shvestky::PocetNasranych(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
            return records[i]->nasrany.size();
    }
    return 0;
}

// FUNCTION: GAME 0x49d4b0
int C_shvestky::PocetNasranychZivych(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            int count = 0;
            for (int j = records[i]->nasrany.size(); j--;)
            {
                if (!records[i]->nasrany[j]->GetDead())
                    count++;
            }
            return count;
        }
    }
    return 0;
}

// FUNCTION: GAME 0x49d520
int C_shvestky::PocetPrestupku(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
            return records[i]->offenses;
    }
    return 0;
}

// FUNCTION: GAME 0x49d560
bool C_shvestky::NeviDoKterePiceVlezl(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human && records[i]->nevi && !arresting_player)
            return true;
    }
    return false;
}

// FUNCTION: GAME 0x49d5b0
bool C_shvestky::ChceHoOpichatKazdyPoldaNaOkresku(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
            return records[i]->alerted;
    }
    return false;
}

// A free car of the road blocks' set up at the position: lights and indicators on, on the radar red (PS2's shape)
// FUNCTION: GAME 0x49d5f0
C_car *C_shvestky::CreateCar(S_vector &pos, S_vector &dir, bool big)
{
    C_car *car = GetTempCar(false);
    if (car)
    {
        car->GetFrame()->SetOn(true);
        car->GetFrame()->SetPos(pos);
        car->GetFrame()->SetDir(dir, 0.0f);
        car->GetFrame()->Update();
        act_mission->GetScene()->SetFrameSector(car->GetFrame());
        car->Reset(0.01f, true);
        car->Rebirth();
        act_mission->GetGame()->InternTempActAdd(car);
        car->SetLight(true);
        car->SetIndicatorAuto(false);
        car->SetIndicatorL(true);
        car->SetIndicatorR(true);
        mafiaIndicators.RadarAddCar(car, 0xffff0000);
    }
    return car;
}

// The road block's spike strip, put on the ground below the position (the name is ours)
// FUNCTION: GAME 0x49d750
C_irenka *C_shvestky::CreateIris(S_vector &pos, S_vector &dir)
{
    C_irenka *iris = GetTempIris();
    if (iris)
    {
        S_vector ground;
        if (gifCollision.TestLineV(S_vector(pos.x, pos.y + 1.0f, pos.z), S_vector(0.0f, -5.0f, 0.0f), &ground, NULL,
                COLF_ALL, 0))
            pos = ground;
        iris->GetFrame()->SetPos(pos);
        iris->GetFrame()->SetDir(dir, 0.0f);
        iris->GetFrame()->Update();
        iris->Activate();
        iris->Rebirth();
        act_mission->GetGame()->InternTempActAdd(iris);
    }
    return iris;
}

// The road block's enemy, armed with a Thompson or a shotgun (the name is ours)
// FUNCTION: GAME 0x49d860
C_entity *C_shvestky::CreateEnemy(S_vector &pos, S_vector &dir)
{
    C_entity *enemy = GetTempEnemy();
    if (enemy)
    {
        enemy->GetFrame()->SetPos(pos);
        enemy->GetFrame()->SetDir(dir, 0.0f);
        enemy->GetFrame()->Update();
        enemy->Activate();
        enemy->Reset();
        enemy->Rebirth();
        act_mission->GetGame()->InternTempActAdd(enemy);
        S_GameItem item;
        if (rnd(2))
        {
            item.id = GAMEITEM_THOMPSON;
            item.ammo_loaded = 50;
            item.ammo_spare = 300;
        }
        else
        {
            item.id = GAMEITEM_SHOTGUN;
            item.ammo_loaded = 8;
            item.ammo_spare = 30;
        }
        item.using_object = NULL;
        enemy->GetInventory().Insert(&item, false);
        enemy->GetInventory().SelectByID(GAMEITEM_THOMPSON, NULL);
        enemy->ChangeWeaponModel();
    }
    return enemy;
}

// Sets up the road block at the road node of road_blocks[index]: along the road, on each side of it, in every lane
// that has a type, policemen, cars and enemies (the three kinds taken at random, the cars at most two on a side), which
// the road block keeps and the police's notice board is told of (the name is ours, the police car coming near it is
// Tick's)
// FUNCTION: GAME 0x49d980
void C_shvestky::CreateRoadBlock(int index, C_human *human)
{
    C_game *game = act_mission->GetGame();
    // The node read as a ushort where it indexes, kept whole (the original's registers)
    uint node = game->GetRoadBlocks()[index].node;
    ushort cross[2];
    // The crossing searches write the distance. The lane loop reuses it as the offset from the road centre.
    float dist;
    cross[0] = act_mission->GetRoads()->FindCrossingFromNode(node | NEARNODE_FLAG,
        act_mission->GetRoads()->GetNodes()[(ushort)node].conns[0], dist);
    cross[1] = act_mission->GetRoads()->FindCrossingFromNode(node | NEARNODE_FLAG,
        act_mission->GetRoads()->GetNodes()[(ushort)node].conns[1], dist);
    if (cross[0] == NEARNODE_NONE || cross[1] == NEARNODE_NONE)
        return;
    int lanes[2];
    lanes[0] = act_mission->GetRoads()->NPC_FindCrossIdxToCross(cross[0], cross[1], node);
    lanes[1] = act_mission->GetRoads()->NPC_FindCrossIdxToCross(cross[1], cross[0], node);
    if (lanes[0] == -1 || lanes[1] == -1)
        return;
    S_vector from = act_mission->GetRoads()->GetPos(act_mission->GetRoads()->GetNodes()[(ushort)node].conns[0]);
    S_vector to = act_mission->GetRoads()->GetPos(act_mission->GetRoads()->GetNodes()[(ushort)node].conns[1]);
    S_vector dir = to - from;
    dir.Normalize();
    S_vector side(dir.z, 0.0f, -dir.x);
    std::vector<C_actor *> enemies;
    int cars = 0;
    for (int s = 0; s < 2; s++)
    {
        dist = 0.0f;
        float along = 1.5f;
        if (!s)
            along = -1.5f;
        S_road_lanes &road = act_mission->GetRoads()->GetCrossings()[cross[s]].lanes[lanes[s]];
        for (int l = 0; l < 4; l++)
        {
            if (road.lane[l].type > LANE_NONE && road.lane[l].type <= LANE_TRAFFIC)
            {
                int kind = rnd(3);
                if (cars < 2 && kind == 2)
                    kind = 1;
                uint enemyId;
                switch (kind)
                {
                case 0:
                case 1:
                {
                    S_vector pos = act_mission->GetRoads()->GetNodes()[game->GetRoadBlocks()[index].node].pos;
                    pos += side * (road.lane[l].width * 0.5f + dist);
                    pos += dir * along;
                    S_vector d = side * (float)(rnd(2) ? 1 : -1);
                    RotateDir(d, rnd() - 0.5f);
                    C_car *car = CreateCar(pos, d, false);
                    if (car)
                    {
                        game->GetRoadBlocks()[index].actors.push_back((uint)car);
                        cars++;
                        along *= -1.0f;
                    }
                    break;
                }
                case 2:
                {
                    S_vector pos = act_mission->GetRoads()->GetNodes()[game->GetRoadBlocks()[index].node].pos;
                    pos += side * (road.lane[l].width * 0.5f + dist);
                    pos += dir * along * 0.5f;
                    S_vector d = side * (float)(rnd(2) ? 1 : -1);
                    RotateDir(d, rnd() * 0.4f - 0.2f);
                    C_actor *iris = CreateIris(pos, d);
                    if (iris)
                    {
                        game->GetRoadBlocks()[index].actors.push_back((uint)iris);
                        along *= -1.0f;
                    }
                    break;
                }
                }
                S_vector pos = act_mission->GetRoads()->GetNodes()[game->GetRoadBlocks()[index].node].pos;
                pos += side * (road.lane[l].width * 0.5f + dist);
                C_entity *enemy = CreateEnemy(pos, dir);
                if (enemy)
                {
                    enemyId = (uint)enemy;
                    game->GetRoadBlocks()[index].actors.push_back(enemyId);
                    C_actor *actor = enemy;
                    enemies.push_back(actor);
                    AddNasrany(human, enemy);
                }
            }
            dist += road.lane[l].width;
        }
        side *= -1.0f;
    }
    if (enemies.size())
    {
        float reach = 50.0f;
        AIManager.police.MamProVasAkciHosi(human, POLICEACT_BARRICADE, enemies, false, &reach);
    }
}

// A free car of the road blocks' with the model name, taken: set up as CreateCar does (PS2's order), without a place
// FUNCTION: GAME 0x49e240
C_car *C_shvestky::MasVolnouPlecku(const char *name)
{
    for (int i = road_block_cars.size(); i--;)
    {
        if (road_block_cars[i].free && !_strcmpi(name, road_block_cars[i].car->GetModelName()))
        {
            road_block_cars[i].free = false;
            road_block_cars[i].car->GetFrame()->SetOn(true);
            road_block_cars[i].car->SetLight(true);
            road_block_cars[i].car->SetIndicatorAuto(false);
            road_block_cars[i].car->SetIndicatorL(true);
            road_block_cars[i].car->SetIndicatorR(true);
            road_block_cars[i].car->SetNotSaved(true);
            mafiaIndicators.RadarAddCar(road_block_cars[i].car, 0xffff0000);
            road_block_cars[i].car->Rebirth();
            act_mission->GetGame()->InternTempActAdd(road_block_cars[i].car);
            act_mission->GetGame()->ClearFrameFromFireHole(road_block_cars[i].car->GetFrame());
            act_mission->GetGame()->ScratchDeleteFromCar(road_block_cars[i].car);
            return road_block_cars[i].car;
        }
    }
    return NULL;
}

// The free ones counted (all of them, or with big only the big ones), then one of them at random: like
// GetTempEnemy
// FUNCTION: GAME 0x49e3c0
C_car *C_shvestky::GetTempCar(bool big)
{
    int i;
    int count = 0;
    for (i = road_block_cars.size(); i--;)
    {
        if (road_block_cars[i].free && (!big || road_block_cars[i].big))
            count++;
    }
    if (!count)
        return NULL;
    int which = rnd(count);
    for (i = road_block_cars.size(); i--;)
    {
        if (road_block_cars[i].free && (!big || road_block_cars[i].big))
        {
            if (!which)
            {
                road_block_cars[i].free = false;
                act_mission->GetGame()->ClearFrameFromFireHole(road_block_cars[i].car->GetFrame());
                act_mission->GetGame()->ScratchDeleteFromCar(road_block_cars[i].car);
                road_block_cars[i].car->SetNotSaved(true);
                return road_block_cars[i].car;
            }
            which--;
        }
    }
    return NULL;
}

// A road block's car freed: out of the game's temporary actors, off the map and the police's board
// FUNCTION: GAME 0x49e490
bool C_shvestky::FreeTempCar(C_car *car)
{
    for (int i = road_block_cars.size(); i--;)
    {
        if (road_block_cars[i].car == car)
        {
            if (!road_block_cars[i].free)
            {
                road_block_cars[i].free = true;
                act_mission->GetGame()->InternTempActDel(road_block_cars[i].car);
                road_block_cars[i].car->DeactivateCar(0);
                road_block_cars[i].car->GetFrame()->SetOn(false);
                road_block_cars[i].car->SetNotSaved(true);
                AIManager.GetPolice().ZinvalidujAktora(road_block_cars[i].car);
            }
            return true;
        }
    }
    return false;
}

// FUNCTION: GAME 0x49e530
int C_shvestky::GetFreeEnemy()
{
    int count = 0;
    for (int i = road_block_enemies.size(); i--;)
    {
        if (road_block_enemies[i].free)
            count++;
    }
    return count;
}

// FUNCTION: GAME 0x49e560
C_irenka *C_shvestky::GetTempIris()
{
    for (int i = road_block_irises.size(); i--;)
    {
        if (road_block_irises[i].free)
        {
            road_block_irises[i].free = false;
            return road_block_irises[i].actor;
        }
    }
    return NULL;
}

// A road block's spike strip freed: out of the game's temporary actors, deactivated
// FUNCTION: GAME 0x49e5a0
bool C_shvestky::FreeTempIris(C_irenka *iris)
{
    for (int i = road_block_irises.size(); i--;)
    {
        if (road_block_irises[i].actor == iris)
        {
            if (!road_block_irises[i].free)
            {
                road_block_irises[i].free = true;
                act_mission->GetGame()->InternTempActDel(road_block_irises[i].actor);
                road_block_irises[i].actor->Deactivate();
            }
            return true;
        }
    }
    return false;
}

// The free ones counted as GetFreeEnemy counts them, then one of them at random (PS2's shape)
// FUNCTION: GAME 0x49e610
C_entity *C_shvestky::GetTempEnemy()
{
    int i;
    int count = 0;
    for (i = road_block_enemies.size(); i--;)
    {
        if (road_block_enemies[i].free)
            count++;
    }
    if (!count)
        return NULL;
    int which = rnd(count);
    for (i = road_block_enemies.size(); i--;)
    {
        if (road_block_enemies[i].free)
        {
            if (!which)
            {
                road_block_enemies[i].free = false;
                return road_block_enemies[i].actor;
            }
            which--;
        }
    }
    return NULL;
}

// A road block's enemy freed. One within 150 m of the camera (not while the game is done, with the pedestrians shown)
// goes back to the pedestrians as a copy of its model (as HUMAN_RETURNTOTRAFF's), the traffic's element made to
// stay; the entity itself is out of the game's temporary actors, deactivated and reset.
// FUNCTION: GAME 0x49e690
bool C_shvestky::FreeTempEnemy(C_entity *enemy)
{
    for (int i = road_block_enemies.size(); i--;)
    {
        if (road_block_enemies[i].actor == enemy)
        {
            if (!road_block_enemies[i].free)
            {
                I3D_frame *frm = road_block_enemies[i].actor->GetFrame();
                S_vector d = act_mission->GetScene()->GetActiveCamera()->GetWorldPos() - frm->GetWorldPos();
                if (d.Magnitude2() < 150.0f * 150.0f && !act_mission->GetGame()->IsGameDone() &&
                    C_traffic_generator::all_visible)
                {
                    I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                    if (model)
                    {
                        model->Duplicate(road_block_enemies[i].actor->GetFrame());
                        model->m_UserData = 0;
                        C_traffic_generator::AddFreePerson(model, NULL, false);
                        C_traffic_element *elem = C_traffic_generator::GetElemFromFrame(model);
                        if (elem)
                            elem->SetModelTypeChar(2, TRAFFIC_KIND_POLICE_B);
                    }
                }
                road_block_enemies[i].free = true;
                act_mission->GetGame()->InternTempActDel(road_block_enemies[i].actor);
                ((C_human *)road_block_enemies[i].actor)->Deactivate();
                road_block_enemies[i].actor->ResetState();
            }
            return true;
        }
    }
    return false;
}

// PS2's order of the cases
// FUNCTION: GAME 0x49e7e0
bool C_shvestky::FreeMyTempActor(C_actor *act)
{
    switch (act->GetType())
    {
    case ACTOR_ENTITY:
        return FreeTempEnemy((C_entity *)act);
    case ACTOR_IRENKA:
        return FreeTempIris((C_irenka *)act);
    case ACTOR_CAR:
        return FreeTempCar((C_car *)act);
    }
    return false;
}

// The actor kept once among those TickDoRiciActors ticks
// FUNCTION: GAME 0x49e820
void C_shvestky::AddDoRiciActor(C_actor *act)
{
    for (int i = do_rici_actors.size(); i--;)
    {
        if (do_rici_actors[i] == act)
            return;
    }
    do_rici_actors.push_back(act);
}

// The actor taken out of them without TickDoRiciActors' work: a police car (of the traffic) leaving the police's
// service runs ChlupatejVystrik
// FUNCTION: GAME 0x49e9e0
void C_shvestky::DelDoRiciActor(C_actor *act)
{
    for (int i = do_rici_actors.size(); i--;)
    {
        if (do_rici_actors[i] == act)
        {
            if (act->GetType() == ACTOR_CAR && ((C_car *)act)->IsPoliceCar())
                C_traffic_car::ChlupatejVystrik();
            GlobalDelNasrany(do_rici_actors[i]);
            do_rici_actors[i] = do_rici_actors.back();
            do_rici_actors.pop_back();
            return;
        }
    }
}

// PS2's order and shapes. The distance is the camera's on the ground, 150 m: an entity goes once it is that far, or by
// its AISTATEF_DISMISSED where its human_type is 4; one in a car (of ACTOR_CAR) goes only once that far, the car
// emptied of it and the loop run again for the car, else it stays and the records forget it. A car goes once it is
// that far with nobody in its seats and no player or entity having it as a car, or once its frame is off; every other
// actor goes at once. The members are read through their classes' accessors, as Tick reads them: as inline calls still
// to come, they leave S_vector's constructor in the inlined operator- out of line, as the original calls it. The test
// of the global actors' pointer itself, not of the actor, is PS2's too.
// FUNCTION: GAME 0x49ea80
void C_shvestky::TickDoRiciActors(bool all)
{
    S_vector pos = act_mission->GetScene()->GetActiveCamera()->GetWorldPos();
    bool again;
    do
    {
        again = false;
        for (uint i = 0; i < do_rici_actors.size();)
        {
            S_vector d = pos - do_rici_actors[i]->GetFrame()->GetWorldPos();
            d.y = 0.0f;
            float dist = d.Magnitude2();
            bool remove = all;
            if (!remove)
            {
                switch (do_rici_actors[i]->GetType())
                {
                case ACTOR_ENTITY:
                    remove = dist > 150.0f * 150.0f;
                    if (!do_rici_actors[i]->GetDead() &&
                        ((C_entity *)do_rici_actors[i])->GetHumanType() == HUMAN_TYPE_POLICE)
                        remove = (((C_entity *)do_rici_actors[i])->GetAiStateFlags() & AISTATEF_DISMISSED) != 0;
                    if (remove)
                    {
                        C_car *car = ((C_entity *)do_rici_actors[i])->GetCar();
                        if (car && car->GetType() == ACTOR_CAR)
                        {
                            remove = dist > 150.0f * 150.0f;
                            if (remove)
                            {
                                car->SetOwner(NULL, ((C_entity *)do_rici_actors[i])->GetSeat(), 0.0f);
                                again = true;
                            }
                            else
                                GlobalDelNasrany(do_rici_actors[i]);
                        }
                    }
                    break;
                case ACTOR_CAR:
                    if (dist > 150.0f * 150.0f)
                    {
                        remove = true;
                        C_car *car = (C_car *)do_rici_actors[i];
                        for (int j = car->GetNumSeats(); j--;)
                        {
                            if (car->GetOwner(j))
                            {
                                remove = false;
                                break;
                            }
                        }
                        if (remove)
                        {
                            for (C_actor **p = C_actor::GetGlobalActors().begin();
                                p < C_actor::GetGlobalActors().end(); p++)
                            {
                                if (p && ((*p)->GetType() == ACTOR_PLAYER || (*p)->GetType() == ACTOR_ENTITY) &&
                                    (((C_human *)*p)->GetCar() == car || ((C_human *)*p)->GetUsingCar() == car))
                                {
                                    remove = false;
                                    break;
                                }
                            }
                        }
                    }
                    else if (!do_rici_actors[i]->GetFrame()->IsOn())
                        remove = true;
                    break;
                default:
                    remove = true;
                }
            }
            if (remove)
            {
                GlobalDelNasrany(do_rici_actors[i]);
                if (do_rici_actors[i]->GetType() == ACTOR_CAR)
                {
                    mafiaIndicators.RadarRemoveCar((C_car *)do_rici_actors[i]);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar((C_car *)do_rici_actors[i]);
                    if (((C_car *)do_rici_actors[i])->IsPoliceCar())
                        C_traffic_car::ChlupatejVystrik();
                }
                act_mission->GetGame()->InvalidateActor(do_rici_actors[i], false);
                if (!FreeMyTempActor(do_rici_actors[i]))
                {
                    act_mission->GetGame()->InvalidateActor(do_rici_actors[i], false);
                    act_mission->GetGame()->RemoveTemporaryActor(do_rici_actors[i]);
                }
                do_rici_actors[i] = do_rici_actors.back();
                do_rici_actors.pop_back();
            }
            else
                i++;
        }
    } while (again);
    if (all)
        do_rici_actors.clear();
}

// Gets rid of the entities among do_rici_actors that were temporary drivers (PS2's order; the erase is the last one's
// moved into its place)
// FUNCTION: GAME 0x49ede0
void C_shvestky::ZlikvidujVsechnyNasraneVyhozeneCuraky()
{
    for (uint i = 0; i < do_rici_actors.size();)
    {
        if (do_rici_actors[i]->GetType() == ACTOR_ENTITY && ((C_human *)do_rici_actors[i])->IsTempDriver())
        {
            GlobalDelNasrany(do_rici_actors[i]);
            act_mission->GetGame()->InvalidateActor(do_rici_actors[i], false);
            if (!FreeMyTempActor(do_rici_actors[i]))
            {
                act_mission->GetGame()->InvalidateActor(do_rici_actors[i], false);
                act_mission->GetGame()->RemoveTemporaryActor(do_rici_actors[i]);
            }
            do_rici_actors[i] = do_rici_actors.back();
            do_rici_actors.pop_back();
        }
        else
            i++;
    }
}

// More policemen for the human, POLICE_SUPPORT's and Tick's: a police car with two policemen (road block enemies) in it,
// set up at a road node 0.66 of the range away from him at the most (ten tries of a random direction, each starting
// from the last node found), facing him. Only while the human has a record and two enemies are free. PS2's is the same
// but for its test of the police cars out (PocetPolicejnichPlechovekVRici) and its sight manager's Add.
// FUNCTION: GAME 0x49eee0
bool C_shvestky::DalsiChalpiDoPartie(C_human *human, uint mode, float range)
{
    if (!human)
        return false;
    if (GetFreeEnemy() < 2)
        return false;
    C_roads *roads = act_mission->GetRoads();
    if (!roads->GetNodes().size())
        return false;
    int i = records.size();
    while (i--)
    {
        if (records[i]->human == human)
            break;
        if (i == 0)
            return false;
    }
    if (i < 0)
        return false;
    S_vector pos = human->GetFrame()->GetWorldPos();
    float radius = range * 0.66f;
    int tries = 10;
    for (; tries; tries--)
    {
        S_vector offset(0.0f, 0.0f, range);
        RotateDirNoNorm(offset, rnd() * (2.0f * PI));
        pos += offset;
        ushort node = act_mission->GetRoads()->GetNearNode(pos);
        pos = act_mission->GetRoads()->GetNodes()[node].pos;
        S_vector diff = pos - human->GetWorldPos();
        if (diff.Magnitude2() > radius * radius)
            break;
    }
    if (tries < 1)
        return false;
    S_vector dir;
    dir = human->GetFrame()->GetWorldPos() - pos;
    dir.Normalize();
    C_car *car = CreateCar(pos, dir, true);
    if (!car)
        return false;
    std::vector<C_actor *> policemen;
    if (C_actor *officer0 = GetTempEnemy())
    {
        C_actor *member = officer0;
        policemen.push_back(member);
    }
    if (C_actor *officer1 = GetTempEnemy())
    {
        C_actor *member = officer1;
        policemen.push_back(member);
    }
    for (uint j = 0; j < policemen.size(); j++)
    {
        S_vector zero(0.0f, 0.0f, 0.0f);
        policemen[j]->GetFrame()->SetPos(zero);
        policemen[j]->GetFrame()->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
        policemen[j]->GetFrame()->Update();
        ((C_entity *)policemen[j])->Activate();
        ((C_entity *)policemen[j])->Reset();
        policemen[j]->Rebirth();
        act_mission->GetGame()->InternTempActAdd(policemen[j]);
        S_GameItem item;
        item.id = GAMEITEM_SHOTGUN;
        item.ammo_loaded = 8;
        item.ammo_spare = 30;
        item.using_object = NULL;
        ((C_entity *)policemen[j])->GetInventory().Insert(&item, false);
        item.id = GAMEITEM_SW_MP;
        item.ammo_loaded = 6;
        item.ammo_spare = 30;
        item.using_object = NULL;
        ((C_entity *)policemen[j])->GetInventory().Insert(&item, false);
        ((C_entity *)policemen[j])->GetInventory().SelectByID(GAMEITEM_SHOTGUN, NULL);
        ((C_entity *)policemen[j])->ChangeWeaponModel();
        ((C_entity *)policemen[j])->Intern_UseCar(car, j);
        AddDoRiciActor(policemen[j]);
        records[i]->AddNasrany(policemen[j]);
    }
    AddDoRiciActor(car);
    car->SetPoliceCar(true);
    car->lights |= VLIGHT_LIGHT;
    if (car->wake_up)
        car->wake_up(car->GetCallbackContext());
    car->lights &= ~VLIGHT_INDICATOR_AUTO;
    mafiaIndicators.RadarAddCar(car, 0xffff0000);
    range += 20.0f;
    AIManager.GetPolice().MamProVasAkciHosi(human, mode, policemen, (records[i]->flags & SHVF_FORCE_ARREST) != 0,
        &range);
    return true;
}

// FUNCTION: GAME 0x49f540
void C_shvestky::GlobalDelNasrany(C_actor *act)
{
    for (int i = records.size(); i--;)
        records[i]->DelNasrany(act);
}

// FUNCTION: GAME 0x49f580
void C_shvestky::AddNasrany(C_human *human, C_actor *act)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            records[i]->AddNasrany(act);
            return;
        }
    }
}

// The actor angry at the human, once (PS2's shape)
// FUNCTION: GAME 0x49f5d0
void C_shvestky::S_shvestky::AddNasrany(C_actor *act)
{
    for (int i = nasrany.size(); i--;)
    {
        if (nasrany[i] == act)
            return;
    }
    nasrany.push_back(act);
}

// FUNCTION: GAME 0x49f780
void C_shvestky::S_shvestky::DelNasrany(C_actor *act)
{
    for (int i = nasrany.size(); i--;)
    {
        if (nasrany[i] == act)
        {
            nasrany[i] = nasrany.back();
            nasrany.pop_back();
            return;
        }
    }
}

// FUNCTION: GAME 0x49f7e0
void C_shvestky::DamMuPokuritJesteVice(C_human *human, bool kill)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (!records[i]->nasrany.size())
                return;
            int state = kill ? SHVSTATE_KILL : SHVSTATE_ARREST;
            if (records[i]->state < state)
                records[i]->state = state;
            return;
        }
    }
}

// The human's record cleared, the offense counted for the player only while arresting_player is set (PS2's order)
// FUNCTION: GAME 0x49f850
void C_shvestky::DobreMiPokuril_MuzeJitDom(C_human *human, bool count_offense)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            records[i]->flags = 0;
            records[i]->flags2 = 0;
            records[i]->car_steal_time = 0;
            records[i]->fire_time = 0;
            records[i]->illegal_path_time = 0;
            records[i]->collision_time = 0;
            records[i]->crash_time = 0;
            records[i]->boxing_time = 0;
            records[i]->signal_time = 0;
            records[i]->block_way = false;
            if (count_offense && (records[i]->human != act_mission->GetGame()->GetPlayer() || arresting_player))
                records[i]->offenses++;
            records[i]->state = 0;
            records[i]->new_state = 0;
            records[i]->wanted_time = -1;
            records[i]->hits_time = -1;
            records[i]->hits = 0;
            records[i]->run_over = 0;
            records[i]->alerted = false;
            records[i]->nevi = false;
            records[i]->support_level = 0;
            records[i]->rammed_car = 0;
            return;
        }
    }
}

// The police sent after the human (PS2 name, Czech, "Vasek went boozing to the party"): the pedestrians near him made
// policemen, and with free road block enemies at hand (GetFreeEnemy) the traffic's police cars (HulaaaaaMuf) or new
// ones, each with an enemy driver, put round him; the police are told of the pedestrians and of the drivers
// FUNCTION: GAME 0x49f980
void C_shvestky::VasekSelChlastatNaOslavu(C_human *human, const S_vector &pos, float range, bool skip_lost,
    bool joined)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (skip_lost && records[i]->nevi)
            {
                records[i]->reason = -1;
                return;
            }
            if (arresting_player && records[i]->human == act_mission->GetGame()->GetPlayer())
                return;
            uint mode = POLICEACT_FINE_CAR;
            float reach = 50.0f;
            switch (records[i]->state)
            {
            case SHVSTATE_FINE:
                mode = POLICEACT_FINE_CAR;
                reach = 25.0f;
                break;
            case SHVSTATE_ARREST:
                mode = POLICEACT_ARREST_CAR;
                reach = 45.0f;
                break;
            case SHVSTATE_KILL:
                mode = POLICEACT_KILL_CAR;
                reach = 65.0f;
                break;
            }
            if (records[i]->alerted)
                AIManager.GetPolice().PanoveJdeteNekdoPoZmrdovi(records[i]->human);
            bool in_front = records[i]->state < SHVSTATE_KILL;
            if (in_front && (records[i]->flags & SHVF_RAM_POLICE_CAR))
                in_front = false;
            {
                std::vector<C_actor *> actors;
                C_traffic_generator::FizlosNamakatDoAkce(records[i]->human, mode, actors, !joined, reach, in_front);
                if (actors.size())
                {
                    for (int j = actors.size(); j--;)
                        records[i]->AddNasrany(actors[j]);
                    if (records[i]->reason > -1 && records[i]->human == act_mission->GetGame()->GetPlayer())
                    {
                        if (joined)
                            mafiaIndicators.ConsoleAddTextByID(SHVTEXT_COP_JOINED, 0xffff0000);
                        else
                            mafiaIndicators.ConsoleAddTextByID(records[i]->reason + SHVTEXT_COP_REASON, 0xffff0000);
                    }
                }
            }
            C_car *car = NULL;
            if (records[i]->flags & SHVF_RAM_POLICE_CAR)
            {
                records[i]->flags &= ~SHVF_RAM_POLICE_CAR;
                car = (C_car *)records[i]->rammed_car;
                records[i]->rammed_car = 0;
            }
            int free_enemies = GetFreeEnemy();
            if (free_enemies > 1)
            {
                bool told = false;
                std::vector<C_car *> cars;
                C_traffic_car::HulaaaaaMuf(records[i]->human, cars, free_enemies / 2, in_front, car, reach * reach);
                std::vector<C_actor *> drivers;
                for (int k = cars.size(); k--;)
                {
                    car = cars[k];
                    C_entity *enemy = GetTempEnemy();
                    if (enemy)
                        drivers.push_back(enemy);
                    enemy = GetTempEnemy();
                    if (enemy)
                        drivers.push_back(enemy);
                    for (uint j = 0; j < drivers.size(); j++)
                    {
                        drivers[j]->GetFrame()->SetPos(S_vector(0.0f, 0.0f, 0.0f));
                        drivers[j]->GetFrame()->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
                        drivers[j]->GetFrame()->Update();
                        ((C_human *)drivers[j])->Activate();
                        ((C_entity *)drivers[j])->Reset();
                        drivers[j]->Rebirth();
                        act_mission->GetGame()->InternTempActAdd(drivers[j]);
                        // The police's revolver, as FizlosNamakatDoAkce's
                        S_GameItem item;
                        item.id = GAMEITEM_SW_MP;
                        item.ammo_loaded = 6;
                        item.ammo_spare = 30;
                        item.using_object = NULL;
                        ((C_human *)drivers[j])->GetInventory().Insert(&item, false);
                        ((C_human *)drivers[j])->GetInventory().SelectByID(GAMEITEM_COLT_1911, NULL);
                        ((C_human *)drivers[j])->ChangeWeaponModel();
                        ((C_human *)drivers[j])->Intern_UseCar(car, j);
                        AddDoRiciActor(drivers[j]);
                        records[i]->AddNasrany(drivers[j]);
                    }
                    AddDoRiciActor(car);
                    car->SetPoliceCar(true);
                    car->SetLight(true);
                    car->SetIndicatorAuto(false);
                    mafiaIndicators.RadarAddCar(car, 0xffff0000);
                    if (drivers.size())
                    {
                        told = true;
                        float radius = 300.0f;  // the barricade's radius in MamProVasAkciHosi's data; unused by these modes
                        AIManager.GetPolice().MamProVasAkciHosi(records[i]->human, mode, drivers, !joined, &radius);
                        drivers.clear();
                    }
                }
                if (told && records[i]->reason > -1 && records[i]->human == act_mission->GetGame()->GetPlayer())
                {
                    if (joined)
                        mafiaIndicators.ConsoleAddTextByID(SHVTEXT_CAR_JOINED, 0xffff0000);
                    else
                        mafiaIndicators.ConsoleAddTextByID(records[i]->reason + SHVTEXT_CAR_REASON, 0xffff0000);
                }
            }
            records[i]->reason = -1;
            return;
        }
    }
}

// The police are told of the human: the player's alerts every cop, with the message and the time until he is let go
// by the state (PS2's order)
// FUNCTION: GAME 0x49ff80
void C_shvestky::NabonzovalJsemHo(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            if (!records[i]->alerted && records[i]->human == act_mission->GetGame()->GetPlayer())
            {
                mafiaIndicators.ConsoleAddTextByID(SHVTEXT_ALERTED, 0xffff0000);
                switch (records[i]->state)
                {
                case SHVSTATE_FINE:
                    records[i]->wanted_time = 20000;
                    break;
                case SHVSTATE_ARREST:
                    records[i]->wanted_time = 40000;
                    break;
                case SHVSTATE_KILL:
                    records[i]->wanted_time = 60000;
                    break;
                }
                records[i]->wanted_time_start = records[i]->wanted_time;
            }
            records[i]->alerted = true;
            return;
        }
    }
}

// The human hit the policeman: SHVF_HIT_POLICEMAN set, and the records' timer runs out its period
// FUNCTION: GAME 0x4a0040
void C_shvestky::DalJsemPochuzkariDoDrzky(C_human *human)
{
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human)
        {
            records[i]->flags |= SHVF_HIT_POLICEMAN;
            int left = records_timer.period - records_timer.time;
            if (left > 0)
                records_timer.Tick(left);
            return;
        }
    }
}

// The actor rammed a police car at more than 2.8: SHVF_RAM_POLICE_CAR set, rammed_car the car, hard_ram above 9.7
// FUNCTION: GAME 0x4a00a0
void C_shvestky::StrcilJsemHoPoldumDoVyfuku(C_actor *act, C_car *car, float f)
{
    if (!(f < 2.8f))
    {
        for (int i = records.size(); i--;)
        {
            if (records[i]->human == act)
            {
                records[i]->hard_ram = f > 9.7f;
                records[i]->flags |= SHVF_RAM_POLICE_CAR;
                records[i]->rammed_car = car;
                int left = records_timer.period - records_timer.time;
                if (left > 0)
                    records_timer.Tick(left);
                return;
            }
        }
    }
}

// FUNCTION: GAME 0x4a0150
void C_shvestky::ZalozSpisATahniDoRiti_Haleluja(C_human *human, C_actor *act, bool on_foot)
{
    if (!active)
        return;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == human && records[i]->human->GetCar() != records[i]->known_car)
        {
            records[i]->known_car = (C_car *)act;
            records[i]->known_on_foot = on_foot;
            return;
        }
    }
}

// The player's record: somebody alive angry at him, or a record with a state, or an alerted one, that knows where he
// is
// FUNCTION: GAME 0x4a01c0
bool C_shvestky::IdePoliciePoPlayeroviBoPumper()
{
    C_human *player = act_mission->GetGame()->GetPlayer();
    if (!player)
        return false;
    if (PocetNasranychZivych(player))
        return true;
    for (int i = records.size(); i--;)
    {
        if (records[i]->human == player && (records[i]->state || records[i]->alerted) && !records[i]->nevi)
            return true;
    }
    return false;
}

// A police car the human gets into: its frame named "corepoli_NNNN" with a running number (the static's marker is in
// the header)
// FUNCTION: GAME 0x4a0230
void C_shvestky::RenamePoliceCar(C_car *car)
{
    static int police_car_count = 0;
    for (int i = road_block_cars.size(); i--;)
    {
        if (road_block_cars[i].car == car)
        {
            char name[32];
            // STRING: GAME 0x634a08
            sprintf(name, "corepoli_%04i", police_car_count);
            police_car_count++;
            car->GetFrame()->SetName(name);
            return;
        }
    }
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x005bd4f0
// $E100

// SYNTHETIC: GAME 0x4a02f0
// $E100

// SYNTHETIC: GAME 0x004aa720
// $E99

// SYNTHETIC: GAME 0x005d8d80
// $E99

// SYNTHETIC: GAME 0x4a0310
// $E99
