// The AI's humans (PS2 jp_ai_entity.cpp; the PC's file is the one at 0x505400-0x53038c, docs/game-files.md): the
// senses, what the entity has seen, C_entity itself (its AI, its jobs' ticks, its script, its events), the jobs, the
// weapons, the saved game's parts, the fight modes, the talk and the ghost, in PS2's order. Not written yet: every
// function is a stub.

#include "ai/jp_ai_entity.h"

#include "C_chunk.h"
#include "g_material.h"
#include "actors/C_detector.h"
#include "actors/C_door.h"
#include "actors/C_movement.h"
#include "actors/C_player.h"
#include "ai/C_shvestky.h"
#include "ai/jp_ai_groups.h"
#include "ai/jp_ai_main.h"
#include "ai/jp_ai_segments.h"
#include "ai/pathweb.h"
#include "camera/g_camera.h"
#include "collision/g_colls.h"
#include "mission/m_cache.h"
#include "ui/g_dabing.h"
#include "ui/g_indicators.h"
#include "vehicles/C_car.h"
#include "vehicles/C_railway.h"
#include "vehicles/C_trf_c.h"

// The horizontal plane's eight unit directions (PS2 name, tools.cpp's too, whose comment has PS2's header
// statics): this file's copy. The original's table registers its initializer before world_up's, though its code
// comes after actionTick's helpers, as a header static's under /YX does; a header can't give it, since the
// other files' copies (jp_ai_checkbuild.cpp, unnamed_71.cpp) come with Dir8Table too and VC6 keeps every header
// static's initializer. Defined first here for the table's order (open: the code's)
// GLOBAL: GAME 0x646c10
static S_vector Dir8TableN[8] = {
    S_vector(0.0f, 0.0f, 1.0f),
    S_vector(.70710678f, 0.0f, .70710678f),
    S_vector(1.0f, 0.0f, 0.0f),
    S_vector(.70710678f, 0.0f, -.70710678f),
    S_vector(0.0f, 0.0f, -1.0f),
    S_vector(-.70710678f, 0.0f, -.70710678f),
    S_vector(-1.0f, 0.0f, 0.0f),
    S_vector(-.70710678f, 0.0f, .70710678f),
};

// The world's up (the name is ours): the file's own static, constructed first
// GLOBAL: GAME 0x646c70
static S_vector world_up(0.0f, 1.0f, 0.0f);

// up x v and v x up (the names are ours), which actionTick calls out of line (their copies follow it)
// FUNCTION: GAME 0x51ac80
inline S_vector UpCross(const S_vector &v)
{
    return world_up.Cross(v);
}

// FUNCTION: GAME 0x51acd0
inline S_vector CrossUp(const S_vector &v)
{
    return v.Cross(world_up);
}

// The dot product of two vectors, a free function (the name is ours): ENTITY_WATCH's command calls its copy out of
// line, the one after Process's
// FUNCTION: GAME 0x523370
inline float DotProduct(const S_vector &a, const S_vector &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// PS2 name; the slot of the actor's contact, -1 for none
// FUNCTION: GAME 0x505430
int ai_sensors::hasVisualCon(C_actor *act)
{
    for (int i = 0; i < SENSE_NUM_CONTACTS; i++)
        if (act == visual[i].act && visual[i].state)
            return i;
    return -1;
}

// With any_id the slot of any sound of the actor's, otherwise of that id's; -1 for none
// FUNCTION: GAME 0x505460
int ai_sensors::hasSoundCon(C_actor *act, uint id, bool any_id)
{
    int i;
    switch (any_id) {
    case false:
        for (i = 0; i < SENSE_NUM_CONTACTS; i++)
            if (act == sound[i].act && sound[i].id == id)
                return i;
        break;
    case true:
        for (i = 0; i < SENSE_NUM_CONTACTS; i++)
            if (act == sound[i].act && sound[i].id)
                return i;
        break;
    }
    return -1;
}

// FUNCTION: GAME 0x5054c0
int ai_sensors::hasSmellCon(C_actor *act)
{
    for (int i = 0; i < SENSE_NUM_CONTACTS; i++)
        if (act == smell[i].act && smell[i].state)
            return i;
    return -1;
}

// A sighting: a new contact takes the slot with the lowest level if its level is higher, one of the actor's is updated
// FUNCTION: GAME 0x5054f0
void ai_sensors::NewVisualCon(ai_visual_contact *con)
{
    C_actor *act = con->act;
    int i = hasVisualCon(act);
    if (i == -1) {
        owner->Event(act, ENTITY_EVENT_SEE, NULL);
        if (visual_min < con->level) {
            con->state = SENSE_CON_NEW;
            con->first_time = con->time;
            con->level_change = 0.0f;
            visual[visual_min_i] = *con;
            UpdateVIS(SENSE_UPDATE_NEW, visual_min_i);
        }
    } else
        UpdateVisualCon(i, con);
}

// FUNCTION: GAME 0x505580
void ai_sensors::UpdateVisualCon(int i, ai_visual_contact *con)
{
    float change = con->level - visual[i].level;
    visual[i].level = con->level;
    visual[i].level_change = (visual[i].level_change * 3.0f + change) * 0.25f;
    visual[i].time = con->time;
    visual[i].state = SENSE_CON_UPDATED;
    UpdateVIS(SENSE_UPDATE_CHANGED, i);
}

// The actor is out of sight: if it is a human, what he left behind (his last blob) is smelled
// FUNCTION: GAME 0x5055d0
void ai_sensors::CancelVisualCon(C_actor *act)
{
    int i = hasVisualCon(act);
    if (i == -1)
        return;
    owner->Event(act, ENTITY_EVENT_LOST_SIGHT, NULL);
    ai_visual_contact *vis = &visual[i];
    vis->state = 0;
    UpdateVIS(SENSE_UPDATE_CANCEL, i);
    if (vis->act->type == ACTOR_ENTITY || vis->act->type == ACTOR_PLAYER) {
        ai_blob *blob = ((C_human *)act)->blob_log.GetBlob(0);
        if (blob) {
            ai_smell_contact *con = AnalyzeBlob(blob);
            if (con) {
                if (con->level > 0.0f)
                    NewSmellCon(con);
                if (con->blob) {
                    delete con->blob;
                    con->blob = NULL;
                }
                delete con;
            }
        }
    }
}

// Keeps the lowest and the highest level among the visual contacts
// FUNCTION: GAME 0x505690
void ai_sensors::UpdateVIS(uint what, uint i)
{
    uint j;
    switch (what) {
    case SENSE_UPDATE_NEW:
        visual_min = 1.0f;
        for (j = 0; j < SENSE_NUM_CONTACTS; j++)
            if (visual[j].level <= visual_min) {
                visual_min = visual[j].level;
                visual_min_i = j;
            }
        if (visual[i].level >= visual_max) {
            visual_max = visual[i].level;
            visual_max_i = i;
        }
        break;
    case SENSE_UPDATE_CANCEL:
        visual_min = 0.0f;
        visual_min_i = i;
        if (i == visual_max_i) {
            visual_max = 0.0f;
            for (j = 0; j < SENSE_NUM_CONTACTS; j++)
                if (visual[j].level >= visual_max) {
                    visual_max = visual[j].level;
                    visual_max_i = j;
                }
        }
        break;
    case SENSE_UPDATE_CHANGED:
        visual_min = 0.0f;
        visual_max = 0.0f;
        for (j = 0; j < SENSE_NUM_CONTACTS; j++) {
            if (visual[j].level <= visual_min) {
                visual_min = visual[j].level;
                visual_min_i = j;
            }
            if (visual[j].level >= visual_max) {
                visual_max = visual[j].level;
                visual_max_i = j;
            }
        }
        break;
    }
}

// A sound heard: the entity is told of it, and a new one takes the slot with the lowest level if its level is higher
// FUNCTION: GAME 0x5057c0
void ai_sensors::NewSoundCon(ai_sound_contact *con)
{
    uint id = con->id;
    C_actor *act = con->act;
    int i = hasSoundCon(act, id, false);
    if (i == -1) {
        switch (id) {
        case ARENA_SOUND_STEP:
            owner->Event(act, ENTITY_EVENT_HEAR_STEP, NULL);
            break;
        case ARENA_SOUND_SHOT:
            owner->Event(act, ENTITY_EVENT_HEAR_SHOT, NULL);
            break;
        }
        if (sound_min < con->level) {
            con->level_change = 0.0f;
            sound[sound_min_i] = *con;
            UpdateSND(SENSE_UPDATE_NEW, sound_min_i);
        }
    } else
        UpdateSoundCon(i, con);
}

// FUNCTION: GAME 0x505850
void ai_sensors::UpdateSoundCon(int i, ai_sound_contact *con)
{
    float change = con->level - sound[i].level;
    sound[i].level = con->level;
    sound[i].level_change = (sound[i].level_change * 3.0f + change) * 0.25f;
    sound[i].time = con->time;
    sound[i].pos = con->pos;
    UpdateSND(SENSE_UPDATE_CHANGED, i);
}

// FUNCTION: GAME 0x5058c0
void ai_sensors::CancelSoundCon(C_actor *act, uint id)
{
    int i = hasSoundCon(act, id, false);
    if (i != -1) {
        sound[i].id = 0;
        UpdateSND(SENSE_UPDATE_CANCEL, i);
    }
}

// Keeps the lowest and the highest level among the sounds
// FUNCTION: GAME 0x505900
void ai_sensors::UpdateSND(uint what, uint i)
{
    uint j;
    switch (what) {
    case SENSE_UPDATE_NEW:
        sound_min = 1.0f;
        for (j = 0; j < SENSE_NUM_CONTACTS; j++)
            if (sound[j].level <= sound_min) {
                sound_min = sound[j].level;
                sound_min_i = j;
            }
        if (sound[i].level >= sound_max) {
            sound_max = sound[i].level;
            sound_max_i = i;
        }
        break;
    case SENSE_UPDATE_CANCEL:
        sound_min = 0.0f;
        sound_min_i = i;
        if (i == sound_max_i) {
            sound_max = 0.0f;
            for (j = 0; j < SENSE_NUM_CONTACTS; j++)
                if (sound[j].level >= sound_max) {
                    sound_max = sound[j].level;
                    sound_max_i = j;
                }
        }
        break;
    case SENSE_UPDATE_CHANGED:
        sound_min = 0.0f;
        sound_max = 0.0f;
        for (j = 0; j < SENSE_NUM_CONTACTS; j++) {
            if (sound[j].level <= sound_min) {
                sound_min = sound[j].level;
                sound_min_i = j;
            }
            if (sound[j].level >= sound_max) {
                sound_max = sound[j].level;
                sound_max_i = j;
            }
        }
        break;
    }
}

// A smell: the contact's blob goes into the slot (the slot's old one is deleted), or into the actor's own
// FUNCTION: GAME 0x505a40
void ai_sensors::NewSmellCon(ai_smell_contact *con)
{
    int i = hasSmellCon(con->act);
    if (i == -1) {
        con->first_time = con->time;
        con->level_change = 0.0f;
        if (smell[smell_min_i].blob) {
            delete smell[smell_min_i].blob;
            smell[smell_min_i].blob = NULL;
        }
        smell[smell_min_i] = *con;
        con->blob = NULL;
        UpdateSMELL(SENSE_UPDATE_NEW, smell_min_i);
    } else {
        UpdateSmellCon(i, con);
        con->blob = NULL;
    }
}

// FUNCTION: GAME 0x505b00
void ai_sensors::UpdateSmellCon(int i, ai_smell_contact *con)
{
    float change = con->level - smell[i].level;
    smell[i].level_change = (smell[i].level_change * 3.0f + change) * 0.25f;
    smell[i].time = con->time;
    if (smell[i].blob)
        delete smell[i].blob;
    smell[i].blob = NULL;
    smell[i].blob = con->blob;
    con->blob = NULL;
    UpdateSMELL(SENSE_UPDATE_CHANGED, i);
}

// FUNCTION: GAME 0x505b80
void ai_sensors::CancelSmellCon(C_actor *act)
{
    int i = hasSmellCon(act);
    if (i != -1) {
        smell[i].state = 0;
        if (smell[i].blob) {
            delete smell[i].blob;
            smell[i].blob = NULL;
        }
        UpdateSMELL(SENSE_UPDATE_CANCEL, i);
    }
}

// Keeps the lowest and the highest level among the smell contacts
// FUNCTION: GAME 0x505be0
void ai_sensors::UpdateSMELL(uint what, uint i)
{
    uint j;
    switch (what) {
    case SENSE_UPDATE_NEW:
        smell_min = 1.0f;
        for (j = 0; j < SENSE_NUM_CONTACTS; j++)
            if (smell[j].level <= smell_min) {
                smell_min = smell[j].level;
                smell_min_i = j;
            }
        if (smell[i].level >= smell_max) {
            smell_max = smell[i].level;
            smell_max_i = i;
        }
        break;
    case SENSE_UPDATE_CANCEL:
        smell_min = 0.0f;
        smell_min_i = i;
        if (i == smell_max_i) {
            smell_max = 0.0f;
            for (j = 0; j < SENSE_NUM_CONTACTS; j++)
                if (smell[j].level >= smell_max) {
                    smell_max = smell[j].level;
                    smell_max_i = j;
                }
        }
        break;
    case SENSE_UPDATE_CHANGED:
        smell_min = 0.0f;
        smell_max = 0.0f;
        for (j = 0; j < SENSE_NUM_CONTACTS; j++) {
            if (smell[j].level <= smell_min) {
                smell_min = smell[j].level;
                smell_min_i = j;
            }
            if (smell[j].level >= smell_max) {
                smell_max = smell[j].level;
                smell_max_i = j;
            }
        }
        break;
    }
}

// The contacts forgotten (their blobs are not: Destroy deletes them)
// FUNCTION: GAME 0x505d20
void ai_sensors::Init(void *ent)
{
    owner = (C_entity *)ent;
    for (int i = 0; i < SENSE_NUM_CONTACTS; i++) {
        visual[i].act = NULL;
        visual[i].state = 0;
        visual[i].first_time = 0;
        visual[i].time = 0;
        sound[i].act = NULL;
        sound[i].id = 0;
        sound[i].time = 0;
        smell[i].act = NULL;
        smell[i].state = 0;
        smell[i].first_time = 0;
        smell[i].time = 0;
        smell[i].blob = NULL;
    }
    visual_min = sound_min = smell_min = 0.0f;
    visual_max = sound_max = smell_max = 0.0f;
    visual_min_i = sound_min_i = smell_min_i = 0;
    visual_max_i = sound_max_i = smell_max_i = 0;
}

// Init, deleting the smell contacts' blobs
// FUNCTION: GAME 0x505dc0
void ai_sensors::Destroy()
{
    for (int i = 0; i < SENSE_NUM_CONTACTS; i++) {
        visual[i].act = NULL;
        visual[i].state = 0;
        visual[i].first_time = 0;
        visual[i].time = 0;
        sound[i].act = NULL;
        sound[i].id = 0;
        sound[i].time = 0;
        ai_blob *blob = smell[i].blob;
        smell[i].act = NULL;
        smell[i].state = 0;
        smell[i].first_time = 0;
        smell[i].time = 0;
        if (blob) {
            delete blob;
            smell[i].blob = NULL;
        }
    }
    visual_min = sound_min = smell_min = 0.0f;
    visual_max = sound_max = smell_max = 0.0f;
    visual_min_i = sound_min_i = smell_min_i = 0;
    visual_max_i = sound_max_i = smell_max_i = 0;
}

// FUNCTION: GAME 0x505e80
bool ai_sensors::isVisible(C_actor *act)
{
    int i = hasVisualCon(act);
    if (i >= 0 && visual[i].level > 1.05f - owner->character.GetZrak())
        return true;
    return false;
}

// A sound is heard for 4 s, and while it is loud enough for the entity's hearing
// FUNCTION: GAME 0x505ed0
bool ai_sensors::isHearable(C_actor *act, uint id, bool any_id)
{
    int i = hasSoundCon(act, id, any_id);
    if (i >= 0) {
        if (sound[i].time + 4000 < act_mission->game->game_time) {
            CancelSoundCon(act, sound[i].id);
            return false;
        }
        if (1.05f - owner->character.GetSluch() < sound[i].level)
            return true;
    }
    return false;
}

// A smell is there for a second
// FUNCTION: GAME 0x505f60
bool ai_sensors::isSmellable(C_actor *act, uint time)
{
    int i = hasSmellCon(act);
    if (i >= 0 && 1.0f - owner->character.GetZrak() < smell[i].level && time - smell[i].time < 1000)
        return true;
    return false;
}

// FUNCTION: GAME 0x505fd0
bool ai_sensors::Sniff(C_actor *act, S_vector *pos, S_vector *dir, uint *time, uint *flags)
{
    if (owner->script_flags & ESCRIPTF_PODVADIM_JAK) {
        if (pos)
            *pos = act->frame->GetWorldPos();
        if (dir)
            *dir = act->frame->GetWorldDir();
        if (time)
            *time = act_mission->game->game_time;
        if (flags)
            *flags = 0;
        return true;
    }
    int i = hasSmellCon(act);
    if (i >= 0 && 1.0f - owner->character.GetZrak() < smell[i].level) {
        if (pos)
            *pos = smell[i].blob->pos;
        if (dir)
            *dir = smell[i].blob->dir;
        if (time)
            *time = smell[i].blob->time;
        if (flags)
            *flags = smell[i].blob->flags;
        return true;
    }
    return false;
}

// FUNCTION: GAME 0x506270
bool ai_sensors::Hear(C_actor *act, S_vector *pos, uint *time, uint id)
{
    int i = hasSoundCon(act, id, false);
    if (i >= 0 && 1.0f - owner->character.GetSluch() < sound[i].level) {
        if (pos)
            *pos = sound[i].pos;
        if (time)
            *time = sound[i].time;
        return true;
    }
    return false;
}

// A smell contact of a blob, which keeps it
// FUNCTION: GAME 0x506300
ai_smell_contact *ai_sensors::AnalyzeBlob(ai_blob *blob)
{
    ai_smell_contact *con = new ai_smell_contact;
    con->time = act_mission->game->game_time;
    con->blob = blob;
    con->act = blob->actor;
    con->state = SENSE_CON_NEW;
    con->level = 1.0f;
    return con;
}

// PS2 name
// FUNCTION: GAME 0x506340
void ai_vis_logs::Init(void *owner)
{
    this->owner = (C_entity *)owner;
    for (int i = 0; i < 8; i++) {
        entries[i].next_time = 0;
        entries[i].distance = VISLOG_NONE;
        entries[i].visible_bits = 0;
        entries[i].bone = 5;
        entries[i].actor = NULL;
    }
    locked_entry = VISLOG_NONE;
    tick_time = 0;
    corpse_time = 0;
}

// Puts the actor at the given distance in an entry (PS2 name): the entry it has, else the nearest of those farther
// than it (all of them with lock) that isn't the locked one; false where there is none
// FUNCTION: GAME 0x506390
bool ai_vis_logs::AddEntity(void *entity, float distance, bool lock)
{
    int slot = -1;
    float best = VISLOG_NONE + 1;
    for (uint i = 0; i < 8; i++) {
        if (entries[i].actor == entity) {
            entries[i].distance = distance;
            return true;
        }
        if ((distance < entries[i].distance || lock) && entries[i].distance < best &&
            (locked_entry != i || lock)) {
            best = entries[i].distance;
            slot = i;
        }
    }
    if (slot != -1) {
        ai_vis_entry &e = entries[slot];
        e.actor = (C_actor *)entity;
        e.next_time = 0;
        e.distance = distance;
        e.visible_bits = 0;
        if (lock)
            locked_entry = slot;
        return true;
    }
    return false;
}

// Takes the actor out (PS2 name), and with unlock the lock on an entry too
// FUNCTION: GAME 0x506440
void ai_vis_logs::DelEntity(void *entity, bool unlock)
{
    for (uint i = 0; i < 8; i++) {
        if (entries[i].actor == entity) {
            ai_vis_entry &e = entries[i];
            e.actor = NULL;
            e.distance = VISLOG_NONE;
            e.visible_bits = 0;
            e.bone = 5;
            if (unlock)
                locked_entry = VISLOG_NONE;
            return;
        }
    }
}

// The bones of a character Tick looks at in turn, and how much each counts for how well it is seen
// GLOBAL: GAME 0x634df0
static const char *VisBoneNames[6] = {
    // STRING: GAME 0x634f20
    "Back2",
    // STRING: GAME 0x634f18
    "L_shin",
    // STRING: GAME 0x634f10
    "R_shin",
    // STRING: GAME 0x634f08
    "Neck",
    // STRING: GAME 0x634f00
    "L_elbow",
    // STRING: GAME 0x634ef8
    "R_elbow",
};

// GLOBAL: GAME 0x624f80
static const float VisBoneWeights[6] = {0.5f, 0.15f, 0.15f, 0.1f, 0.05f, 0.05f};

// Looks at the characters of the mission (PS2 name): every second at which ones the entity can see, every two seconds
// at the corpses (PS2's TickCorpses, which the PC has inside Tick)
// FUNCTION: GAME 0x5064a0
void ai_vis_logs::Tick()
{
    std::vector<g_collision_header *> colls;
    C_entity *self = owner;
    uint time = act_mission->game->game_time;
    S_vector head;
    S_vector diff;
    ai_visual_contact con;
    // The actor's speed, later a corpse's position: one variable, so the position stays in memory (its address goes
    // to GetActorSpeed)
    S_vector v;
    I3D_COLLISION col;
    head = self->GetHeadPos();
    if (tick_time < time) {
        tick_time = time + 1000;
        std::vector<C_actor *> &actors = act_mission->game->active_actors;
        for (uint i = 0; i < actors.size(); i++) {
            C_actor *act = actors[i];
            float dist;
            bool is_player = act->type == ACTOR_PLAYER;
            if (act->type != ACTOR_ENTITY && !is_player)
                continue;
            if (act == self)
                continue;
            if (!act->alive) {
                self->sensors.CancelVisualCon(act);
                DelEntity(act, is_player);
                continue;
            }
            diff = act->frame->GetWorldPos() - head;
            dist = diff.Magnitude() + 0.001f;
            if (self->GetVisibleRange() > dist) {
                diff /= dist;
                if (self->GetHeadDir().Dot(diff) > -0.26f) {
                    if (!AddEntity(act, dist, is_player))
                        self->sensors.CancelVisualCon(act);
                    continue;
                }
                self->sensors.CancelVisualCon(act);
                DelEntity(act, is_player);
            } else {
                self->sensors.CancelVisualCon(act);
                DelEntity(act, is_player);
            }
        }
    }
    for (int n = 0; n < 8; n++) {
        if (!entries[n].actor || entries[n].next_time >= time)
            continue;
        ai_character_log *log = self->logs.GetLog(entries[n].actor);
        if (log && !log->relation)
            continue;
        C_actor *act = entries[n].actor;
        diff = act->frame->GetWorldPos() - head;
        entries[n].distance = diff.Magnitude();
        uint next = time + 167;
        entries[n].next_time = next;
        if (log && log->relation == LOGREL_UNKNOWN_3) {
            next += 200;
            entries[n].next_time = next;
        }
        if (!(self->GetVisibleRange() > entries[n].distance)) {
            self->sensors.CancelVisualCon(act);
            continue;
        }
        entries[n].bone = (entries[n].bone + 1) % 6;
        I3D_frame *part = act->frame->FindChildFrame(VisBoneNames[entries[n].bone], 0xffff);
        if (!part)
            part = act->frame;
        diff = part->GetWorldPos() - head;
        bool visible = true;
        if (gifCollision.TestLineH(head, diff, NULL, NULL, 0xffffffff, 0x100000))
            visible = false;
        else if (gifCollision.FindDynamicCollsInLine(head, diff, colls, 0x348d02) > 0) {
            for (uint j = 0; j < colls.size(); j++) {
                C_actor *o = colls[j]->owner;
                if (!o || o == act || (C_actor *)((C_human *)self)->car == o)
                    continue;
                if ((act->type == ACTOR_PLAYER || act->type == ACTOR_ENTITY) &&
                    (C_actor *)((C_human *)act)->car == o)
                    continue;
                switch (o->type) {
                case ACTOR_CAR:
                case ACTOR_DOOR:
                case ACTOR_RAILWAY:
                    if (!act_mission->scene->TestColHierarchy(head, diff, o->frame, col, 0x20000, NULL, 0, NULL))
                        continue;
                    visible = false;
                    break;
                default:
                    visible = false;
                    break;
                }
                if (!visible)
                    break;
            }
        }
        // PS2 the same: the test takes !visible_bits, not the bit's absence
        if (visible) {
            if (entries[n].visible_bits & (1 << entries[n].bone))
                entries[n].next_time += 334;
            entries[n].visible_bits |= 1 << entries[n].bone;
        } else {
            if (!entries[n].visible_bits & (1 << entries[n].bone))
                entries[n].next_time += 334;
            entries[n].visible_bits &= ~(1 << entries[n].bone);
        }
        con.level = 0.0f;
        for (uint k = 0; k < 6; k++) {
            if (entries[n].visible_bits & (1 << k))
                con.level += VisBoneWeights[k];
        }
        diff = act->frame->GetWorldPos() - head;
        diff.Normalize();
        act->GetActorSpeed(v);
        float d = entries[n].distance;
        con.level = (d < 4.0f ? 2.0f - d * 0.25f : 1.0f - (d - 4.0f) * 0.01f) * con.level;
        con.level = self->GetHeadDir().Dot(diff) * con.level;
        float speed = v.Magnitude();
        con.level *= speed < 1.0f ? speed + 1.0f : speed < 2.0f ? (speed - 1.0f) * 0.1111f + 2.0f : 3.0f;
        if (con.level > 1.0f)
            con.level = 1.0f;
        else if (con.level < 0.0f)
            con.level = 0.0f;
        con.act = act;
        con.first_time = time;
        con.time = time;
        if (1.05f - self->character.GetZrak() < con.level)
            self->sensors.NewVisualCon(&con);
        else
            self->sensors.CancelVisualCon(act);
    }
    if (corpse_time < time) {
        corpse_time = time + 2000;
        std::vector<C_actor *> &actors = act_mission->actors;
        for (uint i = 0; i < actors.size(); i++) {
            C_actor *corpse = actors[i];
            if (!corpse || corpse->type != ACTOR_ENTITY || !corpse->dead)
                continue;
            v = corpse->frame->GetWorldPos();
            v.y += 0.25f;
            diff = v - head;
            float sq = diff.Square();
            if (self->GetVisibleRange() * self->GetVisibleRange() < sq)
                continue;
            // A normalized copy nothing reads: the test takes diff as it is (PS2 the same). VC6 drops all of the
            // normalization but its first compare's operand, which it keeps in a double slot
            S_vector dir = diff;
            dir.Normalize();
            if (self->GetHeadDir().Dot(diff) < 0.18f)
                continue;
            if (gifCollision.TestLineH(head, diff, NULL, NULL, 0xffffffff, 0x100000))
                continue;
            colls.clear();
            bool visible = true;
            if (gifCollision.FindDynamicCollsInLine(head, diff, colls, 0x348d02) > 0) {
                for (uint j = 0; j < colls.size(); j++) {
                    C_actor *o = colls[j]->owner;
                    if (!o || (C_actor *)((C_human *)corpse)->car == o ||
                        (((C_human *)self)->car && (C_actor *)((C_human *)self)->car == o))
                        continue;
                    switch (o->type) {
                    case ACTOR_CAR:
                    case ACTOR_DOOR:
                    case ACTOR_RAILWAY:
                        if (!act_mission->scene->TestColHierarchy(head, diff, o->frame, col, 0x20000, NULL, 0, NULL))
                            continue;
                        visible = false;
                        break;
                    default:
                        visible = false;
                        break;
                    }
                }
            }
            if (!visible)
                continue;
            ai_character_log *log = self->logs.GetLog(corpse);
            if (log && log->encounters == VISLOG_NONE)
                continue;
            if (self->GetAIState() != 3 && self->GetAIState() != 4)
                self->talkman.Say(3, 0, 0, 0, 0, 0x32, 2);
            if (!self->logs.hasLog(corpse, NULL)) {
                self->ohrozeni_scale.time = 10000;
                self->ohrozeni_scale.value = 2.0f;
                self->ohrozeni_scale.rate = -0.0001f;
                self->Event(corpse, ENTITY_EVENT_SEE_CORPSE, NULL);
            }
            C_actor *killer = ((C_human *)corpse)->killer;
            log = self->logs.GetLog(killer);
            if (log && log->relation) {
                if (time - log->seen_time < 3000 || time - log->heard_time < 2000)
                    log->provocation += 50.0f;
            }
        }
    }
}

// Called by C_mission::CreateActor for ACTOR_ENTITY
// FUNCTION: GAME 0x5071a0
C_entity::C_entity()
{
    type = ACTOR_ENTITY;
}

// FUNCTION: GAME 0x507310
C_entity::~C_entity()
{
}

// FUNCTION: GAME 0x507470
bool C_entity::Init(I3D_frame *frm)
{
    actor = this;
    return C_human::Init(frm) ? true : false;
}

// FUNCTION: GAME 0x507490
void C_entity::DuplicateFrom(C_actor *act)
{
    C_human::DuplicateFrom(act);
    DuplicateProgramFrom((C_entity *)act);
}

// The script's events decide what the entity is told of itself: EVENT_USE_AB gives it an action button object, EVENT_HIT_FROM_PLAYER
// a flag; unknown_f4c is set by the human's type
// FUNCTION: GAME 0x5074d0
void C_entity::GameInit()
{
    C_human::GameInit();
    actor = this;
    C_program::Init();
    switch (human_type) {
    case HUMAN_TYPE_FRIEND:
        unknown_f4c = 0;
        break;
    case HUMAN_TYPE_POLICE:
        unknown_f4c = 2;
        break;
    case HUMAN_TYPE_UNKNOWN_8:
        unknown_f4c = 3;
        break;
    case HUMAN_TYPE_UNKNOWN_10:
        unknown_f4c = 4;
        break;
    case HUMAN_TYPE_UNKNOWN_20:
        unknown_f4c = 5;
        break;
    case HUMAN_TYPE_UNKNOWN_40:
        unknown_f4c = 6;
        break;
    case HUMAN_TYPE_UNKNOWN_80:
        unknown_f4c = 1;
        break;
    default:
        unknown_f4c = 1;
        break;
    }
    logs.Clear();
    GetVisLogs()->Init(this);
    GetSensors()->Init(this);
    character.Init(this);
    GetLogs()->Init(this);
    S_vector zero(0.0f, 0.0f, 0.0f);
    unknown_efc = zero;
    script_flags = 0x10;
    unknown_f0c = unknown_f10 = unknown_f14 = 0;
    unknown_ef0 = zero;
    used_railway = 0;
    ai_state = 0;
    unknown_f44 = 0;
    ai_state_flags = 0;
    ai_flags = 1;
    unknown_f54 = 0;
    unknown_f58 = 0;
    unknown_f5c = 0;
    unknown_11b0 = 0;
    look_pos = frame->GetDir();
    action_manager.Clear(true);
    int param;
    if (IsEventID(EVENT_USE_AB, &param)) {
        using_object.pos = S_vector(0.0f, 1.0f, 0.0f);
        using_object.radius_2 = 0.7f;
        using_object.matrix = &frame->GetMatrix();
        using_object.flags = 0;
        using_object.frame = frame;
        using_object.actor = this;
        using_object.item.id = GAMEITEM_SPECIAL_ACTION;
        using_object.item.ammo_loaded = param;
        using_object.item.using_object = &using_object;
        act_mission->GetGame()->using_object.AddObject(&using_object);
    }
    if (IsEventID(EVENT_HIT_FROM_PLAYER, NULL))
        human_flags |= HUMANF_EVENT_HIT_FROM_PLAYER;
    unknown_11cc = frame->FindChildFrame("Neck", ENUMF_ALL);
    if (!unknown_11cc)
        unknown_11cc = frame->FindChildFrame("neck", ENUMF_ALL);
    Event(this, ENTITY_EVENT_UNKNOWN_A, NULL);
    action_flags = 0;
    fight_modes.Init(this);
    unknown_11e0 = 0;
    unknown_11ec = false;
    unknown_11e8 = 0;
    unknown_11e4 = 0;
    unknown_11f0 = 2000;
    unknown_11f4 = 1000;
    unknown_11f8 = 1000;
    unknown_11fc = 2000;
    int now = act_mission->GetGame()->game_time;
    unknown_1200 = rnd(unknown_11fc) + now + unknown_11f0;
    unknown_1204 = rnd(unknown_11f4) + unknown_1200 + unknown_11f8;
    unknown_10c4 = ENTITY_STATE_666;
    unknown_10c8 = 0;
    substate_locks.clear();
    anger_scale.Init();
    fear_scale.Init();
    ohrozeni_scale.Init();
    talkman.Init(this);
    PoseNullRotate();
    inventory.SetCanHaveBigWeapon(true, NULL);
    group_id = 0;
    unknown_1284 = 0;
    unknown_1288 = act_mission->GetGame()->game_time;
    ghost.Init();
    ghost_colls.clear();
    unknown_f60 = 0;
    unknown_127c = 0;
    unknown_1280 = 0;
}

// FUNCTION: GAME 0x507b50
void C_entity::Reset()
{
    logs.Clear();
    GetVisLogs()->Init(this);
    GetSensors()->Destroy();
    GetSensors()->Init(this);
    character.Init(this);
    logs.Init(this);
    action_manager.Clear(true);
    fight_modes.Destroy();
    fight_modes.Init(this);
    action_flags = 0;
    unknown_11e0 = 0;
    unknown_11ec = false;
    unknown_11e4 = 0;
    ai_state = 0;
    unknown_f44 = 0;
    ai_state_flags = 0;
    ai_flags = 1;
    unknown_f5c = 0;
    unknown_f58 = 0;
    group_id = 0;
    Do_Crouched(false);
    PoseNullRotate();
    ghost.Init();
    ghost_colls.clear();
}

// FUNCTION: GAME 0x507c80
void C_entity::ResetState()
{
    ai_state = 0;
    unknown_f44 = 0;
    ai_state_flags = 0;
    ai_flags = 1;
    unknown_f5c = 0;
    unknown_f58 = 0;
    logs.Clear();
    sensors.Destroy();
    vis_logs.Init(this);
    action_manager.Clear(false);
}

// FUNCTION: GAME 0x507d10
void C_entity::unknown_507d10()
{
    Do_Crouched(false);
    PoseNullRotate();
    blob_log.Clear();
}

// FUNCTION: GAME 0x507d30
void C_entity::GameDone()
{
    action_manager.Clear(false);
    blocked_cons.clear();
    fight_modes.Destroy();
    sensors.Destroy();
    C_human::GameDone();
    C_program::Done();
    act_mission->GetGame()->using_object.DelObject(&using_object);
}

// A byte of 1, which LoadData skips, then the script (PS2's the same)
// FUNCTION: GAME 0x507dd0
bool C_entity::SaveData(C_chunk *chunk)
{
    if (!C_human::SaveData(chunk))
        return false;
    uchar unknown = 1;
    chunk->Write(&unknown, sizeof(unknown));
    return C_program::SaveSourceCode(chunk);
}

// FUNCTION: GAME 0x507e20
bool C_entity::LoadData(C_chunk *chunk)
{
    if (!C_human::LoadData(chunk))
        return false;
    uchar unknown;
    chunk->Read(&unknown, sizeof(unknown));
    return LoadSourceCode(chunk);
}

// FUNCTION: GAME 0x507ec0
bool C_entity::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    return C_human::Collision(act, v1, v2, v3, f, frm);
}

// What hits the entity is told to it by the event, and the police's action it takes part in is told of the hitter
// FUNCTION: GAME 0x507ed0
bool C_entity::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act, uint u,
    I3D_frame *frm)
{
    ghost.Reset();
    C_human::Hit(type, v1, v2, v3, f, act, u, frm);
    float damage = f;
    if (act) {
        switch (act->type) {
        case ACTOR_PLAYER:
        case ACTOR_ENTITY: {
            ai_character_log *log = logs.GetLog(act);
            if (log && !log->relation)
                return true;
            Event(act, ENTITY_EVENT_ATTACKED, &damage);
            if (unknown_f4c == 2) {
                int number = unknown_f54;
                ai_police_action *action = AIManager.police.MamCisloDejAkci(number);
                if (action && action->suspect == act) {
                    AIManager.police.PanoveKokotPremistujePrdel(act, NULL, true);
                    C_actor *target = action->suspect;
                    AIManager.police.PlukovnikuRadsiHoSejmemNebudemSeSrat(target);
                    return true;
                }
            }
            break;
        }
        case ACTOR_CAR: {
            if (car == (C_car *)act)
                return true;
            C_human *owner = ((C_car *)act)->GetOwner(0);
            if (!owner || owner == this)
                return true;
            switch (owner->type) {
            case ACTOR_PLAYER:
                if (!unknown_f4c)
                    return true;
                break;
            case ACTOR_ENTITY:
                if (!unknown_f4c && !((C_entity *)owner)->unknown_f4c)
                    return true;
                if ((C_car *)act == car)
                    return true;
                break;
            }
            Event(owner, ENTITY_EVENT_ATTACKED, &damage);
            if (unknown_f4c == 2) {
                int number = unknown_f54;
                ai_police_action *action = AIManager.police.MamCisloDejAkci(number);
                if (action && action->suspect == owner) {
                    AIManager.police.PanoveKokotPremistujePrdel(owner, NULL, true);
                    if (f > 27.3f) {
                        AIManager.police.PlukovnikuRadsiHoZatknemNebudemSeSrat(owner);
                        return true;
                    }
                }
            }
            break;
        }
        case ACTOR_HUMAN:
        case ACTOR_DON_OCAS:
            goto hit_event;
        default:
        hit_event:
            Event(act, ENTITY_EVENT_ATTACKED, &damage);
            break;
        }
    }
    return true;
}

// FUNCTION: GAME 0x5080e0
void C_entity::cbHitInfo(int type, float f, C_actor *act)
{
    float damage = f;
    ai_character_log *log = logs.GetLog(act);
    if (log) {
        switch (log->relation) {
        case LOGREL_ENEMY:
            Event(act, ENTITY_EVENT_HIT_ENEMY, &damage);
            if (f > 25.0f)
                talkman.Say(12, 0, 0, 1000, 0, 30, 70);
            break;
        }
    }
}

// The senses' frame of the entity's AI (the name is ours): what it remembers of the characters, what it sees, what it
// hears. No PS2 counterpart (PS2's AI doesn't tick the visual logs); written out at each of its 17 sites the code
// there is the same, but VC6 gives AI other registers throughout
static inline void SensesTick(C_entity *e)
{
    e->logs.Tick();
    e->vis_logs.Tick();
    act_mission->GetGame()->sound_arena.GetSounds(e);
}

// The entity's AI (PS2 name) by its state, ai_state, and its substate, unknown_f44: the senses, the script, the jobs,
// the fights' parties, StateSwitcher (the states' names aren't known). The states' cases are in the order of the
// original's jump table's blocks, which PS2's code has too: 0, 3, 4, 2, then the police's 6, whose own substates
// have 1 before 0 and 5 before 4. A case that ends goes to the one StateSwitcher at the end (VC6 copies it into the
// cases' unconditional exits; the police's cases return without it).
// Open: the substates 5, 6 and 7 of state 3 are three blocks in the original and on PS2 (in the order 6, 7, 5, their
// own ranges and kinds: 6.0f and 4, 5.0f and 0xc, 5.0f and 0x14), one merged block here: written as three cases the
// calls match, but VC6 cross-jumps their NewFire and NewCrouchFight tails (the original's into 8's NewFire and 6's
// NewCrouchFight) only between byte-identical copies, and ours differ in registers (the original keeps the job in
// ebp and its function-wide zero in edi from the start). TickScales' second and third ticks (jp_ai_entity.h) are
// inlined here and called in the original. The original copies the range of a fight or a search through the FPU
// (fld; fstp), ours with integer moves; the head's direction comes from two temporaries in the original, one here.
// FUNCTION: GAME 0x508150
void C_entity::AI(uint time)
{
    if (!alive)
        return;
    // The head's direction and place, from the head's frame or else the entity's own
    unknown_11b4 = unknown_11cc ? unknown_11cc->GetWorldDir() : S_vector(0.0f, 0.0f, 1.0f);
    I3D_frame *head = unknown_11cc;
    if (!head)
        head = frame;
    unknown_11c0 = head->GetWorldPos();
    if (ai_state >= ENTITY_STATE_10000)
        Do_Breath();
    if (ai_state >= ENTITY_STATE_666)
        return;
    C_human::AI(time);
    talkman.NewFrame();
    TickGhost(act_mission->GetGame()->game_time);
    TickScales(time);
    ai_character_log *log;
    ai_action *job;
    ai_action *new_job;
    ai_police_action *act;
    ai_fight_followship *party;
    uint index;
    switch (ai_state)
    {
    case 0:
        switch (unknown_f44)
        {
        case 0:
            SensesTick(this);
            CallProcess(time);
            scriptTick(time);
            ScriptSwitch();
            break;
        case 1:
            SensesTick(this);
            if (script_flags & ESCRIPTF_JOB_DONE)
            {
                CallProcess(time);
                scriptTick(time);
                if (script_flags & ESCRIPTF_JOB_RUNNING)
                {
                    actionsTick(time);
                    talkman.Tick();
                }
            }
            else
            {
                actionsTick(time);
                talkman.Tick();
            }
            ScriptSwitch();
            break;
        case 2:
            CallProcess(time);
            return;
        }
        break;
    case 3:
        if (IsReady())
            BewareCrossFire(act_mission->GetGame()->game_time);
        if (!unknown_1280)
        {
            SensesTick(this);
            if (script_flags & ESCRIPTF_JOB_DONE)
            {
                CallProcess(time);
                scriptTick(time);
                if (script_flags & ESCRIPTF_JOB_RUNNING)
                {
                    actionsTick(time);
                    talkman.Tick();
                }
            }
            else
            {
                actionsTick(time);
                talkman.Tick();
            }
            job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_HOSTILECOVERAGE)
                break;
            action_manager.NewJob(action_manager.NewHostileCoverage(this, 0xfa0, NULL, 0));
            break;
        }
        switch (unknown_f44)
        {
        case 0:
            SensesTick(this);
            WeaponChoose();
            if (script_flags & ESCRIPTF_JOB_DONE)
            {
                CallProcess(time);
                scriptTick(time);
                if (script_flags & ESCRIPTF_JOB_RUNNING)
                {
                    actionsTick(time);
                    talkman.Tick();
                }
            }
            else
            {
                actionsTick(time);
                talkman.Tick();
            }
            if (unknown_1280 != unknown_1284)
            {
                if (unknown_1284)
                    AIManager.fight.LeaveParty(this, unknown_1284);
                AIManager.fight.JoinParty(this, unknown_1280);
                unknown_1284 = unknown_1280;
            }
            unknown_1288 = act_mission->GetGame()->game_time;
            if (car)
            {
                job = action_manager.GetBaseJob();
                if (!(job && job->type == AIACTION_FIRE &&
                        ((ai_fire_params *)job->params)->target == unknown_1280))
                    action_manager.NewJob(action_manager.NewFire(unknown_1280, -1.0f, (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? 2 : 0, 0));
                break;
            }
            log = logs.GetLog(unknown_1280);
            if (!log)
                break;
            float info[4];
            info[0] = log->anger;
            info[1] = log->fear;
            info[2] = log->ohrozeni;
            info[3] = character.GetInteligence();
            fight_modes.SetEnemy(log->character);
            fight_modes.Tick(info);
            fight_modes.Select();
            break;
        case 5:
        case 6:
        case 7:
            SensesTick(this);
            WeaponChoose();
            if (script_flags & ESCRIPTF_JOB_DONE)
            {
                CallProcess(time);
                scriptTick(time);
                if (script_flags & ESCRIPTF_JOB_RUNNING)
                {
                    actionsTick(time);
                    talkman.Tick();
                }
            }
            else
            {
                actionsTick(time);
                talkman.Tick();
            }
            if (unknown_1280 != unknown_1284)
            {
                if (unknown_1284)
                    AIManager.fight.LeaveParty(this, unknown_1284);
                AIManager.fight.JoinParty(this, unknown_1280);
                unknown_1284 = unknown_1280;
            }
            unknown_1288 = act_mission->GetGame()->game_time;
            job = action_manager.GetBaseJob();
            if (car)
            {
                if (!(job && job->type == AIACTION_FIRE &&
                        ((ai_fire_params *)job->params)->target == unknown_1280))
                    action_manager.NewJob(action_manager.NewFire(unknown_1280, -1.0f, (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? 2 : 0, 0));
                break;
            }
            fight_modes.ForceMode(1, unknown_1280);
            if (job && job->type == AIACTION_CROUCHFIGHT &&
                ((ai_crouchfight_params *)job->params)->unknown_38 == unknown_1280)
                break;
            {
                float range = unknown_f5c > 0.0f ? unknown_f5c : (unknown_f44 == 6 ? 6.0f : 5.0f);
                uint kind = unknown_f44 == 5 ? 0x14 : unknown_f44 == 6 ? 4 : 0xc;
                action_manager.NewJob(action_manager.NewCrouchFight(unknown_1280, this, range, kind, 0));
            }
            break;
        case 8:
            SensesTick(this);
            WeaponChoose();
            if (script_flags & ESCRIPTF_JOB_DONE)
            {
                CallProcess(time);
                scriptTick(time);
                if (script_flags & ESCRIPTF_JOB_RUNNING)
                {
                    actionsTick(time);
                    talkman.Tick();
                }
            }
            else
            {
                actionsTick(time);
                talkman.Tick();
            }
            if (unknown_1280 != unknown_1284)
            {
                if (!unknown_1284)
                {
                    AIManager.fight.JoinParty(this, unknown_1280);
                    unknown_1284 = unknown_1280;
                }
                else
                {
                    party = AIManager.fight.GetParty(this, unknown_1284, &index);
                    if (party && party->type != FIGHTPARTY_IN_CAR)
                    {
                        AIManager.fight.LeaveParty(this, unknown_1284);
                        AIManager.fight.JoinParty(this, unknown_1280);
                        unknown_1284 = unknown_1280;
                    }
                }
            }
            unknown_1288 = act_mission->GetGame()->game_time;
            party = AIManager.fight.GetParty(this, unknown_1280, &index);
            if (!party || !party->car)
                break;
            job = action_manager.GetBaseJob();
            switch ((int)unknown_f5c)
            {
            case 1:
                if (job && job->type == AIACTION_MOVETOCAR)
                {
                    ai_movetocar_params *p = (ai_movetocar_params *)job->params;
                    if (p->car == party->car && p->unknown_14 == (int)index)
                        break;
                }
                action_manager.NewJob(action_manager.NewMoveToCar(party->car, 100.0f, 0.3f, index, 1, 3, NULL, 0));
                break;
            case 2:
                log = logs.GetLog(unknown_1280);
                if (!log)
                    break;
                float info[4];
                info[0] = log->anger;
                info[1] = log->fear;
                info[2] = log->ohrozeni;
                info[3] = character.GetInteligence();
                fight_modes.SetEnemy(log->character);
                fight_modes.Tick(info);
                fight_modes.Select();
                break;
            case 3:
                if (job && job->type == AIACTION_CROUCHFIGHT &&
                    ((ai_crouchfight_params *)job->params)->unknown_38 == unknown_1280)
                    break;
                action_manager.NewJob(action_manager.NewCrouchFight(unknown_1280, this, 5.0f, 0x14, 0));
                break;
            case 4:
                if (job && job->type == AIACTION_MOVETOCAR)
                {
                    ai_movetocar_params *p = (ai_movetocar_params *)job->params;
                    if (p->car == party->car && p->unknown_14 == (int)index)
                        break;
                }
                action_manager.NewJob(action_manager.NewMoveToCar(party->car, 100.0f, 0.3f, index, 1, 3, NULL, 0));
                break;
            case 5:
                if (!IsReady())
                    break;
                if (using_car == party->car || car == party->car)
                    break;
                Use_Actor(party->car, 1, index, 0);
                break;
            case 6:
                if (!IsReady())
                    break;
                {
                    C_car *my_car = (C_car *)car;
                    if (!my_car || my_car->type != ACTOR_CAR || !(my_car->GetSpeed() < 0.5f))
                        break;
                    log = logs.GetLog(unknown_1284);
                    if (log)
                        log->provocation += 20.0f;
                    Use_Actor(my_car, 2, 0, 0);
                }
                break;
            case 7:
                Do_Breath();
                break;
            case 8:
                if (job && job->type == AIACTION_FIRE &&
                    ((ai_fire_params *)job->params)->target == unknown_1280)
                    break;
                action_manager.NewJob(action_manager.NewFire(unknown_1280, -1.0f, (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? 2 : 0, 0));
                break;
            case 9:
                if (job && job->type == AIACTION_CARSTOP)
                {
                    ai_car_params *p = (ai_car_params *)job->params;
                    if (p->car == party->car)
                    {
                        S_vector d = p->pos - party->unknown_c;
                        if (d.x * d.x + d.y * d.y + d.z * d.z < 0.1f)
                            break;
                    }
                }
                action_manager.NewJob(action_manager.NewCarStop(this, party->car, 3, party->unknown_c, 0));
                break;
            case 10:
                if (job && job->type == AIACTION_CARAIM)
                {
                    ai_car_params *p = (ai_car_params *)job->params;
                    if (p->car == party->car)
                    {
                        S_vector d = p->pos - party->unknown_c;
                        if (d.x * d.x + d.y * d.y + d.z * d.z < 0.1f)
                            break;
                    }
                }
                action_manager.NewJob(action_manager.NewCarAim(this, party->car, 3, party->unknown_c, 0));
                break;
            }
            break;
        }
        break;
    case 4:
        SensesTick(this);
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            CallProcess(time);
            scriptTick(time);
            if (script_flags & ESCRIPTF_JOB_RUNNING)
            {
                actionsTick(time);
                talkman.Tick();
            }
        }
        else
            actionsTick(time);
        job = action_manager.GetBaseJob();
        switch (unknown_f44)
        {
        case 0:
            talkman.Say(10, 10000, 5000, 4000, 0, 75, 0);
            if (unknown_127c)
            {
                if (!(job && job->type == AIACTION_RUNAWAYDIST &&
                        unknown_127c == ((ai_runawaydist_params *)job->params)->actor))
                    action_manager.NewJob(
                        action_manager.NewRunawayDist(unknown_127c, unknown_f5c, 0, 3000, 3, NULL, 0));
            }
            break;
        case 1:
            talkman.Say(11, 5000, 5000, 1000, 0, 60, 0);
            if (unknown_127c)
            {
                job = action_manager.GetBaseJob();
                if (!(job && job->type == AIACTION_FREEZE))
                    action_manager.NewJob(action_manager.NewFreeze(rnd(15000) + 20000, rnd(3), 0));
            }
            break;
        }
        talkman.Tick();
        break;
    case 2:
        SensesTick(this);
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            CallProcess(time);
            scriptTick(time);
            if (script_flags & ESCRIPTF_JOB_RUNNING)
            {
                actionsTick(time);
                talkman.Tick();
            }
        }
        else
        {
            actionsTick(time);
            talkman.Tick();
        }
        switch (unknown_f44)
        {
        case 0:
            job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_SEARCH)
                break;
            {
                float range = unknown_f5c > 0.0f ? unknown_f5c : 100.0f;
                action_manager.NewJob(action_manager.NewSearch(this, range, 3, 0));
            }
            break;
        case 2:
            job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_HOSTILECOVERAGE)
                break;
            action_manager.NewJob(action_manager.NewHostileCoverage(this, 0xfa0, NULL, 0));
            break;
        }
        break;
    case 6:
        // The police's states: the jobs of the notice board's actions
        switch (unknown_f44)
        {
        case 1:
            actionsTick(time);
            talkman.Tick();
            return;
        case 0:
            if (!car)
                Do_Breath();
            return;
        case 2:
            SensesTick(this);
            WeaponChoose();
            actionsTick(time);
            talkman.Tick();
            act = AIManager.police.MamCisloDejAkci(unknown_f54);
            if (!act)
            {
                action_manager.Clear(false);
                unknown_f44 = 0;
                ai_state_flags |= AISTATEF_DISMISSED;
                return;
            }
            log = logs.GetLog(act->suspect);
            if (log)
            {
                C_car *other = act->suspect->GetCar();
                if ((!other && act->on_foot) || other == act->suspect_car)
                {
                    float info[4];
                    info[0] = log->anger;
                    info[1] = log->fear;
                    info[2] = log->ohrozeni;
                    info[3] = character.GetInteligence();
                    fight_modes.SetEnemy(log->character);
                    fight_modes.Tick(info);
                    fight_modes.Select();
                    return;
                }
                job = action_manager.GetBaseJob();
                if (job && job->type == AIACTION_NORMALFIGHT)
                    return;
                if (WeaponIsArmed())
                    new_job = action_manager.NewNormalFight(log->character, this, 4.0f, 3, 0);
                else
                    new_job = action_manager.NewNormalFight(log->character, this, 1.5f, 3, 0);
                action_manager.NewJob(new_job);
                action_manager.AddModifier(action_manager.NewCarJump(1, new_job->uid));
                return;
            }
            if (!car)
                Do_Breath();
            return;
        case 3:
            SensesTick(this);
            WeaponChoose();
            actionsTick(time);
            talkman.Tick();
            job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_FIRE)
                return;
            act = AIManager.police.CoVlastneRobimPlukovniku(this);
            if (!act)
            {
                action_manager.Clear(false);
                unknown_f44 = 0;
                ai_state_flags |= AISTATEF_DISMISSED;
                return;
            }
            action_manager.NewJob(action_manager.NewFire(act->suspect, -1.0f, (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? 2 : 0, 0));
            return;
        case 5:
            SensesTick(this);
            if (!IsReady())
                return;
            if (!car)
            {
                act = AIManager.police.CoVlastneRobimPlukovniku(this);
                if (!act)
                {
                    action_manager.Clear(false);
                    unknown_f44 = 0;
                    ai_state_flags |= AISTATEF_DISMISSED;
                    return;
                }
                switch (act->state)
                {
                case 0:
                case 1:
                    unknown_f44 = 2;
                    unknown_f54 = act->id;
                    return;
                case 2:
                case 3:
                    SpawnPolice(act->suspect, 7, 1, 0.0f, act->id);
                    return;
                case 4:
                case 5:
                    SpawnPolice(act->suspect, 7, 0, 0.0f, act->id);
                    return;
                case 7:
                    unknown_f44 = 8;
                    return;
                }
                return;
            }
            actionsTick(time);
            talkman.Tick();
            job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_UNLINK)
                return;
            action_manager.NewJob(action_manager.NewUnLink(0, 0));
            return;
        case 4:
            SensesTick(this);
            Do_Crouched(false);
            if (!IsReady())
                return;
            act = AIManager.police.MamCisloDejAkci(unknown_f54);
            if (!act)
            {
                action_manager.Clear(false);
                unknown_f44 = 0;
                ai_state_flags |= AISTATEF_DISMISSED;
                return;
            }
            if (act->state == 1 || act->state == 5 || act->state == 3 || act->state == 7)
            {
                act->ZbavSeAutaSmrdi(false);
                return;
            }
            if (!act->car)
                act->TakZnovuDoToho();
            if (car)
            {
                if (act->car->GetOwner(act->KolikatejSemSefe(this)) != this && car == act->car)
                {
                    Do_ClimbInCarLR();
                    return;
                }
                unknown_f44 = act->state != 0 ? 6 : 3;
                action_manager.Clear(false);
                return;
            }
            actionsTick(time);
            talkman.Tick();
            job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_MOVETOCAR)
            {
                if (!(((ai_movetocar_params *)job->params)->flags & MOVETOCARF_GIVE_UP))
                    return;
                act->ZbavSeAutaSmrdi(false);
                return;
            }
            {
                int seat = act->KolikatejSemSefe(this);
                bool odd = seat & 1;
                if (odd && (act->flags & POLICEACT_F_20) || !odd && (act->flags & POLICEACT_F_40))
                {
                    if (odd)
                        act->flags &= ~POLICEACT_F_20;
                    else
                        act->flags &= ~POLICEACT_F_40;
                    int first = seat;
                    if (!Can_EnterToCar(act->car, seat, false))
                    {
                        if (seat & 1)
                        {
                            seat--;
                            act->flags |= POLICEACT_F_8;
                        }
                        else
                        {
                            seat++;
                            act->flags |= POLICEACT_F_10;
                        }
                        if (!(seat <= act->car->seats.size() && Can_EnterToCar(act->car, seat, false)))
                        {
                            act->flags &= ~(POLICEACT_F_8 | POLICEACT_F_10);
                            seat = first;
                        }
                    }
                }
                else if (odd && (act->flags & POLICEACT_F_8))
                    seat--;
                else if (!odd && (act->flags & POLICEACT_F_10))
                    seat++;
                S_vector place, place_dir;
                if (act->car->GetPlacementFromTCK1(seat, place, place_dir, false))
                {
                    S_vector pos = frame->GetWorldPos();
                    float dx = pos.x - place.x;
                    float dz = pos.z - place.z;
                    if (dx * dx + dz * dz < 0.5f)
                    {
                        if (!(act->car->GetSpeed() < 0.5f))
                            return;
                        C_human *owner = act->car->GetOwner(seat);
                        if (owner)
                        {
                            job = action_manager.GetBaseJob();
                            if (job && job->type == AIACTION_KICKDRIVER)
                                return;
                            action_manager.NewJob(action_manager.NewKickDriver(
                                act->car->GetOwner(seat), 2.0f, 0.5f, 3, NULL, 0));
                            return;
                        }
                        Use_Actor(act->car, 1, seat, 0);
                        return;
                    }
                }
                new_job = action_manager.NewMoveToCar(act->car, 100.0f, 0.3f, seat, 3, 3, NULL, 0);
                ai_action *car_jump = action_manager.NewCarJump(1, new_job->uid);
                action_manager.NewJob(new_job);
                action_manager.AddModifier(car_jump);
            }
            return;
        case 6:
            SensesTick(this);
            return;
        case 7:
            SensesTick(this);
            actionsTick(time);
            talkman.Tick();
            if (!action_manager.GetBaseJob())
                Event(this, ENTITY_EVENT_POLICE_NOCAR, NULL);
            return;
        case 8:
            SensesTick(this);
            if (!IsReady())
                return;
            Do_Crouched(false);
            act = AIManager.police.MamCisloDejAkci(unknown_f54);
            if (!act)
            {
                action_manager.Clear(false);
                Event(this, ENTITY_EVENT_POLICE_LEAVE, NULL);
                return;
            }
            if (!act->car)
            {
                action_manager.Clear(false);
                Event(this, ENTITY_EVENT_POLICE_LEAVE, NULL);
                return;
            }
            if (act_mission->GetGame()->shvestky.JakPicusNaTomJest(act->suspect))
            {
                uint now = act_mission->GetGame()->game_time;
                if (now - act->last_seen < 400)
                {
                    log = logs.GetLog(act->suspect);
                    if (log)
                    {
                        if (now - log->seen_time < 5000)
                            act->flags |= POLICEACT_F_2;
                        if (now - log->heard_time < 5000)
                            act->flags |= POLICEACT_F_2;
                    }
                }
            }
            if (car)
            {
                if (act->car->GetOwner(act->KolikatejSemSefe(this)) != this && car == act->car)
                {
                    Do_ClimbInCarLR();
                    return;
                }
                if (act->state == 7)
                {
                    if (act->car->GetOwner(act->KolikatejSemSefe(this)) != this)
                    {
                        if (!(act->car->GetSpeed() < 0.5f))
                            return;
                        Use_Actor(act->car, 2, 0, 0);
                        return;
                    }
                    ai_state_flags |= AISTATEF_DISMISSED;
                    return;
                }
                if (act->state == 0)
                {
                    job = action_manager.GetBaseJob();
                    if (!(job && job->type == AIACTION_FIRE))
                        action_manager.NewJob(
                            action_manager.NewFire(act->suspect, 10.0f, (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? 2 : 0, 0));
                }
                actionsTick(time);
                talkman.Tick();
                return;
            }
            {
                bool kicking = false;
                int seat = act->KolikatejSemSefe(this);
                bool odd = seat & 1;
                if (odd && (act->flags & POLICEACT_F_20) || !odd && (act->flags & POLICEACT_F_40))
                {
                    if (odd)
                        act->flags &= ~POLICEACT_F_20;
                    else
                        act->flags &= ~POLICEACT_F_40;
                    int first = seat;
                    if (!Can_EnterToCar(act->car, seat, false))
                    {
                        if (seat & 1)
                        {
                            seat--;
                            act->flags |= POLICEACT_F_8;
                        }
                        else
                        {
                            seat++;
                            act->flags |= POLICEACT_F_10;
                        }
                        if (!(seat <= act->car->seats.size() && Can_EnterToCar(act->car, seat, false)))
                        {
                            act->flags &= ~(POLICEACT_F_8 | POLICEACT_F_10);
                            seat = first;
                        }
                    }
                }
                else if (odd && (act->flags & POLICEACT_F_8))
                    seat--;
                else if (!odd && (act->flags & POLICEACT_F_10))
                    seat++;
                S_vector place, place_dir;
                if (act->car->GetPlacementFromTCK1(seat, place, place_dir, false))
                {
                    if (act->car->GetSpeed() < 0.5f)
                    {
                        S_vector d = frame->GetWorldPos() - place;
                        float y = (d.y > -0.5f && d.y < 0.5f) ? 0.0f : d.y;
                        if (d.x * d.x + y * y + d.z * d.z < 0.5f)
                        {
                            if (act->car->GetOwner(seat))
                            {
                                kicking = true;
                                job = action_manager.GetBaseJob();
                                if (!(job && job->type == AIACTION_KICKDRIVER &&
                                        ((ai_kickdriver_params *)job->params)->human == act->car->GetOwner(seat)))
                                    action_manager.NewJob(action_manager.NewKickDriver(
                                        act->car->GetOwner(seat), 2.0f, 0.5f, 3, NULL, 0));
                            }
                            else
                            {
                                Use_Actor(act->car, 1, seat, 0);
                                return;
                            }
                        }
                    }
                    job = action_manager.GetBaseJob();
                    if (job && job->type == AIACTION_MOVETOCAR)
                    {
                        ai_movetocar_params *p = (ai_movetocar_params *)job->params;
                        if (p->unknown_14 == seat && p->car == act->car)
                        {
                            if (p->flags & MOVETOCARF_GIVE_UP)
                            {
                                act->ZbavSeAutaSmrdi(false);
                                return;
                            }
                        }
                        else
                            action_manager.NewJob(
                                action_manager.NewMoveToCar(act->car, 250.0f, 0.3f, seat, 2, 3, NULL, 0));
                    }
                    else if (!(job && job->type == AIACTION_KICKDRIVER && kicking))
                        action_manager.NewJob(action_manager.NewMoveToCar(act->car, 250.0f, 0.3f, seat, 2, 3, NULL, 0));
                }
                else
                {
                    Event(this, ENTITY_EVENT_POLICE_LEAVE, NULL);
                    return;
                }
            }
            actionsTick(time);
            talkman.Tick();
            return;
        case 9:
            SensesTick(this);
            if (!IsReady())
                return;
            Do_Crouched(false);
            act = AIManager.police.MamCisloDejAkci(unknown_f54);
            {
                uint now = act_mission->GetGame()->game_time;
                log = logs.GetLog(act->suspect);
                if (log && now - log->seen_time < 3000 && now - act->last_seen < 3000)
                {
                    switch (act->state)
                    {
                    case 0:
                    case 1:
                        Event(this, ENTITY_EVENT_POLICE_KILL, NULL);
                        return;
                    case 4:
                    case 5:
                        Event(this, ENTITY_EVENT_POLICE_ARREST, NULL);
                        return;
                    }
                    return;
                }
            }
            if (!action_manager.GetBaseJob())
            {
                action_manager.Clear(false);
                Event(this, ENTITY_EVENT_POLICE_LEAVE, NULL);
                return;
            }
            actionsTick(time);
            talkman.Tick();
            return;
        default:
            SensesTick(this);
            if (script_flags & ESCRIPTF_JOB_DONE)
            {
                CallProcess(time);
                if (script_flags & ESCRIPTF_JOB_RUNNING)
                {
                    actionsTick(time);
                    talkman.Tick();
                }
            }
            else
            {
                actionsTick(time);
                talkman.Tick();
            }
            if (!action_manager.GetJob())
                Event(this, ENTITY_EVENT_POLICE_NOCAR, NULL);
            break;
        }
        break;
    }
    StateSwitcher();
}

// Three floats the normal fight compares with (the names are ours; not folded, so the file's static consts)
// GLOBAL: GAME 0x625140
static const float unknown_625140 = -1.4f;
// GLOBAL: GAME 0x625144
static const float unknown_625144 = 0.9848f;
// GLOBAL: GAME 0x625148
static const float unknown_625148 = -0.96f;

// What the police's chase compares the squared distance with (the name is ours: 3.5 squared)
// GLOBAL: GAME 0x62513c
static const float unknown_62513c = 12.25f;

// The eight directions a strafing human tries in turn from the one facing the danger, as Go_*'s numbers
// (STRAFEDIR_*; the name is ours)
// GLOBAL: GAME 0x624f98
static const uint StrafeDirs[8] = {2, 6, 3, 5, 1, 7, 0, 4};

// What the corner fight weighs in each of its five moves (PS2 name; the rows are the moves 0, 1, 2, 3 and 9): the
// enemy's log's anger and fear, the time since the last job and since the enemy was last met, the fight mode's hit
// chance, the enemy's nearness, the weapon's readiness and, for the move done last, the time since the state changed
// GLOBAL: GAME 0x624fb8
static const float CORNERFIGHT_TABLE[5][8] = {
    {1.0f, 0.8f, 0.7f, 0.0f, 0.65f, 1.0f, 0.0f, 0.25f},
    {0.9f, 1.0f, 0.85f, 0.05f, 0.75f, 0.9f, 0.0f, 0.5f},
    {0.7f, 0.7f, 1.0f, 1.0f, 0.2f, 0.5f, 1.0f, 1.5f},
    {0.7f, 1.0f, 0.35f, 0.75f, 0.7f, 0.45f, 2.1f, 1.0f},
    {0.85f, 0.75f, 0.7f, 0.9f, 0.92f, 1.0f, 0.0f, 1.0f},
};

// One job's tick (PS2 actionTick, whose second half PS2 split off as actionTick_2): the result is what the caller does
// with the job (0 goes on, 1 ended, 2 and 3 the other ends); flags is the caller's flag word (bit 2 skips the IsReady
// test, bit 0 is the job's, which the cases clear where they hand over)
// FUNCTION: GAME 0x50a2c0
uint C_entity::actionTick(ai_action *action, uint time, uint unknown, uint *flags)
{
    // The function-scope S_vectors, in the order the prologue constructs them (frame offsets 0x14, 0x38, 0x2c, 0x20,
    // 0x84, 0x6c; the names are by their role in the cases)
    S_vector pos;           // 0x14, the entity's own position
    S_vector other;         // 0x38
    S_vector v_2c;          // 0x2c
    S_vector diff;          // 0x20
    S_vector v_84;          // 0x84
    S_vector v_6c;          // 0x6c
    // The function-scope scalars, by their frame offsets
    bool visible_ok;        // 0x46
    bool b_47;              // 0x47
    bool rerouted = false;  // 0x48, set where a path was thrown away, which the way finder is told
    bool b_4d;              // 0x4d
    bool b_4e;              // 0x4e
    bool can_fire;          // 0x4f
    bool b_6b;              // 0x6b

    if (!(*flags & 4) && !IsReady())
        return 3;

    switch (action->type)
    {
    case AIACTION_MOVE:
    {
        ai_move_params *move = (ai_move_params *)action->params;
        if (GetCar())
        {
            action_manager.DeriveJob(action_manager.NewUnLink(0, 0));
            return 3;
        }
        if (action->unknown_10 && move->path && !move->path->IsBlocked() && !move->path->IsFailed())
        {
            pos = GetFrame()->GetWorldPos();
            if (move->flags & MOVEF_STOP_NEAR)
            {
                diff = move->pos - pos;
                if (diff.y < 2.0f && diff.y > -2.0f)
                    diff.y = 0.0f;
                float radius = move->dist;
                if (diff.Square() < radius * radius)
                    return 1;
            }
            Do_Crouched(false);
            move->path->Tick(time, this, move->flags & MOVEF_RUN, true);
            move->path->Update(this);
            if (move->path->GetState() == 4)
                return 3;
            if (move->path->special)
            {
                other = move->path->special->pos - pos;
                other.y = 0.0f;
                // The point read once for its radius, actor and name (the original keeps it across the Square call);
                // the store goes through the path again
                check_seg_special_1 *special = move->path->special;
                float radius = special->radius;
                if (other.Square() < radius * radius)
                {
                    if (!special->actor)
                        move->path->special->actor = act_mission->FindActorByName(special->name);
                    move->path->special = 0;
                    *flags = *flags & ~1;
                    return 3;
                }
            }
        }
        else
        {
            if (move->path && move->path->IsBlocked())
            {
                if (move->path->HasBlockedCon())
                    AddBlockedCon(&move->path->blocked);
                rerouted = true;
                move->path->Destroy();
                delete move->path;
                move->path = 0;
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
            }
            if (move->path && move->path->IsFailed())
            {
                rerouted = true;
                move->path->Destroy();
                delete move->path;
                move->path = 0;
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
            }
            switch (move->mode)
            {
            case 2:
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.FindWayRUNAWAY_V1(move->pos, pos, move->dist, move->unknown_10, rerouted);
                break;
            case 1:
                // pos isn't updated here (PS2 neither): the way finder gets the one from before
                AIManager.wayfind.FindWayCORNERNEAR(pos, move->pos, move->unknown_10, 0, rerouted);
                move->path = AIManager.wayfind.GetOptimalPath();
                break;
            case 0:
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.FindWaySHORTEST(pos, move->pos, move->unknown_10, rerouted);
                AIManager.wayfind.ClearBlockedCons();
                move->path = AIManager.wayfind.GetOptimalPath();
                break;
            }
            if (move->path)
            {
                move->path->GetNextNormalWaypoint(GetFrame()->GetWorldPos(), false);
                move->path->Tick(time, this, move->flags & MOVEF_RUN, true);
                move->path->Update(this);
                if (move->path->GetState() == 4)
                    return 3;
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
            }
            else
            {
                action_manager.DeriveJob(
                    action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2000, 0, 0));
                return 3;
            }
        }
        if (!move->path)
            return 3;
        if (move->path->GetState() == 0)
            return 1;
        *flags = *flags & ~1;
        return 3;
    }

    case AIACTION_FOLLOW:
    {
        ai_follow_params *follow = (ai_follow_params *)action->params;
        if (!follow->target->GetAlive())
        {
            AIManager.follow.DelFollower(follow->target);
            return 1;
        }
        if (follow->flags & FOLLOWF_LINK)
        {
            if (follow->flags & FOLLOWF_RETURN)
            {
                diff = follow->target->GetFrame()->GetWorldPos() - GetFrame()->GetWorldPos();
                float radius = follow->dist;
                if (diff.Square() < radius * radius)
                {
                    AIManager.follow.DelFollower(follow->target);
                    return 1;
                }
            }
            if (follow->target->GetType() == ACTOR_PLAYER || follow->target->GetType() == ACTOR_ENTITY)
            {
                if (follow->flags & FOLLOWF_SAME_CAR)
                {
                    if (GetCar() == follow->target->GetCar())
                    {
                        AIManager.follow.DelFollower(follow->target);
                        return 1;
                    }
                    if (!GetCar())
                        GetLogs()->LooseDistant();
                }
                if (!GetCar() && follow->target->GetCar() && !AIManager.follow.mustLeave(this) &&
                    AIManager.follow.CanFolloshipFollow(follow->target))
                {
                    if (follow->flags & FOLLOWF_RETURN)
                    {
                        action_manager.DeriveJob(
                            action_manager.NewFollowLink(follow->target, follow->mode, 9, follow->dist, 0, 0));
                        return 3;
                    }
                    action_manager.DeriveJob(action_manager.NewFollowLink(follow->target, follow->mode, 1, 0.0f, 0, 0));
                    return 3;
                }
                // Two tests with a body each (PS2 has both; VC6 merges the bodies)
                if (GetCar() && AIManager.follow.mustLeave(this))
                {
                    *flags = *flags & ~1;
                    action_manager.DeriveJob(action_manager.NewUnLink(0, 0));
                    return 3;
                }
                if (GetCar() && GetCar() != follow->target->GetCar() && !AIManager.follow.mustEnter(this))
                {
                    *flags = *flags & ~1;
                    action_manager.DeriveJob(action_manager.NewUnLink(0, 0));
                    return 3;
                }
                if (GetCar() && GetCar() == follow->target->GetCar())
                {
                    *flags = *flags & ~1;
                    return 3;
                }
            }
        }
        if ((follow->flags & FOLLOWF_CROUCH) && (follow->target->GetType() == ACTOR_PLAYER || follow->target->GetType() == ACTOR_ENTITY))
        {
            if (rnd(16) == 6)
                Do_Crouched(follow->target->crouching);
        }
        else
            Do_Crouched(false);
        if (GetCar())
        {
            *flags = *flags & ~1;
            return 2;
        }
        if (action->unknown_10 && follow->path && !follow->path->IsBlocked() && !follow->path->IsFailed())
        {
            pos = GetFrame()->GetWorldPos();
            other = follow->target->GetFrame()->GetWorldPos();
            diff = other - pos;
            // The radius's square written at each use, as PS2 has it (VC6 keeps it on the FPU stack)
            float dist_2 = diff.Square();
            bool run = 3.0f * (follow->dist * follow->dist) < dist_2;
            if (follow->flags & FOLLOWF_RUN)
                run = true;
            if ((dist_2 < follow->dist * follow->dist && GetSensors()->isVisible(follow->target)) ||
                (dist_2 < 4.0f && !GetSensors()->isVisible(follow->target)) || dist_2 < 0.36f)
            {
                if (follow->flags & FOLLOWF_RETURN)
                {
                    AIManager.follow.DelFollower(follow->target);
                    return 1;
                }
                return 2;
            }
            float dest_dist_2 = 666666.0f;
            if (follow->path->GetDestination(v_2c))
            {
                diff = v_2c - other;
                dest_dist_2 = diff.Square();
            }
            if (dest_dist_2 > follow->dist * follow->dist)
            {
                follow->path->Destroy();
                delete follow->path;
                follow->path = 0;
                AIManager.wayfind.FindWaySHORTEST(pos, other, follow->mode, false);
                follow->path = AIManager.wayfind.GetOptimalPath();
                if (!follow->path)
                {
                    action_manager.DeriveJob(
                        action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2500, 0, 0));
                    return 3;
                }
                follow->path->GetNextNormalWaypoint(pos, false);
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
            }
            follow->path->Tick(time, this, run, true);
            follow->path->Update(this);
            if (follow->path->GetState() == 4)
                return 3;
            if (follow->path->special)
            {
                // y cleared before the difference overwrites it (PS2 stores it first too)
                other.y = 0.0f;
                other = follow->path->special->pos - pos;
                check_seg_special_1 *special = follow->path->special;
                float radius = special->radius;
                if (other.Square() < radius * radius)
                {
                    if (!special->actor)
                        follow->path->special->actor = act_mission->FindActorByName(special->name);
                    follow->path->special = 0;
                    *flags = *flags & ~1;
                    return 3;
                }
            }
        }
        else
        {
            if (follow->path && follow->path->IsBlocked())
            {
                if (follow->path->HasBlockedCon())
                    AddBlockedCon(&follow->path->blocked);
                rerouted = true;
                follow->path->Destroy();
                delete follow->path;
                follow->path = 0;
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
            }
            if (follow->path && follow->path->IsFailed())
            {
                follow->path->Destroy();
                delete follow->path;
                follow->path = 0;
            }
            pos = GetFrame()->GetWorldPos();
            other = follow->target->GetFrame()->GetWorldPos();
            diff = other - pos;
            // The radius after the distance: the original keeps both on the FPU stack
            float dist_2 = diff.Square();
            float radius = follow->dist + 0.3f;
            if (dist_2 < radius * radius)
            {
                if (follow->flags & FOLLOWF_RETURN)
                {
                    AIManager.follow.DelFollower(follow->target);
                    return 1;
                }
                return 2;
            }
            AIManager.wayfind.FindWaySHORTEST(pos, other, follow->mode, rerouted);
            AIManager.wayfind.ClearBlockedCons();
            follow->path = AIManager.wayfind.GetOptimalPath();
            if (!follow->path)
            {
                action_manager.DeriveJob(
                    action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2500, 0, 0));
                return 3;
            }
            follow->path->GetNextNormalWaypoint(pos, false);
            action->unknown_10 = act_mission->GetGame()->GetGameTime();
        }
        if (follow->path->GetState())
        {
            *flags = *flags & ~1;
            return 3;
        }
        if (follow->flags & FOLLOWF_RETURN)
        {
            AIManager.follow.DelFollower(follow->target);
            return 1;
        }
        return 2;
    }

    case AIACTION_TURNTO:
    {
        ai_turnto_params *turn = (ai_turnto_params *)action->params;
        other = turn->target->GetFrame()->GetWorldPos();
        if (!HumanLookTo(this, other, unknown, true, true))
            return 2;
        *flags = *flags & ~1;
        return 3;
    }

    case AIACTION_FIRE:
    {
        ai_fire_params *fire = (ai_fire_params *)action->params;
        S_vector v_24c;
        ai_character_log *log = GetLogs()->GetLog(fire->target);
        C_car *car;
        if (GetCar() && GetCar()->GetType() == ACTOR_CAR)
            car = GetCar();
        else
            car = 0;
        if (!car)
            ClearAnimSet();
        uint seat;
        if ((script_flags & ESCRIPTF_FOLLOWPLAYER) ||
            ((uint)cur_command < instructions.size() && instructions[cur_command].command == CMD_ENTITY_ACTION_FOLLOW))
        {
            C_human *player = act_mission->GetGame()->GetPlayer();
            if (car && !player->GetCar() && car->GetOwner(0) == this)
            {
                pos = player->GetFrame()->GetWorldPos() - GetFrame()->GetWorldPos();
                if (pos.Square() < 4.0f)
                    Do_ClimbInCarLR();
                return 3;
            }
            if (player && GetCar() != player->GetCar())
            {
                action_manager.DeriveJob(action_manager.NewFollow(player, 1.0f, 3, 0x1a, 0, 0));
                AIManager.follow.AddFollower(this, player);
                return 3;
            }
        }
        WeaponChoose();
        can_fire = WeaponGetReady() > 0.9999f ? false : true;
        if (!WeaponIsArmed())
        {
            if (car)
            {
                Do_Aimed(false);
                return 3;
            }
        }
        else if (car)
        {
            // Found or not, the original asks for the count no more after the loop (PS2 jumps past `car = 0` too)
            bool found = false;
            for (seat = 0; seat < car->GetNumSeats(); seat++)
            {
                if (car->GetOwner(seat) == this)
                {
                    found = true;
                    break;
                }
            }
            if (!found)
                car = 0;
        }
        bool visible_ok = true;
        if (unknown_f4c == 2)
        {
            ai_police_action *police = AIManager.police.MamCisloDejAkci(unknown_f54);
            if (police)
            {
                C_human *tgt = fire->target;
                if (tgt->GetCar() || !police->on_foot)
                {
                    if (tgt->GetCar() != police->suspect_car)
                        visible_ok = false;
                }
            }
        }
        if (!fire->target->GetAlive())
        {
            if (car)
                PoseNullRotate();
            Do_Aimed(false);
            if (!car)
                return 1;
            car->OpenWindow(seat, false);
            return 1;
        }
        uint since;
        bool recent;
        if (log)
        {
            uint seen = log->seen_time;
            uint limit = (car ? 0x7d0 : 0) + 0x3e8;
            since = act_mission->GetGame()->GetGameTime() - seen;
            if (visible_ok && seen == 0)
                visible_ok = GetSensors()->isVisible(fire->target);
            recent = since < limit && visible_ok;
        }
        else
        {
            since = 0x7530;
            recent = false;
        }
        if (car && !can_fire)
        {
            Do_Aimed(false);
            Do_Reload();
            return 3;
        }
        if (recent)
        {
            v_2c = fire->target->GetFrame()->GetWorldPos();
            diff = v_2c - GetFrame()->GetWorldPos();
            if (car)
                car->OpenWindow(seat, true);
            // The range's square less the distance's, worked out in each branch (PS2 the same)
            float margin;
            if (fire->flags & FIREF_DIST)
                margin = fire->dist * fire->dist - diff.Square();
            else
                margin = WeaponGetMaxRange() * WeaponGetMaxRange() - diff.Square();
            I3D_frame *neck = 0;
            visible_ok = false;
            float aim_low, aim_high;
            if (fire->target->GetType() != ACTOR_PLAYER && fire->target->GetType() != ACTOR_ENTITY)
            {
                aim_low = 0.2f;
                aim_high = 0.0f;
            }
            else if (fire->target->GetCar())
            {
                if ((script_flags & ESCRIPTF_BLASTFIRE) && fire->target->GetCar()->GetType() == ACTOR_CAR)
                {
                    visible_ok = true;
                    fire->target->GetCar()->GetTankPos(v_2c);
                }
                neck = fire->target->GetFrame()->FindChildFrame("Neck", ENUMF_ALL);
            }
            else if (fire->target->crouching)
            {
                aim_low = 1.0f;
                aim_high = 0.7f;
            }
            else
            {
                aim_low = 1.7f;
                aim_high = 1.2f;
            }
            can_fire = true;
            if (car && !car->IsWindowOpen(seat))
                can_fire = false;
            bool use_v_6c = false;
            if (car)
            {
                v_6c = v_2c - GetFrame()->GetWorldPos();
                v_6c.Normalize();
                v_84 = car->GetUnknownC48();
                bool left, unused;
                if (car->GetSeatProperty(seat, left, unused, unused, unused) && !left)
                    v_84 *= -1.0f;
                float dot = v_6c.Dot(v_84);
                if (dot < -0.25f && !(fire->flags & FIREF_NO_SEAT_SWITCH) && (seat != 0 || !(car->GetSpeed() > 0.5f)))
                {
                    // To the seat on the other side (PS2's two calls; VC6 merges them into one)
                    if (!(seat & 1))
                    {
                        if (!car->GetOwner(seat + 1))
                            Do_ClimbInCarLR();
                        return 3;
                    }
                    if (!car->GetOwner(seat - 1))
                        Do_ClimbInCarLR();
                    return 3;
                }
                if (dot < 0.25f)
                {
                    use_v_6c = true;
                    v_24c = v_6c;
                    v_6c = GetFrame()->GetWorldDir();
                    if (v_6c.Dot(v_24c) < 0.0f)
                        v_6c *= -1.0f;
                    v_6c.x = v_84.x * 0.2f + v_6c.x;
                    v_6c.y = 0.0f;
                    v_6c.z = v_84.z * 0.2f + v_6c.z;
                    v_6c *= 5.0f;
                    v_6c += GetFrame()->GetWorldPos();
                }
            }
            if (can_fire && margin > 0.0f && CanSafeShoot(fire->target, true, false))
            {
                Do_Aimed(true);
                // The aim height in two steps as PS2 has them (VC6 drops the first store, its sum stays on the FPU
                // stack)
                if (!visible_ok)
                {
                    if (neck)
                        v_2c = neck->GetWorldPos();
                    else
                        v_2c.y += aim_low;
                    if (!neck)
                        v_2c.y += aim_high - aim_low;
                }
                if (car)
                    SetThrowDir(v_2c);
                if (car && use_v_6c)
                    SetThrowDir(v_6c);
                // How well the hand points at the aim, one test per hand as PS2 has them
                float dot = 1.0f;
                if (!car && right_hand)
                {
                    diff = v_2c - right_hand->GetWorldPos();
                    diff.Normalize();
                    dot = diff.Dot(right_hand->GetWorldDir());
                }
                if (car && !seat && left_hand)
                {
                    diff = v_2c - left_hand->GetWorldPos();
                    diff.Normalize();
                    dot = diff.Dot(left_hand->GetWorldDir()) + 0.25f;
                }
                if (car && seat && right_hand)
                {
                    diff = v_2c - right_hand->GetWorldPos();
                    diff.Normalize();
                    dot = diff.Dot(right_hand->GetWorldDir()) + 0.25f;
                }
                if (dot > 0.707f)
                {
                    Do_Shoot_Timed(true, &v_2c, fire->target);
                    Do_Shoot_Timed(false, 0, 0);
                }
                *flags = *flags & ~1;
                return 3;
            }
            if (car)
            {
                Do_Aimed(true);
                if (use_v_6c)
                    SetThrowDir(v_6c);
                else
                    SetThrowDir(v_2c);
                *flags = *flags & ~1;
                return 3;
            }
            if (aimed)
                return 3;
            if (!Can_Aimed())
                return 3;
            Do_Aimed(true);
            return 3;
        }
        if ((car && since > 0x7d0) || since > 0xfa0)
            Do_Aimed(false);
        if (since <= 0x2710 || !car)
            return 3;
        car->OpenWindow(seat, false);
        return 3;
    }

    case AIACTION_UNKNOWN_3:
    {
        // Aims at the point 1.5 above the actor's position, from half a second after the job began
        ai_unknown3_params *params = (ai_unknown3_params *)action->params;

        if (act_mission->GetGame()->GetGameTime() - action->unknown_10 > 500)
        {
            v_2c = params->actor->GetFrame()->GetWorldPos() + S_vector(0.0f, 1.5f, 0.0f);
            if (aimed)
                return PoseSetPoseAimed(v_2c) ? 2 : 3;
            return PoseSetPoseNormal(v_2c) ? 2 : 3;
        }
        return 3;
    }

    case AIACTION_UNKNOWN_7:
    {
        // Opens the door
        ai_unknown7_params *params = (ai_unknown7_params *)action->params;

        *flags &= ~1;
        if (!params->door)
            return 1;
        switch (params->door->GetState())
        {
        case C_door::STATE_OPEN:
            return 1;
        case C_door::STATE_CLOSED:
        case C_door::STATE_CLOSING:
            params->door->SetState(C_door::STATE_OPENING, this, true, true);
            return 3;
        case C_door::STATE_OPENING:
            return 2;
        }
        return 0;
    }

    case AIACTION_FOLLOWLINK:
    {
        ai_followlink_params *params = (ai_followlink_params *)action->params;
        int seat;

        if (params->flags & FOLLOWLINK_DONE)
            return 1;
        if (params->flags & FOLLOWLINK_RAIL)
        {
            params->flags |= FOLLOWLINK_DONE;
            action_manager.AddJob(action_manager.NewFollowInRail(params->human, this, 0));
            return 3;
        }
        if (params->flags & FOLLOWLINK_NEAR)
        {
            diff = params->human->GetFrame()->GetWorldPos() - GetFrame()->GetWorldPos();
            if (diff.Square() < params->dist_sq)
                return 1;
        }
        if (!params->human->GetCar())
        {
            if (params->flags & FOLLOWLINK_LOCKED)
                params->rail->Unlock();
            return 1;
        }
        switch (params->human->GetCar()->GetType())
        {
        case ACTOR_CAR:
            if (!(params->human->GetCar()->GetSpeed() < 0.5f))
                goto fail;
            break;
        case ACTOR_RAILWAY:
            if (((C_railway *)params->human->GetCar())->isInStop())
                break;
            // a rail vehicle not in its stop falls into the failure (PS2 the same)
        default:
        fail:
            if (params->flags & FOLLOWLINK_LOCKED)
                params->rail->Unlock();
            params->flags |= FOLLOWLINK_DONE;
            return 3;
        }

        if (action->unknown_10 && params->path && !params->path->IsBlocked() && !params->path->IsFailed())
        {
            pos = GetFrame()->GetWorldPos();
            switch (params->human->GetCar()->GetType())
            {
            case ACTOR_CAR:
                seat = AIManager.follow.GetCarSeat(this, params->human);
                if (seat == -1)
                    goto fail;
                if (!params->human->GetCar()->GetPlacementFromTCK1(seat, v_2c, diff, false))
                    goto fail;
                break;
            case ACTOR_RAILWAY:
            {
                C_railway *rail = (C_railway *)params->human->GetCar();
                seat = AIManager.follow.GetCarSeat(this, params->human);
                if (seat == -1)
                    goto fail;
                if (!rail->GetOuterEntry(seat % rail->entries.num_entries, seat / rail->entries.num_entries, &v_2c,
                        &diff))
                    goto fail;
                break;
            }
            }
            if (!params->path->GetDestination(diff))
                diff = pos;
            other = v_2c - pos;
            if (other.Square() < 1.0f)
            {
                Use_Actor(params->human->GetCar(), HUMAN_USE_IN, seat, 0);
                AIManager.follow.Event(0, this);
                if (params->human->GetCar()->GetType() != ACTOR_RAILWAY)
                    goto fail;
                params->flags |= FOLLOWLINK_RAIL;
                if (params->flags & FOLLOWLINK_LOCKED)
                    params->rail->Unlock();
                return 3;
            }
            other = diff - v_2c;
            if (other.Square() < 1.0f)
            {
                params->path->Tick(time, this, true, true);
                params->path->Update(this);
                if (params->path->GetState() == 4)
                    return 3;
                *flags &= ~1;
                return 3;
            }
            params->path->Destroy();
            delete params->path;
            params->path = NULL;
            AIManager.wayfind.FindWaySHORTEST(pos, v_2c, params->unknown_8, false);
            params->path = AIManager.wayfind.GetOptimalPath();
            if (params->path)
            {
                params->path->GetNextNormalWaypoint(pos, false);
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
                *flags &= ~1;
            }
            else
            {
                action_manager.DeriveJob(action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2500, 0, 0));
            }
            return 3;
        }

        if (params->path && params->path->IsBlocked())
        {
            if (params->path->HasBlockedCon())
                AddBlockedCon(&params->path->blocked);
            rerouted = true;
            params->path->Destroy();
            delete params->path;
            params->path = NULL;
            AIManager.wayfind.SetBlockedCons(&blocked_cons);
        }
        if (params->path && params->path->IsFailed())
        {
            params->path->Destroy();
            delete params->path;
            params->path = NULL;
        }
        pos = GetFrame()->GetWorldPos();
        switch (params->human->GetCar()->GetType())
        {
        case ACTOR_CAR:
            seat = AIManager.follow.GetCarSeat(this, params->human);
            if (seat == -1)
                goto fail;
            if (!params->human->GetCar()->GetPlacementFromTCK1(seat, other, diff, false))
                goto fail;
            break;
        case ACTOR_RAILWAY:
        {
            C_railway *rail = (C_railway *)params->human->GetCar();
            seat = AIManager.follow.GetCarSeat(this, params->human);
            if (seat == -1)
                goto fail;
            if (!rail->GetOuterEntry(seat % rail->entries.num_entries, seat / rail->entries.num_entries, &other,
                    &diff))
                goto fail;
            break;
        }
        }
        AIManager.wayfind.FindWaySHORTEST(pos, other, params->unknown_8, rerouted);
        AIManager.wayfind.ClearBlockedCons();
        params->path = AIManager.wayfind.GetOptimalPath();
        if (params->path)
        {
            params->path->GetNextNormalWaypoint(pos, false);
            action->unknown_10 = act_mission->GetGame()->GetGameTime();
            *flags &= ~1;
            params->path->Update(this);
        }
        else
        {
            action_manager.DeriveJob(action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2500, 0, 0));
            return 3;
        }
        if (!(params->flags & FOLLOWLINK_STARTED) || params->rail)
            return 3;
        if (params->human->GetCar()->GetType() == ACTOR_RAILWAY)
        {
            params->rail = (C_railway *)params->human->GetCar();
            params->rail->Lock();
            params->flags |= FOLLOWLINK_LOCKED;
        }
        if (params->human->GetCar()->GetType() != ACTOR_CAR)
            return 3;
        params->rail = (C_railway *)params->human->GetCar();
        params->flags |= FOLLOWLINK_CAR;
        return 3;
    }

    case AIACTION_BLOCKEDWAY:
    {
        // Waits until the time in the job
        return act_mission->GetGame()->GetGameTime() < ((ai_blockedway_params *)action->params)->until ? 2 : 1;
    }

    case AIACTION_RUNAWAYDIST:
    {
        ai_runawaydist_params *params = (ai_runawaydist_params *)action->params;
        bool seen;
        bool heard;
        uint sniff_time;
        float dist;

        params->timer += time;
        if ((script_flags & 0x10000) ||
            (cur_command < instructions.size() && instructions[cur_command].command == 0x1012))
        {
            C_human *player = act_mission->GetGame()->GetPlayer();
            if (player)
            {
                C_car *car = GetCar();
                if (player->GetCar() != car)
                {
                    action_manager.DeriveJob(action_manager.NewFollow(player, 1.0f, 3, 0x1a, NULL, 0));
                    AIManager.follow.AddFollower(this, player);
                    return 3;
                }
            }
        }
        if (GetCar())
        {
            *flags &= ~1;
            return 3;
        }
        Do_Crouched(false);
        SetAnimSetPanic();
        seen = false;
        heard = false;
        sniff_time = 0;
        if (GetSensors()->isVisible(params->actor) || GetSensors()->isHearable(params->actor, 0, true))
            seen = true;
        if (GetSensors()->Sniff(params->actor, &other, NULL, &sniff_time, NULL))
        {
            if (act_mission->GetGame()->GetGameTime() - sniff_time < 5000)
                heard = true;
        }
        if (params->path && !params->path->IsBlocked() && !params->path->IsFailed())
        {
            if (params->path->stuck_count > 10 && !hasLockedSubstate(4, NULL, NULL))
            {
                action_manager.AddJob(action_manager.NewFreeze(0x1770 + rnd(0xfa0), rnd(3), 0));
                return 3;
            }
            if (seen)
            {
                pos = GetFrame()->GetWorldPos();
                other = params->actor->GetFrame()->GetWorldPos();
                diff = other - pos;
                dist = params->dist;
                if (diff.Square() < dist * dist)
                {
                    if (action->unknown_10 < act_mission->GetGame()->GetGameTime())
                        goto repath;
                }
                else if (params->unknown_c & 8)
                    goto done_clear;
            }
            PoseNullRotate();
            if (params->path->special)
            {
                other.y = 0.0f;
                other = params->path->special->pos - pos;
                if (other.Square() < params->path->special->radius * params->path->special->radius)
                {
                    if (!params->path->special->actor)
                        params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                    params->path->special = NULL;
                    goto finish;
                }
            }
            if (rnd(300) == 0x6f)
                Do_ShockStumble();
            params->path->Tick(time, this, true, true);
            params->path->Update(this);
            if (params->path->GetState() == 0)
            {
                params->path->Destroy();
                delete params->path;
                params->path = NULL;
                action->unknown_10 = act_mission->GetGame()->GetGameTime() + 3000;
            }
            *flags &= ~1;
            goto finish;
        }
        if ((params->path && params->path->IsFailed()) || (params->path && params->path->IsBlocked()))
        {
            pos = GetFrame()->GetWorldPos();
            other = params->actor->GetFrame()->GetWorldPos();
            if (params->path->HasBlockedCon())
                AddBlockedCon(&params->path->blocked);
            params->path->Destroy();
            delete params->path;
            params->path = NULL;
            AIManager.wayfind.SetBlockedCons(&blocked_cons);
            if (AIManager.wayfind.FindWayRUNAWAY_V1(other, pos, params->dist, params->unknown_8, true))
            {
                params->path = AIManager.wayfind.GetOptimalPath();
                params->path->GetNextNormalWaypoint(pos, false);
                action->unknown_10 = act_mission->GetGame()->GetGameTime() + 2000;
                for (int i = blocked_cons.size() - 1; i >= 0; i--)
                {
                    if (blocked_cons[i].conn == 666 &&
                        blocked_cons[i].node == params->path->nodes[0].web_node)
                        goto freeze;
                }
                AIManager.wayfind.ClearBlockedCons();
                goto finish;
            }
            action_manager.AddJob(action_manager.NewFreeze(10000, rnd(3), 0));
            AIManager.wayfind.ClearBlockedCons();
            goto finish;
        }
        if (seen)
        {
            pos = GetFrame()->GetWorldPos();
            other = params->actor->GetFrame()->GetWorldPos();
            diff = other - pos;
            dist = params->dist;
            if (diff.Square() < dist * dist)
            {
                if (!heard)
                {
                    switch (params->unknown_c)
                    {
                    case 1:
                        Do_ShockStart(0);
                        break;
                    case 2:
                        Do_ShockStart(1);
                        break;
                    case 4:
                        // two calls, not one with a ?: (the original pushes 2 or 3 in two branches)
                        diff.Normalize();
                        if (diff.Dot(GetFrame()->GetWorldDir()) > 0.0f)
                            Do_ShockStart(2);
                        else
                            Do_ShockStart(3);
                        break;
                    case 0:
                        diff.Normalize();
                        if (diff.Dot(GetFrame()->GetWorldDir()) > 0.0f)
                            Do_ShockStart(2);
                        else
                            Do_ShockStart(3);
                        break;
                    }
                }
                params->unknown_c = 0;
            repath:
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                if (AIManager.wayfind.FindWayRUNAWAY_V1(other, pos, params->dist, params->unknown_8, true))
                {
                    params->path = AIManager.wayfind.GetOptimalPath();
                    params->path->GetNextNormalWaypoint(pos, false);
                    action->unknown_10 = act_mission->GetGame()->GetGameTime() + 5000;
                    for (int i = blocked_cons.size() - 1; i >= 0; i--)
                    {
                        if (blocked_cons[i].conn == 666 &&
                            blocked_cons[i].node == params->path->nodes[0].web_node)
                            goto freeze;
                    }
                    goto finish;
                }
            freeze:
                action_manager.AddJob(action_manager.NewFreeze(10000, rnd(3), 0));
            finish:
                if (action->unknown_1c != 2 || unknown)
                    return 3;
                PoseNullRotate();
                action_manager.SignalToChilds(1, action->uid);
                return 3;
            }
            return 2;
        }
        if (params->unknown_c & 8)
        {
        done_clear:
            ClearAnimSet();
            return 1;
        }
        // every way through the look-arounds ends in the one return 2 below (PS2 branches them all to one)
        if (!unknown)
        {
            if (action->unknown_1c != 2)
            {
                bool backwards = rnd(2) == 1;
                diff = GetFrame()->GetWorldDir();
                action_manager.NewIdle(action_manager.NewBackLook(diff, 0xfa0, backwards, action->uid));
            }
            else if (!action_manager.hasIdle(action) && (uint)rnd(params->unknown_10) < params->timer)
            {
                ai_action *idle;

                switch (rnd(3))
                {
                case 0:
                    diff = GetFrame()->GetWorldDir();
                    idle = action_manager.NewBackLook(diff, 0xbb8, true, action->uid);
                    params->unknown_c = 0;
                    break;
                case 1:
                    v_2c = GetFrame()->GetWorldDir();
                    diff = v_2c.Cross(world_up);
                    diff.x += v_2c.x * 0.1f;
                    diff.z += v_2c.z * 0.1f;
                    idle = action_manager.NewSideLook(diff, 1.0f, 0x7d0, action->uid);
                    params->unknown_c = 1;
                    break;
                case 2:
                    v_2c = GetFrame()->GetWorldDir();
                    diff = -v_2c.Cross(world_up);
                    diff.x += v_2c.x * 0.1f;
                    diff.z += v_2c.z * 0.1f;
                    idle = action_manager.NewSideLook(diff, 1.0f, 0x7d0, action->uid);
                    params->unknown_c = 2;
                    break;
                }
                action_manager.AddIdle(idle);
                params->timer = 0;
            }
        }
        return 2;
    }

    case AIACTION_SIDELOOK:
    {
        // Looks to the side, then straight again
        ai_sidelook_params *params = (ai_sidelook_params *)action->params;

        if (action->unknown_18 && (action->unknown_18 & 1))
            return 1;
        if (act_mission->GetGame()->GetGameTime() <= action->unknown_10)
            return 3;
        switch (params->state)
        {
        case 0:
            v_2c = unknown_11cc->GetWorldPos() + params->pos * 10.0f;
            if (aimed)
                PoseSetPoseAimed(v_2c);
            else
                PoseSetPoseNormal(v_2c);
            params->state = 1;
            action->unknown_10 = act_mission->GetGame()->GetGameTime() + params->duration;
            return 3;
        case 1:
            PoseNullRotate();
            return 1;
        }
        return 0;
    }

    case AIACTION_BACKLOOK:
    {
        // Looks behind it and to the other side, then straight again
        ai_backlook_params *params = (ai_backlook_params *)action->params;

        if (action->unknown_18 && (action->unknown_18 & 1))
            return 1;
        if (act_mission->GetGame()->GetGameTime() <= action->unknown_10)
            return 2;
        switch (params->state)
        {
        case 0:
            v_2c = unknown_11cc->GetWorldPos() + params->pos;
            if (HumanLookTo(this, v_2c, unknown, true, false))
            {
                *flags &= ~1;
                return 3;
            }
            params->state = 1;
            return 3;
        case 1:
            v_2c = unknown_11cc->GetWorldPos() + params->dir * 10.0f;
            if (aimed)
                PoseSetPoseAimed(v_2c);
            else
                PoseSetPoseNormal(v_2c);
            params->state = 2;
            action->unknown_10 = act_mission->GetGame()->GetGameTime() + params->duration;
            return 3;
        case 2:
            PoseNullRotate();
            params->state = 3;
            return 3;
        case 3:
            v_2c = unknown_11cc->GetWorldPos() - params->dir;
            if (!HumanLookTo(this, v_2c, unknown, true, false))
                return 1;
            *flags &= ~1;
            return 3;
        }
        return 0;
    }

    case AIACTION_UNLINK:
    {
        // Leaves the car (and the rail vehicle) the entity is in
        if (!GetCar())
            return 1;
        if (GetCar()->GetType() == ACTOR_CAR)
        {
            C_car *car = GetCar();

            AIManager.follow.Event(1, this);
            if (!(car->GetSpeed() < 0.5f))
                return 3;
        }
        Use_Actor(GetCar(), HUMAN_USE_OUT, 0, 0);
        if (!(script_flags & 0x10000) &&
            !(cur_command < instructions.size() && instructions[cur_command].command == 0x1012))
            return 1;
        act_mission->GetGame()->GetPlayer();
        GetLogs()->LooseDistant();
        return 1;
    }

    case AIACTION_RUNCLOSERTO:
    {
        ai_runcloserto_params *params = (ai_runcloserto_params *)action->params;
        bool found;
        pos = GetFrame()->GetWorldPos();
        other = params->actor->GetFrame()->GetWorldPos();
        diff = other - pos;
        if (diff.Square() < params->unknown_14)
        {
            if (params->flags & RUNCLOSERF_END_NEAR)
                return 1;
            if (params->path)
            {
                params->path->Destroy();
                delete params->path;
                params->path = 0;
            }
            return 2;
        }
        if (params->path && !params->path->IsBlocked() && !params->path->IsFailed())
        {
            v_2c = other - params->pos;
            if (act_mission->GetGame()->GetGameTime() > action->unknown_10 && v_2c.Square() > 4.0f)
                goto runcloser_repath;
        }
        else
        {
            if (!params->path)
                goto runcloser_repath;
            if (params->path->IsBlocked())
                goto runcloser_blocked;
            if (params->path->IsFailed())
                goto runcloser_repath;
        }
        if (params->path->special)
        {
            other.y = 0.0f;
            other = params->path->special->pos - pos;
            float radius = params->path->special->radius;
            if (other.Square() < radius * radius)
            {
                if (!params->path->special->actor)
                    params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                params->path->special = 0;
                goto runcloser_end;
            }
        }
        params->path->Tick(time, this, params->flags & RUNCLOSERF_RUN, false);
        params->path->Update(this);
        if (params->path->GetState() == 0)
        {
            params->path->Destroy();
            delete params->path;
            params->path = 0;
            action->unknown_10 = act_mission->GetGame()->GetGameTime() + 3000;
        }
        else
        {
            if (params->path->GetState() == 4)
                return 3;
            *flags &= ~1;
        }
    runcloser_end:
        if (action->unknown_1c == 2 && !unknown)
        {
            PoseNullRotate();
            action_manager.SignalToChilds(1, action->uid);
        }
        return 3;
    runcloser_blocked:
        if (params->path->HasBlockedCon())
            AddBlockedCon(&params->path->blocked);
        params->path->Destroy();
        delete params->path;
        params->path = 0;
        AIManager.wayfind.SetBlockedCons(&blocked_cons);
        if (params->actor->GetType() != ACTOR_ENTITY && params->actor->GetType() != ACTOR_PLAYER)
            found = AIManager.wayfind.FindWayFORWARD_V2(pos, other, params->unknown_14, params->unknown_18, true);
        else
            found = AIManager.wayfind.FindWayFORWARD_V3(pos, other, this, (C_human *)params->actor,
                params->unknown_14, params->unknown_18, true);
        if (found)
        {
            params->path = AIManager.wayfind.GetOptimalPath();
            params->path->GetNextNormalWaypoint(pos, false);
            action->unknown_10 = act_mission->GetGame()->GetGameTime() + 5000;
            params->pos = other;
            AIManager.wayfind.ClearBlockedCons();
        }
        else
        {
            action->unknown_10 = act_mission->GetGame()->GetGameTime() + 2000;
            AIManager.wayfind.ClearBlockedCons();
        }
        goto runcloser_end;
    runcloser_repath:
        if (params->actor->GetType() != ACTOR_ENTITY && params->actor->GetType() != ACTOR_PLAYER)
            found = AIManager.wayfind.FindWayFORWARD_V2(pos, other, params->unknown_14, params->unknown_18, false);
        else
            found = AIManager.wayfind.FindWayFORWARD_V3(pos, other, this, (C_human *)params->actor,
                params->unknown_14, params->unknown_18, false);
        if (found)
        {
            params->path = AIManager.wayfind.GetOptimalPath();
            params->path->GetNextNormalWaypoint(pos, false);
            action->unknown_10 = act_mission->GetGame()->GetGameTime() + 5000;
            params->pos = other;
        }
        else
            action->unknown_10 = act_mission->GetGame()->GetGameTime() + 5000;
        goto runcloser_end;
    }

    case AIACTION_UNKNOWN_11:
    {
        ai_unknown11_params *params = (ai_unknown11_params *)action->params;
        S_vector dir;
        if (GetCar())
            return 3;
        uint elapsed = act_mission->GetGame()->GetGameTime() - action->unknown_10;
        if (rnd(params->unknown_0) < elapsed)
        {
            switch (rnd(3))
            {
            case 0:
                {
                    int back = rnd(1);
                    dir = GetFrame()->GetWorldDir();
                    action_manager.AddIdle(action_manager.NewBackLook(dir, 2000, back != 0, action->uid));
                    action->unknown_10 = act_mission->GetGame()->GetGameTime();
                }
                return 2;
            case 1:
                dir = GetFrame()->GetWorldDir();
                dir = dir.Cross(world_up);
                action_manager.AddIdle(action_manager.NewSideLook(dir, 1.0f, 2000, action->uid));
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
                return 2;
            case 2:
                dir = GetFrame()->GetWorldDir();
                dir = dir.Cross(world_up);
                dir *= -1.0f;
                action_manager.AddIdle(action_manager.NewSideLook(dir, 1.0f, 2000, action->uid));
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
                return 2;
            }
        }
        return 2;
    }

    case AIACTION_FREEZE:
    {
        ai_freeze_params *params = (ai_freeze_params *)action->params;
        uint now = act_mission->GetGame()->GetGameTime();
        if (GetCar())
        {
            *flags = *flags & ~1;
            return 3;
        }
        if (action->unknown_10 < now && !isHearedShooting(now, 2000))
        {
            Do_ShockUp();
            ClearAnimSet();
            *flags = *flags & ~1;
            return 1;
        }
        if (params->unknown_0 < 3)
        {
            SetAnimSetPanic();
            Do_ShockDown(params->unknown_0);
            params->unknown_0 += 3;
        }
        else if (anim_id == 1)
            params->unknown_0 -= 3;
        *flags = *flags & ~1;
        return 3;
    }

    case AIACTION_UNKNOWN_13:
    {
        ai_unknown13_params *params = (ai_unknown13_params *)action->params;
        *flags = *flags & ~1;
        if (!params->door)
            return 1;
        if (action->unknown_10 + 2000 > act_mission->GetGame()->GetGameTime())
            return 2;
        if (action->unknown_10 + 5000 < act_mission->GetGame()->GetGameTime())
            return 1;
        pos = GetFrame()->GetWorldPos();
        other = params->door->GetFrame()->GetWorldPos();
        diff = other - pos;
        float dist = diff.Square();
        if (dist > 9.0f)
            return 1;
        if (dist < 2.0f)
            return 2;
        switch (params->door->GetState())
        {
        case C_door::STATE_OPEN:
            params->door->SetState(C_door::STATE_CLOSING, this, true, true);
            return 3;
        case C_door::STATE_CLOSED:
        case C_door::STATE_CLOSING:
            return 1;
        case C_door::STATE_OPENING:
            return 2;
        }
        return 0;
    }

    case AIACTION_UNKNOWN_E:
        if (*(int *)action->params == 0)
            return 1;       // the original jumps to 0x511923, the `return 1` that ends case 0x1d
    case AIACTION_UNKNOWN_2:
    case AIACTION_UNKNOWN_4:
    case AIACTION_UNKNOWN_F:
    default:
        return 0;

    case AIACTION_MOVETOCAR:
    {
        S_vector place_pos;
        S_vector place_dir;
        S_vector place_delta;
        S_vector2 delta_2d;
        ai_movetocar_params *params = (ai_movetocar_params *)action->params;
        bool found;
        Do_Crouched(false);
        if (GetCar())
            return 1;
        if (!params->car->GetPlacementFromTCK1(params->unknown_14, place_pos, place_dir, false))
            return 1;
        if ((params->flags & MOVETOCARF_TIMED) && (params->flags >> 16) > 20000)
            params->flags |= MOVETOCARF_GIVE_UP;
        place_delta = GetFrame()->GetWorldPos() - place_pos;
        delta_2d.x = place_delta.x;
        delta_2d.y = place_delta.z;
        if (delta_2d.Square() < params->unknown_10)
        {
            if (HumanLookTo(this, place_pos + place_dir, time, true, false))
            {
                *flags = *flags & ~1;
                return 3;
            }
            return 1;
        }
        if (action->unknown_10 && params->path && !params->path->IsBlocked() && !params->path->IsFailed())
        {
            place_delta = place_pos - params->pos;
            params->pos = place_pos;
            if (!(place_delta.Square() > params->unknown_10))
            {
                if (params->path->specnodes.size() != 0 || params->path->stuck_count > 5)
                {
                    uint spent = params->flags >> 16;
                    params->flags &= 0xffff;
                    params->flags |= (spent + time) << 16;
                }
                params->path->Tick(time, this, params->flags & 1, true);
                params->path->Update(this);
                if (params->path->special)
                {
                    other.y = 0.0f;
                    other = params->path->special->pos - pos;
                    float radius = params->path->special->radius;
                    if (other.Square() < radius * radius)
                    {
                        if (!params->path->special->actor)
                            params->path->special->actor =
                                act_mission->FindActorByName(params->path->special->name);
                        params->path->special = 0;
                        return 3;
                    }
                }
                if (params->path->GetState())
                {
                    *flags = *flags & ~1;
                    return 3;
                }
                if (params->path)
                {
                    params->path->Destroy();
                    delete params->path;
                    params->path = 0;
                }
                return 3;
            }
        }
        else
        {
            if (params->path && params->path->IsBlocked())
            {
                {
                    uint spent = params->flags >> 16;
                    params->flags &= 0xffff;
                    params->flags |= (spent + time) << 16;
                }
                if (params->path)
                {
                    if (params->path->HasBlockedCon())
                        AddBlockedCon(&params->path->blocked);
                    params->path->Destroy();
                    delete params->path;
                    params->path = 0;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                AIManager.wayfind.FindWaySHORTEST(pos, place_pos, params->unknown_18, true);
                params->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
                if (!params->path)
                    return 3;
                params->path->GetNextNormalWaypoint(pos, false);
                return 3;
            }
            if (!(params->path && params->path->IsFailed()))
            {
                if (action->unknown_10 + 1000 >= act_mission->GetGame()->GetGameTime())
                    return 3;
            }
        }
        {
            uint spent = params->flags >> 16;
            params->flags &= 0xffff;
            params->flags |= (spent + 2000) << 16;
        }
        if (params->path)
        {
            params->path->Destroy();
            delete params->path;
            params->path = 0;
        }
        pos = GetFrame()->GetWorldPos();
        found = AIManager.wayfind.FindWaySHORTEST(pos, place_pos, params->unknown_18, false);
        if (found)
        {
            params->path = AIManager.wayfind.GetOptimalPath();
            if (params->path)
                params->path->GetNextNormalWaypoint(pos, false);
        }
        action->unknown_10 = act_mission->GetGame()->GetGameTime();
        return 3;
    }

    case AIACTION_STEPAWAY:
    {
        ai_stepaway_params *params = (ai_stepaway_params *)action->params;
        S_vector dir;
        S_vector away;
        S_vector from;
        S_vector right;
        S_vector2 dir_2d;
        S_vector2 away_2d;
        float angle;
        g_collision_header *hit_2;
        g_collision_header *hit_3;
        g_collision_header *hit;
        switch (params->state)
        {
        case 0:
            action->unknown_10 = act_mission->GetGame()->GetGameTime();
            params->pos = GetFrame()->GetWorldPos();
            dir = GetFrame()->GetWorldDir();
            away = params->pos - params->actor->GetFrame()->GetWorldPos();
            dir_2d.x = dir.x;
            dir_2d.y = dir.z;
            away_2d.x = away.x;
            away_2d.y = away.z;
            dir_2d.Normalize();
            away_2d.Normalize();
            angle = AngleTo2(dir_2d, away_2d);
            if (angle > -0.7854f && angle < 0.7854f)
            {
                from = params->pos;
                from.y += 1.0f;
                right.x = dir.z;
                right.y = 0.0f;
                right.z = -dir.x;
                hit = (g_collision_header *)gifCollision.TestLineH(from, right, 0, 0, 0, 0);
                if (!hit)
                {
                    params->state = 3;
                    break;
                }
                right *= -1.0f;
                hit_2 = (g_collision_header *)gifCollision.TestLineH(from, right, 0, 0, 0, 0);
                if (!hit_2)
                {
                    params->state = 4;
                    break;
                }
                hit_3 = (g_collision_header *)gifCollision.TestLineH(from, dir, 0, 0, 0, 0);
                if (!hit_3)
                {
                    params->state = 1;
                    break;
                }
                if (hit->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_2->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit_2->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_3->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit_3->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
            }
            if (angle < -2.356f || angle > 2.356f)
            {
                from = params->pos;
                from.y += 1.0f;
                right.x = dir.z;
                right.y = 0.0f;
                right.z = -dir.x;
                hit = (g_collision_header *)gifCollision.TestLineH(from, right, 0, 0, 0, 0);
                if (!hit)
                {
                    params->state = 3;
                    break;
                }
                right *= -1.0f;
                hit_2 = (g_collision_header *)gifCollision.TestLineH(from, right, 0, 0, 0, 0);
                if (!hit_2)
                {
                    params->state = 4;
                    break;
                }
                dir *= -1.0f;
                hit_3 = (g_collision_header *)gifCollision.TestLineH(from, dir, 0, 0, 0, 0);
                if (!hit_3)
                {
                    params->state = 2;
                    break;
                }
                if (hit->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_2->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit_2->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_3->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit_3->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
            }
            if (angle < 0.0f)
            {
                from = params->pos;
                from.y += 1.0f;
                hit = (g_collision_header *)gifCollision.TestLineH(from, dir, 0, 0, 0, 0);
                if (!hit)
                {
                    params->state = 1;
                    break;
                }
                dir *= -1.0f;
                hit_2 = (g_collision_header *)gifCollision.TestLineH(from, dir, 0, 0, 0, 0);
                if (!hit_2)
                {
                    params->state = 2;
                    break;
                }
                dir *= -1.0f;
                right.x = -dir.z;
                right.y = 0.0f;
                right.z = dir.x;
                hit_3 = (g_collision_header *)gifCollision.TestLineH(from, right, 0, 0, 0, 0);
                if (!hit_3)
                {
                    params->state = 4;
                    break;
                }
                if (hit->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_2->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit_2->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_3->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit_3->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
            }
            if (angle >= 0.0f)
            {
                from = params->pos;
                from.y += 1.0f;
                hit = (g_collision_header *)gifCollision.TestLineH(from, dir, 0, 0, 0, 0);
                if (!hit)
                {
                    params->state = 1;
                    break;
                }
                dir *= -1.0f;
                hit_2 = (g_collision_header *)gifCollision.TestLineH(from, dir, 0, 0, 0, 0);
                if (!hit_2)
                {
                    params->state = 2;
                    break;
                }
                dir *= -1.0f;
                right.x = dir.z;
                right.y = 0.0f;
                right.z = -dir.x;
                hit_3 = (g_collision_header *)gifCollision.TestLineH(from, right, 0, 0, 0, 0);
                if (!hit_3)
                {
                    params->state = 3;
                    break;
                }
                if (hit->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_2->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit_2->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_3->flags & COLLHF_UNKNOWN_40)
                {
                    C_actor *owner = hit_3->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
            }
            return 1;
        case 1:
            Go_Front(false);
            break;
        case 2:
            Go_Back();
            break;
        case 3:
            Go_Right(false);
            break;
        case 4:
            Go_Left(false);
            break;
        default:
            return 1;
        }
        dir = params->pos - GetFrame()->GetWorldPos();
        if (dir.Square() > 1.0f)
            return 1;
        if (action->unknown_10 && action->unknown_10 + 1800 < act_mission->GetGame()->GetGameTime())
        {
            Do_Breath();
            return 1;
        }
        *flags = *flags & ~1;
        return 3;
    }

    case AIACTION_STRAFE:
    {
        // pos, other and v_2c: the place (a little above), the direction and the side's test move
        ai_strafe_params *p = (ai_strafe_params *)action->params;
        if (p->flags & STRAFEF_DISTANCE) {
            pos = GetFrame()->GetWorldPos() - p->pos;
            if (pos.Square() - p->radius_sq > 0.0f)
                goto strafe_end;
            if (act_mission->GetGame()->GetGameTime() > p->duration + action->unknown_10)
                goto strafe_end;
        } else {
            if (act_mission->GetGame()->GetGameTime() > p->duration + action->unknown_10)
                goto strafe_end;
        }
        if (p->flags & STRAFEF_TESTCOL) {
            if (p->time < act_mission->GetGame()->GetGameTime()) {
                p->time = act_mission->GetGame()->GetGameTime() + 1000;
                pos = GetFrame()->GetWorldPos();
                pos.y += 0.5f;
                other = GetFrame()->GetWorldDir();
                if (p->flags & STRAFEF_LEFT) {
                    v_2c = CrossUp(other);
                    v_2c *= 0.6f;
                    gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                    int hit = gifCollision.TestSphereB(pos, v_2c, 0.3f, NULL, NULL, COLF_UNKNOWN_240402, 0);
                    gifCollision.DynSetNextCollOwner(NULL, NULL);
                    if (hit)
                        goto strafe_end;
                } else if (p->flags & STRAFEF_RIGHT) {
                    v_2c = UpCross(other);
                    v_2c *= 0.6f;
                    gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                    int hit = gifCollision.TestSphereB(pos, v_2c, 0.3f, NULL, NULL, COLF_UNKNOWN_240402, 0);
                    gifCollision.DynSetNextCollOwner(NULL, NULL);
                    if (hit)
                        goto strafe_end;
                } else if (p->flags & STRAFEF_FRONT) {
                    other *= 0.6f;
                    gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                    int hit = gifCollision.TestSphereB(pos, other, 0.3f, NULL, NULL, COLF_UNKNOWN_240402, 0);
                    gifCollision.DynSetNextCollOwner(NULL, NULL);
                    if (hit)
                        goto strafe_end;
                } else if (p->flags & STRAFEF_BACK) {
                    other *= 0.6f;
                    gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                    int hit = gifCollision.TestSphereB(pos, -other, 0.3f, NULL, NULL, COLF_UNKNOWN_240402, 0);
                    gifCollision.DynSetNextCollOwner(NULL, NULL);
                    if (hit)
                        goto strafe_end;
                }
            }
        }
        if (p->flags & STRAFEF_CROUCH)
            Do_Crouched(true);
        if (p->flags & STRAFEF_LEFT)
        {
            if (p->flags & STRAFEF_RUN)
                Go_Left(true);
            else
                Go_Left(false);
        }
        if (p->flags & STRAFEF_RIGHT)
        {
            if (p->flags & STRAFEF_RUN)
                Go_Right(true);
            else
                Go_Right(false);
        }
        if (p->flags & STRAFEF_FRONT)
        {
            if (p->flags & STRAFEF_RUN)
                Go_Front(true);
            else
                Go_Front(false);
        }
        if (p->flags & STRAFEF_BACK)
        {
            if (p->flags & STRAFEF_RUN)
                Go_Back();
            else
                Go_Back();
        }
        *flags &= ~1;
        return 3;
    strafe_end:
        if (p->flags & STRAFEF_STANDUP)
            Do_Crouched(false);
        return 1;
    }

    case AIACTION_JUMP:
    {
        // pos, other and v_2c: the place (a little above), the direction and the move to test
        ai_jump_params *p = (ai_jump_params *)action->params;
        if (p->flags & JUMPF_DONE) {
            if (p->flags & JUMPF_STANDUP)
                Do_Crouched(false);
            if (IsReady())
                return 1;
        }
        if (p->flags & JUMPF_LEFT) {
            Do_Crouched(true);
            if (p->flags & JUMPF_TESTCOL) {
                pos = GetFrame()->GetWorldPos();
                pos.y += 0.5f;
                other = GetFrame()->GetWorldDir();
                v_2c = CrossUp(other) * 1.25f;
                gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                int hit = gifCollision.TestSphereB(pos, v_2c, 0.2f, NULL, NULL, COLF_UNKNOWN_2, 0);
                gifCollision.DynSetNextCollOwner(NULL, NULL);
                if (hit)
                    goto jump_done;
            }
            Go_Left(false);
            PersonAnim(0.0f, true, false);
            Do_Jump();
        } else if (p->flags & JUMPF_RIGHT) {
            Do_Crouched(true);
            if (p->flags & JUMPF_TESTCOL) {
                pos = GetFrame()->GetWorldPos();
                pos.y += 0.5f;
                other = GetFrame()->GetWorldDir();
                v_2c = UpCross(other) * 1.2f;
                gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                int hit = gifCollision.TestSphereB(pos, v_2c, 0.25f, NULL, NULL, COLF_UNKNOWN_2, 0);
                gifCollision.DynSetNextCollOwner(NULL, NULL);
                if (hit)
                    goto jump_done;
            }
            Go_Right(false);
            PersonAnim(0.0f, true, false);
            Do_Jump();
        } else if (p->flags & JUMPF_FRONT) {
            Do_Crouched(false);
            if (p->flags & JUMPF_TESTCOL) {
                pos = GetFrame()->GetWorldPos();
                pos.y += 0.5f;
                v_2c = GetFrame()->GetWorldDir();
                gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                int hit = gifCollision.TestSphereB(pos, v_2c, 0.25f, NULL, NULL, COLF_UNKNOWN_2, 0);
                gifCollision.DynSetNextCollOwner(NULL, NULL);
                if (hit)
                    goto jump_done;
            }
            Go_Front(true);
            PersonAnim(0.0f, true, false);
            Do_Jump();
        } else
            Do_Climb();
    jump_done:
        p->flags |= JUMPF_DONE;
        *flags &= ~1;
        return 3;
    }

    case AIACTION_CORNERLOOK:
    {
        ai_corner_params *p = (ai_corner_params *)action->params;
        switch (p->state) {
        case 2:
            return 1;
        case 1:
            *flags &= ~9;
            *flags |= 4;
            if (IsReady()) {
                p->state = 2;
                return 3;
            }
            if (p->flags & CORNERF_WATCH) {
                if (GetSensors()->isVisible(p->target)) {
                    Force_CanWorking();
                    return 1;
                }
            }
            return 3;
        case 0:
            Do_CornerView(p->view);
            p->state = 1;
            *flags &= ~9;
            *flags |= 4;
            return 3;
        }
        return 0;
    }

    case AIACTION_CORNERCOVERFIRE:
    {
        ai_corner_params *p = (ai_corner_params *)action->params;
        if (Can_Aimed())
            Do_Aimed(true);
        switch (p->state) {
        case 2:
            *flags &= ~1;
            return 1;
        case 1:
            *flags &= ~9;
            *flags |= 4;
            if (weapon_model) {
                if (GetSensors()->isVisible(p->target)) {
                    throw_dir = p->target->GetFrame()->GetWorldPos();
                    throw_dir.y += 0.8f;
                } else {
                    throw_dir = weapon_model->GetWorldPos();
                    throw_dir += weapon_model->GetWorldDir();
                    throw_dir.y = p->target->GetFrame()->GetWorldPos().y + 0.6f;
                }
            }
            if (IsReady())
                p->state = 2;
            return 3;
        case 0:
            if (!weapon_model) {
                *flags &= ~9;
                *flags |= 4;
                p->state = 2;
                return 3;
            }
            Do_CornerFire(p->view);
            p->state = 1;
            *flags &= ~9;
            *flags |= 4;
            return 3;
        }
        return 0;
    }

    case AIACTION_CORNERFIRE:
    {
        ai_corner_params *p = (ai_corner_params *)action->params;
        if (Can_Aimed())
            Do_Aimed(true);
        switch (p->state) {
        case 2:
            *flags &= ~1;
            return 1;
        case 1:
            *flags &= ~9;
            *flags |= 4;
            if (GetSensors()->isVisible(p->target)) {
                throw_dir = p->target->GetFrame()->GetWorldPos();
                throw_dir.y += 0.7f;
            } else {
                throw_dir = weapon_model->GetWorldPos();
                throw_dir += weapon_model->GetWorldDir();
                throw_dir.y = p->target->GetFrame()->GetWorldPos().y + 0.6f;
                throw_dir += p->target->GetFrame()->GetWorldPos();
                throw_dir *= 0.5f;
                if (fire_held && (p->flags & CORNERF_WATCH)) {
                    fire_held = false;
                    p->state = 2;
                    return 3;
                }
            }
            if (IsReady())
                p->state = 2;
            return 3;
        case 0:
            if (!weapon_model) {
                *flags &= ~9;
                *flags |= 4;
                p->state = 2;
                return 3;
            }
            Do_CornerFireAimed(p->view);
            p->state = 1;
            *flags &= ~9;
            *flags |= 4;
            return 3;
        }
        return 0;
    }

    case AIACTION_CORNERTAKEPOS:
    {
        // pos: the target's place (a little above), other: the human's, v_2c the way to the corner, diff the way to the hand
        ai_cornertakepos_params *p = (ai_cornertakepos_params *)action->params;
        if (p->info.corner->unknown_34 && p->info.corner->unknown_34 != this
            && p->info.corner->unknown_30 + 5000 > act_mission->GetGame()->GetGameTime()) {
            GetFightModes()->PrefferMode(2, -5.0f);
            GetFightModes()->RequestFinishMode(2);
            return 1;
        }
        p->info.corner->unknown_34 = this;
        p->info.corner->unknown_30 = act_mission->GetGame()->GetGameTime();
        switch (p->state) {
        case 0:
            Do_Aimed(false);
            pos = p->target->GetFrame()->GetWorldPos();
            other = GetFrame()->GetWorldPos();
            p->target_pos = pos;
            if (p->info.corner) {
                if (!AIManager.wayfind.hasCornerVisHide(p->info.corner, pos, p->info.pos, p->info.unknown_c,
                        &p->info.side, crouching, 1000.0f)) {
                    GetFightModes()->PrefferMode(1, 1.0f);
                    GetFightModes()->PrefferMode(2, -5.0f);
                    GetFightModes()->RequestFinishMode(2);
                    return 1;
                }
                if (!p->path) {
                    AIManager.wayfind.FindWaySHORTEST(other, p->info.pos, 3, false);
                    p->path = AIManager.wayfind.GetOptimalPath();
                    if (!p->path) {
                        GetFightModes()->PrefferMode(2, -5.0f);
                        GetFightModes()->RequestFinishMode(2);
                        return 1;
                    }
                    p->path->GetNextNormalWaypoint(other, false);
                }
            } else {
                if (!AIManager.wayfind.FindWayCORNERNEAR(other, pos, 3, &p->info, false)) {
                    GetFightModes()->PrefferMode(2, -5.0f);
                    GetFightModes()->RequestFinishMode(2);
                    return 1;
                }
                p->path = AIManager.wayfind.GetOptimalPath();
                if (!p->path) {
                    HumanLookTo(this, pos, unknown, true, false);
                    GetFightModes()->PrefferMode(2, -5.0f);
                    GetFightModes()->RequestFinishMode(2);
                    return 1;
                }
                p->path->GetNextNormalWaypoint(other, false);
            }
            p->state = 1;
            p->time = act_mission->GetGame()->GetGameTime() + 2000;
            *flags &= ~1;
            return 3;

        case 1:
        {
            pos = p->target->GetFrame()->GetWorldPos();
            other = pos - p->target_pos;
            v_2c = GetFrame()->GetWorldPos() - p->info.pos;
            v_2c.y = 0.0f;
            float moved = other.Square();
            pos.y += 1.0f;
            bool visible = GetSensors()->isVisible(p->target);
            if (visible) {
                diff = pos - right_hand->GetWorldPos();
                diff.Normalize();
            }
            if (visible && diff.Dot(GetFrame()->GetWorldDir()) > 0.7f)
                Do_Aimed(true);
            else
                Do_Aimed(false);
            if (visible && aimed && CanSafeShoot(p->target, true, false)) {
                float dot;
                if (right_hand) {
                    diff = pos - right_hand->GetWorldPos();
                    diff.Normalize();
                    dot = diff.Dot(right_hand->GetWorldDir());
                } else
                    dot = 1.0f;
                if (dot > 0.707f) {
                    Do_Shoot_Timed(true, &pos, p->target);
                    Do_Shoot_Timed(false, NULL, NULL);
                }
            }
            if (v_2c.Square() < 0.12f) {
                p->state = 2;
                *flags &= ~1;
                return 3;
            }
            if (moved > 9.0f && act_mission->GetGame()->GetGameTime() > p->time) {
                *flags &= ~1;
                if (p->path) {
                    p->path->Destroy();
                    delete p->path;
                    p->path = NULL;
                }
                p->state = 0;
                return 3;
            }
            if (!p->path || p->path->IsBlocked() || p->path->IsFailed()) {
                GetFightModes()->PrefferMode(1, 1.0f);
                GetFightModes()->PrefferMode(2, -5.0f);
                GetFightModes()->RequestFinishMode(2);
                return 1;
            }
            if (p->path->stuck_count > 0x1e) {
                GetFightModes()->PrefferMode(1, 1.0f);
                GetFightModes()->PrefferMode(2, -5.0f);
                GetFightModes()->RequestFinishMode(2);
                return 1;
            }
            Do_Crouched(false);
            p->path->Tick(time, this, true, false);
            p->path->Update(this);
            if (!p->path->GetState()) {
                *flags &= ~1;
                p->state = 2;
            }
            *flags &= ~1;
            return 3;
        }

        case 2:
            Do_Aimed(true);
            other = GetFrame()->GetWorldPos() - p->target_pos;
            other.Normalize();
            v_2c = GetFrame()->GetWorldDir();
            if (other.Dot(v_2c) < -0.1f) {
                Turn_Turn();
                return 3;
            }
            pos = GetFrame()->GetWorldPos() + other;
            if (HumanLookTo(this, pos, unknown, true, false)) {
                *flags &= ~1;
                return 3;
            }
            *flags &= ~1;
            p->state = 5;
            return 3;

        case 3:
            *flags &= ~1;
            switch (p->info.side) {
            case 0:
                Do_CornerBreath(C_human::CORNER_1);
                return 3;
            case 1:
                Do_CornerBreath(C_human::CORNER_0);
                return 3;
            case 2:
                Do_CornerBreath(C_human::CORNER_2);
                return 3;
            }
            return 3;

        case 4:
            switch (p->info.side) {
            case 0:
                action_manager.AddJob(action_manager.NewCornerFire(p->target, 0, 0, C_human::CORNER_1, 0));
                break;
            case 1:
                action_manager.AddJob(action_manager.NewCornerCoverFire(p->target, 0, 0, C_human::CORNER_0, 0));
                action_manager.AddJob(action_manager.NewCornerFire(p->target, 0, 0, C_human::CORNER_0, 0));
                break;
            case 2:
                action_manager.AddJob(action_manager.NewCornerFire(p->target, 0, 0, C_human::CORNER_2, 0));
                break;
            }
            p->state = 5;
            return 3;

        case 5:
            if (Can_Aimed())
                Do_Aimed(true);
            *flags &= ~1;
            return 1;
        }
        return 0;
    }

    case AIACTION_CORNERFIGHT:
    {
        ai_cornerfight_params *p = (ai_cornerfight_params *)action->params;
        S_vector unused_2b8;
        S_vector unused_2a8;

        if (GetFightModes()->ModeMustFinish(2)) {
            GetFightModes()->FinishMode();
            return 1;
        }
        if (script_flags & ESCRIPTF_BLASTFIRE) {
            if (p->unknown_40->GetType() == ACTOR_PLAYER || p->unknown_40->GetType() == ACTOR_ENTITY) {
                C_car *car = p->unknown_40->GetCar();
                if (car && car->GetType() == ACTOR_CAR) {
                    GetFightModes()->PrefferMode(0, 10.0f);
                    GetFightModes()->PrefferMode(2, -10.0f);
                }
            }
        }
        ClearAnimSet();
        if ((script_flags & ESCRIPTF_FOLLOWPLAYER) ||
            (cur_command < instructions.size() && instructions[cur_command].command == CMD_ENTITY_ACTION_FOLLOW)) {
            C_human *player = act_mission->GetGame()->GetPlayer();
            if (player && GetCar() != player->GetCar()) {
                action_manager.DeriveJob(action_manager.NewFollow(player, 1.0f, 3, 0x1a, NULL, 0));
                AIManager.follow.AddFollower(this, player);
                return 3;
            }
        }
        if (unknown_f4c == 2) {
            ai_police_action *police_action = AIManager.police.MamCisloDejAkci(unknown_f54);
            if (police_action) {
                C_human *enemy = p->unknown_40;
                if ((enemy->GetCar() || !police_action->on_foot) && enemy->GetCar() != (C_car *)police_action->suspect_car) {
                    Do_Crouched(false);
                    GetFightModes()->PrefferMode(2, -5.0f);
                    GetFightModes()->PrefferMode(1, -5.0f);
                    GetFightModes()->PrefferMode(0, 5.0f);
                    GetFightModes()->FinishMode();
                    return 1;
                }
            }
        }
        // The corner is the entity's unless another one held it in the last five seconds (the time is stored through
        // the params: the original reloads the corner after the call)
        ai_seg_corner *corner = p->info.corner;
        if (corner->unknown_34 && corner->unknown_34 != this &&
            (uint)corner->unknown_30 + 5000 > (uint)act_mission->GetGame()->GetGameTime()) {
            GetFightModes()->FinishMode();
            GetFightModes()->PrefferMode(2, -5.0f);
            return 1;
        }
        corner->unknown_34 = this;
        p->info.corner->unknown_30 = act_mission->GetGame()->GetGameTime();

        switch (p->unknown_24) {
        case CORNERFIGHT_STATE_4:
            if (!p->unknown_44)
                p->unknown_44 = GetLogs()->GetLog(p->unknown_40);
            action_manager.DeriveJob(action_manager.NewCornerTakePos(p->unknown_40, p->info.corner, 0));
            p->unknown_24 = CORNERFIGHT_STATE_8;
            *flags &= ~ACTIONTICK_BUSY;
            return 3;
        case CORNERFIGHT_STATE_3:
        {
            pos = GetFrame()->GetWorldPos();
            other = p->info.pos - pos;
            other.y = 0;
            v_2c = p->unknown_40->GetFrame()->GetWorldPos();
            diff = v_2c - pos;
            float k_dist = 1.0f - diff.Square() * 0.01f;
            if (k_dist < 0.0f)
                k_dist = 0.0f;
            else if (k_dist > 1.0f)
                k_dist = 1.0f;
            *flags &= ~ACTIONTICK_BUSY;
            if (other.Square() > 0.25f) {
                p->unknown_24 = CORNERFIGHT_STATE_8;
                return 3;
            }
            if (p->unknown_2c & CORNERFIGHTF_1)
                Do_Crouched(true);
            Do_CornerBreath(p->unknown_3c);
            if (act_mission->GetGame()->GetGameTime() - p->unknown_30 < 2000)
                return 3;
            p->unknown_34 = p->unknown_44->contact_time;
            if (p->unknown_44->seen_time > p->unknown_34)
                p->unknown_34 = p->unknown_44->seen_time;
            // Each move's score from CORNERFIGHT_TABLE's row: both builds weigh the weapon's readiness by the fourth
            // row's weight in the first four moves
            float k_wait = ((float)(uint)act_mission->GetGame()->GetGameTime() - p->unknown_38) * 0.0001f + 0.25f;
            float k_anger = p->unknown_44->anger;
            float k_fear = p->unknown_44->fear;
            float k_state = ((float)(uint)act_mission->GetGame()->GetGameTime() - p->unknown_30) * 0.0001f;
            float k_last = ((float)(uint)act_mission->GetGame()->GetGameTime() - p->unknown_34) * 0.0001f;
            float k_hit = GetFightModes()->GetHitStat(2);
            float k_ready = WeaponGetReady();
            int pick = 0;
            float best = CORNERFIGHT_TABLE[0][0] * k_anger + CORNERFIGHT_TABLE[0][1] * k_fear +
                CORNERFIGHT_TABLE[0][2] * k_state + CORNERFIGHT_TABLE[0][3] * k_last + CORNERFIGHT_TABLE[0][4] * k_hit +
                CORNERFIGHT_TABLE[0][5] * k_dist + CORNERFIGHT_TABLE[3][6] * k_ready;
            if (p->unknown_28 == 0)
                best -= k_wait * CORNERFIGHT_TABLE[0][7];
            float score = CORNERFIGHT_TABLE[1][0] * k_anger + CORNERFIGHT_TABLE[1][1] * k_fear +
                CORNERFIGHT_TABLE[1][2] * k_state + CORNERFIGHT_TABLE[1][3] * k_last + CORNERFIGHT_TABLE[1][4] * k_hit +
                CORNERFIGHT_TABLE[1][5] * k_dist + CORNERFIGHT_TABLE[3][6] * k_ready;
            if (p->unknown_28 == 1)
                score -= k_wait * CORNERFIGHT_TABLE[1][7];
            if (score > best) {
                best = score;
                pick = 1;
            }
            score = CORNERFIGHT_TABLE[2][0] * k_anger + CORNERFIGHT_TABLE[2][1] * k_fear +
                CORNERFIGHT_TABLE[2][2] * k_state + CORNERFIGHT_TABLE[2][3] * k_last + CORNERFIGHT_TABLE[2][4] * k_hit +
                CORNERFIGHT_TABLE[2][5] * k_dist + CORNERFIGHT_TABLE[3][6] * k_ready;
            if (p->unknown_28 == 2)
                score -= k_wait * CORNERFIGHT_TABLE[2][7];
            if (score > best) {
                best = score;
                pick = 2;
            }
            score = CORNERFIGHT_TABLE[3][0] * k_anger + CORNERFIGHT_TABLE[3][1] * k_fear +
                CORNERFIGHT_TABLE[3][2] * k_state + CORNERFIGHT_TABLE[3][3] * k_last + CORNERFIGHT_TABLE[3][4] * k_hit +
                CORNERFIGHT_TABLE[3][5] * k_dist + CORNERFIGHT_TABLE[3][6] * k_ready;
            if (p->unknown_28 == 3)
                score -= k_wait * CORNERFIGHT_TABLE[3][7];
            if (score > best) {
                best = score;
                pick = 3;
            }
            score = CORNERFIGHT_TABLE[4][0] * k_anger + CORNERFIGHT_TABLE[4][1] * k_fear +
                CORNERFIGHT_TABLE[4][2] * k_state + CORNERFIGHT_TABLE[4][3] * k_last + CORNERFIGHT_TABLE[4][4] * k_hit +
                CORNERFIGHT_TABLE[4][5] * k_dist + CORNERFIGHT_TABLE[4][6] * k_ready;
            if (p->unknown_28 == 9)
                score -= k_wait * CORNERFIGHT_TABLE[4][7];
            if (score > best)
                pick = 9;
            if (p->unknown_24 != pick && pick != 3)
                p->unknown_38 = act_mission->GetGame()->GetGameTime();
            p->unknown_24 = pick;
            return 3;
        }
        case CORNERFIGHT_STATE_8:
        {
            *flags &= ~ACTIONTICK_BUSY;
            pos = p->unknown_40->GetFrame()->GetWorldPos();
            if (AIManager.wayfind.hasCornerVisHide(p->info.corner, pos, p->info.pos, p->info.unknown_c, &p->info.side, crouching,
                    1000.0f)) {
                pos = p->info.pos - GetFrame()->GetWorldPos();
                pos.y = 0;
                float dist = pos.Magnitude();
                if (dist > 1.0f) {
                    p->unknown_24 = CORNERFIGHT_STATE_9;
                    GetFightModes()->PrefferMode(2, -10.0f);
                    return 3;
                }
                p->unknown_24 = CORNERFIGHT_STATE_5;
                p->unknown_2c |= (act_mission->GetGame()->GetGameTime() - (int)(dist * -1.8f)) << 4;
                return 3;
            }
            GetFightModes()->PrefferMode(1, 1.0f);
            GetFightModes()->PrefferMode(2, -10.0f);
            GetFightModes()->FinishMode();
            return 1;
        }
        case CORNERFIGHT_STATE_5:
        {
            uint until = p->unknown_2c >> 4;
            if (until && (uint)act_mission->GetGame()->GetGameTime() > until) {
                if ((uint)act_mission->GetGame()->GetGameTime() + 2000 <= until) {
                    GetFightModes()->PrefferMode(1, 1.0f);
                    GetFightModes()->PrefferMode(2, -10.0f);
                    GetFightModes()->FinishMode();
                    return 1;
                }
                pos = p->info.pos + p->info.unknown_c;
                if (HumanLookTo(this, pos, unknown * 2, true, false)) {
                    *flags &= ~ACTIONTICK_BUSY;
                    return 3;
                }
                p->unknown_24 = CORNERFIGHT_STATE_B;
                return 3;
            }
            other = p->info.pos - GetFrame()->GetWorldPos();
            other.y = 0;
            float dist = other.Magnitude();
            if (dist > 1.5f) {
                p->unknown_24 = CORNERFIGHT_STATE_4;
                return 3;
            }
            if (dist < 0.3f) {
                p->unknown_24 = CORNERFIGHT_STATE_7;
                *flags &= ~ACTIONTICK_BUSY;
                return 3;
            }
            if (!HumanMoveTo(this, p->info.pos, time, true, 0, true, false))
                p->unknown_24 = CORNERFIGHT_STATE_7;
            *flags &= ~ACTIONTICK_BUSY;
            return 3;
        }
        case CORNERFIGHT_STATE_6:
        {
            uint until = p->unknown_2c >> 4;
            if (until && (uint)act_mission->GetGame()->GetGameTime() > until) {
                GetFightModes()->PrefferMode(1, 1.0f);
                GetFightModes()->PrefferMode(2, -10.0f);
                GetFightModes()->FinishMode();
                return 1;
            }
            pos = p->info.pos - GetFrame()->GetWorldPos();
            pos.y = 0;
            float dist = pos.Magnitude();
            if (dist < 0.35f) {
                p->unknown_24 = CORNERFIGHT_STATE_7;
                return 3;
            }
            float inv = 1.0f / dist;
            pos *= inv;
            other = GetFrame()->GetWorldDir();
            v_2c = UpCross(other);
            float side = pos.Dot(v_2c);
            if (side > 0.65f) {
                Go_Right(true);
            } else if (side < -0.65f) {
                Go_Left(true);
            } else {
                p->unknown_24 = CORNERFIGHT_STATE_5;
            }
            *flags &= ~ACTIONTICK_BUSY;
            return 3;
        }
        case CORNERFIGHT_STATE_7:
        {
            uint until = p->unknown_2c >> 4;
            if (until && (uint)act_mission->GetGame()->GetGameTime() > until) {
                GetFightModes()->PrefferMode(1, 1.0f);
                GetFightModes()->PrefferMode(2, -10.0f);
                GetFightModes()->FinishMode();
                return 1;
            }
            other = p->info.pos + p->info.unknown_c;
            v_2c = GetFrame()->GetWorldDir();
            v_2c.y = 0;
            v_2c.Normalize();
            float facing = v_2c.Dot(p->info.unknown_c);
            if (facing > 0.95f) {
                p->unknown_24 = CORNERFIGHT_STATE_3;
                return 3;
            }
            if (facing < -0.8f) {
                p->unknown_24 = CORNERFIGHT_STATE_3;
                Turn_Turn();
                return 3;
            }
            if (!HumanLookTo(this, other, time * 2, true, false)) {
                p->unknown_24 = CORNERFIGHT_STATE_3;
                return 3;
            }
            *flags &= ~ACTIONTICK_BUSY;
            return 3;
        }
        case CORNERFIGHT_STATE_0:
            pos = GetFrame()->GetWorldPos();
            other = p->info.pos - pos;
            other.y = 0;
            if (other.Square() > 0.35f) {
                p->unknown_24 = CORNERFIGHT_STATE_8;
                return 3;
            }
            *flags &= ~ACTIONTICK_BUSY;
            action_manager.DeriveJob(action_manager.NewCornerFire(p->unknown_40, 3, 0, p->unknown_3c, 0));
            p->unknown_30 = act_mission->GetGame()->GetGameTime();
            p->unknown_28 = 0;
            p->unknown_24 = CORNERFIGHT_STATE_8;
            return 3;
        case CORNERFIGHT_STATE_1:
            pos = GetFrame()->GetWorldPos();
            other = p->info.pos - pos;
            other.y = 0;
            if (other.Square() > 0.35f) {
                p->unknown_24 = CORNERFIGHT_STATE_8;
                return 3;
            }
            *flags &= ~ACTIONTICK_BUSY;
            action_manager.DeriveJob(action_manager.NewCornerCoverFire(p->unknown_40, 3, 0, p->unknown_3c, 0));
            p->unknown_30 = act_mission->GetGame()->GetGameTime();
            p->unknown_28 = 1;
            p->unknown_24 = CORNERFIGHT_STATE_8;
            return 3;
        case CORNERFIGHT_STATE_2:
            pos = GetFrame()->GetWorldPos();
            other = p->info.pos - pos;
            other.y = 0;
            if (other.Square() > 0.35f) {
                p->unknown_24 = CORNERFIGHT_STATE_8;
                return 3;
            }
            *flags &= ~ACTIONTICK_BUSY;
            action_manager.DeriveJob(action_manager.NewCornerLook(p->unknown_40, 0, 0, p->unknown_3c, 0));
            p->unknown_30 = act_mission->GetGame()->GetGameTime();
            p->unknown_28 = 2;
            p->unknown_24 = CORNERFIGHT_STATE_8;
            return 3;
        case CORNERFIGHT_STATE_9:
            if (p->unknown_2c & CORNERFIGHTF_4) {
                Turn_Turn();
                p->unknown_24 = CORNERFIGHT_STATE_A;
                *flags &= ~ACTIONTICK_BUSY;
                return 3;
            }
            if (p->unknown_2c & CORNERFIGHTF_2) {
                Turn_Turn();
                p->unknown_24 = CORNERFIGHT_STATE_B;
                *flags &= ~ACTIONTICK_BUSY;
                return 3;
            }
            GetFightModes()->PrefferMode(1, 5.0f);
            GetFightModes()->PrefferMode(2, -5.0f);
            GetFightModes()->FinishMode();
            return 1;
        case CORNERFIGHT_STATE_A:
        {
            uint jump_id;
            switch (p->unknown_3c) {
            case CORNER_0:
                jump_id = 0xa;
                break;
            case CORNER_1:
                jump_id = 9;
                break;
            }
            if (p->unknown_2c & CORNERFIGHTF_8)
                jump_id |= 0x10;
            action_manager.DeriveJob(action_manager.NewJump(jump_id, 0));
            p->unknown_2c = 0;
            p->unknown_24 = CORNERFIGHT_STATE_9;
            return 3;
        }
        case CORNERFIGHT_STATE_B:
        {
            uint strafe_id;
            switch (p->unknown_3c) {
            case CORNER_0:
                strafe_id = 0x93;
                break;
            case CORNER_1:
                strafe_id = 0x8b;
                break;
            }
            if (p->unknown_2c & CORNERFIGHTF_8)
                strafe_id |= 0x100;
            action_manager.DeriveJob(action_manager.NewStrafe(this, 2000, strafe_id, 1.5f, 0));
            p->unknown_2c = 0;
            p->unknown_24 = CORNERFIGHT_STATE_9;
            return 3;
        }
        }
        break;
    }

    case AIACTION_CROUCHFIGHT:
    {
        ai_crouchfight_params *q = (ai_crouchfight_params *)action->params;
        S_vector side;
        b_6b = false;
        b_4d = false;
        visible_ok = false;
        b_4e = false;
        can_fire = true;

        ClearAnimSet();
        if ((script_flags & ESCRIPTF_FOLLOWPLAYER) ||
            (cur_command < instructions.size() && instructions[cur_command].command == CMD_ENTITY_ACTION_FOLLOW)) {
            C_human *player = act_mission->GetGame()->GetPlayer();
            if (player && GetCar() != player->GetCar()) {
                action_manager.DeriveJob(action_manager.NewFollow(player, 1.0f, 3, 0x1a, NULL, 0));
                AIManager.follow.AddFollower(this, player);
                return 3;
            }
        }
        pos = GetFrame()->GetWorldPos();
        other = q->unknown_38->GetFrame()->GetWorldPos();
        v_2c = other - pos;
        float dist2 = v_2c.Square();
        if (unknown_f4c == 2) {
            ai_police_action *police_action = AIManager.police.MamCisloDejAkci(unknown_f54);
            if (police_action) {
                C_human *enemy = (C_human *)q->unknown_38;
                if ((enemy->GetCar() || !police_action->on_foot) && enemy->GetCar() != (C_car *)police_action->suspect_car) {
                    GetFightModes()->PrefferMode(1, -5.0f);
                    GetFightModes()->PrefferMode(0, 5.0f);
                    GetFightModes()->FinishMode();
                    if (!(q->unknown_30 & CROUCHFIGHTF_4)) {
                        if (q->unknown_30 & CROUCHFIGHTF_2)
                            Do_Crouched(false);
                        return 1;
                    }
                    return 3;
                }
            }
        }
        if (dist2 < 1.0f) {
            if (!action_manager.hasAction(AIACTION_STEPAWAY, 0, false) && !action_manager.hasAction(AIACTION_STRAFE, 0, false)) {
                if (rnd(4) != 3)
                    action_manager.AddModifier(action_manager.NewStrafe(this, 1000, 0x40, 0.5f, action->uid));
                else
                    action_manager.AddModifier(action_manager.NewStepAway(q->unknown_38, action->uid));
            }
        } else {
            if (dist2 > WeaponGetMaxRange() * WeaponGetMaxRange() * hit_ratio) {
                Do_Aimed(false);
                GetFightModes()->PrefferMode(1, -5.0f);
                GetFightModes()->PrefferMode(2, -5.0f);
                GetFightModes()->PrefferMode(0, 5.0f);
                GetFightModes()->FinishMode();
                if (!(q->unknown_30 & CROUCHFIGHTF_4)) {
                    if (q->unknown_30 & CROUCHFIGHTF_2)
                        Do_Crouched(false);
                    return 1;
                }
                can_fire = false;
            }
            b_4e = GetSensors()->isVisible(q->unknown_38);
            if (b_4e)
                talkman.Say(2, 20000, 10000, 5000, 0, 0x19, 0);
            if (unknown_11e0 > 0.98f)
                talkman.Say(4, 0, 0, 400, 0, 5, 2);
            if (!b_4e) {
                visible_ok = GetSensors()->isHearable(q->unknown_38, 0, true);
                b_4d = GetSensors()->Sniff(q->unknown_38, &q->unknown_c, NULL, &q->unknown_2c, NULL);
                if (b_4d && q->unknown_2c + 5000 < (uint)act_mission->GetGame()->GetGameTime())
                    b_4d = false;
                if (q->unknown_30 & CROUCHFIGHTF_4)
                    b_6b = true;
                if (!b_4d && !visible_ok && !b_6b) {
                    Do_Aimed(false);
                    if (q->unknown_30 & CROUCHFIGHTF_2)
                        Do_Crouched(false);
                    GetFightModes()->PrefferMode(1, -5.0f);
                    GetFightModes()->PrefferMode(0, 5.0f);
                    GetFightModes()->FinishMode();
                    return 1;
                }
            }
            v_2c.Normalize();
            diff = GetFrame()->GetWorldDir();
            if (q->unknown_30 & CROUCHFIGHTF_8) {
                if (crouching)
                    Do_Crouched(false);
            } else if (!crouching) {
                Do_Crouched(true);
            }
            if (q->unknown_28 + 1000 <= (uint)act_mission->GetGame()->GetGameTime()) {
                q->unknown_20 = GetFightModes()->GetHitStat(1) - q->unknown_1c;
                q->unknown_1c += q->unknown_20;
                q->unknown_24 = act_mission->GetGame()->GetGameTime();
                side = world_up.Cross(diff);
                v_84 = pos - q->unknown_0;
                v_6c = v_84 + side;
                float k1 = 1.0f - v_6c.Square() / q->unknown_18;
                if (k1 < 0.0f)
                    k1 = 0.0f;
                v_6c = v_84 - side;
                float k2 = 1.0f - v_6c.Square() / q->unknown_18;
                if (k2 < 0.0f)
                    k2 = 0.0f;
                v_6c = v_84 + diff;
                float k3 = 1.0f - v_6c.Square() / q->unknown_18;
                if (k3 < 0.0f)
                    k3 = 0.0f;
                v_6c = v_84 - diff;
                float k4 = 1.0f - v_6c.Square() / q->unknown_18;
                if (k4 < 0.0f)
                    k4 = 0.0f;
                float threshold = 0.7f;
                int jump_chance;
                if (!(q->unknown_30 & CROUCHFIGHTF_4)) {
                    if (rnd(8) == 1)
                        q->unknown_0 = pos;
                }
                if (q->unknown_20 > 0.1f) {
                    jump_chance = 2;
                    k3 *= 0.25f;
                    threshold = 0.035f;
                    switch (q->unknown_34) {
                    case 0:
                        k1 -= 0.2f;
                        if (k1 < 0.0f)
                            k1 = 0.0f;
                        break;
                    case 1:
                        k2 -= 0.2f;
                        if (k2 < 0.0f)
                            k2 = 0.0f;
                        break;
                    case 2:
                        k3 -= 0.35f;
                        if (k3 < 0.0f)
                            k3 = 0.0f;
                        break;
                    case 3:
                        k4 -= 0.1f;
                        if (k4 < 0.0f)
                            k4 = 0.0f;
                        break;
                    case 4:
                        k4 += 0.1f;
                        threshold = 0.0f;
                        break;
                    }
                } else {
                    jump_chance = 16;
                    if (rnd(3) != 1) {
                        q->unknown_28 = act_mission->GetGame()->GetGameTime();
                        goto perceive;
                    }
                    float r = rnd(10) * 0.1f;
                    switch (q->unknown_34) {
                    case 0:
                        k3 += r * 0.4f;
                        k2 += 0.05f;
                        k1 += 0.1f;
                        k4 -= 0.15f;
                        break;
                    case 1:
                        k3 += r * 0.4f;
                        k2 += 0.1f;
                        k1 += 0.05f;
                        k4 -= 0.15f;
                        break;
                    case 2:
                        k3 += r * 0.45f;
                        k2 += 0.15f;
                        k1 += 0.15f;
                        k4 -= 0.25f;
                        break;
                    case 3:
                        k3 += r * 0.25f;
                        k2 += 0.15f;
                        k1 += 0.15f;
                        k4 -= 0.2f;
                        break;
                    case 4:
                        k3 += r * 0.25f;
                        k2 += 0.15f;
                        k1 += 0.15f;
                        k4 -= 0.15f;
                        break;
                    }
                }
                {
                    float best = threshold;
                    int pick = CROUCHFIGHT_STATE_4;
                    uint jump_id = 0;
                    uint strafe_flags;
                    if (k1 > best) {
                        best = k1;
                        pick = 0;
                        strafe_flags = 0x13;
                        if (crouching)
                            strafe_flags = 0x17;
                        jump_id = 0xa;
                    }
                    if (k2 > best) {
                        best = k2;
                        pick = 1;
                        strafe_flags = 0xb;
                        if (crouching)
                            strafe_flags = 0xf;
                        jump_id = 9;
                    }
                    if (k3 > best) {
                        best = k3;
                        pick = 2;
                        strafe_flags = 0x23;
                        if (crouching)
                            strafe_flags = 0x27;
                        jump_id = 0;
                    }
                    if (k4 > best) {
                        pick = 3;
                        strafe_flags = 0x43;
                        if (crouching)
                            strafe_flags = 0x47;
                        jump_id = 0;
                    }
                    strafe_flags |= 0x80;
                    q->unknown_28 = act_mission->GetGame()->GetGameTime();
                    q->unknown_34 = pick;
                    q->unknown_20 = 0;
                    if (q->unknown_34 != CROUCHFIGHT_STATE_4) {
                        if (jump_id && rnd(jump_chance) == 1)
                            action_manager.AddModifier(action_manager.NewJump(jump_id, action->uid));
                        else
                            action_manager.AddModifier(action_manager.NewStrafe(this, 2000, strafe_flags, 1.0f, action->uid));
                    }
                }
            }
        perceive:
            if (b_4d)
                other = q->unknown_c;
            if (visible_ok) {
                if (!GetSensors()->Hear(q->unknown_38, &other, NULL, 1))
                    GetSensors()->Hear(q->unknown_38, &other, NULL, 2);
                if (!b_4d) {
                    q->unknown_c = other;
                    q->unknown_2c = act_mission->GetGame()->GetGameTime();
                }
            }
            if (!b_4e && !b_4d && !visible_ok) {
                if (q->unknown_30 & CROUCHFIGHTF_10) {
                    if (GetSensors()->Sniff(q->unknown_38, &other, NULL, NULL, NULL))
                        goto look;
                } else if (q->unknown_2c + 10000 < (uint)act_mission->GetGame()->GetGameTime() &&
                    !action_manager.hasAction(AIACTION_HOSTILECOVERAGE, 0, false)) {
                    std::vector<C_actor *> *watch = new std::vector<C_actor *>;
                    watch->push_back(q->unknown_38);
                    action_manager.AddModifier(action_manager.NewHostileCoverage(this, 4000, watch, action->uid));
                }
            } else {
                action_manager.SignalToChilds(1, action->uid);
            look:
                if (HumanLookTo(this, other, time, true, false)) {
                    *flags &= ~ACTIONTICK_BUSY;
                    v_2c.Normalize();
                    diff = GetFrame()->GetWorldDir();
                    if (!(v_2c.Dot(diff) > 0.96f))
                        return 3;
                }
            }
        }
        if (Can_Aimed())
            Do_Aimed(true);
        if (b_4e && can_fire && CanSafeShoot(q->unknown_38, true, false)) {
            diff = q->unknown_3c->GetWorldPos();
            if (q->unknown_38->GetType() == ACTOR_PLAYER || q->unknown_38->GetType() == ACTOR_ENTITY) {
                C_car *car = ((C_human *)q->unknown_38)->GetCar();
                if (car) {
                    I3D_frame *neck = q->unknown_38->GetFrame()->FindChildFrame("Neck", ENUMF_ALL);
                    if (neck)
                        diff = neck->GetWorldPos();
                    if ((script_flags & ESCRIPTF_BLASTFIRE) && car->GetType() == ACTOR_CAR)
                        car->GetTankPos(diff);
                }
            }
            if (right_hand) {
                v_2c = diff - right_hand->GetWorldPos();
                v_2c.Normalize();
                float aligned = v_2c.Dot(right_hand->GetWorldDir());
                if (aligned < 0.0f)
                    aligned = -aligned;
                if (!(aligned > 0.707f))
                    return 3;
            }
            Do_Shoot_Timed(true, &diff, q->unknown_38);
            Do_Shoot_Timed(false, NULL, NULL);
            return 3;
        }
        if (Can_Aimed())
            Do_Aimed(true);
        return 3;
    }

// The hostile coverage the fight asks for (the original has it written out where it needs it)
#define ADD_HOSTILE_COVERAGE() \
    if (!action_manager.hasAction(AIACTION_HOSTILECOVERAGE, NULL, false)) \
    { \
        std::vector<C_actor *> *covered = new std::vector<C_actor *>; \
        covered->push_back(p->target); \
        action_manager.AddModifier(action_manager.NewHostileCoverage(this, 2000, covered, action->uid)); \
    }
    case AIACTION_NORMALFIGHT:
    {
        // The normal fight (0x5124c5-0x514b1c): p->state is one of twelve states, 0 to 0xb (jump table 0x51ab10)
        ai_normal_fight_params *p = (ai_normal_fight_params *)action->params;
        bool in_range;
        float dist2, limit, len, dot, range;
        ai_character_log *log;
        ai_police_action *police;
        uint strafe;

        can_fire = false;
        b_4e = false;
        b_6b = false;
        visible_ok = true;
        b_4d = false;
        ClearAnimSet();

        // The target was left or hidden from the entity by the script, or the player is in a car it doesn't follow:
        // it follows the player instead
        if ((script_flags & 0x10000) || (cur_command < instructions.size() && instructions[cur_command].command == 0x1012))
        {
            C_human *player = act_mission->GetGame()->GetPlayer();
            if (player && player->GetCar() != GetCar())
            {
                action_manager.DeriveJob(action_manager.NewFollow(player, 1.0f, 3, 0x1a, NULL, 0));
                AIManager.follow.AddFollower(this, player);
                return 3;
            }
        }

        // What the entity senses of the target
        b_47 = GetSensors()->isVisible(p->target);
        if (!b_47)
        {
            b_6b = GetSensors()->isHearable(p->target, 0, true);
            b_4e = GetSensors()->Sniff(p->target, &p->pos_c, &p->dir_18, &p->level_2c, NULL);
        }
        // A police action that has the target in a car tells the entity where it is
        if (unknown_f4c == 2 && (police = AIManager.police.MamCisloDejAkci(unknown_f54)) != NULL &&
            (((C_human *)p->target)->GetCar() || !police->on_foot) &&
            ((C_human *)p->target)->GetCar() != (C_car *)police->suspect_car)
        {
            visible_ok = false;
            b_47 = false;
            b_6b = false;
            b_4e = false;
            p->level_2c = police->last_pos_time;
            if (p->level_2c > 0)
            {
                b_4e = true;
                p->pos_c = police->last_pos;
                p->dir_18 = police->last_dir;
            }
        }
        else if (b_47)
            talkman.Say(2, 0x4e20, 0x2710, 0x1388, 0, 0x19, 0);
        if (unknown_11e0 > 0.98f)
            talkman.Say(4, 0, 0, 0x190, 0, 5, 2);

        switch (p->state)
        {
        case 0:
            // Looks for a way to the target
            rerouted = false;
            if (p->path && p->path->IsBlocked())
            {
                rerouted = true;
                if (p->path->HasBlockedCon())
                    AddBlockedCon(&p->path->blocked);
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            pos = GetFrame()->GetWorldPos();
            other = p->target->GetFrame()->GetWorldPos();
            WeaponGetBestRange();
            if (AIManager.wayfind.FindWaySHORTEST(pos, other, p->wayfind_arg, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->path_mode = 2;
                p->pos = other;
                p->path_time = act_mission->GetGame()->GetGameTime() + 0x5dc;
                p->state = 1;
                break;
            }
            GetFightModes()->PrefferMode(1, 10.0f);
            HumanLookTo(this, other, time, true, false);
            if (unknown_f4c != 2)
            {
                p->state = 8;
                break;
            }
            if (act_mission->GetGame()->GetGameTime() - p->path_time >= 4000)
                Event(this, 0x11, NULL);
            p->state = 1;
            break;

        case 1:
            // The fight
            if (!WeaponIsArmed())
            {
                p->state = 0xb;
                break;
            }
            if (!visible_ok)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = 2;
                PoseNullRotate();
                break;
            }
            if (!b_47)
            {
                log = GetLogs()->GetLog(p->target);
                if (!log)
                {
                    ADD_HOSTILE_COVERAGE();
                    PoseNullRotate();
                    p->state = NORMALFIGHT_STATE_A;
                    if (p->path)
                    {
                        p->path->Destroy();
                        delete p->path;
                    }
                    p->path = NULL;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    break;
                }
                if (log->seen_time + 3000 < act_mission->GetGame()->GetGameTime())
                {
                    // Not seen for three seconds
                    PoseNullRotate();
                    Do_Aimed(false);
                    if (p->turn_time + 250 < act_mission->GetGame()->GetGameTime())
                    {
                        PoseNullRotate();
                        p->turn_time = act_mission->GetGame()->GetGameTime();
                    }
                    if (p->path)
                    {
                        p->path->Destroy();
                        delete p->path;
                    }
                    p->path = NULL;
                    if (b_4e)
                    {
                        p->sense_time = act_mission->GetGame()->GetGameTime();
                        p->state = 2;
                        break;
                    }
                    if (b_6b)
                    {
                        p->sense_time = act_mission->GetGame()->GetGameTime();
                        p->state = 4;
                        break;
                    }
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_A;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    break;
                }
            }

            // Shoots at the target
            pos = GetFrame()->GetWorldPos();
            other = p->target->GetFrame()->GetWorldPos();
            v_2c = other - pos;
            v_2c.y = 0;
            if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
            {
                C_human *human = (C_human *)p->target;
                if (human->GetCar() && human->GetCar()->GetType() == ACTOR_CAR)
                {
                    C_car *car = human->GetCar();
                    if (!GetCar() && car->GetSpeed() < 0.5f && v_2c.Square() < 16.0f)
                    {
                        if (car->IsCarUsable(2) && !(script_flags & 0x80000))
                        {
                            action_manager.DeriveJob(action_manager.NewKickDriver(human, 100.0f, 0.3f, 3, NULL, 0));
                            break;
                        }
                    }
                    if (v_2c.Square() < 25.0f && !car->IsCarUsable(2))
                    {
                        GetFightModes()->PrefferMode(1, 3.0f);
                        b_4d = true;
                    }
                }
            }
            dist2 = v_2c.Square();
            if (dist2 < 1.0f && !action_manager.hasAction(0x15, NULL, false) && !action_manager.hasAction(0x16, NULL, false))
            {
                ai_action *modifier;
                if (rnd(4) != 3)
                    modifier = action_manager.NewStrafe(this, 1000, 0x40, 0.5f, action->uid);
                else
                    modifier = action_manager.NewStepAway(p->target, action->uid);
                action_manager.AddModifier(modifier);
            }
            in_range = false;
            if (WeaponGetMaxRange() * WeaponGetMaxRange() * hit_ratio * 0.8f > dist2)
            {
                in_range = true;
                can_fire = true;
            }
            else if (WeaponGetMaxRange() * WeaponGetMaxRange() * hit_ratio * 1.2f > dist2)
                can_fire = true;
            if (ai_state_flags & 0x10)
            {
                b_4d = true;
                in_range = true;
            }
            visible_ok = CanSafeShoot(p->target, true, false);
            if (b_47 && visible_ok && in_range)
            {
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~1;
            }
            else
            {
                if (p->path && !p->path->IsBlocked() && !p->path->IsFailed() && !b_4d)
                {
                    Do_Crouched(false);
                    v_2c = other - p->pos;
                    dist2 = dist2 * 0.01f;
                    if (dist2 > 4.0f)
                        dist2 = 4.0f;
                    dist2 = dist2 * p->path_range * p->path_range;
                    if (p->path_time < act_mission->GetGame()->GetGameTime() && v_2c.Square() > dist2)
                    {
                        p->path->Destroy();
                        delete p->path;
                        p->path = NULL;
                        p->state = 0;
                    }
                    else
                    {
                        p->path->Tick(time, this, true, !b_47);
                        p->path->Update(this);
                        if (!p->path->GetState())
                        {
                            p->path->Destroy();
                            delete p->path;
                            p->path = NULL;
                        }
                        else
                            *flags &= ~1;
                        if (p->path && p->path->special)
                        {
                            other.y = 0;
                            v_84 = p->path->special->pos - pos;
                            check_seg_special_1 *link = p->path->special;
                            range = link->radius;
                            if (v_84.Square() < range * range)
                            {
                                if (!link->actor)
                                    p->path->special->actor = act_mission->FindActorByName(link->name);
                                p->path->special = NULL;
                                if (p->turn_time + 250 < act_mission->GetGame()->GetGameTime())
                                {
                                    PoseNullRotate();
                                    p->turn_time = act_mission->GetGame()->GetGameTime();
                                }
                            }
                        }
                    }
                }
                else
                {
                    other = p->aim_frame->GetWorldPos();
                    if (HumanLookTo(this, other, time, true, false))
                        *flags &= ~1;
                }
                if (!can_fire)
                {
                    Do_Aimed(false);
                    if (p->turn_time + 250 < act_mission->GetGame()->GetGameTime())
                    {
                        PoseNullRotate();
                        p->turn_time = act_mission->GetGame()->GetGameTime();
                    }
                    if (!p->path)
                        p->state = 0;
                    break;
                }
            }
            if (Can_Aimed())
                Do_Aimed(true);
            diff = p->aim_frame->GetWorldPos();
            if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
            {
                C_car *target_car = ((C_human *)p->target)->GetCar();
                if (target_car)
                {
                    I3D_frame *neck = p->target->GetFrame()->FindChildFrame("Neck", ENUMF_ALL);
                    if (neck)
                        diff = neck->GetWorldPos();
                    if ((script_flags & 0x200000) && target_car->GetType() == ACTOR_CAR)
                        target_car->GetTankPos(diff);
                }
            }
            if (p->turn_time + 250 < act_mission->GetGame()->GetGameTime())
                p->turn_time = act_mission->GetGame()->GetGameTime();
            if (visible_ok)
            {
                if (right_hand)
                {
                    v_2c = diff - right_hand->GetWorldPos();
                    v_2c.Normalize();
                    if (v_2c.Dot(right_hand->GetWorldDir()) > 0.707f)
                    {
                        Do_Shoot_Timed(true, &diff, p->target);
                        Do_Shoot_Timed(false, NULL, NULL);
                    }
                }
                else
                {
                    Do_Shoot_Timed(true, &diff, p->target);
                    Do_Shoot_Timed(false, NULL, NULL);
                }
            }
            if (!p->path)
                p->state = 0;
            break;

        case 0xb:
            // Waits for the weapon
            if (ai_state_flags & 0x10)
                b_4d = true;
            if (WeaponGetReady() > 0.75f)
            {
                p->state = 9;
                break;
            }
            if (!b_47)
            {
                log = GetLogs()->GetLog(p->target);
                if (!log)
                {
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_A;
                    if (p->path)
                    {
                        p->path->Destroy();
                        delete p->path;
                    }
                    p->path = NULL;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    break;
                }
                if (log->seen_time + 2000 < act_mission->GetGame()->GetGameTime())
                {
                    Do_Aimed(false);
                    if (p->turn_time + 150 < act_mission->GetGame()->GetGameTime())
                    {
                        PoseNullRotate();
                        p->turn_time = act_mission->GetGame()->GetGameTime();
                    }
                    if (p->path)
                    {
                        p->path->Destroy();
                        delete p->path;
                    }
                    p->path = NULL;
                    if (b_4e)
                    {
                        p->sense_time = act_mission->GetGame()->GetGameTime();
                        p->state = 2;
                        break;
                    }
                    if (b_6b)
                    {
                        p->sense_time = act_mission->GetGame()->GetGameTime();
                        p->state = 4;
                        break;
                    }
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_A;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    break;
                }
            }
            if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
            {
                C_human *human = (C_human *)p->target;
                if (human->GetCar() && human->GetCar()->GetType() == ACTOR_CAR)
                {
                    C_car *car = human->GetCar();
                    if (!GetCar() && car->GetSpeed() < 0.5f && car->IsCarUsable(2) && !(script_flags & 0x80000))
                    {
                        action_manager.DeriveJob(action_manager.NewKickDriver(human, 100.0f, 0.3f, 3, NULL, 0));
                        break;
                    }
                }
            }
            pos = GetFrame()->GetWorldPos();
            other = p->target->GetFrame()->GetWorldPos();
            v_2c = other - pos;
            v_2c.y = 0;
            diff = GetFrame()->GetWorldDir();
            len = v_2c.Magnitude() + 0.001f;
            v_2c *= 1.0f / len;
            Do_Aimed(len < 1.5f);
            dot = v_2c.Dot(diff);
            if ((b_47 && len < 2.0f) || b_4d)
            {
                if (p->turn_time + 150 < act_mission->GetGame()->GetGameTime())
                {
                    PoseNullRotate();
                    p->turn_time = act_mission->GetGame()->GetGameTime();
                }
                if (dot < unknown_625148)
                {
                    Turn_Turn();
                    *flags &= ~1;
                }
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~1;
                if (!b_4d)
                {
                    if (len > 1.5f)
                    {
                        Go_Front(true);
                        *flags &= ~1;
                    }
                    else if (len > 1.0f)
                    {
                        Go_Front(false);
                        *flags &= ~1;
                    }
                    else
                        Do_Breath();
                }
                else
                    Do_Crouched(true);
                if (dot > unknown_625144 && len < 1.2f)
                {
                    other.y += 1.5f;
                    Do_Breath();
                    Do_Crouched(((C_human *)p->target)->crouching);
                    // The original jumps into case 0x1d's tail here (0x5124a5)
                    Do_Shoot_Timed(true, &other, p->target);
                    Do_Shoot_Timed(false, NULL, NULL);
                    return 3;
                }
                break;
            }
            if (p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                Do_Crouched(false);
                v_2c = other - p->pos;
                limit = p->path_range;
                if (v_2c.Square() > limit * limit)
                {
                    p->path->Destroy();
                    delete p->path;
                    p->path = NULL;
                }
                else
                {
                    p->path->Tick(time, this, true, false);
                    p->path->Update(this);
                    if (!p->path->GetState())
                    {
                        p->path->Destroy();
                        delete p->path;
                        p->path = NULL;
                    }
                    else
                        *flags &= ~1;
                    if (p->path && p->path->special)
                    {
                        other.y = 0;
                        v_84 = p->path->special->pos - pos;
                        check_seg_special_1 *link = p->path->special;
                        range = link->radius;
                        if (v_84.Square() < range * range)
                        {
                            if (!link->actor)
                                p->path->special->actor = act_mission->FindActorByName(link->name);
                            p->path->special = NULL;
                            if (p->turn_time + 250 < act_mission->GetGame()->GetGameTime())
                            {
                                PoseNullRotate();
                                p->turn_time = act_mission->GetGame()->GetGameTime();
                            }
                            break;
                        }
                    }
                    if (p->turn_time + 150 < act_mission->GetGame()->GetGameTime())
                        p->turn_time = act_mission->GetGame()->GetGameTime();
                    break;
                }
            }
            p->state = 0;
            break;

        case 2:
            // Lost sight of the target
            Do_Crouched(false);
            if (b_47)
            {
                *flags &= ~1;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = 1;
                break;
            }
            if (!visible_ok)
            {
                pos = GetFrame()->GetWorldPos();
                other = p->pos_c;
                v_2c = other - pos;
                if (v_2c.Square() < 25.0f && p->sense_time + 8000 < act_mission->GetGame()->GetGameTime())
                {
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_A;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    break;
                }
                if (p->sense_time + 30000 < act_mission->GetGame()->GetGameTime())
                {
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_A;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    break;
                }
            }
            talkman.Say(8, 0x2ee0, 0x1388, 0xfa0, 0, 0x32, 0);
            if (p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->GetState())
                {
                    *flags &= ~1;
                    break;
                }
                GetSensors()->CancelSmellCon(p->target);
                p->state = 6;
                p->sense_time = act_mission->GetGame()->GetGameTime();
                break;
            }
            if (visible_ok)
            {
                if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
                {
                    ai_blob *blob = TraceHuman((C_human *)p->target, 0);
                    if (blob)
                    {
                        if (p->level_2c < blob->time)
                        {
                            Event(p->target, 0xb, blob);
                            if (p->path)
                            {
                                p->path->Destroy();
                                delete p->path;
                            }
                            p->path = NULL;
                            p->state = 3;
                            p->sense_time = act_mission->GetGame()->GetGameTime();
                            break;
                        }
                        delete blob;
                    }
                }
            }
            if (!p->path && p->sense_time + 5000 < act_mission->GetGame()->GetGameTime())
            {
                ADD_HOSTILE_COVERAGE();
                p->state = NORMALFIGHT_STATE_A;
                p->path_time = act_mission->GetGame()->GetGameTime();
                break;
            }
            p->state = 3;
            break;

        case 3:
            // Looks for a way to where the target was heard
            rerouted = false;
            if (p->path && p->path->IsBlocked())
            {
                rerouted = true;
                if (p->path->HasBlockedCon())
                    AddBlockedCon(&p->path->blocked);
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            pos = GetFrame()->GetWorldPos();
            other = p->pos_c;
            if (AIManager.wayfind.FindWaySHORTEST(pos, other, p->wayfind_arg, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->path_mode = 2;
                p->state = 2;
                break;
            }
            ADD_HOSTILE_COVERAGE();
            p->state = NORMALFIGHT_STATE_A;
            p->path_time = act_mission->GetGame()->GetGameTime();
            break;

        case 4:
            // Heard the target
            Do_Crouched(false);
            if (b_47)
            {
                *flags &= ~1;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = 1;
                break;
            }
            if (GetSensors()->Hear(p->target, &p->pos_c, NULL, 2))
            {
                pos = p->pos_c - GetFrame()->GetWorldPos();
                if (pos.Square() < 64.0f && pos.y > unknown_625140 && pos.y < 1.4f)
                {
                    ai_blob *blob = new ai_blob;
                    blob->pos = p->pos_c;
                    blob->dir = pos;
                    blob->dir.Normalize();
                    blob->time = act_mission->GetGame()->GetGameTime();
                    blob->flags = 0;
                    blob->actor = p->target;
                    Event(NULL, 0xb, blob);
                    p->state = 1;
                    break;
                }
                p->sense_time = act_mission->GetGame()->GetGameTime();
                p->dir_18 = p->pos_c - GetFrame()->GetWorldPos();
                p->dir_18.Normalize();
                p->state = 6;
                break;
            }
            if (GetSensors()->Hear(p->target, &p->pos_c, NULL, 1))
            {
                p->sense_time = act_mission->GetGame()->GetGameTime();
                p->dir_18 = p->pos_c - GetFrame()->GetWorldPos();
                p->dir_18.Normalize();
                p->state = 6;
                break;
            }
            p->state = 1;
            break;

        case 5:
            // Looks for a way to where the target was heard, from the other side
            rerouted = false;
            if (p->path && p->path->IsBlocked())
            {
                rerouted = true;
                if (p->path->HasBlockedCon())
                    AddBlockedCon(&p->path->blocked);
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            pos = GetFrame()->GetWorldPos();
            other = p->pos_c;
            if (AIManager.wayfind.FindWaySHORTEST(pos, other, p->wayfind_arg, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->path_mode = 2;
                p->state = 4;
                break;
            }
            ADD_HOSTILE_COVERAGE();
            p->state = NORMALFIGHT_STATE_A;
            p->path_time = act_mission->GetGame()->GetGameTime();
            break;

        case 6:
            // Looks where the target went, strafing and looking aside
            pos = GetFrame()->GetWorldPos() + p->dir_18;
            diff = GetFrame()->GetWorldDir();
            if (diff.Dot(p->dir_18) < 0.05f)
            {
                Turn_Turn();
                *flags &= ~1;
                p->state = 7;
                break;
            }
            strafe = (rnd(0x100) & 0x104) | 0x22;
            action_manager.AddModifier(action_manager.NewStrafe(this, 500, strafe, 1.0f, action->uid));
            action_manager.AddModifier(action_manager.NewSideLook(p->dir_18, 1.0f, 500, action->uid));
            p->state = 7;
            break;

        case 7:
            if (b_47)
            {
                p->state = 1;
                talkman.Say(0, 0, 0, 0, 500, 0x19, 2);
                break;
            }
            if (b_6b)
            {
                p->state = 1;
                break;
            }
            talkman.Say(8, 0x2ee0, 0x1388, 0xfa0, 0, 0x32, 0);
            if (p->sense_time + 2000 < act_mission->GetGame()->GetGameTime())
            {
                PoseNullRotate();
                ADD_HOSTILE_COVERAGE();
                p->state = NORMALFIGHT_STATE_A;
                p->path_time = act_mission->GetGame()->GetGameTime();
                break;
            }
            break;

        case 8:
            // Gives the fight up
            PoseNullRotate();
            GetFightModes()->PrefferMode(0, -1.0f);
            GetFightModes()->FinishMode();
            talkman.Say(9, 0, 0, 0, 0, 0x19, 2);
            return 1;

        case 9:
            // Looks for a way close to the target
            rerouted = false;
            if (p->path && p->path->IsBlocked())
            {
                rerouted = true;
                if (p->path->HasBlockedCon())
                    AddBlockedCon(&p->path->blocked);
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            pos = GetFrame()->GetWorldPos();
            other = p->target->GetFrame()->GetWorldPos();
            len = (other - pos).Magnitude();
            if (AIManager.wayfind.FindWayRUNAWAY_V1(pos, other, len, p->wayfind_arg, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->path_mode = 3;
                p->pos = other;
                p->path_time = act_mission->GetGame()->GetGameTime() + 0x5dc;
                p->state = 1;
                // A return where state 0 breaks: the original keeps the two identical tails apart
                return 3;
            }
            HumanLookTo(this, other, time, true, false);
            GetFightModes()->PrefferMode(1, 1.0f);
            ADD_HOSTILE_COVERAGE();
            p->state = NORMALFIGHT_STATE_A;
            p->path_time = act_mission->GetGame()->GetGameTime();
            break;

        case NORMALFIGHT_STATE_A:
            // Waits for the cover to be taken
            if (unknown_f4c == 2)
            {
                GetFightModes()->PrefferMode(0, 3.0f);
                if (b_47 || b_6b || (b_4e && visible_ok))
                {
                    action_manager.SignalToChilds(1, action->uid);
                    p->state = 1;
                    break;
                }
                if (b_4e || !visible_ok)
                {
                    talkman.Say(8, 0x2ee0, 0x1388, 0x7d0, 0, 0x32, 0);
                    break;
                }
            }
            else if (b_47 || b_6b || b_4e)
            {
                talkman.Say(0, 0, 0, 0x1f4, 0, 0x19, 0x42);
                p->state = 1;
                break;
            }
            if (group_id)
            {
                ai_group *group = AIManager.groups.GetGroup(group_id);
                if (group)
                    group->GetSniff(this, p->target);
            }
            talkman.Say(8, 0x2ee0, 0x1388, 0x7d0, 0, 0x32, 0);
            break;

        default:
            return 0;
        }
        return 3;
    }
#undef ADD_HOSTILE_COVERAGE

    case AIACTION_BARRICADEFIGHT:
    {
        ai_barricadefight_params *p = (ai_barricadefight_params *)action->params;
        bool inside = false;
        pos = GetFrame()->GetWorldPos();
        other = p->target->GetFrame()->GetWorldPos();
        v_2c = other - p->pos;
        float radius = p->radius;
        if (v_2c.Square() < radius * radius)
            inside = true;
        if (action->unknown_10 + 10000 < act_mission->GetGame()->GetGameTime())
            ai_state_flags |= AISTATEF_DISMISSED;
        switch (p->state)
        {
        case BARRICADEFIGHT_STATE_WAIT:
            if (HumanLookTo(this, other, time, true, false))
                *flags &= ~1;
            if (inside)
            {
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
                p->state = BARRICADEFIGHT_STATE_FIGHT;
                if (rnd(3) > 1u)
                    Do_Crouched(true);
            }
            return 3;
        case BARRICADEFIGHT_STATE_FIGHT:
        {
            if (!inside)
            {
                p->state = BARRICADEFIGHT_STATE_WAIT;
                return 3;
            }
            if (HumanLookTo(this, other, time, true, false))
                *flags &= ~1;
            GetLogs()->Tick();
            GetVisLogs()->Tick();
            act_mission->GetGame()->GetSoundArena().GetSounds(this);
            WeaponChoose();
            if (!GetSensors()->isVisible(p->target))
            {
                Do_Aimed(false);
                return 3;
            }
            diff = other - pos;
            float dist2 = diff.Square();
            if (WeaponGetMaxRange() * WeaponGetMaxRange() < dist2)
            {
                Do_Aimed(false);
                return 3;
            }
            if (Can_Aimed())
                Do_Aimed(true);
            if (!CanSafeShoot(p->target, true, true))
                return 3;
            diff = p->target->GetFrame()->GetWorldPos() + S_vector(0.0f, 1.0f, 0.0f);
            if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
            {
                C_human *human = p->target;
                if (human->GetCar())
                {
                    I3D_frame *neck = human->GetFrame()->FindChildFrame("Neck", ENUMF_ALL);
                    if (neck)
                        diff = neck->GetWorldPos();
                }
            }
            if (right_hand)
            {
                v_2c = diff - right_hand->GetWorldPos();
                v_2c.Normalize();
                if (!(v_2c.Dot(right_hand->GetWorldDir()) > 0.707f))
                    return 3;
            }
            Do_Shoot_Timed(true, &diff, p->target);
            Do_Shoot_Timed(false, NULL, NULL);
            return 3;
        }
        }
        return 0;
    }

    case AIACTION_FOLLOWINRAIL:
    {
        ai_followinrail_params *p = (ai_followinrail_params *)action->params;
        if (!GetCar() || GetCar()->GetType() != ACTOR_RAILWAY)
            return 1;
        switch (p->state)
        {
        case FOLLOWINRAIL_STATE_1:
            pos = GetFrame()->GetPos();
            other = p->pos - pos;
            other.y = 0.0f;
            if (other.Square() > 1.0f)
            {
                p->state = FOLLOWINRAIL_STATE_2;
                return 3;
            }
            Go_Front(false);
            *flags &= ~1;
            return 3;
        case FOLLOWINRAIL_STATE_2:
            p->state = FOLLOWINRAIL_STATE_4;
            return 3;
        case FOLLOWINRAIL_STATE_4:
            if (HumanLookTo(this, p->human->GetPos(), time, true, true))
                *flags &= ~1;
            if (GetCar() != p->human->GetCar())
                p->state = FOLLOWINRAIL_STATE_8;
            return 3;
        case FOLLOWINRAIL_STATE_8:
            if (HumanLookTo(this, p->pos, time, true, true))
            {
                *flags &= ~1;
                return 3;
            }
            p->state = FOLLOWINRAIL_STATE_10;
            return 3;
        case FOLLOWINRAIL_STATE_10:
        {
            C_railway *railway = (C_railway *)GetCar();
            if (!railway->isInStop())
                return 3;
            railway->Lock();
            p->state = FOLLOWINRAIL_STATE_20;
            return 3;
        }
        case FOLLOWINRAIL_STATE_20:
        {
            C_railway *railway = (C_railway *)GetCar();
            if (HumanLookTo(this, p->pos, time, true, true))
            {
                *flags &= ~1;
                return 3;
            }
            pos = GetFrame()->GetPos();
            other = p->pos - pos;
            other.y = 0.0f;
            if (other.Square() < 0.09f)
            {
                Use_Actor(GetCar(), 2, 0, 0);
                railway->Unlock();
                return 1;
            }
            *flags &= ~1;
            Go_Front(false);
            return 3;
        }
        }
        return 0;
    }

    case AIACTION_POLICEACTION:
    {
        ai_policeaction_params *p = (ai_policeaction_params *)action->params;
        bool sniffed = false;
        bool heard = false;
        bool same_car = true;
        bool visible = GetSensors()->isVisible(p->target);
        ai_police_action *police_action = AIManager.police.MamCisloDejAkci(unknown_f54);
        if (GetUnknownF4C() != 2 && p->mode == POLICEACTION_MODE_ARREST)
        {
            mafiaIndicators.AddFlags(INDF_SYMBOL);
            mafiaIndicators.SetSymbol(2, visible ? 1.0f : 0.4f);
        }
        if (!visible)
        {
            heard = GetSensors()->isHearable(p->target, 0, true);
            sniffed = GetSensors()->Sniff(p->target, &p->last_pos, &p->last_dir, &p->smell_level, NULL);
        }
        if (police_action)
        {
            C_human *target = p->target;
            if ((target->GetCar() || !police_action->on_foot) && target->GetCar() != police_action->suspect_car)
            {
                same_car = false;
                visible = false;
                heard = false;
                sniffed = false;
                p->smell_level = police_action->last_pos_time;
                if (p->smell_level > 0)
                {
                    sniffed = true;
                    p->last_pos = police_action->last_pos;
                    p->last_dir = police_action->last_dir;
                }
            }
        }
        switch (p->state)
        {
        case POLICEACTION_STATE_FINDWAY:
        {
            rerouted = false;
            if (p->path)
            {
                if (p->path->IsBlocked())
                {
                    rerouted = true;
                    if (p->path->HasBlockedCon())
                        AddBlockedCon(&p->path->blocked);
                    AIManager.wayfind.SetBlockedCons(&blocked_cons);
                }
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            pos = GetFrame()->GetWorldPos();
            other = p->target->GetFrame()->GetWorldPos();
            if (AIManager.wayfind.FindWaySHORTEST(pos, other, p->way_mode, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->target_pos = other;
                p->unknown_28 = act_mission->GetGame()->GetGameTime() + 1000;
                p->state = POLICEACTION_STATE_CHASE;
                return 3;
            }
            p->unknown_30 = act_mission->GetGame()->GetGameTime() + 3000;
            p->state = POLICEACTION_STATE_SEARCH;
            return 3;
        }

        case POLICEACTION_STATE_CHASE:
        {
            pos = GetFrame()->GetWorldPos();
            other = p->target->GetFrame()->GetWorldPos();
            v_2c = other - pos;
            float dist2 = v_2c.Square();
            if (dist2 < 16.0f && AIManager.police.HosiPrkynkujete(p->target))
            {
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~1;
                return 3;
            }
            if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
            {
                C_car *car = p->target->GetCar();
                if (car)
                    car->GetActorSpeed(diff);
                else
                    p->target->GetActorSpeed(diff);
            }
            else
                p->target->GetActorSpeed(diff);
            if (diff.Magnitude() + 0.0001f > 0.5f)
            {
                v_6c = v_2c;
                v_6c.Normalize();
                if (diff.Dot(v_6c) > 0.1f)
                {
                    p->unknown_4c += time;
                    if (p->mode == POLICEACTION_MODE_FINE && p->unknown_4c > 15000)
                        AIManager.police.PlukovnikuRadsiHoZatknemNebudemSeSrat(p->target);
                    if (p->unknown_48 < act_mission->GetGame()->GetGameTime())
                    {
                        if (rnd(2) == 1)
                            talkman.Say(0xf, 0, 0, 0, 0, 100, 0x42);
                        else
                        {
                            I3D_sound *sound = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
                            if (sound)
                            {
                                if (sound_table.ConstructSound(sound, SOUND_UNKNOWN_A3))
                                {
                                    sound->SetLoop(false);
                                    sound->LinkTo(GetFrame(), 0);
                                    sound->SetOn(true);
                                    sound->Update();
                                    act_mission->GetGame()->Play3DSound(sound);
                                }
                                else
                                    sound->Release();
                            }
                        }
                        diff = GetFrame()->GetWorldPos();
                        act_mission->GetGame()->GetShvestky()->VasekSelChlastatNaOslavu(p->target, diff, 30.0f, true,
                            true);
                        p->unknown_48 = act_mission->GetGame()->GetGameTime() + rnd(3000) + 4000;
                    }
                }
            }
            C_human *target = p->target;
            if (p->mode == POLICEACTION_MODE_FINE && target->GetCar() && target->GetCar()->GetType() == ACTOR_CAR &&
                target->GetCar()->GetSpeed() < 1.0f && dist2 < unknown_62513c)
            {
                if (p->unknown_50 + 5000 < act_mission->GetGame()->GetGameTime())
                {
                    p->unknown_54++;
                    talkman.Say(0xe, 0, 0, 0, 0, 100, 0x42);
                    p->unknown_50 = act_mission->GetGame()->GetGameTime();
                    AIManager.police.PanoveJaUzHoVarovalZmetka(p->target, this);
                    if (p->unknown_54 > 3 && p->unknown_50 + 7000 > act_mission->GetGame()->GetGameTime())
                    {
                        AIManager.police.PlukovnikuRadsiHoZatknemNebudemSeSrat(p->target);
                        return 3;
                    }
                }
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~1;
                return 3;
            }
            if (p->mode == POLICEACTION_MODE_ARREST && target->GetCar() && target->GetCar()->GetType() == ACTOR_CAR)
            {
                C_car *car = target->GetCar();
                if (!GetCar() && car->GetSpeed() < 0.5f)
                {
                    if (!AIManager.police.HosiPrkynkujete(p->target) && car->IsCarUsable(2))
                    {
                        action_manager.DeriveJob(action_manager.NewKickDriver(target, 100.0f, 0.3f, 3, NULL, 0));
                        return 3;
                    }
                }
                if (dist2 < 16.0f && !car->IsCarUsable(2))
                {
                    if (HumanLookTo(this, other, time, true, false))
                        *flags &= ~1;
                    return 3;
                }
            }
            ai_character_log *log = GetLogs()->GetLog(p->target);
            if (!log)
            {
                p->state = POLICEACTION_STATE_SEARCH;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                PoseNullRotate();
                return 3;
            }
            if (!same_car)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = POLICEACTION_STATE_GOTO_LAST;
                p->unknown_30 = act_mission->GetGame()->GetGameTime();
                PoseNullRotate();
                return 3;
            }
            if (!visible && log->seen_time + 2000 < act_mission->GetGame()->GetGameTime())
            {
                Do_Aimed(false);
                PoseNullRotate();
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                if (sniffed)
                {
                    p->unknown_30 = act_mission->GetGame()->GetGameTime();
                    p->state = POLICEACTION_STATE_GOTO_LAST;
                    return 3;
                }
                if (heard)
                {
                    p->unknown_30 = act_mission->GetGame()->GetGameTime();
                    p->state = POLICEACTION_STATE_HEARD;
                    return 3;
                }
                p->state = POLICEACTION_STATE_SEARCH;
                return 3;
            }
            if (dist2 < 1.0f && p->target->IsReady() && !GetCar() && !p->target->GetCar())
            {
                p->unknown_30 = act_mission->GetGame()->GetGameTime() + 800;
                p->state = POLICEACTION_STATE_ARREST_PLACE;
                if (p->mode == POLICEACTION_MODE_ARREST)
                {
                    if (p->target->inventory.GetWeaponInRightHand())
                        talkman.Say(0x11, 0, 0, 1000, 0, 100, 0x46);
                    else
                        talkman.Say(0x10, 0, 0, 1000, 0, 100, 0x46);
                }
                AIManager.police.SrackyPryc();
                AIManager.police.MamHoZmrdaUzHoNechte(p->target, this);
                AIManager.police.MakamSefe(true);
                if (p->target->GetType() != ACTOR_PLAYER)
                    return 3;
                AIManager.police.VseckyUbozakyStopni(this, p->target);
                ((C_player *)p->target)->LockControls(true);
                p->target->EraseDynColls();
                EraseDynColls();
                act_mission->GetGame()->GetShvestky()->SetUnknown38(true);
                act_mission->GetGame()->GetShvestky()->DobreMiPokuril_MuzeJitDom(p->target, true);
                C_railway::SetSalinaVKine(true);
                return 3;
            }
            if (dist2 < 9.0f && !p->target->IsReady())
            {
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~1;
                return 3;
            }
            if (p->target->GetCar() && dist2 < 9.0f)
            {
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~1;
                return 3;
            }
            uint seen = log->shot_time;
            if (act_mission->GetGame()->GetGameTime() - seen < 2000 && seen > 0)
            {
                AIManager.police.PlukovnikuRadsiHoSejmemNebudemSeSrat(p->target);
                return 3;
            }
            // dist2 takes how far the target may have moved from where the way leads (PC and PS2 both copy the
            // squared distance away here and put the tolerance in its place)
            float dist = dist2;
            dist2 = dist2 > 100.0f ? 9.0f : 1.0f;
            if (!p->path || p->path->IsBlocked() || p->path->IsFailed())
            {
                p->state = 0;
                return 3;
            }
            Do_Crouched(false);
            v_2c = other - p->target_pos;
            if (p->unknown_28 < act_mission->GetGame()->GetGameTime() && v_2c.Square() > dist2)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = 0;
                return 3;
            }
            p->path->Tick(time, this, dist > 4.0f, !visible);
            p->path->Update(this);
            if (p->path->GetState())
                *flags &= ~1;
            if (p->path->special)
            {
                other.y = 0.0f;
                v_84 = p->path->special->pos - pos;
                check_seg_special_1 *node = p->path->special;
                float node_radius = node->radius;
                if (v_84.Square() < node_radius * node_radius)
                {
                    if (!node->actor)
                        p->path->special->actor = act_mission->FindActorByName(node->name);
                    p->path->special = NULL;
                }
            }
            return 3;
        }

        case POLICEACTION_STATE_GOTO_LAST:
        {
            Do_Crouched(false);
            if (visible)
            {
                *flags &= ~1;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->unknown_48 += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                return 3;
            }
            if (!same_car)
            {
                pos = GetFrame()->GetWorldPos();
                other = p->last_pos;
                v_2c = other - pos;
                if (v_2c.Square() < 25.0f && p->unknown_30 + 8000 < act_mission->GetGame()->GetGameTime())
                {
                    p->state = POLICEACTION_STATE_SEARCH;
                    return 3;
                }
                if (p->unknown_30 + 30000 < act_mission->GetGame()->GetGameTime())
                {
                    p->state = POLICEACTION_STATE_SEARCH;
                    p->unknown_28 = act_mission->GetGame()->GetGameTime();
                    return 3;
                }
            }
            if (p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->GetState())
                {
                    *flags &= ~1;
                    return 3;
                }
                p->state = POLICEACTION_STATE_TURN;
                p->unknown_30 = act_mission->GetGame()->GetGameTime();
                GetSensors()->CancelSmellCon(p->target);
                return 3;
            }
            if (same_car && (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY))
            {
                ai_blob *blob = TraceHuman(p->target, NULL);
                if (blob)
                {
                    if (p->smell_level < blob->time)
                    {
                        Event(p->target, ENTITY_EVENT_SNIFF, blob);
                        if (p->path)
                        {
                            p->path->Destroy();
                            delete p->path;
                        }
                        p->path = NULL;
                        p->state = POLICEACTION_STATE_3;
                        return 3;
                    }
                    delete blob;
                }
            }
            if (!p->path && p->unknown_30 + 5000 < act_mission->GetGame()->GetGameTime())
            {
                p->state = POLICEACTION_STATE_SEARCH;
                p->unknown_4c += 5000;
                return 3;
            }
            if (!sniffed)
            {
                p->state = POLICEACTION_STATE_SEARCH;
                return 3;
            }
            p->state = POLICEACTION_STATE_3;
            return 3;
        }

        case POLICEACTION_STATE_3:
        {
            rerouted = false;
            if (p->path)
            {
                if (p->path->IsBlocked())
                {
                    rerouted = true;
                    if (p->path->HasBlockedCon())
                        AddBlockedCon(&p->path->blocked);
                    AIManager.wayfind.SetBlockedCons(&blocked_cons);
                }
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            pos = GetFrame()->GetWorldPos();
            other = p->last_pos;
            if (AIManager.wayfind.FindWaySHORTEST(pos, other, p->way_mode, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->state = POLICEACTION_STATE_GOTO_LAST;
                return 3;
            }
            GetSensors()->CancelSmellCon(p->target);
            p->state = POLICEACTION_STATE_SEARCH;
            return 3;
        }

        case POLICEACTION_STATE_HEARD:
        {
            Do_Crouched(false);
            if (visible)
            {
                *flags &= ~1;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->unknown_48 += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                return 3;
            }
            if (GetSensors()->Hear(p->target, &p->last_pos, NULL, 2))
            {
                AIManager.police.PlukovnikuRadsiHoSejmemNebudemSeSrat(p->target);
                return 1;
            }
            if (GetSensors()->Hear(p->target, &p->last_pos, NULL, 1))
            {
                p->unknown_30 = act_mission->GetGame()->GetGameTime();
                p->last_dir = p->last_pos - GetFrame()->GetWorldPos();
                p->last_dir.Normalize();
                p->state = POLICEACTION_STATE_TURN;
                return 3;
            }
            p->unknown_48 += 2000;
            p->state = POLICEACTION_STATE_CHASE;
            return 3;
        }

        case POLICEACTION_STATE_5:
        {
            rerouted = false;
            if (p->path)
            {
                if (p->path->IsBlocked())
                {
                    rerouted = true;
                    if (p->path->HasBlockedCon())
                        AddBlockedCon(&p->path->blocked);
                    AIManager.wayfind.SetBlockedCons(&blocked_cons);
                }
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            pos = GetFrame()->GetWorldPos();
            other = p->last_pos;
            if (AIManager.wayfind.FindWaySHORTEST(pos, other, p->way_mode, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->unknown_30 = act_mission->GetGame()->GetGameTime();
                p->state = POLICEACTION_STATE_HEARD;
                return 3;
            }
            p->state = POLICEACTION_STATE_SEARCH;
            return 3;
        }

        case POLICEACTION_STATE_TURN:
        {
            pos = GetFrame()->GetWorldPos() + p->last_dir;
            diff = GetFrame()->GetWorldDir();
            if (diff.Dot(p->last_dir) < 0.05f)
            {
                Turn_Turn();
                *flags &= ~1;
                p->state = POLICEACTION_STATE_LOOK;
                p->unknown_30 = act_mission->GetGame()->GetGameTime();
                return 3;
            }
            uint strafe = (rnd(0x100) & (STRAFEF_STANDUP | STRAFEF_CROUCH)) | STRAFEF_FRONT | STRAFEF_RUN;
            action_manager.AddModifier(action_manager.NewStrafe(this, 1000, strafe, 1.0f, action->uid));
            action_manager.AddModifier(action_manager.NewSideLook(p->last_dir, 1.0f, 500, action->uid));
            p->state = POLICEACTION_STATE_LOOK;
            return 3;
        }

        case POLICEACTION_STATE_LOOK:
            if (visible)
            {
                p->unknown_48 += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                return 3;
            }
            if (heard)
            {
                p->unknown_48 += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                return 3;
            }
            if (p->unknown_30 + 3000 < act_mission->GetGame()->GetGameTime())
            {
                p->state = POLICEACTION_STATE_SEARCH;
                p->unknown_4c += 5000;
                return 3;
            }
            return 3;

        case POLICEACTION_STATE_WAIT:
            p->unknown_4c += time;
            if (p->unknown_30 < act_mission->GetGame()->GetGameTime())
            {
                p->unknown_48 += 2000;
                p->state = POLICEACTION_STATE_CHASE;
            }
            return 3;

        case POLICEACTION_STATE_SEARCH:
        {
            ai_action *modifier;
            if (visible || heard || (sniffed && same_car))
            {
                p->unknown_48 += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                action_manager.SignalToChilds(1, action->uid);
                return 3;
            }
            p->unknown_4c += time;
            p->unknown_3c += time;
            if (p->unknown_40 < p->unknown_3c)
            {
                switch (rnd(5))
                {
                case 0:
                case 1:
                    diff = GetFrame()->GetWorldDir();
                    v_2c = CrossUp(diff);
                    modifier = action_manager.NewSideLook(v_2c, 1.0f, 1000, action->uid);
                    break;
                case 2:
                case 3:
                    diff = GetFrame()->GetWorldDir();
                    v_2c = UpCross(diff);
                    modifier = action_manager.NewSideLook(v_2c, 1.0f, 1000, action->uid);
                    break;
                case 4:
                    diff = GetFrame()->GetWorldDir();
                    modifier = action_manager.NewBackLook(diff, 2000, true, action->uid);
                    break;
                }
                action_manager.NewModifier(modifier);
                p->unknown_3c = 0;
                p->unknown_40 = rnd(10000);
            }
            return 3;
        }

        case POLICEACTION_STATE_ARREST_PLACE:
        {
            S_vector offset;
            p->target->Do_WeaponDrop();
            if (p->unknown_30 > act_mission->GetGame()->GetGameTime())
                return 3;
            WeaponChoose(8);
            if (p->target->vehicle_action)
                return 2;
            action_manager.SignalToChilds(0x80, action->uid);
            other = p->target->GetFrame()->GetWorldPos();
            v_2c = GetFrame()->GetWorldPos();
            if (other.y > v_2c.y)
                v_2c.y = other.y;
            else
                other.y = v_2c.y;
            diff = v_2c - other;
            diff.y = 0.0f;
            diff.Normalize();
            p->target->PoseNullRotate();
            switch (p->mode)
            {
            case POLICEACTION_MODE_FINE:
            {
                // The officer holsters (PS2 the same); the offset turns by 0.196 until the line from the target is
                // free, at most 32 times (PS2 starts the hit at 666 and tests it before the count)
                Do_Holster();
                uint i = 0;
                tDynamicCollObject *hit = (tDynamicCollObject *)666;
                offset = diff * 1.5692892f;
                while (hit && i < 32)
                {
                    v_2c = other + offset;
                    hit = gifCollision.TestLineHDynamic(other + S_vector(0.0f, 0.75f, 0.0f), v_2c - other, NULL, NULL,
                        0x54002);
                    if (hit)
                        AIManager.RotateVect(offset, 0.196f);
                    i++;
                }
                diff = v_2c - other;
                diff.y = 0.0f;
                diff.Normalize();
                AIManager.RotateVect(diff, 0.09948f);
                break;
            }
            case POLICEACTION_MODE_ARREST:
            {
                uint i = 0;
                tDynamicCollObject *hit = (tDynamicCollObject *)666;
                offset = diff * 1.16636f;
                while (hit && i < 32)
                {
                    v_2c = other + offset;
                    hit = gifCollision.TestLineHDynamic(other + S_vector(0.0f, 0.75f, 0.0f), v_2c - other, NULL, NULL,
                        0x54002);
                    if (hit)
                        AIManager.RotateVect(offset, 0.196f);
                    i++;
                }
                diff = v_2c - other;
                diff.y = 0.0f;
                diff.Normalize();
                AIManager.RotateVect(diff, 0.3213f);
                break;
            }
            }
            p->target->GetFrame()->SetWorldPos(other);
            p->target->GetFrame()->SetWorldDir(diff, 0.0f);
            p->target->GetFrame()->Update();
            p->target->SetDir(other);
            p->target->SetDir(diff);
            this->pos = v_2c;           // C_actor's (the local pos shadows it)
            dir = -diff;
            GetFrame()->SetWorldPos(v_2c);
            GetFrame()->SetWorldDir(-diff, 0.0f);
            p->state = POLICEACTION_STATE_ARREST;
            p->unknown_30 = 0;
            return 3;
        }

        case POLICEACTION_STATE_ARREST:
        {
            uint length_this;
            uint length_target;
            if (p->unknown_30 > act_mission->GetGame()->GetGameTime())
            {
                Do_Breath();
                p->target->Do_Breath();
                return 3;
            }
            *flags &= ~1;
            act_mission->GetGame()->GetCamera().CumNaNe(this, p->target);
            switch (p->mode)
            {
            case POLICEACTION_MODE_FINE:
                p->target->Do_Holster();
                // STRING: GAME 0x634f94
                length_this = Do_PlayAnim("PolicajtPokutujici.I3D", true, true);
                // STRING: GAME 0x634f7c
                length_target = p->target->Do_PlayAnim("PolicajtPokutovany.I3D", true, true);
                break;
            case POLICEACTION_MODE_ARREST:
                // STRING: GAME 0x634f64
                length_this = Do_PlayAnim("PolicajtZatykajici.I3D", true, true);
                // STRING: GAME 0x634f4c
                length_target = p->target->Do_PlayAnim("PolicajtZatykany.I3D", true, true);
                break;
            }
            p->unknown_30 = length_this > length_target ? length_this : length_target;
            p->unknown_30 += act_mission->GetGame()->GetGameTime();
            if (p->mode == POLICEACTION_MODE_ARREST)
                AIManager.police.PlukovnikuMamZmrdaPlayera();
            p->state = POLICEACTION_STATE_END;
            return 3;
        }

        case POLICEACTION_STATE_END:
            if (!(act_mission->GetGame()->GetGameTime() > p->unknown_30))
            {
                *flags &= ~1;
                return 3;
            }
            AIManager.police.MakamSefe(false);
            if (p->mode == POLICEACTION_MODE_FINE)
                ((C_player *)p->target)->LockControls(false);
            if (p->target->GetType() == ACTOR_PLAYER)
            {
                p->target->CreateDynColls();
                CreateDynColls();
                AIManager.police.VseckyUbozakyRozejdi(this, p->target);
                AIManager.police.SrackyPryc();
                C_railway::SetSalinaVKine(false);
                act_mission->GetGame()->GetCamera().Unlock(false);
                act_mission->GetGame()->GetShvestky()->SetUnknown38(false);
                act_mission->GetGame()->ScoreSet(act_mission->GetGame()->GetScore() - 1000);
            }
            Event(this, ENTITY_EVENT_POLICE_NOCAR, NULL);
            return 1;
        }
        return 0;
    }

    case AIACTION_SEARCH:
        {
            ai_search_params *params = (ai_search_params *)action->params;
            if (action->unknown_18 && (action->unknown_18 & AIACTIONF_UNKNOWN_1))
            {
                PoseNullRotate();
                return 1;
            }
            Do_Aimed(false);
            switch (params->state)
            {
            case 0:
                rerouted = false;
                if (params->path && params->path->IsBlocked())
                {
                    rerouted = true;
                    if (params->path->HasBlockedCon())
                        AddBlockedCon((blocked_con *)((char *)params->path + 0x48));
                    AIManager.wayfind.SetBlockedCons(&blocked_cons);
                }
                if (params->path)
                {
                    params->path->Destroy();
                    delete params->path;
                    params->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                {
                    ai_check_search *search = new ai_check_search;
                    search->pos = pos;
                    search->dir = GetFrame()->GetWorldDir();
                    search->center = params->pos;
                    search->max_dist_2 = 2.0f;
                    search->max_center_dist_2 = params->unknown_18;
                    search->best_weight = -66666.0f;
                    search->best_node = -1;
                    bool found = AIManager.wayfind.FindWaySEARCH(search, params->unknown_24, 7, rerouted);
                    delete search;
                    if (found)
                    {
                        params->path = AIManager.wayfind.GetOptimalPath();
                        params->path->GetNextNormalWaypoint(pos, false);
                        params->state = 1;
                        return 3;
                    }
                }
                params->unknown_1c = act_mission->GetGame()->GetGameTime() + rnd(2000) + 2000;
                params->unknown_28 = 0;
                params->unknown_2c = 0;
                params->state = 4;
                return 3;
            case 1:
                pos = GetFrame()->GetWorldPos();
                if (params->path && !params->path->IsBlocked() && !params->path->IsFailed())
                {
                    Do_Crouched(false);
                    params->path->Tick(time, this, true, true);
                    params->path->Update(this);
                    if (params->path->GetState())
                    {
                        *flags &= ~1;
                        if (params->path->special)
                        {
                            other.y = 0.0f;
                            v_84 = params->path->special->pos - pos;
                            if (v_84.Square() < params->path->special->radius * params->path->special->radius)
                            {
                                if (!params->path->special->actor)
                                    params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                                params->path->special = NULL;
                                return 3;
                            }
                        }
                        return 3;
                    }
                    params->unknown_1c = act_mission->GetGame()->GetGameTime() + rnd(2000) + 2000;
                    params->unknown_28 = 0;
                    params->unknown_2c = 0;
                    params->state = 4;
                    params->path->Destroy();
                    delete params->path;
                    params->path = NULL;
                    return 3;
                }
                params->state = 0;
                return 3;
            case 2:
                pos = GetFrame()->GetWorldPos();
                if (params->path && !params->path->IsBlocked() && !params->path->IsFailed())
                {
                    Do_Crouched(false);
                    params->path->Tick(time, this, true, false);
                    params->path->Update(this);
                    if (params->path->GetState())
                        *flags &= ~1;
                    if (params->path->special)
                    {
                        other.y = 0.0f;
                        v_84 = params->path->special->pos - pos;
                        if (v_84.Square() < params->path->special->radius * params->path->special->radius)
                        {
                            if (!params->path->special->actor)
                                params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                            params->path->special = NULL;
                            return 3;
                        }
                    }
                }
                params->state = 3;
                return 3;
            case 3:
                rerouted = false;
                if (params->path && params->path->IsBlocked())
                {
                    rerouted = true;
                    if (params->path->HasBlockedCon())
                        AddBlockedCon((blocked_con *)((char *)params->path + 0x48));
                    AIManager.wayfind.SetBlockedCons(&blocked_cons);
                }
                if (params->path)
                {
                    params->path->Destroy();
                    delete params->path;
                    params->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                other = params->pos2;
                if (AIManager.wayfind.FindWaySHORTEST(pos, other, params->unknown_24, rerouted))
                {
                    params->path = AIManager.wayfind.GetOptimalPath();
                    params->path->GetNextNormalWaypoint(pos, false);
                    params->state = 2;
                    return 3;
                }
                params->unknown_1c = act_mission->GetGame()->GetGameTime() + rnd(2000) + 2000;
                params->unknown_28 = 0;
                params->unknown_2c = 0;
                params->state = 4;
                return 3;
            case 4:
                if (params->unknown_1c < act_mission->GetGame()->GetGameTime())
                {
                    params->state = 1;
                    return 3;
                }
                params->unknown_28 += time;
                params->unknown_2c += time;
                if (rnd(10000) < params->unknown_28)
                {
                    ai_action *look;
                    switch (rnd(2))
                    {
                    case 0:
                        pos = GetFrame()->GetWorldDir();
                        other = CrossUp(pos);
                        look = action_manager.NewSideLook(other, 1.0f, 1000, action->uid);
                        break;
                    case 1:
                        pos = GetFrame()->GetWorldDir();
                        other = UpCross(pos);
                        look = action_manager.NewSideLook(other, 1.0f, 1000, action->uid);
                        break;
                    }
                    action_manager.NewModifier(look);
                    params->unknown_28 = 0;
                    return 3;
                }
                if (rnd(16000) != params->unknown_2c)
                    return 3;
                pos = GetFrame()->GetWorldDir();
                action_manager.NewModifier(action_manager.NewBackLook(pos, 2000, true, action->uid));
                params->unknown_2c = 0;
                return 3;
            }
        }
    case AIACTION_KICKDRIVER:
        {
            S_vector target_pos;
            S_vector seat_dir;
            S_vector diff;
            S_vector2 flat;
            ai_kickdriver_params *params = (ai_kickdriver_params *)action->params;
            if (params->state == 1)
            {
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
                params->state = 2;
                return 3;
            }
            if (params->state == 2)
            {
                target_pos = params->human->GetFrame()->GetWorldPos();
                if (params->human->vehicle_action && HumanLookTo(this, target_pos, time, true, false))
                {
                    *flags &= ~1;
                    return act_mission->GetGame()->GetGameTime() - action->unknown_10 > 5000 ? 1 : 3;
                }
                return act_mission->GetGame()->GetGameTime() - action->unknown_10 > 5000 ? 1 : 3;
            }
            ai_character_log *log = GetLogs()->GetLog(params->human);
            if (!log)
                return 1;
            if (act_mission->GetGame()->GetGameTime() - log->seen_time > 20000)
                return 1;
            if (GetCar())
            {
                Use_Actor(GetCar(), 2, 0, 0);
                return 3;
            }
            if (!params->human->GetCar())
                return 1;
            if (params->human->GetCar()->GetType() != ACTOR_CAR)
                return 1;
            if (params->car != params->human->GetCar())
                return 1;
            int seat = -1;
            for (uint i = 0; i < params->car->GetNumSeats(); i++)
            {
                if (params->car->GetOwner(i) == params->human)
                    seat = i;
            }
            if (seat == -1)
                return 1;
            if (!params->car->GetPlacementFromTCK1(seat, target_pos, seat_dir, false))
                return 1;
            params->car = params->human->GetCar();
            diff = GetFrame()->GetWorldPos() - params->human->GetFrame()->GetWorldPos();
            if (diff.Square() > params->unknown_c)
                return 1;
            diff = GetFrame()->GetWorldPos() - target_pos;
            flat.x = diff.x;
            flat.y = diff.z;
            float flat_sq = flat.Square();
            if (flat_sq < params->unknown_10)
                goto throw_out;
            if (flat_sq < 25.0f && !params->car->IsCarUsable(2))
            {
                if (action_manager.hasAction(AIACTION_NORMALFIGHT, NULL, false))
                    return 1;
                if (action_manager.hasAction(AIACTION_CROUCHFIGHT, NULL, false))
                    return 1;
                if (action_manager.hasAction(AIACTION_CORNERFIGHT, NULL, false))
                    return 1;
                if (action_manager.hasAction(AIACTION_FIRE, NULL, false))
                    return 1;
                if (action_manager.hasAction(AIACTION_POLICEACTION, NULL, false))
                    return 1;
            throw_out:
                if (HumanLookTo(this, target_pos + seat_dir, time, true, false))
                {
                    *flags &= ~1;
                    return 3;
                }
                Do_ThrowCocotFromCar(params->car, seat);
                params->state = 1;
                return 3;
            }
            if (action->unknown_10 && params->path && !params->path->IsBlocked() && !params->path->IsFailed())
            {
                diff = target_pos - params->pos;
                diff.y = 0.0f;
                float sq = diff.Square();
                if (sq > params->unknown_10)
                {
                    if (flat.Square() > 16.0f)
                    {
                        if (sq > 4.0f)
                        {
                            params->path->Destroy();
                            delete params->path;
                            params->path = NULL;
                            if (HumanLookTo(this, target_pos, time, true, false))
                                *flags &= ~1;
                            return 3;
                        }
                    }
                    else if (params->path)
                    {
                        params->path->Destroy();
                        delete params->path;
                        params->path = NULL;
                        if (HumanLookTo(this, target_pos, time, true, false))
                            *flags &= ~1;
                        if (action->unknown_10 + 400 >= act_mission->GetGame()->GetGameTime())
                            return 3;
                        goto restart_path;
                    }
                }
                params->path->Tick(time, this, true, true);
                params->path->Update(this);
                if (params->path->special)
                {
                    other.y = 0.0f;
                    other = params->path->special->pos - pos;
                    if (other.Square() < params->path->special->radius * params->path->special->radius)
                    {
                        if (!params->path->special->actor)
                            params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                        params->path->special = NULL;
                        return 3;
                    }
                }
                if (params->path->GetState())
                {
                    *flags &= ~1;
                    return 3;
                }
                goto restart_path;
            }
            if (params->path && params->path->IsBlocked())
            {
                if (params->path)
                {
                    if (params->path->HasBlockedCon())
                        AddBlockedCon((blocked_con *)((char *)params->path + 0x48));
                    params->path->Destroy();
                    delete params->path;
                    params->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                AIManager.wayfind.FindWaySHORTEST(pos, target_pos, params->unknown_14, true);
                params->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
                if (!params->path)
                    return 3;
                params->path->GetNextNormalWaypoint(pos, false);
                return 3;
            }
            if ((params->path && params->path->IsFailed())
                || action->unknown_10 + 1000 < act_mission->GetGame()->GetGameTime())
            {
            restart_path:
                if (params->path)
                {
                    params->path->Destroy();
                    delete params->path;
                    params->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.FindWaySHORTEST(pos, target_pos, params->unknown_14, false);
                params->path = AIManager.wayfind.GetOptimalPath();
                action->unknown_10 = act_mission->GetGame()->GetGameTime();
                if (!params->path)
                    return 3;
                params->path->GetNextNormalWaypoint(pos, false);
                params->pos = target_pos;
                return 3;
            }
            if (HumanLookTo(this, target_pos, time, true, false))
                *flags &= ~1;
            return 3;
        }
    case AIACTION_HOSTILECOVERAGE:
        {
            ai_hostilecoverage_params *params = (ai_hostilecoverage_params *)action->params;
            if (action->unknown_18 && (action->unknown_18 & AIACTIONF_UNKNOWN_1))
            {
                PoseNullRotate();
                return 1;
            }
            if (GetCar())
                return 3;
            uint now = act_mission->GetGame()->GetGameTime();
            switch (params->state)
            {
            case 0:
                PoseNullRotate();
                if (params->unknown_78 > 0.7f)
                {
                    params->state = 1;
                    break;
                }
                if (params->unknown_78 < -0.7f)
                {
                    Turn_Turn();
                    params->state = 2;
                }
                params->state = 3;
                return 3;
            case 1:
                v_2c = ((I3D_frame *)unknown_11cc)->GetWorldPos() + params->unknown_5c * 10.0f;
                if (aimed)
                    PoseSetPoseAimed(v_2c);
                else
                    PoseSetPoseNormal(v_2c);
                params->state = 4;
                return 3;
            case 2:
                v_2c = ((I3D_frame *)unknown_11cc)->GetWorldPos() + params->unknown_5c * 10.0f;
                if (aimed)
                    PoseSetPoseAimed(v_2c);
                else
                    PoseSetPoseNormal(v_2c);
                params->state = 4;
                return 3;
            case 3:
                other = ((I3D_frame *)unknown_11cc)->GetWorldPos() + params->unknown_5c * 10.0f;
                if (HumanLookTo(this, other, time, true, false))
                {
                    *flags &= ~1;
                    return 3;
                }
                params->state = 4;
                break;
            }
            pos = ((I3D_frame *)unknown_11cc)->GetWorldPos();
            other = ((I3D_frame *)unknown_11cc)->GetWorldDir();
            diff = params->coverage.pos - pos;
            if (diff.Square() > 0.25f)
            {
                params->coverage.Compute(pos);
                if (params->actors)
                {
                    for (uint i = 0; i < params->actors->size(); i++)
                    {
                        if (GetSensors()->Sniff((*params->actors)[i], &v_2c, NULL, NULL, NULL))
                        {
                            ai_character_log *log = GetLogs()->GetLog((*params->actors)[i]);
                            v_2c -= pos;
                            v_2c.y = 0.0f;
                            v_2c.Normalize();
                            if (log)
                                params->coverage.Preffer(v_2c, log->ohrozeni, true);
                            else
                                params->coverage.Preffer(v_2c, 1.0f, true);
                        }
                        v_2c = (*params->actors)[i]->GetFrame()->GetWorldPos() - pos;
                        v_2c.y = 0.0f;
                        v_2c.Normalize();
                        params->coverage.Preffer(v_2c, 0.6f, true);
                    }
                }
            }
            params->coverage.Tick(pos, other);
            if (now <= params->unknown_68)
                return 3;
            uint look = params->coverage.GetLook(v_2c);
            params->unknown_68 = now + rnd(params->unknown_6c) + params->unknown_6c;
            if (look == params->unknown_70)
                return 3;
            params->state = 0;
            params->unknown_5c = v_2c;
            params->unknown_5c.y = 0.0f;
            params->unknown_70 = look;
            params->unknown_78 = other.Dot(v_2c);
            return 3;
        }
    case AIACTION_CARJUMP:
        {
            ai_carjump_params *params = (ai_carjump_params *)action->params;
            S_vector velocity;
            S_vector to_car;
            S_vector rel;
            float limit;                        // the squared distance to the car found, for both kinds of car
            if (action->unknown_18 && (action->unknown_18 & AIACTIONF_UNKNOWN_80))
                return 1;
            if (GetCar())
                return 3;
            if ((params->unknown_0 & 1) && params->unknown_4 + 1000 > act_mission->GetGame()->GetGameTime())
                return 2;
            params->unknown_4 = act_mission->GetGame()->GetGameTime();
            if (GetCar())
                return 2;
            C_actor *found = NULL;
            std::vector<C_actor *> &actors = act_mission->GetGame()->GetActiveActors();
            uint i = actors.size();
            if (i)
            {
                do
                {
                    i--;
                    C_actor *act = actors[i];
                    if (act->GetType() == ACTOR_CAR)
                    {
                        rel = this->pos - act->GetPos();
                        if (!(fabs(rel.y) > 2.0))
                        {
                            float speed = ((C_car *)act)->GetSpeed();
                            if (!(speed < 0.7f))
                            {
                                float reach = speed * 1.8f;
                                float dist = rel.Magnitude();
                                if (!(dist > reach))
                                {
                                    float angle = rel.AngleTo(((C_car *)act)->GetVelocityRef());
                                    if (!(angle > 1.6f) && sin(angle) * dist < 2.0)
                                        found = act;
                                }
                            }
                        }
                        if (found)
                        {
                            limit = 900.0f;
                            float angle = this->dir.AngleTo(found->GetFrame()->GetWorldDir());
                            if (angle < PI / 4.0)
                                limit = 540.0f;
                            if (angle < 3.0 * PI / 4.0)
                                limit *= 0.8f;
                            to_car = found->GetFrame()->GetWorldPos() - this->pos;
                            if (to_car.Square() > limit)
                                found = NULL;
                        }
                        if (found)
                            goto jump;
                    }
                    if (act->GetType() == ACTOR_TRAFFIC_CAR)
                    {
                        std::vector<C_traffic_car::S_ELEMENT *> elems = C_traffic_car::GetElems();
                        uint j = elems.size();
                        if (j)
                        {
                            do
                            {
                                j--;
                                C_car *car = elems[j]->unknown_10;
                                if (!car)
                                    car = elems[j]->car;
                                rel = this->pos - car->GetPos();
                                if (!(fabs(rel.y) > 2.0))
                                {
                                    float speed = car->GetSpeed();
                                    if (!(speed < 0.7f))
                                    {
                                        float reach = speed * 1.8f;
                                        float dist = rel.Magnitude();
                                        if (!(dist > reach))
                                        {
                                            float angle = rel.AngleTo(car->GetVelocityRef());
                                            if (!(angle > 1.6f) && sin(angle) * dist < 2.0)
                                                found = car;
                                        }
                                    }
                                }
                            } while (!found && j);
                        }
                        if (found)
                        {
                            limit = 400.0f;
                            float angle = this->dir.AngleTo(found->GetFrame()->GetWorldDir());
                            if (angle < PI / 4.0)
                                limit = 200.0f;
                            if (angle < 3.0 * PI / 4.0)
                                limit *= 0.75f;
                            to_car = found->GetFrame()->GetWorldPos() - this->pos;
                            if (to_car.Square() > limit)
                                found = NULL;
                        }
                        if (found)
                            goto jump;
                    }
                } while (i);
            }
            if (params->unknown_0 & 1)
                return 2;
            return 1;
        jump:
            velocity = ((C_car *)found)->GetVelocityRef();
            {
                float angle = this->dir.AngleTo(velocity);
                ghost.Reset();
                if (angle < PI / 4.0f)
                    next_anim_id = ANIM_USKOK_LEFT_BACK;
                else if (angle > 3.0f * PI / 4.0f)
                    next_anim_id = ANIM_USKOK_RIGHT_FRONT;
                else
                {
                    S_vector2 dir2(this->dir.x, this->dir.z);
                    S_vector2 vel2(velocity.x, velocity.z);
                    if (AngleTo2(dir2, vel2) > 0.0f)
                        next_anim_id = ANIM_USKOK_BACK_RIGHT;
                    else
                        next_anim_id = ANIM_USKOK_FRONT_LEFT;
                }
            }
            S_vector2 pos2(this->pos.x, this->pos.z);
            S_vector2 vel3(velocity.x, velocity.z);
            S_vector2 car2(found->GetPos().x, found->GetPos().z);
            if (pos2.DistanceToLine(car2, vel3) < 0.0f)
                next_anim_id++;
            PersonAnim(0.0f, true, false);
            if (params->unknown_0 & 1)
                return 3;
            return 1;
        }

    case AIACTION_CARSTOP:
    {
        ai_car_params *p = (ai_car_params *)action->params;
        S_vector delta;
        bool had_way;
        if (action->unknown_18 && (action->unknown_18 & 0x80))
            return 1;
        other = p->car->GetFrame()->GetWorldPos();
        delta = GetFrame()->GetWorldPos() - other;
        uint now = act_mission->GetGame()->GetGameTime();
        switch (p->state)
        {
        case CARSTOP_STATE_FINDWAY:
            delta = GetFrame()->GetWorldPos();
            had_way = false;
            if (p->path && p->path->IsBlocked())
            {
                had_way = true;
                if (p->path->HasBlockedCon())
                    AddBlockedCon(&p->path->blocked);
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            if (p->time > now)
                return 3;
            AIManager.wayfind.FindWaySHORTEST(delta, p->pos, p->unknown_14, had_way);
            p->path = AIManager.wayfind.GetOptimalPath();
            if (p->path)
                p->state = CARSTOP_STATE_WALK;
            p->time = now + 1500;
            return 3;

        case CARSTOP_STATE_WALK:
            delta = GetFrame()->GetWorldPos() - p->car->GetFrame()->GetWorldPos();
            if (delta.Square() < 16.0f)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = CARSTOP_STATE_DODGE;
                return 3;
            }
            delta = GetFrame()->GetWorldPos() - p->pos;
            delta.y = 0.0f;
            if (delta.Square() < 0.1f)
            {
                p->state = CARSTOP_STATE_KNOCK;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                return 3;
            }
            if (action->unknown_10 && p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->special)
                {
                    delta = GetFrame()->GetWorldPos();
                    other = p->path->special->pos - delta;
                    other.y = 0.0f;
                    float radius = p->path->special->radius;
                    if (other.Square() < radius * radius)
                    {
                        if (!p->path->special->actor)
                            p->path->special->actor = act_mission->FindActorByName(p->path->special->name);
                        p->path->special = NULL;
                        *flags &= ~1;
                        return 3;
                    }
                }
                if (p->path->GetState())
                    *flags &= ~1;
                return 3;
            }
            p->state = CARSTOP_STATE_FINDWAY;
            return 3;

        case CARSTOP_STATE_KNOCK:
            other = p->car->GetFrame()->GetWorldPos();
            delta = GetFrame()->GetWorldPos() - other;
            if (delta.Square() < 16.0f)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = CARSTOP_STATE_DODGE;
                return 3;
            }
            if (!HumanLookTo(this, other, time, true, false))
            {
                Do_Holster();
                Do_Aimed(false);
                // STRING: GAME 0x634f38
                Do_PlayAnim("BuseniNaDvere.I3D", true, false);
            }
            *flags &= ~1;
            return 3;

        case CARSTOP_STATE_DODGE:
        {
            v_2c = GetFrame()->GetWorldDir();
            other = p->car->GetFrame()->GetWorldPos();
            delta = GetFrame()->GetWorldPos();
            other -= delta;
            float dist = other.Magnitude();
            other /= dist;
            if (other.Dot(v_2c) > 0.866f)
            {
                if (dist < 3.0f && p->car->GetSpeed() > 3.0f)
                {
                    if (p->car->GetSpeed() > 8.0f)
                    {
                        action_manager.AddModifier(action_manager.NewCarJump(1, action->uid));
                        return 3;
                    }
                    Go_Back();
                    *flags &= ~1;
                    return 3;
                }
                if (!HumanLookTo(this, other, time, true, false))
                {
                    Do_Holster();
                    Do_Aimed(false);
                    Do_PlayAnim("BuseniNaDvere.I3D", true, false);
                }
                *flags &= ~1;
                return 3;
            }
            if (HumanLookTo(this, other, time, true, false))
                *flags &= ~1;
            if (dist < 3.0f && p->car->GetSpeed() > 3.0f)
            {
                if (p->car->GetSpeed() > 9.0f)
                {
                    action_manager.AddModifier(action_manager.NewCarJump(1, action->uid));
                    return 3;
                }
                delta = UpCross(v_2c);
                if (delta.Dot(other) > 0.0f)
                    Go_Left(true);
                else
                    Go_Right(true);
                *flags &= ~1;
                return 3;
            }
            return 3;
        }
        }
        break;
    }

    case AIACTION_CARAIM:
    {
        ai_car_params *p = (ai_car_params *)action->params;
        S_vector delta;
        bool had_way;
        if (action->unknown_18 && (action->unknown_18 & 0x80))
            return 1;
        uint now = act_mission->GetGame()->GetGameTime();
        switch (p->state)
        {
        case CARAIM_STATE_FINDWAY:
            delta = GetFrame()->GetWorldPos();
            had_way = false;
            if (p->path && p->path->IsBlocked())
            {
                had_way = true;
                if (p->path->HasBlockedCon())
                    AddBlockedCon(&p->path->blocked);
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            if (p->time > now)
                return 3;
            AIManager.wayfind.FindWaySHORTEST(delta, p->pos, p->unknown_14, had_way);
            p->path = AIManager.wayfind.GetOptimalPath();
            if (p->path)
                p->state = CARAIM_STATE_WALK;
            p->time = now + 1500;
            return 3;

        case CARAIM_STATE_WALK:
            delta = GetFrame()->GetWorldPos() - p->pos;
            if (delta.Square() < 25.0f)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = CARAIM_STATE_AIM;
                return 3;
            }
            if (action->unknown_10 && p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->special)
                {
                    delta = GetFrame()->GetWorldPos();
                    other = p->path->special->pos - delta;
                    other.y = 0.0f;
                    float radius = p->path->special->radius;
                    if (other.Square() < radius * radius)
                    {
                        if (!p->path->special->actor)
                            p->path->special->actor = act_mission->FindActorByName(p->path->special->name);
                        p->path->special = NULL;
                        *flags &= ~1;
                        return 3;
                    }
                }
                if (p->path->GetState())
                    *flags &= ~1;
                return 3;
            }
            p->state = CARAIM_STATE_FINDWAY;
            return 3;

        case CARAIM_STATE_AIM:
            other = p->car->GetFrame()->GetWorldPos();
            Do_Aimed(true);
            if (HumanLookTo(this, other, time, true, false))
            {
                *flags &= ~1;
                return 3;
            }
            Do_Aimed(true);
            return 3;
        }
        break;
    }

    case AIACTION_POLICECALL:
    {
        ai_policecall_params *p = (ai_policecall_params *)action->params;
        uint now = act_mission->GetGame()->GetGameTime();
        if (p->deadline < now)
            return 1;
        if (p->next_check < now && p->phone != -1)
        {
            p->next_check = now + 5000;
            std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
            if (p->phone < phones.size())
            {
                if (phones[p->phone].frame)
                    pos = phones[p->phone].frame->GetWorldPos() - p->phone_pos;
                else
                    pos = phones[p->phone].cache_model->pos - p->phone_pos;
                if (!(pos.Square() > 1.0f))
                    goto policecall_phone_found;
            }
            for (int i = Min(p->phone, phones.size() - 1); i >= 0; i--)
            {
                if (phones[i].frame)
                    pos = phones[i].frame->GetWorldPos() - p->phone_pos;
                else
                    pos = phones[i].cache_model->pos - p->phone_pos;
                if (pos.Square() < 1.0f)
                {
                    p->phone = i;
                    goto policecall_phone_found;
                }
            }
            return 1;
        }
    policecall_phone_found:
        switch (p->state)
        {
        case POLICECALL_STATE_WALK:
            if (p->path && p->path->stuck_count > 0x1e)
            {
                if (!action_manager.hasAction(AIACTION_STRAFEHIM, NULL, false))
                    action_manager.AddModifier(action_manager.NewStrafeHim(this, 0, action->uid));
                return 3;
            }
            pos = p->pos - GetFrame()->GetWorldPos();
            pos.y = 0.0f;
            if (pos.Square() < 0.09f)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = POLICECALL_STATE_COME;
                return p->phone != -1 ? 3 : 1;
            }
            if (action->unknown_10 && p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, true);
                p->path->Update(this);
                if (p->path->special)
                {
                    // y is cleared before the difference overwrites it (the original and PS2 alike)
                    other.y = 0.0f;
                    other = p->path->special->pos - pos;
                    float radius = p->path->special->radius;
                    if (other.Square() < radius * radius)
                    {
                        if (!p->path->special->actor)
                            p->path->special->actor = act_mission->FindActorByName(p->path->special->name);
                        p->path->special = NULL;
                        return 3;
                    }
                }
                if (p->path->GetState())
                {
                    *flags &= ~1;
                    return 3;
                }
            }
            else if (p->path && p->path->IsBlocked())
            {
                if (p->path)
                {
                    if (p->path->HasBlockedCon())
                        AddBlockedCon(&p->path->blocked);
                    p->path->Destroy();
                    delete p->path;
                    p->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                AIManager.wayfind.FindWaySHORTEST(pos, p->pos, p->unknown_28, true);
                p->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                if (p->path)
                    p->path->GetNextNormalWaypoint(pos, false);
                else
                    return 1;
                return 3;
            }
            else if (p->path)
                p->path->IsFailed();
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
                p->path = NULL;
            }
            pos = GetFrame()->GetWorldPos();
            AIManager.wayfind.SetBlockedCons(&blocked_cons);
            AIManager.wayfind.FindWaySHORTEST(pos, p->pos, p->unknown_28, true);
            p->path = AIManager.wayfind.GetOptimalPath();
            AIManager.wayfind.ClearBlockedCons();
            if (p->path)
                p->path->GetNextNormalWaypoint(pos, false);
            else
                return 1;
            return 3;

        case POLICECALL_STATE_FACE:
            pos = p->phone_pos - GetFrame()->GetWorldPos();
            pos.y = 0.0f;
            if (pos.Square() > 0.25f)
            {
                p->state = POLICECALL_STATE_COME;
                return 3;
            }
            pos = GetFrame()->GetWorldPos() + (p->phone_pos - p->pos);
            if (HumanLookTo(this, pos, time, true, false))
            {
                *flags &= ~1;
                return 3;
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
            }
            p->path = NULL;
            p->state = POLICECALL_STATE_DIAL;
            return 3;

        case POLICECALL_STATE_COME:
            if (p->path && p->path->stuck_count > 10)
                return 1;
            pos = p->phone_pos - GetFrame()->GetWorldPos();
            pos.y = 0.0f;
            if (pos.Square() < 0.01f)
            {
                p->state = POLICECALL_STATE_FACE;
                Do_Breath();
                return 3;
            }
            if (action->unknown_10 && p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->special)
                {
                    other.y = 0.0f;
                    other = p->path->special->pos - pos;
                    float radius = p->path->special->radius;
                    if (other.Square() < radius * radius)
                    {
                        if (!p->path->special->actor)
                            p->path->special->actor = act_mission->FindActorByName(p->path->special->name);
                        p->path->special = NULL;
                        return 3;
                    }
                }
                if (p->path->GetState())
                {
                    *flags &= ~1;
                    return 3;
                }
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                    p->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                AIManager.wayfind.FindWaySHORTEST(pos, p->pos, p->unknown_28, true);
                p->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                if (p->path)
                    p->path->GetNextNormalWaypoint(pos, false);
                else
                    return 1;
                return 3;
            }
            else if (p->path && p->path->IsBlocked())
            {
                if (p->path)
                {
                    if (p->path->HasBlockedCon())
                        AddBlockedCon(&p->path->blocked);
                    p->path->Destroy();
                    delete p->path;
                    p->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                AIManager.wayfind.FindWaySHORTEST(pos, p->phone_pos, p->unknown_28, true);
                p->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                if (p->path)
                    p->path->GetNextNormalWaypoint(pos, false);
                else
                    return 1;
                return 3;
            }
            else
            {
                if (p->path)
                    p->path->IsFailed();
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                    p->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                AIManager.wayfind.FindWaySHORTEST(pos, p->phone_pos, p->unknown_28, true);
                p->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                if (p->path)
                    p->path->GetNextNormalWaypoint(pos, false);
                else
                    return 1;
                return 3;
            }

        case POLICECALL_STATE_DIAL:
            p->deadline = now + 8000;
            p->state = POLICECALL_STATE_TALK;
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
            }
            p->path = NULL;
            last_velocity.Zero();
            velocity_ramp = 0.0f;
            // STRING: GAME 0x634f28
            Do_PlayAnim("TelVytoceni.I3D", true, false);
            *flags &= ~1;
            return 3;

        case POLICECALL_STATE_TALK:
            if (anim_id != ANIM_BREATH01A)
            {
                p->state = POLICECALL_STATE_COME;
                return 3;
            }
            if (p->deadline - now < 5000)
                p->state = POLICECALL_STATE_REPORT;
            *flags &= ~1;
            return 3;

        case POLICECALL_STATE_REPORT:
        {
            if (anim_id != ANIM_BREATH01A)
            {
                p->state = POLICECALL_STATE_COME;
                return 3;
            }
            ai_police_action *police_action = AIManager.police.CoVlastneRobimPlukovniku(this);
            if (police_action)
                act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(police_action->suspect);
            else
                act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(act_mission->GetGame()->GetPlayer());
            p->state = POLICECALL_STATE_HANGUP;
            return 3;
        }

        case POLICECALL_STATE_HANGUP:
            if (anim_id == ANIM_BREATH01A && p->deadline - now >= 3000)
            {
                *flags &= ~1;
                return 3;
            }
            p->state = POLICECALL_STATE_WALK;
            p->phone = -1;
            return 3;
        }
        break;
    }

    case AIACTION_STRAFEHIM:
    {
        ai_strafehim_params *p = (ai_strafehim_params *)action->params;
        S_vector dir;
        S_vector from;
        if (!p->human->GetAlive())
            return 1;
        if (act_mission->GetGame()->GetGameTime() > p->time)
            return 1;
        if (p->flags & STRAFEDIR_CHOSEN)
        {
            switch (p->flags & STRAFEDIR_MASK)
            {
            case STRAFEDIR_FRONT:
                p->human->Go_Front(false);
                break;
            case STRAFEDIR_FRONT_RIGHT:
                p->human->Go_FrontRight(false);
                break;
            case STRAFEDIR_RIGHT:
                p->human->Go_Right(false);
                break;
            case STRAFEDIR_BACK_RIGHT:
                p->human->Go_BackRight();
                break;
            case STRAFEDIR_BACK:
                p->human->Go_Back();
                break;
            case STRAFEDIR_BACK_LEFT:
                p->human->Go_BackLeft();
                break;
            case STRAFEDIR_LEFT:
                p->human->Go_Left(false);
                break;
            case STRAFEDIR_FRONT_LEFT:
                p->human->Go_FrontLeft(false);
                break;
            }
            if (p->human->GetType() == ACTOR_ENTITY)
                *flags &= ~1;
            return 3;
        }
        from = p->human->GetFrame()->GetWorldPos();
        from.y += 0.6f;
        dir = p->human->GetFrame()->GetWorldDir();
        for (int i = 0; i < 8; i++)
        {
            if (!gifCollision.TestSphereB(from, dir * 0.7f, 0.3f, NULL, NULL, COLF_UNKNOWN_240402, 0))
            {
                p->flags |= i | STRAFEDIR_CHOSEN;
                if (p->human->GetType() == ACTOR_PLAYER)
                {
                    AIManager.groups.LockUntil(act_mission->GetGame()->GetGameTime() + 800);
                    ((C_player *)p->human)->LockControls(true);
                }
                return 3;
            }
            RotateDir(dir, -0.7853981f);
        }
        return 1;
    }

    case AIACTION_STRAFEBEWARE:
    {
        ai_strafebeware_params *p = (ai_strafebeware_params *)action->params;
        S_vector dir;
        S_vector from;
        S_vector rdir;
        S_vector2 a2;
        S_vector2 b2;
        *flags &= ~1;
        if (act_mission->GetGame()->GetGameTime() > p->time)
            return 1;
        if (p->flags & STRAFEDIR_CHOSEN)
        {
            switch (p->flags & STRAFEDIR_MASK)
            {
            case STRAFEDIR_FRONT:
                Go_Front(false);
                return 3;
            case STRAFEDIR_FRONT_RIGHT:
                Go_FrontRight(false);
                return 3;
            case STRAFEDIR_RIGHT:
                Go_Right(false);
                return 3;
            case STRAFEDIR_BACK_RIGHT:
                Go_BackRight();
                return 3;
            case STRAFEDIR_BACK:
                Go_Back();
                return 3;
            case STRAFEDIR_BACK_LEFT:
                Go_BackLeft();
                return 3;
            case STRAFEDIR_LEFT:
                Go_Left(false);
                return 3;
            case STRAFEDIR_FRONT_LEFT:
                Go_FrontLeft(false);
                return 3;
            }
            return 3;
        }
        from = GetFrame()->GetWorldPos();
        from.y += 0.6f;
        dir = GetFrame()->GetWorldDir();
        a2 = S_vector2(dir.x, dir.z);
        b2 = S_vector2(p->area.dir.x, p->area.dir.z);
        int first = (int)(AngleTo2(a2, b2) / 0.7853981f);
        for (int i = 0; i < 8; i++)
        {
            int k = (i + 8 - first) % 8;
            rdir = dir;
            RotateDir(rdir, StrafeDirs[k] * -0.7853981f);
            if (!gifCollision.TestSphereB(from, rdir * 0.8f, 0.3f, NULL, NULL, COLF_UNKNOWN_240402, 0))
            {
                p->flags |= StrafeDirs[k] | STRAFEDIR_CHOSEN;
                return 3;
            }
        }
        return 1;
    }
    }
    // the inner switches' other states end here (PS2 branches to its one `return 0` before the epilogue)
    return 0;
}

// The jobs' frame (PS2 name): the entity's current job one tick, and the modifiers and idles of it (the jobs that were
// derived from it) with it, by what actionTick answers: 1 the job is done, 2 it goes on with its modifiers and idles,
// 3 with its modifiers
// FUNCTION: GAME 0x51b050
void C_entity::actionsTick(uint time)
{
    if (action_flags & ACTIONSF_FORCED_BEFORE)
        action_flags &= ~(ACTIONSF_FORCED_BEFORE | ACTIONSF_FORCED);
    if (!(action_flags & ACTIONSF_FORCED) && !IsReady())
        return;
    if (action_flags & ACTIONSF_FORCED)
        action_flags |= ACTIONSF_FORCED_BEFORE;
    ai_action *job = action_manager.GetJob();
    if (!job)
    {
        if (IsReady())
            Do_Breath();
        unknown_f58 = 0;
        return;
    }
    action_flags = (action_flags & ~ACTIONSF_UNKNOWN_2) | ACTIONSF_RAN;
    int i;
    uint result = actionTick(job, time, 0, &action_flags);
    job->unknown_1c = result;
    switch (result)
    {
    case 1:
        action_manager.NextJob();
        if (car && car->type != ACTOR_CAR)
            Do_Breath();
        if (!car)
            Do_Breath();
        break;
    case 2:
        for (i = (int)action_manager.modifiers.size() - 1; i >= 0; i--)
        {
            ai_action *modifier = action_manager.modifiers[i];
            if (modifier->unknown_8 != job->uid && modifier->parent_id != job->uid)
                break;
            switch (actionTick(modifier, time, 2, &action_flags))
            {
            case 1:
                action_manager.NextModifier();
                break;
            }
        }
        for (i = (int)action_manager.idles.size() - 1; i >= 0; i--)
        {
            ai_action *idle = action_manager.idles[i];
            if (idle->unknown_8 != job->uid && idle->parent_id != job->uid)
                break;
            switch (actionTick(idle, time, 1, &action_flags))
            {
            case 1:
                action_manager.NextIdle();
                break;
            }
        }
        break;
    case 3:
        for (i = (int)action_manager.modifiers.size() - 1; i >= 0; i--)
        {
            ai_action *modifier = action_manager.modifiers[i];
            if (modifier->unknown_8 != job->uid && modifier->parent_id != job->uid)
                break;
            switch (actionTick(modifier, time, 2, &action_flags))
            {
            case 1:
                action_manager.NextModifier();
                break;
            }
        }
        break;
    }
    if ((action_flags & ACTIONSF_RAN) && IsReady())
    {
        if (!car)
            Do_Breath();
        if (car && car->type != ACTOR_CAR)
            Do_Breath();
    }
}

// FUNCTION: GAME 0x51b2f0
void C_entity::Update(uint time)
{
    if (unknown_1288 < act_mission->GetGame()->game_time && unknown_1284)
    {
        uint index;
        ai_fight_followship *party = AIManager.fight.GetParty(this, unknown_1284, &index);
        if (!party)
            AIManager.fight.LeaveParty(this, NULL);
        else if (party->type != FIGHTPARTY_IN_CAR)
            AIManager.fight.LeaveParty(this, NULL);
        if (ai_state != 3)
            unknown_1284 = NULL;
    }
    C_human::Update(time);
    if (frame && (ai_state >= ENTITY_STATE_666 || (frame->m_FrmFlags & FRMFLAGS_ON)))
        return;
    std::vector<C_actor *> &actors = act_mission->GetGame()->active_actors;
    for (uint i = 0; i < actors.size(); i++)
    {
        if (actors[i]->type == ACTOR_ENTITY)
            ((C_entity *)actors[i])->InvalidateActor(this);
    }
    if (!frame)
    {
        AIManager.police.ZinvalidujAktora(this);
        AIManager.groups.InvalidateActor(this);
        AIManager.follow.Invalidate(this);
        AIManager.fight.Invalidate(this);
    }
}

// FUNCTION: GAME 0x51b3f0
void C_entity::Death()
{
    if (IsEventID(EVENT_DEATH, NULL))
    {
        SetEvent(EVENT_DEATH);
        Process(1);
        CallProcess(1);
    }
    action_manager.Clear(false);
    C_human::Death();
    ai_state_flags |= AISTATEF_DISMISSED;
    AIManager.follow.Event(2, this);
    AIManager.fight.LeaveParty(this, NULL);
}

// The parameters' copy, which ExtrudeParams cuts into the commas' parameters, so that the script's own text stays whole
// for C_program::DecodeParams, and which each way out frees (PS2 frees the first member too, which nothing sets; the
// name is ours)
struct S_params_copy
{
    void *unknown;
    char *text;

    S_params_copy()
    {
        unknown = NULL;
        text = NULL;
    }
    ~S_params_copy()
    {
        if (unknown)
        {
            delete unknown;
            unknown = NULL;
        }
        if (text)
        {
            delete[] text;
            text = NULL;
        }
    }
};

// The entity's commands' parameters, ENEMY_x as ENTITY_x. The parameters' text is a copy, since only the commands this
// doesn't know go to C_program::DecodeParams. A failure frees what the command allocated and leaves ins.params NULL,
// but for the ones that fall through into the next command's code (ENTITY_ENTER_DOOR, ENTITY_DEBUG_GRAPHS), and a
// command's own number of parameters is mostly checked after the allocation.
// FUNCTION: GAME 0x51b470
bool C_entity::DecodeParams(char *params, S_instruction &ins)
{
    S_params_copy guard;
    char *copy = new char[strlen(params) + 1];
    strcpy(copy, params);
    bool use_base = false;
    int num;
    char *p[MAX_PARAMS];
    ExtrudeParams(copy, num, p);
    guard.text = copy;
    switch (ins.command)
    {
    case CMD_ENTITY_MOVE:
        if (num > 0 && num < 3)
        {
            ins.params = new S_entity_move_params;
            S_entity_move_params *v = (S_entity_move_params *)ins.params;
            DecodeOperand(p[0], v->node.reg, v->node.value);
            if (num > 1)
                // STRING: GAME 0x6351b8
                v->run = !_stricmp(p[1], "RUN");
            else
                v->run = false;
            return true;
        }
        break;
    case CMD_ENTITY_PLAYANIM:
        if (num >= 1 && num < 4)
        {
            ins.params = new S_playanim_params;
            S_playanim_params *a = (S_playanim_params *)ins.params;
            char *anim = ExtrudeString(p[0]);
            if (anim)
                strcpy(a->anim, anim);
            else
                strcpy(a->anim, "unknown");
            a->result_reg = -1;
            a->simple = false;
            if (num > 1)
            {
                a->result_reg = atoi(p[1]);
                if (num > 2)
                    a->simple = !_stricmp(p[2], "SIMPLE");
                else
                    a->simple = false;
            }
            return true;
        }
        break;
    case CMD_ENTITY_STOPANIM:
        return true;
    case CMD_ENTITY_LOOKTO:
        if (num == 1)
        {
            ins.params = new S_vector;
            S_vector *v = (S_vector *)ins.params;
            int n = act_mission->web_path->FindNodeID(atoi(p[0]));
            *v = act_mission->web_path->nodes[n].GetPos();
            return true;
        }
        break;
    case CMD_ENTITY_WAIT:
        return true;
    case CMD_ENTITY_LOOK:
        if (num == 1)
        {
            ins.params = new int;
            int *v = (int *)ins.params;
            *v = atoi(p[0]);
            return true;
        }
        break;
    case CMD_ENTITY_TALK:
    {
        ins.params = new int[3];
        int *v = (int *)ins.params;
        if (num == 1)
        {
            v[0] = -1;
            v[1] = atoi(p[0]);
            v[2] = 0;
            return true;
        }
        else if (num == 2)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            v[2] = 0;
            return true;
        }
        else if (num == 3)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            v[2] = atoi(p[2]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_STOP:
        return true;
    case CMD_ENTITY_USECAR:
        if (num == 2 || num == 0)
        {
            ins.params = new int[2];
            int *v = (int *)ins.params;
            if (num == 2)
            {
                v[0] = atoi(p[0]);
                v[1] = atoi(p[1]);
            }
            else
            {
                v[0] = -1;
                v[1] = 0;
            }
            return true;
        }
        break;
    case CMD_COMPAREOWNERWITH:
        if (num == 3)
        {
            ins.params = new int[3];
            int *v = (int *)ins.params;
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            v[2] = atoi(p[2]);
            return true;
        }
        break;
    case CMD_ENTITY_FINDCORNER:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        *v = -1;
        if (num == 1)
            *v = atoi(p[0]);
        return true;
    }
    case CMD_ENTITY_MOVE_TO_CAR:
    {
        ins.params = new int[3];
        int *v = (int *)ins.params;
        if (num == 2)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            v[2] = 0;
            return true;
        }
        else if (num == 3)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            // STRING: GAME 0x6351b4
            if (_stricmp(p[2], "run"))
                v[2] = 0;
            else
                v[2] = 1;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_CAR_HUNT:
    {
        ins.params = new S_entity_car_hunt_params;
        S_entity_car_hunt_params *v = (S_entity_car_hunt_params *)ins.params;
        v->how = CARHUNT_SLEDOVANI;
        v->time = 15000;
        v->factor = 100;
        v->result_reg = 666;
        if (num == 2)
        {
            v->car_reg = atoi(p[0]);
            v->target_reg = atoi(p[1]);
            return true;
        }
        else if (num >= 3)
        {
            v->car_reg = atoi(p[0]);
            v->target_reg = atoi(p[1]);
            // STRING: GAME 0x6351a8
            if (!_stricmp(p[2], "robertek"))
                v->how = CARHUNT_ROBERTEK;
            // STRING: GAME 0x63519c
            if (!_stricmp(p[2], "sledovani"))
                v->how = CARHUNT_SLEDOVANI;
            // STRING: GAME 0x635194
            if (!_stricmp(p[2], "bokovka"))
                v->how = CARHUNT_BOKOVKA;
            // STRING: GAME 0x635184
            if (!_stricmp(p[2], "zpet ni krok"))
                v->how = CARHUNT_ZPET_NI_KROK;
            return true;
        }
        if (num == 4)
            v->time = atoi(p[3]);
        if (num == 5)
            v->factor = (int)(atof(p[4]) * 100.0);
        delete ins.params;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_CAR_ESCAPE:
    {
        ins.params = new S_entity_car_escape_params;
        S_entity_car_escape_params *v = (S_entity_car_escape_params *)ins.params;
        v->speed = 30.0f;
        v->dist = 1000.0f;
        v->factor = 1.0f;
        v->stop = 0;
        if (num == 3)
        {
            v->car_reg = atoi(p[0]);
            v->target_reg = atoi(p[1]);
            v->frame_reg = atoi(p[2]);
            return true;
        }
        else if (num == 4)
        {
            v->car_reg = atoi(p[0]);
            v->target_reg = atoi(p[1]);
            v->frame_reg = atoi(p[2]);
            // STRING: GAME 0x63517c
            if (!_stricmp(p[3], "stop"))
                v->stop = 1;
            return true;
        }
        else if (num == 6)
        {
            v->car_reg = atoi(p[0]);
            v->target_reg = atoi(p[1]);
            v->frame_reg = atoi(p[2]);
            v->speed = (float)atof(p[3]);
            v->dist = (float)atof(p[4]);
            v->factor = (float)atof(p[5]);
            return true;
        }
        else if (num == 7)
        {
            v->car_reg = atoi(p[0]);
            v->target_reg = atoi(p[1]);
            v->frame_reg = atoi(p[2]);
            if (!_stricmp(p[3], "stop"))
                v->stop = 1;
            v->speed = (float)atof(p[4]);
            v->dist = (float)atof(p[5]);
            v->factor = (float)atof(p[6]);
            return true;
        }
        delete ins.params;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_CAR_MOVETO:
    {
        ins.params = new S_entity_car_moveto_params;
        S_entity_car_moveto_params *v = (S_entity_car_moveto_params *)ins.params;
        if (num == 2)
        {
            v->car_reg = atoi(p[0]);
            v->frame_reg = atoi(p[1]);
            v->back = 0;
            v->stop = 0;
            v->flags = 0;
            return true;
        }
        else if (num == 3)
        {
            v->car_reg = atoi(p[0]);
            v->frame_reg = atoi(p[1]);
            v->back = 0;
            v->stop = 0;
            v->flags = 0;
            // STRING: GAME 0x635174
            if (!_stricmp(p[2], "vzad"))
                v->back = 1;
            if (!_stricmp(p[2], "stop"))
                v->stop = 1;
            // STRING: GAME 0x635168
            if (!_stricmp(p[2], "stopvzad"))
            {
                v->back = 1;
                v->stop = 1;
            }
            // STRING: GAME 0x635160
            if (!_stricmp(p[2], "natvrdo"))
                v->flags = CARMOVETOF_NATVRDO;
            return true;
        }
        else if (num == 4)
        {
            v->car_reg = atoi(p[0]);
            v->frame_reg = atoi(p[1]);
            v->back = 0;
            v->stop = 0;
            v->flags = 0;
            if (!_stricmp(p[3], "vzad"))
                v->back = 1;
            if (!_stricmp(p[3], "stop"))
                v->stop = 1;
            if (!_stricmp(p[3], "stopvzad"))
            {
                v->back = 1;
                v->stop = 1;
            }
            if (!_stricmp(p[3], "natvrdo"))
                v->flags = CARMOVETOF_NATVRDO;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_BLUESCREEN:
        return true;
    case CMD_ENTITY_TEXT:
    {
        ins.params = new char[32];
        char *v = (char *)ins.params;
        if (num == 1)
        {
            strcpy(v, p[0]);
            return true;
        }
        delete ins.params;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ACTION_MOVE:
    {
        ins.params = new int[2];
        int *v = (int *)ins.params;
        if (num == 1)
        {
            v[0] = atoi(p[0]);
            v[1] = 0;
            return true;
        }
        else if (num == 2)
        {
            v[0] = atoi(p[0]);
            v[1] = 0;
            // STRING: GAME 0x63514c
            if (!_stricmp(p[1], "AI_FINDFX_SHORTEST"))
                v[1] = FINDFX_SHORTEST;
            // STRING: GAME 0x635134
            if (!_stricmp(p[1], "AI_FINDFX_CORNERNEAR"))
                v[1] = FINDFX_CORNERNEAR;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ACTION_FOLLOW:
    {
        ins.params = new S_entity_follow_params;
        S_entity_follow_params *v = (S_entity_follow_params *)ins.params;
        if (num == 2)
        {
            v->actor = atoi(p[0]);
            v->flags = FOLLOWF_LINK;
            v->target = 0;
            v->distance = (float)atof(p[1]);
            return true;
        }
        else if (num > 2)
        {
            v->actor = atoi(p[0]);
            v->distance = (float)atof(p[1]);
            v->flags = FOLLOWF_LINK;
            v->target = 0;
            for (uint i = 2; i < (uint)num; i++)
            {
                // STRING: GAME 0x63512c
                if (!_stricmp(p[i], "CROUCH"))
                    v->flags |= FOLLOWF_CROUCH;
                // STRING: GAME 0x635124
                if (!_stricmp(p[i], "RETURN"))
                    v->flags |= FOLLOWF_RETURN;
                // STRING: GAME 0x63511c
                if (!_stricmp(p[i], "NOLINK"))
                    v->flags &= ~FOLLOWF_LINK;
                // STRING: GAME 0x635114
                if (!_stricmp(p[i], "NONEXT"))
                    v->flags |= FOLLOWF_NONEXT;
                // STRING: GAME 0x63510c
                if (!_stricmp(p[i], "TARGET") && i + 1 < (uint)num)
                {
                    v->flags |= FOLLOWF_TARGET;
                    v->target = atoi(p[i + 1]);
                }
            }
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ENTER_DOOR:
    {
        ins.params = new int[2];
        int *v = (int *)ins.params;
        if (num == 1)
        {
            v[0] = atoi(p[0]);
            v[1] = 0;
            return true;
        }
        else if (num == 2)
        {
            v[0] = atoi(p[0]);
            // STRING: GAME 0x635104
            if (!_stricmp(p[1], "CLOSE"))
                v[1] = ENTERDOORF_CLOSE;
            else
                v[1] = 0;
            return true;
        }
        delete v;
        ins.params = NULL;
        // No break: the next command's code
    }
    case CMD_ENTITY_ACTION_FIRE:
    {
        ins.params = new S_int_float_params;
        S_int_float_params *v = (S_int_float_params *)ins.params;
        if (num == 1)
        {
            v->value1 = atoi(p[0]);
            v->value2 = -1.0f;
            return true;
        }
        else if (num == 2)
        {
            v->value1 = atoi(p[0]);
            v->value2 = (float)atof(p[1]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_USE_RAILWAY:
    {
        ins.params = new float;
        float *v = (float *)ins.params;
        if (num == 1)
        {
            double d = atof(p[0]);
            *v = d * d;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ACTION_RUNAWAY:
    {
        ins.params = new S_entity_flags_params;
        S_entity_flags_params *v = (S_entity_flags_params *)ins.params;
        if (num == 2)
        {
            v->value = atoi(p[0]);
            v->flags = 0;
            v->distance = (float)atof(p[1]);
            return true;
        }
        else if (num == 3)
        {
            v->value = atoi(p[0]);
            v->distance = (float)atof(p[1]);
            v->flags = 0;
            // STRING: GAME 0x6350fc
            if (!_stricmp(p[2], "return"))
                v->flags |= RUNAWAYF_RETURN;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ACTION_SIDELOOK:
    {
        ins.params = new int[2];
        int *v = (int *)ins.params;
        if (num == 2)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ACTION_BACKLOOK:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = atoi(p[0]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ACTION_RUNCLOSERTO:
    {
        ins.params = new S_entity_runcloserto_params;
        S_entity_runcloserto_params *v = (S_entity_runcloserto_params *)ins.params;
        if (num == 3)
        {
            v->actor = atoi(p[0]);
            v->unknown_4 = (float)atof(p[1]);
            v->unknown_8 = (float)atof(p[2]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_VIDIM:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        bool b = false;
        if (num == 1)
        {
            // STRING: GAME 0x6350f8
            if (!_stricmp(p[0], "0"))
                b = true;
            // STRING: GAME 0x6350f4
            if (!_stricmp(p[0], "<|>"))
                b = true;
            *v = b ? 1 : 0;
            return true;
        }
        if (num == 0)
        {
            *v = 0;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_EXIT_RAILWAY:
        return true;
    case CMD_ENTITY_MOVE_TO_FRAME:
    {
        ins.params = new S_entity_flags_params;
        S_entity_flags_params *v = (S_entity_flags_params *)ins.params;
        v->flags = 0;
        if (num == 3)
        {
            v->value = atoi(p[0]);
            if (!_stricmp(p[2], "run"))
                v->flags |= MOVETOFRAMEF_RUN;
            v->distance = (float)atof(p[1]);
            return true;
        }
        else if (num == 2)
        {
            v->value = atoi(p[0]);
            v->distance = (float)atof(p[1]);
            return true;
        }
        delete ins.params;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_GETSTATE:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = atoi(p[0]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_BOX_GOTO:
    {
        ins.params = new S_int_float_params;
        S_int_float_params *v = (S_int_float_params *)ins.params;
        if (num == 1)
        {
            v->value1 = atoi(p[0]);
            v->value2 = 2.0f;
            return true;
        }
        else if (num == 2)
        {
            v->value1 = atoi(p[0]);
            v->value2 = (float)atof(p[1]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_BOX_TAKE:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = atoi(p[0]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_BOX_PUT:
        ins.params = NULL;
        return true;
    case CMD_ENTITY_ACTION_STEPAWAY:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        *v = atoi(p[0]);
        return true;
    }
    case CMD_ENTITY_ACTION_STRAFE:
    {
        ins.params = new S_entity_strafe_params;
        S_entity_strafe_params *v = (S_entity_strafe_params *)ins.params;
        if (num >= 2)
        {
            v->time = (float)atof(p[0]);
            v->flags = 0;
            for (uint i = 1; i < (uint)num; i++)
            {
                // STRING: GAME 0x6350e8
                if (!_stricmp(p[i], "DISTANCE"))
                    v->flags |= STRAFEF_DISTANCE;
                if (!_stricmp(p[i], "RUN"))
                    v->flags |= STRAFEF_RUN;
                if (!_stricmp(p[i], "CROUCH"))
                    v->flags |= STRAFEF_CROUCH;
                if (!_stricmp(p[i], "LEFT"))
                    v->flags |= STRAFEF_LEFT;
                // STRING: GAME 0x6350e0
                if (!_stricmp(p[i], "RIGHT"))
                    v->flags |= STRAFEF_RIGHT;
                // STRING: GAME 0x6350d8
                if (!_stricmp(p[i], "TESTCOL"))
                    v->flags |= STRAFEF_TESTCOL;
                // STRING: GAME 0x6350d0
                if (!_stricmp(p[i], "STANDUP"))
                    v->flags |= STRAFEF_STANDUP;
            }
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ACTION_JUMP:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        *v = 0;
        for (uint i = 0; i < (uint)num; i++)
        {
            if (!_stricmp(p[i], "LEFT"))
                *v |= JUMPF_LEFT;
            if (!_stricmp(p[i], "RIGHT"))
                *v |= JUMPF_RIGHT;
            // STRING: GAME 0x6350c8
            if (!_stricmp(p[i], "FRONT"))
                *v |= JUMPF_FRONT;
            if (!_stricmp(p[i], "TESTCOL"))
                *v |= JUMPF_TESTCOL;
            if (!_stricmp(p[i], "STANDUP"))
                *v |= JUMPF_STANDUP;
        }
        return true;
    }
    case CMD_ENTITY_USE_DETECTOR:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        *v = atoi(p[0]);
        return true;
    }
    case CMD_ENTITY_SETSTATE:
    {
        ins.params = new S_entity_state_params;
        S_entity_state_params *v = (S_entity_state_params *)ins.params;
        if (num > 0)
        {
            // STRING: GAME 0x6350c0
            if (!_stricmp(p[0], "SLEEP"))
            {
                v->state = ENTITY_STATE_SCRIPT;
                v->substate = ENTITY_SUB_SLEEP;
                v->lock = ENTITY_LOCK_UNLOCK;
                v->time = 0;
            }
            // STRING: GAME 0x6350b8
            if (!_stricmp(p[0], "FREEZE"))
            {
                v->state = ENTITY_STATE_PANIC;
                v->substate = ENTITY_SUB_PANIC_FREEZE;
                v->lock = ENTITY_LOCK_UNLOCK;
                v->time = 0;
            }
            // STRING: GAME 0x6350b0
            if (!_stricmp(p[0], "RUNAWAY"))
            {
                v->state = ENTITY_STATE_PANIC;
                v->substate = ENTITY_SUB_PANIC_RUNAWAY;
                v->lock = ENTITY_LOCK_UNLOCK;
                v->time = 0;
            }
            // STRING: GAME 0x6350a8
            if (!_stricmp(p[0], "HOSTILE"))
            {
                v->state = ENTITY_STATE_HOSTILE;
                v->substate = ENTITY_SUB_HOSTILE_HOSTILE;
                v->lock = ENTITY_LOCK_UNLOCK;
                v->time = 0;
            }
            // STRING: GAME 0x6350a0
            if (!_stricmp(p[0], "SEARCH"))
            {
                v->state = ENTITY_STATE_HOSTILE;
                v->substate = ENTITY_SUB_HOSTILE_SEARCH;
                v->lock = ENTITY_LOCK_UNLOCK;
                v->time = 0;
            }
        }
        if (num == 2)
            v->time = (float)atof(p[1]);
        if (num > 0 && num < 4)
            return true;
        delete ins.params;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_LOCKSTATE:
    {
        ins.params = new S_entity_state_params;
        S_entity_state_params *v = (S_entity_state_params *)ins.params;
        v->lock = ENTITY_LOCK_NONE;
        v->time = 0;
        if (num > 0)
        {
            // STRING: GAME 0x635090
            if (!_stricmp(p[0], "FIGHT_DOGFIGHT"))
            {
                v->state = ENTITY_STATE_FIGHT;
                v->substate = ENTITY_SUB_FIGHT_DOGFIGHT;
            }
            // STRING: GAME 0x635084
            if (!_stricmp(p[0], "FIGHT_GUARD"))
            {
                v->state = ENTITY_STATE_FIGHT;
                v->substate = ENTITY_SUB_FIGHT_GUARD;
            }
            // STRING: GAME 0x635070
            if (!_stricmp(p[0], "FIGHT_GUARD_STAND"))
            {
                v->state = ENTITY_STATE_FIGHT;
                v->substate = ENTITY_SUB_FIGHT_GUARD_STAND;
            }
            // STRING: GAME 0x635058
            if (!_stricmp(p[0], "FIGHT_GUARD_NOHOSTILE"))
            {
                v->state = ENTITY_STATE_FIGHT;
                v->substate = ENTITY_SUB_FIGHT_GUARD_NOHOSTILE;
            }
            // STRING: GAME 0x635048
            if (!_stricmp(p[0], "PANIC_FREEZE"))
            {
                v->state = ENTITY_STATE_PANIC;
                v->substate = ENTITY_SUB_PANIC_FREEZE;
            }
            // STRING: GAME 0x635038
            if (!_stricmp(p[0], "PANIC_RUNAWAY"))
            {
                v->state = ENTITY_STATE_PANIC;
                v->substate = ENTITY_SUB_PANIC_RUNAWAY;
            }
            // STRING: GAME 0x635028
            if (!_stricmp(p[0], "HOSTILE_HOSTILE"))
            {
                v->state = ENTITY_STATE_HOSTILE;
                v->substate = ENTITY_SUB_HOSTILE_HOSTILE;
            }
            // STRING: GAME 0x635018
            if (!_stricmp(p[0], "HOSTILE_SEARCH"))
            {
                v->state = ENTITY_STATE_HOSTILE;
                v->substate = ENTITY_SUB_HOSTILE_SEARCH;
            }
        }
        if (num == 3)
        {
            // STRING: GAME 0x635014
            if (!_stricmp(p[2], "NOW"))
                v->lock = ENTITY_LOCK_NOW;
            // STRING: GAME 0x63500c
            if (!_stricmp(p[2], "UNLOCK"))
                v->lock = ENTITY_LOCK_UNLOCK;
        }
        if (num > 1)
            v->time = (float)atof(p[1]);
        if (num > 0 && num < 4)
            return true;
        delete ins.params;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_TURNBACK:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = atoi(p[0]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_BRAINWASH:
        return true;
    case CMD_ENTITY_KICKDRIVER:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = atoi(p[0]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_GROUP_NEW:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = atoi(p[0]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_GROUP_ADD:
    {
        ins.params = new int[3];
        int *v = (int *)ins.params;
        if (num == 2)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            v[2] = 0;
            return true;
        }
        else if (num == 3)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            v[2] = 0;
            // STRING: GAME 0x635004
            if (!_stricmp(p[2], "RECEIVE"))
                v[2] = GROUPADD_RECEIVE;
            // STRING: GAME 0x634ffc
            if (!_stricmp(p[2], "CAST"))
                v[2] = GROUPADD_CAST;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_GROUP_DEL:
    {
        ins.params = new int[2];
        int *v = (int *)ins.params;
        if (num == 2)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ARREST_PLAYER:
        return true;
    case CMD_ENTITY_NASERSE:
    {
        ins.params = new S_int_float_params;
        S_int_float_params *v = (S_int_float_params *)ins.params;
        if (num == 1)
        {
            v->value1 = atoi(p[0]);
            v->value2 = 50.0f;
            return true;
        }
        else if (num == 2)
        {
            v->value1 = atoi(p[0]);
            v->value2 = (float)atof(p[1]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_ACTIONSCLEAR:
        return true;
    case CMD_ENTITY_BLOCK_CHECKPOINT:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = atoi(p[0]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_SHUT_UP:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            // STRING: GAME 0x634ff8
            if (!_stricmp(p[0], "yes"))
                *v = 1;
            // STRING: GAME 0x634ff4
            if (!_stricmp(p[0], "no"))
                *v = 0;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_DEBUG_GRAPHS:
    {
        ins.params = new int[2];
        int *v = (int *)ins.params;
        v[0] = 0;
        v[1] = 1;
        if (num == 2)
        {
            // STRING: GAME 0x634fe8
            if (!_stricmp(p[0], "preffers"))
                v[0] = DEBUGGRAPH_PREFFERS;
            // STRING: GAME 0x634fe0
            if (!_stricmp(p[0], "corners"))
                v[0] = DEBUGGRAPH_CORNERS;
            // STRING: GAME 0x634fd8
            if (!_stricmp(p[0], "crouch"))
                v[0] = DEBUGGRAPH_CROUCH;
            // STRING: GAME 0x634fd0
            if (!_stricmp(p[0], "hitstat"))
                v[0] = DEBUGGRAPH_HITSTAT;
            // STRING: GAME 0x634fcc
            if (!_stricmp(p[1], "y"))
                v[1] = 1;
            if (!_stricmp(p[1], "n"))
                v[1] = 0;
            return true;
        }
        delete ins.params;
        ins.params = NULL;
        // No break: the next command's code
    }
    case CMD_ENTITY_ACTION_CARJUMP:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        *v = 0;
        if (num == 0)
            return true;
        if (num == 1)
        {
            // STRING: GAME 0x634fc4
            if (!_stricmp(p[0], "repeat"))
                *v = 1;
            return true;
        }
        delete ins.params;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_PODVADIM_JAK:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            // STRING: GAME 0x634fbc
            if (!_stricmp(p[0], "tretera"))
                *v = 1;
            // STRING: GAME 0x634fac
            if (!_stricmp(p[0], "slusny_clovek"))
                *v = 0;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_WATCH:
    {
        ins.params = new S_entity_watch_params;
        S_entity_watch_params *v = (S_entity_watch_params *)ins.params;
        if (num == 5)
        {
            v->unknown_0 = atoi(p[0]);
            v->unknown_4 = atoi(p[1]);
            v->unknown_8 = atoi(p[2]);
            v->unknown_c = (float)atof(p[3]);
            v->unknown_10 = (float)atof(p[4]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_GROUP_ADDCAR:
    {
        ins.params = new int[3];
        int *v = (int *)ins.params;
        v[2] = 100;
        if (num == 2)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            return true;
        }
        else if (num == 3)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            v[2] = (int)(atof(p[2]) * 100.0);
            return true;
        }
        delete ins.params;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_GROUP_CHCIPNI_HAJZLE:
    {
        ins.params = new int[2];
        int *v = (int *)ins.params;
        if (num == 2)
        {
            v[0] = atoi(p[0]);
            v[1] = atoi(p[1]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_NAROHYSEVYSER:
        return true;
    case CMD_ENTITY_ACTION_PHONECALL:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = atoi(p[0]);
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_NAPRDELIVAUTE:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = 1;
            if (!_stricmp(p[0], "yes"))
                *v = 1;
            if (!_stricmp(p[0], "no"))
                *v = 0;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_FOLLOWPLAYER:
    {
        ins.params = new int;
        int *v = (int *)ins.params;
        if (num == 1)
        {
            *v = 1;
            if (!_stricmp(p[0], "yes"))
                *v = 1;
            if (!_stricmp(p[0], "no"))
                *v = 0;
            return true;
        }
        delete v;
        ins.params = NULL;
        break;
    }
    case CMD_ENTITY_AZ_PO_PANICE_HOVNO:
        return true;
    case CMD_ENEMY_NEVYHAZUJ:
        return true;
    case CMD_ENTITY_IGNORE_CORPSE:
        return true;
    case CMD_ENTITY_BLASTFIRE:
        return true;
    default:
        use_base = true;
        break;
    }
    if (use_base)
        return C_program::DecodeParams(params, ins);
    return false;
}

// A command's name as the scripts spell it, a space after it, and its number (as C_program's table; the names are
// ours)
struct S_entity_command_name
{
    char name[30];
    int command;
};

#define NUM_ENTITY_COMMANDS 121

// The entity's commands, each named twice (ENEMY_ and ENTITY_), a local table filled at each call as C_program's; a line
// that none matches goes to C_program's table
// FUNCTION: GAME 0x51cdd0
int C_entity::DecodeInstruction(char *line, int &len)
{
    S_entity_command_name commands[NUM_ENTITY_COMMANDS] = {
        // STRING: GAME 0x635b3c
        {"ENEMY_MOVE ", CMD_ENTITY_MOVE},
        // STRING: GAME 0x635b2c
        {"ENTITY_MOVE ", CMD_ENTITY_MOVE},
        // STRING: GAME 0x635b1c
        {"ENEMY_PLAYANIM ", CMD_ENTITY_PLAYANIM},
        // STRING: GAME 0x635b08
        {"ENTITY_PLAYANIM ", CMD_ENTITY_PLAYANIM},
        // STRING: GAME 0x635af8
        {"ENEMY_STOPANIM ", CMD_ENTITY_STOPANIM},
        // STRING: GAME 0x635ae4
        {"ENTITY_STOPANIM ", CMD_ENTITY_STOPANIM},
        // STRING: GAME 0x635ad4
        {"ENEMY_LOOKTO ", CMD_ENTITY_LOOKTO},
        // STRING: GAME 0x635ac4
        {"ENTITY_LOOKTO ", CMD_ENTITY_LOOKTO},
        // STRING: GAME 0x635ab8
        {"ENEMY_WAIT ", CMD_ENTITY_WAIT},
        // STRING: GAME 0x635aa8
        {"ENTITY_WAIT ", CMD_ENTITY_WAIT},
        // STRING: GAME 0x635a9c
        {"ENEMY_LOOK ", CMD_ENTITY_LOOK},
        // STRING: GAME 0x635a8c
        {"ENTITY_LOOK ", CMD_ENTITY_LOOK},
        // STRING: GAME 0x635a7c
        {"ENTITY_TALK ", CMD_ENTITY_TALK},
        // STRING: GAME 0x635a70
        {"ENEMY_TALK ", CMD_ENTITY_TALK},
        // STRING: GAME 0x635a60
        {"ENTITY_STOP ", CMD_ENTITY_STOP},
        // STRING: GAME 0x635a54
        {"ENEMY_STOP ", CMD_ENTITY_STOP},
        // STRING: GAME 0x635a44
        {"ENEMY_USECAR ", CMD_ENTITY_USECAR},
        // STRING: GAME 0x635a34
        {"ENTITY_USECAR ", CMD_ENTITY_USECAR},
        // STRING: GAME 0x635a20
        {"COMPAREOWNERWITH ", CMD_COMPAREOWNERWITH},
        // STRING: GAME 0x635a0c
        {"ENTITY_FINDCORNER ", CMD_ENTITY_FINDCORNER},
        // STRING: GAME 0x6359f8
        {"ENEMY_MOVE_TO_CAR ", CMD_ENTITY_MOVE_TO_CAR},
        // STRING: GAME 0x6359e4
        {"ENTITY_MOVE_TO_CAR ", CMD_ENTITY_MOVE_TO_CAR},
        // STRING: GAME 0x6359d4
        {"ENEMY_CAR_HUNT ", CMD_ENTITY_CAR_HUNT},
        // STRING: GAME 0x6359c0
        {"ENTITY_CAR_HUNT ", CMD_ENTITY_CAR_HUNT},
        // STRING: GAME 0x6359ac
        {"ENEMY_CAR_ESCAPE ", CMD_ENTITY_CAR_ESCAPE},
        // STRING: GAME 0x635998
        {"ENTITY_CAR_ESCAPE ", CMD_ENTITY_CAR_ESCAPE},
        // STRING: GAME 0x635984
        {"ENEMY_CAR_MOVETO ", CMD_ENTITY_CAR_MOVETO},
        // STRING: GAME 0x635970
        {"ENTITY_CAR_MOVETO ", CMD_ENTITY_CAR_MOVETO},
        // STRING: GAME 0x63595c
        {"ENTITY_BLUESCREEN ", CMD_ENTITY_BLUESCREEN},
        // STRING: GAME 0x63594c
        {"ENTITY_TEXT ", CMD_ENTITY_TEXT},
        // STRING: GAME 0x635938
        {"ENTITY_ACTION_MOVE ", CMD_ENTITY_ACTION_MOVE},
        // STRING: GAME 0x635920
        {"ENEMY_ACTION_FOLLOW ", CMD_ENTITY_ACTION_FOLLOW},
        // STRING: GAME 0x635908
        {"ENTITY_ACTION_FOLLOW ", CMD_ENTITY_ACTION_FOLLOW},
        // STRING: GAME 0x6358f4
        {"ENEMY_ENTER_DOOR ", CMD_ENTITY_ENTER_DOOR},
        // STRING: GAME 0x6358e0
        {"ENTITY_ENTER_DOOR ", CMD_ENTITY_ENTER_DOOR},
        // STRING: GAME 0x6358cc
        {"ENEMY_ACTION_FIRE ", CMD_ENTITY_ACTION_FIRE},
        // STRING: GAME 0x6358b8
        {"ENTITY_ACTION_FIRE ", CMD_ENTITY_ACTION_FIRE},
        // STRING: GAME 0x6358a4
        {"ENEMY_USE_RAILWAY ", CMD_ENTITY_USE_RAILWAY},
        // STRING: GAME 0x635890
        {"ENTITY_USE_RAILWAY ", CMD_ENTITY_USE_RAILWAY},
        // STRING: GAME 0x635878
        {"ENEMY_ACTION_RUNAWAY ", CMD_ENTITY_ACTION_RUNAWAY},
        // STRING: GAME 0x635860
        {"ENTITY_ACTION_RUNAWAY ", CMD_ENTITY_ACTION_RUNAWAY},
        // STRING: GAME 0x635848
        {"ENEMY_ACTION_SIDELOOK ", CMD_ENTITY_ACTION_SIDELOOK},
        // STRING: GAME 0x635830
        {"ENTITY_ACTION_SIDELOOK ", CMD_ENTITY_ACTION_SIDELOOK},
        // STRING: GAME 0x635818
        {"ENEMY_ACTION_BACKLOOK ", CMD_ENTITY_ACTION_BACKLOOK},
        // STRING: GAME 0x635800
        {"ENTITY_ACTION_BACKLOOK ", CMD_ENTITY_ACTION_BACKLOOK},
        // STRING: GAME 0x6357e4
        {"ENEMY_ACTION_RUNCLOSERTO ", CMD_ENTITY_ACTION_RUNCLOSERTO},
        // STRING: GAME 0x6357c8
        {"ENTITY_ACTION_RUNCLOSERTO ", CMD_ENTITY_ACTION_RUNCLOSERTO},
        // STRING: GAME 0x6357b8
        {"ENEMY_VIDIM ", CMD_ENTITY_VIDIM},
        // STRING: GAME 0x6357a8
        {"ENTITY_VIDIM ", CMD_ENTITY_VIDIM},
        // STRING: GAME 0x635794
        {"ENEMY_EXIT_RAILWAY ", CMD_ENTITY_EXIT_RAILWAY},
        // STRING: GAME 0x63577c
        {"ENTITY_EXIT_RAILWAY ", CMD_ENTITY_EXIT_RAILWAY},
        // STRING: GAME 0x635764
        {"ENEMY_MOVE_TO_FRAME ", CMD_ENTITY_MOVE_TO_FRAME},
        // STRING: GAME 0x63574c
        {"ENTITY_MOVE_TO_FRAME ", CMD_ENTITY_MOVE_TO_FRAME},
        // STRING: GAME 0x63573c
        {"ENEMY_GETSTATE ", CMD_ENTITY_GETSTATE},
        // STRING: GAME 0x635728
        {"ENTITY_GETSTATE ", CMD_ENTITY_GETSTATE},
        // STRING: GAME 0x635718
        {"ENEMY_BOX_GOTO ", CMD_ENTITY_BOX_GOTO},
        // STRING: GAME 0x635704
        {"ENTITY_BOX_GOTO ", CMD_ENTITY_BOX_GOTO},
        // STRING: GAME 0x6356f4
        {"ENEMY_BOX_TAKE ", CMD_ENTITY_BOX_TAKE},
        // STRING: GAME 0x6356e0
        {"ENTITY_BOX_TAKE ", CMD_ENTITY_BOX_TAKE},
        // STRING: GAME 0x6356d0
        {"ENEMY_BOX_PUT ", CMD_ENTITY_BOX_PUT},
        // STRING: GAME 0x6356c0
        {"ENTITY_BOX_PUT ", CMD_ENTITY_BOX_PUT},
        // STRING: GAME 0x6356a8
        {"ENEMY_ACTION_STEPAWAY ", CMD_ENTITY_ACTION_STEPAWAY},
        // STRING: GAME 0x635690
        {"ENTITY_ACTION_STEPAWAY ", CMD_ENTITY_ACTION_STEPAWAY},
        // STRING: GAME 0x635678
        {"ENTITY_ACTION_STRAFE ", CMD_ENTITY_ACTION_STRAFE},
        // STRING: GAME 0x635660
        {"ENEMY_ACTION_STRAFE ", CMD_ENTITY_ACTION_STRAFE},
        // STRING: GAME 0x63564c
        {"ENTITY_ACTION_JUMP ", CMD_ENTITY_ACTION_JUMP},
        // STRING: GAME 0x635638
        {"ENEMY_ACTION_JUMP ", CMD_ENTITY_ACTION_JUMP},
        // STRING: GAME 0x635620
        {"ENTITY_USE_DETECTOR ", CMD_ENTITY_USE_DETECTOR},
        // STRING: GAME 0x63560c
        {"ENEMY_USE_DETECTOR ", CMD_ENTITY_USE_DETECTOR},
        // STRING: GAME 0x6355f8
        {"ENTITY_SETSTATE ", CMD_ENTITY_SETSTATE},
        // STRING: GAME 0x6355e8
        {"ENEMY_SETSTATE ", CMD_ENTITY_SETSTATE},
        // STRING: GAME 0x6355d4
        {"ENTITY_LOCKSTATE ", CMD_ENTITY_LOCKSTATE},
        // STRING: GAME 0x6355c0
        {"ENEMY_LOCKSTATE ", CMD_ENTITY_LOCKSTATE},
        // STRING: GAME 0x6355ac
        {"ENTITY_TURNBACK ", CMD_ENTITY_TURNBACK},
        // STRING: GAME 0x63559c
        {"ENEMY_TURNBACK ", CMD_ENTITY_TURNBACK},
        // STRING: GAME 0x635588
        {"ENTITY_BRAINWASH ", CMD_ENTITY_BRAINWASH},
        // STRING: GAME 0x635574
        {"ENEMY_BRAINWASH ", CMD_ENTITY_BRAINWASH},
        // STRING: GAME 0x635560
        {"ENTITY_KICKDRIVER ", CMD_ENTITY_KICKDRIVER},
        // STRING: GAME 0x63554c
        {"ENEMY_KICKDRIVER ", CMD_ENTITY_KICKDRIVER},
        // STRING: GAME 0x635538
        {"ENTITY_GROUP_NEW ", CMD_ENTITY_GROUP_NEW},
        // STRING: GAME 0x635524
        {"ENEMY_GROUP_NEW ", CMD_ENTITY_GROUP_NEW},
        // STRING: GAME 0x635510
        {"ENTITY_GROUP_ADD ", CMD_ENTITY_GROUP_ADD},
        // STRING: GAME 0x6354fc
        {"ENEMY_GROUP_ADD ", CMD_ENTITY_GROUP_ADD},
        // STRING: GAME 0x6354e8
        {"ENTITY_GROUP_DEL ", CMD_ENTITY_GROUP_DEL},
        // STRING: GAME 0x6354d4
        {"ENEMY_GROUP_DEL ", CMD_ENTITY_GROUP_DEL},
        // STRING: GAME 0x6354bc
        {"ENTITY_ARREST_PLAYER ", CMD_ENTITY_ARREST_PLAYER},
        // STRING: GAME 0x6354a4
        {"ENEMY_ARREST_PLAYER ", CMD_ENTITY_ARREST_PLAYER},
        // STRING: GAME 0x635494
        {"ENTITY_NASERSE ", CMD_ENTITY_NASERSE},
        // STRING: GAME 0x635484
        {"ENEMY_NASERSE ", CMD_ENTITY_NASERSE},
        // STRING: GAME 0x63546c
        {"ENTITY_ACTIONSCLEAR ", CMD_ENTITY_ACTIONSCLEAR},
        // STRING: GAME 0x635458
        {"ENEMY_ACTIONSCLEAR ", CMD_ENTITY_ACTIONSCLEAR},
        // STRING: GAME 0x63543c
        {"ENTITY_BLOCK_CHECKPOINT ", CMD_ENTITY_BLOCK_CHECKPOINT},
        // STRING: GAME 0x635424
        {"ENEMY_BLOCK_CHECKPOINT ", CMD_ENTITY_BLOCK_CHECKPOINT},
        // STRING: GAME 0x635414
        {"ENTITY_SHUT_UP ", CMD_ENTITY_SHUT_UP},
        // STRING: GAME 0x635404
        {"ENEMY_SHUT_UP ", CMD_ENTITY_SHUT_UP},
        // STRING: GAME 0x6353ec
        {"ENTITY_DEBUG_GRAPHS ", CMD_ENTITY_DEBUG_GRAPHS},
        // STRING: GAME 0x6353d4
        {"ENTITY_ACTION_CARJUMP ", CMD_ENTITY_ACTION_CARJUMP},
        // STRING: GAME 0x6353c0
        {"ENEMY_PODVADIM_JAK ", CMD_ENTITY_PODVADIM_JAK},
        // STRING: GAME 0x6353a8
        {"ENTITY_PODVADIM_JAK ", CMD_ENTITY_PODVADIM_JAK},
        // STRING: GAME 0x635398
        {"ENEMY_WATCH ", CMD_ENTITY_WATCH},
        // STRING: GAME 0x635388
        {"ENTITY_WATCH ", CMD_ENTITY_WATCH},
        // STRING: GAME 0x635374
        {"ENEMY_GROUP_ADDCAR ", CMD_ENTITY_GROUP_ADDCAR},
        // STRING: GAME 0x63535c
        {"ENTITY_GROUP_ADDCAR ", CMD_ENTITY_GROUP_ADDCAR},
        // STRING: GAME 0x63533c
        {"ENTITY_GROUP_CHCIPNI_HAJZLE ", CMD_ENTITY_GROUP_CHCIPNI_HAJZLE},
        // STRING: GAME 0x635320
        {"ENEMY_GROUP_CHCIPNI_HAJZLE ", CMD_ENTITY_GROUP_CHCIPNI_HAJZLE},
        // STRING: GAME 0x635308
        {"ENEMY_NAROHYSEVYSER ", CMD_ENTITY_NAROHYSEVYSER},
        // STRING: GAME 0x6352f0
        {"ENTITY_NAROHYSEVYSER ", CMD_ENTITY_NAROHYSEVYSER},
        // STRING: GAME 0x6352d4
        {"ENTITY_ACTION_PHONECALL ", CMD_ENTITY_ACTION_PHONECALL},
        // STRING: GAME 0x6352bc
        {"ENEMY_ACTION_PHONECALL ", CMD_ENTITY_ACTION_PHONECALL},
        // STRING: GAME 0x6352a4
        {"ENTITY_NAPRDELIVAUTE ", CMD_ENTITY_NAPRDELIVAUTE},
        // STRING: GAME 0x63528c
        {"ENEMY_NAPRDELIVAUTE ", CMD_ENTITY_NAPRDELIVAUTE},
        // STRING: GAME 0x635274
        {"ENTITY_FOLLOWPLAYER ", CMD_ENTITY_FOLLOWPLAYER},
        // STRING: GAME 0x635260
        {"ENEMY_FOLLOWPLAYER ", CMD_ENTITY_FOLLOWPLAYER},
        // STRING: GAME 0x635244
        {"ENTITY_AZ_PO_PANICE_HOVNO ", CMD_ENTITY_AZ_PO_PANICE_HOVNO},
        // STRING: GAME 0x635228
        {"ENEMY_AZ_PO_PANICE_HOVNO ", CMD_ENTITY_AZ_PO_PANICE_HOVNO},
        // STRING: GAME 0x635214
        {"ENEMY_NEVYHAZUJ ", CMD_ENEMY_NEVYHAZUJ},
        {"ENEMY_NEVYHAZUJ ", CMD_ENEMY_NEVYHAZUJ},
        // STRING: GAME 0x6351fc
        {"ENEMY_IGNORE_CORPSE ", CMD_ENTITY_IGNORE_CORPSE},
        // STRING: GAME 0x6351e4
        {"ENTITY_IGNORE_CORPSE ", CMD_ENTITY_IGNORE_CORPSE},
        // STRING: GAME 0x6351d0
        {"ENEMY_BLASTFIRE ", CMD_ENTITY_BLASTFIRE},
        // STRING: GAME 0x6351bc
        {"ENTITY_BLASTFIRE ", CMD_ENTITY_BLASTFIRE}
    };
    for (int i = 0; i < NUM_ENTITY_COMMANDS; i++)
    {
        int name_len = strlen(commands[i].name);
        int line_len = strlen(line);
        int adj = 1;
        if (line[line_len - 1] == ' ')
            adj = 0;
        if (line_len < name_len - adj)
            continue;
        len = Min(name_len, line_len);
        if (!_strnicmp(line, commands[i].name, len))
        {
            if (commands[i].command != -1)
                return commands[i].command;
            break;
        }
    }
    return C_program::DecodeInstruction(line, len);
}

// The entity's commands as the editor shows them (sprintf's arguments follow the parameters' layout: a command's
// extra or missing arguments against its format are the original's)
// FUNCTION: GAME 0x51f3e0
void C_entity::DecompileCommand(int i, char *s)
{
    if (i >= 0 && i < instructions.size())
    {
        S_instruction &ins = instructions[i];
        switch (ins.command)
        {
        case CMD_ENTITY_MOVE:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            if (p[0] == -1)
                // STRING: GAME 0x636128
                sprintf(s, "Entity_Move %.0f, %s", f[1],
                    ((char *)p)[8] ? "run" :
                    // STRING: GAME 0x636140
                    "walk");
            else
                // STRING: GAME 0x636110
                sprintf(s, "Entity_Move flt[%i], %s", p[0], ((char *)p)[8] ? "run" : "walk");
            break;
        }
        case CMD_ENTITY_PLAYANIM:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x6360e4
            sprintf(s, "Entity_Playanim %s,%d,%s", (char *)p, p[16],
                // STRING: GAME 0x636108
                ((char *)p)[0x44] ? "single" :
                // STRING: GAME 0x636100
                "loop");
            break;
        }
        case CMD_ENTITY_STOPANIM:
            // STRING: GAME 0x6360d0
            sprintf(s, "Entity_Stopanim ()");
            break;
        case CMD_ENTITY_LOOKTO:
        {
            float *f = (float *)ins.params;
            // STRING: GAME 0x6360b0
            sprintf(s, "Entity_LookTo(%.2f,%.2f,%.2f)", f[0], f[1], f[2]);
            break;
        }
        case CMD_ENTITY_LOOK:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x6360a0
            sprintf(s, "Entity_Look(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_WAIT:
            // STRING: GAME 0x636090
            sprintf(s, "Entity_Wait()");
            break;
        case CMD_ENTITY_TALK:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x63607c
            sprintf(s, "Entity_Talk(%d,%d)", p[0], p[1], p[2]);
            break;
        }
        case CMD_ENTITY_STOP:
            // STRING: GAME 0x63606c
            sprintf(s, "Entity_Stop()");
            break;
        case CMD_ENTITY_USECAR:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x636050
            sprintf(s, "Enemy_UseCar act[%i], %i", p[0], p[1]);
            break;
        }
        case CMD_COMPAREOWNERWITH:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x63602c
            sprintf(s, "CompareOwnerWith act[%i], %i, %i", p[0], p[1], p[2]);
            break;
        }
        case CMD_ENTITY_FINDCORNER:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x636014
            sprintf(s, "Entity_FindCorner(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_MOVE_TO_CAR:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635ff8
            sprintf(s, "Entity_MoveToCar(%d,%d,%d)", p[0], p[1], p[2]);
            break;
        }
        case CMD_ENTITY_CAR_HUNT:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635fd8
            sprintf(s, "Entity_CarHunt(%d,%d,%d,%d,%f)", p[0], p[1], p[2], p[3], (uint)p[4] * .01f);
            break;
        }
        case CMD_ENTITY_CAR_ESCAPE:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635fb0
            sprintf(s, "Entity_CarEscape(%d,%d,%d,%d,%f,%f,%f)", p[0], p[1], p[2], p[3], f[4], f[5], f[6]);
            break;
        }
        case CMD_ENTITY_CAR_MOVETO:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635f8c
            sprintf(s, "Entity_CarMoveTo(%d,%d,%d,%d,%d)", p[0], p[1], p[2], p[3], p[4]);
            break;
        }
        case CMD_ENTITY_BLUESCREEN:
            // STRING: GAME 0x635f78
            sprintf(s, "Entity_BlueScreen()");
            break;
        case CMD_ENTITY_TEXT:
            // STRING: GAME 0x635f68
            sprintf(s, "Entity_Text(%s)", (char *)ins.params);
            break;
        case CMD_ENTITY_ACTION_MOVE:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635f4c
            sprintf(s, "Entity_ActionMove(%d,%d)", p[0], p[1]);
            break;
        }
        case CMD_ENTITY_ACTION_FOLLOW:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635f28
            sprintf(s, "Entity_ActionFollow(%d,%f,%s,%d)", p[0], f[3],
                (p[1] & 1) ? "CROUCH" :
                "",
                p[2]);
            break;
        }
        case CMD_ENTITY_ENTER_DOOR:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635f10
            sprintf(s, "Entity_EnterDoor(%d,%d)", p[0], p[1]);
            break;
        }
        case CMD_ENTITY_ACTION_FIRE:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635ef4
            sprintf(s, "Entity_ActionFire(%d,%f)", p[0], f[1]);
            break;
        }
        case CMD_ENTITY_USE_RAILWAY:
        {
            float *f = (float *)ins.params;
            // STRING: GAME 0x635edc
            sprintf(s, "Entity_UseRailway(%f)", sqrt(f[0]));
            break;
        }
        case CMD_ENTITY_ACTION_RUNAWAY:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635ebc
            sprintf(s, "Entity_ActionRunaway(%d,%f,%d)", p[0], f[2], p[1]);
            break;
        }
        case CMD_ENTITY_ACTION_SIDELOOK:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635e9c
            sprintf(s, "Entity_ActionSidelook(%d,%f)", p[0], p[1]);
            break;
        }
        case CMD_ENTITY_ACTION_BACKLOOK:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635e80
            sprintf(s, "Entity_ActionBacklook(%f)", p[0]);
            break;
        }
        case CMD_ENTITY_ACTION_RUNCLOSERTO:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635e5c
            sprintf(s, "Entity_ActionRunCloserTo(%d,%f,%f)", p[0], f[1], f[2]);
            break;
        }
        case CMD_ENTITY_VIDIM:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635e48
            sprintf(s, "Entity_Blind(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_EXIT_RAILWAY:
            // STRING: GAME 0x635e30
            sprintf(s, "Entity_ExitRailway()");
            break;
        case CMD_ENTITY_MOVE_TO_FRAME:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635e14
            sprintf(s, "EntityMoveToFrame(%d,%f)", p[0], f[2], p[1]);
            break;
        }
        case CMD_ENTITY_GETSTATE:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635e00
            sprintf(s, "Entity_GetState(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_BOX_GOTO:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635de8
            sprintf(s, "Entity_BoxGoto(%d,%f)", p[0], f[1]);
            break;
        }
        case CMD_ENTITY_BOX_TAKE:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635dd4
            sprintf(s, "Entity_BoxTake(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_BOX_PUT:
            // STRING: GAME 0x635dc4
            sprintf(s, "Entity_BoxPut()");
            break;
        case CMD_ENTITY_USE_DETECTOR:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635dac
            sprintf(s, "Entity_UseDetector(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_SETSTATE:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635d8c
            sprintf(s, "Entity_SetState(%d,%d,%d,%f)", p[0], p[1], p[2]);
            break;
        }
        case CMD_ENTITY_LOCKSTATE:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635d68
            sprintf(s, "Entity_LockState(%d,%d,%d,%d,%f)", p[0], p[1], p[2], f[3]);
            break;
        }
        case CMD_ENTITY_TURNBACK:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635d54
            sprintf(s, "Entity_TurnBack(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_BRAINWASH:
            // STRING: GAME 0x635d40
            sprintf(s, "Entity_BrainWash()");
            break;
        case CMD_ENTITY_GROUP_NEW:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635d2c
            sprintf(s, "Entity_GroupNew(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_GROUP_ADD:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635d10
            sprintf(s, "Entity_GroupAdd(%d,%d,%d)", p[0], p[1], p[2]);
            break;
        }
        case CMD_ENTITY_GROUP_DEL:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635cf8
            sprintf(s, "Entity_GroupDel(%d,%d)", p[0], p[1]);
            break;
        }
        case CMD_ENTITY_ARREST_PLAYER:
            // STRING: GAME 0x635ce0
            sprintf(s, "Entity_ArrestPlayer()");
            break;
        case CMD_ENTITY_NASERSE:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635cc8
            sprintf(s, "Entity_NaserSe(%d,%f)", p[0], f[1]);
            break;
        }
        case CMD_ENTITY_ACTIONSCLEAR:
            // STRING: GAME 0x635cb0
            sprintf(s, "Entity_ActionsClear()");
            break;
        case CMD_ENTITY_BLOCK_CHECKPOINT:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635c94
            sprintf(s, "Entity_BlockCheckpoint(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_SHUT_UP:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635c80
            sprintf(s, "Entity_ShutUp(%d)", p[0]);
            break;
        }
        case CMD_ENTITY_PODVADIM_JAK:
        {
            int *p = (int *)ins.params;
            if ((uint)p[0] > 0)
                // STRING: GAME 0x635c5c
                sprintf(s, "Entity_Podvadim_jak_Pavel_Tretera", p[0]);
            else
                // STRING: GAME 0x635c48
                sprintf(s, "Entity_Nepodvadim", p[0]);
            break;
        }
        case CMD_ENTITY_WATCH:
        {
            int *p = (int *)ins.params;
            float *f = (float *)ins.params;
            // STRING: GAME 0x635c28
            sprintf(s, "Entity_Watch(%d,%d,%d,%f,%f)", p[0], p[1], p[2], f[3], f[4]);
            break;
        }
        case CMD_ENTITY_GROUP_ADDCAR:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635c08
            sprintf(s, "Entity_GroupAddCar(%d,%d,%f)", p[0], p[1], (uint)p[2] * .01f);
            break;
        }
        case CMD_ENTITY_GROUP_CHCIPNI_HAJZLE:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635be4
            sprintf(s, "Entity_GroupCHcipniHajzle(%d,%d)", p[0], p[1]);
            break;
        }
        case CMD_ENTITY_NAROHYSEVYSER:
            // STRING: GAME 0x635bcc
            sprintf(s, "Entity_NaRohySeVyser");
            break;
        case CMD_ENTITY_NAPRDELIVAUTE:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635bb4
            sprintf(s, "Entity_NaPrdeliVaute %s",
                p[0] == 1 ? "yes" :
                "no");
            break;
        }
        case CMD_ENTITY_FOLLOWPLAYER:
        {
            int *p = (int *)ins.params;
            // STRING: GAME 0x635b9c
            sprintf(s, "Entity_FollowPlayer %s", p[0] == 1 ? "yes" : "no");
            break;
        }
        case CMD_ENTITY_AZ_PO_PANICE_HOVNO:
            // STRING: GAME 0x635b84
            sprintf(s, "Entity_PoPaniceHovno");
            break;
        case CMD_ENEMY_NEVYHAZUJ:
            // STRING: GAME 0x635b70
            sprintf(s, "Entity_Nevyhazuj");
            break;
        case CMD_ENTITY_IGNORE_CORPSE:
            // STRING: GAME 0x635b5c
            sprintf(s, "Entity_IgnoreCorpse");
            break;
        case CMD_ENTITY_BLASTFIRE:
            // STRING: GAME 0x635b48
            sprintf(s, "Entity_BlastFire");
            break;
        default:
            C_program::DecompileCommand(i, s);
            break;
        }
    }
}

// The entity's script commands (PS2 name); the others are C_program's. SKELETON v1 by PR1: prologue, end, marker.
// Case numbers are 0x1000 + the jump table's index (names come from DI's cmd_defines.py).
// FUNCTION: GAME 0x51fda0
void C_entity::Process(uint time)
{
    if (cur_command >= instructions.size())
    {
        ai_priority = 0.0f;
        return;
    }
    // Whether the command's time counts: not for C_program's commands, whose Process counts it (PS2's flag, kept on
    // its stack)
    bool add_time = true;
    // The script's wait on the AI's job (0x2000 asks to go on), unless the job is done (0x200)
    if ((script_flags & ESCRIPTF_UNKNOWN_2000) && !(script_flags & ESCRIPTF_JOB_DONE))
    {
        NextCommand(NULL);
        script_flags &= ~ESCRIPTF_UNKNOWN_2000;
    }
    switch (instructions[cur_command].command)
    {
    case CMD_ENTITY_MOVE:
    {
        if (unknown_f0c != 1)
        {
            S_entity_move_params *p = (S_entity_move_params *)instructions[cur_command].params;
            if (num_float_regs > p->node.reg)
            {
                int id = (int)(p->node.reg < 0 ? p->node.value : float_regs[p->node.reg]);
                if (id != -1)
                {
                    int node = act_mission->web_path->FindNodeID(id);
                    if (node != -1)
                    {
                        S_vector pos = act_mission->web_path->nodes[node].GetPos();
                        // unused (PS2 reads the entity's position there too)
                        S_vector my_pos = GetFrame()->GetWorldPos();
                        uint run = p->run != 0;
                        Do_Crouched(false);
                        Do_Aimed(false);
                        ai_action *job = action_manager.NewMove(pos, 0, ENTITY_JOB_PARENT, run, 0.0f, NULL, 0);
                        action_manager.AddJob(job);
                        ForceAI(0, 1, 0, 0.0f);
                        unknown_f0c = 1;
                        script_flags |= ESCRIPTF_JOB_RUNNING;
                    }
                    else
                    {
                        NextCommand(NULL);
                        break;
                    }
                }
                else
                {
                    NextCommand(NULL);
                    break;
                }
            }
            else
            {
                NextCommand(NULL);
                break;
            }
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_PLAYANIM:
    {
        S_playanim_params *p = (S_playanim_params *)instructions[cur_command].params;
        idle_time = -1;
        breath_time = -1;
        anim_machine.SetAnim(p->anim, false, false, p->simple, 4.0f, 0.0f, true, true, NULL, true, -1);
        if (num_float_regs > p->result_reg && p->result_reg >= 0)
        {
            uint anim_time, anim_length;
            anim_machine.GetActiveAnimTime(anim_time, anim_length);
            float_regs[p->result_reg] = (float)anim_length;
        }
        script_flags |= ESCRIPTF_ANIM;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_STOPANIM:
        anim_id = 0;
        Do_Breath();
        script_flags &= ~ESCRIPTF_ANIM;
        NextCommand(NULL);
        break;
    case CMD_ENTITY_LOOKTO:
    {
        S_vector *p = (S_vector *)instructions[cur_command].params;
        look_pos = *p;
        script_flags &= ~ESCRIPTF_UNKNOWN_10;
        script_flags |= ESCRIPTF_JOB;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_LOOK:
    {
        int *p = (int *)instructions[cur_command].params;
        if ((uint)p[0] < (uint)num_actor_regs && actor_regs[p[0]] && actor_regs[p[0]]->frame)
        {
            look_pos = actor_regs[p[0]]->frame->GetWorldPos();
            int t = actor_regs[p[0]]->GetType();
            if (t >= ACTOR_PLAYER && t <= ACTOR_HUMAN || t == ACTOR_ENTITY)
                look_pos += S_vector(0.0f, 1.5f, 0.0f);
            script_flags &= ~ESCRIPTF_UNKNOWN_10;
            script_flags |= ESCRIPTF_JOB;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_WAIT:
        if (script_flags & ESCRIPTF_TALKING)
        {
            if (DabingIsSpeaking(unknown_f0c))
                break;
            script_flags &= ~ESCRIPTF_TALKING;
            act_mission->GetGame()->DelHumanTalk(NULL, unknown_f0c);
            if (!(script_flags & ESCRIPTF_UNKNOWN_10))
                break;
            unknown_f0c = 0;
        }
        else if (!(script_flags & ESCRIPTF_UNKNOWN_10))
            break;
        NextCommand(NULL);
        break;
    case CMD_ENTITY_TALK:
    {
        S_entity_talk_params *p = (S_entity_talk_params *)instructions[cur_command].params;
        if (p->reg == -1)
        {
            unknown_f0c = DabingGetFreeChanel();
            DabingSetHuman(unknown_f0c, this);
            DabingSpeak(unknown_f0c, p->speech, true, p->kind);
            script_flags |= ESCRIPTF_TALKING;
            act_mission->GetGame()->AddHumanTalk(this, unknown_f0c);
        }
        if ((uint)p->reg < (uint)num_actor_regs && actor_regs[p->reg])
        {
            int t = actor_regs[p->reg]->GetType();
            if (t >= ACTOR_PLAYER && t <= ACTOR_HUMAN || t == ACTOR_ENTITY)
            {
                unknown_f0c = DabingGetFreeChanel();
                DabingSetHuman(unknown_f0c, (C_human *)actor_regs[p->reg]);
                DabingSpeak(unknown_f0c, p->speech, true, p->kind);
                script_flags |= ESCRIPTF_TALKING;
                act_mission->GetGame()->AddHumanTalk((C_human *)actor_regs[p->reg], unknown_f0c);
            }
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_STOP:
        unknown_f10 = 0;
        script_flags &= ~(ESCRIPTF_ANIM | ESCRIPTF_RUN | ESCRIPTF_JOB);
        script_flags |= ESCRIPTF_UNKNOWN_10;
        NextCommand(NULL);
        break;
    case CMD_ENTITY_USECAR:
    {
        S_entity_usecar_params *p = (S_entity_usecar_params *)instructions[cur_command].params;
        if (p->reg >= 0 && p->reg < num_actor_regs)
        {
            if (!car && !using_car)
            {
                if (!actor_regs[p->reg])
                    break;
                if (actor_regs[p->reg]->GetType() != ACTOR_CAR)
                    break;
                if (!((C_car *)actor_regs[p->reg])->GetOwner(p->seat))
                {
                    if (((C_car *)actor_regs[p->reg])->speed > 0.1f)
                        break;
                    if ((GetFrame()->GetWorldPos() - actor_regs[p->reg]->frame->GetWorldPos()).Square() < 9.0f)
                    {
                        Use_Actor(actor_regs[p->reg], 1, p->seat, 0);
                        break;
                    }
                    NextCommand(NULL);
                    break;
                }
                else
                {
                    NextCommand(NULL);
                    break;
                }
            }
            if (IsReady())
                NextCommand(NULL);
            break;
        }
        if (!IsReady())
            break;
        if (car && car->GetType() == ACTOR_CAR && !using_car)
        {
            if (car->speed < 0.5f)
                Use_Actor(car, 2, 0, 0);
            break;
        }
        else
        {
            NextCommand(NULL);
            break;
        }
    }
    case CMD_COMPAREOWNERWITH:
    {
        S_entity_compareowner_params *p = (S_entity_compareowner_params *)instructions[cur_command].params;
        C_car *owner_car = car;
        if (p->reg < 0 || p->reg >= num_actor_regs)
        {
            NextCommand(NULL);
            break;
        }
        if (owner_car && owner_car->GetType() == ACTOR_CAR && car_action_time >= 0)
            owner_car = NULL;
        char label[16];
        if (owner_car == actor_regs[p->reg])
            sprintf(label, "%i", p->value_same);
        else
            sprintf(label, "%i", p->value_other);
        NextCommand(label);
        break;
    }
    case CMD_ENTITY_FINDCORNER:
    {
        int *p = (int *)instructions[cur_command].params;
        S_vector pos_a = GetFrame()->GetWorldPos();
        S_vector pos_b = pos_a;
        if (p[0] < num_actor_regs && p[0] >= 0 && actor_regs[p[0]])
            pos_b = actor_regs[p[0]]->frame->GetWorldPos();
        if (AIManager.wayfind.FindWayCORNERNEAR(pos_a, pos_b, ENTITY_JOB_PARENT, NULL, false))
        {
            unknown_f10 = 1;
            if (unknown_11b0)
            {
                unknown_11b0->Destroy();
                delete unknown_11b0;
                unknown_11b0 = NULL;
            }
            unknown_11b0 = AIManager.wayfind.GetOptimalPath();
            if (unknown_11b0)
                unknown_11b0->GetNextNormalWaypoint(GetFrame()->GetPos(), false);
            script_flags &= ~ESCRIPTF_UNKNOWN_10;
            NextCommand(NULL);
            break;
        }
        else
        {
            NextCommand(NULL);
            break;
        }
    }
    case CMD_ENTITY_MOVE_TO_CAR:
    {
        S_entity_move_to_car_params *p = (S_entity_move_to_car_params *)instructions[cur_command].params;
        uint run = 0;
        if (unknown_f0c != 1 && (uint)p->reg < (uint)num_actor_regs && actor_regs[p->reg] &&
            actor_regs[p->reg]->GetType() == ACTOR_CAR)
        {
            if (p->unknown_8)
                run |= 1;
            ai_action *job = action_manager.NewMoveToCar((C_car *)actor_regs[p->reg], 200.0f, 0.3f, p->unknown_4, run,
                ENTITY_JOB_PARENT, NULL, 0);
            action_manager.AddJob(job);
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_CAR_HUNT:
    {
        S_entity_car_hunt_params *p = (S_entity_car_hunt_params *)instructions[cur_command].params;
        if ((uint)p->car_reg >= (uint)num_actor_regs || (uint)p->target_reg >= (uint)num_actor_regs)
            break;
        C_car *hunter = (C_car *)actor_regs[p->car_reg];
        C_actor *target = actor_regs[p->target_reg];
        if (!hunter || !target)
            break;
        if (unknown_f0c != 1)
        {
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(hunter, target, p->how, p->time,
                S_vector(0.0f, 0.0f, 0.0f), (float)p->factor * 0.01f);
            unknown_f0c = 1;
        }
        switch (act_mission->GetGame()->GetSledovacka()->ActionStatus(hunter))
        {
        case C_sledovacka::STATUS_DONE:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(hunter);
            unknown_f0c = 0;
            if ((uint)p->result_reg < (uint)num_float_regs)
                float_regs[p->result_reg] = 0.0f;
            NextCommand(NULL);
            break;
        case C_sledovacka::STATUS_FAILED:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(hunter);
            hunter->SetDriver(true);
            if ((uint)p->result_reg < (uint)num_float_regs)
                float_regs[p->result_reg] = 1.0f;
            break;
        case C_sledovacka::STATUS_DRIVER_DEAD:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(hunter);
            Death();
            unknown_f0c = 0;
            if ((uint)p->result_reg < (uint)num_float_regs)
                float_regs[p->result_reg] = 2.0f;
            NextCommand(NULL);
            break;
        }
        break;
    }
    case CMD_ENTITY_CAR_ESCAPE:
    {
        S_entity_car_escape_params *p = (S_entity_car_escape_params *)instructions[cur_command].params;
        if ((uint)p->car_reg >= (uint)num_actor_regs || (uint)p->target_reg >= (uint)num_actor_regs ||
            (uint)p->frame_reg >= (uint)num_frame_regs)
            break;
        C_car *escaper = (C_car *)actor_regs[p->car_reg];
        C_actor *target = actor_regs[p->target_reg];
        if (!escaper || !target)
            break;
        I3D_frame *place = frame_regs[p->frame_reg];
        if (!place)
            break;
        S_vector pos = place->GetWorldPos();
        if (unknown_f0c != 1)
        {
            act_mission->GetGame()->GetSledovacka()->AddCarEscape(escaper, target, pos, p->stop != 0, p->speed, p->dist,
                p->factor);
            unknown_f0c = 1;
        }
        switch (act_mission->GetGame()->GetSledovacka()->ActionStatus(escaper))
        {
        case C_sledovacka::STATUS_DONE:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(escaper);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        case C_sledovacka::STATUS_FAILED:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(escaper);
            escaper->SetDriver(true);
            break;
        case C_sledovacka::STATUS_DRIVER_DEAD:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(escaper);
            Death();
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        break;
    }
    case CMD_ENTITY_CAR_MOVETO:
    {
        S_entity_car_moveto_params *p = (S_entity_car_moveto_params *)instructions[cur_command].params;
        if ((uint)p->car_reg >= (uint)num_actor_regs || (uint)p->frame_reg >= (uint)num_frame_regs)
            break;
        C_car *mover = (C_car *)actor_regs[p->car_reg];
        if (!car || car != mover)
        {
            NextCommand(NULL);
            break;
        }
        if (!mover)
            break;
        I3D_frame *place = frame_regs[p->frame_reg];
        if (!place)
            break;
        S_vector pos = place->GetWorldPos();
        if (unknown_f0c != 1)
        {
            act_mission->GetGame()->GetSledovacka()->AddCarMoveTo(mover, pos, p->back == 1, p->stop != 0, p->flags);
            unknown_f0c = 1;
        }
        switch (act_mission->GetGame()->GetSledovacka()->ActionStatus(mover))
        {
        case C_sledovacka::STATUS_DONE:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(mover);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        case C_sledovacka::STATUS_FAILED:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(mover);
            mover->SetDriver(true);
            break;
        case C_sledovacka::STATUS_DRIVER_DEAD:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(mover);
            Death();
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        break;
    }
    case CMD_ENTITY_BLUESCREEN:
    case CMD_ENTITY_TEXT:
        NextCommand(NULL);
        break;
    case CMD_ENTITY_ACTION_MOVE:
    {
        if (unknown_f0c != 1)
        {
            S_entity_action_move_params *p = (S_entity_action_move_params *)instructions[cur_command].params;
            int node = act_mission->web_path->FindNodeID(p->node);
            if (node == -1)
            {
                unknown_f0c = 0;
                NextCommand(NULL);
                break;
            }
            S_vector pos;
            pos = act_mission->web_path->nodes[node].GetPos();
            ai_action *job = action_manager.NewMove(pos, p->unknown_4, ENTITY_JOB_PARENT, 0, 0.4f, NULL, 0);
            Do_Crouched(false);
            Do_Aimed(false);
            action_manager.AddJob(job);
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_FOLLOW:
    {
        S_entity_action_follow_params *p = (S_entity_action_follow_params *)instructions[cur_command].params;
        if (unknown_f0c != 1 && (uint)p->reg < (uint)num_actor_regs && actor_regs[p->reg])
        {
            uint flags = p->flags & ~FOLLOWF_NONEXT;
            Do_Aimed(false);
            ai_action *follow = action_manager.NewFollow(actor_regs[p->reg], p->unknown_c, ENTITY_JOB_PARENT, flags,
                NULL, 0);
            ai_action *turn = action_manager.NewTurnTo(actor_regs[p->reg], follow->uid);
            action_manager.AddJob(follow);
            action_manager.AddIdle(turn);
            if ((p->flags & FOLLOWF_TARGET) && (uint)p->frame_reg < (uint)num_frame_regs && frame_regs[p->frame_reg])
            {
                S_vector pos = frame_regs[p->frame_reg]->GetWorldPos();
                AIManager.follow.AddFollower(this, actor_regs[p->reg], pos);
            }
            else
                AIManager.follow.AddFollower(this, actor_regs[p->reg]);
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
            if (p->flags & FOLLOWF_NONEXT)
                script_flags |= ESCRIPTF_UNKNOWN_1000;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        if (p->flags & FOLLOWF_NONEXT)
        {
            unknown_f0c = 0;
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ENTER_DOOR:
    {
        int *p = (int *)instructions[cur_command].params;
        if (script_flags & ESCRIPTF_ENTER_DOOR)
        {
            switch (unknown_f0c)
            {
            case 0:
            {
                S_vector pos_a = GetFrame()->GetWorldPos();
                S_vector pos_b = actor_regs[p[0]]->frame->GetWorldPos();
                S_vector d = pos_b - pos_a;
                d.y = 0.0f;
                if (!(d.Magnitude() < 1.0f))
                    break;
                if (unknown_11b0)
                {
                    unknown_11b0->Destroy();
                    delete unknown_11b0;
                }
                unknown_11b0 = NULL;
                C_actor *door = actor_regs[p[0]];
                if (((C_door *)door)->state == C_door::STATE_CLOSED)
                {
                    Use_Actor(door, 0, 0, 0);
                    break;
                }
                script_flags &= ~ESCRIPTF_UNKNOWN_10;
                unknown_f10 = 0;
                unknown_f0c = 1;
                script_flags |= ESCRIPTF_JOB;
                look_pos = pos_b;
                break;
            }
            case 1:
            {
                if (!(script_flags & ESCRIPTF_UNKNOWN_10))
                    break;
                if (((C_door *)actor_regs[p[0]])->state != C_door::STATE_OPEN)
                    break;
                S_vector pos_a = GetFrame()->GetWorldPos();
                S_vector pos_b = actor_regs[p[0]]->frame->GetWorldPos();
                S_vector d;
                d = pos_b - pos_a;
                d.y = 0.0f;
                d.Normalize();
                pos_b += d;
                if (unknown_11b0)
                {
                    unknown_11b0->Destroy();
                    delete unknown_11b0;
                    unknown_11b0 = NULL;
                }
                AIManager.wayfind.FindWaySHORTEST(pos_a, pos_b, ENTITY_JOB_PARENT, false);
                unknown_11b0 = AIManager.wayfind.GetOptimalPath();
                if (unknown_11b0)
                {
                    unknown_11b0->GetNextNormalWaypoint(pos_a, false);
                    unknown_f0c = p[1] == 0 ? 4 : 2;
                    script_flags &= ~ESCRIPTF_UNKNOWN_10;
                    unknown_f10 = 1;
                    break;
                }
                script_flags |= ESCRIPTF_UNKNOWN_10;
                NextCommand(NULL);
                break;
            }
            case 2:
            {
                if (!(script_flags & ESCRIPTF_UNKNOWN_10))
                    break;
                S_vector pos = actor_regs[p[0]]->frame->GetWorldPos();
                script_flags &= ~ESCRIPTF_UNKNOWN_10;
                script_flags |= ESCRIPTF_JOB;
                look_pos = pos;
                unknown_f0c = 3;
                break;
            }
            case 3:
                if (!(script_flags & ESCRIPTF_UNKNOWN_10))
                    break;
                Use_Actor(actor_regs[p[0]], 0, 0, 0);
                unknown_f0c = 4;
                break;
            case 4:
                if (!(script_flags & ESCRIPTF_UNKNOWN_10))
                    break;
                script_flags &= ~ESCRIPTF_ENTER_DOOR;
                NextCommand(NULL);
                break;
            }
        }
        else
        {
            if ((uint)p[0] >= (uint)num_actor_regs || !actor_regs[p[0]] || actor_regs[p[0]]->GetType() != ACTOR_DOOR)
            {
                NextCommand(NULL);
                break;
            }
            S_vector pos_a = GetFrame()->GetWorldPos();
            S_vector pos_b = actor_regs[p[0]]->frame->GetWorldPos();
            AIManager.wayfind.FindWaySHORTEST(pos_a, pos_b, ENTITY_JOB_PARENT, false);
            if (unknown_11b0)
            {
                unknown_11b0->Destroy();
                delete unknown_11b0;
                unknown_11b0 = NULL;
            }
            unknown_11b0 = AIManager.wayfind.GetOptimalPath();
            if (!unknown_11b0)
            {
                NextCommand(NULL);
                break;
            }
            unknown_11b0->GetNextNormalWaypoint(pos_a, false);
            unknown_f0c = 0;
            script_flags |= ESCRIPTF_ENTER_DOOR;
            script_flags &= ~ESCRIPTF_UNKNOWN_10;
            unknown_f10 = 1;
        }
        break;
    }
    case CMD_ENTITY_ACTION_FIRE:
    {
        int *p = (int *)instructions[cur_command].params;
        float *fp = (float *)p;
        if (unknown_f0c != 1 && (uint)p[0] < (uint)num_actor_regs && actor_regs[p[0]])
        {
            WeaponChoose();
            float range;
            if (fp[1] < 0.0f)
                range = WeaponGetBestRange();
            else
                range = fp[1];
            if (car)
            {
                uint fire_flags = (script_flags & ESCRIPTF_NAPRDELIVAUTE ? FIREF_NO_SEAT_SWITCH : 0) | FIREF_UNKNOWN_4;
                ai_action *fire = action_manager.NewFire(actor_regs[p[0]], -1.0f, fire_flags, 0);
                action_manager.NewJob(fire);
            }
            else
            {
                uint fire_flags = (script_flags & ESCRIPTF_NAPRDELIVAUTE ? FIREF_NO_SEAT_SWITCH : 0) | FIREF_UNKNOWN_4;
                ai_action *follow = action_manager.NewFollow(actor_regs[p[0]], range, ENTITY_JOB_PARENT, FOLLOWF_RUN,
                    NULL, 0);
                ai_action *turn = action_manager.NewTurnTo(actor_regs[p[0]], follow->uid);
                ai_action *fire = action_manager.NewFire(actor_regs[p[0]], -1.0f, fire_flags, follow->uid);
                action_manager.NewJob(follow);
                action_manager.NewIdle(turn);
                action_manager.NewModifier(fire);
                action_manager.AddModifier(action_manager.NewCarJump(1, follow->uid));
            }
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_USE_RAILWAY:
    {
        float *p = (float *)instructions[cur_command].params;
        if (script_flags & ESCRIPTF_RAILWAY)
        {
            switch (unknown_f0c)
            {
            case 0:
            {
                S_vector d = GetFrame()->GetWorldPos() - unknown_ef0;
                if ((script_flags & ESCRIPTF_UNKNOWN_10) || d.x * d.x + d.y * d.y + d.z * d.z < 0.25f)
                {
                    if (unknown_11b0)
                    {
                        unknown_11b0->Destroy();
                        delete unknown_11b0;
                        unknown_11b0 = NULL;
                        script_flags |= ESCRIPTF_UNKNOWN_10;
                        script_flags &= ~ESCRIPTF_JOB;
                        unknown_f10 = 0;
                    }
                    Use_Actor(used_railway, 1, 0, 0);
                    unknown_f0c = 1;
                }
                break;
            }
            case 1:
                if (!IsReady())
                    break;
                used_railway->Unlock();
                unknown_ef0 = GetFrame()->GetPos();
                unknown_f0c = 2;
                break;
            case 2:
            {
                C_railway *rail = used_railway;
                S_vector d = unknown_ef0 - GetFrame()->GetPos();
                float sq = d.Square();
                Go_Front(false);
                if (rail->metro)
                    sq -= 1.0f;
                else
                    sq -= 1.0f;
                if (!(sq > 0.0f))
                    break;
                Do_Breath();
                unknown_f0c = 3;
                break;
            }
            case 3:
                Turn_Turn();
                unknown_f0c = 4;
                break;
            case 4:
                if (!IsReady())
                    break;
                unknown_f0c = 5;
                break;
            case 5:
                used_railway = NULL;
                Do_Breath();
                unknown_f0c = 0;
                script_flags &= ~ESCRIPTF_RAILWAY;
                NextCommand(NULL);
                break;
            }
            break;
        }
        std::vector<C_actor *> &actors = act_mission->game->active_actors;
        S_vector my_pos = GetFrame()->GetWorldPos();
        for (uint i = 0; i < actors.size(); i++)
        {
            C_railway *rail = (C_railway *)actors[i];
            if (rail->GetType() != ACTOR_RAILWAY)
                continue;
            if (!rail->isInStation())
                continue;
            S_vector d = rail->frame->GetWorldPos() - my_pos;
            if (!(d.x * d.x + d.y * d.y + d.z * d.z < p[0]))
                continue;
            S_vector entry, dir;
            uint wagon;
            rail->GetOuterEntry(my_pos, &entry, &dir, &wagon);
            rail->Lock();
            unknown_f10 = 1;
            used_railway = rail;
            unknown_f0c = 0;
            unknown_ef0 = entry;
            if (unknown_11b0)
            {
                unknown_11b0->Destroy();
                delete unknown_11b0;
                unknown_11b0 = NULL;
            }
            AIManager.wayfind.FindWaySHORTEST(my_pos, entry, -13, false);
            unknown_11b0 = AIManager.wayfind.GetOptimalPath();
            unknown_11b0->GetNextNormalWaypoint(my_pos, false);
            unknown_11b0->DelayTest();
            script_flags &= ~ESCRIPTF_UNKNOWN_10;
            script_flags |= ESCRIPTF_RAILWAY;
            return;
        }
        break;
    }
    case CMD_ENTITY_ACTION_RUNAWAY:
    {
        int *p = (int *)instructions[cur_command].params;
        if (unknown_f0c != 1 && (uint)p[0] < (uint)num_actor_regs && actor_regs[p[0]])
        {
            ai_action *job = action_manager.NewRunawayDist(actor_regs[p[0]], ((float *)p)[2], p[1], 0x1388,
                ENTITY_JOB_PARENT, NULL, 0);
            action_manager.NewJob(job);
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_SIDELOOK:
    {
        S_vector dir(0.0f, 0.0f, 1.0f);
        int *p = (int *)instructions[cur_command].params;
        if (unknown_f0c != 1 && (uint)p[0] < (uint)num_actor_regs && actor_regs[p[0]])
        {
            if (actor_regs[p[0]]->frame)
                dir = actor_regs[p[0]]->frame->GetWorldPos() - frame->GetWorldPos();
            ai_action *job = action_manager.NewSideLook(dir, 1.0f, p[1], 0);
            action_manager.NewJob(job);
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_BACKLOOK:
        if (unknown_f0c != 1)
        {
            S_vector dir = frame->GetWorldDir();
            rnd(2);
            if (!action_manager.hasAction(AIACTION_HOSTILECOVERAGE, NULL, false))
            {
                ai_action *job = action_manager.NewHostileCoverage(this, 0x7d0, NULL, 0);
                action_manager.NewJob(job);
            }
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    // The job commands (RUNCLOSERTO, MOVE_TO_FRAME, BOX_GOTO, STEPAWAY, STRAFE, JUMP, KICKDRIVER, PHONECALL) give the entity a
    // job, start its AI on it and wait until the job is done; they go on at once where their register or actor isn't there
    case CMD_ENTITY_ACTION_RUNCLOSERTO:
    {
        S_runcloserto_params *p = (S_runcloserto_params *)instructions[cur_command].params;
        if (unknown_f0c != 1)
        {
            C_actor *act;
            if (p->reg < num_actor_regs && (act = actor_regs[p->reg]))
            {
                action_manager.NewJob(action_manager.NewRunCloserTo(act, p->value1, p->value2, 1, ENTITY_JOB_PARENT, NULL, 0));
                ForceAI(0, 1, 0, 0.0f);
                unknown_f0c = 1;
                script_flags |= ESCRIPTF_JOB_RUNNING;
            }
            else
                NextCommand(NULL);
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    // Whether the entity switches its state itself
    case CMD_ENTITY_VIDIM:
        switch (*(int *)instructions[cur_command].params)
        {
        case 0:
            ai_flags &= ~ENTITYF_NOSTATESWITCH;
            break;
        case 1:
            ai_flags |= ENTITYF_NOSTATESWITCH;
            break;
        }
        NextCommand(NULL);
        break;
    // Gets off a railway vehicle in a station: locks it, walks to its entry, gets out and lets it go again
    case CMD_ENTITY_EXIT_RAILWAY:
        switch (unknown_f0c)
        {
        case 3:
            if (alive && (action_state == HUMAN_ACTION_STAND || action_state == HUMAN_ACTION_WALK || action_state == HUMAN_ACTION_CAR)
                && !anim_machine.IsBlocking())
            {
                C_railway *railway = used_railway;
                used_railway = NULL;
                railway->Unlock();
                unknown_f0c = 0;
                NextCommand(NULL);
            }
            break;
        case 2:
        {
            C_railway *railway = used_railway;
            if (!HumanLookTo(this, unknown_ef0, time, true, true))
            {
                Go_Front(false);
                S_vector d = unknown_ef0 - frame->GetPos();
                if (d.x * d.x + d.y * d.y + d.z * d.z < 0.04f)
                {
                    unknown_f0c = 3;
                    Use_Actor(railway, 2, 0, 0);
                }
            }
            break;
        }
        case 1:
            if (!HumanLookTo(this, unknown_ef0, time, true, true))
            {
                unknown_f0c = 2;
                Do_Breath();
            }
            break;
        }
        if (unknown_f0c == 0)
        {
            C_railway *railway = (C_railway *)car;
            if (railway && railway->type == ACTOR_RAILWAY)
            {
                if (railway->isInStation())
                {
                    uint wagon;
                    railway->Lock();
                    railway->GetInnerEntry(frame->GetPos(), &unknown_ef0, &unknown_efc, &wagon);
                    unknown_f0c = 1;
                    used_railway = railway;
                }
            }
            else
                NextCommand(NULL);
        }
        break;
    case CMD_ENTITY_MOVE_TO_FRAME:
    {
        S_move_to_frame_params *p = (S_move_to_frame_params *)instructions[cur_command].params;
        I3D_frame *frm;
        if (p->reg >= num_frame_regs || !(frm = frame_regs[p->reg]))
        {
            NextCommand(NULL);
            break;
        }
        if (unknown_f0c != 1)
        {
            S_vector pos = frm->GetWorldPos();
            action_manager.AddJob(action_manager.NewMove(pos, 0, ENTITY_JOB_PARENT, p->flags | 2, p->value, NULL, 0));
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    // The AI's state into a float register, once it is 6 or less (it waits till then)
    case CMD_ENTITY_GETSTATE:
    {
        uint *p = (uint *)instructions[cur_command].params;
        if (*p < num_float_regs)
        {
            uint state = ai_state;
            if (state > 6)
                break;
            if (state >= ENTITY_STATE_10000)
                float_regs[*p] = (float)(state - ENTITY_STATE_10000);
            else if (state >= ENTITY_STATE_666)
                float_regs[*p] = (float)(state - ENTITY_STATE_666);
            else
                float_regs[*p] = (float)state;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_BOX_GOTO:
    {
        S_box_goto_params *p = (S_box_goto_params *)instructions[cur_command].params;
        I3D_frame *box_dest = act_mission->GetGame()->BoxPlacementGetEnemyDest(this, p->id);
        if (!box_dest)
        {
            NextCommand(NULL);
            break;
        }
        S_vector pos = box_dest->GetWorldPos();
        if (unknown_f0c != 1)
        {
            action_manager.AddJob(action_manager.NewMove(pos, 0, ENTITY_JOB_PARENT, 2, p->value, NULL, 0));
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_BOX_TAKE:
        if (box == NULL)
        {
            box_index = *(int *)instructions[cur_command].params;
            I3D_frame *box_dest = act_mission->GetGame()->BoxPlacementGetEnemyDest(this, box_index);
            if (box_dest)
            {
                act_mission->GetGame()->BoxPlacement_SaveInfo(box_dest);
                if (Do_FuckingBox(box_dest))
                {
                    act_mission->GetGame()->BoxPlacementDel(box_dest);
                    act_mission->GetGame()->BoxPlacementRecompile();
                }
            }
        }
        NextCommand(NULL);
        break;
    case CMD_ENTITY_BOX_PUT:
        if (box != NULL)
        {
            I3D_frame *box_dest = act_mission->GetGame()->BoxPlacementGetEnemyDest(this, box_index);
            if (box_dest)
            {
                act_mission->GetGame()->BoxPlacementGetNextDest(box, box_dest);
                Do_FuckingBox(NULL);
                act_mission->GetGame()->BoxPlacementReposeDestPlayer();
            }
        }
        NextCommand(NULL);
        break;
    case CMD_ENTITY_ACTION_STEPAWAY:
    {
        uint *p = (uint *)instructions[cur_command].params;
        if (unknown_f0c != 1)
        {
            C_actor *act;
            if (*p < num_actor_regs && (act = actor_regs[*p]))
            {
                action_manager.AddJob(action_manager.NewStepAway(act, 0));
                ForceAI(0, 1, 0, 0.0f);
                unknown_f0c = 1;
                script_flags |= ESCRIPTF_JOB_RUNNING;
            }
            else
                NextCommand(NULL);
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_STRAFE:
    {
        S_strafe_params *p = (S_strafe_params *)instructions[cur_command].params;
        if (unknown_f0c != 1)
        {
            action_manager.AddJob(action_manager.NewStrafe(this, (int)p->value, p->flags, p->value, 0));
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_JUMP:
    {
        S_jump_params *p = (S_jump_params *)instructions[cur_command].params;
        if (unknown_f0c != 1)
        {
            action_manager.AddJob(action_manager.NewJump(p->flags, 0));
            ForceAI(0, 1, 0, 0.0f);
            unknown_f0c = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_USE_DETECTOR:
    {
        uint *p = (uint *)instructions[cur_command].params;
        C_actor *act;
        if (*p < num_actor_regs && (act = actor_regs[*p]) != NULL)
            ((C_detector *)act)->UseDetector();
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_SETSTATE:
    {
        S_setstate_params *p = (S_setstate_params *)instructions[cur_command].params;
        ForceAI(p->state, p->unknown, 0, p->value);
        ai_flags = ENTITYF_NOSTATESWITCH;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_LOCKSTATE:
    {
        S_lockstate_params *p = (S_lockstate_params *)instructions[cur_command].params;
        uint locked_state;
        float locked_time;
        switch (p->mode)
        {
        case 2:
            UnlockSubstate(p->state);
            break;
        case 1:
            action_manager.Clear(false);
            LockSubstate(p->state, p->substate, p->value, 0, true);
            if (p->state == 3 && (p->substate == 6 || p->substate == 7 || p->substate == 5))
            {
                script_flags |= ESCRIPTF_IGNORE_CORPSE;
                if (!hasLockedSubstate(2, &locked_state, &locked_time))
                    LockSubstate(2, 2, ENTITY_LOCK_LONG, 0, false);
            }
            break;
        case 0:
            LockSubstate(p->state, p->substate, p->value, 0, false);
            if (p->state == 3 && (p->substate == 6 || p->substate == 7 || p->substate == 5))
            {
                script_flags |= ESCRIPTF_IGNORE_CORPSE;
                if (!hasLockedSubstate(2, &locked_state, &locked_time))
                    LockSubstate(2, 2, ENTITY_LOCK_LONG, 0, false);
            }
            break;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_TURNBACK:
    {
        uint *p = (uint *)instructions[cur_command].params;
        if (*p < num_actor_regs && actor_regs[*p])
        {
            // The point as far behind the entity as the actor is from it (one vector for both, as PS2's)
            S_vector pos;
            pos = actor_regs[*p]->frame->GetWorldPos() - frame->GetWorldPos();
            pos = frame->GetWorldPos() - pos;
            if (HumanLookTo(this, pos, time, true, true))
                break;
        }
        Do_Breath();
        NextCommand(NULL);
        break;
    }
    // Forgets what the entity saw, heard and smelled, and the locked states
    case CMD_ENTITY_BRAINWASH:
        logs.Clear();
        sensors.Init(this);
        unknown_10c4 = ENTITY_STATE_666;
        unknown_10c8 = 0;
        substate_locks.clear();
        NextCommand(NULL);
        break;
    case CMD_ENTITY_KICKDRIVER:
    {
        uint *p = (uint *)instructions[cur_command].params;
        if (unknown_f0c != 1)
        {
            C_human *human;
            if (*p < num_actor_regs && (human = (C_human *)actor_regs[*p]))
            {
                action_manager.NewJob(action_manager.NewKickDriver(human, 50.0f, 0.3f, 3, NULL, 0));
                ForceAI(0, 1, 0, 0.0f);
                unknown_f0c = 1;
                script_flags |= ESCRIPTF_JOB_RUNNING;
            }
            else
                NextCommand(NULL);
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_GROUP_NEW:
    {
        uint *p = (uint *)instructions[cur_command].params;
        if (*p < num_float_regs)
            float_regs[*p] = (float)AIManager.groups.NewGroup();
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_GROUP_ADD:
    {
        S_group_add_params *p = (S_group_add_params *)instructions[cur_command].params;
        if (p->group_reg < num_float_regs && p->actor_reg < num_actor_regs && actor_regs[p->actor_reg]
            && actor_regs[p->actor_reg]->type == ACTOR_ENTITY)
        {
            ai_group *group = AIManager.groups.GetGroup((uint)float_regs[p->group_reg]);
            if (group)
                group->Add((C_entity *)actor_regs[p->actor_reg], p->role);
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_GROUP_DEL:
    {
        S_group_del_params *p = (S_group_del_params *)instructions[cur_command].params;
        if (p->group_reg < num_float_regs && p->actor_reg < num_actor_regs && actor_regs[p->actor_reg]
            && actor_regs[p->actor_reg]->type == ACTOR_ENTITY)
        {
            ai_group *group = AIManager.groups.GetGroup((uint)float_regs[p->group_reg]);
            if (!group)
            {
                NextCommand(NULL);
                break;
            }
            group->Del((C_entity *)actor_regs[p->actor_reg]);
            C_entity *entity = (C_entity *)actor_regs[p->actor_reg];
            if (group->id == entity->group_id)
                entity->group_id = 0;
        }
        NextCommand(NULL);
        break;
    }
    // Tells the police to arrest the player by this entity
    case CMD_ENTITY_ARREST_PLAYER:
    {
        std::vector<C_actor *> arrest;
        arrest.push_back(this);
        AIManager.police.MamProVasAkciHosi(act_mission->GetGame()->player, 4, arrest, true, NULL);
        ai_flags |= ENTITYF_NOSTATESWITCH;
        mafiaIndicators.show_flags |= INDF_SYMBOL;
        mafiaIndicators.SetSymbol(2, 1.0f);
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_NASERSE:
    {
        S_naserse_params *p = (S_naserse_params *)instructions[cur_command].params;
        C_actor *act;
        if (p->reg < num_actor_regs && (act = actor_regs[p->reg]))
        {
            Event(act, ENTITY_EVENT_UNDER_ATTACK, &p->value);
            act = actor_regs[p->reg];
            if (act->type == ACTOR_PLAYER || act->type == ACTOR_ENTITY)
            {
                ai_blob *blob = ((C_human *)act)->blob_log.GetBlob(0);
                if (blob)
                    Event(actor_regs[p->reg], ENTITY_EVENT_SNIFF, blob);
            }
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTIONSCLEAR:
        action_manager.Clear(false);
        NextCommand(NULL);
        break;
    // Blocks the web's node of that id and the connections to it
    case CMD_ENTITY_BLOCK_CHECKPOINT:
    {
        ushort *p = (ushort *)instructions[cur_command].params;
        int node = act_mission->GetWebPath()->FindNodeID(*p);
        uint i, j;
        for (i = 0; i < act_mission->GetWebPath()->num_nodes; i++)
        {
            for (j = 0; j < act_mission->GetWebPath()->nodes[i].num_conns; j++)
            {
                if (act_mission->GetWebPath()->nodes[i].GetConn(j)->node == node)
                    act_mission->GetWebPath()->nodes[i].GetConn(j)->flags |= WEBF_UNKNOWN_4000;
            }
        }
        act_mission->GetWebPath()->nodes[node].flags |= WEBF_UNKNOWN_4000;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_SHUT_UP:
        if (*(int *)instructions[cur_command].params != 0)
            talkman.enabled = false;
        else
            talkman.enabled = true;
        NextCommand(NULL);
        break;
    case CMD_ENTITY_DEBUG_GRAPHS:
        NextCommand(NULL);
        break;
    case CMD_ENTITY_ACTION_CARJUMP:
    {
        uint *p = (uint *)instructions[cur_command].params;
        action_manager.NewJob(action_manager.NewCarJump(*p, 0));
        ForceAI(0, 1, 0, 0.0f);
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_PODVADIM_JAK:
        if (*(uint *)instructions[cur_command].params > 0)
            script_flags |= ESCRIPTF_PODVADIM_JAK;
        else
            script_flags &= ~ESCRIPTF_PODVADIM_JAK;
        NextCommand(NULL);
        break;
    // How well the first actor sees the second, 0 or 1 by the threshold, into a float register: the second's bound volume's
    // centre, or for a human the six frames of VisBoneNames, by the angle to the first's view, the distance and what is in
    // the line of sight (static collisions, moving ones of cars, doors and railway vehicles)
    case CMD_ENTITY_WATCH:
    {
        S_watch_params *p = (S_watch_params *)instructions[cur_command].params;
        std::vector<g_collision_header *> colls;
        float seen = 0.0f;
        bool target_human = false;
        C_human *watcher;
        C_human *target;
        // The parts the second (a human) shows; the distance, then the angle's cosine (PS2 keeps both in one
        // register; the PC multiplies by the distance where it is too far, the mask being 0)
        uint mask;
        float f;
        // Left unset, as the original's: a moving collision of another type keeps the last test's result
        I3D_frame *hit;
        if (p->watcher_reg < num_actor_regs && actor_regs[p->watcher_reg] && p->target_reg < num_actor_regs
            && actor_regs[p->target_reg] && p->result_reg < num_float_regs)
        {
            if (actor_regs[p->watcher_reg]->type == ACTOR_PLAYER || actor_regs[p->watcher_reg]->type == ACTOR_ENTITY)
                watcher = (C_human *)actor_regs[p->watcher_reg];
            if (actor_regs[p->target_reg]->type == ACTOR_PLAYER || actor_regs[p->target_reg]->type == ACTOR_ENTITY)
            {
                target = (C_human *)actor_regs[p->target_reg];
                target_human = true;
            }
            S_vector eye = watcher->frame->FindChildFrame("Neck", ENUMF_ALL)->GetWorldPos();
            S_vector dir = watcher->frame->FindChildFrame("Neck", ENUMF_ALL)->GetWorldDir();
            // The centre is set only for an actor that isn't human, though a human's parts test the line to it too
            // (PS2's the same)
            S_vector center, to;
            I3D_COLLISION col;
            if (!target_human)
            {
                I3D_bvolume bvol = actor_regs[p->target_reg]->frame->GetHRBoundVolume();
                center = (bvol.bbox.max + bvol.bbox.min) * 0.5f;
                to = center - eye;
                f = to.Magnitude();
                if (f > p->range)
                    seen = 0.0f;
                else
                {
                    to /= f + 0.0001f;
                    seen = DotProduct(dir, to);
                    if (gifCollision.TestLineH(eye, center - eye, NULL, NULL, 0xffffffff, COLF_TWO_SIDED))
                        seen = 0.0f;
                    else if (gifCollision.FindDynamicCollsInLine(eye, dir, colls, WATCH_COLL_FLAGS) > 0)
                    {
                        for (uint j = 0; j < colls.size(); j++)
                        {
                            C_actor *owner = colls[j]->owner;
                            if (owner && watcher->GetCar() != (C_car *)owner)
                            {
                                switch (owner->GetType())
                                {
                                case ACTOR_DOOR:
                                case ACTOR_RAILWAY:
                                case ACTOR_CAR:
                                    hit = act_mission->GetScene()->TestColHierarchy(eye, center - eye,
                                        owner->GetFrame(), col, COLF_COLORKEY, NULL, 0, NULL);
                                }
                                if (hit)
                                {
                                    seen = 0.0f;
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            else
            {
                seen = 1.0f;
                mask = 0;
                to = target->GetFrame()->GetWorldPos() - watcher->GetFrame()->GetWorldPos();
                f = to.Magnitude();
                if (f > p->range)
                    seen = 0.0f;
                else
                {
                    to /= f + 0.0001f;
                    f = DotProduct(dir, to);
                    for (uint i = 0; i < WATCH_PARTS; i++)
                    {
                        I3D_frame *part = target->GetFrame()->FindChildFrame(VisBoneNames[i], ENUMF_ALL);
                        if (!part)
                            continue;
                        dir = part->GetWorldPos() - eye;
                        if (gifCollision.TestLineH(eye, dir, NULL, NULL, 0xffffffff, COLF_TWO_SIDED))
                            continue;
                        bool blocked = false;
                        if (gifCollision.FindDynamicCollsInLine(eye, dir, colls, WATCH_COLL_FLAGS) > 0)
                        {
                            for (uint j = 0; j < colls.size(); j++)
                            {
                                C_actor *owner = colls[j]->owner;
                                if (owner && watcher->GetCar() != (C_car *)owner && target->GetCar() != (C_car *)owner)
                                {
                                    switch (owner->GetType())
                                    {
                                    case ACTOR_DOOR:
                                    case ACTOR_RAILWAY:
                                    case ACTOR_CAR:
                                        hit = act_mission->GetScene()->TestColHierarchy(eye, center - eye,
                                            owner->GetFrame(), col, COLF_COLORKEY, NULL, 0, NULL);
                                    }
                                    if (hit)
                                    {
                                        blocked = true;
                                        break;
                                    }
                                }
                            }
                        }
                        if (!blocked)
                            mask |= 1 << i;
                    }
                }
            }
        }
        // The test written twice, as PS2 has it too
        if (target_human)
        {
            for (uint k = 0; k < WATCH_PARTS; k++)
            {
                if (mask & (1 << k))
                    seen += VisBoneWeights[k];
            }
            seen *= f;
            if (seen >= p->threshold)
                float_regs[p->result_reg] = 1.0f;
            else
                float_regs[p->result_reg] = 0.0f;
        }
        else
        {
            if (seen >= p->threshold)
                float_regs[p->result_reg] = 1.0f;
            else
                float_regs[p->result_reg] = 0.0f;
        }
        NextCommand(NULL);
        break;
    }
    // The car joins the group with a factor in hundredths
    case CMD_ENTITY_GROUP_ADDCAR:
    {
        S_group_addcar_params *p = (S_group_addcar_params *)instructions[cur_command].params;
        C_actor *act;
        if (p->group_reg < num_float_regs && p->actor_reg < num_actor_regs && (act = actor_regs[p->actor_reg])
            && act->GetType() == ACTOR_CAR)
        {
            ai_group *group = AIManager.groups.GetGroup((uint)float_regs[p->group_reg]);
            if (!group)
            {
                NextCommand(NULL);
                break;
            }
            group->AddCar((C_car *)actor_regs[p->actor_reg], (float)p->factor * 0.01f);
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_GROUP_CHCIPNI_HAJZLE:
    {
        S_group_del_params *p = (S_group_del_params *)instructions[cur_command].params;
        if (p->group_reg < num_float_regs && p->actor_reg < num_actor_regs && actor_regs[p->actor_reg])
        {
            ai_group *group = AIManager.groups.GetGroup((uint)float_regs[p->group_reg]);
            if (!group)
            {
                NextCommand(NULL);
                break;
            }
            float damage = 1000.0f;
            Event(actor_regs[p->actor_reg], ENTITY_EVENT_UNDER_ATTACK, &damage);
            group->UnderAttack(this, actor_regs[p->actor_reg], 100.0f);
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_NAROHYSEVYSER:
    {
        // The corner mode's weights cleared ("shit on the corners"): a loop over five (PS2's), the fifth the hits'
        // weight, which VC6 makes an inlined memset
        for (uint i = 0; i < 5; i++)
            GetFightModes()->modes[FIGHTMODE_CORNER].weight[i] = 0.0f;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_PHONECALL:
    {
        uint *p = (uint *)instructions[cur_command].params;
        std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
        if (unknown_f0c != 1)
        {
            if (*p < phones.size())
            {
                action_manager.NewJob(action_manager.NewPoliceCall(*p, 0x9c40, 3, NULL, 0));
                ForceAI(0, 1, 0, 0.0f);
                unknown_f0c = 1;
                script_flags |= ESCRIPTF_JOB_RUNNING;
            }
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
                break;
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            unknown_f0c = 0;
            NextCommand(NULL);
            break;
        }
        unknown_f0c = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_NAPRDELIVAUTE:
        if (*(int *)instructions[cur_command].params == 1)
            script_flags |= ESCRIPTF_NAPRDELIVAUTE;
        else
            script_flags &= ~ESCRIPTF_NAPRDELIVAUTE;
        NextCommand(NULL);
        break;
    case CMD_ENTITY_FOLLOWPLAYER:
        if (*(int *)instructions[cur_command].params == 1)
            script_flags |= ESCRIPTF_FOLLOWPLAYER;
        else
            script_flags &= ~ESCRIPTF_FOLLOWPLAYER;
        NextCommand(NULL);
        break;
    case CMD_ENTITY_AZ_PO_PANICE_HOVNO:
        script_flags |= ESCRIPTF_AZ_PO_PANICE;
        NextCommand(NULL);
        break;
    case CMD_ENEMY_NEVYHAZUJ:
        script_flags |= ESCRIPTF_NEVYHAZUJ;
        NextCommand(NULL);
        break;
    case CMD_ENTITY_IGNORE_CORPSE:
        script_flags |= ESCRIPTF_IGNORE_CORPSE;
        NextCommand(NULL);
        break;
    case CMD_ENTITY_BLASTFIRE:
        script_flags |= ESCRIPTF_BLASTFIRE;
        NextCommand(NULL);
        break;
    default:
        C_program::Process(time);
        add_time = false;
        break;
    }
    if (add_time)
        command_time += time;
}

// FUNCTION: GAME 0x523540
void C_entity::scriptTick(uint time)
{
    S_vector pos;
    if (!alive)
        return;
    if (action_state != HUMAN_ACTION_STAND && action_state != HUMAN_ACTION_WALK && action_state != HUMAN_ACTION_CAR)
        return;
    if (anim_machine.ext_on && anim_machine.unknown_10c)
        return;
    if (action_state == HUMAN_ACTION_CAR)
        return;
    switch (unknown_f10) {
    case 1:
        if (unknown_11b0) {
            switch (unknown_11b0->state) {
            case AIPATH_NORMAL: {
                bool reached = false;
                if (!unknown_11b0->isLastNormalWaypoint()) {
                    S_vector wp = unknown_11b0->node_pos;
                    pos = frame->GetWorldPos() - wp;
                    if (unknown_11b0->GetReach2() > pos.Square())
                        reached = true;
                }
                if (!reached) {
                    if (HumanMoveTo(this, unknown_11b0->GetTarget(), time, (script_flags & ESCRIPTF_RUN) != 0, 0, true, true))
                        break;
                }
                unknown_11b0->GetNextNormalWaypoint(frame->GetPos(), false);
                switch (unknown_11b0->state) {
                case AIPATH_END:
                    unknown_f10 = 0;
                    script_flags |= ESCRIPTF_UNKNOWN_10;
                    Do_Breath();
                    break;
                case AIPATH_NORMAL:
                    switch (unknown_11b0->UpdateSpec(frame->GetPos(), true, this)) {
                    case 2:
                        unknown_11b0->GetNextSpecWaypoint(frame->GetPos());
                        break;
                    }
                    break;
                }
                break;
            }
            case AIPATH_SPECIAL: {
                if (HumanMoveTo(this, unknown_11b0->GetTarget(), time, (script_flags & ESCRIPTF_RUN) != 0, 0, true, true))
                    break;
                unknown_11b0->GetNextSpecWaypoint(frame->GetPos());
                if (unknown_11b0->state != AIPATH_END)
                    break;
                S_vector dir = frame->GetDir();
                pos = dir * 0.5f + frame->GetPos();
                switch (unknown_11b0->UpdateSpec(pos, true, this)) {
                case 1:
                    unknown_11b0->GetNormalWaypoint(frame->GetPos());
                    break;
                case 2:
                    unknown_11b0->GetNextSpecWaypoint(frame->GetPos());
                    break;
                }
                break;
            }
            case AIPATH_BLOCKED:
                pos = frame->GetWorldPos();
                if (unknown_11b0->blocked.time > 0)
                    AddBlockedCon(&unknown_11b0->blocked);
                if (unknown_11b0) {
                    unknown_11b0->Destroy();
                    delete unknown_11b0;
                }
                unknown_11b0 = 0;
                AIManager.wayfind.blocked_cons = &blocked_cons;
                AIManager.wayfind.FindWaySHORTEST(pos, unknown_ef0, 0x13, true);
                AIManager.wayfind.blocked_cons = NULL;
                unknown_11b0 = AIManager.wayfind.GetOptimalPath();
                if (unknown_11b0) {
                    unknown_11b0->GetNextNormalWaypoint(pos, false);
                    break;
                }
                unknown_f14 = act_mission->GetGame()->game_time + 5500;
                Do_Breath();
                break;
            case AIPATH_FAILED:
                pos = frame->GetWorldPos();
                if (unknown_11b0) {
                    unknown_11b0->Destroy();
                    delete unknown_11b0;
                }
                unknown_11b0 = 0;
                AIManager.wayfind.FindWaySHORTEST(pos, unknown_ef0, 0x13, false);
                unknown_11b0 = AIManager.wayfind.GetOptimalPath();
                if (unknown_11b0) {
                    unknown_11b0->GetNextNormalWaypoint(pos, false);
                    break;
                }
                unknown_f14 = act_mission->GetGame()->game_time + 5500;
                Do_Breath();
                break;
            case AIPATH_END:
                unknown_f10 = 0;
                script_flags |= ESCRIPTF_UNKNOWN_10;
                Do_Breath();
                break;
            }
        } else if (act_mission->GetGame()->game_time > unknown_f14) {
            pos = frame->GetWorldPos();
            AIManager.wayfind.FindWaySHORTEST(pos, unknown_ef0, 0x13, false);
            unknown_11b0 = AIManager.wayfind.GetOptimalPath();
            if (unknown_11b0)
                unknown_11b0->GetNextNormalWaypoint(pos, false);
        }
        break;
    case 0:
        if (script_flags & ESCRIPTF_JOB) {
            if (!HumanLookTo(this, look_pos, time, true, true)) {
                script_flags = (script_flags & ~ESCRIPTF_JOB) | ESCRIPTF_UNKNOWN_10;
                Do_Breath();
            }
        }
        break;
    }
    if (unknown_11b0)
        unknown_11b0->Update(this);
}

// FUNCTION: GAME 0x523c10
float C_entity::GetVisibleRange()
{
    return character.GetZrak() * 200.0f;
}

// FUNCTION: GAME 0x523c30
float C_entity::GetHearQuality()
{
    float quality = character.GetSluch();
    return quality;
}

// FUNCTION: GAME 0x523c40
S_vector C_entity::GetHeadDir()
{
    return unknown_11b4;
}

// FUNCTION: GAME 0x523c70
S_vector C_entity::GetHeadPos()
{
    return unknown_11c0;
}

// FUNCTION: GAME 0x523ca0
void C_entity::ScriptSwitch()
{
    if (ai_state != ENTITY_STATE_SCRIPT)
        return;
    switch (unknown_f44) {
    case 0:
        if (ai_priority < unknown_f58) {
            script_flags &= ESCRIPTF_KEEP_SCRIPT;
            LeaveCompactBlock(false);
            unknown_f44 = 1;
        }
        break;
    case 1:
        if (ai_priority > unknown_f58) {
            unknown_f44 = 0;
            if (script_flags & ESCRIPTF_JOB_DONE)
                script_flags |= ESCRIPTF_JOB_DONE2;
        }
        break;
    }
}

// FUNCTION: GAME 0x523d30
void C_entity::ForceAI(uint state, uint unknown, uint flags, float unknown2)
{
    if (!(ai_priority < 0.75f))
        return;
    if (ai_state == ENTITY_STATE_SCRIPT && state != ENTITY_STATE_SCRIPT) {
        if (box)
            Do_FuckingBoxDrop();
        if (!(script_flags & ESCRIPTF_JOB_DONE))
            act_mission->GetGame()->DeathHumanTalk(this);
    }
    if ((script_flags & ESCRIPTF_AZ_PO_PANICE) && ai_state == ENTITY_STATE_PANIC && state != ENTITY_STATE_PANIC)
        return;
    if (ai_state == ENTITY_STATE_SCRIPT && unknown_f44 == 0 || ai_state == ENTITY_STATE_1) {
        if (unknown_f4c == 1 && state == ENTITY_STATE_PANIC)
            FreeHand();
        if (ai_state != ENTITY_STATE_1)
            SetEvent(EVENT_ENEMY_TO_AI);
    }
    if (ai_state != state && group_id) {
        if (state == ENTITY_STATE_FIGHT) {
            ai_group *group = AIManager.groups.GetGroup(group_id);
            if (group)
                group->UnderAttack(this, unknown_1280, 1.0f);
        } else if (state == ENTITY_STATE_PANIC) {
            ai_group *group = AIManager.groups.GetGroup(group_id);
            if (group) {
                ai_character_log *log = logs.GetLog(unknown_127c);
                if (log && log->relation == LOGREL_ENEMY)
                    group->UnderAttack(this, unknown_127c, 1.0f);
            }
        }
    }
    if (ai_state != state) {
        ai_state_flags = flags;
        if (anim_set == 3)
            Do_ShockUp();
        anim_set = 0;
        PoseNullRotate();
    }
    ai_state = state;
    unknown_f44 = unknown;
    unknown_f58 = 1.0f;
    unknown_f5c = unknown2;
}

// FUNCTION: GAME 0x523ed0
bool C_entity::isFakeScript()
{
    uint count = instructions.size();
    if (cur_command >= count) {
        ai_priority = 0.0f;
        return true;
    }
    int label = -16;
    switch (instructions[cur_command].command) {
    case CMD_LABEL:
        label = cur_command;
        break;
    case CMD_GOTO:
        if (cur_command > 1)
            label = cur_command - 2;
        break;
    case CMD_WAIT:
        if (cur_command > 0)
            label = cur_command - 1;
        break;
    }
    if (label + 2 < count && instructions[label].command == CMD_LABEL
        && instructions[label + 1].command == CMD_WAIT && instructions[label + 2].command == CMD_GOTO) {
        S_goto_params *go = (S_goto_params *)instructions[label + 2].params;
        char *name = (char *)instructions[label].params;
        if (strlen(go->label) && !_stricmp(go->label, name))
            return true;
    }
    return false;
}

// FUNCTION: GAME 0x523f80
bool C_entity::ForceScript(bool unknown)
{
    if (ai_state == ENTITY_STATE_SCRIPT && unknown)
        return true;
    if (unknown_f4c == 1 && ai_state == ENTITY_STATE_PANIC && (ai_flags & ENTITYF_NORETURNFROMPANIC))
        return false;
    AIManager.follow.Event(3, this);
    if (isFakeScript())
        return false;
    if (anim_set == 3)
        Do_ShockUp();
    anim_set = 0;
    SetEvent(EVENT_ENEMY_TO_SCRIPT);
    ai_state = ENTITY_STATE_SCRIPT;
    unknown_f44 = 0;
    ai_state_flags = 0;
    unknown_f58 = 0.0f;
    Do_Aimed(false);
    action_manager.Clear(false);
    Do_Breath();
    PoseNullRotate();
    Do_Aimed(false);
    unknown_f0c = 0;
    if (!unknown) {
        if (script_flags & ESCRIPTF_UNKNOWN_1000) {
            script_flags &= ~ESCRIPTF_UNKNOWN_1000;
            script_flags |= ESCRIPTF_UNKNOWN_2000;
        }
    }
    return true;
}

// FUNCTION: GAME 0x524070
void C_entity::CallBack(E_cb_action action)
{
    switch (action) {
    case CB_EVENT_BEGIN:
        script_flags |= ESCRIPTF_JOB_DONE;
        break;
    case CB_EVENT_END:
        script_flags &= ~ESCRIPTF_JOB_STATE;
        break;
    }
}

// What the entity is told (PS2 name; the events' names are ours): the logs take it first, then the cases
// FUNCTION: GAME 0x5240a0
void C_entity::Event(C_actor *act, uint id, void *data)
{
    logs.Event(act, id, data);
    switch (id) {
    case ENTITY_EVENT_ATTACKED:
        if (group_id) {
            ai_group *group = AIManager.groups.GetGroup(group_id);
            if (group)
                group->UnderAttack(this, act, 50.0f);
            switch (unknown_f4c) {
            case 1:
                talkman.Say(0xb, 0, 0, 500, 500, 50, 70);
                break;
            case 3:
            case 4:
            case 5:
            case 6:
                if (group && ai_state != 4)
                    talkman.Say(5, 0, 0, 1000, 2000, 75, 70);
                break;
            }
        }
        break;
    case ENTITY_EVENT_AVOID:
        if (!action_manager.hasAction(AIACTION_STEPAWAY, NULL, false))
            action_manager.AddModifier(action_manager.NewStepAway(act, action_manager.GetBaseJob()->uid));
        break;
    case ENTITY_EVENT_STEP_AWAY:
        if (!action_manager.hasAction(AIACTION_STEPAWAY, NULL, false)) {
            ai_action *job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_FOLLOW)
                action_manager.AddModifier(action_manager.NewStepAway(act, job->uid));
        }
        break;
    case ENTITY_EVENT_STRAFE:
        action_manager.AddJob(action_manager.NewStrafe(this, 1000, 64, 0.5f, 0));
        break;
    case ENTITY_EVENT_SNIFF: {
        ai_smell_contact *con = new ai_smell_contact;
        con->time = act_mission->game->game_time;
        con->blob = (ai_blob *)data;
        con->act = con->blob->actor;
        con->state = 1;
        con->level = 1.0f;
        sensors.NewSmellCon(con);
        if (con->blob) {
            delete con->blob;
            con->blob = NULL;
        }
        delete con;
        break;
    }
    case ENTITY_EVENT_POLICE_LEAVE:
        if (ai_state == ENTITY_STATE_POLICE) {
            ai_police_action *action = AIManager.police.CoVlastneRobimPlukovniku(this);
            if (action) {
                if (action->members.empty() || action->members[0] == this) {
                    if (action->car) {
                        C_actor::DelFrameForPossibleColl(action->car->frame);
                        C_sledovacka::EnableChangeTables(true);
                    }
                }
                if (action->flags & 4) {
                    if (car)
                        break;
                    if (!alive)
                        break;
                    if (action_state != HUMAN_ACTION_STAND && action_state != HUMAN_ACTION_WALK &&
                        action_state != HUMAN_ACTION_CAR)
                        break;
                    if (anim_machine.ext_on && anim_machine.unknown_10c)
                        break;
                }
            }
            action_manager.Clear(false);
            unknown_f44 = 0;
            ai_state_flags |= AISTATEF_DISMISSED;
        }
        break;
    case ENTITY_EVENT_DISMISS:
        ai_state_flags |= AISTATEF_DISMISSED;
        break;
    case ENTITY_EVENT_POLICE_KILL: {
        ai_police_action *action = AIManager.police.CoVlastneRobimPlukovniku(this);
        if (action->state == 7)
            action->TakZnovuDoToho();
        if (car)
            SpawnPolice(action->suspect, 3, 0, 0.0f, action->id);
        else
            SpawnPolice(action->suspect, 2, 0, 0.0f, action->id);
        break;
    }
    case ENTITY_EVENT_POLICE_ARREST: {
        ai_police_action *action = AIManager.police.CoVlastneRobimPlukovniku(this);
        if (action->state == 7)
            action->TakZnovuDoToho();
        if (car)
            SpawnPolice(action->suspect, 6, 0, 0.0f, action->id);
        else
            SpawnPolice(action->suspect, 7, 0, 0.0f, action->id);
        break;
    }
    case ENTITY_EVENT_POLICE_STATE_5:
        if (ai_state == ENTITY_STATE_POLICE)
            unknown_f44 = 5;
        break;
    case ENTITY_EVENT_POLICE_STATE_4:
        if (ai_state == ENTITY_STATE_POLICE)
            unknown_f44 = 4;
        break;
    case ENTITY_EVENT_POLICE_NOCAR:
        if (ai_state == ENTITY_STATE_POLICE) {
            ai_police_action *action = AIManager.police.CoVlastneRobimPlukovniku(this);
            if (action && action->car)
                unknown_f44 = 8;
            else
                Event(this, ENTITY_EVENT_POLICE_LEAVE, NULL);
        }
        break;
    case ENTITY_EVENT_POLICE_CALL: {
        uint caller = *(uint *)data;
        if (ai_state == ENTITY_STATE_POLICE) {
            ai_police_action *action = AIManager.police.CoVlastneRobimPlukovniku(this);
            if (action && !action->car) {
                if (unknown_f44 != 9)
                    action_manager.NewJob(action_manager.NewPoliceCall(caller, 20000, 3, NULL, 0));
                unknown_f44 = 9;
            }
        }
        break;
    }
    case ENTITY_EVENT_POLICE_PATROL: {
        ai_action *job = action_manager.GetBaseJob();
        if (job && job->type == AIACTION_POLICEACTION) {
            ai_policeaction_params *params = (ai_policeaction_params *)job->params;
            if (params->target == data && act != this)
                params->unknown_50 = act_mission->game->game_time + 1000;
        }
        break;
    }
    case ENTITY_EVENT_POLICE_RELEASE:
        if (ai_state == ENTITY_STATE_POLICE) {
            ai_police_action *action = AIManager.police.CoVlastneRobimPlukovniku(this);
            if (action && data == action->suspect)
                AIManager.police.PlukovnikuRadsiHoSejmemNebudemSeSrat(action->suspect);
        }
        break;
    case ENTITY_EVENT_THROWN_FROM_CAR:
        if (ai_state == ENTITY_STATE_POLICE) {
            ai_police_action *action = AIManager.police.CoVlastneRobimPlukovniku(this);
            if (action) {
                if (action->state == 7 && action->suspect != act)
                    ai_state_flags &= ~AISTATEF_DISMISSED;
                else
                    action->flags |= 2;
            }
        }
        break;
    case ENTITY_EVENT_UNKNOWN_1B:
        ai_state_flags |= AISTATEF_UNKNOWN_20;
        break;
    }
}

// The jobs ended, the last first (PS2 name; the parameter's name is ours: PS2's ForceAI calls it with false, the
// script's Delete... with true)
// FUNCTION: GAME 0x524650
void ai_action_manager::Clear(bool unknown)
{
    int i;
    for (i = jobs.size() - 1; i >= 0; i--)
        DestroyAction(jobs[i]);
    for (i = idles.size() - 1; i >= 0; i--)
        DestroyAction(idles[i]);
    for (i = modifiers.size() - 1; i >= 0; i--)
        DestroyAction(modifiers[i]);
    jobs.clear();
    idles.clear();
    modifiers.clear();
    if (unknown)
        uid = 0;
}

// PS2 name
// FUNCTION: GAME 0x524740
uint ai_action_manager::GenUID()
{
    return ++uid;
}

// Deletes the job and its parameters, and the path or the actors the parameters own (PS2 name; the cases in
// PS2's order)
// FUNCTION: GAME 0x524750
void ai_action_manager::DestroyAction(ai_action *action)
{
    switch (action->type) {
    case AIACTION_MOVE: {
        ai_move_params *params = (ai_move_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_FOLLOW: {
        ai_follow_params *params = (ai_follow_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_TURNTO:
        delete (ai_turnto_params *)action->params;
        break;
    case AIACTION_UNKNOWN_3:
        delete (ai_unknown3_params *)action->params;
        break;
    case AIACTION_FIRE:
        delete (ai_fire_params *)action->params;
        break;
    case AIACTION_FOLLOWLINK: {
        ai_followlink_params *params = (ai_followlink_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_BLOCKEDWAY:
        delete (ai_blockedway_params *)action->params;
        break;
    case AIACTION_RUNAWAYDIST: {
        ai_runawaydist_params *params = (ai_runawaydist_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_SIDELOOK:
        delete (ai_sidelook_params *)action->params;
        break;
    case AIACTION_BACKLOOK:
        delete (ai_backlook_params *)action->params;
        break;
    case AIACTION_UNLINK:
        delete (ai_unlink_params *)action->params;
        break;
    case AIACTION_UNKNOWN_E:
        delete (uchar *)action->params;
        break;
    case AIACTION_UNKNOWN_F:
        delete (uchar *)action->params;
        break;
    case AIACTION_RUNCLOSERTO: {
        ai_runcloserto_params *params = (ai_runcloserto_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_UNKNOWN_11: {
        ai_unknown11_params *params = (ai_unknown11_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_FREEZE:
        delete (ai_freeze_params *)action->params;
        break;
    case AIACTION_MOVETOCAR: {
        ai_movetocar_params *params = (ai_movetocar_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_STEPAWAY:
        delete (ai_stepaway_params *)action->params;
        break;
    case AIACTION_STRAFE:
        delete (ai_strafe_params *)action->params;
        break;
    case AIACTION_JUMP:
        delete (ai_jump_params *)action->params;
        break;
    case AIACTION_CORNERLOOK:
        delete (ai_corner_params *)action->params;
        break;
    case AIACTION_CORNERCOVERFIRE:
        delete (ai_corner_params *)action->params;
        break;
    case AIACTION_CORNERFIRE:
        delete (ai_corner_params *)action->params;
        break;
    case AIACTION_CORNERTAKEPOS: {
        ai_cornertakepos_params *params = (ai_cornertakepos_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_CORNERFIGHT:
        delete (ai_cornerfight_params *)action->params;
        break;
    case AIACTION_CROUCHFIGHT:
        delete (ai_crouchfight_params *)action->params;
        break;
    case AIACTION_NORMALFIGHT: {
        ai_normal_fight_params *params = (ai_normal_fight_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_BARRICADEFIGHT:
        delete (ai_barricadefight_params *)action->params;
        break;
    case AIACTION_FOLLOWINRAIL:
        delete (ai_followinrail_params *)action->params;
        break;
    case AIACTION_POLICEACTION: {
        ai_policeaction_params *params = (ai_policeaction_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_SEARCH: {
        ai_search_params *params = (ai_search_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_KICKDRIVER: {
        ai_kickdriver_params *params = (ai_kickdriver_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_HOSTILECOVERAGE: {
        ai_hostilecoverage_params *params = (ai_hostilecoverage_params *)action->params;
        if (params->actors) {
            params->actors->clear();
            delete params->actors;
        }
        delete params;
        break;
    }
    case AIACTION_CARJUMP:
        delete (ai_carjump_params *)action->params;
        break;
    case AIACTION_CARSTOP: {
        ai_car_params *params = (ai_car_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_CARAIM: {
        ai_car_params *params = (ai_car_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_POLICECALL: {
        ai_policecall_params *params = (ai_policecall_params *)action->params;
        if (params->path) {
            params->path->Destroy();
            delete params->path;
        }
        delete params;
        break;
    }
    case AIACTION_STRAFEHIM:
        delete (ai_strafehim_params *)action->params;
        break;
    case AIACTION_STRAFEBEWARE:
        delete (ai_strafebeware_params *)action->params;
        break;
    }
    delete action;
}

// Takes the actor out of the path of the job (PS2 name)
// FUNCTION: GAME 0x5249f0
void ai_action_manager::InvalidatePath(ai_action *action, C_actor *act)
{
    ai_path *path;
    switch (action->type) {
    case AIACTION_MOVE:
        path = ((ai_move_params *)action->params)->path;
        break;
    case AIACTION_FOLLOW:
        path = ((ai_follow_params *)action->params)->path;
        break;
    case AIACTION_FOLLOWLINK:
        path = ((ai_followlink_params *)action->params)->path;
        break;
    case AIACTION_RUNAWAYDIST:
        path = ((ai_runawaydist_params *)action->params)->path;
        break;
    case AIACTION_RUNCLOSERTO:
        path = ((ai_runcloserto_params *)action->params)->path;
        break;
    case AIACTION_UNKNOWN_11:
        path = ((ai_unknown11_params *)action->params)->path;
        break;
    case AIACTION_MOVETOCAR:
        path = ((ai_movetocar_params *)action->params)->path;
        break;
    case AIACTION_CORNERTAKEPOS:
        path = ((ai_cornertakepos_params *)action->params)->path;
        break;
    case AIACTION_NORMALFIGHT:
        path = ((ai_normal_fight_params *)action->params)->path;
        break;
    case AIACTION_POLICEACTION:
        path = ((ai_policeaction_params *)action->params)->path;
        break;
    case AIACTION_SEARCH:
        path = ((ai_search_params *)action->params)->path;
        break;
    case AIACTION_KICKDRIVER:
        path = ((ai_kickdriver_params *)action->params)->path;
        break;
    case AIACTION_CARSTOP:
        path = ((ai_car_params *)action->params)->path;
        break;
    case AIACTION_CARAIM:
        path = ((ai_car_params *)action->params)->path;
        break;
    case AIACTION_POLICECALL:
        path = ((ai_policecall_params *)action->params)->path;
        break;
    default:
        return;
    }
    if (path) {
        if (path->obstacle == act)
            path->obstacle = NULL;
        for (uint i = 0; i < path->specnodes.size(); i++) {
            if (path->specnodes[i].actor == act) {
                path->spec_index = -1;
                path->specnodes.clear();
                path->state = 3;
                break;
            }
        }
        for (int j = path->evading.size() - 1; j >= 0; j--) {
            if (path->evading[j].actor == act)
                path->evading.erase(path->evading.begin() + j);
        }
    }
}

// Takes the actor out of the paths of all the jobs (PS2 name)
// FUNCTION: GAME 0x524c00
void ai_action_manager::Invalidate(C_actor *act)
{
    uint i;
    for (i = 0; i < jobs.size(); i++)
        InvalidatePath(jobs[i], act);
    for (i = 0; i < idles.size(); i++)
        InvalidatePath(idles[i], act);
    for (i = 0; i < modifiers.size(); i++)
        InvalidatePath(modifiers[i], act);
}

// PS2 name
// FUNCTION: GAME 0x524c80
ai_action *ai_action_manager::NewMove(S_vector &pos, uint unknown, uint unknown2, uint unknown3, float unknown4,
    ai_path *path, uint parent)
{
    ai_action *action = new ai_action;
    ai_move_params *params = new ai_move_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_MOVE;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_move_params);
    action->params = params;
    params->pos = pos;
    params->mode = unknown;
    params->unknown_10 = unknown2;
    params->flags = unknown3;
    params->dist = unknown4;
    params->path = path;
    action->unknown_10 = path ? act_mission->game->game_time : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524d30
ai_action *ai_action_manager::NewFollow(C_actor *act, float unknown, uint unknown2, uint unknown3, ai_path *path,
    uint parent)
{
    ai_action *action = new ai_action;
    ai_follow_params *params = new ai_follow_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_FOLLOW;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_follow_params);
    action->params = params;
    params->target = (C_human *)act;
    params->dist = unknown;
    params->flags = unknown3;
    params->mode = unknown2;
    params->path = path;
    action->unknown_10 = path ? act_mission->game->game_time : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524dc0
ai_action *ai_action_manager::NewTurnTo(C_actor *act, uint parent)
{
    ai_action *action = new ai_action;
    ai_turnto_params *params = new ai_turnto_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_TURNTO;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_turnto_params);
    action->params = params;
    params->target = act;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524e20
ai_action *ai_action_manager::NewFire(C_actor *act, float unknown, uint unknown2, uint parent)
{
    ai_action *action = new ai_action;
    ai_fire_params *params = new ai_fire_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_FIRE;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_fire_params);
    action->params = params;
    params->target = (C_human *)act;
    params->dist = unknown;
    if (unknown >= 0.0f)
        params->flags = 1;
    else
        params->flags = 0;
    params->flags |= unknown2;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524ec0
ai_action *ai_action_manager::NewFollowLink(C_human *human, uint unknown, uint unknown2, float unknown3,
    ai_path *path, uint parent)
{
    ai_action *action = new ai_action;
    ai_followlink_params *params = new ai_followlink_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_FOLLOWLINK;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_followlink_params);
    action->params = params;
    params->human = human;
    params->rail = 0;
    params->unknown_8 = unknown;
    params->flags = unknown2;
    params->dist_sq = unknown3 * unknown3;
    params->path = path;
    action->unknown_10 = path ? act_mission->game->game_time : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524f60
ai_action *ai_action_manager::NewBlockedWay(uint unknown, uint unknown2, uint parent)
{
    ai_action *action = new ai_action;
    ai_blockedway_params *params = new ai_blockedway_params;
    action->uid = GenUID();
    action->type = AIACTION_BLOCKEDWAY;
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->params_size = sizeof(ai_blockedway_params);
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params = params;
    params->until = unknown;
    params->unknown_4 = unknown2;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524fd0
ai_action *ai_action_manager::NewRunawayDist(C_actor *act, float unknown, uint unknown2, uint unknown3,
    uint unknown4, ai_path *path, uint parent)
{
    ai_action *action = new ai_action;
    ai_runawaydist_params *params = new ai_runawaydist_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_RUNAWAYDIST;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_runawaydist_params);
    action->params = params;
    params->actor = act;
    params->dist = unknown > 1.0f ? unknown : 20.0f;
    params->unknown_8 = unknown4;
    params->path = path;
    params->unknown_c = unknown2;
    params->unknown_14 = 0;
    params->unknown_10 = unknown3;
    params->timer = 0;
    action->unknown_10 = path ? act_mission->game->game_time : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525090
ai_action *ai_action_manager::NewSideLook(S_vector &pos, float unknown, uint unknown2, uint parent)
{
    ai_action *action = new ai_action;
    ai_sidelook_params *params = new ai_sidelook_params;
    action->uid = GenUID();
    action->type = AIACTION_SIDELOOK;
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->params_size = sizeof(ai_sidelook_params);
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params = params;
    params->unknown_c = unknown;
    params->duration = unknown2;
    params->state = 0;
    params->pos = pos;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525120
ai_action *ai_action_manager::NewBackLook(S_vector &pos, uint unknown, bool unknown2, uint parent)
{
    ai_action *action = new ai_action;
    ai_backlook_params *params = new ai_backlook_params;
    action->uid = GenUID();
    action->type = AIACTION_BACKLOOK;
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->params_size = sizeof(ai_backlook_params);
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params = params;
    params->duration = unknown;
    params->state = 0;
    S_vector dir = unknown2 ? pos.Cross(world_up) : -pos.Cross(world_up);
    params->pos = dir;
    params->dir = -pos;
    params->pos = (params->dir + params->pos) * 0.5f;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5252c0
ai_action *ai_action_manager::NewUnLink(uint unknown, uint parent)
{
    ai_action *action = new ai_action;
    ai_unlink_params *params = new ai_unlink_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_UNLINK;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_unlink_params);
    action->params = params;
    params->unknown_0 = unknown;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525330
ai_action *ai_action_manager::NewRunCloserTo(C_actor *act, float unknown, float unknown2, uint unknown3,
    uint unknown4, ai_path *path, uint parent)
{
    ai_action *action = new ai_action;
    ai_runcloserto_params *params = new ai_runcloserto_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_RUNCLOSERTO;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_runcloserto_params);
    action->params = params;
    params->actor = act;
    params->flags = unknown3;
    params->unknown_18 = unknown4;
    params->unknown_10 = unknown * unknown;
    params->unknown_14 = unknown2 * unknown2;
    params->path = path;
    params->pos = act->GetFrame()->GetWorldPos();
    if (params->path)
        action->unknown_10 = act_mission->game->game_time;
    else
        action->unknown_10 = 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525410
ai_action *ai_action_manager::NewFreeze(uint unknown, uint unknown2, uint parent)
{
    ai_action *action = new ai_action;
    ai_freeze_params *params = new ai_freeze_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_FREEZE;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_freeze_params);
    action->params = params;
    params->unknown_0 = unknown2;
    action->unknown_10 = act_mission->game->game_time + unknown;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525480
ai_action *ai_action_manager::NewMoveToCar(C_car *car, float unknown, float unknown2, uint unknown3, uint unknown4,
    uint unknown5, ai_path *path, uint parent)
{
    ai_action *action = new ai_action;
    ai_movetocar_params *params = new ai_movetocar_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_MOVETOCAR;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_movetocar_params);
    action->params = params;
    params->flags = unknown4;
    params->unknown_c = unknown * unknown;
    params->unknown_18 = unknown5;
    params->unknown_10 = unknown2 * unknown2;
    params->path = path;
    S_vector dir;
    params->unknown_c = unknown * unknown;
    params->car = car;
    params->unknown_14 = unknown3;
    params->flags = unknown4;
    params->unknown_18 = unknown5;
    params->unknown_10 = unknown2 * unknown2;
    params->path = path;
    car->GetPlacementFromTCK1(unknown3, params->pos, dir, false);
    action->unknown_10 = 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525520
ai_action *ai_action_manager::NewStepAway(C_actor *act, uint parent)
{
    ai_action *action = new ai_action;
    ai_stepaway_params *params = new ai_stepaway_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_STEPAWAY;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_stepaway_params);
    action->params = params;
    params->actor = act;
    params->state = 0;
    action->unknown_10 = 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525580
ai_action *ai_action_manager::NewStrafe(C_actor *act, uint unknown, uint unknown2, float unknown3, uint parent)
{
    ai_action *action = new ai_action;
    ai_strafe_params *params = new ai_strafe_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_STRAFE;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_strafe_params);
    action->params = params;
    params->duration = unknown;
    params->radius_sq = unknown3 * unknown3;
    params->flags = unknown2;
    params->pos = act->GetFrame()->GetWorldPos();
    params->time = act_mission->game->game_time;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525640
ai_action *ai_action_manager::NewJump(uint unknown, uint parent)
{
    ai_action *action = new ai_action;
    ai_jump_params *params = new ai_jump_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_JUMP;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_jump_params);
    action->params = params;
    params->flags = unknown;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5256b0
ai_action *ai_action_manager::NewCornerLook(C_actor *act, uint unknown, uint unknown2, C_human::E_corner_view view,
    uint parent)
{
    ai_action *action = new ai_action;
    ai_corner_params *params = new ai_corner_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_CORNERLOOK;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_corner_params);
    action->params = params;
    params->target = act;
    params->flags = unknown;
    params->state = unknown2;
    params->view = view;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525730
ai_action *ai_action_manager::NewCornerCoverFire(C_actor *act, uint unknown, uint unknown2, C_human::E_corner_view view,
    uint parent)
{
    ai_action *action = new ai_action;
    ai_corner_params *params = new ai_corner_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_CORNERCOVERFIRE;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_corner_params);
    action->params = params;
    params->target = act;
    params->flags = unknown;
    params->state = unknown2;
    params->view = view;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5257b0
ai_action *ai_action_manager::NewCornerFire(C_actor *act, uint unknown, uint unknown2, C_human::E_corner_view view,
    uint parent)
{
    ai_action *action = new ai_action;
    ai_corner_params *params = new ai_corner_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_CORNERFIRE;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_corner_params);
    action->params = params;
    params->target = act;
    params->flags = unknown;
    params->state = unknown2;
    params->view = view;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525830
ai_action *ai_action_manager::NewCornerTakePos(C_actor *act, ai_seg_corner *corner, uint parent)
{
    ai_action *action = new ai_action;
    ai_cornertakepos_params *params = new ai_cornertakepos_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_CORNERTAKEPOS;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_cornertakepos_params);
    action->params = params;
    params->target = act;
    params->state = 0;
    params->info.corner = corner;
    params->path = 0;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5258b0
ai_action *ai_action_manager::NewCornerFight(C_actor *act, ai_corner_hide_info *info, uint parent)
{
    ai_action *action = new ai_action;
    ai_cornerfight_params *params = new ai_cornerfight_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_CORNERFIGHT;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_cornerfight_params);
    action->params = params;
    params->unknown_40 = (C_human *)act;
    params->info = *info;
    switch (info->side) {
    case 0:
        params->unknown_3c = C_human::CORNER_1;
        break;
    case 1:
        params->unknown_3c = C_human::CORNER_0;
        break;
    case 2:
        params->unknown_3c = C_human::CORNER_2;
        break;
    }
    params->unknown_2c = rnd(16) | 2;
    if (params->info.corner->unknown_2c & 1)
        params->unknown_2c |= 1;
    params->unknown_24 = 4;
    params->unknown_28 = 8;
    params->unknown_30 = act_mission->game->game_time;
    params->unknown_38 = act_mission->game->game_time;
    params->unknown_44 = 0;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5259b0
ai_action *ai_action_manager::NewCrouchFight(C_actor *act, C_actor *act2, float unknown, uint unknown2, uint parent)
{
    ai_action *action = new ai_action;
    ai_crouchfight_params *params = new ai_crouchfight_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_CROUCHFIGHT;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_crouchfight_params);
    action->params = params;
    params->unknown_0 = act2->GetFrame()->GetWorldPos();
    params->unknown_18 = unknown * unknown;
    params->unknown_c = act->GetFrame()->GetWorldPos();
    params->unknown_1c = ((C_entity *)act2)->fight_modes.GetHitStat(1);
    params->unknown_24 = act_mission->game->game_time;
    params->unknown_2c = act_mission->game->game_time;
    params->unknown_20 = 0;
    params->unknown_28 = params->unknown_24;
    params->unknown_30 = rnd(4) | unknown2;
    params->unknown_34 = 4;
    params->unknown_38 = (C_human *)act;
    params->unknown_3c = act->GetFrame()->FindChildFrame("Back2", ENUMF_ALL);
    if (!params->unknown_3c)
        params->unknown_3c = act->GetFrame();
    action->unknown_10 = act_mission->game->game_time;
    if (((C_entity *)act2)->sensors.isVisible(act)) {
        if (((C_entity *)act2)->WeaponIsArmed())
            ((C_entity *)act2)->talkman.Say(0, 0x1388, 0x7d0, 0, 0, 0x14, 2);
        ((C_entity *)act2)->talkman.Say(1, 0x1388, 0x7d0, 0, 0, 0x14, 2);
    }
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525b60
ai_action *ai_action_manager::NewNormalFight(C_actor *act, C_actor *act2, float unknown, uint unknown2, uint parent)
{
    ai_action *action = new ai_action;
    ai_normal_fight_params *params = new ai_normal_fight_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_NORMALFIGHT;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_normal_fight_params);
    action->params = params;
    params->target = act;
    params->aim_frame = act->GetFrame()->FindChildFrame("Back2", ENUMF_ALL);
    if (!params->aim_frame)
        params->aim_frame = act->GetFrame();
    params->path_range = unknown;
    params->pos = act->GetFrame()->GetWorldPos();
    params->level_2c = params->path_time = act_mission->game->game_time;
    params->turn_time = 0;
    params->wayfind_arg = unknown2;
    params->state = 1;
    params->path_mode = 0;
    params->path = 0;
    params->unknown_44 = 0;
    params->unknown_48 = 0;
    params->sense_time = params->path_time;
    action->unknown_10 = act_mission->game->game_time;
    if (((C_entity *)act2)->sensors.isVisible(act)) {
        if (((C_entity *)act2)->WeaponIsArmed())
            ((C_entity *)act2)->talkman.Say(0, 0x1388, 0x7d0, 0, 0, 0x14, 2);
        ((C_entity *)act2)->talkman.Say(1, 0x1388, 0x7d0, 0, 0, 0x14, 2);
    }
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525cb0
ai_action *ai_action_manager::NewBarricadeFight(C_actor *act, C_actor *act2, float unknown, float unknown2,
    uint parent)
{
    ai_action *action = new ai_action;
    ai_barricadefight_params *params = new ai_barricadefight_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_BARRICADEFIGHT;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_barricadefight_params);
    action->params = params;
    params->pos = act2->GetFrame()->GetWorldPos();
    params->unknown_c = unknown;
    params->radius = unknown2;
    params->state = 0;
    params->target = (C_human *)act;
    action->unknown_10 = act_mission->game->game_time + 60000;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525d70
ai_action *ai_action_manager::NewFollowInRail(C_human *human, C_human *human2, uint parent)
{
    ai_action *action = new ai_action;
    ai_followinrail_params *params = new ai_followinrail_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_FOLLOWINRAIL;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_followinrail_params);
    action->params = params;
    S_vector dir;
    uint wagon;
    if (human2->car)
        ((C_railway *)human2->car)->GetInnerEntry(human2->GetFrame()->GetPos(), &params->pos, &dir, &wagon);
    params->state = 1;
    params->human = human;
    action->unknown_10 = act_mission->game->game_time + 2000;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525e30
ai_action *ai_action_manager::NewPoliceAction(C_actor *act, uint unknown, float unknown2, uint unknown3,
    uint parent)
{
    ai_action *action = new ai_action;
    ai_policeaction_params *params = new ai_policeaction_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_POLICEACTION;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_policeaction_params);
    action->params = params;
    params->target = (C_human *)act;
    params->mode = unknown;
    params->unknown_24 = unknown2;
    params->target_pos = act->GetFrame()->GetWorldPos();
    params->unknown_28 = act_mission->game->game_time;
    params->smell_level = params->unknown_28;
    params->unknown_30 = params->unknown_28;
    params->way_mode = unknown3;
    params->state = 1;
    params->path = 0;
    params->unknown_3c = 0;
    params->unknown_40 = rnd(4000);
    params->unknown_48 = 0;
    params->unknown_4c = 0;
    params->unknown_50 = act_mission->game->game_time;
    params->unknown_54 = 0;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525f30
ai_action *ai_action_manager::NewSearch(C_actor *act, float unknown, uint unknown2, uint parent)
{
    ai_action *action = new ai_action;
    ai_search_params *params = new ai_search_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_SEARCH;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_search_params);
    action->params = params;
    const S_vector &act_pos = act->GetFrame()->GetWorldPos();
    params->pos = act_pos;
    params->pos2 = act_pos;
    params->unknown_18 = unknown * unknown;
    params->unknown_1c = 0;
    params->unknown_24 = unknown2;
    params->state = 1;
    params->path = 0;
    params->unknown_28 = 0;
    params->unknown_2c = 0;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x526000
ai_action *ai_action_manager::NewKickDriver(C_human *human, float unknown, float unknown2, uint unknown3,
    ai_path *path, uint parent)
{
    ai_action *action = new ai_action;
    ai_kickdriver_params *params = new ai_kickdriver_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_KICKDRIVER;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_kickdriver_params);
    action->params = params;
    params->human = human;
    params->car = NULL;
    params->state = 0;
    if (human->car && human->car->type == ACTOR_CAR)
        params->car = human->car;
    params->unknown_c = unknown * unknown;
    params->unknown_10 = unknown2 * unknown2;
    params->unknown_14 = unknown3;
    params->path = path;
    params->pos = S_vector(0.0f, 666.0f, 0.0f);
    action->unknown_10 = path ? act_mission->game->game_time : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5260f0
ai_action *ai_action_manager::NewHostileCoverage(C_actor *act, uint unknown, std::vector<C_actor *> *actors,
    uint parent)
{
    ai_action *action = new ai_action;
    ai_hostilecoverage_params *params = new ai_hostilecoverage_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_HOSTILECOVERAGE;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_hostilecoverage_params);
    action->params = params;
    params->unknown_6c = unknown;
    params->unknown_5c = S_vector(0.0f, 0.0f, 0.0f);
    params->unknown_70 = 666;
    params->state = 4;
    params->unknown_68 = act_mission->game->game_time + 500;
    action->unknown_10 = act_mission->game->game_time;
    S_vector head = act->GetFrame()->GetWorldPos();
    ((ai_space_coverage *)params)->Compute(head);
    if (actors) {
        for (uint i = 0; i < actors->size(); i++) {
            S_vector dir;
            if (!((C_entity *)act)->sensors.Sniff((*actors)[i], &dir, NULL, NULL, NULL))
                continue;
            ai_character_log *log = ((C_entity *)act)->logs.GetLog((*actors)[i]);
            dir -= head;
            dir.Normalize();
            if (log)
                ((ai_space_coverage *)params)->Preffer(dir, log->ohrozeni, true);
            else
                ((ai_space_coverage *)params)->Preffer(dir, 1.0f, true);
        }
    }
    params->unknown_7c = act;
    params->actors = actors;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5263e0
ai_action *ai_action_manager::NewCarJump(uint unknown, uint parent)
{
    ai_action *action = new ai_action;
    ai_carjump_params *params = new ai_carjump_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_CARJUMP;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_carjump_params);
    action->params = params;
    params->unknown_0 = unknown;
    params->unknown_4 = 0;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x526450
ai_action *ai_action_manager::NewCarStop(C_actor *act, C_car *car, uint unknown, S_vector &pos, uint parent)
{
    ai_action *action = new ai_action;
    ai_car_params *params = new ai_car_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_CARSTOP;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_car_params);
    action->params = params;
    params->state = 0;
    params->pos = pos;
    params->path = 0;
    params->car = car;
    params->unknown_14 = unknown;
    params->time = 0;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5264e0
ai_action *ai_action_manager::NewCarAim(C_actor *act, C_car *car, uint unknown, S_vector &pos, uint parent)
{
    ai_action *action = new ai_action;
    ai_car_params *params = new ai_car_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_CARAIM;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_car_params);
    action->params = params;
    params->state = 0;
    params->pos = pos;
    params->path = 0;
    params->car = car;
    params->unknown_14 = unknown;
    params->time = 0;
    action->unknown_10 = act_mission->game->game_time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x526570
ai_action *ai_action_manager::NewPoliceCall(uint unknown, uint unknown2, uint unknown3, ai_path *path, uint parent)
{
    ai_action *action = new ai_action;
    ai_policecall_params *params = new ai_policecall_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_POLICECALL;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_policecall_params);
    action->params = params;
    params->state = 0;
    std::vector<C_game::S_Telephone> &phones = act_mission->game->telephones;
    S_vector pos, dir, side;
    if (phones[unknown].frame) {
        pos = phones[unknown].frame->GetWorldPos();
        dir = phones[unknown].frame->GetWorldDir();
    } else {
        S_vector n(0.0f, 0.0f, 1.0f);
        pos = phones[unknown].cache_model->pos;
        dir = n;
        dir *= phones[unknown].cache_model->rot.RotationMatrix();
    }
    switch ((int)phones[unknown].phone_box) {
    case 0:
        params->pos = pos - dir * 1.3f;
        params->phone_pos = pos - dir * 0.7f;
        break;
    case 1:
        side = S_vector(dir.z, dir.y - 0.5f, -dir.x);
        params->pos = pos - side * 1.3f;
        params->phone_pos = pos - side * 0.3f;
        break;
    }
    params->path = 0;
    params->unknown_28 = unknown3;
    params->phone = unknown;
    params->deadline = act_mission->GetGame()->GetGameTime() + unknown2;
    params->next_check = 0;
    action->unknown_10 = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5269f0
ai_action *ai_action_manager::NewStrafeHim(C_human *human, uint unknown, uint parent)
{
    ai_action *action = new ai_action;
    ai_strafehim_params *params = new ai_strafehim_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_STRAFEHIM;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_strafehim_params);
    action->params = params;
    params->human = human;
    params->flags = unknown;
    action->unknown_10 = act_mission->game->game_time;
    params->time = action->unknown_10 + 800;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x526a70
ai_action *ai_action_manager::NewStrafeBeware(ai_fire_area *area, uint unknown, uint parent)
{
    ai_action *action = new ai_action;
    ai_strafebeware_params *params = new ai_strafebeware_params;
    action->uid = GenUID();
    action->unknown_8 = parent;
    action->parent_id = parent;
    action->type = AIACTION_STRAFEBEWARE;
    action->unknown_18 = 0;
    action->unknown_1c = 0;
    action->params_size = sizeof(ai_strafebeware_params);
    action->params = params;
    params->area = *area;
    params->flags = unknown;
    action->unknown_10 = act_mission->game->game_time;
    params->time = action->unknown_10 + 800;
    return action;
}

// Marked by name in jp_ai_entity.h (the line marker found no match)
// Windows.h's AddJob is AddJobA (the decorated name shows it)
void ai_action_manager::AddJob(ai_action *action)
{
    jobs.push_back(action);
}

// FUNCTION: GAME 0x526ca0
void ai_action_manager::NewJob(ai_action *action)
{
    Clear(false);
    jobs.push_back(action);
}

// FUNCTION: GAME 0x526e50
void ai_action_manager::AddModifier(ai_action *action)
{
    modifiers.push_back(action);
}

// FUNCTION: GAME 0x527000
void ai_action_manager::NewModifier(ai_action *action)
{
    for (int i = modifiers.size() - 1; i >= 0; i--)
        DestroyAction(modifiers[i]);
    modifiers.clear();
    modifiers.push_back(action);
}

// FUNCTION: GAME 0x5271b0
void ai_action_manager::AddIdle(ai_action *action)
{
    idles.push_back(action);
}

// FUNCTION: GAME 0x527360
void ai_action_manager::NewIdle(ai_action *action)
{
    for (int i = idles.size() - 1; i >= 0; i--)
        DestroyAction(idles[i]);
    idles.clear();
    idles.push_back(action);
}

// FUNCTION: GAME 0x527510
void ai_action_manager::AdoptModifiers(uint uid, uint parent)
{
    for (int i = modifiers.size() - 1; i >= 0; i--)
    {
        if (modifiers[i]->unknown_8 != uid)
            i = -1;
        else
            modifiers[i]->parent_id = parent;
    }
}

// FUNCTION: GAME 0x527550
void ai_action_manager::AdoptIdles(uint uid, uint parent)
{
    for (int i = idles.size() - 1; i >= 0; i--)
    {
        if (idles[i]->unknown_8 != uid)
            i = -1;
        else
            idles[i]->parent_id = parent;
    }
}

// FUNCTION: GAME 0x527590
void ai_action_manager::DeriveJob(ai_action *action)
{
    ai_action *job = GetJob();
    if (job)
    {
        AdoptModifiers(job->uid, action->uid);
        AdoptIdles(job->uid, action->uid);
    }
    action->parent_id = job->uid;
    AddJob(action);
}

// FUNCTION: GAME 0x5275e0
ai_action *ai_action_manager::GetJob()
{
    if (jobs.size() == 0)
        return NULL;
    return jobs[jobs.size() - 1];
}

// FUNCTION: GAME 0x527600
ai_action *ai_action_manager::GetBaseJob()
{
    int i = jobs.size();
    if (i == 0)
        return NULL;
    for (i--; i >= 0; i--)
    {
        if (jobs[i]->parent_id == 0)
            break;
    }
    if (i >= 0)
        return jobs[i];
    return NULL;
}

// FUNCTION: GAME 0x527640
void ai_action_manager::NextJob()
{
    int n = jobs.size();
    int i;
    if (n > 1)
    {
        for (i = idles.size() - 1; i >= 0;)
        {
            if (idles[i]->unknown_8 != jobs[n - 1]->uid)
                break;
            DestroyAction(idles[i]);
            idles.erase(idles.begin() + i--);
        }
        for (i = modifiers.size() - 1; i >= 0;)
        {
            if (modifiers[i]->unknown_8 != jobs[n - 1]->uid)
                break;
            DestroyAction(modifiers[i]);
            modifiers.erase(modifiers.begin() + i--);
        }
        DestroyAction(jobs[n - 1]);
        jobs.erase(jobs.begin() + (n - 1));
        for (i = 0; i < n - 1; i++)
            jobs[i]->unknown_10 = 0;
    }
    else if (n)
    {
        for (i = idles.size() - 1; i >= 0;)
        {
            if (idles[i]->unknown_8 != jobs[0]->uid)
                break;
            DestroyAction(idles[i]);
            idles.erase(idles.begin() + i--);
        }
        for (i = modifiers.size() - 1; i >= 0;)
        {
            if (modifiers[i]->unknown_8 != jobs[0]->uid)
                break;
            DestroyAction(modifiers[i]);
            modifiers.erase(modifiers.begin() + i--);
        }
        DestroyAction(jobs[0]);
        jobs.clear();
    }
}

// FUNCTION: GAME 0x527900
void ai_action_manager::NextModifier()
{
    int n = modifiers.size();
    if (n > 1)
    {
        DestroyAction(modifiers[n - 1]);
        modifiers.erase(modifiers.begin() + (n - 1));
    }
    else if (n)
    {
        DestroyAction(modifiers[0]);
        modifiers.clear();
    }
}

// FUNCTION: GAME 0x527980
void ai_action_manager::NextIdle()
{
    int n = idles.size();
    if (n > 1)
    {
        DestroyAction(idles[n - 1]);
        idles.erase(idles.begin() + (n - 1));
    }
    else if (n)
    {
        DestroyAction(idles[0]);
        idles.clear();
    }
}

// FUNCTION: GAME 0x527a00
bool ai_action_manager::hasIdle(ai_action *action)
{
    for (int i = idles.size() - 1; i >= 0; i--)
    {
        if (action->uid == idles[i]->unknown_8 || action->uid == idles[i]->parent_id)
            return true;
    }
    return false;
}

// FUNCTION: GAME 0x527a50
bool ai_action_manager::hasAction(uint type, ai_action **action, bool only_jobs)
{
    int i;
    for (i = jobs.size() - 1; i >= 0; i--)
    {
        if (jobs[i]->type == type)
        {
            if (action)
                *action = jobs[i];
            return true;
        }
    }
    if (only_jobs)
        return false;
    for (i = modifiers.size() - 1; i >= 0; i--)
    {
        if (modifiers[i]->type == type)
        {
            if (action)
                *action = modifiers[i];
            return true;
        }
    }
    for (i = idles.size() - 1; i >= 0; i--)
    {
        if (idles[i]->type == type)
        {
            if (action)
                *action = idles[i];
            return true;
        }
    }
    return false;
}

// FUNCTION: GAME 0x527b30
ai_action *ai_action_manager::GetJob(uint type)
{
    for (int i = jobs.size() - 1; i >= 0; i--)
    {
        if (jobs[i]->type == type)
            return jobs[i];
    }
    return NULL;
}

// FUNCTION: GAME 0x527b70
void ai_action_manager::SignalToChilds(uint signal, uint uid)
{
    int i;
    for (i = modifiers.size() - 1; i >= 0; i--)
    {
        if (modifiers[i]->unknown_8 != uid)
            break;
        modifiers[i]->unknown_18 |= signal;
    }
    for (i = idles.size() - 1; i >= 0; i--)
    {
        if (idles[i]->unknown_8 != uid)
            break;
        idles[i]->unknown_18 |= signal;
    }
}

// FUNCTION: GAME 0x527bf0
void ai_character::Init(void *owner)
{
    unknown_0 = 0;
    unknown_4 = 0;
    unknown_8 = 0;
    unknown_c = 0;
    unknown_10 = 0;
    unknown_14 = 0;
    unknown_18 = 0;
    unknown_1c = 0;
    unknown_20 = 0;
    this->owner = (C_human *)owner;
}

// FUNCTION: GAME 0x527c20
float ai_character::GetMoralka()
{
    return owner->properties[HUMAN_PROPERTY_15] + unknown_8;
}

// FUNCTION: GAME 0x527c30
float ai_character::GetInteligence()
{
    return owner->properties[HUMAN_PROPERTY_INTELLIGENCE] + unknown_4;
}

// FUNCTION: GAME 0x527c40
float ai_character::GetAgresivita()
{
    return owner->properties[HUMAN_PROPERTY_AGGRESIVITY] + unknown_10;
}

// FUNCTION: GAME 0x527c50
float ai_character::GetZrak()
{
    return owner->properties[HUMAN_PROPERTY_SIGHT] + unknown_14;
}

// FUNCTION: GAME 0x527c60
float ai_character::GetSluch()
{
    return owner->properties[HUMAN_PROPERTY_HEARING] + unknown_18;
}

// The weapon the entity wants in its hand (PS2 name), by its state: a firearm with ammunition when its hands are
// empty, the melee weapon when it has none, and the timing and the readiness of what it holds
// FUNCTION: GAME 0x527c70
void C_entity::WeaponChoose()
{
    std::vector<S_GameItem> dropped;
    std::vector<S_GameItem> items;
    if (!alive)
        return;
    G_Inventory *inv = &inventory;
    uint id = inv->right_hand.id;
    S_item_def *item;
    uint ammo;
    int spare;
    uint state;
    if (id == 0 && unknown_11e8 != 3) {
        if (inv->HaveItems(&items, ITEMF_WEAPON)) {
            uint i;
            for (i = 0; i < items.size(); i++) {
                id = items[i].id;
                if (inv->GetAmmoByID(id, &spare) || spare) {
                    inv->SelectByID(id, &dropped);
                    Do_ChangeWeapon(0, dropped.size() != 0);
                    unknown_11e4_flags = 0xf;
                    DropOutItems(dropped);
                    item = inv->GetWeaponInRightHand();
                    ammo = inv->GetAmmo(&spare);
                    unknown_11d0 = item->unknown_6c;
                    unknown_11d4 = item->range;
                    unknown_11d8 = item->unknown_70;
                    unknown_11dc = item->accuracy;
                    unknown_11ec = true;
                    unknown_11e0 = 0.0f;
                    unknown_11e8 = 4;
                    WeaponTimingSetup(id);
                    goto timing;
                }
            }
        }
        if (inv->HaveItems(&items, ITEMF_MELEE)) {
            id = items[0].id;
            inv->SelectByID(id, &dropped);
            Do_ChangeWeapon(0, dropped.size() != 0);
            DropOutItems(dropped);
            item = inv->GetWeaponInRightHand();
            spare = 0;
        } else
            item = gameItemTable;
        unknown_11d0 = item->unknown_6c;
        unknown_11d4 = item->range;
        unknown_11d8 = item->unknown_70;
        unknown_11dc = item->accuracy;
        unknown_11ec = false;
        unknown_11e0 = 0.0f;
        if (unknown_11e8 != 6)
            unknown_11e8 = unknown_11e8 == 2 ? 6 : 3;
        WeaponTimingSetup(id);
        if (hasLockedSubstate(3, &state, NULL)) {
            if (state >= 5 && state <= 7)
                UnlockSubstate(3);
        }
        return;
    }
    if (weapon_kind > 0 && weapon_kind <= 3) {
        unknown_11e4_flags = 0;
        if (unknown_11e8 == 2)
            unknown_11e8 = 4;
        if (unknown_11e8 == 1) {
            if (inv->HaveItems(&items, ITEMF_MELEE)) {
                id = items[0].id;
                inv->SelectByID(id, &dropped);
                Do_ChangeWeapon(0, dropped.size() != 0);
                DropOutItems(dropped);
                item = inv->GetWeaponInRightHand();
                spare = 0;
                unknown_11d0 = item->unknown_6c;
                unknown_11d4 = item->range;
                unknown_11d8 = item->unknown_70;
                unknown_11dc = item->accuracy;
                unknown_11ec = false;
                unknown_11e0 = 0.0f;
                unknown_11e8 = 3;
                WeaponTimingSetup(id);
            }
            S_item_def *hands = gameItemTable;
            Do_Holster();
            unknown_11d0 = hands->unknown_6c;
            unknown_11d4 = hands->range;
            unknown_11d8 = hands->unknown_70;
            unknown_11dc = hands->accuracy;
            unknown_11ec = false;
            unknown_11e0 = 0.0f;
            unknown_11e8 = 3;
            WeaponTimingSetup(0);
            if (hasLockedSubstate(3, &state, NULL)) {
                if (state >= 5 && state <= 7)
                    UnlockSubstate(3);
            }
            return;
        }
        unknown_11ec = true;
        item = inv->GetWeaponInRightHand();
        ammo = inv->GetAmmo(&spare);
    } else {
        if (unknown_11e8 == 1)
            unknown_11e8 = 3;
        if (unknown_11e8 == 2) {
            if (inv->HaveItems(&items, ITEMF_WEAPON)) {
                id = items[0].id;
                if (inv->GetAmmoByID(id, &spare) || spare) {
                    inv->SelectByID(id, &dropped);
                    Do_ChangeWeapon(0, dropped.size() != 0);
                    unknown_11e4_flags = 0xf;
                    DropOutItems(dropped);
                    item = inv->GetWeaponInRightHand();
                    ammo = inv->GetAmmo(&spare);
                    unknown_11d0 = item->unknown_6c;
                    unknown_11d4 = item->range;
                    unknown_11d8 = item->unknown_70;
                    unknown_11dc = item->accuracy;
                    unknown_11ec = true;
                    unknown_11e0 = 0.0f;
                    unknown_11e8 = 4;
                    WeaponTimingSetup(id);
                    goto timing;
                }
            }
            unknown_11e8 = 6;
        }
        unknown_11ec = false;
        unknown_11e0 = 0.0f;
        if (!unknown_11e4_flags) {
            if (hasLockedSubstate(3, &state, NULL)) {
                if (state >= 5 && state <= 7)
                    UnlockSubstate(3);
            }
        }
        return;
    }
timing:
    if (unknown_11e4_time + 500 < act_mission->GetGame()->game_time) {
        unknown_11e4_time = act_mission->GetGame()->game_time;
        if (ammo == 0) {
            if (spare == 0) {
                unknown_11e0 = 1.0f;
                unknown_11ec = false;
                Do_Holster();
                return;
            }
            if (fire_action->action == FIRE_ACTION_RELOAD) {
                unknown_11e0 = 1.0f;
                return;
            }
            Do_Reload();
        }
        uint total = 0;
        bool more = true;
        const S_fire_action *fa = item->fire;
        do {
            int action = fa->action;
            if (action != FIRE_ACTION_RELOAD && action != FIRE_ACTION_END)
                total += fa->time;
            if (action == FIRE_ACTION_END)
                more = false;
            fa++;
        } while (more);
        unknown_11e0 = 1.0f - (float)(total * ammo) * 0.00025f;
        if (unknown_11e0 > 1.0f)
            unknown_11e0 = 1.0f;
        if (unknown_11e0 < 0.0f)
            unknown_11e0 = 0.0f;
    }
}

// Takes the weapon of that id in its hand (PS2 name): false where the entity has no such one
// FUNCTION: GAME 0x528370
bool C_entity::WeaponChoose(uint id)
{
    std::vector<S_GameItem> dropped;
    std::vector<S_GameItem> items;
    uint current = inventory.GetItemInRightHand(NULL);
    if (current == id)
        return true;
    if (!inventory.HaveItems(&items, ITEMF_WEAPON | ITEMF_MELEE))
        return false;
    uint i;
    for (i = 0; i < items.size(); i++) {
        uint item_id = items[i].id;
        if (item_id == id) {
            inventory.SelectByID(item_id, &dropped);
            Do_ChangeWeapon(0, dropped.size() != 0);
            unknown_11e4_flags = 0xf;
            DropOutItems(dropped);
            unknown_11e4 = 0;
            if (gameItemTable[items[i].id].flags & ITEMF_WEAPON) {
                unknown_11ec = true;
                unknown_11e0 = 0.0f;
                unknown_11e8 = 4;
            } else {
                unknown_11ec = false;
                unknown_11e0 = 0.0f;
                unknown_11e8 = 3;
            }
            WeaponTimingSetup(item_id);
            return true;
        }
    }
    return false;
}

// FUNCTION: GAME 0x5285c0
float C_entity::WeaponGetMaxRange()
{
    return unknown_11d4;
}

// FUNCTION: GAME 0x5285d0
float C_entity::WeaponGetBestRange()
{
    return unknown_11d8;
}

// FUNCTION: GAME 0x5285e0
float C_entity::WeaponGetRozptyl()
{
    return unknown_11dc;
}

// FUNCTION: GAME 0x5285f0
float C_entity::WeaponGetReady()
{
    return unknown_11e0;
}

// FUNCTION: GAME 0x528600
bool C_entity::WeaponIsArmed()
{
    return unknown_11ec;
}

// FUNCTION: GAME 0x528610
void C_entity::WeaponGetInfo()
{
    S_item_def *item = inventory.GetWeaponInRightHand();
    unknown_11d0 = item->unknown_6c;
    unknown_11d4 = item->range;
    unknown_11d8 = item->unknown_70;
    unknown_11dc = item->accuracy;
    if (weapon_kind > 0 && weapon_kind <= 3) {
        unknown_11ec = true;
        unknown_11e0 = 0.0f;
    } else {
        unknown_11ec = false;
        unknown_11e0 = 0.0f;
    }
}

// FUNCTION: GAME 0x528680
void C_entity::Do_Shoot_Timed(bool shoot, S_vector *dir, C_actor *act)
{
    uint time = act_mission->GetGame()->game_time;
    if (shoot) {
        if (act && (act->GetType() == ACTOR_PLAYER || act->GetType() == ACTOR_ENTITY)) {
            if (((C_human *)act)->vehicle_action || fire_action[fire_step].action != FIRE_ACTION_END)
                return;
        }
        if (unknown_1200 < time) {
            if (unknown_1204 < time) {
                unknown_1200 = rnd(unknown_11fc) + unknown_11f0 + time;
                unknown_1204 = rnd(unknown_11f4) + unknown_11f8 + unknown_1200;
            }
        } else
            Do_Shoot(true, dir);
    } else
        Do_Shoot(false, NULL);
}

// FUNCTION: GAME 0x528750
void C_entity::WeaponTimingSetup(uint id)
{
    switch (weapon_kind) {
    case WEAPON_KIND_PISTOL:
        unknown_11f0 = 600;
        unknown_11f4 = 1000;
        unknown_11f8 = 1000;
        unknown_11fc = 1500;
        break;
    case WEAPON_KIND_RIFLE:
        unknown_11f0 = 2000;
        unknown_11f4 = 1000;
        unknown_11f8 = 2500;
        unknown_11fc = 3000;
        break;
    case WEAPON_KIND_SMG:
        if (id == GAMEITEM_THOMPSON) {
            unknown_11f0 = 2000;
            unknown_11f4 = 750;
            unknown_11f8 = 1500;
            unknown_11fc = 2000;
        } else {
            unknown_11f0 = 1000;
            unknown_11f4 = 500;
            unknown_11f8 = 2000;
            unknown_11fc = 3000;
        }
        break;
    default:
        unknown_11f0 = 2500;
        unknown_11f4 = 1500;
        unknown_11f8 = 1000;
        unknown_11fc = 2000;
    }
    uint time = act_mission->GetGame()->game_time;
    unknown_1200 = rnd(unknown_11fc) + unknown_11f0 + time;
    unknown_1204 = rnd(unknown_11f4) + unknown_11f8 + unknown_1200;
}

// FUNCTION: GAME 0x528890
void C_entity::InvalidateActor(C_actor *act)
{
    if (!act->frame)
        return;
    sensors.CancelVisualCon(act);
    sensors.CancelSoundCon(act, 1);
    sensors.CancelSoundCon(act, 2);
    sensors.CancelSoundCon(act, 3);
    sensors.CancelSoundCon(act, 4);
    sensors.CancelSmellCon(act);
    logs.Destroy(act);
    vis_logs.DelEntity(act, act->GetType() == ACTOR_PLAYER);
    if (ai_state == 6) {
        if (act->GetType() == ACTOR_PLAYER || act->GetType() == ACTOR_ENTITY || act->GetType() == ACTOR_CAR)
            AIManager.police.ZinvalidujAktora(act);
    }
    if (fight_modes.enemy == act)
        fight_modes.Invalidate();
    move_coll = NULL;
    if (unknown_127c == act)
        unknown_127c = NULL;
    if (unknown_1280 == act)
        unknown_1280 = NULL;
    action_manager.Invalidate(act);
    ghost.Invalidate(act);
    if (GetTarget() == act)
        action_manager.Clear(false);
}

// FUNCTION: GAME 0x5289b0
void C_entity::InvalidateSelf()
{
    unknown_11cc = frame->FindChildFrame("Neck", ENUMF_ALL);
    if (!unknown_11cc)
        unknown_11cc = frame->FindChildFrame("neck", ENUMF_ALL);
}

// FUNCTION: GAME 0x5289f0
bool C_entity::CanSafeShoot(C_actor *act, bool unknown, bool unknown2)
{
    S_vector pos = frame->GetWorldPos();
    S_vector target = act->frame->GetWorldPos();
    S_vector dir;
    S_vector other_pos;
    S_vector odir;
    dir = target - pos;
    float len = dir.Magnitude() + 0.0001f;
    dir /= len;
    float cos_limit;
    if (len > 3.0f)
        cos_limit = (float)cos(WeaponGetRozptyl() * 0.00025464789f + 0.17f);
    else
        cos_limit = 0.0f;
    uint i;
    for (i = 0; i < 8; i++) {
        C_actor *other = vis_logs.entries[i].actor;
        if (other && other != act) {
            switch (other->GetType()) {
            case ACTOR_PLAYER:
            case ACTOR_ENTITY:
                uint rel;
                if (logs.hasLog(other, &rel)) {
                    switch (rel) {
                    case 1:
                        continue;
                    case 3:
                        if (!unknown) {
                            other_pos = other->frame->GetWorldPos();
                            odir = other_pos - pos;
                            float olen = odir.Magnitude() + 0.0001f;
                            odir /= olen;
                            if (olen - len > 1.0f)
                                break;
                            if (dir.Dot(odir) > cos_limit) {
                                if (other->GetType() == ACTOR_ENTITY)
                                    ((C_entity *)other)->Event(this, 0x1b, NULL);
                                return false;
                            }
                        }
                        break;
                    case 2:
                        if (!unknown2) {
                            other_pos = other->frame->GetWorldPos();
                            odir = other_pos - pos;
                            float olen = odir.Magnitude() + 0.0001f;
                            odir /= olen;
                            if (olen - len > 1.0f)
                                break;
                            if (dir.Dot(odir) > cos_limit) {
                                if (other->GetType() == ACTOR_ENTITY)
                                    ((C_entity *)other)->Event(this, 0x1b, NULL);
                                return false;
                            }
                        }
                        break;
                    case 0:
                        other_pos = other->frame->GetWorldPos();
                        odir = other_pos - pos;
                        float olen = odir.Magnitude() + 0.0001f;
                        odir /= olen;
                        if (olen - len > 1.0f)
                            break;
                        if (dir.Dot(odir) > cos_limit) {
                            if (other->GetType() == ACTOR_ENTITY)
                                ((C_entity *)other)->Event(this, 0x1b, NULL);
                            return false;
                        }
                    }
                }
            }
        }
    }
    return true;
}

// FUNCTION: GAME 0x529030
ai_blob *C_entity::TraceHuman(C_human *human, ai_blob *unknown)
{
    S_vector pos = frame->GetWorldPos();
    S_vector dir;
    uint i;
    for (i = 0; i < 16; i++) {
        ai_blob *blob = human->blob_log.GetBlob(i);
        if (blob) {
            dir = blob->pos - pos;
            if (!gifCollision.TestLineH(pos, dir, NULL, NULL, COLF_ALL, 0x100000))
                return blob;
            delete blob;
        }
    }
    return NULL;
}

// FUNCTION: GAME 0x529100
void C_entity::AddUsingObject()
{
    int action;
    if (IsEventID(0xea60, &action)) {
        using_object.pos = S_vector(0.0f, 1.0f, 0.0f);
        using_object.radius_2 = 0.7f;
        using_object.matrix = &frame->GetMatrix();
        using_object.flags = 0;
        using_object.frame = frame;
        using_object.actor = this;
        using_object.item.id = GAMEITEM_SPECIAL_ACTION;
        using_object.item.ammo_loaded = action;
        using_object.item.using_object = &using_object;
        act_mission->GetGame()->using_object.AddObject(&using_object);
    }
}

// FUNCTION: GAME 0x5291d0
void C_entity::StateSwitcher()
{
    uint substate;
    float lock_time;
    float diff, hi, lo;
    if (ai_flags & ENTITYF_NOSTATESWITCH)
        return;
    if (hasLockedState()) {
        ai_character_log *fear = logs.GetMaxFearCharacter();
        ai_character_log *angry = logs.GetMaxAngryCharacter();
        unknown_127c = fear ? fear->character : NULL;
        unknown_1280 = angry ? angry->character : NULL;
        return;
    }
    ai_character_log *fear = logs.GetMaxFearCharacter();
    ai_character_log *angry = logs.GetMaxAngryCharacter();
    ai_character_log *death = logs.GetMaxDeathCharacter();
    unknown_127c = fear ? fear->character : NULL;
    unknown_1280 = angry ? angry->character : NULL;
    switch (unknown_f4c) {
    case 1:
        if (fear && fear->fear > 1.0f) {
            if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time))
                ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
            else
                ForceAI(ENTITY_STATE_PANIC, 0, 0, 0.0f);
            return;
        }
        if (fear && fear->fear > 0.4f) {
            if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time))
                ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
            else
                ForceAI(ENTITY_STATE_PANIC, 1, 0, 0.0f);
            return;
        }
        if (!(script_flags & 0x100000) && death && death->ohrozeni > 0.5f) {
            unknown_127c = death->character;
            if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time))
                ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
            else
                ForceAI(ENTITY_STATE_PANIC, 0, 0, 0.0f);
            break;
        }
        unknown_127c = NULL;
        unknown_1280 = NULL;
        ForceScript(true);
        return;
    case 4:
    case 5:
    case 6:
        if (fear && angry) {
            diff = angry->anger - fear->fear;
            switch (angry->relation) {
            case LOGREL_ENEMY:
                hi = 0.0f;
                lo = 0.0f;
                break;
            case LOGREL_UNKNOWN_2:
            case LOGREL_UNKNOWN_3:
                hi = 0.1f;
                lo = -0.1f;
                break;
            case LOGREL_FRIEND:
                hi = 666.0f;
                lo = -666.0f;
                break;
            }
            if (diff > hi) {
                substate = 0;
                lock_time = 0.0f;
                hasLockedSubstate(ENTITY_STATE_FIGHT, &substate, &lock_time);
                switch (substate) {
                case 0:
                case 6:
                case 7:
                case 5:
                    fight_modes.SetEnemy(unknown_1280);
                }
                ForceAI(ENTITY_STATE_FIGHT, substate, 0, lock_time);
                return;
            }
            if (diff < lo) {
                if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time))
                    ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
                else
                    ForceAI(ENTITY_STATE_PANIC, 0, 0, 0.0f);
                return;
            }
        } else if (!(script_flags & 0x100000) && death && death->ohrozeni > 0.5f) {
            if (hasLockedSubstate(ENTITY_STATE_HOSTILE, &substate, &lock_time)) {
                if (lock_time < 1000000.0f)
                    ForceAI(ENTITY_STATE_HOSTILE, substate, 0, lock_time);
            } else
                ForceAI(ENTITY_STATE_HOSTILE, 0, 0, 40.0f);
            return;
        }
        unknown_127c = NULL;
        unknown_1280 = NULL;
        logs.GetMaxOhrozeni();
        ForceScript(true);
        return;
    case 3:
        if (fear && angry) {
            diff = angry->anger - fear->fear;
            uint type = angry->relation;
            switch (type) {
            case LOGREL_ENEMY:
                hi = 0.0f;
                lo = 0.0f;
                break;
            case LOGREL_UNKNOWN_2:
            case LOGREL_UNKNOWN_3:
                hi = 0.1f;
                lo = -0.1f;
                break;
            case LOGREL_FRIEND:
                hi = 666.0f;
                lo = -666.0f;
                break;
            }
            if (diff > hi && type != LOGREL_FRIEND) {
                substate = 0;
                lock_time = 0.0f;
                hasLockedSubstate(ENTITY_STATE_FIGHT, &substate, &lock_time);
                switch (substate) {
                case 0:
                case 6:
                case 7:
                case 5:
                    fight_modes.SetEnemy(unknown_1280);
                }
                ForceAI(ENTITY_STATE_FIGHT, substate, 0, lock_time);
                break;
            }
            if (diff < lo) {
                if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time))
                    ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
                else
                    ForceAI(ENTITY_STATE_PANIC, 0, 0, 0.0f);
                return;
            }
        }
        unknown_127c = NULL;
        unknown_1280 = NULL;
        if (hasLockedSubstate(ENTITY_STATE_HOSTILE, &substate, &lock_time) && lock_time < 1000000.0f) {
            ForceAI(ENTITY_STATE_HOSTILE, substate, 0, lock_time);
            return;
        }
        if (!(script_flags & 0x100000) && death && death->ohrozeni > 0.5f)
            ForceAI(ENTITY_STATE_HOSTILE, 0, 0, 40.0f);
        ForceScript(true);
        return;
    case 0:
        if (fear && angry) {
            diff = angry->anger - fear->fear;
            switch (angry->relation) {
            case LOGREL_ENEMY:
                hi = 0.0f;
                lo = 0.0f;
                break;
            case LOGREL_UNKNOWN_2:
            case LOGREL_UNKNOWN_3:
                hi = 0.1f;
                lo = -0.1f;
                break;
            case LOGREL_FRIEND:
                hi = 666.0f;
                lo = -666.0f;
                break;
            }
            if (diff > hi) {
                substate = 0;
                lock_time = 0.0f;
                hasLockedSubstate(ENTITY_STATE_FIGHT, &substate, &lock_time);
                switch (substate) {
                case 0:
                case 6:
                case 7:
                case 5:
                    fight_modes.SetEnemy(unknown_1280);
                }
                ForceAI(ENTITY_STATE_FIGHT, substate, 0, lock_time);
                break;
            }
            if (diff < lo) {
                if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time))
                    ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
                else
                    ForceAI(ENTITY_STATE_PANIC, 0, 0, 0.0f);
                return;
            }
        }
        unknown_127c = NULL;
        unknown_1280 = NULL;
        logs.GetMaxOhrozeni();
        if (!ForceScript(true) && !action_manager.GetBaseJob())
            Do_Breath();
        return;
    }
}

// FUNCTION: GAME 0x5297e0
void C_entity::SpawnPolice(C_human *human, uint mode, uint param, float time, uint group)
{
    Event(human, ENTITY_EVENT_SPAWN_POLICE, NULL);
    fight_modes.SetEnemy(human);
    unknown_f54 = group;
    ai_blob *blob = human->blob_log.GetBlob(0);
    if (blob) {
        ai_smell_contact *con = sensors.AnalyzeBlob(blob);
        if (con) {
            if (con->level > 0.0f)
                sensors.NewSmellCon(con);
            if (con->blob) {
                delete con->blob;
                con->blob = NULL;
            }
            delete con;
        }
    }
    switch (mode) {
    case 2:
        ForceAI(ENTITY_STATE_POLICE, 2, 0, 0.0f);
        break;
    case 3:
        ForceAI(ENTITY_STATE_POLICE, 3, 0, 0.0f);
        break;
    case 1: {
        ai_action *base = action_manager.GetBaseJob();
        if (!(base && base->type == AIACTION_BARRICADEFIGHT &&
                ((ai_barricadefight_params *)base->params)->target == human)) {
            ai_action *job = action_manager.NewBarricadeFight(human, this, 5.0f, time, 0);
            action_manager.NewJob(job);
            action_manager.AddModifier(action_manager.NewCarJump(1, job->uid));
        }
        ForceAI(ENTITY_STATE_POLICE, 1, 0, 0.0f);
        break;
    }
    case 6:
        action_manager.Clear(false);
        ForceAI(ENTITY_STATE_POLICE, 6, 0, 0.0f);
        break;
    case 7: {
        ai_action *base = action_manager.GetBaseJob();
        if (!(base && base->type == AIACTION_POLICEACTION &&
                ((ai_policeaction_params *)base->params)->target == human &&
                ((ai_policeaction_params *)base->params)->mode == (int)param)) {
            ai_action *job = action_manager.NewPoliceAction(human, param, 5.0f, 3, 0);
            action_manager.NewJob(job);
            action_manager.AddModifier(action_manager.NewCarJump(1, job->uid));
        }
        ForceAI(ENTITY_STATE_POLICE, 7, 0, 0.0f);
        break;
    }
    }
}

// FUNCTION: GAME 0x5299d0
void C_entity::LockSubstate(uint state, uint substate, float time, uint param, bool lock_state)
{
    ai_substate_lock lock;
    lock.state = state;
    lock.substate = substate;
    lock.time = time;
    for (uint i = 0; i < substate_locks.size(); i++) {
        if (substate_locks[i].state == state) {
            substate_locks.erase(substate_locks.begin() + i);
            break;
        }
    }
    substate_locks.push_back(lock);
    unknown_10c8 = param;
    if (lock_state)
        unknown_10c4 = state;
}

// FUNCTION: GAME 0x529c70
void C_entity::UnlockSubstate(uint state)
{
    for (uint i = 0; i < substate_locks.size(); i++) {
        if (substate_locks[i].state == state) {
            substate_locks.erase(substate_locks.begin() + i);
            break;
        }
    }
}

// FUNCTION: GAME 0x529d00
bool C_entity::hasLockedState()
{
    return unknown_10c4 != ENTITY_STATE_666 ? true : false;
}

// FUNCTION: GAME 0x529d10
bool C_entity::hasLockedSubstate(uint state, uint *substate, float *time)
{
    for (uint i = 0; i < substate_locks.size(); i++) {
        if (substate_locks[i].state == state) {
            if (substate)
                *substate = substate_locks[i].substate;
            if (time)
                *time = substate_locks[i].time;
            return true;
        }
    }
    return false;
}

// FUNCTION: GAME 0x529da0
bool C_entity::GetGroupPosition(C_actor *act, S_vector *pos)
{
    if (sensors.isVisible(act)) {
        if (pos)
            *pos = act->GetFrame()->GetWorldPos();
        return true;
    }
    return false;
}

// The size of the saved game's record of what the entity has seen: Save's count and each entry's name and four values
// FUNCTION: GAME 0x529e00
int C_entity::GetVisLogsSize()
{
    return 4 + AIVISLOGS_ENTRIES * (ENTITY_NAME_LEN + 16);
}

// What the entity has seen: the number, then each entry by the name of its actor ("<none>" for none or one that is
// gone) and its four values (PS2 names)
// FUNCTION: GAME 0x529e10
bool C_entity::SaveVisLogs(void **buf)
{
    char name[ENTITY_NAME_LEN];
    MemWrite(buf, &vis_logs.tick_time, 1, 4);
    for (int i = 0; i < AIVISLOGS_ENTRIES; i++)
    {
        ai_vis_entry &e = vis_logs.entries[i];
        if (e.actor && !e.actor->unknown_65)
            sprintf(name, e.actor->frame->GetName());
        else
            sprintf(name, "<none>");
        MemWrite(buf, name, ENTITY_NAME_LEN, 1);
        MemWrite(buf, &e.next_time, 1, 4);
        MemWrite(buf, &e.distance, 1, 4);
        MemWrite(buf, &e.visible_bits, 1, 4);
        MemWrite(buf, &e.bone, 1, 4);
    }
    return true;
}

// The record SaveVisLogs wrote: the actors by name
// FUNCTION: GAME 0x529ee0
bool C_entity::LoadVisLogs(void **buf)
{
    char name[ENTITY_NAME_LEN];
    MemRead(buf, &vis_logs.tick_time, 1, 4);
    for (int i = 0; i < AIVISLOGS_ENTRIES; i++)
    {
        ai_vis_entry &e = vis_logs.entries[i];
        MemRead(buf, name, ENTITY_NAME_LEN, 1);
        MemRead(buf, &e.next_time, 1, 4);
        MemRead(buf, &e.distance, 1, 4);
        MemRead(buf, &e.visible_bits, 1, 4);
        MemRead(buf, &e.bone, 1, 4);
        e.actor = act_mission->FindActorByName(name);
    }
    return true;
}

// The size of the record of the senses: each visual (4 + 5 values), sound (4 + 7 values) and smell contact (4 + 5
// values and the blob's 9)
// FUNCTION: GAME 0x529f80
int C_entity::GetSensorsSize()
{
    return AISENSORS_CONTACTS * (0x18 + 0x20 + 0x3c);
}

// The senses' contacts, each with the number of its actor (-1 for none or one that is gone); a smell contact's blob
// follows its values, a zero one where it has none (PS2 names). The contacts are indexed at every use and the actor
// read before the tests, its number from the contact again, as PS2 does
// FUNCTION: GAME 0x529f90
bool C_entity::SaveSensors(void **buf)
{
    int id;
    int i;
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        C_actor *act = sensors.visual[i].act;
        if (sensors.visual[i].state && act && !act->unknown_65)
            id = sensors.visual[i].act->number;
        else
            id = -1;
        MemWrite(buf, &id, 1, 4);
        MemWrite(buf, &sensors.visual[i].first_time, 1, 4);
        MemWrite(buf, &sensors.visual[i].time, 1, 4);
        MemWrite(buf, &sensors.visual[i].state, 1, 4);
        MemWrite(buf, &sensors.visual[i].level, 1, 4);
        MemWrite(buf, &sensors.visual[i].level_change, 1, 4);
    }
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        C_actor *act = sensors.sound[i].act;
        if (sensors.sound[i].id && act && !act->unknown_65)
            id = sensors.sound[i].act->number;
        else
            id = -1;
        MemWrite(buf, &id, 1, 4);
        MemWrite(buf, &sensors.sound[i].time, 1, 4);
        MemWrite(buf, &sensors.sound[i].id, 1, 4);
        MemWrite(buf, &sensors.sound[i].level, 1, 4);
        MemWrite(buf, &sensors.sound[i].level_change, 1, 4);
        MemWrite(buf, &sensors.sound[i].pos, 1, 12);
    }
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        C_actor *act = sensors.smell[i].act;
        if (sensors.smell[i].state && act && !act->unknown_65)
            id = sensors.smell[i].act->number;
        else
            id = -1;
        MemWrite(buf, &id, 1, 4);
        MemWrite(buf, &sensors.smell[i].first_time, 1, 4);
        MemWrite(buf, &sensors.smell[i].time, 1, 4);
        MemWrite(buf, &sensors.smell[i].state, 1, 4);
        MemWrite(buf, &sensors.smell[i].level, 1, 4);
        MemWrite(buf, &sensors.smell[i].level_change, 1, 4);
        if (sensors.smell[i].blob)
        {
            MemWrite(buf, &sensors.smell[i].blob->pos, 1, 12);
            MemWrite(buf, &sensors.smell[i].blob->dir, 1, 12);
            MemWrite(buf, &sensors.smell[i].blob->time, 1, 4);
            MemWrite(buf, &sensors.smell[i].blob->flags, 1, 4);
            id = sensors.smell[i].blob->actor ? sensors.smell[i].blob->actor->number : -1;
            MemWrite(buf, &id, 1, 4);
        }
        else
        {
            S_vector zero;
            zero = S_vector(0.0f, 0.0f, 0.0f);
            id = -1;
            MemWrite(buf, &zero, 1, 12);
            MemWrite(buf, &zero, 1, 12);
            MemWrite(buf, &id, 1, 4);
            MemWrite(buf, &id, 1, 4);
            MemWrite(buf, &id, 1, 4);
        }
    }
    return true;
}

// The record SaveSensors wrote: the actors by number (a contact whose actor is gone is cleared, a blob too). The
// contacts indexed at every use, as PS2 does; GetGame() loads the game before the number is pushed
// FUNCTION: GAME 0x52a2b0
bool C_entity::LoadSensors(void **buf)
{
    uint id;
    int i;
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        MemRead(buf, &id, 1, 4);
        MemRead(buf, &sensors.visual[i].first_time, 1, 4);
        MemRead(buf, &sensors.visual[i].time, 1, 4);
        MemRead(buf, &sensors.visual[i].state, 1, 4);
        MemRead(buf, &sensors.visual[i].level, 1, 4);
        MemRead(buf, &sensors.visual[i].level_change, 1, 4);
        sensors.visual[i].act = act_mission->GetGame()->GetActorFromGUID(id);
        if (!sensors.visual[i].act)
            sensors.visual[i].state = 0;
    }
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        MemRead(buf, &id, 1, 4);
        MemRead(buf, &sensors.sound[i].time, 1, 4);
        MemRead(buf, &sensors.sound[i].id, 1, 4);
        MemRead(buf, &sensors.sound[i].level, 1, 4);
        MemRead(buf, &sensors.sound[i].level_change, 1, 4);
        MemRead(buf, &sensors.sound[i].pos, 1, 12);
        sensors.sound[i].act = act_mission->GetGame()->GetActorFromGUID(id);
        if (!sensors.sound[i].act)
            sensors.sound[i].id = 0;
    }
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        MemRead(buf, &id, 1, 4);
        MemRead(buf, &sensors.smell[i].first_time, 1, 4);
        MemRead(buf, &sensors.smell[i].time, 1, 4);
        MemRead(buf, &sensors.smell[i].state, 1, 4);
        MemRead(buf, &sensors.smell[i].level, 1, 4);
        MemRead(buf, &sensors.smell[i].level_change, 1, 4);
        sensors.smell[i].act = act_mission->GetGame()->GetActorFromGUID(id);
        if (!sensors.smell[i].act)
            sensors.smell[i].state = 0;
        sensors.smell[i].blob = new ai_blob;
        MemRead(buf, &sensors.smell[i].blob->pos, 1, 12);
        MemRead(buf, &sensors.smell[i].blob->dir, 1, 12);
        MemRead(buf, &sensors.smell[i].blob->time, 1, 4);
        MemRead(buf, &sensors.smell[i].blob->flags, 1, 4);
        MemRead(buf, &id, 1, 4);
        sensors.smell[i].blob->actor = act_mission->GetGame()->GetActorFromGUID(id);
        if (!sensors.smell[i].blob->actor || sensors.smell[i].blob->time == -1 || !sensors.smell[i].act)
        {
            delete sensors.smell[i].blob;
            sensors.smell[i].blob = NULL;
            sensors.smell[i].state = 0;
        }
    }
    return true;
}

// The size of the record of the logs: the count, and each log of a character that is there by its name and values, then
// the logs' own eight values
// FUNCTION: GAME 0x52a540
int C_entity::GetLogsSize()
{
    int size = 0;
    for (uint i = 0; i < logs.logs.size(); i++)
    {
        if (!logs.logs[i].character->unknown_65)
            size += ENTITY_NAME_LEN + 0x50;
    }
    return size + 0x24;
}

// The logs of the characters that are still there, each by the character's name and its values (PS2 names). They are
// counted in a register and the count copied for MemWrite (PS2 counts in the written variable itself)
// FUNCTION: GAME 0x52a5a0
bool C_entity::SaveLogs(void **buf)
{
    char name[ENTITY_NAME_LEN];
    uint count = logs.logs.size();
    uint num = 0;
    uint i;
    for (i = 0; i < count; i++)
    {
        if (!logs.logs[i].character->unknown_65)
            num++;
    }
    uint n = num;
    MemWrite(buf, &n, 1, 4);
    for (i = 0; i < logs.logs.size(); i++)
    {
        if (!logs.logs[i].character->unknown_65)
        {
            sprintf(name, logs.logs[i].character->frame->GetName());
            MemWrite(buf, name, ENTITY_NAME_LEN, 1);
            MemWrite(buf, &logs.logs[i].encounters, 1, 4);
            MemWrite(buf, &logs.logs[i].relation, 1, 4);
            MemWrite(buf, &logs.logs[i].damage_dealt, 1, 4);
            MemWrite(buf, &logs.logs[i].damage_taken, 1, 4);
            MemWrite(buf, &logs.logs[i].provocation, 1, 4);
            MemWrite(buf, &logs.logs[i].contact_time, 1, 4);
            MemWrite(buf, &logs.logs[i].contact_end, 1, 4);
            MemWrite(buf, &logs.logs[i].event_time, 1, 4);
            MemWrite(buf, &logs.logs[i].seen_time, 1, 4);
            MemWrite(buf, &logs.logs[i].heard_time, 1, 4);
            MemWrite(buf, &logs.logs[i].smelled_time, 1, 4);
            MemWrite(buf, &logs.logs[i].armed_time, 1, 4);
            MemWrite(buf, &logs.logs[i].shot_time, 1, 4);
            MemWrite(buf, &logs.logs[i].tick_time, 1, 4);
            MemWrite(buf, &logs.logs[i].damage_rate, 1, 4);
            MemWrite(buf, &logs.logs[i].damage_rate_avg, 1, 4);
            MemWrite(buf, &logs.logs[i].hostility, 1, 4);
            MemWrite(buf, &logs.logs[i].ohrozeni, 1, 4);
            MemWrite(buf, &logs.logs[i].anger, 1, 4);
            MemWrite(buf, &logs.logs[i].fear, 1, 4);
        }
    }
    MemWrite(buf, &logs, 8, 4);
    return true;
}

// The record SaveLogs wrote: the logs are cleared and read again, their characters by name. The logs' own values
// through GetLogs(): that call after the push_back leaves its insert out of line, as in the original
// FUNCTION: GAME 0x52a880
bool C_entity::LoadLogs(void **buf)
{
    uint n;
    char name[ENTITY_NAME_LEN];
    ai_character_log log;
    MemRead(buf, &n, 1, 4);
    logs.logs.clear();
    for (uint i = n; i > 0; i--)
    {
        MemRead(buf, name, ENTITY_NAME_LEN, 1);
        MemRead(buf, &log.encounters, 1, 4);
        MemRead(buf, &log.relation, 1, 4);
        MemRead(buf, &log.damage_dealt, 1, 4);
        MemRead(buf, &log.damage_taken, 1, 4);
        MemRead(buf, &log.provocation, 1, 4);
        MemRead(buf, &log.contact_time, 1, 4);
        MemRead(buf, &log.contact_end, 1, 4);
        MemRead(buf, &log.event_time, 1, 4);
        MemRead(buf, &log.seen_time, 1, 4);
        MemRead(buf, &log.heard_time, 1, 4);
        MemRead(buf, &log.smelled_time, 1, 4);
        MemRead(buf, &log.armed_time, 1, 4);
        MemRead(buf, &log.shot_time, 1, 4);
        MemRead(buf, &log.tick_time, 1, 4);
        MemRead(buf, &log.damage_rate, 1, 4);
        MemRead(buf, &log.damage_rate_avg, 1, 4);
        MemRead(buf, &log.hostility, 1, 4);
        MemRead(buf, &log.ohrozeni, 1, 4);
        MemRead(buf, &log.anger, 1, 4);
        MemRead(buf, &log.fear, 1, 4);
        log.character = act_mission->FindActorByName(name);
        logs.logs.push_back(log);
    }
    MemRead(buf, GetLogs(), 8, 4);
    return true;
}

// The size of the record of the character: its nine values
// FUNCTION: GAME 0x52aab0
int C_entity::GetCharacterSize()
{
    return 9 * 4;
}

// The character's nine values (PS2 names)
// FUNCTION: GAME 0x52aac0
bool C_entity::SaveCharacter(void **buf)
{
    MemWrite(buf, &character.unknown_0, 1, 4);
    MemWrite(buf, &character.unknown_4, 1, 4);
    MemWrite(buf, &character.unknown_8, 1, 4);
    MemWrite(buf, &character.unknown_c, 1, 4);
    MemWrite(buf, &character.unknown_10, 1, 4);
    MemWrite(buf, &character.unknown_14, 1, 4);
    MemWrite(buf, &character.unknown_18, 1, 4);
    MemWrite(buf, &character.unknown_1c, 1, 4);
    MemWrite(buf, &character.unknown_20, 1, 4);
    return true;
}

// The record SaveCharacter wrote
// FUNCTION: GAME 0x52ab80
bool C_entity::LoadCharacter(void **buf)
{
    MemRead(buf, &character.unknown_0, 1, 4);
    MemRead(buf, &character.unknown_4, 1, 4);
    MemRead(buf, &character.unknown_8, 1, 4);
    MemRead(buf, &character.unknown_c, 1, 4);
    MemRead(buf, &character.unknown_10, 1, 4);
    MemRead(buf, &character.unknown_14, 1, 4);
    MemRead(buf, &character.unknown_18, 1, 4);
    MemRead(buf, &character.unknown_1c, 1, 4);
    MemRead(buf, &character.unknown_20, 1, 4);
    return true;
}

// The size of the record of the state: the values (0x168 bytes), the blocked ways and the substate locks
// FUNCTION: GAME 0x52ac40
int C_entity::GetStateSize()
{
    int size = 0x168 + blocked_cons.size() * sizeof(blocked_con);
    size += substate_locks.size() * sizeof(ai_substate_lock);
    return size;
}

// The entity's state: its positions, its numbers, the name of its actor ("<none>" for none), its modifiers, the talk, the
// blocked ways and the substate locks, the last two each by their count (PS2 names)
// FUNCTION: GAME 0x52aca0
bool C_entity::SaveState(void **buf)
{
    char name[ENTITY_NAME_LEN];
    uint n;
    uint i;
    if (used_railway)
        sprintf(name, used_railway->frame->GetName());
    else
        sprintf(name, "<none>");
    MemWrite(buf, &look_pos, 1, 12);
    MemWrite(buf, &unknown_ef0, 1, 12);
    MemWrite(buf, &unknown_efc, 1, 12);
    MemWrite(buf, &script_flags, 1, 4);
    MemWrite(buf, &unknown_f0c, 1, 4);
    MemWrite(buf, &unknown_f10, 1, 4);
    MemWrite(buf, &unknown_f14, 1, 4);
    MemWrite(buf, name, ENTITY_NAME_LEN, 1);
    MemWrite(buf, &ai_state, 1, 4);
    MemWrite(buf, &unknown_f44, 1, 4);
    MemWrite(buf, &ai_state_flags, 1, 4);
    MemWrite(buf, &unknown_f4c, 1, 4);
    MemWrite(buf, &ai_flags, 1, 4);
    MemWrite(buf, &unknown_f58, 1, 4);
    MemWrite(buf, &unknown_f5c, 1, 4);
    MemWrite(buf, &action_flags, 1, 4);
    MemWrite(buf, &group_id, 1, 4);
    MemWrite(buf, &unknown_11d0, 1, 0x20);
    MemWrite(buf, &unknown_11b4, 1, 12);
    n = blocked_cons.size();
    MemWrite(buf, &n, 1, 4);
    for (i = 0; i < blocked_cons.size(); i++)
        MemWrite(buf, &blocked_cons[i], 1, sizeof(blocked_con));
    MemWrite(buf, &anger_scale, 1, 0x24);
    MemWrite(buf, (uchar *)&talkman + 4, 4, 0x24);
    MemWrite(buf, &unknown_10c4, 1, 4);
    MemWrite(buf, &unknown_10c8, 1, 4);
    n = substate_locks.size();
    MemWrite(buf, &n, 1, 4);
    for (i = 0; i < substate_locks.size(); i++)
        MemWrite(buf, &substate_locks[i], 1, sizeof(ai_substate_lock));
    return true;
}

// The record SaveState wrote: the blocked ways and the substate locks are cleared and read again
// FUNCTION: GAME 0x52af90
bool C_entity::LoadState(void **buf)
{
    char name[ENTITY_NAME_LEN];
    uint n;
    blocked_con con;
    ai_substate_lock lock;
    MemRead(buf, &look_pos, 1, 12);
    MemRead(buf, &unknown_ef0, 1, 12);
    MemRead(buf, &unknown_efc, 1, 12);
    MemRead(buf, &script_flags, 1, 4);
    MemRead(buf, &unknown_f0c, 1, 4);
    MemRead(buf, &unknown_f10, 1, 4);
    MemRead(buf, &unknown_f14, 1, 4);
    MemRead(buf, name, ENTITY_NAME_LEN, 1);
    MemRead(buf, &ai_state, 1, 4);
    MemRead(buf, &unknown_f44, 1, 4);
    MemRead(buf, &ai_state_flags, 1, 4);
    MemRead(buf, &unknown_f4c, 1, 4);
    MemRead(buf, &ai_flags, 1, 4);
    MemRead(buf, &unknown_f58, 1, 4);
    MemRead(buf, &unknown_f5c, 1, 4);
    MemRead(buf, &action_flags, 1, 4);
    MemRead(buf, &group_id, 1, 4);
    MemRead(buf, &unknown_11d0, 1, 0x20);
    MemRead(buf, &unknown_11b4, 1, 12);
    MemRead(buf, &n, 1, 4);
    blocked_cons.clear();
    for (uint i = n; i > 0; i--)
    {
        MemRead(buf, &con, 1, sizeof(blocked_con));
        AddBlockedCon(&con);
    }
    MemRead(buf, &anger_scale, 1, 0x24);
    MemRead(buf, (uchar *)&talkman + 4, 4, 0x24);
    substate_locks.clear();
    MemRead(buf, &unknown_10c4, 1, 4);
    MemRead(buf, &unknown_10c8, 1, 4);
    MemRead(buf, &n, 1, 4);
    for (; n > 0; n--)
    {
        MemRead(buf, &lock, 1, sizeof(ai_substate_lock));
        substate_locks.push_back(lock);
    }
    used_railway = (C_railway *)act_mission->FindActorByName(name);
    return true;
}

// The record's copies, count elements of size bytes, the record's pointer moved past them (PS2 names; PS2 has them
// before GetVisLogsSize, the PC's come after LoadState: compiled before their first callers they change them). The
// linker folds them with the other classes' identical ones: the original kept ai_follow_manager's MemWrite and
// ai_groups' MemRead
// FUNCTION: GAME 0x5334f0 FOLDED
void C_entity::MemWrite(void **buf, void *src, uint count, uint size)
{
    memcpy(*buf, src, count * size);
    *buf = (uchar *)*buf + count * size;
}

// FUNCTION: GAME 0x532150 FOLDED
void C_entity::MemRead(void **buf, void *dst, uint count, uint size)
{
    memcpy(dst, *buf, count * size);
    *buf = (uchar *)*buf + count * size;
}

// The size of the record a job of the type takes in the saved game, by the type's case of SaveActionMan (PS2's:
// there the actors are kept by their numbers, here by their names)
// FUNCTION: GAME 0x52b4a0
int C_entity::GetActionSize(uint type)
{
    int size = 0;
    switch (type)
    {
    case AIACTION_MOVE:
        size += 0x1c;
        break;
    case AIACTION_FOLLOW:
        size += 0x2c;
        break;
    case AIACTION_UNKNOWN_3:
        size += 0x20;
        break;
    case AIACTION_TURNTO:
        size += 0x20;
        break;
    case AIACTION_FIRE:
        size += 0x28;
        break;
    case AIACTION_UNKNOWN_7:
        size += 0x20;
        break;
    case AIACTION_FOLLOWLINK:
        size += 0x4c;
        break;
    case AIACTION_BLOCKEDWAY:
        size += 8;
        break;
    case AIACTION_RUNAWAYDIST:
        size += 0x38;
        break;
    case AIACTION_SIDELOOK:
        size += 0x18;
        break;
    case AIACTION_BACKLOOK:
        size += 0x20;
        break;
    case AIACTION_UNLINK:
        size += 4;
        break;
    case AIACTION_RUNCLOSERTO:
        size += 0x3c;
        break;
    case AIACTION_UNKNOWN_11:
        size += 0xc;
        break;
    case AIACTION_FREEZE:
        size += 4;
        break;
    case AIACTION_UNKNOWN_13:
        size += 0x20;
        break;
    case AIACTION_STEPAWAY:
        size += 0x14;
        break;
    case AIACTION_STRAFE:
        size += 0x1c;
        break;
    case AIACTION_JUMP:
        size += 4;
        break;
    case AIACTION_CORNERTAKEPOS:
        size += 0x40;
        break;
    case AIACTION_CORNERLOOK:
        size += 0x10;
        break;
    case AIACTION_CORNERCOVERFIRE:
        size += 0x10;
        break;
    case AIACTION_CORNERFIRE:
        size += 0x10;
        break;
    case AIACTION_CORNERFIGHT:
        size += 0x48;
        break;
    case AIACTION_CROUCHFIGHT:
        size += 0x40;
        break;
    case AIACTION_NORMALFIGHT:
        size += 0x50;
        break;
    case AIACTION_BARRICADEFIGHT:
        size += 0x1c;
        break;
    case AIACTION_FOLLOWINRAIL:
        size += 0x14;
        break;
    case AIACTION_SEARCH:
        size += 0x30;
        break;
    case AIACTION_KICKDRIVER:
        size += 0x24;
        break;
    case AIACTION_STRAFEHIM:
        size += 0xc;
        break;
    case AIACTION_STRAFEBEWARE:
        size += 0x30;
        break;
    }
    return size;
}

// The size of the record of the entity's jobs: the jobs', the modifiers' and the idles' counts, each one's eight
// header numbers and its params (the PC adds a count more than SaveActionMan writes)
// FUNCTION: GAME 0x52b600
int C_entity::GetActionManSize()
{
    int size = 4;
    uint i;
    for (i = 0; i < action_manager.jobs.size(); i++)
        size += GetActionSize(action_manager.jobs[i]->type) + 0x20;
    size += 4;
    for (i = 0; i < action_manager.modifiers.size(); i++)
        size += GetActionSize(action_manager.modifiers[i]->type) + 0x20;
    size += 4;
    for (i = 0; i < action_manager.idles.size(); i++)
        size += GetActionSize(action_manager.idles[i]->type) + 0x20;
    return size + 4;
}

// The entity's jobs for the saved game: for the jobs, the modifiers and the idles in turn, their count, then each one's
// eight header numbers and its params by the job's type (an actor by its name, or by its number). Some actors a job
// refers to are looked up again in Load, the corners by their place in the segments.
// FUNCTION: GAME 0x52b6c0
bool C_entity::SaveActionMan(void **buf)
{
    for (uint pass = 0; pass < 3; pass++)
    {
        uint n;
        switch (pass)
        {
        case 0:
            n = action_manager.jobs.size();
            break;
        case 1:
            n = action_manager.modifiers.size();
            break;
        case 2:
            n = action_manager.idles.size();
            break;
        }
        MemWrite(buf, &n, 1, 4);
        for (uint i = 0; i < n; i++)
        {
            ai_action *a;
            char name[AIACTION_NAME_LEN];
            switch (pass)
            {
            case 0:
                a = action_manager.jobs[i];
                break;
            case 1:
                a = action_manager.modifiers[i];
                break;
            case 2:
                a = action_manager.idles[i];
                break;
            }
            MemWrite(buf, &a->type, 1, 4);
            MemWrite(buf, &a->uid, 1, 4);
            MemWrite(buf, &a->unknown_8, 1, 4);
            MemWrite(buf, &a->parent_id, 1, 4);
            MemWrite(buf, &a->unknown_10, 1, 4);
            MemWrite(buf, &a->params_size, 1, 4);
            MemWrite(buf, &a->unknown_18, 1, 4);
            MemWrite(buf, &a->unknown_1c, 1, 4);
            switch (a->type)
            {
            case AIACTION_MOVE:
            {
                ai_move_params *p = (ai_move_params *)a->params;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->mode, 1, 4);
                MemWrite(buf, &p->unknown_10, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->dist, 1, 4);
                break;
            }
            case AIACTION_FOLLOW:
            {
                ai_follow_params *p = (ai_follow_params *)a->params;
                sprintf(name, p->target->frame->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->dist, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->mode, 1, 4);
                break;
            }
            case AIACTION_UNKNOWN_3:
            {
                ai_unknown3_params *p = (ai_unknown3_params *)a->params;
                sprintf(name, p->actor->frame->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                break;
            }
            case AIACTION_TURNTO:
            {
                ai_turnto_params *p = (ai_turnto_params *)a->params;
                sprintf(name, p->target->frame->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                break;
            }
            case AIACTION_FIRE:
            {
                ai_fire_params *p = (ai_fire_params *)a->params;
                sprintf(name, p->target->frame->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->dist, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                break;
            }
            case AIACTION_UNKNOWN_7:
            {
                ai_unknown7_params *p = (ai_unknown7_params *)a->params;
                sprintf(name, p->door->frame->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                break;
            }
            case AIACTION_FOLLOWLINK:
            {
                ai_followlink_params *p = (ai_followlink_params *)a->params;
                sprintf(name, p->human->frame->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                if (p->rail)
                    sprintf(name, p->rail->frame->GetName());
                else
                    sprintf(name, "<none>");
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->unknown_8, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->dist_sq, 1, 4);
                break;
            }
            case AIACTION_BLOCKEDWAY:
            {
                ai_blockedway_params *p = (ai_blockedway_params *)a->params;
                MemWrite(buf, &p->until, 1, 4);
                MemWrite(buf, &p->unknown_4, 1, 4);
                break;
            }
            case AIACTION_RUNAWAYDIST:
            {
                ai_runawaydist_params *p = (ai_runawaydist_params *)a->params;
                sprintf(name, p->actor->frame->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->dist, 1, 4);
                MemWrite(buf, &p->unknown_8, 1, 4);
                MemWrite(buf, &p->unknown_c, 1, 4);
                MemWrite(buf, &p->unknown_10, 1, 4);
                MemWrite(buf, &p->unknown_14, 1, 4);
                MemWrite(buf, &p->timer, 1, 4);
                break;
            }
            case AIACTION_SIDELOOK:
            {
                ai_sidelook_params *p = (ai_sidelook_params *)a->params;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->unknown_c, 1, 4);
                MemWrite(buf, &p->duration, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                break;
            }
            case AIACTION_BACKLOOK:
            {
                ai_backlook_params *p = (ai_backlook_params *)a->params;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->dir, 1, sizeof(S_vector));
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->duration, 1, 4);
                break;
            }
            case AIACTION_UNLINK:
            {
                ai_unlink_params *p = (ai_unlink_params *)a->params;
                MemWrite(buf, &p->unknown_0, 1, 4);
                break;
            }
            case AIACTION_RUNCLOSERTO:
            {
                ai_runcloserto_params *p = (ai_runcloserto_params *)a->params;
                sprintf(name, p->actor->frame->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->unknown_10, 1, 4);
                MemWrite(buf, &p->unknown_14, 1, 4);
                MemWrite(buf, &p->unknown_18, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                break;
            }
            case AIACTION_UNKNOWN_11:
            {
                ai_unknown11_params *p = (ai_unknown11_params *)a->params;
                MemWrite(buf, &p->unknown_0, 1, 4);
                MemWrite(buf, &p->unknown_4, 1, 4);
                MemWrite(buf, &p->unknown_8, 1, 4);
                break;
            }
            case AIACTION_FREEZE:
            {
                ai_freeze_params *p = (ai_freeze_params *)a->params;
                MemWrite(buf, &p->unknown_0, 1, 4);
                break;
            }
            case AIACTION_UNKNOWN_13:
            {
                // UNKNOWN_7's code: the original's table sends both to one copy (written in the cases' order)
                ai_unknown13_params *p = (ai_unknown13_params *)a->params;
                sprintf(name, p->door->frame->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                break;
            }
            case AIACTION_STEPAWAY:
            {
                ai_stepaway_params *p = (ai_stepaway_params *)a->params;
                int number = p->actor->number;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_STRAFE:
            {
                ai_strafe_params *p = (ai_strafe_params *)a->params;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->radius_sq, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->time, 1, 4);
                MemWrite(buf, &p->duration, 1, 4);
                break;
            }
            case AIACTION_JUMP:
            {
                ai_jump_params *p = (ai_jump_params *)a->params;
                MemWrite(buf, &p->flags, 1, 4);
                break;
            }
            case AIACTION_CORNERTAKEPOS:
            {
                ai_cornertakepos_params *p = (ai_cornertakepos_params *)a->params;
                uint id, seg_index, special_index;
                for (seg_index = 0; seg_index < AIManager.segments.NumSegments(); seg_index++)
                {
                    check_seg *seg = AIManager.segments.GetSegment(seg_index);
                    for (special_index = 0; special_index < seg->NumSpecials(); special_index++)
                    {
                        void *data;
                        seg->GetSpecial(special_index, &id, &data);
                        if (id == 2 && data == (void *)p->info.corner)
                            goto corner_found;
                    }
                }
                seg_index = special_index = -1;
            corner_found:
                id = ((C_actor *)p->target)->number;
                MemWrite(buf, &seg_index, 1, 4);
                MemWrite(buf, &special_index, 1, 4);
                MemWrite(buf, &p->info.pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->info.unknown_c, 1, sizeof(S_vector));
                MemWrite(buf, &p->info.side, 1, 4);
                MemWrite(buf, &p->info.distance, 1, 4);
                MemWrite(buf, &p->target_pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->time, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &id, 1, 4);
                break;
            }
            case AIACTION_CORNERLOOK:
            {
                ai_corner_params *p = (ai_corner_params *)a->params;
                int number = p->target->number;
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->view, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_CORNERCOVERFIRE:
            {
                ai_corner_params *p = (ai_corner_params *)a->params;
                int number = p->target->number;
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->view, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_CORNERFIRE:
            {
                ai_corner_params *p = (ai_corner_params *)a->params;
                int number = p->target->number;
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->view, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_CORNERFIGHT:
            {
                ai_cornerfight_params *p = (ai_cornerfight_params *)a->params;
                uint id, seg_index, special_index;
                for (seg_index = 0; seg_index < AIManager.segments.NumSegments(); seg_index++)
                {
                    check_seg *seg = AIManager.segments.GetSegment(seg_index);
                    for (special_index = 0; special_index < seg->NumSpecials(); special_index++)
                    {
                        void *data;
                        seg->GetSpecial(special_index, &id, &data);
                        if (id == 2 && data == (void *)p->info.corner)
                            goto fight_corner_found;
                    }
                }
                seg_index = special_index = -1;
            fight_corner_found:
                id = p->unknown_40->number;
                MemWrite(buf, &seg_index, 1, 4);
                MemWrite(buf, &special_index, 1, 4);
                MemWrite(buf, &p->info.pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->info.unknown_c, 1, sizeof(S_vector));
                MemWrite(buf, &p->info.side, 1, 4);
                MemWrite(buf, &p->info.distance, 1, 4);
                MemWrite(buf, &p->unknown_24, 1, 4);
                MemWrite(buf, &p->unknown_28, 1, 4);
                MemWrite(buf, &p->unknown_2c, 1, 4);
                MemWrite(buf, &p->unknown_30, 1, 4);
                MemWrite(buf, &p->unknown_34, 1, 4);
                MemWrite(buf, &p->unknown_38, 1, 4);
                MemWrite(buf, &p->unknown_3c, 1, 4);
                MemWrite(buf, &id, 1, 4);
                break;
            }
            case AIACTION_CROUCHFIGHT:
            {
                ai_crouchfight_params *p = (ai_crouchfight_params *)a->params;
                int number = p->unknown_38->number;
                MemWrite(buf, &p->unknown_0, 1, sizeof(S_vector));
                MemWrite(buf, &p->unknown_c, 1, sizeof(S_vector));
                MemWrite(buf, &p->unknown_18, 1, 4);
                MemWrite(buf, &p->unknown_1c, 1, 4);
                MemWrite(buf, &p->unknown_20, 1, 4);
                MemWrite(buf, &p->unknown_24, 1, 4);
                MemWrite(buf, &p->unknown_28, 1, 4);
                MemWrite(buf, &p->unknown_28, 1, 4);
                MemWrite(buf, &p->unknown_2c, 1, 4);
                MemWrite(buf, &p->unknown_30, 1, 4);
                MemWrite(buf, &p->unknown_34, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_NORMALFIGHT:
            {
                ai_normal_fight_params *p = (ai_normal_fight_params *)a->params;
                int number = p->target->number;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->pos_c, 1, sizeof(S_vector));
                MemWrite(buf, &p->dir_18, 1, sizeof(S_vector));
                MemWrite(buf, &p->path_range, 1, 4);
                MemWrite(buf, &p->path_time, 1, 4);
                MemWrite(buf, &p->level_2c, 1, 4);
                MemWrite(buf, &p->sense_time, 1, 4);
                MemWrite(buf, &p->turn_time, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->wayfind_arg, 1, 4);
                MemWrite(buf, &p->path_mode, 1, 4);
                MemWrite(buf, &p->unknown_44, 1, 4);
                MemWrite(buf, &p->unknown_48, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_BARRICADEFIGHT:
            {
                ai_barricadefight_params *p = (ai_barricadefight_params *)a->params;
                int number = p->target->number;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->unknown_c, 1, 4);
                MemWrite(buf, &p->radius, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_FOLLOWINRAIL:
            {
                ai_followinrail_params *p = (ai_followinrail_params *)a->params;
                int number = p->human->number;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_SEARCH:
            {
                ai_search_params *p = (ai_search_params *)a->params;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->pos2, 1, sizeof(S_vector));
                MemWrite(buf, &p->unknown_18, 1, 4);
                MemWrite(buf, &p->unknown_1c, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->unknown_24, 1, 4);
                MemWrite(buf, &p->unknown_28, 1, 4);
                MemWrite(buf, &p->unknown_2c, 1, 4);
                break;
            }
            case AIACTION_KICKDRIVER:
            {
                ai_kickdriver_params *p = (ai_kickdriver_params *)a->params;
                int number = ((C_actor *)p->car)->number;
                int number2 = ((C_actor *)p->human)->number;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->unknown_c, 1, 4);
                MemWrite(buf, &p->unknown_10, 1, 4);
                MemWrite(buf, &p->unknown_14, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &number, 1, 4);
                MemWrite(buf, &number2, 1, 4);
                break;
            }
            case AIACTION_STRAFEHIM:
            {
                ai_strafehim_params *p = (ai_strafehim_params *)a->params;
                int number = p->human->number;
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->time, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_STRAFEBEWARE:
            {
                ai_strafebeware_params *p = (ai_strafebeware_params *)a->params;
                MemWrite(buf, &p->area, 1, 0x28);
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->time, 1, 4);
                break;
            }
            }
        }
    }
    return true;
}

// The entity's jobs from the record SaveActionMan wrote: each job, with the params its type has (the actors by their
// names or numbers, the corners by their place in the segments), goes to the jobs, the modifiers or the idles. A job
// whose actor or corner is gone, or of a type whose params aren't saved (MOVETOCAR, POLICEACTION and the jobs from
// HOSTILECOVERAGE to POLICECALL), is dropped, and then all of them are (the PC always returns true).
// FUNCTION: GAME 0x52c400
bool C_entity::LoadActionMan(void **buf)
{
    bool ok = true;
    for (uint pass = 0; pass < 3; pass++)
    {
        uint n;
        MemRead(buf, &n, 1, 4);
        for (uint i = 0; i < n; i++)
        {
            ai_action *a = new ai_action;
            char name[AIACTION_NAME_LEN];
            MemRead(buf, &a->type, 1, 4);
            MemRead(buf, &a->uid, 1, 4);
            MemRead(buf, &a->unknown_8, 1, 4);
            MemRead(buf, &a->parent_id, 1, 4);
            MemRead(buf, &a->unknown_10, 1, 4);
            MemRead(buf, &a->params_size, 1, 4);
            MemRead(buf, &a->unknown_18, 1, 4);
            MemRead(buf, &a->unknown_1c, 1, 4);
            switch (a->type)
            {
            case AIACTION_MOVE:
            {
                ai_move_params *p = new ai_move_params;
                memset(p, 0, sizeof(ai_move_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->mode, 1, 4);
                MemRead(buf, &p->unknown_10, 1, 4);
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->dist, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_FOLLOW:
            {
                ai_follow_params *p = new ai_follow_params;
                memset(p, 0, sizeof(ai_follow_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                MemRead(buf, &p->dist, 1, 4);
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->mode, 1, 4);
                p->target = (C_human *)act_mission->FindActorByName(name);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_UNKNOWN_3:
            {
                // 3, 7 and 0x13 get 4 bytes as TURNTO does (the original's allocation), the actor found by its name
                ai_turnto_params *p = new ai_turnto_params;
                memset(p, 0, sizeof(ai_turnto_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                p->target = act_mission->FindActorByName(name);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_TURNTO:
            {
                ai_turnto_params *p = new ai_turnto_params;
                memset(p, 0, sizeof(ai_turnto_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                p->target = act_mission->FindActorByName(name);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_FIRE:
            {
                ai_fire_params *p = new ai_fire_params;
                memset(p, 0, sizeof(ai_fire_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                MemRead(buf, &p->dist, 1, 4);
                MemRead(buf, &p->flags, 1, 4);
                p->target = (C_human *)act_mission->FindActorByName(name);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_UNKNOWN_7:
            {
                ai_turnto_params *p = new ai_turnto_params;
                memset(p, 0, sizeof(ai_turnto_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                p->target = act_mission->FindActorByName(name);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_FOLLOWLINK:
            {
                ai_followlink_params *p = new ai_followlink_params;
                memset(p, 0, sizeof(ai_followlink_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                p->human = (C_human *)act_mission->FindActorByName(name);
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                p->rail = (C_railway *)act_mission->FindActorByName(name);
                MemRead(buf, &p->unknown_8, 1, 4);
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->dist_sq, 1, 4);
                a->params = p;
                if (!p->human)
                    ok = false;
                break;
            }
            case AIACTION_BLOCKEDWAY:
            {
                ai_blockedway_params *p = new ai_blockedway_params;
                memset(p, 0, sizeof(ai_blockedway_params));
                MemRead(buf, &p->until, 1, 4);
                MemRead(buf, &p->unknown_4, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_RUNAWAYDIST:
            {
                ai_runawaydist_params *p = new ai_runawaydist_params;
                memset(p, 0, sizeof(ai_runawaydist_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                MemRead(buf, &p->dist, 1, 4);
                MemRead(buf, &p->unknown_8, 1, 4);
                MemRead(buf, &p->unknown_c, 1, 4);
                MemRead(buf, &p->unknown_10, 1, 4);
                MemRead(buf, &p->unknown_14, 1, 4);
                MemRead(buf, &p->timer, 1, 4);
                p->actor = act_mission->FindActorByName(name);
                a->params = p;
                if (!p->actor)
                    ok = false;
                break;
            }
            case AIACTION_SIDELOOK:
            {
                ai_sidelook_params *p = new ai_sidelook_params;
                memset(p, 0, sizeof(ai_sidelook_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->unknown_c, 1, 4);
                MemRead(buf, &p->duration, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_BACKLOOK:
            {
                ai_backlook_params *p = new ai_backlook_params;
                memset(p, 0, sizeof(ai_backlook_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->dir, 1, sizeof(S_vector));
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &p->duration, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_UNLINK:
            {
                ai_unlink_params *p = new ai_unlink_params;
                memset(p, 0, sizeof(ai_unlink_params));
                MemRead(buf, &p->unknown_0, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_RUNCLOSERTO:
            {
                ai_runcloserto_params *p = new ai_runcloserto_params;
                memset(p, 0, sizeof(ai_runcloserto_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->unknown_10, 1, 4);
                MemRead(buf, &p->unknown_14, 1, 4);
                MemRead(buf, &p->unknown_18, 1, 4);
                MemRead(buf, &p->flags, 1, 4);
                p->actor = act_mission->FindActorByName(name);
                a->params = p;
                if (!p->actor)
                    ok = false;
                break;
            }
            case AIACTION_UNKNOWN_11:
            {
                ai_unknown11_params *p = new ai_unknown11_params;
                memset(p, 0, sizeof(ai_unknown11_params));
                MemRead(buf, &p->unknown_0, 1, 4);
                MemRead(buf, &p->unknown_4, 1, 4);
                MemRead(buf, &p->unknown_8, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_FREEZE:
            {
                ai_freeze_params *p = new ai_freeze_params;
                memset(p, 0, sizeof(ai_freeze_params));
                MemRead(buf, &p->unknown_0, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_UNKNOWN_13:
            {
                // UNKNOWN_7's code: the original's table sends both to one copy (written in the cases' order)
                ai_turnto_params *p = new ai_turnto_params;
                memset(p, 0, sizeof(ai_turnto_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                p->target = act_mission->FindActorByName(name);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_STEPAWAY:
            {
                ai_stepaway_params *p = new ai_stepaway_params;
                memset(p, 0, sizeof(ai_stepaway_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->state, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->actor = act_mission->GetGame()->GetActorFromGUID(number);
                a->params = p;
                if (!p->actor)
                    ok = false;
                break;
            }
            case AIACTION_STRAFE:
            {
                ai_strafe_params *p = new ai_strafe_params;
                memset(p, 0, sizeof(ai_strafe_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->radius_sq, 1, 4);
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->time, 1, 4);
                MemRead(buf, &p->duration, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_JUMP:
            {
                ai_jump_params *p = new ai_jump_params;
                memset(p, 0, sizeof(ai_jump_params));
                MemRead(buf, &p->flags, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_CORNERTAKEPOS:
            {
                ai_cornertakepos_params *p = new ai_cornertakepos_params;
                memset(p, 0, sizeof(ai_cornertakepos_params));
                uint seg_index, special_index;
                MemRead(buf, &seg_index, 1, 4);
                MemRead(buf, &special_index, 1, 4);
                p->info.corner = 0;
                uint id = -1;
                void *data;
                if (seg_index != -1 && special_index != -1)
                {
                    check_seg *seg = AIManager.segments.GetSegment(seg_index);
                    if (seg)
                        seg->GetSpecial(special_index, &id, &data);
                }
                if (id == 2)
                    p->info.corner = (ai_seg_corner *) (int)data;
                MemRead(buf, &p->info.pos, 1, sizeof(S_vector));
                MemRead(buf, &p->info.unknown_c, 1, sizeof(S_vector));
                MemRead(buf, &p->info.side, 1, 4);
                MemRead(buf, &p->info.distance, 1, 4);
                MemRead(buf, &p->target_pos, 1, sizeof(S_vector));
                MemRead(buf, &p->time, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &id, 1, 4);
                p->target = (C_actor *) (int)act_mission->GetGame()->GetActorFromGUID(id);
                a->params = p;
                if (!p->info.corner)
                    ok = false;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_CORNERLOOK:
            {
                ai_corner_params *p = new ai_corner_params;
                memset(p, 0, sizeof(ai_corner_params));
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &p->view, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->target = act_mission->GetGame()->GetActorFromGUID(number);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_CORNERCOVERFIRE:
            {
                ai_corner_params *p = new ai_corner_params;
                memset(p, 0, sizeof(ai_corner_params));
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &p->view, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->target = act_mission->GetGame()->GetActorFromGUID(number);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_CORNERFIRE:
            {
                ai_corner_params *p = new ai_corner_params;
                memset(p, 0, sizeof(ai_corner_params));
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &p->view, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->target = act_mission->GetGame()->GetActorFromGUID(number);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_CORNERFIGHT:
            {
                ai_cornerfight_params *p = new ai_cornerfight_params;
                memset(p, 0, sizeof(ai_cornerfight_params));
                uint seg_index, special_index;
                MemRead(buf, &seg_index, 1, 4);
                MemRead(buf, &special_index, 1, 4);
                p->info.corner = 0;
                uint id = -1;
                void *data;
                if (seg_index != -1 && special_index != -1)
                {
                    check_seg *seg = AIManager.segments.GetSegment(seg_index);
                    if (seg)
                        seg->GetSpecial(special_index, &id, &data);
                }
                if (id == 2)
                    p->info.corner = (ai_seg_corner *) (int)data;
                MemRead(buf, &p->info.pos, 1, sizeof(S_vector));
                MemRead(buf, &p->info.unknown_c, 1, sizeof(S_vector));
                MemRead(buf, &p->info.side, 1, 4);
                MemRead(buf, &p->info.distance, 1, 4);
                MemRead(buf, &p->unknown_24, 1, 4);
                MemRead(buf, &p->unknown_28, 1, 4);
                MemRead(buf, &p->unknown_2c, 1, 4);
                MemRead(buf, &p->unknown_30, 1, 4);
                MemRead(buf, &p->unknown_34, 1, 4);
                MemRead(buf, &p->unknown_38, 1, 4);
                MemRead(buf, &p->unknown_3c, 1, 4);
                MemRead(buf, &id, 1, 4);
                p->unknown_40 = (C_human *)act_mission->GetGame()->GetActorFromGUID(id);
                p->unknown_44 = logs.GetLog(p->unknown_40);
                a->params = p;
                if (!p->info.corner)
                    ok = false;
                if (!p->unknown_40)
                    ok = false;
                break;
            }
            case AIACTION_CROUCHFIGHT:
            {
                ai_crouchfight_params *p = new ai_crouchfight_params;
                memset(p, 0, sizeof(ai_crouchfight_params));
                MemRead(buf, &p->unknown_0, 1, sizeof(S_vector));
                MemRead(buf, &p->unknown_c, 1, sizeof(S_vector));
                MemRead(buf, &p->unknown_18, 1, 4);
                MemRead(buf, &p->unknown_1c, 1, 4);
                MemRead(buf, &p->unknown_20, 1, 4);
                MemRead(buf, &p->unknown_24, 1, 4);
                MemRead(buf, &p->unknown_28, 1, 4);
                MemRead(buf, &p->unknown_28, 1, 4);
                MemRead(buf, &p->unknown_2c, 1, 4);
                MemRead(buf, &p->unknown_30, 1, 4);
                MemRead(buf, &p->unknown_34, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->unknown_38 = (C_human *)act_mission->GetGame()->GetActorFromGUID(number);
                p->unknown_3c = p->unknown_38->frame->FindChildFrame("Back2", ENUMF_ALL);
                a->params = p;
                if (!p->unknown_38)
                    ok = false;
                if (!p->unknown_3c)
                    ok = false;
                break;
            }
            case AIACTION_NORMALFIGHT:
            {
                ai_normal_fight_params *p = new ai_normal_fight_params;
                memset(p, 0, sizeof(ai_normal_fight_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->pos_c, 1, sizeof(S_vector));
                MemRead(buf, &p->dir_18, 1, sizeof(S_vector));
                MemRead(buf, &p->path_range, 1, 4);
                MemRead(buf, &p->path_time, 1, 4);
                MemRead(buf, &p->level_2c, 1, 4);
                MemRead(buf, &p->sense_time, 1, 4);
                MemRead(buf, &p->turn_time, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &p->wayfind_arg, 1, 4);
                MemRead(buf, &p->path_mode, 1, 4);
                MemRead(buf, &p->unknown_44, 1, 4);
                MemRead(buf, &p->unknown_48, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->target = act_mission->GetGame()->GetActorFromGUID(number);
                p->aim_frame = p->target->frame->FindChildFrame("Back2", ENUMF_ALL);
                a->params = p;
                if (!p->target)
                    ok = false;
                if (!p->aim_frame)
                    ok = false;
                break;
            }
            case AIACTION_BARRICADEFIGHT:
            {
                ai_barricadefight_params *p = new ai_barricadefight_params;
                memset(p, 0, sizeof(ai_barricadefight_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->unknown_c, 1, 4);
                MemRead(buf, &p->radius, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->target = (C_human *)act_mission->GetGame()->GetActorFromGUID(number);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_FOLLOWINRAIL:
            {
                ai_followinrail_params *p = new ai_followinrail_params;
                memset(p, 0, sizeof(ai_followinrail_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->state, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->human = (C_human *)act_mission->GetGame()->GetActorFromGUID(number);
                a->params = p;
                if (!p->human)
                    ok = false;
                break;
            }
            case AIACTION_SEARCH:
            {
                ai_search_params *p = new ai_search_params;
                memset(p, 0, sizeof(ai_search_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->pos2, 1, sizeof(S_vector));
                MemRead(buf, &p->unknown_18, 1, 4);
                MemRead(buf, &p->unknown_1c, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &p->unknown_24, 1, 4);
                MemRead(buf, &p->unknown_28, 1, 4);
                MemRead(buf, &p->unknown_2c, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_KICKDRIVER:
            {
                ai_kickdriver_params *p = new ai_kickdriver_params;
                memset(p, 0, sizeof(ai_kickdriver_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->unknown_c, 1, 4);
                MemRead(buf, &p->unknown_10, 1, 4);
                MemRead(buf, &p->unknown_14, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                int number, number2;
                MemRead(buf, &number, 1, 4);
                MemRead(buf, &number2, 1, 4);
                p->car = (C_car *) (int)act_mission->GetGame()->GetActorFromGUID(number);
                p->human = (C_human *) (int)act_mission->GetGame()->GetActorFromGUID(number2);
                a->params = p;
                if (!p->car)
                    ok = false;
                if (!p->human)
                    ok = false;
                break;
            }
            case AIACTION_STRAFEHIM:
            {
                ai_strafehim_params *p = new ai_strafehim_params;
                memset(p, 0, sizeof(ai_strafehim_params));
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->time, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->human = (C_human *)act_mission->GetGame()->GetActorFromGUID(number);
                a->params = p;
                if (!p->human)
                    ok = false;
                break;
            }
            case AIACTION_STRAFEBEWARE:
            {
                ai_strafebeware_params *p = new ai_strafebeware_params;
                memset(p, 0, sizeof(ai_strafebeware_params));
                MemRead(buf, &p->area, 1, 0x28);
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->time, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_UNKNOWN_2:
            case AIACTION_UNKNOWN_4:
            case AIACTION_UNKNOWN_E:
            case AIACTION_UNKNOWN_F:
                break;
            default:
                ok = false;
                break;
            }
            if (!ok)
                continue;
            switch (pass)
            {
            case 0:
                action_manager.jobs.push_back(a);
                break;
            case 1:
                action_manager.modifiers.push_back(a);
                break;
            case 2:
                action_manager.idles.push_back(a);
                break;
            }
        }
    }
    if (!ok)
        action_manager.Clear(false);
    return true;
}

// C_human's size, then the rest added in groups (the original's order of calls)
// FUNCTION: GAME 0x52db20
int C_entity::SaveGameGetSize()
{
    int size = C_human::SaveGameGetSize();
    size += C_program::SaveGameGetSize() + GetSensorsSize() + GetVisLogsSize() + sizeof(int);
    size += GetActionManSize() + GetStateSize() + GetLogsSize();
    size += GetCharacterSize();
    return size;
}

// C_human's, C_program's, the version, then the parts
// FUNCTION: GAME 0x52db80
bool C_entity::SaveGameSave(void **buf)
{
    int version = ENTITY_SAVEGAME_VERSION;
    if (!C_human::SaveGameSave(buf))
        return false;
    if (!C_program::SaveGameSave(buf))
        return false;
    MemWrite(buf, &version, 1, sizeof(version));
    if (!SaveVisLogs(buf))
        return false;
    if (!SaveSensors(buf))
        return false;
    if (!SaveLogs(buf))
        return false;
    if (!SaveCharacter(buf))
        return false;
    if (!SaveState(buf))
        return false;
    return SaveActionMan(buf) ? true : false;
}

// FUNCTION: GAME 0x52dc40
bool C_entity::SaveGameLoad(void **buf)
{
    int version;
    if (!C_human::SaveGameLoad(buf))
        return false;
    if (!C_program::SaveGameLoad(buf))
        return false;
    MemRead(buf, &version, 1, sizeof(version));
    if (version != ENTITY_SAVEGAME_VERSION)
        return false;
    if (!LoadVisLogs(buf))
        return false;
    if (!LoadSensors(buf))
        return false;
    if (!LoadLogs(buf))
        return false;
    if (!LoadCharacter(buf))
        return false;
    if (!LoadState(buf))
        return false;
    return LoadActionMan(buf) ? true : false;
}

// Whether the actor is in the entity's line of fire, and where the entity stands and shoots if it is (PS2 name)
// FUNCTION: GAME 0x52dd00
bool C_entity::isInEntityFireArea(C_entity *entity, C_actor *act, ai_fire_area *area)
{
    S_vector diff = frame->GetWorldPos() - entity->frame->GetWorldPos();
    S_vector dir = diff;
    float len = diff.Magnitude() + 0.00001f;
    if (!(len > area->range)) {
        dir /= len;
        S_vector to_act = act->frame->GetWorldPos() - entity->frame->GetWorldPos();
        S_vector to_dir = to_act;
        to_dir.Normalize();
        float dot = to_dir.Dot(dir);
        if (len < 10.0f) {
            if (area->cos_far > 0.86f)
                area->cos_far = 0.86f;
            if (area->cos_near > 0.94f)
                area->cos_near = 0.94f;
        }
        if (dot > area->cos_far) {
            area->pos = entity->frame->GetWorldPos();
            area->dir = to_dir;
            area->cos_dot = dot;
            return true;
        }
    }
    return false;
}

// Whether the player's weapon aims at the entity: where he stands and shoots if it does (PS2 name)
// FUNCTION: GAME 0x52e060
bool C_entity::isInPlayerFireArea(C_player *player, ai_fire_area *area)
{
    if (player->weapon_model) {
        S_vector diff = frame->GetWorldPos() - player->frame->GetWorldPos();
        S_vector dir = diff;
        float len = diff.Magnitude() + 0.00001f;
        if (!(len > area->range)) {
            dir /= len;
            // The way the player faces along the ground, tilted as the weapon is
            S_vector shot_dir = player->frame->GetWorldDir();
            shot_dir.y = player->weapon_model->GetWorldDir().y;
            shot_dir.Normalize();
            float dot = shot_dir.Dot(dir);
            if (len < 10.0f) {
                if (area->cos_far > 0.86f)
                    area->cos_far = 0.86f;
                if (area->cos_near > 0.94f)
                    area->cos_near = 0.94f;
            }
            if (dot > area->cos_far) {
                area->pos = player->frame->GetWorldPos();
                area->dir = shot_dir;
                area->cos_dot = dot;
                return true;
            }
        }
    }
    return false;
}

// FUNCTION: GAME 0x52e590
void C_entity::GetFireMetrics(ai_fire_area *area)
{
    area->range = WeaponGetMaxRange();
    if (area->range < 4.0f) {
        area->cos_far = 0.0f;
        area->cos_near = 0.0f;
        return;
    }
    area->cos_far = (float)cos(WeaponGetRozptyl() * 0.00025464790f + 0.17f);
    area->cos_near = (float)cos(WeaponGetRozptyl() * 0.00050929579f + 0.17f);
}

// FUNCTION: GAME 0x52e5f0
void C_entity::GetPlayerFireMetrics(C_player *player, ai_fire_area *area)
{
    if (!player->inventory.GetWeaponInRightHand()) {
        area->range = 1.5f;
        area->cos_far = 0.0f;
        area->cos_near = 0.0f;
        return;
    }
    area->range = player->inventory.GetWeaponInRightHand()->range;
    if (area->range < 4.0f) {
        area->cos_far = 0.0f;
        area->cos_near = 0.0f;
        return;
    }
    area->cos_far = (float)cos(player->inventory.GetWeaponInRightHand()->accuracy * 0.00025464790f + 0.17f);
    area->cos_near = (float)cos(player->inventory.GetWeaponInRightHand()->accuracy * 0.00050929579f + 0.17f);
}

// Whom the entity's base job is aimed at, NULL for none (PS2 name)
// FUNCTION: GAME 0x52e690
C_actor *C_entity::GetTarget()
{
    ai_action *job = action_manager.GetBaseJob();
    if (!job)
        return NULL;
    switch (job->type) {
    case AIACTION_NORMALFIGHT:
        return (C_actor *)((ai_normal_fight_params *)job->params)->target;
    case AIACTION_CROUCHFIGHT:
        return (C_actor *)((ai_crouchfight_params *)job->params)->unknown_38;
    case AIACTION_CORNERFIGHT:
        return (C_actor *)((ai_cornerfight_params *)job->params)->unknown_40;
    case AIACTION_FIRE:
        return (C_actor *)((ai_fire_params *)job->params)->target;
    default:
        if (action_manager.hasAction(AIACTION_FIRE, &job, false))
            return (C_actor *)((ai_fire_params *)job->params)->target;
        return NULL;
    }
}

// Looks for a shooter whose shots may hit the entity from the side, and has the entity step out of the line of fire
// (PS2 name): one look at the logs every half a second
// FUNCTION: GAME 0x52e740
void C_entity::BewareCrossFire(uint time)
{
    if (car)
        return;
    if (!alive)
        return;
    if (action_state != HUMAN_ACTION_STAND && action_state != HUMAN_ACTION_WALK && action_state != HUMAN_ACTION_CAR)
        return;
    if (anim_machine.ext_on && anim_machine.unknown_10c)
        return;
    if (unknown_f60 > time)
        return;
    unknown_f60 = time + 500;
    if (action_manager.hasAction(AIACTION_STRAFEBEWARE, NULL, true))
        return;
    ai_state_flags &= ~AISTATEF_UNKNOWN_10;
    for (uint i = 0; i < logs.logs.size(); i++) {
        ai_character_log *log = &logs.logs[i];
        if (!log->contact_time)
            continue;
        uint seen = log->armed_time;
        uint shot = log->shot_time;
        int type = log->character->type;
        if (type == ACTOR_PLAYER || type == ACTOR_ENTITY) {
            if (((C_human *)log->character)->strike_time > shot)
                shot = ((C_human *)log->character)->strike_time;
            if (((C_human *)log->character)->aimed)
                seen = time;
        }
        bool recent = false;
        if ((ai_state_flags & AISTATEF_UNKNOWN_20) && time - seen < 2000)
            recent = true;
        if (time - shot >= 500 && !recent)
            continue;
        switch (type) {
        case ACTOR_ENTITY: {
            if (log->relation == LOGREL_ENEMY)
                continue;
            C_actor *target = ((C_entity *)log->character)->GetTarget();
            if (!target)
                continue;
            C_entity *other = (C_entity *)log->character;
            if (GetTarget() == other)
                continue;
            other->GetFireMetrics(&fire_area);
            if (!isInEntityFireArea((C_entity *)log->character, target, &fire_area))
                continue;
            ai_state_flags = (ai_state_flags & ~AISTATEF_UNKNOWN_20) | AISTATEF_UNKNOWN_10;
            if (!(fire_area.cos_dot > fire_area.cos_near))
                return;
            ai_action *base = action_manager.GetBaseJob();
            ai_action *job = action_manager.NewStrafeBeware(&fire_area, 0, 0);
            if (base)
                action_manager.DeriveJob(job);
            else
                action_manager.AddJob(job);
            return;
        }
        case ACTOR_PLAYER: {
            if (GetTarget() == log->character)
                continue;
            GetPlayerFireMetrics((C_player *)log->character, &fire_area);
            if (!isInPlayerFireArea((C_player *)log->character, &fire_area))
                continue;
            ai_state_flags = (ai_state_flags & ~AISTATEF_UNKNOWN_20) | AISTATEF_UNKNOWN_10;
            if (!(fire_area.cos_dot > fire_area.cos_near))
                return;
            ai_action *base = action_manager.GetBaseJob();
            ai_action *job = action_manager.NewStrafeBeware(&fire_area, 0, 0);
            if (base)
                action_manager.DeriveJob(job);
            else
                action_manager.AddJob(job);
            return;
        }
        }
    }
}

// Whether a shot was heard lately: the shot's time plus the second parameter past the first (PS2 name)
// FUNCTION: GAME 0x52e9d0
bool C_entity::isHearedShooting(uint unknown, uint unknown2)
{
    for (uint i = 0; i < SENSE_NUM_CONTACTS; i++) {
        if (sensors.sound[i].id == ARENA_SOUND_SHOT && sensors.sound[i].time + unknown2 > unknown)
            return true;
    }
    return false;
}

// Sets up the ways of fighting for the owner (PS2 name)
// FUNCTION: GAME 0x52ea10
void ai_fight_modes::Init(void *owner)
{
    this->owner = (C_entity *)owner;
    Invalidate();
    for (uint i = 0; i < 6; i++) {
        ai_fight_mode *mode = &modes[i];
        mode->last_time = 0;
        mode->preffer_time = 0;
        mode->preffer = 0;
        mode->finish_requested = false;
        mode->score = 0;
        mode->hit_stat = 0;
        mode->priority = 1.0f;
        switch (i) {
        case 0:
            mode->corner_info = NULL;
            mode->weight[0] = 0.5f;
            mode->weight[1] = 0.1f;
            mode->weight[2] = 0.5f;
            mode->weight[3] = 0.1f;
            mode->hit_weight = -0.5f;
            break;
        case 1:
            mode->corner_info = NULL;
            mode->weight[0] = 0.35f;
            mode->weight[1] = 0.35f;
            mode->weight[2] = 0.5f;
            mode->weight[3] = 0.75f;
            mode->hit_weight = -0.5f;
            break;
        case 2:
            mode->corner_info = (ai_corner_hide_info *)operator new(sizeof(ai_corner_hide_info));
            mode->weight[0] = 0.4f;
            mode->weight[1] = 0.9f;
            mode->weight[2] = 0.9f;
            mode->weight[3] = 1.0f;
            mode->hit_weight = -0.45f;
            break;
        case 3:
            mode->corner_info = NULL;
            mode->weight[0] = -0.5f;
            mode->weight[1] = -1.0f;
            mode->weight[2] = 0.5f;
            mode->weight[3] = 1.0f;
            mode->hit_weight = -0.5f;
            break;
        case 4:
            mode->corner_info = NULL;
            mode->weight[0] = 0.0f;
            mode->weight[1] = 0.0f;
            mode->weight[2] = -100.0f;
            mode->weight[3] = -1000.0f;
            mode->hit_weight = 0.0f;
            break;
        case 5:
            mode->corner_info = NULL;
            mode->weight[0] = 0.1f;
            mode->weight[1] = 0.1f;
            mode->weight[2] = 0.1f;
            mode->weight[3] = 0.0f;
            mode->hit_weight = 0.0f;
            break;
        }
    }
}

// FUNCTION: GAME 0x52eb50
void ai_fight_modes::Destroy()
{
    if (modes[FIGHTMODE_CORNER].corner_info)
        delete modes[FIGHTMODE_CORNER].corner_info;
    modes[FIGHTMODE_CORNER].corner_info = NULL;
}

// FUNCTION: GAME 0x52eb80
void ai_fight_modes::SetEnemy(C_actor *act)
{
    if (act != enemy) {
        Invalidate();
        enemy = act;
        PrefferMode(FIGHTMODE_CORNER, 5.0f);
        PrefferMode(FIGHTMODE_CROUCH, 1.5f);
    }
}

// FUNCTION: GAME 0x52ebc0
void ai_fight_modes::Invalidate()
{
    for (uint i = 0; i < FIGHTMODES; i++) {
        modes[i].hit_stat = 0.0f;
        modes[i].priority = 0.0f;
        modes[i].score = 0.0f;
    }
    enemy = NULL;
    prev_mode = FIGHTMODE_NONE;
    cycle = FIGHTMODE_NONE;
    mode = FIGHTMODE_NONE;
    next_time = 0;
}

// One mode's look each 500 ms (all six when next_time is 0): its priority by its conditions, then its score from the
// situation; the best score is the mode. The mode is indexed by cycle at every use, as PS2 does
// FUNCTION: GAME 0x52ec00
void ai_fight_modes::Tick(float *situation)
{
    float best = -1000.0f;
    uint repeat = 0;
    if (!owner->WeaponIsArmed()) {
        prev_mode = mode;
        mode = FIGHTMODE_NORMAL;
        return;
    }
    float ready = owner->WeaponGetReady();
    if (next_time == 0)
        repeat = 6;
    uint now = act_mission->game->game_time;
    for (;;) {
        if (next_time < now) {
            cycle = (cycle + 1) % FIGHTMODES;
            next_time = now + 500;
            switch (cycle) {
            case FIGHTMODE_NORMAL:
                modes[cycle].priority = 1.0f;
                break;
            case FIGHTMODE_CROUCH:
                modes[cycle].priority = ready + 1.0f;
                break;
            case FIGHTMODE_CORNER: {
                modes[cycle].priority = 0.0f;
                S_vector from = owner->frame->GetWorldPos();
                S_vector to = enemy->frame->GetWorldPos();
                if ((from - to).Square() < 16.0f) {
                    modes[cycle].priority = 0.0f;
                } else if (AIManager.wayfind.FindCORNERNEAR(from, to, modes[cycle].corner_info)) {
                    modes[cycle].priority = (10.0f - modes[cycle].corner_info->distance) * 0.1f;
                    modes[cycle].priority = (ready + 1.0f) * modes[cycle].priority;
                    if (modes[cycle].priority < 0.0f)
                        modes[cycle].priority = 0.0f;
                }
                break;
            }
            case FIGHTMODE_UNKNOWN_3:
                modes[cycle].priority = 0.0f;
                break;
            case FIGHTMODE_UNKNOWN_4:
                modes[cycle].priority = 0.0f;
                break;
            case FIGHTMODE_NONE:
                modes[cycle].priority = 0.1f;
                break;
            }
            float since = (act_mission->game->game_time - modes[cycle].last_time) / 10000.0f;
            if (since > 1.0f)
                since = 1.0f;
            else if (since < 0.0f)
                since = 0.0f;
            float fresh = 1.0f - (act_mission->game->game_time - modes[cycle].preffer_time) / 10000.0f;
            if (fresh > 1.0f)
                fresh = 1.0f;
            else if (fresh < 0.0f)
                fresh = 0.0f;
            modes[cycle].priority = (fresh * modes[cycle].preffer + 1.0f) * modes[cycle].priority;
            if (modes[cycle].priority > 0.0001f) {
                modes[cycle].score = situation[0] * modes[cycle].weight[0];
                modes[cycle].score += situation[1] * modes[cycle].weight[1];
                modes[cycle].score += situation[2] * modes[cycle].weight[2];
                modes[cycle].score += situation[3] * modes[cycle].weight[3];
                modes[cycle].score = (since * modes[cycle].priority) * modes[cycle].score;
            } else {
                modes[cycle].score = 0.0f;
            }
            modes[cycle].score = modes[cycle].score - modes[cycle].hit_stat;
            if (modes[cycle].score < 0.0f)
                modes[cycle].score = 0.0f;
        }
        if (repeat <= 0)
            break;
        repeat--;
        next_time = 0;
    }
    uint best_mode;
    for (uint i = 0; i < FIGHTMODES; i++) {
        if (modes[i].score > best) {
            best = modes[i].score;
            best_mode = i;
        }
    }
    if (prev_mode != mode)
        modes[prev_mode].last_time = act_mission->game->game_time;
    prev_mode = mode;
    mode = best_mode;
}

// FUNCTION: GAME 0x52f070
void ai_fight_modes::Hit(float amount, bool decrease)
{
    if (decrease)
        modes[mode].hit_stat -= amount * modes[mode].hit_weight * 0.01f;
    else
        modes[mode].hit_stat += amount * modes[mode].hit_weight * 0.01f;
}

// Starts the chosen mode's fight against the enemy, unless the base job fights him that way already; FIGHTMODE_NONE
// clears the jobs and the hits and raises the anger for ten seconds (PS2 computes the rate from the time)
// FUNCTION: GAME 0x52f0b0
void ai_fight_modes::Select()
{
    C_entity *ent = owner;
    ai_action_manager *actions = &ent->action_manager;
    ai_action *job = actions->GetBaseJob();
    C_actor *act = enemy;
    if (!act)
        return;
    switch (mode) {
    case FIGHTMODE_NORMAL: {
        if (job && job->type == AIACTION_NORMALFIGHT && (C_actor *)((ai_normal_fight_params *)job->params)->target == act)
            return;
        ai_action *fight;
        if (ent->WeaponIsArmed())
            fight = actions->NewNormalFight(act, ent, 5.0f, 3, 0);
        else
            fight = actions->NewNormalFight(act, ent, 2.0f, 3, 0);
        owner->action_manager.NewJob(fight);
        owner->action_manager.AddModifier(owner->action_manager.NewCarJump(1, fight->uid));
        break;
    }
    case FIGHTMODE_CROUCH: {
        C_human *human = NULL;
        if (act->type == ACTOR_ENTITY || act->type == ACTOR_PLAYER)
            human = (C_human *)act;
        if (job && job->type == AIACTION_CROUCHFIGHT && (C_actor *)((ai_crouchfight_params *)job->params)->unknown_38 == act)
            return;
        ai_action *fight = actions->NewCrouchFight(act, ent, 15.0f, human && human->car ? 8 : 0, 0);
        owner->action_manager.NewJob(fight);
        owner->action_manager.AddModifier(owner->action_manager.NewCarJump(1, fight->uid));
        break;
    }
    case FIGHTMODE_CORNER: {
        if (job && job->type == AIACTION_CORNERFIGHT && (C_actor *)((ai_cornerfight_params *)job->params)->unknown_40 == act)
            return;
        ai_action *fight = actions->NewCornerFight(act, modes[FIGHTMODE_CORNER].corner_info, 0);
        owner->action_manager.NewJob(fight);
        owner->action_manager.AddModifier(owner->action_manager.NewCarJump(1, fight->uid));
        break;
    }
    case FIGHTMODE_NONE:
        actions->Clear(false);
        for (uint i = 0; i < FIGHTMODES; i++)
            modes[i].hit_stat = 0.0f;
        PrefferMode(FIGHTMODE_CROUCH, 10.0f);
        PrefferMode(FIGHTMODE_CORNER, -10.0f);
        ai_modifier &anger = owner->anger_scale;
        anger.time = 10000;
        anger.value = 2.0f;
        anger.rate = -1.0f / anger.time;
        break;
    }
}

// FUNCTION: GAME 0x52f2e0
float ai_fight_modes::GetHitStat(uint mode)
{
    return modes[mode].hit_stat;
}

// FUNCTION: GAME 0x52f300
void ai_fight_modes::PrefferMode(uint mode, float amount)
{
    modes[mode].preffer_time = act_mission->game->game_time;
    modes[mode].preffer = amount;
    next_time = 0;
}

// FUNCTION: GAME 0x52f340
void ai_fight_modes::FinishMode()
{
    prev_mode = FIGHTMODE_NONE;
    next_time = 0;
}

// FUNCTION: GAME 0x52f360
void ai_fight_modes::RequestFinishMode(uint mode)
{
    modes[mode].finish_requested = true;
}

// FUNCTION: GAME 0x52f380
bool ai_fight_modes::ModeMustFinish(uint mode)
{
    if (modes[mode].finish_requested) {
        modes[mode].finish_requested = false;
        return true;
    }
    return false;
}

// FUNCTION: GAME 0x52f3a0
void ai_fight_modes::ForceMode(uint mode, C_actor *act)
{
    SetEnemy(act);
    this->mode = mode;
    prev_mode = mode;
}

// The speech's sounds by type (the name is ours)
// GLOBAL: GAME 0x634e08
static ai_talk_sounds talk_sounds[20] = {
    {0, 21, 3},
    {1, 37, 5},
    {2, 45, 6},
    {3, 15, 2},
    {4, 33, 4},
    {5, 6, 3},
    {6, 9, 3},
    {7, 2, 4},
    {8, 70, 5},
    {9, 75, 4},
    {10, 66, 4},
    {11, 61, 5},
    {12, 79, 5},
    {13, 94, 3},
    {14, 150, 2},
    {15, 139, 6},
    {16, 145, 2},
    {17, 147, 3},
    {18, 152, 3},
    {19, 155, 3},
};

// FUNCTION: GAME 0x52f3d0
void ai_talkman::Tick()
{
    uint now = act_mission->game->game_time;
    ai_talk_slot *sp = slots;
    for (uint i = 0; i < 4; i++, sp++) {
        ai_talk_slot &s = *sp;
        if (!(s.flags & (TALKF_SAID | TALKF_ONCE)))
            s.flags |= TALKF_UNKNOWN_20 | TALKF_ONCE;
        if (now > s.next_time && (s.flags & TALKF_ACTIVE)) {
            s.last_time = now;
            uint sound = rnd(talk_sounds[s.type].count) + talk_sounds[s.type].first;
            if (sound == s.last_sound)
                sound = (sound + 1) % talk_sounds[s.type].count;
            bool say = s.probability > rnd(101);
            if (enabled && say)
                owner->NewScream(sound);
            s.last_sound = sound;
            if (s.flags & TALKF_ONCE)
                s.flags &= ~TALKF_ACTIVE;
            else
                s.next_time = s.delay - (s.delay_range >> 1) + (now + rnd(s.delay_range));
        }
    }
}

// A slot for the line: the one that has the type already (only with SAYF_FORCE, or SAYF_FREE where it isn't active),
// else a free one, else the one of the lowest priority if the voice's own is no lower. A slot that keeps its type
// keeps its priority unset (PS2 sets 0); the stores in PS2's order
// FUNCTION: GAME 0x52f4c0
void ai_talkman::Say(uint type, uint delay, uint delay_range, uint first_delay, uint first_delay_range,
    uint probability, uint flags)
{
    int low_priority = 666;
    uint i;
    uint slot;
    int priority;
    uint voice;
    for (i = 0; i < 4; i++) {
        if (type == slots[i].type) {
            slots[i].flags |= TALKF_SAID;
            if (slots[i].flags & TALKF_UNKNOWN_20)
                slots[i].flags &= ~(TALKF_UNKNOWN_20 | TALKF_ONCE);
            if (flags & SAYF_FORCE) {
                slot = i;
                goto fill;
            }
            if (flags & SAYF_FREE && !(slots[i].flags & TALKF_ACTIVE)) {
                slot = i;
                goto fill;
            }
            return;
        }
    }
    for (i = 0; i < 4; i++) {
        if (!(slots[i].flags & TALKF_ACTIVE)) {
            slot = i;
            goto fill;
        }
        if (low_priority > slots[i].priority) {
            low_priority = slots[i].priority;
            slot = i;
        }
    }
    voice = type - 2;
    if (voice >= numOfGameVoices)
        priority = -1;
    else
        priority = gameVoices[voice].priority;
    if (low_priority > priority)
        return;
fill:
    slots[slot].delay = delay;
    slots[slot].delay_range = delay_range;
    uint wait;
    if (flags & SAYF_RANDOM_DELAY)
        wait = first_delay + rnd(first_delay_range) + first_delay_range * 2;
    else
        wait = first_delay;
    slots[slot].next_time = act_mission->game->game_time + wait;
    if (flags & SAYF_ONCE)
        slots[slot].flags = TALKF_SAID | TALKF_ONCE | TALKF_ACTIVE;
    else
        slots[slot].flags = TALKF_SAID | TALKF_ACTIVE;
    slots[slot].type = type;
    slots[slot].priority = priority;
    slots[slot].probability = probability;
}

// FUNCTION: GAME 0x52f600
void ai_talkman::Init(void *owner)
{
    enabled = true;
    this->owner = (C_human *)owner;
    for (uint i = 0; i < 4; i++) {
        slots[i].flags = 0;
        slots[i].delay = 0;
        slots[i].delay_range = 0;
        slots[i].type = 0;
        slots[i].priority = 0;
        slots[i].probability = 100;
        slots[i].next_time = 0;
        slots[i].last_time = 0;
    }
}

// FUNCTION: GAME 0x52f640
void ai_talkman::NewFrame()
{
    for (uint i = 0; i < 4; i++)
        slots[i].flags &= ~TALKF_SAID;
}

// FUNCTION: GAME 0x52f660
void ai_space_coverage::Compute(S_vector &pos)
{
    blocked = AIManager.TestSpace8RExt(pos, 10.0f, &unknown_54);
    this->pos = pos;
    next_time = act_mission->game->game_time;
    dir = 666;
    for (uint i = 0; i < 8; i++) {
        coverage[i] = 0.0f;
        preffer[i] = 0.0f;
    }
}

// FUNCTION: GAME 0x52f6d0
void ai_space_coverage::Tick(S_vector &pos, S_vector &dir)
{
    float dx = pos.x - this->pos.x;
    float dz = pos.z - this->pos.z;
    if (!(dx * dx + dz * dz > 0.5f)) {
        uint look = AIManager.GetOrientation(dir);
        if (act_mission->game->game_time > next_time) {
            for (uint i = 0; i < 8; i++) {
                if (!(blocked & (1 << i)) && preffer[i] < 0.1f)
                    continue;
                if (i == look)
                    continue;
                if (((i - 1) + 2 & 7) == look)
                    coverage[i] = coverage[i] - 0.05f;
                if ((i - 1 & 7) == look)
                    coverage[i] = coverage[i] - 0.05f;
                coverage[i] = coverage[i] + (preffer[i] + 0.1f);
            }
            next_time = act_mission->game->game_time + 1000;
            this->dir = look;
        }
    }
}

// FUNCTION: GAME 0x52f7c0
uint ai_space_coverage::GetLook(S_vector &dir)
{
    float best = -1.0f;
    uint look;
    for (uint i = 0; i < 8; i++) {
        if (best < coverage[i]) {
            best = coverage[i];
            look = i;
        }
    }
    dir = Dir8TableN[look];
    return look;
}

// FUNCTION: GAME 0x52f820
void ai_space_coverage::Preffer(S_vector &dir, float amount, bool add)
{
    uint look = AIManager.GetOrientation(dir);
    if (add)
        preffer[look] += amount;
    else
        preffer[look] = amount;
}

// Whether one of the game's entities has a job aimed at this one: a normal fight, a crouch or corner fight, the police's
// action or a fire (PS2 name); the jobs' targets are placeholders of other structs, the casts say what they are
// FUNCTION: GAME 0x52f850
bool C_entity::IsInDanger()
{
    std::vector<C_actor *> &actors = act_mission->game->active_actors;
    for (uint i = 0; i < actors.size(); i++)
    {
        C_actor *actor = actors[i];
        if (actor->type == ACTOR_ENTITY)
        {
            ai_action_manager &manager = ((C_entity *)actor)->action_manager;
            ai_action *job = manager.GetJob(AIACTION_NORMALFIGHT);
            if (job && (C_actor *)((ai_normal_fight_params *)job->params)->target == this)
                return true;
            job = manager.GetJob(AIACTION_CROUCHFIGHT);
            if (job && (C_actor *)((ai_crouchfight_params *)job->params)->unknown_38 == this)
                return true;
            job = manager.GetJob(AIACTION_CORNERFIGHT);
            if (job && (C_actor *)((ai_cornerfight_params *)job->params)->unknown_40 == this)
                return true;
            job = manager.GetJob(AIACTION_POLICEACTION);
            if (job && (C_actor *)((ai_policeaction_params *)job->params)->target == this)
                return true;
            job = manager.GetJob(AIACTION_FIRE);
            if (job && (C_actor *)((ai_fire_params *)job->params)->target == this)
                return true;
        }
    }
    return false;
}

// The ghosts that ran out of time or are too far are dropped; when any went, the human's list of collisions to leave
// out is made again from the rest (PS2 name)
// FUNCTION: GAME 0x52f920
void C_entity::TickGhost(uint time)
{
    for (int i = ghost.actors.size() - 1; i >= 0; i--)
    {
        if (ghost.actors[i].time < time)
        {
            ghost.actors.erase(ghost.actors.begin() + i);
            ghost.unknown_10 = true;
        }
        else
        {
            I3D_frame *frm = ghost.actors[i].act->frame;
            S_vector d = ghost.actors[i].pos - frm->GetWorldPos();
            if (d.Square() > ghost.actors[i].radius)
            {
                ghost.actors.erase(ghost.actors.begin() + i);
                ghost.unknown_10 = true;
            }
        }
    }
    if (ghost.unknown_10)
    {
        ghost.unknown_10 = false;
        ghost_colls.clear();
        for (int i = ghost.actors.size() - 1; i >= 0; i--)
            ghost_colls.push_back(ghost.actors[i].coll);
    }
}

// The actor (with that collision) goes among the ghosts until the time, within the radius (squared) of where it is now;
// one that is there gets the new time only (PS2 name)
// FUNCTION: GAME 0x52fb30
void ai_ghost::Add(C_actor *act, tDynamicCollObject *obj, uint time, float radius)
{
    for (uint i = 0; i < actors.size(); i++)
    {
        if (act == actors[i].act && obj == actors[i].coll)
        {
            actors[i].time = time;
            return;
        }
    }
    ai_ghost_actor item;
    item.act = act;
    item.coll = obj;
    item.time = time;
    item.radius = radius;
    item.pos = act->frame->GetWorldPos();
    actors.push_back(item);
    unknown_10 = true;
}

// Each of the human's own collisions (PS2 name)
// FUNCTION: GAME 0x52fde0
void ai_ghost::AddHuman(C_human *human, uint time, float radius)
{
    for (uint i = 0; i < (uint)human->num_colls; i++)
        Add(human, human->colls[i], time, radius);
}

// FUNCTION: GAME 0x52fe30
void ai_ghost::Init()
{
    unknown_10 = false;
    actors.clear();
}

// FUNCTION: GAME 0x52fe70
void ai_ghost::Reset()
{
    unknown_10 = true;
    actors.clear();
}

// The actor is no ghost any more (PS2's takes the collision too)
// FUNCTION: GAME 0x52feb0
void ai_ghost::Invalidate(C_actor *act)
{
    for (int i = actors.size() - 1; i >= 0; i--)
    {
        if (actors[i].act == act)
            actors.erase(actors.begin() + i);
    }
}

// PS2's is empty
// FUNCTION: GAME 0x52ff50
void C_entity::SedniNaPrdelASledujKino(bool hide)
{
    ai_state += ENTITY_STATE_666;
    Do_Breath();
    if (hide && frame->IsOn() && alive && !(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)))
    {
        script_flags |= ESCRIPTF_HIDDEN;
        frame->SetOn(false);
        act_mission->game->DelFrameForShadow(frame, SHADOW_TYPE_0);
        shadow = 0;
        voice->SetOn(false, true);
    }
}

// PS2's is empty
// FUNCTION: GAME 0x52ffe0
void C_entity::VzbudSeUzSouTitulky()
{
    if (ai_state >= ENTITY_STATE_666)
        ai_state -= ENTITY_STATE_666;
    if (script_flags & ESCRIPTF_HIDDEN)
    {
        frame->SetOn(true);
        if (act_mission->game->initialized && !car)
            shadow = act_mission->game->AddFrameForShadow(frame, SHADOW_TYPE_0, SHADOW_TYPE_0, NULL, NULL);
    }
    script_flags &= ~ESCRIPTF_HIDDEN;
    if (ai_state < ENTITY_STATE_666)
        unknown_507d10();
    talkman.NewFrame();
}

// A blocked way goes among the entity's unless it is there: a way of the kind 666 by its first member, others by their
// three first (PS2 name)
// FUNCTION: GAME 0x530080
void C_entity::AddBlockedCon(blocked_con *con)
{
    if (con->conn == ENTITY_STATE_666)
    {
        for (int i = blocked_cons.size() - 1; i >= 0; i--)
        {
            if (blocked_cons[i].conn == ENTITY_STATE_666 && con->node == blocked_cons[i].node)
                return;
        }
        blocked_cons.push_back(*con);
    }
    else
    {
        for (int i = blocked_cons.size() - 1; i >= 0; i--)
        {
            if (con->node == blocked_cons[i].node && con->blocked_node == blocked_cons[i].blocked_node &&
                con->conn == blocked_cons[i].conn)
                return;
        }
        blocked_cons.push_back(*con);
    }
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x0044c530
// $E69

// SYNTHETIC: GAME 0x005d8a60
// $E69

// SYNTHETIC: GAME 0x530360
// $E69

// SYNTHETIC: GAME 0x005bce00
// $E68

// SYNTHETIC: GAME 0x005d8a70
// $E68

// SYNTHETIC: GAME 0x530380
// $E68
