// The police (PS2 jp_ai_prislusnici.cpp, "prislusnici" the police officers; the PC's file is most likely the one at
// 0x538c80-0x53e4ac, docs/game-files.md), written whole in PS2's order: the police actions' functions
// (ai_police_action), then the notice board's (ai_police_nastenka) and its frames' (ai_animitem_manager). PS2's
// ProhodteSiHodnosti has no PC function; the vector templates the board's MamProVasAkciHosi reaches come last
// (jp_ai_prislusnici.h). Tick's switch on the state has its cases in the order the original lays them out (0, 2, 4,
// 1, 3, 5, 7), which is the source's under a jump table.
//
// The sums of squares are written out where Square() compiles other code.

#define GAME_S_VECTOR_AI_DISTANCE
#define GAME_S_VECTOR_COLLISION_ZYX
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

// KolikatejSemSefe's place of an actor that is no officer of the action (the name is ours)
#define POLICE_NOT_MEMBER 666

// FUNCTION: GAME 0x538c80
void ai_police_action::HosiKoncime(C_actor *actor, bool except_actor)
{
    uint i;
    if (car) {
        car->SetSiren(false);
        C_actor::DelFrameForPossibleColl(car->GetFrame());
        C_sledovacka::EnableChangeTables(true);
        act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
        substate = state;
        state = POLICEACT_ENDED;
        for (i = 0; i < members.size(); i++) {
            C_entity *entity = (C_entity *)members[i];
            if (!except_actor || actor != entity)
                entity->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
        }
        act_mission->GetGame()->GetShvestky()->ZalozSpisATahniDoRiti_Haleluja(suspect, suspect_car, on_foot);
    } else {
        for (i = 0; i < members.size(); i++) {
            C_entity *entity = (C_entity *)members[i];
            if (!except_actor || actor != entity)
                entity->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
        }
        members.clear();
        AIManager.GetPolice().AkceDokoncenaPlukovniku(this);
    }
}

// FUNCTION: GAME 0x538da0
void ai_police_action::EventVsem(C_actor *actor, uint event, void *data)
{
    for (uint i = 0; i < members.size(); i++) {
        C_entity *entity = (C_entity *)members[i];
        if (entity != actor)
            entity->Event(actor, event, data);
    }
}

