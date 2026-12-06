// The police (PS2 jp_ai_prislusnici.cpp, "prislusnici" the police officers; the PC's file is most likely the one at
// 0x538c80-0x53e4ac, docs/game-files.md), written whole in PS2's order: the police actions' functions
// (ai_police_action), then the notice board's (ai_police_nastenka) and its frames' (ai_animitem_manager). PS2's
// ProhodteSiHodnosti has no PC function; the vector templates the board's MamProVasAkciHosi reaches come last
// (jp_ai_prislusnici.h). Tick's switch on the state has its cases in the order the original lays them out (0, 2, 4,
// 1, 3, 5, 7), which is the source's under a jump table.
//
// Open:
// - Tick: registers the head leaves live across the switch (the suspect in ecx, his car in eax) that the cases reuse
//   and ours reload; the head's dead store to member_walks, which the original keeps; std::copy in the members'
//   erase, which the original calls out of line; the sums of squares the original adds x, z, y in cases 0 and 2;
//   the frame.
// - PanoveKokotPremistujePrdel: a frame 4 bytes smaller than the original's, and its zero register.

#include "ai/jp_ai_prislusnici.h"

#include "I3D/I3D.h"
#include "actors/C_human.h"
#include "ai/C_shvestky.h"
#include "ai/C_sledovacka.h"
#include "ai/jp_ai_entity.h"
#include "ai/jp_ai_groups.h"
#include "ai/jp_ai_main.h"
#include "collision/g_colls.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "mission/m_cache.h"
#include "vehicles/C_car.h"
#include "vehicles/C_railway.h"
#include "vehicles/C_trf_c.h"

// FUNCTION: GAME 0x538c80
void ai_police_action::HosiKoncime(C_actor *actor, bool b)
{
    uint i;
    if (car) {
        car->siren = false;
        C_actor::DelFrameForPossibleColl(car->frame);
        C_sledovacka::EnableChangeTables(true);
        act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
        substate = state;
        state = 7;
        for (i = 0; i < members.size(); i++) {
            C_entity *entity = (C_entity *)members[i];
            if (!b || actor != entity)
                entity->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
        }
        act_mission->GetGame()->GetShvestky()->ZalozSpisATahniDoRiti_Haleluja(suspect, suspect_car, on_foot);
    } else {
        for (i = 0; i < members.size(); i++) {
            C_entity *entity = (C_entity *)members[i];
            if (!b || actor != entity)
                entity->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
        }
        members.clear();
        AIManager.police.AkceDokoncenaPlukovniku(this);
    }
}

// FUNCTION: GAME 0x538da0
void ai_police_action::EventVsem(C_actor *actor, uint event, void *data)
{
    uint i;
    for (i = 0; i < members.size(); i++) {
        C_entity *entity = (C_entity *)members[i];
        if (entity != actor)
            entity->Event(actor, event, data);
    }
}

