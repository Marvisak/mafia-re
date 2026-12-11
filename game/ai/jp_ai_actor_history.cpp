// What the AI's entities remember of the other characters (PS2 ai_logs and ai_character_log, jp_ai_actor_history.cpp;
// the PC's file is the one at 0x4f6a60-0x4f802c, docs/game-files.md), PS2's functions in PS2's order: a new log, the
// logs' tick and events, what the character's weapons weigh and the attitude computed from them, a log's events, the
// searches, and what ends or forgets a log. The classes are in jp_ai_entity.h, whose C_entity has the logs.

#include "ai/jp_ai_entity.h"

#include "g_material.h"

// What the character's acts weigh in the danger by its relation (PS2 name): what is left, its aiming and its shots
// GLOBAL: GAME 0x624f18
static const float EXPOSURE_TABLE[4][3] = {
    {0.0f, 0.0f, 0.0f},
    {0.75f, 1.0f, 1.25f},
    {0.5f, 0.75f, 1.0f},
    {0.0f, 0.25f, 0.5f},
};

// A new log: the character and its relation, its times and values cleared, its first look at the senses now
// FUNCTION: GAME 0x4f6a60
void ai_character_log::NewContact(C_actor *act, uint relation)
{
    character = act;
    this->relation = relation;
    damage_taken = 0.0f;
    damage_dealt = 0.0f;
    provocation = 0.0f;
    damage_rate = 0.0f;
    damage_rate_avg = 0.0f;
    contact_time = 0;
    contact_end = 0;
    encounters = 0;
    seen_time = 0;
    heard_time = 0;
    smelled_time = 0;
    armed_time = 0;
    shot_time = 0;
    hostility = 0.0f;
    ohrozeni = 0.0f;
    anger = 0.0f;
    fear = 0.0f;
    tick_time = act_mission->GetGame()->GetGameTime();
}

// FUNCTION: GAME 0x4f6ac0
void ai_logs::Init(void *owner)
{
    this->owner = (C_entity *)owner;
    logs.clear();
    memset(this, 0, sizeof(unknown_0));
}

// Each log from the last. A character no longer alive: one in an encounter is marked dead (VISLOG_NONE, contact_time
// the time of its death), another forgotten, a dead one 20 s after its death. For the others the encounter's damage
// rate, its end, and every 250 ms what the senses tell of the character, then the attitude.
// FUNCTION: GAME 0x4f6b10
void ai_logs::Tick()
{
    uint time = act_mission->GetGame()->GetGameTime();
    for (int i = logs.size() - 1; i >= 0; i--)
    {
        if (!logs[i].character->GetAlive()) {
            if (logs[i].encounters == VISLOG_NONE) {
                if (time - logs[i].contact_time > 20000)
                    logs.erase(logs.begin() + i);
            } else if (logs[i].contact_time > 0) {
                logs[i].encounters = VISLOG_NONE;
                logs[i].ohrozeni = 0.0f;
                logs[i].contact_time = time;
            } else
                logs.erase(logs.begin() + i);
            continue;
        }
        uint dt = time - logs[i].contact_time;
        if (!dt)
            dt = 10;
        logs[i].damage_rate = (logs[i].damage_taken - logs[i].damage_dealt) * 0.01f * 1000.0f / dt;
        if (logs[i].contact_end > 0 && logs[i].contact_end < time) {
            logs[i].contact_time = 0;
            logs[i].contact_end = 0;
            logs[i].damage_rate_avg = (logs[i].damage_rate * 3.0f + logs[i].damage_rate_avg) * 0.25f;
            logs[i].hostility = 0.0f;
            logs[i].ohrozeni = 0.0f;
            logs[i].anger = 0.0f;
            logs[i].fear = 0.0f;
            logs[i].provocation = 0.0f;
        }
        if (logs[i].tick_time < time) {
            logs[i].tick_time = time + 250;
            C_human *act = (C_human *)logs[i].character;
            G_Inventory &inv = act->GetInventory();
            ai_sensors *sensors = owner->GetSensors();
            if (sensors->isVisible(logs[i].character)) {
                logs[i].seen_time = time;
                if (!act->GetCar() && inv.HaveSomeWeapon(true, ITEMF_WEAPON))
                    logs[i].armed_time = time;
                if (act->GetCar() && inv.HaveSomeWeapon(true, ITEMF_WEAPON) && act->IsAimed())
                    logs[i].armed_time = time;
                if (time - act->GetLastFireTime() < 250 && time > 250)
                    logs[i].shot_time = time;
                if (logs[i].contact_end - time < 20000)
                    logs[i].contact_end = time + 20000;
            } else if (sensors->isHearable(logs[i].character, 0, true)) {
                logs[i].heard_time = time;
                if (logs[i].contact_end - time < 20000)
                    logs[i].contact_end = time + 20000;
                if (time - act->GetLastFireTime() < 250 && time > 250)
                    logs[i].shot_time = time;
            } else {
                if (sensors->isHearable(logs[i].character, ARENA_SOUND_SHOT, false) &&
                    time - act->GetLastFireTime() < 250 && time > 250)
                    logs[i].shot_time = time;
                if (sensors->isSmellable(logs[i].character, time)) {
                    logs[i].smelled_time = time;
                    if (logs[i].contact_end - time < 10000)
                        logs[i].contact_end = time + 10000;
                }
            }
            ComputeAttitude(&logs[i]);
        }
    }
}