// FUNCTION: GAME 0x538df0
void ai_police_action::Tick(uint time)
{
    // The distance checks reuse the same three vectors across the police states.
    S_vector human_pos;
    S_vector rider_pos;
    S_vector officer_pos;
    C_human *human = suspect;
    int vole;
    int i;
    uint phone;
    C_entity *caller;
    uint elapsed;
    // At 0x538f83 the PC sets the word at esp+20 to owner_in. A car state replaces
    // it with a pursuit flag. Other states leave that word alone (0x5392e5, 0x5393af).
    uint hunt_flags;
#if !defined(_MSC_VER) || _MSC_VER != 1200
    hunt_flags = 0;
#endif
    uint hunt_time;
    uint game_time = act_mission->GetGame()->GetGameTime();
    if (!human->GetAlive()) {
        HosiKoncime(NULL, false);
        return;
    }
    if (flags & POLICEACT_F_RESTART) {
        flags &= ~POLICEACT_F_RESTART;
        TakZnovuDoToho();
    }
    if (game_time > seat_reset_time) {
        flags = (flags & ~(POLICEACT_F_ODD_SEAT_DOWN | POLICEACT_F_EVEN_SEAT_UP)) | POLICEACT_F_CHECK_ODD_SEAT | POLICEACT_F_CHECK_EVEN_SEAT;
        seat_reset_time = game_time + 3000;
    }
    flags &= ~POLICEACT_F_KICKING;
    for (i = members.size() - 1; i >= 0; i--) {
        C_entity *member = (C_entity *)members[i];
        if (member->GetActionManager().hasAction(AIACTION_KICKDRIVER, NULL, false))
            flags |= POLICEACT_F_KICKING;
        if (!member->GetAlive()) {
            members.erase(&members[i]);
            if (member->GetKiller() == suspect && !member->GetCar())
                AIManager.GetPolice().PlukovnikuRadsiHoSejmemNebudemSeSrat(suspect);
            if (members.empty()) {
                if (car) {
                    C_actor::DelFrameForPossibleColl(car->GetFrame());
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->SetSiren(false);
                }
                AIManager.GetPolice().AkceDokoncenaPlukovniku(this);
                return;
            }
        }
    }
    if (car) {
        int outside = members.size();
        int owner_in = 0;
        volatile int member_walks = 0;  // Written at 0x538ffd, never read.
        for (i = members.size() - 1; i >= 0; i--) {
            C_entity *member = (C_entity *)members[i];
            if (member->GetAiSubstate() == ENTITY_SUB_POLICE_RIDE && member->GetCar() == car) {
                outside--;
                if (member == car->GetOwner(0))
                    owner_in = 1;
            }
            if (member->GetAiSubstate() == ENTITY_SUB_POLICE_IDLE) {
                outside--;
                if (member == car->GetOwner(0))
                    owner_in = 1;
                if (!member->GetCar())
                    member_walks = 1;
            }
        }
#if !defined(_MSC_VER) || _MSC_VER != 1200
        hunt_flags = owner_in;
#endif
        if (outside == 0 && owner_in) {
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
            C_actor::DelFrameForPossibleColl(car->GetFrame());
            if (C_traffic_car::NoTakMiTedaDajTuPleckuJaJuOdvezu(car))
                return;
            if (car->GetSpeed() < 1.0f) {
                car->SetPoliceCar(false);
                ZbavSeAutaSmrdi(outside);
            }
            return;
        }
        if (car->IsCarUsable(CARUSABLE_WHEELS))
            unusable_time = 0;
        else
            unusable_time += time;
        if (!car->IsCarUsable(CARUSABLE_ORDER))
            unusable_time = 20000;
        if (unusable_time > 10000) {
            act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
            car->SetSiren(false);
            if (car->GetSpeed() < 0.5f)
                EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
            bool empty_car = true;
            for (i = members.size() - 1; i >= 0; i--) {
                if (((C_entity *)members[i])->GetCar() == car)
                    empty_car = false;
            }
            if (empty_car) {
                car = NULL;
                switch (state) {
                case POLICEACT_KILL_CAR:
                    state = POLICEACT_KILL_FOOT;
                    substate = POLICEACT_SUB_FOOT;
                    break;
                case POLICEACT_FINE_CAR:
                    state = POLICEACT_FINE_FOOT;
                    substate = POLICEACT_SUB_FOOT;
                    break;
                case POLICEACT_ARREST_CAR:
                    state = POLICEACT_ARREST_FOOT;
                    substate = POLICEACT_SUB_FOOT;
                    break;
                case POLICEACT_ENDED:
                    HosiKoncime(NULL, false);
                    return;
                }
            }
        }
    }
    if (car && state != POLICEACT_ENDED) {
        S_vector zero_pos;
        vole = act_mission->GetGame()->GetSledovacka()->GetVoleMode(car);
        if (suspect_car != human->GetCar()) {
            if (substate == POLICEACT_SUB_CAR) {
                if (last_pos_time > 0) {
                    switch (vole) {
                    case 1:
                    case 3:
                        C_sledovacka::EnableChangeTables(false);
                        act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                        act_mission->GetGame()->GetSledovacka()->AddCarHunt(car, NULL, 0, 0, last_pos,
                            AIManager.GetPolice().speed_factor);
                        break;
                    }
                } else {
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->SetSiren(false);
                    HosiKoncime(NULL, false);
                    return;
                }
            }
        } else if (vole != 0) {
            if (vole > 1 && vole <= 4) {
                hunt_time = 15;
                switch (state) {
                case POLICEACT_KILL_CAR:
                    hunt_flags = SLEDF_BOKOVKA;
                    hunt_time = 60;
                    break;
                case POLICEACT_FINE_CAR:
                    hunt_flags = SLEDF_ZPET_NI_KROK;
                    hunt_time = 15;
                    break;
                case POLICEACT_ARREST_CAR:
                    hunt_flags = SLEDF_ROBERTEK;
                    hunt_time = 30;
                    break;
                }
                car->SetSiren(true);
                C_sledovacka::EnableChangeTables(true);
                act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                S_vector no_pos(0.0f, 0.0f, 0.0f);
                act_mission->GetGame()->GetSledovacka()->AddCarHunt(car, suspect, hunt_flags, hunt_time, no_pos,
                    AIManager.GetPolice().speed_factor);
            }
        } else if (substate != POLICEACT_SUB_FOOT) {
            int j = 0;
            while (j < members.size() && ((C_entity *)members[j])->GetCar() == car)
                j++;
            hunt_time = 15;
            switch (state) {
            case POLICEACT_KILL_CAR:
                hunt_flags = SLEDF_BOKOVKA;
                hunt_time = 40;
                break;
            case POLICEACT_FINE_CAR:
                hunt_flags = SLEDF_ZPET_NI_KROK;
                hunt_time = 15;
                break;
            case POLICEACT_ARREST_CAR:
                hunt_flags = SLEDF_ROBERTEK;
                hunt_time = 23;
                break;
            }
            car->SetSiren(true);
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
            zero_pos.x = 0.0f;
            zero_pos.y = 0.0f;
            zero_pos.z = 0.0f;
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(car, suspect, hunt_flags, hunt_time, zero_pos,
                AIManager.GetPolice().speed_factor);
            C_actor::DelFrameForPossibleColl(car->GetFrame());
        }
    }
    PanoveCekamVasNaWCSesynchronizujemSiCas(time);
    // After synchronizing, the first district queries for either foot pursuit use
    // the current suspect (0x5393fe). The later car pursuit still uses human.
    bool must_enter = true;
    if (suspect->GetCar() == suspect_car)
        must_enter = false;
    if (!suspect->GetCar() && on_foot)
        must_enter = false;
    switch (state) {
    case POLICEACT_KILL_CAR:
        // The action still has its car: it ends if the car is too far from the human (by seen_time and last_seen, in
        // ms); with the car given up the officers are told to leave it (NOCAR) when they are far, and the human is
        // reported while they are near
        if (substate == POLICEACT_SUB_CAR) {
            if (seen_time > 40000) {
                if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect))
                    act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
            }
            if (game_time - last_seen > 30000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                officer_pos = car->GetFrame()->GetWorldPos();
                S_vector d = officer_pos - human_pos;
                float dist2 = d.x * d.x + d.y * d.y + d.z * d.z;
                if (dist2 > 150.0f * 150.0f) {
                    HosiKoncime(NULL, false);
                    return;
                }
                if (dist2 > 20.0f * 20.0f || must_enter) {
                    if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect))
                        act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
                    HosiKoncime(NULL, false);
                    return;
                }
            }
        } else {
            elapsed = game_time - last_seen;
            if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect) && elapsed > 10000 &&
                next_call_time < game_time) {
                next_call_time = game_time + 3000;
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (i = 0; i < members.size(); i++) {
                    caller = (C_entity *)members[i];
                    if (caller->GetAiSubstate() == ENTITY_SUB_POLICE_ACTION) {
                        officer_pos = caller->GetFrame()->GetWorldPos();
                        S_vector d = officer_pos - human_pos;
                        float dist2 = d.x * d.x + d.y * d.y + d.z * d.z;
                        if (dist2 > 20.0f * 20.0f || must_enter) {
                            std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
                            for (phone = 0; phone < phones.size(); phone++) {
                                S_vector delta;
                                if (phones[phone].frame)
                                    delta = phones[phone].frame->GetWorldPos() - officer_pos;
                                else
                                    delta = phones[phone].cache_model->pos - officer_pos;
                                if (delta.Magnitude2ZYX() < 40.0f * 40.0f) {
                                    next_call_time += 10000;
                                    caller->Event(NULL, ENTITY_EVENT_POLICE_CALL, &phone);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if (elapsed > 40000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *officer = (C_entity *)members[i];
                    officer_pos = officer->GetFrame()->GetWorldPos();
                    float dist2 = (officer_pos - human_pos).Magnitude2();
                    if (dist2 > 20.0f * 20.0f || must_enter)
                        officer->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
            if (elapsed > 5000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *officer = (C_entity *)members[i];
                    officer_pos = officer->GetFrame()->GetWorldPos();
                    float dist2 = (officer_pos - human_pos).Magnitude2();
                    if (dist2 > 200.0f * 200.0f)
                        officer->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
        }
        break;
    case POLICEACT_FINE_CAR:
        // As the kill, but the human in a car that drives fast is reported to the colonel
        // (PlukovnikuRadsiHoZatknemNebudemSeSrat), and the action ends when the car is far
        if (substate == POLICEACT_SUB_CAR) {
            if (seen_time > 15000 && suspect->GetCar()) {
                C_car *human_car = suspect->GetCar();
                switch (human_car->GetType()) {
                case ACTOR_CAR:
                    if (human_car->GetSpeed() > 5.0f)
                        AIManager.police.PlukovnikuRadsiHoZatknemNebudemSeSrat(suspect);
                    break;
                case ACTOR_RAILWAY:
                    if (((C_railway *)human_car)->GetDriveSpeed() > 4.0f)
                        AIManager.police.PlukovnikuRadsiHoZatknemNebudemSeSrat(suspect);
                    break;
                }
            }
            if (game_time - last_seen > 30000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                officer_pos = car->GetFrame()->GetWorldPos();
                float dist2 = (officer_pos - human_pos).Magnitude2();
                if (dist2 > 150.0f * 150.0f) {
                    HosiKoncime(NULL, false);
                    return;
                }
            }
        } else {
            elapsed = game_time - last_seen;
            if (elapsed > 15000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *officer = (C_entity *)members[i];
                    officer_pos = officer->GetFrame()->GetWorldPos();
                    float dist2 = (officer_pos - human_pos).Magnitude2();
                    if (dist2 > 20.0f * 20.0f || must_enter)
                        officer->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
            if (elapsed > 5000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *officer = (C_entity *)members[i];
                    officer_pos = officer->GetFrame()->GetWorldPos();
                    float dist2 = (officer_pos - human_pos).Magnitude2();
                    if (dist2 > 200.0f * 200.0f)
                        officer->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
        }
        break;
    case POLICEACT_ARREST_CAR:
        if (substate == POLICEACT_SUB_CAR) {
            if (seen_time > 40000 &&
                !act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect))
                act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
            if (game_time - last_seen > 30000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                officer_pos = car->GetFrame()->GetWorldPos();
                S_vector d = officer_pos - human_pos;
                float dist = d.y * d.y + d.z * d.z + d.x * d.x;
                if (dist > 150.0f * 150.0f) {
                    HosiKoncime(NULL, false);
                    return;
                }
                if (dist > 20.0f * 20.0f || must_enter) {
                    if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect))
                        act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
                    HosiKoncime(NULL, false);
                    return;
                }
            }
        } else {
            elapsed = game_time - last_seen;
            if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect) &&
                elapsed > 10000 && next_call_time < game_time) {
                next_call_time = game_time + 3000;
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (i = 0; i < members.size(); i++) {
                    caller = (C_entity *)members[i];
                    if (caller->GetAiSubstate() == ENTITY_SUB_POLICE_ACTION) {
                        officer_pos = caller->GetFrame()->GetWorldPos();
                        S_vector d = officer_pos - human_pos;
                        if (d.y * d.y + d.z * d.z + d.x * d.x > 20.0f * 20.0f || must_enter) {
                            std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
                            for (phone = 0; phone < phones.size(); phone++) {
                                S_vector diff;
                            if (phones[phone].frame)
                                diff = phones[phone].frame->GetWorldPos() - officer_pos;
                            else
                                diff = phones[phone].cache_model->pos - officer_pos;
                                // VC6 adds Z and Y before X here (0x539f3f).
                                if (diff.x * diff.x + diff.y * diff.y + diff.z * diff.z < 40.0f * 40.0f) {
                                    next_call_time += 10000;
                                    caller->Event(NULL, ENTITY_EVENT_POLICE_CALL, &phone);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if (elapsed > 5000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    officer_pos = member->GetFrame()->GetWorldPos();
                    S_vector d = officer_pos - human_pos;
                    if (d.y * d.y + d.z * d.z + d.x * d.x > 200.0f * 200.0f)
                        member->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
            if (elapsed > 30000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    officer_pos = member->GetFrame()->GetWorldPos();
                    S_vector d = officer_pos - human_pos;
                    if (d.y * d.y + d.z * d.z + d.x * d.x > 20.0f * 20.0f || must_enter)
                        member->Event(NULL, ENTITY_EVENT_POLICE_NOCAR, NULL);
                }
            }
        }
        break;
    case POLICEACT_KILL_FOOT:
        // After 30 s the district hears of the human, after 40 s the officers more than 20 m from him (or
        // all of them with must_enter) leave, after 5 s those 200 m away, and after 10 s an officer 20 m away calls the
        // police from a telephone within 40 m of him
        {
            if (game_time - start_time > 30000) {
                if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect))
                    act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(suspect);
            }
            elapsed = game_time - last_seen;
            if (elapsed > 40000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    officer_pos = member->GetFrame()->GetWorldPos();
                    S_vector diff = officer_pos - human_pos;
                    if (diff.y * diff.y + diff.z * diff.z + diff.x * diff.x > 20.0f * 20.0f || must_enter)
                        ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
            if (elapsed > 5000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    officer_pos = member->GetFrame()->GetWorldPos();
                    S_vector diff = officer_pos - human_pos;
                    if (diff.y * diff.y + diff.z * diff.z + diff.x * diff.x > 200.0f * 200.0f)
                        ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
            if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect) && elapsed > 10000 &&
                next_call_time < game_time) {
                next_call_time = game_time + 3000;
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (i = 0; i < members.size(); i++) {
                    caller = (C_entity *)members[i];
                    officer_pos = caller->GetFrame()->GetWorldPos();
                    S_vector to_human = officer_pos - human_pos;
                    if (to_human.y * to_human.y + to_human.z * to_human.z + to_human.x * to_human.x > 20.0f * 20.0f) {
                        std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
                        for (phone = 0; phone < phones.size(); phone++) {
                            S_vector diff;
                            if (phones[phone].frame)
                                diff = phones[phone].frame->GetWorldPos() - officer_pos;
                            else
                                diff = phones[phone].cache_model->pos - officer_pos;
                            if (diff.Magnitude2ZYX() < 40.0f * 40.0f) {
                                next_call_time += 10000;
                                caller->Event(NULL, ENTITY_EVENT_POLICE_CALL, &phone);
                                break;
                            }
                        }
                    }
                }
            }
        }
        break;
    case POLICEACT_FINE_FOOT:
        {
            elapsed = game_time - last_seen;
            if (elapsed > 15000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    officer_pos = member->GetFrame()->GetWorldPos();
                    S_vector d;
                    d = officer_pos - human_pos;
                    if (d.y * d.y + d.z * d.z + d.x * d.x > 20.0f * 20.0f || must_enter)
                        member->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
            if (elapsed > 5000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    officer_pos = member->GetFrame()->GetWorldPos();
                    S_vector d = officer_pos - human_pos;
                    if (d.y * d.y + d.z * d.z + d.x * d.x > 200.0f * 200.0f)
                        member->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
        }
        break;
    case POLICEACT_ARREST_FOOT:
        // The same, with the call made only by an officer in ENTITY_SUB_POLICE_ACTION (looking around)
        {
            elapsed = game_time - last_seen;
            if (!act_mission->GetGame()->GetShvestky()->ChceHoOpichatKazdyPoldaNaOkresku(suspect) && elapsed > 10000 &&
                next_call_time < game_time) {
                next_call_time = game_time + 3000;
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (i = 0; i < members.size(); i++) {
                    caller = (C_entity *)members[i];
                    if (caller->GetAiSubstate() == ENTITY_SUB_POLICE_ACTION) {
                        officer_pos = caller->GetFrame()->GetWorldPos();
                        S_vector to_human = officer_pos - human_pos;
                        if (to_human.y * to_human.y + to_human.z * to_human.z + to_human.x * to_human.x > 20.0f * 20.0f) {
                            std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
                            for (phone = 0; phone < phones.size(); phone++) {
                                S_vector diff;
                                if (phones[phone].frame)
                                    diff = phones[phone].frame->GetWorldPos() - officer_pos;
                                else
                                    diff = phones[phone].cache_model->pos - officer_pos;
                                if (diff.Magnitude2ZYX() < 40.0f * 40.0f) {
                                    next_call_time += 10000;
                                    caller->Event(NULL, ENTITY_EVENT_POLICE_CALL, &phone);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if (elapsed > 30000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    officer_pos = member->GetFrame()->GetWorldPos();
                    S_vector diff = officer_pos - human_pos;
                    if (diff.y * diff.y + diff.z * diff.z + diff.x * diff.x > 20.0f * 20.0f || must_enter)
                        ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
            if (elapsed > 5000) {
                human_pos = suspect->GetFrame()->GetWorldPos();
                for (uint i = 0; i < members.size(); i++) {
                    C_actor *member = members[i];
                    officer_pos = member->GetFrame()->GetWorldPos();
                    S_vector diff = officer_pos - human_pos;
                    if (diff.y * diff.y + diff.z * diff.z + diff.x * diff.x > 200.0f * 200.0f)
                        ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
                }
            }
        }
        break;
    case POLICEACT_ENDED:
        {
            S_vector &cam_pos = human_pos;
            cam_pos = act_mission->GetScene()->GetActiveCamera()->GetWorldPos();
            for (uint i = 0; i < members.size(); i++) {
                C_actor *member = members[i];
                S_vector d = member->GetFrame()->GetWorldPos() - cam_pos;
                if (d.y * d.y + d.z * d.z + d.x * d.x > 200.0f * 200.0f)
                    ((C_entity *)member)->Event(NULL, ENTITY_EVENT_POLICE_LEAVE, NULL);
            }
        }
        break;
    }
    switch (state) {
    case POLICEACT_KILL_CAR:
        if (block_way_time < act_mission->GetGame()->GetGameTime())
            act_mission->GetGame()->GetShvestky()->SerSeMuDoCesty(human);
        // fall through
    case POLICEACT_FINE_CAR:
    case POLICEACT_ARREST_CAR:
        switch (substate) {
        case POLICEACT_SUB_FOOT:
        {
            officer_pos = car->GetFrame()->GetWorldPos();
            rider_pos = human->GetFrame()->GetWorldPos();
            S_vector car_d = rider_pos - officer_pos;
            float dist = car_d.Magnitude2();
            float speed;
            if (human->GetCar()) {
                switch (human->GetCar()->GetType()) {
                case ACTOR_CAR:
                    speed = human->GetCar()->speed;
                    break;
                case ACTOR_RAILWAY:
                    speed = ((C_railway *)human->GetCar())->GetDriveSpeed();
                    break;
                default:
                {
                    // The fallback at 0x53ac9d reads the rider's velocity, even with a vehicle.
                    S_vector &velocity = human_pos;
                    human->GetActorSpeed(velocity);
                    speed = velocity.MagnitudeGroupedYZX();
                }
                }
            }
            if ((human->GetCar() && speed > 1.4f) || dist > 80.0f * 80.0f) {
                int outside = 0;
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    if (member->GetType() == ACTOR_ENTITY) {
                        if (member->GetAiSubstate() == ENTITY_SUB_POLICE_RIDE)
                            goto done;
                        if (member->GetCar() != car)
                            outside++;
                        human_pos = member->GetFrame()->GetWorldPos();
                        rider_pos = human->GetFrame()->GetWorldPos();
                        S_vector human_d = rider_pos - human_pos;
                        float human_dist = human_d.Magnitude2();
                        S_vector member_d = officer_pos - human_pos;
                        float car_dist = member_d.Magnitude2();
                        if (human_dist > car_dist || human_dist > 50.0f * 50.0f)
                            member->Event(NULL, ENTITY_EVENT_POLICE_TO_CAR, NULL);
                    }
                }
                if (outside == 0) {
                    hunt_time = 15;
                    switch (state) {
                    case POLICEACT_KILL_CAR:
                        hunt_flags = SLEDF_BOKOVKA;
                        hunt_time = 60;
                        break;
                    case POLICEACT_FINE_CAR:
                        hunt_flags = SLEDF_ZPET_NI_KROK;
                        hunt_time = 15;
                        break;
                    case POLICEACT_ARREST_CAR:
                        hunt_flags = SLEDF_ROBERTEK;
                        hunt_time = 30;
                        break;
                    }
                    car->SetSiren(true);
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    S_vector no_pos(0.0f, 0.0f, 0.0f);
                    act_mission->GetGame()->GetSledovacka()->AddCarHunt(car, suspect, hunt_flags, hunt_time, no_pos,
                        AIManager.GetPolice().speed_factor);
                    C_actor::DelFrameForPossibleColl(car->GetFrame());
                    substate = POLICEACT_SUB_CAR;
                }
            } else {
                for (uint i = 0; i < members.size(); i++) {
                    C_entity *member = (C_entity *)members[i];
                    if (member->GetType() == ACTOR_ENTITY) {
                        if (member->GetAiSubstate() == ENTITY_SUB_POLICE_RIDE)
                            goto done;
                        if (member->GetCar() && member->GetCar()->GetType() == ACTOR_CAR) {
                            if (member->GetCar()->GetSpeed() < 0.5f)
                                member->Event(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
                        } else if (member->GetAiSubstate() == ENTITY_SUB_POLICE_TO_CAR) {
                            if (car->GetSpeed() < 0.5f)
                                EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
                        }
                    }
                }
            }
            break;
        }
        case POLICEACT_SUB_CAR:
            switch (act_mission->GetGame()->GetSledovacka()->ActionStatus(car)) {
            case C_sledovacka::STATUS_DONE:
                if (car->GetSpeed() < 0.5f) {
                    C_actor::AddFrameForPossibleColl(car->GetFrame(), 10.0f);
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->SetSiren(false);
                    EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
                    substate = POLICEACT_SUB_FOOT;
                    car->SetMustSteal(true);
                }
                break;
            case C_sledovacka::STATUS_FAILED:
                C_sledovacka::EnableChangeTables(true);
                act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                car->SetSiren(false);
                HosiKoncime(NULL, false);
                return;
            case C_sledovacka::STATUS_DRIVER_DEAD:
            case C_sledovacka::STATUS_NO_ENERGY:
                if (car->speed < 0.5f) {
                    C_actor::AddFrameForPossibleColl(car->GetFrame(), 10.0f);
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->SetSiren(false);
                    EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
                    substate = POLICEACT_SUB_FOOT;
                    act_mission->GetGame()->GetShvestky()->SerSeMuDoCesty(human);
                    car->must_steal = true;
                }
                break;
            }
            break;
        }
    done:
        if (block_way_time < act_mission->GetGame()->GetGameTime()) {
            for (uint i = 0; i < members.size(); i++) {
                C_entity *const &member = (C_entity *)members[i];
                member->GetLogs()->GetLog(suspect);
            }
        }
        break;
    case POLICEACT_KILL_FOOT:
    case POLICEACT_FINE_FOOT:
    case POLICEACT_ARREST_FOOT:
        if (block_way_time < act_mission->GetGame()->GetGameTime()) {
            for (uint i = 0; i < members.size(); i++) {
                C_entity *const &member = (C_entity *)members[i];
                member->GetLogs()->GetLog(suspect);
            }
        }
        break;
    }
}

// FUNCTION: GAME 0x53b240
uint ai_police_action::KolikatejSemSefe(C_actor *actor)
{
    for (uint i = 0; i < members.size(); i++) {
        if (members[i] == actor)
            return i;
    }
    return POLICE_NOT_MEMBER;
}

// "Gentlemen, I'm waiting for you in the loo, let's synchronize our watches" (PS2 name): the action's last_seen and
// seen_time, kept while an officer sees or hears the human; the states by car and on foot differ in the job each
// officer is doing (the barricade fight does nothing)
// FUNCTION: GAME 0x53b270
void ai_police_action::PanoveCekamVasNaWCSesynchronizujemSiCas(uint time)
{
    int i;
    uint game_time = act_mission->GetGame()->GetGameTime();
    switch (state) {
    case POLICEACT_KILL_CAR:
    case POLICEACT_FINE_CAR:
    case POLICEACT_ARREST_CAR:
        if (substate == POLICEACT_SUB_CAR) {
            bool b = false;
            if (suspect->GetType() == ACTOR_PLAYER || suspect->GetType() == ACTOR_ENTITY) {
                C_car *human_car = suspect->GetCar();
                if (!human_car && on_foot)
                    b = true;
                if (human_car == suspect_car)
                    b = true;
            }
            uint r = act_mission->GetGame()->GetSledovacka()->DevaaateeeZasNeznaCas(car);
            if (b && !r) {
                last_seen = act_mission->GetGame()->GetGameTime();
                seen_time += time;
            }
        } else {
            for (i = 0; i < members.size(); i++) {
                C_entity *e = (C_entity *)members[i];
                bool b = false;
                if (suspect->GetType() == ACTOR_PLAYER || suspect->GetType() == ACTOR_ENTITY) {
                    C_car *human_car = suspect->GetCar();
                    if (!human_car && on_foot)
                        b = true;
                    if (human_car == suspect_car)
                        b = true;
                }
                if (b) {
                    if (e->GetSensors()->isVisible(suspect)) {
                        last_seen = act_mission->GetGame()->GetGameTime();
                        seen_time += time;
                        continue;
                    }
                    if (e->GetSensors()->isHearable(suspect, 0, true)) {
                        last_seen = act_mission->GetGame()->GetGameTime();
                        seen_time += time;
                        continue;
                    }
                }
                ai_action *job = e->GetActionManager().GetBaseJob();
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
                            if (p->path && game_time - job->time > 400)
                                last_seen = act_mission->GetGame()->GetGameTime();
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
                        case NORMALFIGHT_STATE_WATCH:
                            break;
                        default:
                            if (p->path && game_time - job->time > 400)
                                last_seen = act_mission->GetGame()->GetGameTime();
                        }
                    }
                }
            }
        }
        break;
    case POLICEACT_KILL_FOOT:
    case POLICEACT_FINE_FOOT:
    case POLICEACT_ARREST_FOOT:
        for (i = 0; i < members.size(); i++) {
            C_entity *e = (C_entity *)members[i];
            bool b = false;
            if (suspect->GetType() == ACTOR_PLAYER || suspect->GetType() == ACTOR_ENTITY) {
                C_car *human_car = suspect->GetCar();
                if (!human_car && on_foot)
                    b = true;
                if (human_car == suspect_car)
                    b = true;
            }
            if (b) {
                if (e->GetSensors()->isVisible(suspect)) {
                    last_seen = act_mission->GetGame()->GetGameTime();
                    seen_time += time;
                    continue;
                }
                if (e->GetSensors()->isHearable(suspect, 0, true)) {
                    last_seen = act_mission->GetGame()->GetGameTime();
                    seen_time += time;
                    continue;
                }
            }
            ai_action *job = e->GetActionManager().GetBaseJob();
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
                        if (p->path && game_time - job->time > 400)
                            last_seen = act_mission->GetGame()->GetGameTime();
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
                    case NORMALFIGHT_STATE_WATCH:
                        break;
                    default:
                        if (p->path && game_time - job->time > 400)
                            last_seen = act_mission->GetGame()->GetGameTime();
                    }
                }
            }
        }
        break;
    case POLICEACT_ENDED:
        for (int j = 0; j < members.size(); j++) {
            C_entity *e = (C_entity *)members[j];
            bool b = false;
            if (suspect->GetType() == ACTOR_PLAYER || suspect->GetType() == ACTOR_ENTITY) {
                C_car *human_car = suspect->GetCar();
                if (!human_car && on_foot)
                    b = true;
                if (human_car == suspect_car)
                    b = true;
            }
            if (b) {
                if (e->GetSensors()->isVisible(suspect)) {
                    last_seen = act_mission->GetGame()->GetGameTime();
                    seen_time += time;
                    continue;
                }
                if (e->GetSensors()->isHearable(suspect, 0, true)) {
                    last_seen = act_mission->GetGame()->GetGameTime();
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
    case POLICEACT_KILL_CAR:
    case POLICEACT_FINE_CAR:
    case POLICEACT_ARREST_CAR:
        if (substate == POLICEACT_SUB_CAR) {
            for (i = 0; i < members.size(); i++) {
                C_entity *entity = (C_entity *)members[i];
                entity->ai_state_flags &= ~AISTATEF_DISMISSED;
                if (entity->GetCar()) {
                    entity->Event(NULL, ENTITY_EVENT_POLICE_TO_CAR, NULL);
                } else if (!done && car->GetSpeed() < 0.5f) {
                    C_sledovacka::EnableChangeTables(true);
                    act_mission->GetGame()->GetSledovacka()->RemoveCar(car);
                    car->SetSiren(false);
                    EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
                    substate = POLICEACT_SUB_FOOT;
                    car->SetMustSteal(true);
                    done = true;
                }
            }
        } else if (car->GetSpeed() < 0.5f) {
            for (i = 0; i < members.size(); i++) {
                C_entity *entity = (C_entity *)members[i];
                entity->ai_state_flags &= ~AISTATEF_DISMISSED;
                if (entity->GetCar() && entity->GetCar()->GetType() == ACTOR_CAR)
                    entity->Event(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
                if (entity->GetAiSubstate() == ENTITY_SUB_POLICE_RIDE)
                    entity->Event(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
            }
        }
        break;
    case POLICEACT_KILL_FOOT:
    case POLICEACT_FINE_FOOT:
    case POLICEACT_ARREST_FOOT:
        substate = POLICEACT_SUB_FOOT;
        for (i = 0; i < members.size(); i++) {
            C_entity *entity = (C_entity *)members[i];
            entity->ai_state_flags &= ~AISTATEF_DISMISSED;
            C_car *entity_car = NULL;
            if (entity->GetCar() && entity->GetCar()->GetType() == ACTOR_CAR)
                entity_car = entity->GetCar();
            if (entity_car) {
                if (entity_car->GetSpeed() < 0.5f)
                    entity->Event(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
            } else if (entity->GetAiSubstate() == ENTITY_SUB_POLICE_TO_CAR)
                entity->Event(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
        }
        break;
    case POLICEACT_ENDED:
        state = substate;
        substate = POLICEACT_SUB_FOOT;
        for (i = 0; i < members.size(); i++)
            ((C_entity *)members[i])->ai_state_flags &= ~AISTATEF_DISMISSED;
        EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
        break;
    }
}

// FUNCTION: GAME 0x53b9a0
void ai_police_action::ZbavSeAutaSmrdi(bool quiet)
{
    car = NULL;
    flags |= POLICEACT_F_NO_CAR;
    switch (state) {
    case POLICEACT_KILL_CAR:
        substate = state = POLICEACT_KILL_FOOT;
        EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
        break;
    case POLICEACT_FINE_CAR:
        state = POLICEACT_FINE_FOOT;
        substate = POLICEACT_SUB_FOOT;
        EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
        break;
    case POLICEACT_ARREST_CAR:
        state = POLICEACT_ARREST_FOOT;
        substate = POLICEACT_SUB_FOOT;
        EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
        break;
    case POLICEACT_ENDED:
        if (!quiet)
            EventVsem(NULL, ENTITY_EVENT_POLICE_GET_OUT, NULL);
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
bool ai_police_nastenka::MamProVasAkciHosi(C_actor *actor, uint mode, std::vector<C_actor *> &actors, bool known,
                                           void *data)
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
    action->seat_reset_time = 0;
    if (known) {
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
    action->block_way_time = rnd(15000) + (uint)act_mission->GetGame()->GetGameTime() + 60000;
    action->id = JaChcuCislo();
    uint i;
    for (i = 0; i < actors.size(); i++)
        action->members.push_back(actors[i]);
    C_human *first = (C_human *)actors[0];
    ai_group *group;
    for (i = 0; i < actions.size(); i++) {
        if (actions[i].suspect == (C_human *)actor) {
            C_entity *leader = (C_entity *)actions[i].members[0];
            group = AIManager.groups.GetGroup(leader->group_id);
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
    switch (mode) {
    case POLICEACT_KILL_CAR:
        if (first->GetCar() && first->GetCar()->GetType() == ACTOR_CAR) {
            action->car = first->GetCar();
            action->state = POLICEACT_KILL_CAR;
            for (i = 0; i < action->members.size(); i++) {
                C_actor *member = action->members[i];
                if (member->GetType() == ACTOR_ENTITY)
                    ((C_entity *)member)->SpawnPolice((C_human *)actor, ENTITY_SUB_POLICE_FIRE, 0, 0.0f, action->id);
            }
            action->substate = POLICEACT_SUB_CAR;
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(action->car, actor, SLEDF_BOKOVKA, 60,
                S_vector(0.0f, 0.0f, 0.0f), AIManager.GetPolice().speed_factor);
            action->car->SetSiren(true);
        } else {
            action->car = NULL;
            action->state = POLICEACT_KILL_FOOT;
            for (i = 0; i < action->members.size(); i++) {
                C_actor *member = action->members[i];
                if (member->GetType() == ACTOR_ENTITY)
                    ((C_entity *)member)->SpawnPolice((C_human *)actor, ENTITY_SUB_POLICE_FIGHT, 0, 0.0f, action->id);
            }
            action->substate = POLICEACT_SUB_FOOT;
        }
        actions.push_back(*action);
        delete action;
        return true;
    case POLICEACT_FINE_CAR:
        if (first->GetCar() && first->GetCar()->GetType() == ACTOR_CAR) {
            action->car = first->GetCar();
            action->state = POLICEACT_FINE_CAR;
            for (i = 0; i < action->members.size(); i++) {
                C_actor *member = action->members[i];
                if (member->GetType() == ACTOR_ENTITY)
                    ((C_entity *)member)->SpawnPolice((C_human *)actor, ENTITY_SUB_POLICE_IN_CAR, 0, 0.0f, action->id);
            }
            action->substate = POLICEACT_SUB_CAR;
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(action->car, actor, SLEDF_ZPET_NI_KROK, 15,
                S_vector(0.0f, 0.0f, 0.0f), AIManager.police.speed_factor);
            action->car->SetSiren(true);
        } else {
            action->car = NULL;
            action->state = POLICEACT_FINE_FOOT;
            for (i = 0; i < action->members.size(); i++) {
                C_actor *member = action->members[i];
                if (member->GetType() == ACTOR_ENTITY)
                    ((C_entity *)member)->SpawnPolice((C_human *)actor, ENTITY_SUB_POLICE_ACTION,
                        POLICEACTION_MODE_FINE, 0.0f, action->id);
            }
            action->substate = POLICEACT_SUB_FOOT;
        }
        actions.push_back(*action);
        delete action;
        return true;
    case POLICEACT_ARREST_CAR:
        if (first->GetCar() && first->GetCar()->GetType() == ACTOR_CAR) {
            action->car = first->GetCar();
            action->state = POLICEACT_ARREST_CAR;
            for (i = 0; i < action->members.size(); i++) {
                C_actor *member = action->members[i];
                if (member->GetType() == ACTOR_ENTITY)
                    ((C_entity *)member)->SpawnPolice((C_human *)actor, ENTITY_SUB_POLICE_IN_CAR, 0, 0.0f, action->id);
            }
            action->substate = POLICEACT_SUB_CAR;
            C_sledovacka::EnableChangeTables(true);
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(action->car, actor, SLEDF_ROBERTEK, 30,
                S_vector(0.0f, 0.0f, 0.0f), AIManager.police.speed_factor);
            action->car->SetSiren(true);
        } else {
            action->car = NULL;
            action->state = POLICEACT_ARREST_FOOT;
            for (i = 0; i < action->members.size(); i++) {
                C_actor *member = action->members[i];
                if (member->GetType() == ACTOR_ENTITY)
                    ((C_entity *)member)->SpawnPolice((C_human *)actor, ENTITY_SUB_POLICE_ACTION,
                        POLICEACTION_MODE_ARREST, 0.0f, action->id);
            }
            action->substate = POLICEACT_SUB_FOOT;
        }
        actions.push_back(*action);
        delete action;
        return true;
    case POLICEACT_BARRICADE: {
        float factor = *(float *)data;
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
        for (i = 0; i < action->members.size(); i++) {
            C_actor *member = action->members[i];
            if (member->GetType() == ACTOR_ENTITY)
                ((C_entity *)member)->SpawnPolice((C_human *)actor, ENTITY_SUB_POLICE_BARRICADE, 0, factor, action->id);
        }
        action->state = POLICEACT_BARRICADE;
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
            case POLICEACT_KILL_CAR:
                actions[i].state = POLICEACT_KILL_FOOT;
                actions[i].substate = POLICEACT_SUB_FOOT;
                break;
            case POLICEACT_FINE_CAR:
                actions[i].state = POLICEACT_FINE_FOOT;
                actions[i].substate = POLICEACT_SUB_FOOT;
                break;
            case POLICEACT_ARREST_CAR:
                actions[i].state = POLICEACT_ARREST_FOOT;
                actions[i].substate = POLICEACT_SUB_FOOT;
                break;
            case POLICEACT_ENDED:
                actions[i].HosiKoncime(NULL, false);
                return;
            }
        } else {
            for (int j = actions[i].members.size() - 1; j >= 0; j--) {
                if (actor == actions[i].members[j]) {
                    actions[i].members.erase(&actions[i].members[j]);
                    if (actions[i].members.size())
                        return;
                    AIManager.GetPolice().AkceDokoncenaPlukovniku(&actions[i]);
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
        if (actor == actions[i].suspect && actions[i].state != POLICEACT_BARRICADE) {
            actions[i].EventVsem(NULL, ENTITY_EVENT_POLICE_KILL, NULL);
            if (actions[i].car)
                actions[i].state = POLICEACT_KILL_CAR;
            else
                actions[i].state = POLICEACT_KILL_FOOT;
            if (!actions[i].substate) {
                C_sledovacka::EnableChangeTables(false);
                act_mission->GetGame()->GetSledovacka()->RemoveCar(actions[i].car);
                S_vector pos(0.0f, 0.0f, 0.0f);
                act_mission->GetGame()->GetSledovacka()->AddCarHunt(actions[i].car, actions[i].suspect,
                    SLEDF_BOKOVKA, 60, pos, AIManager.GetPolice().speed_factor);
            }
        }
    }
    act_mission->GetGame()->GetShvestky()->DamMuPokuritJesteVice((C_human *)actor, true);
}

// FUNCTION: GAME 0x53ca30
void ai_police_nastenka::PlukovnikuRadsiHoZatknemNebudemSeSrat(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect && actions[i].state != POLICEACT_KILL_CAR &&
            actions[i].state != POLICEACT_KILL_FOOT && actions[i].state != POLICEACT_BARRICADE) {
            actions[i].EventVsem(NULL, ENTITY_EVENT_POLICE_ARREST, NULL);
            if (actions[i].car)
                actions[i].state = POLICEACT_ARREST_CAR;
            else
                actions[i].state = POLICEACT_ARREST_FOOT;
            if (!actions[i].substate) {
                C_sledovacka::EnableChangeTables(false);
                act_mission->GetGame()->GetSledovacka()->RemoveCar(actions[i].car);
                S_vector pos(0.0f, 0.0f, 0.0f);
                act_mission->GetGame()->GetSledovacka()->AddCarHunt(actions[i].car, actions[i].suspect,
                    SLEDF_ROBERTEK, 30, pos, AIManager.GetPolice().speed_factor);
            }
        }
    }
    act_mission->GetGame()->GetShvestky()->DamMuPokuritJesteVice((C_human *)actor, false);
}

// FUNCTION: GAME 0x53cb70
void ai_police_nastenka::MamHoZmrdaUzHoNechte(C_actor *suspect, C_actor *officer)
{
    for (int i = actions.size() - 1; i >= 0; i--) {
        if (actions[i].suspect == suspect)
            actions[i].HosiKoncime(officer, true);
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
// its officers to arrest him (ENTITY_EVENT_POLICE_ARREST) and goes to the arrest state
// FUNCTION: GAME 0x53cbf0
void ai_police_nastenka::PanoveZmenaZatkneteHoZmrda(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect && actions[i].state != POLICEACT_KILL_CAR &&
            actions[i].state != POLICEACT_KILL_FOOT) {
            actions[i].EventVsem(NULL, ENTITY_EVENT_POLICE_ARREST, NULL);
            if (actions[i].car)
                actions[i].state = POLICEACT_ARREST_CAR;
            else
                actions[i].state = POLICEACT_ARREST_FOOT;
            actions[i].last_seen = act_mission->GetGame()->GetGameTime();
            actions[i].seen_time = 0;
        }
    }
}

// "Gentlemen, a change: kill the bastard": the actions after him tell their officers to shoot him
// (ENTITY_EVENT_POLICE_KILL) and go to the kill state
// FUNCTION: GAME 0x53cc90
void ai_police_nastenka::PanoveZmenaZabijteHoZmrda(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect && actions[i].state != POLICEACT_BARRICADE) {
            actions[i].EventVsem(NULL, ENTITY_EVENT_POLICE_KILL, NULL);
            if (actions[i].car)
                actions[i].state = POLICEACT_KILL_CAR;
            else
                actions[i].state = POLICEACT_KILL_FOOT;
            actions[i].last_seen = act_mission->GetGame()->GetGameTime();
            actions[i].seen_time = 0;
        }
    }
}

// FUNCTION: GAME 0x53cd20
void ai_police_nastenka::PanoveKokotPremistujePrdel(C_actor *actor, C_actor *car, bool force)
{
    uint i;
    uint j;
    uint time;
    S_vector dir;
    S_vector pos;

    for (i = 0; i < actions.size(); i++)
    {
        if (actor != (C_actor *)actions[i].suspect)
            continue;
        if (force)
            goto mark;
        for (j = 0; j < actions[i].members.size(); j++)
        {
            C_entity *member = (C_entity *)actions[i].members[j];
            ai_character_log *log;

            if (member->GetType() != ACTOR_ENTITY)
                continue;
            log = member->GetLogs()->GetLog(actor);
            bool close = false;
            bool seen = false;
            if (!log)
                continue;
            // Read the clock after each log lookup, as at 0x53cddb.
            if (log->seen_time + 2000 > act_mission->GetGame()->GetGameTime())
                close = true;
            pos = member->GetFrame()->GetWorldPos();
            dir = actor->GetFrame()->GetWorldPos() - pos;
            if (!gifCollision.TestLineHStatic(pos, dir, NULL, NULL, 0) && dir.Magnitude2() < 100.0f)
                seen = true;
            if (!close && !seen)
                continue;
            if (car == (C_actor *)actions[i].suspect_car)
                goto mark;
            if (((C_human *)actor)->GetCar())
                continue;
            if (actions[i].on_foot)
                goto mark;
        }
    }
    goto knowledge;
mark:
    for (i = 0; i < actions.size(); i++)
    {
        if (actor != (C_actor *)actions[i].suspect)
            continue;
        actions[i].suspect_car = ((C_human *)actor)->GetCar();
        actions[i].on_foot = true;
    }
    return;
knowledge:
    for (i = 0; i < actions.size(); i++)
    {
        if (actor != (C_actor *)actions[i].suspect)
            continue;
        actions[i].last_pos_time = 0;
        switch (actions[i].state)
        {
        case POLICEACT_KILL_CAR:
        case POLICEACT_FINE_CAR:
        case POLICEACT_ARREST_CAR:
            if (actions[i].substate == POLICEACT_SUB_CAR)
            {
                actions[i].last_pos = actor->GetFrame()->GetWorldPos();
                actions[i].last_dir = actor->GetFrame()->GetWorldDir();
                actions[i].last_pos_time = act_mission->GetGame()->GetGameTime();
                continue;
            }
            break;
        }
        for (j = 0; j < actions[i].members.size(); j++)
        {
            C_entity *member = (C_entity *)actions[i].members[j];

            if (member->GetType() != ACTOR_ENTITY)
                continue;
            if (!member->GetSensors()->Sniff((C_actor *)actions[i].suspect, &pos, &dir, &time, NULL))
                continue;
            if (time > actions[i].last_pos_time)
            {
                actions[i].last_pos = pos;
                actions[i].last_dir = dir;
                actions[i].last_pos_time = time;
            }
        }
    }
}

// FUNCTION: GAME 0x53d220
bool ai_police_nastenka::PanoveViditeZmrdaNeboSteTupci(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect) {
            C_car *car = ((C_human *)actor)->GetCar();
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
            actions[i].suspect_car = ((C_human *)actor)->GetCar();
            if (!((C_human *)actor)->GetCar())
                actions[i].on_foot = true;
        }
    }
}

// FUNCTION: GAME 0x53d300
bool ai_police_nastenka::PanoveMateOciNaZmrdoviNeboCumitePoBabach(C_actor *actor)
{
    uint now = act_mission->GetGame()->GetGameTime();
    for (uint i = 0; i < actions.size(); i++) {
        if (actor == actions[i].suspect) {
            for (uint j = 0; j < actions[i].members.size(); j++) {
                C_entity *entity = (C_entity *)actions[i].members[j];
                ai_character_log *log = entity->GetLogs()->GetLog(actor);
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
void ai_police_nastenka::PanoveJaUzHoVarovalZmetka(C_actor *suspect, C_actor *officer)
{
    for (uint i = 0; i < actions.size(); i++) {
        if (suspect == actions[i].suspect)
            actions[i].EventVsem(officer, ENTITY_EVENT_POLICE_PATROL, suspect);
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
    if (actor->GetType() == ACTOR_ENTITY || actor->GetType() == ACTOR_PLAYER)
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
void ai_police_nastenka::VseckyUbozakyStopni(C_actor *officer, C_actor *suspect)
{
    std::vector<C_actor *> &all = act_mission->GetActors();
    for (uint i = 0; i < all.size(); i++)
    {
        C_entity *entity = (C_entity *)all[i];
        if (entity->GetType() == ACTOR_ENTITY && entity != officer && entity != suspect &&
            entity->GetFaction() != ENTITY_FACTION_POLICE)
            entity->ai_state += ENTITY_STATE_STOPPED;
    }
    std::vector<C_actor *> &active = act_mission->GetGame()->GetActiveActors();
    for (uint j = 0; j < active.size(); j++)
    {
        C_entity *entity = (C_entity *)active[j];
        if (entity != officer && entity != suspect && entity->GetType() == ACTOR_ENTITY &&
            entity->GetFaction() != ENTITY_FACTION_POLICE)
            entity->ai_state += ENTITY_STATE_STOPPED;
    }
    act_mission->GetGame()->SetTrafficVisible(false);
    C_railway::salina_v_kine = true;
    if (customer)
        customer->ai_state += ENTITY_STATE_STOPPED;
}

// FUNCTION: GAME 0x53d610
void ai_police_nastenka::VseckyUbozakyRozejdi(C_actor *officer, C_actor *suspect)
{
    std::vector<C_actor *> &all = act_mission->GetActors();
    for (uint i = 0; i < all.size(); i++)
    {
        C_entity *entity = (C_entity *)all[i];
        if (entity->GetType() == ACTOR_ENTITY && entity != officer && entity != suspect)
            entity->ai_state -= ENTITY_STATE_STOPPED;
    }
    std::vector<C_actor *> &active = act_mission->GetGame()->GetActiveActors();
    for (uint j = 0; j < active.size(); j++)
    {
        C_entity *entity = (C_entity *)active[j];
        if (entity->GetType() == ACTOR_ENTITY && entity->GetFaction() != ENTITY_FACTION_POLICE)
            entity->ai_state -= ENTITY_STATE_STOPPED;
    }
    act_mission->GetGame()->SetTrafficVisible(true);
    C_railway::salina_v_kine = false;
    if (customer)
        customer->ai_state -= ENTITY_STATE_STOPPED;
}

// FUNCTION: GAME 0x53d6e0
bool ai_police_nastenka::HosiPrkynkujete(C_actor *actor)
{
    for (uint i = 0; i < actions.size(); i++)
    {
        if (actor == actions[i].suspect && (actions[i].flags & POLICEACT_F_KICKING))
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
                if (((C_human *)actions[i].members[j])->GetCar() == actions[i].car)
                    actions[i].members[j]->SetActState(ACTSTATE_NONE);
            }
            act_mission->GetGame()->GetSledovacka()->RemoveCar(actions[i].car);
            actions[i].car->GetFrame()->SetOn(false);
            actions[i].car->SetDynamicCollsOn(false, actions[i].car->GetUpperCollOn());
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
// $E63

// SYNTHETIC: GAME 0x00505400
// $E60

// SYNTHETIC: GAME 0x005d8970
// $E60

// SYNTHETIC: GAME 0x005dd7f0
// $E60

// SYNTHETIC: GAME 0x53e4a0
// $E62