// FUNCTION: GAME 0x538df0
void ai_police_action::Tick(uint time)
{
    C_human *human = suspect;
    int vole;
    int i;
    uint hunt_flags;
    uint hunt_time;
    uint game_time = act_mission->game->game_time;
    if (!human->alive)
        goto finish;
    if (flags & POLICEACT_F_2) {
        flags &= ~POLICEACT_F_2;
        TakZnovuDoToho();
    }
    if (game_time > unknown_54) {
        flags = (flags & ~(POLICEACT_F_8 | POLICEACT_F_10)) | POLICEACT_F_20 | POLICEACT_F_40;
        unknown_54 = game_time + 3000;
    }
    flags &= ~POLICEACT_F_KICKING;
    for (i = members.size() - 1; i >= 0; i--) {
        C_entity *member = (C_entity *)members[i];
        if (member->action_manager.hasAction(AIACTION_KICKDRIVER, NULL, false))
            flags |= POLICEACT_F_KICKING;
        if (!member->alive) {
            members.erase(&members[i]);
            if (member->killer == suspect && !member->car)
                AIManager.police.PlukovnikuRadsiHoSejmemNebudemSeSrat(suspect);
            if (members.empty()) {
                if (car) {
                    C_actor::DelFrameForPossibleColl(car->frame);
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->siren = false;
                }
                AIManager.police.AkceDokoncenaPlukovniku(this);
                return;
            }
        }
    }
    if (car) {
        int outside = members.size();
        int owner_in = 0;
        int member_walks = 0;
        for (i = members.size() - 1; i >= 0; i--) {
            C_entity *member = (C_entity *)members[i];
            if (member->ai_substate == 8 && member->car == car) {
                outside--;
                if (member == car->GetOwner(0))
                    owner_in = 1;
            }
            if (member->ai_substate == 0) {
                outside--;
                if (member == car->GetOwner(0))
                    owner_in = 1;
                if (!member->car)
                    member_walks = 1;
            }
        }
        if (outside == 0 && owner_in) {
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
            C_actor::DelFrameForPossibleColl(car->frame);
            if (C_traffic_car::NoTakMiTedaDajTuPleckuJaJuOdvezu(car))
                return;
            if (car->speed < 1.0f) {
                car->police_car = false;
                ZbavSeAutaSmrdi(outside);
            }
            return;
        }
        if (car->IsCarUsable(2))
            unusable_time = 0;
        else
            unusable_time += time;
        if (!car->IsCarUsable(1))
            unusable_time = 20000;
        if (unusable_time > 10000) {
            act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
            car->siren = false;
            if (car->speed < 0.5f)
                EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
            bool empty_car = true;
            for (i = members.size() - 1; i >= 0; i--) {
                if (((C_entity *)members[i])->car == car)
                    empty_car = false;
            }
            if (empty_car) {
                car = NULL;
                switch (state) {
                case 0:
                    state = 1;
                    substate = 1;
                    break;
                case 2:
                    state = 3;
                    substate = 1;
                    break;
                case 4:
                    state = 5;
                    substate = 1;
                    break;
                case 7:
                    goto finish;
                }
            }
        }
    }
    if (car && state != 7) {
        vole = act_mission->GetGame()->GetSledovacka()->GetVoleMode(car);
        if (suspect_car != human->car) {
            if (substate == 0) {
                if (last_pos_time > 0) {
                    switch (vole) {
                    case 1:
                    case 3:
                        C_sledovacka::EnableChangeTables(false);
                        act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                        act_mission->GetGame()->GetSledovacka()->AddCarHunt(car, NULL, 0, 0, last_pos,
                            AIManager.police.speed_factor);
                        break;
                    }
                } else {
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->siren = false;
finish:
                    HosiKoncime(NULL, false);
                    return;
                }
            }
        } else if (vole != 0) {
            if (vole > 1 && vole <= 4) {
                hunt_time = 15;
                switch (state) {
                case 0:
                    hunt_flags = SLEDF_UNKNOWN_400;
                    hunt_time = 60;
                    break;
                case 2:
                    hunt_flags = SLEDF_UNKNOWN_800;
                    hunt_time = 15;
                    break;
                case 4:
                    hunt_flags = SLEDF_UNKNOWN_200;
                    hunt_time = 30;
                    break;
                }
                car->siren = true;
                C_sledovacka::EnableChangeTables(true);
                act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                S_vector no_pos(0.0f, 0.0f, 0.0f);
                act_mission->GetGame()->GetSledovacka()->AddCarHunt(car, suspect, hunt_flags, hunt_time, no_pos,
                    AIManager.police.speed_factor);
            }
        } else if (substate != 1) {
            int j = 0;
            while (j < members.size() && ((C_entity *)members[j])->car == car)
                j++;
            hunt_time = 15;
            switch (state) {
            case 0:
                hunt_flags = SLEDF_UNKNOWN_400;
                hunt_time = 40;
                break;
            case 2:
                hunt_flags = SLEDF_UNKNOWN_800;
                break;
            case 4:
                hunt_flags = SLEDF_UNKNOWN_200;
                hunt_time = 23;
                break;
            }
            car->siren = true;
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
            S_vector no_pos(0.0f, 0.0f, 0.0f);
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(car, suspect, hunt_flags, hunt_time, no_pos,
                AIManager.police.speed_factor);
            C_actor::DelFrameForPossibleColl(car->frame);
        }
    }
    PanoveCekamVasNaWCSesynchronizujemSiCas(time);
    bool must_enter = true;
    if (suspect->car == suspect_car)
        must_enter = false;
    if (!suspect->car && on_foot)
        must_enter = false;
    switch (state) {
    case 0:
        // The action still has its car (substate 0): it ends if the car is too far from the human (by seen_time and
        // last_seen, in ms); with the car given up the officers are told to leave it (NOCAR) when they are far, and the
        // human is reported while they are near
        if (substate == 0) {
            if (seen_time > 40000) {
                if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect))
                    act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
            }
            if (game_time - last_seen > 30000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                S_vector car_pos = car->GetFrame()->GetWorldPos();
                S_vector d = car_pos - human_pos;
                float dist2 = d.x * d.x + d.y * d.y + d.z * d.z;
                if (dist2 > 22500.0f) {
                    HosiKoncime(NULL, false);
                    return;
                }
                if (dist2 > 400.0f || must_enter) {
                    if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect))
                        act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
                    HosiKoncime(NULL, false);
                    return;
                }
            }
        } else {
            uint dt = game_time - last_seen;
            if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect) && dt > 10000 &&
                next_call_time < game_time) {
                next_call_time = game_time + 3000;
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *officer = (C_entity *)members[i];
                    if (officer->ai_substate == 7) {
                        S_vector officer_pos = officer->GetFrame()->GetWorldPos();
                        S_vector d = officer_pos - human_pos;
                        float dist2 = d.x * d.x + d.y * d.y + d.z * d.z;
                        if (dist2 > 400.0f || must_enter) {
                            std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
                            for (uint j = 0; j < phones.size(); j++) {
                                S_vector delta;
                                if (phones[j].frame)
                                    delta = phones[j].frame->GetWorldPos() - officer_pos;
                                else
                                    delta = phones[j].cache_model->pos - officer_pos;
                                if (delta.Square() < 1600.0f) {
                                    next_call_time += 10000;
                                    officer->Event(NULL, ENTITY_EVENT_POLICE_CALL, &j);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if (dt > 40000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *officer = (C_entity *)members[i];
                    S_vector officer_pos = officer->GetFrame()->GetWorldPos();
                    float dist2 = (officer_pos - human_pos).Square();
                    if (dist2 > 400.0f || must_enter)
                        officer->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
            if (dt > 5000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *officer = (C_entity *)members[i];
                    S_vector officer_pos = officer->GetFrame()->GetWorldPos();
                    float dist2 = (officer_pos - human_pos).Square();
                    if (dist2 > 40000.0f)
                        officer->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
        }
        break;
    case 2:
        // State 2, as 0 but the human in a car that drives fast is reported to the colonel
        // (PlukovnikuRadsiHoZatknemNebudemSeSrat), and the action ends when the car is far
        if (substate == 0) {
            if (seen_time > 15000 && suspect->GetCar()) {
                C_car *human_car = suspect->GetCar();
                switch (human_car->type) {
                case ACTOR_CAR:
                    if (human_car->speed > 5.0f)
                        AIManager.police.PlukovnikuRadsiHoZatknemNebudemSeSrat(suspect);
                    break;
                case ACTOR_RAILWAY:
                    if (((C_railway *)human_car)->drive_speed > 4.0f)
                        AIManager.police.PlukovnikuRadsiHoZatknemNebudemSeSrat(suspect);
                    break;
                }
            }
            if (game_time - last_seen > 30000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                S_vector car_pos = car->GetFrame()->GetWorldPos();
                float dist2 = (car_pos - human_pos).Square();
                if (dist2 > 22500.0f) {
                    HosiKoncime(NULL, false);
                    return;
                }
            }
        } else {
            uint dt = game_time - last_seen;
            if (dt > 15000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *officer = (C_entity *)members[i];
                    S_vector officer_pos = officer->GetFrame()->GetWorldPos();
                    float dist2 = (officer_pos - human_pos).Square();
                    if (dist2 > 400.0f || must_enter)
                        officer->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
            if (dt > 5000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *officer = (C_entity *)members[i];
                    S_vector officer_pos = officer->GetFrame()->GetWorldPos();
                    float dist2 = (officer_pos - human_pos).Square();
                    if (dist2 > 40000.0f)
                        officer->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
        }
        break;
    case 4:
        if (substate == 0) {
            if (seen_time > 40000 &&
                !act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect))
                act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
            if (game_time - last_seen > 30000) {
                S_vector human_pos = suspect->frame->GetWorldPos();
                S_vector car_pos = car->frame->GetWorldPos();
                S_vector d = car_pos - human_pos;
                float dist = d.y * d.y + d.z * d.z + d.x * d.x;
                if (dist > 22500.0f) {
                    HosiKoncime(NULL, false);
                    return;
                }
                if (dist > 400.0f || must_enter) {
                    if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect))
                        act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
                    HosiKoncime(NULL, false);
                    return;
                }
            }
        } else {
            uint elapsed = game_time - last_seen;
            if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect) &&
                elapsed > 10000 && next_call_time < game_time) {
                next_call_time = game_time + 3000;
                S_vector human_pos = suspect->frame->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    if (member->ai_substate == 7) {
                        S_vector member_pos = member->frame->GetWorldPos();
                        S_vector d = member_pos - human_pos;
                        if (d.y * d.y + d.z * d.z + d.x * d.x > 400.0f || must_enter) {
                            std::vector<C_game::S_Telephone> &phones = act_mission->game->GetTelephones();
                            for (uint phone = 0; phone < phones.size(); phone++) {
                                S_vector diff;
                                if (phones[phone].frame)
                                    diff = phones[phone].frame->GetWorldPos() - member_pos;
                                else
                                    diff = phones[phone].cache_model->pos - member_pos;
                                if (diff.y * diff.y + diff.z * diff.z + diff.x * diff.x < 1600.0f) {
                                    next_call_time += 10000;
                                    member->Event(NULL, ENTITY_EVENT_POLICE_CALL, &phone);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if (elapsed > 5000) {
                S_vector human_pos = suspect->frame->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    S_vector member_pos = member->frame->GetWorldPos();
                    S_vector d = member_pos - human_pos;
                    if (d.y * d.y + d.z * d.z + d.x * d.x > 40000.0f)
                        member->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
            if (elapsed > 30000) {
                S_vector human_pos = suspect->frame->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    S_vector member_pos = member->frame->GetWorldPos();
                    S_vector d = member_pos - human_pos;
                    if (d.y * d.y + d.z * d.z + d.x * d.x > 400.0f || must_enter)
                        member->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
        }
        break;
    case 1:
        // After 30 s the district hears of the human, after 40 s the officers more than 20 m from him (or
        // all of them with must_enter) leave, after 5 s those 200 m away, and after 10 s an officer 20 m away calls the
        // police from a telephone within 40 m of him
        {
            if (game_time - start_time > 30000) {
                if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(human))
                    act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
            }
            uint elapsed = game_time - last_seen;
            if (elapsed > 40000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    S_vector member_pos = member->GetFrame()->GetWorldPos();
                    S_vector diff = member_pos - human_pos;
                    if (diff.y * diff.y + diff.z * diff.z + diff.x * diff.x > 400.0f || must_enter)
                        ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
            if (elapsed > 5000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    S_vector member_pos = member->GetFrame()->GetWorldPos();
                    S_vector diff = member_pos - human_pos;
                    if (diff.y * diff.y + diff.z * diff.z + diff.x * diff.x > 40000.0f)
                        ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
            if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect) && elapsed > 10000 &&
                next_call_time < game_time) {
                next_call_time = game_time + 3000;
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    S_vector member_pos = member->GetFrame()->GetWorldPos();
                    S_vector to_human = member_pos - human_pos;
                    if (to_human.y * to_human.y + to_human.z * to_human.z + to_human.x * to_human.x > 400.0f) {
                        std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
                        for (uint phone = 0; phone < phones.size(); phone++) {
                            S_vector diff;
                            if (phones[phone].frame)
                                diff = phones[phone].frame->GetWorldPos() - member_pos;
                            else
                                diff = phones[phone].cache_model->pos - member_pos;
                            if (diff.Square() < 1600.0f) {
                                next_call_time += 10000;
                                ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_CALL, &phone);
                                break;
                            }
                        }
                    }
                }
            }
        }
        break;
    case 3:
        {
            uint elapsed = game_time - last_seen;
            if (elapsed > 15000) {
                S_vector human_pos = suspect->frame->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    S_vector member_pos = member->frame->GetWorldPos();
                    S_vector d = member_pos - human_pos;
                    if (d.y * d.y + d.z * d.z + d.x * d.x > 400.0f || must_enter)
                        member->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
            if (elapsed > 5000) {
                S_vector human_pos = suspect->frame->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    S_vector member_pos = member->frame->GetWorldPos();
                    S_vector d = member_pos - human_pos;
                    if (d.y * d.y + d.z * d.z + d.x * d.x > 40000.0f)
                        member->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
        }
        break;
    case 5:
        // The same, with the call made only by an officer in the sub-state 7 (looking around)
        {
            uint elapsed = game_time - last_seen;
            if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(human) && elapsed > 10000 &&
                next_call_time < game_time) {
                next_call_time = game_time + 3000;
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    if (((C_entity *)member)->ai_substate == 7) {
                        S_vector member_pos = member->GetFrame()->GetWorldPos();
                        S_vector to_human = member_pos - human_pos;
                        if (to_human.y * to_human.y + to_human.z * to_human.z + to_human.x * to_human.x > 400.0f) {
                            std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
                            for (uint phone = 0; phone < phones.size(); phone++) {
                                S_vector diff;
                                if (phones[phone].frame)
                                    diff = phones[phone].frame->GetWorldPos() - member_pos;
                                else
                                    diff = phones[phone].cache_model->pos - member_pos;
                                if (diff.Square() < 1600.0f) {
                                    next_call_time += 10000;
                                    ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_CALL, &phone);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if (elapsed > 30000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    S_vector member_pos = member->GetFrame()->GetWorldPos();
                    S_vector diff = member_pos - human_pos;
                    if (diff.y * diff.y + diff.z * diff.z + diff.x * diff.x > 400.0f || must_enter)
                        ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
            if (elapsed > 5000) {
                S_vector human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    S_vector member_pos = member->GetFrame()->GetWorldPos();
                    S_vector diff = member_pos - human_pos;
                    if (diff.y * diff.y + diff.z * diff.z + diff.x * diff.x > 40000.0f)
                        ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
        }
        break;
    case 7:
        {
            S_vector cam_pos = act_mission->scene->GetActiveCamera()->GetWorldPos();
            for (uint i = 0; i < members.size(); i++) {
                C_actor *member = members[i];
                S_vector d = member->frame->GetWorldPos() - cam_pos;
                if (d.y * d.y + d.z * d.z + d.x * d.x > 40000.0f)
                    ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
            }
        }
        break;
        break;
    }
    switch (state) {
    case 0:
        if (unknown_38 < act_mission->GetGame()->GetGameTime())
            act_mission->GetGame()->GetShvestky()->SerSeMuDoCesty(human);
        // fall through
    case 2:
    case 4:
        switch (substate) {
        case 1:
        {
            S_vector car_pos = car->frame->GetWorldPos();
            S_vector human_pos = human->frame->GetWorldPos();
            S_vector car_d = human_pos - car_pos;
            float dist = car_d.y * car_d.y + car_d.z * car_d.z + car_d.x * car_d.x;
            float speed;
            if (human->car) {
                switch (human->car->type) {
                case ACTOR_CAR:
                    speed = human->car->speed;
                    break;
                case ACTOR_RAILWAY:
                    speed = ((C_railway *)human->car)->drive_speed;
                    break;
                default:
                {
                    S_vector velocity;
                    human->car->GetActorSpeed(velocity);
                    speed = velocity.Magnitude();
                }
                }
            }
            if ((human->car && speed > 1.4f) || dist > 6400.0f) {
                int outside = 0;
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    if (member->type == ACTOR_ENTITY) {
                        if (member->ai_substate == 8)
                            goto done;
                        if (member->car != car)
                            outside++;
                        S_vector member_pos = member->frame->GetWorldPos();
                        S_vector human_pos = human->frame->GetWorldPos();
                        S_vector human_d = human_pos - member_pos;
                        float human_dist = human_d.y * human_d.y + human_d.z * human_d.z + human_d.x * human_d.x;
                        S_vector member_d = car_pos - member_pos;
                        float car_dist = member_d.y * member_d.y + member_d.z * member_d.z + member_d.x * member_d.x;
                        if (human_dist > car_dist || human_dist > 2500.0f)
                            member->Event(NULL, ENTITY_EVENT_POLICE_STATE_4, NULL);
                    }
                }
                if (outside == 0) {
                    hunt_time = 15;
                    switch (state) {
                    case 0:
                        hunt_flags = SLEDF_UNKNOWN_400;
                        hunt_time = 60;
                        break;
                    case 2:
                        hunt_flags = SLEDF_UNKNOWN_800;
                        hunt_time = 15;
                        break;
                    case 4:
                        hunt_flags = SLEDF_UNKNOWN_200;
                        hunt_time = 30;
                        break;
                    }
                    car->siren = true;
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    S_vector no_pos(0.0f, 0.0f, 0.0f);
                    act_mission->GetGame()->GetSledovacka()->AddCarHunt(car, suspect, hunt_flags, hunt_time, no_pos,
                        AIManager.police.speed_factor);
                    C_actor::DelFrameForPossibleColl(car->frame);
                    substate = 0;
                }
            } else {
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    if (member->type == ACTOR_ENTITY) {
                        if (member->ai_substate == 8)
                            goto done;
                        if (member->car && member->car->type == ACTOR_CAR) {
                            if (member->car->speed < 0.5f)
                                member->Event(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
                        } else if (member->ai_substate == 4) {
                            if (car->speed < 0.5f)
                                EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
                        }
                    }
                }
            }
            break;
        }
        case 0:
            switch (act_mission->GetGame()->GetSledovacka()->ActionStatus(car)) {
            case C_sledovacka::STATUS_DONE:
                if (car->speed < 0.5f) {
                    C_actor::AddFrameForPossibleColl(car->frame, 10.0f);
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->siren = false;
                    EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
                    substate = 1;
                    car->must_steal = true;
                }
                break;
            case C_sledovacka::STATUS_FAILED:
                C_sledovacka::EnableChangeTables(true);
                act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                car->siren = false;
                HosiKoncime(NULL, false);
                return;
            case C_sledovacka::STATUS_DRIVER_DEAD:
            case C_sledovacka::STATUS_NO_ENERGY:
                if (car->speed < 0.5f) {
                    C_actor::AddFrameForPossibleColl(car->frame, 10.0f);
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->siren = false;
                    EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
                    substate = 1;
                    act_mission->GetGame()->GetShvestky()->SerSeMuDoCesty(human);
                    car->must_steal = true;
                }
                break;
            }
            break;
        }
    done:
        if (unknown_38 < act_mission->GetGame()->GetGameTime()) {
            for (uint i = 0; i < members.size(); i++)
                ((C_entity *)members[i])->logs.GetLog(suspect);
        }
        break;
    case 1:
    case 3:
    case 5:
        if (unknown_38 < act_mission->GetGame()->GetGameTime()) {
            for (uint i = 0; i < members.size(); i++)
                ((C_entity *)members[i])->logs.GetLog(suspect);
        }
        break;
    }
}

// FUNCTION: GAME 0x53b240
uint ai_police_action::KolikatejSemSefe(C_actor *actor)
{
    uint i;
    for (i = 0; i < members.size(); i++) {
        if (members[i] == actor)
            return i;
    }
    return 666;
}

// "Gentlemen, I'm waiting for you in the loo, let's synchronize our watches" (PS2 name): the action's last_seen and
// seen_time, kept while an officer sees or hears the human; the
// states 0, 2 and 4 and 1, 3 and 5 differ in the job each officer is doing (state 6 does nothing)
// FUNCTION: GAME 0x53b270
void ai_police_action::PanoveCekamVasNaWCSesynchronizujemSiCas(uint time)
{
    int i, j;
    uint game_time = act_mission->GetGame()->game_time;
    switch (state) {
    case 0:
    case 2:
    case 4:
        if (substate == 0) {
            bool b = false;
            if (suspect->type == ACTOR_PLAYER || suspect->type == ACTOR_ENTITY) {
                C_car *human_car = suspect->car;
                if (!human_car && on_foot)
                    b = true;
                if (human_car == suspect_car)
                    b = true;
            }
            uint r = act_mission->GetGame()->GetSledovacka()->DevaaateeeZasNeznaCas(car);
            if (b && !r) {
                last_seen = act_mission->GetGame()->game_time;
                seen_time += time;
            }
        } else {
            for (i = 0; i < members.size(); i++) {
                C_entity *e = (C_entity *)members[i];
                bool b = false;
                if (suspect->type == ACTOR_PLAYER || suspect->type == ACTOR_ENTITY) {
                    C_car *human_car = suspect->car;
                    if (!human_car && on_foot)
                        b = true;
                    if (human_car == suspect_car)
                        b = true;
                }
                if (b) {
                    if (e->sensors.isVisible(suspect)) {
                        last_seen = act_mission->GetGame()->game_time;
                        seen_time += time;
                        continue;
                    }
                    if (e->sensors.isHearable(suspect, 0, true)) {
                        last_seen = act_mission->GetGame()->game_time;
                        seen_time += time;
                        continue;
                    }
                }
                ai_action *job = e->action_manager.GetBaseJob();
                if (b && job) {
                    if (job->type == AIACTION_FIRE) {
                        ai_policeaction_params *p = (ai_policeaction_params *)job->params;
                        switch (p->state) {
                        case POLICEACTION_STATE_GOTO_LAST:
                        case POLICEACTION_STATE_HEARD:
                        case POLICEACTION_STATE_TURN:
                        case POLICEACTION_STATE_LOOK:
                        case POLICEACTION_STATE_WAIT:
                        case POLICEACTION_STATE_SEARCH:
                            break;
                        default:
                            if (p->path && game_time - job->unknown_10 > 400)
                                last_seen = act_mission->GetGame()->game_time;
                        }
                    }
                    if (job->type == AIACTION_NORMALFIGHT) {
                        ai_normal_fight_params *p = (ai_normal_fight_params *)job->params;
                        switch (p->state) {
                        case 2:
                        case 4:
                        case 5:
                        case 6:
                        case 7:
                        case 8:
                        case NORMALFIGHT_STATE_A:
                            break;
                        default:
                            if (p->path && game_time - job->unknown_10 > 400)
                                last_seen = act_mission->GetGame()->game_time;
                        }
                    }
                }
            }
        }
        break;
    case 1:
    case 3:
    case 5:
        for (i = 0; i < members.size(); i++) {
            C_entity *e = (C_entity *)members[i];
            bool b = false;
            if (suspect->type == ACTOR_PLAYER || suspect->type == ACTOR_ENTITY) {
                C_car *human_car = suspect->car;
                if (!human_car && on_foot)
                    b = true;
                if (human_car == suspect_car)
                    b = true;
            }
            if (b) {
                if (e->sensors.isVisible(suspect)) {
                    last_seen = act_mission->GetGame()->game_time;
                    seen_time += time;
                    continue;
                }
                if (e->sensors.isHearable(suspect, 0, true)) {
                    last_seen = act_mission->GetGame()->game_time;
                    seen_time += time;
                    continue;
                }
            }
            ai_action *job = e->action_manager.GetBaseJob();
            if (b && job) {
                if (job->type == AIACTION_POLICEACTION) {
                    ai_policeaction_params *p = (ai_policeaction_params *)job->params;
                    switch (p->state) {
                    case POLICEACTION_STATE_GOTO_LAST:
                    case POLICEACTION_STATE_HEARD:
                    case POLICEACTION_STATE_TURN:
                    case POLICEACTION_STATE_LOOK:
                    case POLICEACTION_STATE_WAIT:
                    case POLICEACTION_STATE_SEARCH:
                        break;
                    default:
                        if (p->path && game_time - job->unknown_10 > 400)
                            last_seen = act_mission->GetGame()->game_time;
                    }
                }
                if (job->type == AIACTION_NORMALFIGHT) {
                    ai_normal_fight_params *p = (ai_normal_fight_params *)job->params;
                    switch (p->state) {
                    case 2:
                    case 4:
                    case 5:
                    case 6:
                    case 7:
                    case 8:
                    case NORMALFIGHT_STATE_A:
                        break;
                    default:
                        if (p->path && game_time - job->unknown_10 > 400)
                            last_seen = act_mission->GetGame()->game_time;
                    }
                }
            }
        }
        break;
    case 7:
        for (j = 0; j < members.size(); j++) {
            C_entity *e = (C_entity *)members[j];
            bool b = false;
            if (suspect->type == ACTOR_PLAYER || suspect->type == ACTOR_ENTITY) {
                C_car *human_car = suspect->car;
                if (!human_car && on_foot)
                    b = true;
                if (human_car == suspect_car)
                    b = true;
            }
            if (b) {
                if (e->sensors.isVisible(suspect)) {
                    last_seen = act_mission->GetGame()->game_time;
                    seen_time += time;
                    continue;
                }
                if (e->sensors.isHearable(suspect, 0, true)) {
                    last_seen = act_mission->GetGame()->game_time;
                    seen_time += time;
                }
            }
        }
        break;
    }
}

// FUNCTION: GAME 0x53b750
void ai_police_action::TakZnovuDoToho()
{
    uint i;
    bool done = false;
    switch (state) {
    case 0:
    case 2:
    case 4:
        if (substate == 0) {
            for (i = 0; i < members.size(); i++) {
                C_entity *entity = (C_entity *)members[i];
                entity->ai_state_flags &= ~AISTATEF_DISMISSED;
                if (entity->car) {
                    entity->Event(NULL, ENTITY_EVENT_POLICE_STATE_4, NULL);
                } else if (!done && car->speed < 0.5f) {
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->siren = done;
                    EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
                    substate = 1;
                    car->must_steal = true;
                    done = true;
                }
            }
        } else if (car->speed < 0.5f) {
            for (i = 0; i < members.size(); i++) {
                C_entity *entity = (C_entity *)members[i];
                entity->ai_state_flags &= ~AISTATEF_DISMISSED;
                if (entity->car && entity->car->type == ACTOR_CAR)
                    entity->Event(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
                if (entity->ai_substate == 8)
                    entity->Event(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
            }
        }
        break;
    case 1:
    case 3:
    case 5:
        substate = 1;
        for (i = 0; i < members.size(); i++) {
            C_entity *entity = (C_entity *)members[i];
            entity->ai_state_flags &= ~AISTATEF_DISMISSED;
            C_car *entity_car = NULL;
            if (entity->car && entity->car->type == ACTOR_CAR)
                entity_car = entity->car;
            if (entity_car) {
                if (entity_car->speed < 0.5f)
                    entity->Event(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
            } else if (entity->ai_substate == 4)
                entity->Event(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
        }
        break;
    case 7:
        state = substate;
        substate = 1;
        for (i = 0; i < members.size(); i++)
            ((C_entity *)members[i])->ai_state_flags &= ~AISTATEF_DISMISSED;
        EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
        break;
    }
}

// FUNCTION: GAME 0x53b9a0
void ai_police_action::ZbavSeAutaSmrdi(bool b)
{
    car = NULL;
    flags |= 4;
    switch (state) {
    case 0:
        substate = state = 1;
        EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
        break;
    case 2:
        state = 3;
        substate = 1;
        EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
        break;
    case 4:
        state = 5;
        substate = 1;
        EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
        break;
    case 7:
        if (!b)
            EventVsem(NULL, ENTITY_EVENT_POLICE_STATE_5, NULL);
        break;
    }
}

// FUNCTION: GAME 0x53ba50
void ai_police_nastenka::ZacatekSmeny()
{
    actions.clear();
    next_id = 0;
    player_caught_time = 0xfffffff;
    on_duty = 0;
    speed_factor = 1.0f;
    customer = NULL;
    Init();
}

// FUNCTION: GAME 0x53bb50
int ai_police_nastenka::JaChcuCislo()
{
    return next_id++;
}

// The action the actor is an officer of
// FUNCTION: GAME 0x53bb60
ai_police_action *ai_police_nastenka::CoVlastneRobimPlukovniku(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        for (uint j = 0; j < actions[i].members.size(); j++) {
            if (actions[i].members[j] == actor)
                return &actions[i];
        }
    }
    return NULL;
}

// FUNCTION: GAME 0x53bbf0
ai_police_action *ai_police_nastenka::MamCisloDejAkci(uint id)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actions[i].id == id)
            return &actions[i];
    }
    return NULL;
}

// FUNCTION: GAME 0x53bc50
bool ai_police_nastenka::MamProVasAkciHosi(C_actor *actor, uint u, std::vector<C_actor *> &actors, bool b, void *p)
{
    if (actors.empty() || actors[0]->GetType() != ACTOR_ENTITY)
        return false;
    ai_police_action *action = new ai_police_action;
    action->members.clear();
    action->car = NULL;
    action->suspect = (C_human *)actor;
    action->start_time = (uint)act_mission->GetGame()->GetGameTime();
    action->last_seen = action->start_time;
    action->seen_time = 0;
    action->next_call_time = 0;
    action->unusable_time = 0;
    action->flags = 0;
    action->unknown_54 = 0;
    if (b) {
        PanoveVytahneteBlokyAZapisteSiZmrda(actor);
        action->suspect_car = ((C_human *)actor)->GetCar();
        if (action->suspect_car)
            action->on_foot = false;
        else
            action->on_foot = true;
    } else if (PanoveViditeZmrdaNeboSteTupci(actor)) {
        PanoveVytahneteBlokyAZapisteSiZmrda(actor);
        action->suspect_car = ((C_human *)actor)->GetCar();
        if (action->suspect_car)
            action->on_foot = false;
        else
            action->on_foot = true;
    } else {
        action->suspect_car = (C_car *)-1;
        action->on_foot = false;
    }
    action->last_pos = S_vector(0.0f, 0.0f, 0.0f);
    action->last_pos_time = 0;
    action->last_dir = S_vector(1.0f, 0.0f, 0.0f);
    action->unknown_58 = 0;
    action->unknown_38 = rnd(15000) + (uint)act_mission->GetGame()->GetGameTime() + 60000;
    action->id = JaChcuCislo();
    uint i;
    for (i = 0; i < actors.size(); i++)
        action->members.push_back(actors[i]);
    C_human *first = (C_human *)actors[0];
    ai_group *group;
    for (i = 0; i < actions.size(); i++) {
        if (actions[i].suspect == (C_human *)actor) {
            group = AIManager.groups.GetGroup(((C_entity *)actions[i].members[0])->group_id);
            if (group) {
                for (i = 0; i < actors.size(); i++)
                    group->Add((C_entity *)actors[i], 0);
                goto added;
            }
        }
    }
    group = AIManager.groups.GetGroup(AIManager.groups.NewGroup());
    for (i = 0; i < actors.size(); i++)
        group->Add((C_entity *)actors[i], 0);
added:
    switch (u) {
    case 0:
        if (first->GetCar() && first->GetCar()->GetType() == ACTOR_CAR) {
            action->car = first->GetCar();
            action->state = 0;
            for (i = 0; i < action->members.size(); i++)
                if (action->members[i]->type == ACTOR_ENTITY)
                    ((C_entity *)action->members[i])->SpawnPolice((C_human *)actor, 3, 0, 0.0f, action->id);
            action->substate = 0;
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(action->car, actor, SLEDF_UNKNOWN_400, 60,
                S_vector(0.0f, 0.0f, 0.0f), AIManager.police.speed_factor);
            action->car->siren = true;
        } else {
            action->car = NULL;
            action->state = 1;
            for (i = 0; i < action->members.size(); i++)
                if (action->members[i]->type == ACTOR_ENTITY)
                    ((C_entity *)action->members[i])->SpawnPolice((C_human *)actor, 2, 0, 0.0f, action->id);
            action->substate = 1;
        }
        actions.push_back(*action);
        delete action;
        return true;
    case 2:
        if (first->GetCar() && first->GetCar()->GetType() == ACTOR_CAR) {
            action->car = first->GetCar();
            action->state = 2;
            for (i = 0; i < action->members.size(); i++)
                if (action->members[i]->type == ACTOR_ENTITY)
                    ((C_entity *)action->members[i])->SpawnPolice((C_human *)actor, 6, 0, 0.0f, action->id);
            action->substate = 0;
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(action->car, actor, SLEDF_UNKNOWN_800, 15,
                S_vector(0.0f, 0.0f, 0.0f), AIManager.police.speed_factor);
            action->car->siren = true;
        } else {
            action->car = NULL;
            action->state = 3;
            for (i = 0; i < action->members.size(); i++)
                if (action->members[i]->type == ACTOR_ENTITY)
                    ((C_entity *)action->members[i])->SpawnPolice((C_human *)actor, 7, 1, 0.0f, action->id);
            action->substate = 1;
        }
        actions.push_back(*action);
        delete action;
        return true;
    case 4:
        if (first->GetCar() && first->GetCar()->GetType() == ACTOR_CAR) {
            action->car = first->GetCar();
            action->state = 4;
            for (i = 0; i < action->members.size(); i++)
                if (action->members[i]->type == ACTOR_ENTITY)
                    ((C_entity *)action->members[i])->SpawnPolice((C_human *)actor, 6, 0, 0.0f, action->id);
            action->substate = 0;
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(action->car, actor, SLEDF_UNKNOWN_200, 30,
                S_vector(0.0f, 0.0f, 0.0f), AIManager.police.speed_factor);
            action->car->siren = true;
        } else {
            action->car = NULL;
            action->state = 5;
            for (i = 0; i < action->members.size(); i++)
                if (action->members[i]->type == ACTOR_ENTITY)
                    ((C_entity *)action->members[i])->SpawnPolice((C_human *)actor, 7, 0, 0.0f, action->id);
            action->substate = 1;
        }
        actions.push_back(*action);
        delete action;
        return true;
    case 6: {
        float factor = *(float *)p;
        if (first->GetCar()) {
            action->members.clear();
            delete action;
            return false;
        }
        if (actor->GetType() != ACTOR_PLAYER && actor->GetType() != ACTOR_ENTITY) {
            action->members.clear();
            delete action;
            return false;
        }
        for (i = 0; i < action->members.size(); i++)
            if (action->members[i]->type == ACTOR_ENTITY)
                ((C_entity *)action->members[i])->SpawnPolice((C_human *)actor, 1, 0, factor, action->id);
        action->state = 6;
        actions.push_back(*action);
        delete action;
        return true;
    }
    default:
        action->members.clear();
        delete action;
        return false;
    }
}

// FUNCTION: GAME 0x53c550
void ai_police_nastenka::AkceDokoncenaPlukovniku(ai_police_action *action)
{
    for (int i = actions.size() - 1; i >= 0; i--) {
        if (&actions[i] == action) {
            if (actions[i].suspect)
                act_mission->GetGame()->GetShvestky()->ZalozSpisATahniDoRiti_Haleluja(actions[i].suspect,
                    actions[i].suspect_car, actions[i].on_foot);
            actions.erase(&actions[i]);
            return;
        }
    }
}

// FUNCTION: GAME 0x53c6f0
void ai_police_nastenka::ZinvalidujAktora(C_actor *actor)
{
    if (actor == customer)
        customer = NULL;
    for (int i = actions.size() - 1; i >= 0; i--) {
        if (actor == actions[i].suspect) {
            actions[i].HosiKoncime(NULL, false);
        } else if (actor == actions[i].car) {
            actions[i].car = NULL;
            switch (actions[i].state) {
            case 0:
                actions[i].state = 1;
                actions[i].substate = 1;
                break;
            case 2:
                actions[i].state = 3;
                actions[i].substate = 1;
                break;
            case 4:
                actions[i].state = 5;
                actions[i].substate = 1;
                break;
            case 7:
                actions[i].HosiKoncime(NULL, false);
                return;
            }
        } else {
            for (int j = actions[i].members.size() - 1; j >= 0; j--) {
                if (actor == actions[i].members[j]) {
                    actions[i].members.erase(&actions[i].members[j]);
                    if (actions[i].members.size())
                        return;
                    AIManager.police.AkceDokoncenaPlukovniku(&actions[i]);
                    return;
                }
            }
        }
    }
}

// From the last action, then the time counted down to 0 (PS2's the same)
// FUNCTION: GAME 0x53c890
void ai_police_nastenka::Tick(uint time)
{
    for (int i = actions.size() - 1; i >= 0; i--)
        actions[i].Tick(time);
    if (player_caught_time > time)
        player_caught_time -= time;
    else
        player_caught_time = 0;
}

// FUNCTION: GAME 0x53c900
bool ai_police_nastenka::PlukovnikuMasVChladkuPlajeraFrafera()
{
    return player_caught_time <= 0 ? true : false;
}

// FUNCTION: GAME 0x53c910
void ai_police_nastenka::PlukovnikuRadsiHoSejmemNebudemSeSrat(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect && actions[i].state != 6) {
            actions[i].EventVsem(NULL, ENTITY_EVENT_POLICE_KILL, NULL);
            if (actions[i].car)
                actions[i].state = 0;
            else
                actions[i].state = 1;
            if (!actions[i].substate) {
                C_sledovacka::EnableChangeTables(false);
                act_mission->GetGame()->GetSledovacka()->RemoveCar(actions[i].car);
                S_vector pos(0.0f, 0.0f, 0.0f);
                act_mission->GetGame()->GetSledovacka()->AddCarHunt(actions[i].car, actions[i].suspect,
                    SLEDF_UNKNOWN_400, 60, pos, AIManager.police.speed_factor);
            }
        }
    }
    act_mission->GetGame()->GetShvestky()->DamMuPokuritJesteVice((C_human *)actor, true);
}

// FUNCTION: GAME 0x53ca30
void ai_police_nastenka::PlukovnikuRadsiHoZatknemNebudemSeSrat(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect && actions[i].state != 0 && actions[i].state != 1 &&
            actions[i].state != 6) {
            actions[i].EventVsem(NULL, ENTITY_EVENT_POLICE_ARREST, NULL);
            if (actions[i].car)
                actions[i].state = 4;
            else
                actions[i].state = 5;
            if (!actions[i].substate) {
                C_sledovacka::EnableChangeTables(false);
                act_mission->GetGame()->GetSledovacka()->RemoveCar(actions[i].car);
                S_vector pos(0.0f, 0.0f, 0.0f);
                act_mission->GetGame()->GetSledovacka()->AddCarHunt(actions[i].car, actions[i].suspect,
                    SLEDF_UNKNOWN_200, 30, pos, AIManager.police.speed_factor);
            }
        }
    }
    act_mission->GetGame()->GetShvestky()->DamMuPokuritJesteVice((C_human *)actor, false);
}

// FUNCTION: GAME 0x53cb70
void ai_police_nastenka::MamHoZmrdaUzHoNechte(C_actor *a, C_actor *b)
{
    for (int i = actions.size() - 1; i >= 0; i--) {
        if (actions[i].suspect == a)
            actions[i].HosiKoncime(b, true);
    }
}

// The most the colonel's time may be once the officers have the player (the name is a guess)
#define POLICE_PLAYER_CAUGHT_TIME 12000

// FUNCTION: GAME 0x53cbe0
void ai_police_nastenka::PlukovnikuMamZmrdaPlayera()
{
    if (player_caught_time > POLICE_PLAYER_CAUGHT_TIME)
        player_caught_time = POLICE_PLAYER_CAUGHT_TIME;
}

// "Gentlemen, a change: arrest the bastard" (PS2's the same shape): every action after him that is under way tells
// its officers to arrest him (ENTITY_EVENT_POLICE_ARREST) and goes to the state 4 with a car, 5 without
// FUNCTION: GAME 0x53cbf0
void ai_police_nastenka::PanoveZmenaZatkneteHoZmrda(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect && actions[i].state != 0 && actions[i].state != 1) {
            actions[i].EventVsem(NULL, ENTITY_EVENT_POLICE_ARREST, NULL);
            if (actions[i].car)
                actions[i].state = 4;
            else
                actions[i].state = 5;
            actions[i].last_seen = act_mission->game->GetGameTime();
            actions[i].seen_time = 0;
        }
    }
}

// "Gentlemen, a change: kill the bastard": the actions after him tell their officers to shoot him
// (ENTITY_EVENT_POLICE_KILL) and go to the state 0 with a car, 1 without
// FUNCTION: GAME 0x53cc90
void ai_police_nastenka::PanoveZmenaZabijteHoZmrda(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect && actions[i].state != 6) {
            actions[i].EventVsem(NULL, ENTITY_EVENT_POLICE_KILL, NULL);
            if (actions[i].car)
                actions[i].state = 0;
            else
                actions[i].state = 1;
            actions[i].last_seen = act_mission->game->GetGameTime();
            actions[i].seen_time = 0;
        }
    }
}

// FUNCTION: GAME 0x53cd20
void ai_police_nastenka::PanoveKokotPremistujePrdel(C_actor *actor, C_actor *car, bool b)
{
    uint i;
    for (i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect) {
            if (b)
                goto write;
            for (uint j = 0; j < actions[i].members.size(); j++) {
                C_entity *entity = (C_entity *)actions[i].members[j];
                if (entity->type == ACTOR_ENTITY) {
                    ai_character_log *log = entity->logs.GetLog(actor);
                    bool seen = false;
                    bool close = false;
                    if (log) {
                        if (log->seen_time + 2000 > act_mission->game->GetGameTime())
                            seen = true;
                        S_vector pos, dir;
                        pos = entity->frame->GetWorldPos();
                        dir = actor->frame->GetWorldPos() - pos;
                        if (!gifCollision.TestLineHStatic(pos, dir, NULL, NULL, 0)) {
                            if (dir.x * dir.x + dir.y * dir.y + dir.z * dir.z < 100.0f)
                                close = true;
                        }
                        if (seen || close) {
                            if (car == actions[i].suspect_car)
                                goto write;
                            if (!((C_human *)actor)->car && actions[i].on_foot)
                                goto write;
                        }
                    }
                }
            }
        }
    }
    for (i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect) {
            actions[i].last_pos_time = 0;
            switch (actions[i].state) {
            case 0:
            case 2:
            case 4:
                if (actions[i].substate == 0) {
                    actions[i].last_pos = actor->frame->GetWorldPos();
                    actions[i].last_dir = actor->frame->GetWorldDir();
                    actions[i].last_pos_time = act_mission->game->GetGameTime();
                    break;
                }
            default:
                for (uint j = 0; j < actions[i].members.size(); j++) {
                    C_entity *entity = (C_entity *)actions[i].members[j];
                    if (entity->type == ACTOR_ENTITY) {
                        S_vector pos, dir;
                        uint time;
                        if (entity->sensors.Sniff(actions[i].suspect, &pos, &dir, &time, NULL) &&
                            time > actions[i].last_pos_time) {
                            actions[i].last_pos = pos;
                            actions[i].last_dir = dir;
                            actions[i].last_pos_time = time;
                        }
                    }
                }
            }
        }
    }
    return;
write:
    for (i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect) {
            actions[i].suspect_car = ((C_human *)actor)->car;
            actions[i].on_foot = true;
        }
    }
}