// The actor's log, a new one if it has none (its relation by the entity's kind and the character's), takes the event
// FUNCTION: GAME 0x4f6ea0
void ai_logs::Event(C_actor *act, uint id, void *data)
{
    if (!act || owner == act)
        return;
    uint i;
    for (i = 0; i < logs.size(); i++)
    {
        if (logs[i].character == act)
            goto found;
    }
    {
        // Only the player's kind and an entity's are set: for another actor the original reads whatever its register
        // holds, the actor's pointer (PS2 starts from 666 and leaves such an actor out)
        uint kind;
        if (act->GetType() == ACTOR_PLAYER)
            kind = ENTITY_FACTION_FRIEND;
        if (act->GetType() == ACTOR_ENTITY)
            kind = ((C_entity *)act)->GetFaction();
        uint relation;
        switch (owner->GetFaction()) {
        case ENTITY_FACTION_3:
            switch (kind) {
            case ENTITY_FACTION_POLICE:
                relation = LOGREL_FRIEND;
                break;
            case ENTITY_FACTION_3:
                relation = LOGREL_FRIEND;
                break;
            default:
                relation = LOGREL_NEUTRAL;
                break;
            }
            break;
        case ENTITY_FACTION_FRIEND:
            switch (kind) {
            case ENTITY_FACTION_FRIEND:
                relation = LOGREL_FRIEND;
                break;
            case ENTITY_FACTION_DEFAULT:
                relation = LOGREL_FRIEND;
                break;
            case ENTITY_FACTION_MAFIOSO:
                relation = LOGREL_ENEMY;
                break;
            case ENTITY_FACTION_5:
                relation = LOGREL_SUSPECT;
                break;
            case ENTITY_FACTION_ARMED_DRIVER:
                relation = LOGREL_SUSPECT;
                break;
            default:
                relation = LOGREL_NEUTRAL;
                break;
            }
            break;
        case ENTITY_FACTION_POLICE:
            relation = LOGREL_SUSPECT;
            break;
        case ENTITY_FACTION_MAFIOSO:
            switch (kind) {
            case ENTITY_FACTION_FRIEND:
                relation = LOGREL_ENEMY;
                break;
            case ENTITY_FACTION_POLICE:
                relation = LOGREL_SUSPECT;
                break;
            case ENTITY_FACTION_MAFIOSO:
                relation = LOGREL_FRIEND;
                break;
            case ENTITY_FACTION_5:
                relation = LOGREL_ENEMY;
                break;
            case ENTITY_FACTION_ARMED_DRIVER:
                relation = LOGREL_SUSPECT;
                break;
            default:
                relation = LOGREL_NEUTRAL;
                break;
            }
            break;
        case ENTITY_FACTION_5:
            switch (kind) {
            case ENTITY_FACTION_FRIEND:
                relation = LOGREL_NEUTRAL;
                break;
            case ENTITY_FACTION_DEFAULT:
                relation = LOGREL_NEUTRAL;
                break;
            case ENTITY_FACTION_POLICE:
                relation = LOGREL_SUSPECT;
                break;
            case ENTITY_FACTION_3:
                relation = LOGREL_NEUTRAL;
                break;
            case ENTITY_FACTION_MAFIOSO:
                relation = LOGREL_ENEMY;
                break;
            case ENTITY_FACTION_5:
                relation = LOGREL_FRIEND;
                break;
            case ENTITY_FACTION_ARMED_DRIVER:
                relation = LOGREL_SUSPECT;
                break;
            default:
                relation = LOGREL_NEUTRAL;
                break;
            }
            break;
        case ENTITY_FACTION_ARMED_DRIVER:
            switch (kind) {
            case ENTITY_FACTION_FRIEND:
                relation = LOGREL_SUSPECT;
                break;
            case ENTITY_FACTION_POLICE:
                relation = LOGREL_SUSPECT;
                break;
            case ENTITY_FACTION_MAFIOSO:
                relation = LOGREL_SUSPECT;
                break;
            case ENTITY_FACTION_5:
                relation = LOGREL_SUSPECT;
                break;
            case ENTITY_FACTION_ARMED_DRIVER:
                relation = LOGREL_FRIEND;
                break;
            default:
                relation = LOGREL_NEUTRAL;
                break;
            }
            break;
        default:
            relation = LOGREL_NEUTRAL;
            break;
        }
        ai_character_log log;
        log.NewContact(act, relation);
        logs.push_back(log);
        i = logs.size() - 1;
    }
found:
    logs[i].event_time = act_mission->GetGame()->GetGameTime();
    switch (id) {
    case ENTITY_EVENT_ATTACKED:
        logs[i].EventHit((ai_event_hit *)data);
        owner->GetFightModes()->Hit(((ai_event_hit *)data)->damage, true);
        break;
    case ENTITY_EVENT_UNDER_ATTACK:
        logs[i].EventFriendHit((float *)data);
        break;
    case ENTITY_EVENT_HIT_ENEMY:
        logs[i].EventEnemyHit((ai_event_hit *)data);
        owner->GetFightModes()->Hit(((ai_event_hit *)data)->damage, false);
        break;
    case ENTITY_EVENT_SEE:
        logs[i].EventVisualCon(true);
        break;
    case ENTITY_EVENT_LOST_SIGHT:
        logs[i].EventVisualCon(false);
        break;
    case ENTITY_EVENT_HEAR_SHOT:
        logs[i].EventSoundCon();
        break;
    case ENTITY_EVENT_HEAR_STEP:
        logs[i].EventSoundCon();
        break;
    case ENTITY_EVENT_AVOID:
        if (act->GetType() == ACTOR_DOG)
            logs[i].provocation += 500.0f;
        if (logs[i].relation) {
            if (act->GetType() == ACTOR_PLAYER && owner->GetFaction() == ENTITY_FACTION_3)
                return;
            logs[i].provocation += 5.0f;
        }
        break;
    case ENTITY_EVENT_SPAWN_POLICE:
        logs[i].relation = LOGREL_ENEMY;
        break;
    case ENTITY_EVENT_THROWN_FROM_CAR: {
        float damage = 25.0f;
        Event(act, ENTITY_EVENT_ATTACKED, &damage);
        Event(act, ENTITY_EVENT_ATTACKED, &damage);
        break;
    }
    case ENTITY_EVENT_SEE_CORPSE:
        switch (logs[i].relation) {
        case LOGREL_FRIEND:
            logs[i].ohrozeni = 2.0f;
            logs[i].encounters = VISLOG_NONE;
            logs[i].contact_time = logs[i].event_time;
            break;
        case LOGREL_ENEMY:
            logs[i].ohrozeni = 0.0f;
            logs[i].encounters = VISLOG_NONE;
            logs[i].contact_time = logs[i].event_time;
            break;
        default:
            logs[i].ohrozeni = 1.0f;
            logs[i].encounters = VISLOG_NONE;
            logs[i].contact_time = logs[i].event_time;
            break;
        }
        break;
    }
}

// FUNCTION: GAME 0x4f7270
float ai_logs::GetAimingWeight(ai_character_log *log)
{
    if (!log->armed_time)
        return 0.0f;
    float weight = 1.25f - (act_mission->GetGame()->GetGameTime() - log->armed_time) * (1.0f / 5000.0f);
    if (weight < 0.0f)
        weight = 0.0f;
    return weight;
}

// FUNCTION: GAME 0x4f72e0
float ai_logs::GetShootingWeight(ai_character_log *log)
{
    if (!log->shot_time)
        return 0.0f;
    float weight = 1.25f - (act_mission->GetGame()->GetGameTime() - log->shot_time) * (1.0f / 20000.0f);
    if (weight < 0.0f)
        weight = 0.0f;
    return weight;
}

// The hostility by the damage rate and the entity's morale, the danger by what the character's shots, its aiming and
// the rest weigh, the anger by the danger and the provocation, the fear by the danger and the entity's wounds
// FUNCTION: GAME 0x4f7350
void ai_logs::ComputeAttitude(ai_character_log *log)
{
    C_entity *ent = owner;
    float moralka = ent->GetCharacter().GetMoralka();
    float agresivita = ent->GetCharacter().GetAgresivita();
    if (moralka >= 0.5f) {
        if (log->damage_rate >= 0.0f)
            log->hostility = 1.0f + log->damage_rate * (1.5f - moralka);
        else
            log->hostility = 1.0f + log->damage_rate * (moralka + 0.5f);
    } else {
        if (log->damage_rate >= 0.0f)
            log->hostility = 1.0f + 2.0f * (log->damage_rate * (1.0f - moralka));
        else
            log->hostility = 1.0f + log->damage_rate * (moralka + 0.5f);
    }
    if (log->hostility < 0.0f)
        log->hostility = 0.0f;
    float shoot = GetShootingWeight(log) * log->hostility;
    if (shoot < 0.0f)
        shoot = 0.0f;
    float aim = (1.0f - shoot) * (GetAimingWeight(log) * log->hostility);
    if (aim < 0.0f)
        aim = 0.0f;
    float rest = 1.0f - shoot - aim;
    if (rest < 0.0f)
        rest = 0.0f;
    log->ohrozeni = rest * EXPOSURE_TABLE[log->relation][0] + aim * EXPOSURE_TABLE[log->relation][1] +
        shoot * EXPOSURE_TABLE[log->relation][2];
    log->ohrozeni *= ent->GetOhrozeniScale().GetValue();
    float wounds = 0.5f * (1.0f - ent->GetProperty(HUMAN_PROPERTY_ENERGY) / ent->GetMaxProperty(HUMAN_PROPERTY_ENERGY));
    log->anger = (agresivita + 0.5f) * (log->ohrozeni + log->provocation * 0.05f);
    log->anger *= ent->GetAngerScale();
    log->fear = 2.0f * ((1.0f - moralka) * (log->ohrozeni + wounds));
    log->fear *= ent->GetFearScale().GetValue();
}