// FUNCTION: GAME 0x53d220
bool ai_police_nastenka::PanoveViditeZmrdaNeboSteTupci(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect) {
            C_car *car = ((C_human *)actor)->car;
            if (car == actions[i].suspect_car)
                return true;
            if (!car && actions[i].on_foot)
                return true;
        }
    }
    return false;
}

// FUNCTION: GAME 0x53d290
void ai_police_nastenka::PanoveVytahneteBlokyAZapisteSiZmrda(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actions[i].suspect == actor) {
            actions[i].suspect_car = ((C_human *)actor)->car;
            if (!((C_human *)actor)->car)
                actions[i].on_foot = true;
        }
    }
}

// FUNCTION: GAME 0x53d300
bool ai_police_nastenka::PanoveMateOciNaZmrdoviNeboCumitePoBabach(C_actor *actor)
{
    uint now = act_mission->game->GetGameTime();
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect) {
            for (uint j = 0; j < actions[i].members.size(); j++) {
                C_entity *entity = (C_entity *)actions[i].members[j];
                ai_character_log *log = entity->logs.GetLog(actor);
                if (log && now - log->seen_time < 2000)
                    return true;
            }
        }
    }
    return false;
}

// FUNCTION: GAME 0x53d3d0
bool ai_police_nastenka::PanoveJdeteNekdoPoZmrdovi(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect)
            return true;
    }
    return false;
}