// The character hit the entity: an encounter begins (or goes on 30 s more) with the damage, and a friend that angers
// the entity enough becomes an enemy (or the third), the others enemies
// FUNCTION: GAME 0x4f7500
void ai_character_log::EventHit(ai_event_hit *hit)
{
    if (!contact_time) {
        contact_time = act_mission->GetGame()->GetGameTime();
        contact_end = act_mission->GetGame()->GetGameTime() + 30000;
        encounters++;
        damage_taken = hit->damage;
        damage_dealt = 0.0f;
    } else {
        contact_end = act_mission->GetGame()->GetGameTime() + 30000;
        damage_taken += hit->damage;
    }
    switch (relation) {
    case LOGREL_FRIEND:
        if (hostility > 1.25f)
            relation = LOGREL_ENEMY;
        else if (hostility > 1.125f)
            relation = LOGREL_SUSPECT;
        break;
    case LOGREL_SUSPECT:
    case LOGREL_NEUTRAL:
        relation = LOGREL_ENEMY;
        break;
    }
}

// The entity hit the character
// FUNCTION: GAME 0x4f75b0
void ai_character_log::EventEnemyHit(ai_event_hit *hit)
{
    if (!contact_time) {
        contact_time = act_mission->GetGame()->GetGameTime();
        contact_end = act_mission->GetGame()->GetGameTime() + 30000;
        encounters++;
        damage_taken = 0.0f;
        damage_dealt = hit->damage;
    } else {
        contact_end = act_mission->GetGame()->GetGameTime() + 30000;
        damage_dealt += hit->damage;
    }
}

// The character hit one of the entity's friends: it becomes an enemy, unless it is a friend
// FUNCTION: GAME 0x4f7620
void ai_character_log::EventFriendHit(float *damage)
{
    if (!contact_time) {
        contact_time = act_mission->GetGame()->GetGameTime();
        contact_end = act_mission->GetGame()->GetGameTime() + 30000;
        encounters++;
        damage_taken = 0.0f;
        damage_dealt = 0.0f;
        provocation = *damage;
    } else {
        contact_end = act_mission->GetGame()->GetGameTime() + 30000;
        provocation += *damage;
    }
    switch (relation) {
    case LOGREL_SUSPECT:
    case LOGREL_NEUTRAL:
        relation = LOGREL_ENEMY;
        break;
    }
}

// The entity sees the character (an encounter of 20 s begins, unless one goes on) or loses it (the encounter ends
// in 20 s, or in 10 s at the most)
// FUNCTION: GAME 0x4f76b0
void ai_character_log::EventVisualCon(bool see)
{
    uint time = act_mission->GetGame()->GetGameTime();
    switch (see) {
    case true:
        if (contact_time > 0)
            break;
        contact_time = time;
        contact_end = time + 20000;
        encounters++;
        damage_taken = 0.0f;
        damage_dealt = 0.0f;
        damage_rate = damage_rate_avg;
        break;
    case false:
        if (contact_time) {
            if (!contact_end)
                contact_end = time + 20000;
            else if (contact_end - time > 10000)
                contact_end = time + 10000;
        }
        break;
    }
}

// The entity hears the character: an encounter of 10 s begins, or goes on 10 s at least
// FUNCTION: GAME 0x4f7730
void ai_character_log::EventSoundCon()
{
    uint time = act_mission->GetGame()->GetGameTime();
    if (contact_time > 0) {
        if (time + 10000 > contact_end)
            contact_end = time + 10000;
    } else {
        contact_time = time;
        contact_end = time + 10000;
        encounters++;
        damage_taken = 0.0f;
        damage_dealt = 0.0f;
        damage_rate = damage_rate_avg;
    }
}

// FUNCTION: GAME 0x4f7780
bool ai_logs::hasLog(C_actor *act, uint *relation)
{
    for (uint i = 0; i < logs.size(); i++)
    {
        if (logs[i].character == act) {
            if (relation)
                *relation = logs[i].relation;
            return true;
        }
    }
    return false;
}

// FUNCTION: GAME 0x4f77f0
ai_character_log *ai_logs::GetLog(C_actor *act)
{
    for (uint i = 0; i < logs.size(); i++)
    {
        if (logs[i].character == act)
            return &logs[i];
    }
    return NULL;
}