// FUNCTION: GAME 0x53d420
void ai_police_nastenka::PanoveJaUzHoVarovalZmetka(C_actor *a, C_actor *b)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (a == actions[i].suspect)
            actions[i].EventVsem(b, ENTITY_EVENT_POLICE_PATROL, a);
    }
}

// FUNCTION: GAME 0x53d480
bool ai_police_nastenka::PanoveHrajeteSiNaPoldy()
{
    return on_duty;
}

// FUNCTION: GAME 0x53d490
void ai_police_nastenka::MakamSefe(bool on)
{
    on_duty = on;
}

// FUNCTION: GAME 0x53d4a0
bool ai_police_nastenka::SemTrefenaLocklaKurva(C_actor *actor)
{
    if (actor->type == ACTOR_ENTITY || actor->type == ACTOR_PLAYER)
    {
        for (uint i = 0; i < actions.size(); i++)
        {
            if (actions[i].suspect == actor)
                return true;
            for (uint j = 0; j < actions[i].members.size(); j++)
            {
                if (actions[i].members[j] == actor)
                    return true;
            }
        }
    }
    return false;
}

// FUNCTION: GAME 0x53d530
void ai_police_nastenka::VseckyUbozakyStopni(C_actor *a, C_actor *b)
{
    std::vector<C_actor *> &all = act_mission->actors;
    for (uint i = 0; i < all.size(); i++)
    {
        C_entity *entity = (C_entity *)all[i];
        if (entity->type == ACTOR_ENTITY && entity != a && entity != b && entity->unknown_f4c != 2)
            entity->ai_state += ENTITY_STATE_10000;
    }
    std::vector<C_actor *> &active = act_mission->game->active_actors;
    for (uint j = 0; j < active.size(); j++)
    {
        C_entity *entity = (C_entity *)active[j];
        if (entity != a && entity != b && entity->type == ACTOR_ENTITY && entity->unknown_f4c != 2)
            entity->ai_state += ENTITY_STATE_10000;
    }
    act_mission->game->SetTrafficVisible(false);
    C_railway::salina_v_kine = true;
    if (customer)
        customer->ai_state += ENTITY_STATE_10000;
}

// FUNCTION: GAME 0x53d610
void ai_police_nastenka::VseckyUbozakyRozejdi(C_actor *a, C_actor *b)
{
    std::vector<C_actor *> &all = act_mission->actors;
    for (uint i = 0; i < all.size(); i++)
    {
        C_entity *entity = (C_entity *)all[i];
        if (entity->type == ACTOR_ENTITY && entity != a && entity != b)
            entity->ai_state -= ENTITY_STATE_10000;
    }
    std::vector<C_actor *> &active = act_mission->game->active_actors;
    for (uint j = 0; j < active.size(); j++)
    {
        C_entity *entity = (C_entity *)active[j];
        if (entity->type == ACTOR_ENTITY && entity->unknown_f4c != 2)
            entity->ai_state -= ENTITY_STATE_10000;
    }
    act_mission->game->SetTrafficVisible(true);
    C_railway::salina_v_kine = false;
    if (customer)
        customer->ai_state -= ENTITY_STATE_10000;
}

// FUNCTION: GAME 0x53d6e0
bool ai_police_nastenka::HosiPrkynkujete(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++)
    {
        if (actor == actions[i].suspect && (actions[i].flags & 1))
            return true;
    }
    return false;
}

// FUNCTION: GAME 0x53d740
void ai_police_nastenka::TuMasZakaznika(C_entity *entity)
{
    customer = entity;
}