// The searches take the characters alive in an encounter, GetMaxDeathCharacter the dead ones
// FUNCTION: GAME 0x4f7850
ai_character_log *ai_logs::GetMaxAngryCharacter()
{
    float max = -666.0f;
    int best = -1;
    for (uint i = 0; i < logs.size(); i++)
    {
        if (logs[i].encounters != VISLOG_NONE && logs[i].contact_time > 0 && max < logs[i].anger) {
            max = logs[i].anger;
            best = i;
        }
    }
    if (best == -1)
        return NULL;
    return &logs[best];
}

// FUNCTION: GAME 0x4f78e0
ai_character_log *ai_logs::GetMaxFearCharacter()
{
    float max = -666.0f;
    int best = -1;
    for (uint i = 0; i < logs.size(); i++)
    {
        if (logs[i].encounters != VISLOG_NONE && logs[i].contact_time > 0 && max < logs[i].fear) {
            max = logs[i].fear;
            best = i;
        }
    }
    if (best == -1)
        return NULL;
    return &logs[best];
}

// FUNCTION: GAME 0x4f7970
ai_character_log *ai_logs::GetMaxDeathCharacter()
{
    float max = -666.0f;
    int best = -1;
    for (uint i = 0; i < logs.size(); i++)
    {
        if (logs[i].encounters == VISLOG_NONE && logs[i].contact_time > 0 && max < logs[i].ohrozeni) {
            max = logs[i].ohrozeni;
            best = i;
        }
    }
    if (best == -1)
        return NULL;
    return &logs[best];
}

// FUNCTION: GAME 0x4f7a00
float ai_logs::GetMaxOhrozeni()
{
    float max = -666.0f;
    int best = -1;
    for (uint i = 0; i < logs.size(); i++)
    {
        if (logs[i].encounters != VISLOG_NONE && logs[i].contact_time > 0 && max < logs[i].ohrozeni) {
            max = logs[i].ohrozeni;
            best = i;
        }
    }
    if (best == -1)
        return 0.0f;
    return logs[best].ohrozeni;
}

// FUNCTION: GAME 0x4f7a90
void ai_logs::Destroy(C_actor *act)
{
    for (int i = logs.size() - 1; i >= 0; i--)
    {
        if (logs[i].character == act) {
            logs.erase(logs.begin() + i);
            return;
        }
    }
}

// The encounter with a character ends when three of five say it is far: not seen for 15 s, not heard for 5 s, not
// smelled for 10 s (or not at all), more than 200 m away. The count isn't cleared for each character, so after the
// first that ends every one does.
// FUNCTION: GAME 0x4f7b30
void ai_logs::LooseDistant()
{
    uint far_count = 0;
    uint time = act_mission->GetGame()->GetGameTime();
    for (int i = logs.size() - 1; i >= 0; i--)
    {
        if (!logs[i].character)
            continue;
        uint t = time - logs[i].seen_time;
        if (t > 15000)
            far_count++;
        t = time - logs[i].heard_time;
        if (t > 5000)
            far_count++;
        if (owner->GetSensors()->Sniff(logs[i].character, NULL, NULL, &t, NULL)) {
            t = time - t;
            if (t > 10000)
                far_count++;
        } else
            far_count++;
        const S_vector &pos = owner->GetFrame()->GetWorldPos();
        S_vector diff = logs[i].character->GetFrame()->GetWorldPos() - pos;
        if (diff.x * diff.x + diff.y * diff.y + diff.z * diff.z > 40000.0f)
            far_count++;
        if (far_count > 2) {
            logs[i].contact_time = 0;
            logs[i].contact_end = 0;
            logs[i].damage_rate_avg = (logs[i].damage_rate * 3.0f + logs[i].damage_rate_avg) * 0.25f;
            logs[i].hostility = 0.0f;
            logs[i].ohrozeni = 0.0f;
            logs[i].anger = 0.0f;
            logs[i].fear = 0.0f;
            logs[i].provocation = 0.0f;
        }
    }
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4f8000
// $E28

// SYNTHETIC: GAME 0x4f8020
// $E27