// FUNCTION: GAME 0x53d750
void ai_police_nastenka::KonecSmeny()
{
    for (int i = actions.size() - 1; i >= 0; i--)
        AkceDokoncenaPlukovniku(&actions[i]);
    Clear();
}

// FUNCTION: GAME 0x53d7b0
void ai_police_nastenka::ZastavMotorizovaneJednotky()
{
    for (int i = actions.size() - 1; i >= 0; i--)
    {
        if (actions[i].car)
        {
            for (int j = actions[i].members.size() - 1; j >= 0; j--)
            {
                if (((C_human *)actions[i].members[j])->car == actions[i].car)
                    actions[i].members[j]->SetActState(ACTSTATE_NONE);
            }
            act_mission->game->GetSledovacka()->RemoveCar(actions[i].car);
            actions[i].car->frame->SetOn(false);
            actions[i].car->SetDynamicCollsOn(false, actions[i].car->unknown_1fac);
            actions[i].car->Update(1);
            actions[i].car->SetActState(ACTSTATE_NONE);
        }
    }
}

// FUNCTION: GAME 0x53d8b0
void ai_police_nastenka::SrackyPryc()
{
    Clear();
}

// FUNCTION: GAME 0x53d8c0
void ai_animitem_manager::Clear()
{
    for (int i = items.size() - 1; i >= 0; i--) {
        items[i].frame->LinkTo(NULL, 0);
        items[i].frame->SetOn(false);
        items[i].frame->Release();
        items[i].frame = NULL;
        items.erase(&items[i]);
    }
    items.clear();
}

// FUNCTION: GAME 0x53d9c0
void ai_animitem_manager::Init()
{
    items.clear();
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x005965b0
// $E61

// SYNTHETIC: GAME 0x53e480
// $E61

// SYNTHETIC: GAME 0x00505400
// $E60

// SYNTHETIC: GAME 0x005d8970
// $E60

// SYNTHETIC: GAME 0x005dd7f0
// $E60

// SYNTHETIC: GAME 0x53e4a0
// $E60
