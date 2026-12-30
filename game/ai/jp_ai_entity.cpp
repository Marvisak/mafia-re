// The AI's humans (PS2 jp_ai_entity.cpp; the PC's file is the one at 0x505400-0x53038c, docs/game-files.md): the
// senses, what the entity has seen, C_entity itself (its AI, its jobs' ticks, its script, its events), the jobs, the
// weapons, the saved game's parts, the fight modes, the talk and the ghost, in PS2's order.

#define GAME_S_VECTOR_NORMALIZE_YZX
#define GAME_I3D_FRAME_WORLD_DIR_YZX
#define GAME_S_VECTOR_NORMALIZE_SAVED_XYZ
#define GAME_I3D_FRAME_WORLD_DIR_XYZ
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
#include "vc6_inlining.h"

// The horizontal plane's eight unit directions (PS2 name; tools.cpp's comment has PS2's header statics): this file's
// copy. The original registers its initializer before world_up's, while its code comes after actionTick's helpers,
// as a header static's does under /YX; a header can't give that, since the other files' copies (jp_ai_checkbuild.cpp,
// unnamed_71.cpp) come with Dir8Table too and VC6 keeps every header static's initializer. Open: where the code lies.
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

// The dot product of two vectors (the name is ours): ENTITY_WATCH's command calls the copy after Process's out of
// line. Written out: a.Dot(b) inside it lowers Process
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
    visual[i].level_change = (visual[i].level_change * 3.0f + change) * .25f;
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
    if (vis->act->GetType() == ACTOR_ENTITY || vis->act->GetType() == ACTOR_PLAYER) {
        ai_blob *blob = ((C_human *)act)->GetBlobLog().GetBlob(0);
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
    sound[i].level_change = (sound[i].level_change * 3.0f + change) * .25f;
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
    smell[i].level_change = (smell[i].level_change * 3.0f + change) * .25f;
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
    if (i >= 0 && visual[i].level > 1.05f - owner->GetCharacter().GetZrak())
        return true;
    return false;
}

// A sound is heard for 4 s, and while it is loud enough for the entity's hearing
// FUNCTION: GAME 0x505ed0
bool ai_sensors::isHearable(C_actor *act, uint id, bool any_id)
{
    int i = hasSoundCon(act, id, any_id);
    if (i >= 0) {
        if (sound[i].time + 4000 < act_mission->GetGame()->GetGameTime()) {
            CancelSoundCon(act, sound[i].id);
            return false;
        }
        if (1.05f - owner->GetCharacter().GetSluch() < sound[i].level)
            return true;
    }
    return false;
}

// A smell is there for a second
// FUNCTION: GAME 0x505f60
bool ai_sensors::isSmellable(C_actor *act, uint time)
{
    int i = hasSmellCon(act);
    if (i >= 0 && 1.0f - owner->GetCharacter().GetZrak() < smell[i].level && time - smell[i].time < 1000)
        return true;
    return false;
}

// FUNCTION: GAME 0x505fd0
bool ai_sensors::Sniff(C_actor *act, S_vector *pos, S_vector *dir, uint *time, uint *flags)
{
    if (owner->GetScriptFlags() & ESCRIPTF_PODVADIM_JAK) {
        if (pos)
            *pos = act->GetFrame()->GetWorldPos();
        if (dir)
            *dir = act->GetFrame()->GetWorldDir();
        if (time)
            *time = act_mission->GetGame()->GetGameTime();
        if (flags)
            *flags = 0;
        return true;
    }
    int i = hasSmellCon(act);
    if (i >= 0 && 1.0f - owner->GetCharacter().GetZrak() < smell[i].level) {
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
    if (i >= 0 && 1.0f - owner->GetCharacter().GetSluch() < sound[i].level) {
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
    con->time = act_mission->GetGame()->GetGameTime();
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
    for (int i = 0; i < VISLOG_ENTRIES; i++) {
        entries[i].next_time = 0;
        entries[i].distance = VISLOG_NONE;
        entries[i].visible_bits = 0;
        entries[i].bone = VISLOG_BONES - 1;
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
    for (uint i = 0; i < VISLOG_ENTRIES; i++) {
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
    for (uint i = 0; i < VISLOG_ENTRIES; i++) {
        if (entries[i].actor == entity) {
            ai_vis_entry &e = entries[i];
            e.actor = NULL;
            e.distance = VISLOG_NONE;
            e.visible_bits = 0;
            e.bone = VISLOG_BONES - 1;
            if (unlock)
                locked_entry = VISLOG_NONE;
            return;
        }
    }
}

// The bones of a character Tick looks at in turn, and how much each counts for how well it is seen
// GLOBAL: GAME 0x634df0
static const char *VisBoneNames[VISLOG_BONES] = {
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

// PS2 name
// GLOBAL: GAME 0x624f80
static const float body_w[VISLOG_BONES] = {0.5f, 0.15f, 0.15f, 0.1f, 0.05f, 0.05f};

// Looks at the characters of the mission (PS2 name): every second at which ones the entity can see, every two seconds
// at the corpses (PS2's TickCorpses, which the PC has inside Tick)
// FUNCTION: GAME 0x5064a0
void ai_vis_logs::Tick()
{
    std::vector<g_collision_header *> colls;
    C_entity *self = owner;
    uint time = act_mission->GetGame()->GetGameTime();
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
        std::vector<C_actor *> &actors = act_mission->GetGame()->GetActiveActors();
        for (uint i = 0; i < actors.size(); i++) {
            C_actor *act = actors[i];
            float dist;
            bool is_player = act->GetType() == ACTOR_PLAYER;
            if (act->GetType() != ACTOR_ENTITY && !is_player)
                continue;
            if (act == self)
                continue;
            if (!act->GetAlive()) {
                self->GetSensors()->CancelVisualCon(act);
                DelEntity(act, is_player);
                continue;
            }
            diff = act->GetFrame()->GetWorldPos() - head;
            dist = diff.Magnitude() + 0.001f;
            if (self->GetVisibleRange() > dist) {
                diff /= dist;
                if (self->GetHeadDir().Dot(diff) > -0.26f) {
                    if (!AddEntity(act, dist, is_player))
                        self->GetSensors()->CancelVisualCon(act);
                    continue;
                }
                self->GetSensors()->CancelVisualCon(act);
                DelEntity(act, is_player);
            } else {
                self->GetSensors()->CancelVisualCon(act);
                DelEntity(act, is_player);
            }
        }
    }
    for (int n = 0; n < VISLOG_ENTRIES; n++) {
        if (!entries[n].actor || entries[n].next_time >= time)
            continue;
        ai_character_log *log = self->GetLogs()->GetLog(entries[n].actor);
        if (log && !log->relation)
            continue;
        C_actor *act = entries[n].actor;
        diff = act->GetFrame()->GetWorldPos() - head;
        entries[n].distance = diff.Magnitude();
        uint next = time + 167;
        entries[n].next_time = next;
        if (log && log->relation == LOGREL_NEUTRAL) {
            next += 200;
            entries[n].next_time = next;
        }
        ai_sensors *sensors;
        if (self->GetVisibleRange() > entries[n].distance) {
            entries[n].bone = (entries[n].bone + 1) % VISLOG_BONES;
            I3D_frame *part = act->GetFrame()->FindChildFrame(VisBoneNames[entries[n].bone], ENUMF_ALL);
            if (!part)
                part = act->GetFrame();
            diff = part->GetWorldPos() - head;
            bool visible = true;
            if (gifCollision.TestLineH(head, diff, NULL, NULL, COLF_ALL, COLF2_SEE_THROUGH))
                visible = false;
            else if (gifCollision.FindDynamicCollsInLine(head, diff, colls, WATCH_COLL_FLAGS) > 0) {
                for (uint j = 0; j < colls.size(); j++) {
                    C_actor *o = colls[j]->owner;
                    if (!o || o == act || self->GetCar() == o)
                        continue;
                    if ((act->GetType() == ACTOR_PLAYER || act->GetType() == ACTOR_ENTITY) && ((C_human *)act)->GetCar() == o)
                        continue;
                    switch (o->GetType()) {
                    case ACTOR_CAR:
                    case ACTOR_DOOR:
                    case ACTOR_RAILWAY:
                        if (!act_mission->GetScene()->TestColHierarchy(head, diff, o->GetFrame(), col, COLF_COLORKEY, NULL, 0, NULL))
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
            for (uint k = 0; k < VISLOG_BONES; k++) {
                if (entries[n].visible_bits & (1 << k))
                    con.level += body_w[k];
            }
            diff = act->GetFrame()->GetWorldPos() - head;
            diff.Normalize();
            act->GetActorSpeed(v);
            float d = entries[n].distance;
            con.level = (d < 4.0f ? 2.0f - d * .25f : 1.0f - (d - 4.0f) / 100.0f) * con.level;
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
            float threshold = 1.05f - self->GetCharacter().GetZrak();
            sensors = self->GetSensors();
            if (threshold < con.level) {
                sensors->NewVisualCon(&con);
                continue;
            }
        } else {
            sensors = self->GetSensors();
        }
        sensors->CancelVisualCon(act);
    }
    if (corpse_time < time) {
        corpse_time = time + 2000;
        std::vector<C_actor *> &actors = act_mission->GetActors();
        for (uint i = 0; i < actors.size(); i++) {
            C_actor *corpse = actors[i];
            if (!corpse || corpse->GetType() != ACTOR_ENTITY || !corpse->GetDead())
                continue;
            v = corpse->GetFrame()->GetWorldPos();
            v.y += 0.25f;
            diff = v - head;
            float sq = diff.Magnitude2();
            if (self->GetVisibleRange() * self->GetVisibleRange() < sq)
                continue;
            // A normalized copy nothing reads: the test takes diff as it is (PS2 computes it too)
            S_vector dir = diff;
            dir.Normalize();
            if (self->GetHeadDir().Dot(diff) < 0.18f)
                continue;
            if (gifCollision.TestLineH(head, diff, NULL, NULL, COLF_ALL, COLF2_SEE_THROUGH))
                continue;
            colls.clear();
            bool visible = true;
            if (gifCollision.FindDynamicCollsInLine(head, diff, colls, WATCH_COLL_FLAGS) > 0) {
                for (uint j = 0; j < colls.size(); j++) {
                    C_actor *o = colls[j]->owner;
                    if (!o || ((C_human *)corpse)->GetCar() == o || (self->GetCar() && self->GetCar() == o))
                        continue;
                    switch (o->GetType()) {
                    case ACTOR_CAR:
                    case ACTOR_DOOR:
                    case ACTOR_RAILWAY:
                        if (!act_mission->GetScene()->TestColHierarchy(head, diff, o->GetFrame(), col, COLF_COLORKEY, NULL, 0,
                                NULL))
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
            ai_character_log *log = self->GetLogs()->GetLog(corpse);
            if (log && log->encounters == VISLOG_NONE)
                continue;
            if (self->GetAIState() != ENTITY_STATE_FIGHT && self->GetAIState() != ENTITY_STATE_PANIC)
                self->GetTalkman().Say(3, 0, 0, 0, 0, 50, SAYF_ONCE);
            if (!self->GetLogs()->hasLog(corpse, NULL)) {
                self->GetOhrozeniScale().time = 10000;
                self->GetOhrozeniScale().value = 2.0f;
                self->GetOhrozeniScale().rate = -0.0001f;
                self->Event(corpse, ENTITY_EVENT_SEE_CORPSE, NULL);
            }
            C_actor *killer = ((C_human *)corpse)->GetKiller();
            log = self->GetLogs()->GetLog(killer);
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

// The script's events decide what the entity is told of itself: EVENT_USE_AB gives it an action button object,
// EVENT_HIT_FROM_PLAYER a flag; faction is set by the human's type
// FUNCTION: GAME 0x5074d0
void C_entity::GameInit()
{
    C_human::GameInit();
    actor = this;
    C_program::Init();
    switch (human_type) {
    case HUMAN_TYPE_FRIEND:
        faction = ENTITY_FACTION_FRIEND;
        break;
    case HUMAN_TYPE_POLICE:
        faction = ENTITY_FACTION_POLICE;
        break;
    case HUMAN_TYPE_UNKNOWN_8:
        faction = ENTITY_FACTION_3;
        break;
    case HUMAN_TYPE_MAFIA:
        faction = ENTITY_FACTION_MAFIOSO;
        break;
    case HUMAN_TYPE_UNKNOWN_20:
        faction = ENTITY_FACTION_5;
        break;
    case HUMAN_TYPE_CIVILIAN_ARMED:
        faction = ENTITY_FACTION_ARMED_DRIVER;
        break;
    case HUMAN_TYPE_CIVILIAN:
        faction = ENTITY_FACTION_DEFAULT;
        break;
    default:
        faction = ENTITY_FACTION_DEFAULT;
        break;
    }
    logs.Clear();
    GetVisLogs()->Init(this);
    GetSensors()->Init(this);
    character.Init(this);
    GetLogs()->Init(this);
    S_vector zero(0.0f, 0.0f, 0.0f);
    walk_dir = zero;
    script_flags = ESCRIPTF_STOPPED;
    command_state = script_walking = walk_retry_time = 0;
    walk_target = zero;
    used_railway = 0;
    ai_state = ENTITY_STATE_SCRIPT;
    ai_substate = ENTITY_SUB_SCRIPT;
    ai_state_flags = 0;
    ai_flags = ENTITYF_NORETURNFROMPANIC;
    police_action_id = 0;
    ai_state_priority = 0;
    ai_state_param = 0;
    path = 0;
    look_pos = frame->GetDir();
    action_manager.Clear(true);
    int param;
    if (IsEventID(EVENT_USE_AB, &param)) {
        S_vector up(0.0f, 1.0f, 0.0f);
        using_object.pos = up;
        using_object.radius_sq = 0.7f;
        using_object.matrix = &frame->GetMatrix();
        using_object.flags = 0;
        using_object.frame = frame;
        using_object.actor = this;
        using_object.item.id = GAMEITEM_SPECIAL_ACTION;
        using_object.item.ammo_loaded = param;
        using_object.item.using_object = &using_object;
        act_mission->GetGame()->GetUsingObject().AddObject(&using_object);
    }
    if (IsEventID(EVENT_HIT_FROM_PLAYER, NULL))
        human_flags |= HUMANF_EVENT_HIT_FROM_PLAYER;
    neck = frame->FindChildFrame("Neck", ENUMF_ALL);
    if (!neck)
        neck = frame->FindChildFrame("neck", ENUMF_ALL);
    Event(this, ENTITY_EVENT_INIT, NULL);
    action_flags = 0;
    fight_modes.Init(this);
    weapon_ready = 0;
    weapon_armed = false;
    weapon_state = 0;
    weapon_check = 0;
    burst_duration = 2000;
    pause_duration_range = 1000;
    pause_duration = 1000;
    burst_duration_range = 2000;
    int now = act_mission->GetGame()->game_time;
    burst_end_time = rnd(burst_duration_range) + now;
    burst_end_time += burst_duration;
    pause_end_time = rnd(pause_duration_range) + burst_end_time;
    pause_end_time += pause_duration;
    locked_state = ENTITY_STATE_NONE;
    locked_substate = 0;
    substate_locks.clear();
    anger_scale.Init();
    fear_scale.Init();
    ohrozeni_scale.Init();
    talkman.Init(this);
    PoseNullRotate();
    inventory.SetCanHaveBigWeapon(true, NULL);
    group_id = 0;
    party_target = 0;
    party_time = act_mission->GetGame()->game_time;
    ghost.Init();
    ghost_colls.clear();
    beware_time = 0;
    flee_from = 0;
    fight_target = 0;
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
    weapon_ready = 0;
    weapon_armed = false;
    weapon_check = 0;
    ai_state = ENTITY_STATE_SCRIPT;
    ai_substate = ENTITY_SUB_SCRIPT;
    ai_state_flags = 0;
    ai_flags = ENTITYF_NORETURNFROMPANIC;
    ai_state_param = 0;
    ai_state_priority = 0;
    group_id = 0;
    Do_Crouched(false);
    PoseNullRotate();
    ghost.Init();
    ghost_colls.clear();
}

// FUNCTION: GAME 0x507c80
void C_entity::ResetState()
{
    ai_state = ENTITY_STATE_SCRIPT;
    ai_substate = ENTITY_SUB_SCRIPT;
    ai_state_flags = 0;
    ai_flags = ENTITYF_NORETURNFROMPANIC;
    ai_state_param = 0;
    ai_state_priority = 0;
    logs.Clear();
    sensors.Destroy();
    vis_logs.Init(this);
    action_manager.Clear(false);
}

// FUNCTION: GAME 0x507d10
void C_entity::ResetAfterBlock()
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
    act_mission->GetGame()->GetUsingObject().DelObject(&using_object);
}

// A byte of 1, which LoadData skips, then the script (PS2's the same)
// FUNCTION: GAME 0x507dd0
bool C_entity::SaveData(C_chunk *chunk)
{
    if (!C_human::SaveData(chunk))
        return false;
    uchar version = 1;
    chunk->Write(&version, sizeof(version));
    return C_program::SaveSourceCode(chunk);
}

// FUNCTION: GAME 0x507e20
bool C_entity::LoadData(C_chunk *chunk)
{
    if (!C_human::LoadData(chunk))
        return false;
    uchar version;
    chunk->Read(&version, sizeof(version));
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
        switch (act->GetType()) {
        // The PC table lists humans and dogs separately from the default, with a shared event handler.
        case ACTOR_HUMAN:
        case ACTOR_DOG:
            Event(act, ENTITY_EVENT_ATTACKED, &damage);
            break;
        default:
            Event(act, ENTITY_EVENT_ATTACKED, &damage);
            break;
        case ACTOR_PLAYER:
        case ACTOR_ENTITY: {
            ai_character_log *log = logs.GetLog(act);
            if (log && !log->relation)
                return true;
            Event(act, ENTITY_EVENT_ATTACKED, &damage);
            if (faction == ENTITY_FACTION_POLICE) {
                ai_police_action *action = AIManager.GetPolice().MamCisloDejAkci(police_action_id);
                if (action && action->suspect == act) {
                    AIManager.GetPolice().PanoveKokotPremistujePrdel(act, NULL, true);
                    AIManager.GetPolice().PlukovnikuRadsiHoSejmemNebudemSeSrat(action->suspect);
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
            switch (owner->GetType()) {
            case ACTOR_PLAYER:
                if (faction == ENTITY_FACTION_FRIEND)
                    return true;
                break;
            case ACTOR_ENTITY:
                if (faction == ENTITY_FACTION_FRIEND && ((C_entity *)owner)->faction == ENTITY_FACTION_FRIEND)
                    return true;
                if ((C_car *)act == car)
                    return true;
                break;
            }
            Event(owner, ENTITY_EVENT_ATTACKED, &damage);
            if (faction == ENTITY_FACTION_POLICE) {
                ai_police_action *action = AIManager.GetPolice().MamCisloDejAkci(police_action_id);
                if (action && action->suspect == owner) {
                    AIManager.GetPolice().PanoveKokotPremistujePrdel(owner, NULL, true);
                    if (f > 27.3f) {
                        AIManager.GetPolice().PlukovnikuRadsiHoZatknemNebudemSeSrat(owner);
                        return true;
                    }
                }
            }
            break;
        }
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
                talkman.Say(12, 0, 0, 1000, 0, 30, SAYF_ONCE | SAYF_RANDOM_DELAY | SAYF_FREE);
            break;
        }
    }
}

// The senses' tick of the entity's AI (the name is ours): what it remembers of the characters, what it sees, what it
// hears. No PS2 counterpart (PS2's AI doesn't tick the visual logs); written out at its call sites it lowers AI
static inline void SensesTick(C_entity *e)
{
    e->GetLogs()->Tick();
    e->GetVisLogs()->Tick();
    act_mission->GetGame()->GetSoundArena().GetSounds(e);
}

// Dispatch selects the guard's defaults before the ticks can change ai_substate. The range override, on
// the other hand, is read after ForceMode. VC6 inlines this at 0x50872c, 0x5088ba and 0x508a2e.
__forceinline void C_entity::TickGuard(uint time, float fallback, uint flags)
{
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
    if (fight_target != party_target)
    {
        if (party_target)
            AIManager.GetFight().LeaveParty(this, party_target);
        AIManager.GetFight().JoinParty(this, fight_target);
        party_target = fight_target;
    }
    party_time = act_mission->GetGame()->GetGameTime();
    ai_action *job = action_manager.GetBaseJob();
    if (car)
    {
        if (!(job && job->type == AIACTION_FIRE &&
                ((ai_fire_params *)job->params)->target == fight_target))
            action_manager.NewJob(action_manager.NewFire(fight_target, -1.0f,
                (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? FIREF_NO_SEAT_SWITCH : 0, 0));
        return;
    }
    fight_modes.ForceMode(1, fight_target);
    if (job && job->type == AIACTION_CROUCHFIGHT &&
        ((ai_crouchfight_params *)job->params)->target == fight_target)
        return;
    float range = ai_state_param;
    if (!(range > 0.0f))
        range = fallback;
    action_manager.NewJob(action_manager.NewCrouchFight(fight_target, this, range, flags, 0));
}

// The entity's AI (PS2 name) by its state, ai_state, and its substate, ai_substate: the senses, the script, the jobs,
// the fights' parties, StateSwitcher. The states' cases are in the order of the original's jump table's blocks, which
// PS2's code has too: the script's, the fight's, the fear's, the hostile's, then the police's, whose own substates
// have 1 before 0 and 5 before 4. A case that ends goes to the one StateSwitcher at the end (VC6 copies it into the
// cases' unconditional exits; the police's cases return without it).
// The fight and police inputs have separate slots. Saving the party's new jobs before submitting them lets
// VC6 share the firing path at 0x508faf. Guard exits, some range loads and the police job registers still differ.
// FUNCTION: GAME 0x508150
void C_entity::AI(uint time)
{
    struct S_car_placement
    {
        S_vector pos, dir;
    };

    int first;

    struct S_fight_inputs
    {
        float fight[4];
        float police[4];
    } inputs;

    if (!alive)
        return;
    // The head's direction and place, from the head's frame or else the entity's own
    head_dir = neck ? neck->GetWorldDirXYZ() : S_vector(0.0f, 0.0f, 1.0f);
    head_pos = neck ? neck->GetWorldPos() : frame->GetWorldPos();
    if (ai_state >= ENTITY_STATE_STOPPED)
        Do_Breath();
    if (ai_state >= ENTITY_STATE_BLOCKED)
        return;
    C_human::AI(time);
    talkman.NewFrame();
    TickGhost(act_mission->GetGame()->GetGameTime());
    TickScales(time);
    ai_character_log *log;
    ai_action *job;
    ai_action *new_job;
    ai_police_action *act;
    ai_fight_followship *party;
    switch (ai_state)
    {
    case ENTITY_STATE_SCRIPT:
        switch (ai_substate)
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
        case ENTITY_SUB_SLEEP:
            CallProcess(time);
            return;
        }
        break;
    case ENTITY_STATE_FIGHT:
        if (IsReady())
            BewareCrossFire(act_mission->GetGame()->GetGameTime());
        if (!fight_target)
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
            action_manager.NewJob(action_manager.NewHostileCoverage(this, 4000, NULL, 0));
            break;
        }
        switch (ai_substate)
        {
        case ENTITY_SUB_FIGHT_DOGFIGHT:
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
            if (fight_target != party_target)
            {
                if (party_target)
                    AIManager.GetFight().LeaveParty(this, party_target);
                AIManager.GetFight().JoinParty(this, fight_target);
                party_target = fight_target;
            }
            party_time = act_mission->GetGame()->GetGameTime();
            if (car)
            {
                job = action_manager.GetBaseJob();
                if (!(job && job->type == AIACTION_FIRE &&
                        ((ai_fire_params *)job->params)->target == fight_target))
                    action_manager.NewJob(action_manager.NewFire(fight_target, -1.0f,
                        (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? FIREF_NO_SEAT_SWITCH : 0, 0));
                break;
            }
            log = logs.GetLog(fight_target);
            if (!log)
                break;
            inputs.fight[0] = log->anger;
            inputs.fight[1] = log->fear;
            inputs.fight[2] = log->ohrozeni;
            inputs.fight[3] = character.GetInteligence();
            fight_modes.SetEnemy(log->character);
            fight_modes.Tick(inputs.fight);
            fight_modes.Select();
            break;
        case ENTITY_SUB_FIGHT_GUARD:
            TickGuard(time, 6.0f, CROUCHFIGHTF_GUARD);
            break;
        case ENTITY_SUB_FIGHT_GUARD_STAND:
            TickGuard(time, 5.0f, CROUCHFIGHTF_GUARD | CROUCHFIGHTF_STAND);
            break;
        case ENTITY_SUB_FIGHT_GUARD_NOHOSTILE:
            TickGuard(time, 5.0f, CROUCHFIGHTF_GUARD | CROUCHFIGHTF_NOHOSTILE);
            break;
        case ENTITY_SUB_FIGHT_PARTY:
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
            uint index;
            if (fight_target != party_target)
            {
                if (!party_target)
                {
                    AIManager.GetFight().JoinParty(this, fight_target);
                    party_target = fight_target;
                }
                else
                {
                    party = AIManager.GetFight().GetParty(this, party_target, &index);
                    if (party && party->GetType() != FIGHTPARTY_IN_CAR)
                    {
                        AIManager.GetFight().LeaveParty(this, party_target);
                        AIManager.GetFight().JoinParty(this, fight_target);
                        party_target = fight_target;
                    }
                }
            }
            party_time = act_mission->GetGame()->GetGameTime();
            party = AIManager.GetFight().GetParty(this, fight_target, &index);
            if (!party || !party->car)
                break;
            job = action_manager.GetBaseJob();
            switch ((int)ai_state_param)
            {
            case 1:
            {
                if (job && job->type == AIACTION_MOVETOCAR)
                {
                    ai_movetocar_params *p = (ai_movetocar_params *)job->params;
                    if (p->car == party->car && p->seat == (int)index)
                        break;
                }
                ai_action *next = action_manager.NewMoveToCar(
                    party->car, 100.0f, 0.3f, index, 1, ENTITY_AI_WEBF, NULL, 0);
                action_manager.NewJob(next);
                break;
            }
            case 2:
                log = logs.GetLog(fight_target);
                if (!log)
                    break;
                inputs.fight[0] = log->anger;
                inputs.fight[1] = log->fear;
                inputs.fight[2] = log->ohrozeni;
                inputs.fight[3] = character.GetInteligence();
                fight_modes.SetEnemy(log->character);
                fight_modes.Tick(inputs.fight);
                fight_modes.Select();
                break;
            case 3:
            {
                if (job && job->type == AIACTION_CROUCHFIGHT &&
                    ((ai_crouchfight_params *)job->params)->target == fight_target)
                    break;
                ai_action *next = action_manager.NewCrouchFight(
                    fight_target, this, 5.0f, CROUCHFIGHTF_GUARD | CROUCHFIGHTF_NOHOSTILE, 0);
                action_manager.NewJob(next);
                break;
            }
            case 4:
            {
                if (job && job->type == AIACTION_MOVETOCAR)
                {
                    ai_movetocar_params *p = (ai_movetocar_params *)job->params;
                    if (p->car == party->car && p->seat == (int)index)
                        break;
                }
                ai_action *next = action_manager.NewMoveToCar(
                    party->car, 100.0f, 0.3f, index, 1, ENTITY_AI_WEBF, NULL, 0);
                action_manager.NewJob(next);
                break;
            }
            case 5:
                if (!IsReady())
                    break;
                if (using_car == party->car || car == party->car)
                    break;
                Use_Actor(party->car, HUMAN_USE_IN, index, 0);
                break;
            case 6:
                if (!IsReady())
                    break;
                {
                    C_car *my_car = (C_car *)car;
                    if (!my_car || my_car->GetType() != ACTOR_CAR || !(my_car->GetSpeed() < 0.5f))
                        break;
                    log = logs.GetLog(party_target);
                    if (log)
                        log->provocation += 20.0f;
                    Use_Actor(my_car, HUMAN_USE_OUT, 0, 0);
                }
                break;
            case 7:
                Do_Breath();
                break;
            case 8:
            {
                if (job && job->type == AIACTION_FIRE &&
                    ((ai_fire_params *)job->params)->target == fight_target)
                    break;
                ai_action *next = action_manager.NewFire(fight_target, -1.0f,
                    (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? FIREF_NO_SEAT_SWITCH : 0, 0);
                action_manager.NewJob(next);
                break;
            }
            case 9:
                if (job && job->type == AIACTION_CARSTOP)
                {
                    ai_car_params *p = (ai_car_params *)job->params;
                    if (p->car == party->car)
                    {
                        S_vector d;
                        d.x = p->pos.x - party->car_place.x;
                        d.y = p->pos.y - party->car_place.y;
                        d.z = p->pos.z - party->car_place.z;
                        if (d.Magnitude2() < 0.1f)
                            break;
                    }
                }
                action_manager.NewJob(action_manager.NewCarStop(this, party->car, ENTITY_AI_WEBF, party->car_place, 0));
                break;
            case 10:
                if (job && job->type == AIACTION_CARAIM)
                {
                    ai_car_params *p = (ai_car_params *)job->params;
                    if (p->car == party->car)
                    {
                        S_vector d = p->pos - party->car_place;
                        if (d.Magnitude2() < 0.1f)
                            break;
                    }
                }
                action_manager.NewJob(action_manager.NewCarAim(this, party->car, ENTITY_AI_WEBF, party->car_place, 0));
                break;
            }
            break;
        }
        break;
    case ENTITY_STATE_PANIC:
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
        switch (ai_substate)
        {
        case ENTITY_SUB_PANIC_RUNAWAY:
            talkman.Say(10, 10000, 5000, 4000, 0, 75, 0);
            if (flee_from)
            {
                if (!(job && job->type == AIACTION_RUNAWAYDIST &&
                        flee_from == ((ai_runawaydist_params *)job->params)->actor))
                    action_manager.NewJob(
                        action_manager.NewRunawayDist(flee_from, ai_state_param, 0, 3000, ENTITY_AI_WEBF, NULL, 0));
            }
            break;
        case ENTITY_SUB_PANIC_FREEZE:
            talkman.Say(11, 5000, 5000, 1000, 0, 60, 0);
            if (flee_from)
            {
                job = action_manager.GetBaseJob();
                if (!(job && job->type == AIACTION_FREEZE))
                    action_manager.NewJob(action_manager.NewFreeze(rnd(15000) + 20000, rnd(3), 0));
            }
            break;
        }
        talkman.Tick();
        break;
    case ENTITY_STATE_HOSTILE:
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
        switch (ai_substate)
        {
        case ENTITY_SUB_HOSTILE_SEARCH:
        {
            job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_SEARCH)
                break;
            // Keep the selected float in a stack slot. Otherwise VC6 emits two calls to NewSearch.
            volatile float range = ai_state_param > 0.0f ? ai_state_param : 100.0f;
            action_manager.NewJob(action_manager.NewSearch(this, range, ENTITY_AI_WEBF, 0));
            break;
        }
        case ENTITY_SUB_HOSTILE_HOSTILE:
            job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_HOSTILECOVERAGE)
                break;
            action_manager.NewJob(action_manager.NewHostileCoverage(this, 4000, NULL, 0));
            break;
        }
        break;
    case ENTITY_STATE_POLICE:
        // The police's states: the jobs of the notice board's actions
        switch (ai_substate)
        {
        case ENTITY_SUB_POLICE_BARRICADE:
            actionsTick(time);
            talkman.Tick();
            return;
        case ENTITY_SUB_POLICE_IDLE:
            if (!car)
                Do_Breath();
            return;
        case ENTITY_SUB_POLICE_FIGHT:
            SensesTick(this);
            WeaponChoose();
            actionsTick(time);
            talkman.Tick();
            act = AIManager.GetPolice().MamCisloDejAkci(police_action_id);
            if (!act)
            {
                action_manager.Clear(false);
                ai_substate = ENTITY_SUB_POLICE_IDLE;
                ai_state_flags |= AISTATEF_DISMISSED;
                return;
            }
            log = logs.GetLog(act->suspect);
            if (log)
            {
                C_car *other = act->suspect->GetCar();
                if ((!other && act->on_foot) || other == act->suspect_car)
                {
                    inputs.police[0] = log->anger;
                    inputs.police[1] = log->fear;
                    inputs.police[2] = log->ohrozeni;
                    inputs.police[3] = character.GetInteligence();
                    fight_modes.SetEnemy(log->character);
                    fight_modes.Tick(inputs.police);
                    fight_modes.Select();
                    return;
                }
                job = action_manager.GetBaseJob();
                if (job && job->type == AIACTION_NORMALFIGHT)
                    return;
                if (WeaponIsArmed())
                    new_job = action_manager.NewNormalFight(log->character, this, 4.0f, ENTITY_AI_WEBF, 0);
                else
                    new_job = action_manager.NewNormalFight(log->character, this, 1.5f, ENTITY_AI_WEBF, 0);
                action_manager.NewJob(new_job);
                action_manager.AddModifier(action_manager.NewCarJump(CARJUMPF_ASKED, new_job->uid));
                return;
            }
            if (!car)
                Do_Breath();
            return;
        case ENTITY_SUB_POLICE_FIRE:
            SensesTick(this);
            WeaponChoose();
            actionsTick(time);
            talkman.Tick();
            job = action_manager.GetBaseJob();
            if (job && job->type == AIACTION_FIRE)
                return;
            act = AIManager.GetPolice().CoVlastneRobimPlukovniku(this);
            if (!act)
            {
                action_manager.Clear(false);
                ai_substate = ENTITY_SUB_POLICE_IDLE;
                ai_state_flags |= AISTATEF_DISMISSED;
                return;
            }
            action_manager.NewJob(action_manager.NewFire(act->suspect, -1.0f,
                (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? FIREF_NO_SEAT_SWITCH : 0, 0));
            return;
        case ENTITY_SUB_POLICE_GET_OUT:
            SensesTick(this);
            if (!IsReady())
                return;
            if (!car)
            {
                act = AIManager.GetPolice().CoVlastneRobimPlukovniku(this);
                if (!act)
                {
                    action_manager.Clear(false);
                    ai_substate = ENTITY_SUB_POLICE_IDLE;
                    ai_state_flags |= AISTATEF_DISMISSED;
                    return;
                }
                switch (act->state)
                {
                case POLICEACT_KILL_CAR:
                case POLICEACT_KILL_FOOT:
                    ai_substate = ENTITY_SUB_POLICE_FIGHT;
                    police_action_id = act->id;
                    return;
                case POLICEACT_FINE_CAR:
                case POLICEACT_FINE_FOOT:
                    SpawnPolice(act->suspect, ENTITY_SUB_POLICE_ACTION, POLICEACTION_MODE_FINE, 0.0f, act->id);
                    return;
                case POLICEACT_ARREST_CAR:
                case POLICEACT_ARREST_FOOT:
                    SpawnPolice(act->suspect, ENTITY_SUB_POLICE_ACTION, POLICEACTION_MODE_ARREST, 0.0f, act->id);
                    return;
                case POLICEACT_ENDED:
                    ai_substate = ENTITY_SUB_POLICE_RIDE;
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
        case ENTITY_SUB_POLICE_TO_CAR:
            SensesTick(this);
            Do_Crouched(false);
            if (!IsReady())
                return;
            act = AIManager.GetPolice().MamCisloDejAkci(police_action_id);
            if (!act)
            {
                action_manager.Clear(false);
                ai_substate = ENTITY_SUB_POLICE_IDLE;
                ai_state_flags |= AISTATEF_DISMISSED;
                return;
            }
            if (act->state == POLICEACT_KILL_FOOT || act->state == POLICEACT_ARREST_FOOT
                || act->state == POLICEACT_FINE_FOOT || act->state == POLICEACT_ENDED)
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
                ai_substate = act->state != POLICEACT_KILL_CAR ? ENTITY_SUB_POLICE_IN_CAR
                                                               : ENTITY_SUB_POLICE_FIRE;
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
                if (odd && (act->flags & POLICEACT_F_CHECK_ODD_SEAT) || !odd && (act->flags & POLICEACT_F_CHECK_EVEN_SEAT))
                {
                    if (odd)
                        act->flags &= ~POLICEACT_F_CHECK_ODD_SEAT;
                    else
                        act->flags &= ~POLICEACT_F_CHECK_EVEN_SEAT;
                    first = seat;
                    if (!Can_EnterToCar(act->car, seat, false))
                    {
                        if (seat & 1)
                        {
                            seat--;
                            act->flags |= POLICEACT_F_ODD_SEAT_DOWN;
                        }
                        else
                        {
                            seat++;
                            act->flags |= POLICEACT_F_EVEN_SEAT_UP;
                        }
                        if (!(seat <= act->car->GetSeats().size() && Can_EnterToCar(act->car, seat, false)))
                        {
                            act->flags &= ~(POLICEACT_F_ODD_SEAT_DOWN | POLICEACT_F_EVEN_SEAT_UP);
                            seat = first;
                        }
                    }
                }
                else if (odd && (act->flags & POLICEACT_F_ODD_SEAT_DOWN))
                    seat--;
                else if (!odd && (act->flags & POLICEACT_F_EVEN_SEAT_UP))
                    seat++;
                S_car_placement at;
                if (act->car->GetPlacementFromTCK1(seat, at.pos, at.dir, false))
                {
                    S_vector pos = frame->GetWorldPos();
                    float dx = pos.x - at.pos.x;
                    float dz = pos.z - at.pos.z;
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
                                act->car->GetOwner(seat), 2.0f, 0.5f, ENTITY_AI_WEBF, NULL, 0));
                            return;
                        }
                        Use_Actor(act->car, HUMAN_USE_IN, seat, 0);
                        return;
                    }
                }
                new_job = action_manager.NewMoveToCar(act->car, 100.0f, 0.3f, seat, 3, ENTITY_AI_WEBF, NULL, 0);
                ai_action *car_jump = action_manager.NewCarJump(CARJUMPF_ASKED, new_job->uid);
                action_manager.NewJob(new_job);
                action_manager.AddModifier(car_jump);
            }
            return;
        case ENTITY_SUB_POLICE_IN_CAR:
            SensesTick(this);
            return;
        case ENTITY_SUB_POLICE_ACTION:
            SensesTick(this);
            actionsTick(time);
            talkman.Tick();
            if (!action_manager.GetBaseJob())
                Event(this, ENTITY_EVENT_POLICE_NOCAR, NULL);
            return;
        case ENTITY_SUB_POLICE_RIDE:
            SensesTick(this);
            if (!IsReady())
                return;
            Do_Crouched(false);
            act = AIManager.GetPolice().MamCisloDejAkci(police_action_id);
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
            if (act_mission->GetGame()->GetShvestky()->JakPicusNaTomJest(act->suspect))
            {
                uint now = act_mission->GetGame()->GetGameTime();
                if (now - act->last_seen < 400)
                {
                    log = logs.GetLog(act->suspect);
                    if (log)
                    {
                        if (now - log->seen_time < 5000)
                            act->flags |= POLICEACT_F_RESTART;
                        if (now - log->heard_time < 5000)
                            act->flags |= POLICEACT_F_RESTART;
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
                if (act->state == POLICEACT_ENDED)
                {
                    if (act->car->GetOwner(act->KolikatejSemSefe(this)) != this)
                    {
                        if (!(act->car->GetSpeed() < 0.5f))
                            return;
                        Use_Actor(act->car, HUMAN_USE_OUT, 0, 0);
                        return;
                    }
                    ai_state_flags |= AISTATEF_DISMISSED;
                    return;
                }
                if (act->state == POLICEACT_KILL_CAR)
                {
                    job = action_manager.GetBaseJob();
                    if (!(job && job->type == AIACTION_FIRE))
                        action_manager.NewJob(
                            action_manager.NewFire(act->suspect, 10.0f,
                                (script_flags & ESCRIPTF_NAPRDELIVAUTE) ? FIREF_NO_SEAT_SWITCH : 0, 0));
                }
                actionsTick(time);
                talkman.Tick();
                return;
            }
            {
                bool kicking = false;
                int seat = act->KolikatejSemSefe(this);
                bool odd = seat & 1;
                if (odd && (act->flags & POLICEACT_F_CHECK_ODD_SEAT) || !odd && (act->flags & POLICEACT_F_CHECK_EVEN_SEAT))
                {
                    if (odd)
                        act->flags &= ~POLICEACT_F_CHECK_ODD_SEAT;
                    else
                        act->flags &= ~POLICEACT_F_CHECK_EVEN_SEAT;
                    first = seat;
                    if (!Can_EnterToCar(act->car, seat, false))
                    {
                        if (seat & 1)
                        {
                            seat--;
                            act->flags |= POLICEACT_F_ODD_SEAT_DOWN;
                        }
                        else
                        {
                            seat++;
                            act->flags |= POLICEACT_F_EVEN_SEAT_UP;
                        }
                        if (!(seat <= act->car->GetSeats().size() && Can_EnterToCar(act->car, seat, false)))
                        {
                            act->flags &= ~(POLICEACT_F_ODD_SEAT_DOWN | POLICEACT_F_EVEN_SEAT_UP);
                            seat = first;
                        }
                    }
                }
                else if (odd && (act->flags & POLICEACT_F_ODD_SEAT_DOWN))
                    seat--;
                else if (!odd && (act->flags & POLICEACT_F_EVEN_SEAT_UP))
                    seat++;
                S_car_placement at;
                if (act->car->GetPlacementFromTCK1(seat, at.pos, at.dir, false))
                {
                    if (act->car->GetSpeed() < 0.5f)
                    {
                        // Assignment rounds the three differences before the seat distance test.
                        S_vector d;
                        d = frame->GetWorldPos() - at.pos;
                        if (d.y > -0.5f && d.y < 0.5f)
                            d.y = 0.0f;
                        if ((d.x * d.x + d.y * d.y) + d.z * d.z < 0.5f)
                        {
                            if (act->car->GetOwner(seat))
                            {
                                kicking = true;
                                job = action_manager.GetBaseJob();
                                if (!(job && job->type == AIACTION_KICKDRIVER &&
                                        ((ai_kickdriver_params *)job->params)->human == act->car->GetOwner(seat)))
                                    action_manager.NewJob(action_manager.NewKickDriver(
                                        act->car->GetOwner(seat), 2.0f, 0.5f, ENTITY_AI_WEBF, NULL, 0));
                            }
                            else
                            {
                                Use_Actor(act->car, HUMAN_USE_IN, seat, 0);
                                return;
                            }
                        }
                    }
                    job = action_manager.GetBaseJob();
                    if (job && job->type == AIACTION_MOVETOCAR)
                    {
                        ai_movetocar_params *p = (ai_movetocar_params *)job->params;
                        if (p->seat == seat && p->car == act->car)
                        {
                            if (p->flags & MOVETOCARF_GIVE_UP)
                            {
                                act->ZbavSeAutaSmrdi(false);
                                return;
                            }
                        }
                        else
                            action_manager.NewJob(
                                action_manager.NewMoveToCar(act->car, 250.0f, 0.3f, seat, 2, ENTITY_AI_WEBF, NULL, 0));
                    }
                    else if (!(job && job->type == AIACTION_KICKDRIVER && kicking))
                        action_manager.NewJob(
                            action_manager.NewMoveToCar(act->car, 250.0f, 0.3f, seat, 2, ENTITY_AI_WEBF, NULL, 0));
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
        case ENTITY_SUB_POLICE_CALL:
            SensesTick(this);
            if (!IsReady())
                return;
            Do_Crouched(false);
            act = AIManager.GetPolice().MamCisloDejAkci(police_action_id);
            {
                uint now = act_mission->GetGame()->GetGameTime();
                log = logs.GetLog(act->suspect);
                if (log && now - log->seen_time < 3000 && now - act->last_seen < 3000)
                {
                    switch (act->state)
                    {
                    case POLICEACT_KILL_CAR:
                    case POLICEACT_KILL_FOOT:
                        Event(this, ENTITY_EVENT_POLICE_KILL, NULL);
                        return;
                    case POLICEACT_ARREST_CAR:
                    case POLICEACT_ARREST_FOOT:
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
static const float heard_min_y = -1.4f;
// GLOBAL: GAME 0x625144
static const float cos_facing = 0.9848f;
// GLOBAL: GAME 0x625148
static const float cos_behind = -0.96f;

// What the police's chase compares the squared distance with (the name is ours: 3.5 squared)
// GLOBAL: GAME 0x62513c
static const float fine_dist_sq = 12.25f;

// The eight directions a strafing human tries in turn from the one facing the danger, as Go_*'s numbers
// (STRAFEDIR_*; PS2 name)
// GLOBAL: GAME 0x624f98
static const uint Dir8IndicesBeware[8] = {2, 6, 3, 5, 1, 7, 0, 4};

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
// with the job (ACTIONRES_*: 1 ended, 2 and 3 goes on); kind is ACTIONKIND_*, the list the action is from; flags is the
// caller's action_flags (ACTIONSF_FORCED skips the IsReady test, the cases clear ACTIONSF_BREATHE)
// FUNCTION: GAME 0x50a2c0
uint C_entity::actionTick(ai_action *action, uint time, uint kind, uint *flags)
{
    float dist;
    float inverse_length;
    // The function-scope S_vectors, in the order the prologue constructs them (frame offsets 0x14, 0x38, 0x2c, 0x20,
    // 0x84, 0x6c; the names are by their role in the cases)
    S_vector pos;           // 0x14, also the aim point in AIACTION_CROUCHFIGHT
    S_vector other;         // 0x38
    S_vector v_2c;          // 0x2c
    S_vector diff;          // 0x20
    S_vector v_84;          // 0x84
    S_vector v_6c;          // 0x6c
    // The negated comparisons preserve the unordered branches in the original x87 code.
    // Offsets below refer to the original frame.
    bool heard;
    bool visible_ok;        // 0x46
    bool target_visible;    // 0x47
    bool rerouted = false;  // 0x48, set where a path was thrown away, which the way finder is told
    bool b_4d;              // 0x4d, Sniff result for crouch fighting and police actions
    bool b_4e;              // 0x4e
    bool can_fire;          // 0x4f
    bool b_6b;              // 0x6b

    bool wait_for_ready = !(*flags & ACTIONSF_FORCED) && !IsReady();
    if (wait_for_ready)
        return ACTIONRES_BUSY;

    switch (action->type)
    {
    case AIACTION_MOVE:
    {
        ai_move_params *move = (ai_move_params *)action->params;
        if (GetCar())
        {
            action_manager.DeriveJob(action_manager.NewUnLink(0, 0));
            return ACTIONRES_BUSY;
        }
        if (action->time && move->path && !move->path->IsBlocked() && !move->path->IsFailed())
        {
            pos = GetFrame()->GetWorldPos();
            if (move->flags & MOVEF_STOP_NEAR)
            {
                diff = move->pos - pos;
                if (diff.y < 2.0f && diff.y > -2.0f)
                    diff.y = 0.0f;
                float radius = move->dist;
                if (diff.Magnitude2() < radius * radius)
                    return ACTIONRES_DONE;
            }
            Do_Crouched(false);
            move->path->Tick(time, this, move->flags & MOVEF_RUN, true);
            move->path->Update(this);
            if (move->path->GetState() == AIPATH_FAILED)
                return ACTIONRES_BUSY;
            if (move->path->special)
            {
                other = move->path->special->pos - pos;
                other.y = 0.0f;
                // The point read once for its radius, actor and name (the original keeps it across the Square call);
                // the store goes through the path again
                check_seg_special_1 *special = move->path->special;
                float radius = special->radius;
                if (other.Magnitude2() < radius * radius)
                {
                    if (!special->actor)
                        move->path->special->actor = act_mission->FindActorByName(special->name);
                    move->path->special = 0;
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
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
            case MOVE_MODE_RUNAWAY:
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.FindWayRUNAWAY_V1(move->pos, pos, move->dist, move->way_mode, rerouted);
                break;
            case MOVE_MODE_CORNERNEAR:
                // pos isn't updated here (PS2 neither): the way finder gets the one from before
                AIManager.wayfind.FindWayCORNERNEAR(pos, move->pos, move->way_mode, 0, rerouted);
                move->path = AIManager.wayfind.GetOptimalPath();
                break;
            case MOVE_MODE_SHORTEST:
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.FindWaySHORTEST(pos, move->pos, move->way_mode, rerouted);
                AIManager.wayfind.ClearBlockedCons();
                move->path = AIManager.wayfind.GetOptimalPath();
                break;
            }
            if (move->path)
            {
                move->path->GetNextNormalWaypoint(GetFrame()->GetWorldPos(), false);
                move->path->Tick(time, this, move->flags & MOVEF_RUN, true);
                move->path->Update(this);
                if (move->path->GetState() == AIPATH_FAILED)
                    return ACTIONRES_BUSY;
                action->time = act_mission->GetGame()->GetGameTime();
            }
            else
            {
                action_manager.DeriveJob(
                    action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2000, 0, 0));
                return ACTIONRES_BUSY;
            }
        }
        if (!move->path)
            return ACTIONRES_BUSY;
        if (move->path->GetState() == AIPATH_END)
            return ACTIONRES_DONE;
        *flags &= ~ACTIONSF_BREATHE;
        return ACTIONRES_BUSY;
    }

    case AIACTION_FOLLOW:
    {
        ai_follow_params *follow = (ai_follow_params *)action->params;
        if (!follow->target->GetAlive())
        {
            AIManager.follow.DelFollower(follow->target);
            return ACTIONRES_DONE;
        }
        if (follow->flags & FOLLOWF_LINK)
        {
            if (follow->flags & FOLLOWF_RETURN)
            {
                diff = follow->target->GetFrame()->GetWorldPos() - GetFrame()->GetWorldPos();
                float radius = follow->dist;
                if (diff.Magnitude2() < radius * radius)
                {
                    AIManager.follow.DelFollower(follow->target);
                    return ACTIONRES_DONE;
                }
            }
            if (follow->target->GetType() == ACTOR_PLAYER || follow->target->GetType() == ACTOR_ENTITY)
            {
                if (follow->flags & FOLLOWF_SAME_CAR)
                {
                    if (GetCar() == follow->target->GetCar())
                    {
                        AIManager.follow.DelFollower(follow->target);
                        return ACTIONRES_DONE;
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
                            action_manager.NewFollowLink(follow->target, follow->way_mode, 9, follow->dist, 0, 0));
                        return ACTIONRES_BUSY;
                    }
                    action_manager.DeriveJob(action_manager.NewFollowLink(follow->target, follow->way_mode, 1, 0.0f, 0, 0));
                    return ACTIONRES_BUSY;
                }
                // Two tests with a body each (PS2 has both; VC6 merges the bodies)
                if (GetCar() && AIManager.follow.mustLeave(this))
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    action_manager.DeriveJob(action_manager.NewUnLink(0, 0));
                    return ACTIONRES_BUSY;
                }
                if (GetCar() && GetCar() != follow->target->GetCar() && !AIManager.follow.mustEnter(this))
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    action_manager.DeriveJob(action_manager.NewUnLink(0, 0));
                    return ACTIONRES_BUSY;
                }
                if (GetCar() && GetCar() == follow->target->GetCar())
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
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
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_IDLE;
        }
        if (action->time && follow->path && !follow->path->IsBlocked() && !follow->path->IsFailed())
        {
            pos = GetFrame()->GetWorldPos();
            other = follow->target->GetFrame()->GetWorldPos();
            diff = other - pos;
            // The radius's square written at each use, as PS2 has it (VC6 keeps it on the FPU stack)
            float dist_sq = diff.Magnitude2();
            bool run = 3.0f * (follow->dist * follow->dist) < dist_sq;
            if (follow->flags & FOLLOWF_RUN)
                run = true;
            if ((dist_sq < follow->dist * follow->dist && GetSensors()->isVisible(follow->target)) ||
                (dist_sq < 4.0f && !GetSensors()->isVisible(follow->target)) || dist_sq < 0.36f)
            {
                if (follow->flags & FOLLOWF_RETURN)
                {
                    AIManager.follow.DelFollower(follow->target);
                    return ACTIONRES_DONE;
                }
                return ACTIONRES_IDLE;
            }
            float dest_dist_sq = 666666.0f;
            if (follow->path->GetDestination(v_2c))
            {
                diff = v_2c - other;
                dest_dist_sq = diff.Magnitude2();
            }
            if (dest_dist_sq > follow->dist * follow->dist)
            {
                follow->path->Destroy();
                delete follow->path;
                follow->path = 0;
                AIManager.wayfind.FindWaySHORTEST(pos, other, follow->way_mode, false);
                follow->path = AIManager.wayfind.GetOptimalPath();
                if (!follow->path)
                {
                    action_manager.DeriveJob(
                        action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2500, 0, 0));
                    return ACTIONRES_BUSY;
                }
                follow->path->GetNextNormalWaypoint(pos, false);
                action->time = act_mission->GetGame()->GetGameTime();
            }
            follow->path->Tick(time, this, run, true);
            follow->path->Update(this);
            if (follow->path->GetState() == AIPATH_FAILED)
                return ACTIONRES_BUSY;
            if (follow->path->special)
            {
                // y cleared before the difference overwrites it (PS2 stores it first too)
                other.y = 0.0f;
                other = follow->path->special->pos - pos;
                check_seg_special_1 *special = follow->path->special;
                float radius = special->radius;
                if (other.Magnitude2() < radius * radius)
                {
                    if (!special->actor)
                        follow->path->special->actor = act_mission->FindActorByName(special->name);
                    follow->path->special = 0;
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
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
            float dist_sq = diff.Magnitude2();
            float radius = follow->dist + 0.3f;
            if (dist_sq < radius * radius)
            {
                if (follow->flags & FOLLOWF_RETURN)
                {
                    AIManager.follow.DelFollower(follow->target);
                    return ACTIONRES_DONE;
                }
                return ACTIONRES_IDLE;
            }
            AIManager.wayfind.FindWaySHORTEST(pos, other, follow->way_mode, rerouted);
            AIManager.wayfind.ClearBlockedCons();
            follow->path = AIManager.wayfind.GetOptimalPath();
            if (!follow->path)
            {
                action_manager.DeriveJob(
                    action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2500, 0, 0));
                return ACTIONRES_BUSY;
            }
            follow->path->GetNextNormalWaypoint(pos, false);
            action->time = act_mission->GetGame()->GetGameTime();
        }
        if (follow->path->GetState() != AIPATH_END)
        {
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        }
        if (follow->flags & FOLLOWF_RETURN)
        {
            AIManager.follow.DelFollower(follow->target);
            return ACTIONRES_DONE;
        }
        return ACTIONRES_IDLE;
    }

    case AIACTION_TURNTO:
    {
        ai_turnto_params *turn = (ai_turnto_params *)action->params;
        other = turn->target->GetFrame()->GetWorldPos();
        if (!HumanLookTo(this, other, kind, true, true))
            return ACTIONRES_IDLE;
        *flags &= ~ACTIONSF_BREATHE;
        return ACTIONRES_BUSY;
    }

    case AIACTION_FIRE:
    {
        ai_fire_params *fire = (ai_fire_params *)action->params;
        S_vector to_target;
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
            (cur_command < instructions.size() && instructions[cur_command].command == CMD_ENTITY_ACTION_FOLLOW))
        {
            C_human *player = act_mission->GetGame()->GetPlayer();
            if (car && !player->GetCar() && car->GetOwner(0) == this)
            {
                pos = player->GetFrame()->GetWorldPos() - GetFrame()->GetWorldPos();
                if (pos.Magnitude2() < 4.0f)
                    Do_ClimbInCarLR();
                return ACTIONRES_BUSY;
            }
            if (player && GetCar() != player->GetCar())
            {
                action_manager.DeriveJob(
                    action_manager.NewFollow(player, 1.0f, ENTITY_AI_WEBF, FOLLOWF_TO_PLAYER, 0, 0));
                AIManager.follow.AddFollower(this, player);
                return ACTIONRES_BUSY;
            }
        }
        WeaponChoose();
        can_fire = WeaponGetReady() > 0.9999f ? false : true;
        if (!WeaponIsArmed())
        {
            if (car)
            {
                Do_Aimed(false);
                return ACTIONRES_BUSY;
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
        visible_ok = true;
        if (faction == ENTITY_FACTION_POLICE)
        {
            ai_police_action *police = AIManager.police.MamCisloDejAkci(police_action_id);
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
                return ACTIONRES_DONE;
            car->OpenWindow(seat, false);
            return ACTIONRES_DONE;
        }
        uint since;
        bool recent;
        if (log)
        {
            uint seen = log->seen_time;
            uint limit = (car ? 2000 : 0) + 1000;
            since = act_mission->GetGame()->GetGameTime() - seen;
            if (visible_ok && seen == 0)
                visible_ok = GetSensors()->isVisible(fire->target);
            recent = since < limit && visible_ok;
        }
        else
        {
            since = 30000;
            recent = false;
        }
        if (car && !can_fire)
        {
            Do_Aimed(false);
            Do_Reload();
            return ACTIONRES_BUSY;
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
                margin = fire->dist * fire->dist - diff.Magnitude2();
            else
                margin = WeaponGetMaxRange() * WeaponGetMaxRange() - diff.Magnitude2();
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
                v_84 = car->GetModelRight();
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
                        return ACTIONRES_BUSY;
                    }
                    if (!car->GetOwner(seat - 1))
                        Do_ClimbInCarLR();
                    return ACTIONRES_BUSY;
                }
                if (dot < 0.25f)
                {
                    use_v_6c = true;
                    to_target = v_6c;
                    v_6c = GetFrame()->GetWorldDir();
                    if (v_6c.Dot(to_target) < 0.0f)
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
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            if (car)
            {
                Do_Aimed(true);
                if (use_v_6c)
                    SetThrowDir(v_6c);
                else
                    SetThrowDir(v_2c);
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            if (aimed)
                return ACTIONRES_BUSY;
            if (!Can_Aimed())
                return ACTIONRES_BUSY;
            Do_Aimed(true);
            return ACTIONRES_BUSY;
        }
        if ((car && since > 2000) || since > 4000)
            Do_Aimed(false);
        if (since <= 10000 || !car)
            return ACTIONRES_BUSY;
        car->OpenWindow(seat, false);
        return ACTIONRES_BUSY;
    }

    case AIACTION_POSETO:
    {
        // Aims at the point 1.5 above the actor's position, from half a second after the job began
        ai_poseto_params *params = (ai_poseto_params *)action->params;

        if (act_mission->GetGame()->GetGameTime() - action->time > 500)
        {
            v_2c = params->actor->GetFrame()->GetWorldPos() + S_vector(0.0f, 1.5f, 0.0f);
            if (aimed)
                return PoseSetPoseAimed(v_2c) ? 2 : 3;
            return PoseSetPoseNormal(v_2c) ? 2 : 3;
        }
        return ACTIONRES_BUSY;
    }

    case AIACTION_OPENDOOR:
    {
        // Opens the door
        ai_opendoor_params *params = (ai_opendoor_params *)action->params;

        *flags &= ~ACTIONSF_BREATHE;
        if (!params->door)
            return ACTIONRES_DONE;
        switch (params->door->GetState())
        {
        case C_door::STATE_OPEN:
            return ACTIONRES_DONE;
        case C_door::STATE_CLOSED:
        case C_door::STATE_CLOSING:
            params->door->SetState(C_door::STATE_OPENING, this, true, true);
            return ACTIONRES_BUSY;
        case C_door::STATE_OPENING:
            return ACTIONRES_IDLE;
        }
        return 0;
    }

    case AIACTION_FOLLOWLINK:
    {
        ai_followlink_params *params = (ai_followlink_params *)action->params;
        int seat;

        if (params->flags & FOLLOWLINK_DONE)
            return ACTIONRES_DONE;
        if (params->flags & FOLLOWLINK_RAIL)
        {
            params->flags |= FOLLOWLINK_DONE;
            action_manager.AddJob(action_manager.NewFollowInRail(params->human, this, 0));
            return ACTIONRES_BUSY;
        }
        if (params->flags & FOLLOWLINK_NEAR)
        {
            diff = params->human->GetFrame()->GetWorldPos() - GetFrame()->GetWorldPos();
            if (diff.Magnitude2() < params->dist_sq)
                return ACTIONRES_DONE;
        }
        if (!params->human->GetCar())
        {
            if (params->flags & FOLLOWLINK_LOCKED)
                params->rail->Unlock();
            return ACTIONRES_DONE;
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
            return ACTIONRES_BUSY;
        }

        if (action->time && params->path && !params->path->IsBlocked() && !params->path->IsFailed())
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
            if (other.Magnitude2() < 1.0f)
            {
                Use_Actor(params->human->GetCar(), HUMAN_USE_IN, seat, 0);
                AIManager.follow.Event(0, this);
                if (params->human->GetCar()->GetType() != ACTOR_RAILWAY)
                    goto fail;
                params->flags |= FOLLOWLINK_RAIL;
                if (params->flags & FOLLOWLINK_LOCKED)
                    params->rail->Unlock();
                return ACTIONRES_BUSY;
            }
            other = diff - v_2c;
            if (other.Magnitude2() < 1.0f)
            {
                params->path->Tick(time, this, true, true);
                params->path->Update(this);
                if (params->path->GetState() == AIPATH_FAILED)
                    return ACTIONRES_BUSY;
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            params->path->Destroy();
            delete params->path;
            params->path = NULL;
            AIManager.wayfind.FindWaySHORTEST(pos, v_2c, params->way_mode, false);
            params->path = AIManager.wayfind.GetOptimalPath();
            if (params->path)
            {
                params->path->GetNextNormalWaypoint(pos, false);
                action->time = act_mission->GetGame()->GetGameTime();
                *flags &= ~ACTIONSF_BREATHE;
            }
            else
            {
                action_manager.DeriveJob(action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2500, 0, 0));
            }
            return ACTIONRES_BUSY;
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
        AIManager.wayfind.FindWaySHORTEST(pos, other, params->way_mode, rerouted);
        AIManager.wayfind.ClearBlockedCons();
        params->path = AIManager.wayfind.GetOptimalPath();
        if (params->path)
        {
            params->path->GetNextNormalWaypoint(pos, false);
            action->time = act_mission->GetGame()->GetGameTime();
            *flags &= ~ACTIONSF_BREATHE;
            params->path->Update(this);
        }
        else
        {
            action_manager.DeriveJob(action_manager.NewBlockedWay(act_mission->GetGame()->GetGameTime() + 2500, 0, 0));
            return ACTIONRES_BUSY;
        }
        if (!(params->flags & FOLLOWLINK_STARTED) || params->rail)
            return ACTIONRES_BUSY;
        if (params->human->GetCar()->GetType() == ACTOR_RAILWAY)
        {
            params->rail = (C_railway *)params->human->GetCar();
            params->rail->Lock();
            params->flags |= FOLLOWLINK_LOCKED;
        }
        if (params->human->GetCar()->GetType() != ACTOR_CAR)
            return ACTIONRES_BUSY;
        params->rail = (C_railway *)params->human->GetCar();
        params->flags |= FOLLOWLINK_CAR;
        return ACTIONRES_BUSY;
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
        uint sniff_time;

        params->timer += time;
        if ((script_flags & ESCRIPTF_FOLLOWPLAYER) ||
            (cur_command < instructions.size() && instructions[cur_command].command == CMD_ENTITY_ACTION_FOLLOW))
        {
            C_human *player = act_mission->GetGame()->GetPlayer();
            if (player)
            {
                C_car *car = GetCar();
                if (player->GetCar() != car)
                {
                    action_manager.DeriveJob(
                        action_manager.NewFollow(player, 1.0f, ENTITY_AI_WEBF, FOLLOWF_TO_PLAYER, NULL, 0));
                    AIManager.follow.AddFollower(this, player);
                    return ACTIONRES_BUSY;
                }
            }
        }
        if (GetCar())
        {
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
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
                action_manager.AddJob(action_manager.NewFreeze(6000 + rnd(4000), rnd(3), 0));
                return ACTIONRES_BUSY;
            }
            if (seen)
            {
                pos = GetFrame()->GetWorldPos();
                other = params->actor->GetFrame()->GetWorldPos();
                diff = other - pos;
                dist = params->dist;
                if (diff.Magnitude2() < dist * dist)
                {
                    if (action->time < act_mission->GetGame()->GetGameTime())
                        goto repath;
                }
                else if (params->last_shock & 8)
                    goto done_clear;
            }
            PoseNullRotate();
            if (params->path->special)
            {
                other.y = 0.0f;
                other = params->path->special->pos - pos;
                if (other.Magnitude2() < params->path->special->radius * params->path->special->radius)
                {
                    if (!params->path->special->actor)
                        params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                    params->path->special = NULL;
                    goto finish;
                }
            }
            if (rnd(300) == 111)
                Do_ShockStumble();
            params->path->Tick(time, this, true, true);
            params->path->Update(this);
            if (params->path->GetState() == AIPATH_END)
            {
                params->path->Destroy();
                delete params->path;
                params->path = NULL;
                action->time = act_mission->GetGame()->GetGameTime() + 3000;
            }
            *flags &= ~ACTIONSF_BREATHE;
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
            if (AIManager.wayfind.FindWayRUNAWAY_V1(other, pos, params->dist, params->way_mode, true))
            {
                params->path = AIManager.wayfind.GetOptimalPath();
                params->path->GetNextNormalWaypoint(pos, false);
                action->time = act_mission->GetGame()->GetGameTime() + 2000;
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
            if (diff.Magnitude2() < dist * dist)
            {
                if (!heard)
                {
                    switch (params->last_shock)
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
                params->last_shock = 0;
            repath:
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                if (AIManager.wayfind.FindWayRUNAWAY_V1(other, pos, params->dist, params->way_mode, true))
                {
                    params->path = AIManager.wayfind.GetOptimalPath();
                    params->path->GetNextNormalWaypoint(pos, false);
                    action->time = act_mission->GetGame()->GetGameTime() + 5000;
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
                if (action->result != 2 || kind)
                    return ACTIONRES_BUSY;
                PoseNullRotate();
                action_manager.SignalToChilds(1, action->uid);
                return ACTIONRES_BUSY;
            }
            return ACTIONRES_IDLE;
        }
        if (params->last_shock & 8)
        {
        done_clear:
            ClearAnimSet();
            return ACTIONRES_DONE;
        }
        // every way through the look-arounds ends in the one return 2 below (PS2 branches them all to one)
        if (!kind)
        {
            if (action->result != 2)
            {
                bool backwards = rnd(2) == 1;
                diff = GetFrame()->GetWorldDir();
                action_manager.NewIdle(action_manager.NewBackLook(diff, 4000, backwards, action->uid));
            }
            else if (!action_manager.hasIdle(action) && (uint)rnd(params->look_wait) < params->timer)
            {
                ai_action *idle;

                switch (rnd(3))
                {
                case 0:
                    diff = GetFrame()->GetWorldDir();
                    idle = action_manager.NewBackLook(diff, 3000, true, action->uid);
                    params->last_shock = 0;
                    break;
                case 1:
                    v_2c = GetFrame()->GetWorldDir();
                    diff = v_2c.Cross(world_up);
                    diff.x += v_2c.x * 0.1f;
                    diff.z += v_2c.z * 0.1f;
                    idle = action_manager.NewSideLook(diff, 1.0f, 2000, action->uid);
                    params->last_shock = 1;
                    break;
                case 2:
                    v_2c = GetFrame()->GetWorldDir();
                    diff = -v_2c.Cross(world_up);
                    diff.x += v_2c.x * 0.1f;
                    diff.z += v_2c.z * 0.1f;
                    idle = action_manager.NewSideLook(diff, 1.0f, 2000, action->uid);
                    params->last_shock = 2;
                    break;
                }
                action_manager.AddIdle(idle);
                params->timer = 0;
            }
        }
        return ACTIONRES_IDLE;
    }

    case AIACTION_SIDELOOK:
    {
        // Looks to the side, then straight again
        ai_sidelook_params *params = (ai_sidelook_params *)action->params;

        if (action->flags && (action->flags & AIACTIONF_STOP))
            return ACTIONRES_DONE;
        if (act_mission->GetGame()->GetGameTime() <= action->time)
            return ACTIONRES_BUSY;
        switch (params->state)
        {
        case 0:
            v_2c = neck->GetWorldPos() + params->pos * 10.0f;
            if (aimed)
                PoseSetPoseAimed(v_2c);
            else
                PoseSetPoseNormal(v_2c);
            params->state = 1;
            action->time = act_mission->GetGame()->GetGameTime() + params->duration;
            return ACTIONRES_BUSY;
        case 1:
            PoseNullRotate();
            return ACTIONRES_DONE;
        }
        return 0;
    }

    case AIACTION_BACKLOOK:
    {
        // Looks behind it and to the other side, then straight again
        ai_backlook_params *params = (ai_backlook_params *)action->params;

        if (action->flags && (action->flags & AIACTIONF_STOP))
            return ACTIONRES_DONE;
        if (act_mission->GetGame()->GetGameTime() <= action->time)
            return ACTIONRES_IDLE;
        switch (params->state)
        {
        case 0:
            v_2c = neck->GetWorldPos() + params->pos;
            if (HumanLookTo(this, v_2c, kind, true, false))
            {
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            params->state = 1;
            return ACTIONRES_BUSY;
        case 1:
            v_2c = neck->GetWorldPos() + params->dir * 10.0f;
            if (aimed)
                PoseSetPoseAimed(v_2c);
            else
                PoseSetPoseNormal(v_2c);
            params->state = 2;
            action->time = act_mission->GetGame()->GetGameTime() + params->duration;
            return ACTIONRES_BUSY;
        case 2:
            PoseNullRotate();
            params->state = 3;
            return ACTIONRES_BUSY;
        case 3:
            v_2c = neck->GetWorldPos() - params->dir;
            if (!HumanLookTo(this, v_2c, kind, true, false))
                return ACTIONRES_DONE;
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        }
        return 0;
    }

    case AIACTION_UNLINK:
    {
        // Leaves the car (and the rail vehicle) the entity is in
        if (!GetCar())
            return ACTIONRES_DONE;
        if (GetCar()->GetType() == ACTOR_CAR)
        {
            C_car *car = GetCar();

            AIManager.follow.Event(1, this);
            if (!(car->GetSpeed() < 0.5f))
                return ACTIONRES_BUSY;
        }
        Use_Actor(GetCar(), HUMAN_USE_OUT, 0, 0);
        if (!(script_flags & ESCRIPTF_FOLLOWPLAYER) &&
            !(cur_command < instructions.size() && instructions[cur_command].command == CMD_ENTITY_ACTION_FOLLOW))
            return ACTIONRES_DONE;
        act_mission->GetGame()->GetPlayer();
        GetLogs()->LooseDistant();
        return ACTIONRES_DONE;
    }

    case AIACTION_RUNCLOSERTO:
    {
        ai_runcloserto_params *params = (ai_runcloserto_params *)action->params;
        bool found;
        pos = GetFrame()->GetWorldPos();
        other = params->actor->GetFrame()->GetWorldPos();
        diff = other - pos;
        if (diff.Magnitude2() < params->end_dist_sq)
        {
            if (params->flags & RUNCLOSERF_END_NEAR)
                return ACTIONRES_DONE;
            if (params->path)
            {
                params->path->Destroy();
                delete params->path;
                params->path = 0;
            }
            return ACTIONRES_IDLE;
        }
        if (params->path && !params->path->IsBlocked() && !params->path->IsFailed())
        {
            v_2c = other - params->pos;
            if (act_mission->GetGame()->GetGameTime() > action->time && v_2c.Magnitude2() > 4.0f)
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
            if (other.Magnitude2() < radius * radius)
            {
                if (!params->path->special->actor)
                    params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                params->path->special = 0;
                goto runcloser_end;
            }
        }
        params->path->Tick(time, this, params->flags & RUNCLOSERF_RUN, false);
        params->path->Update(this);
        if (params->path->GetState() == AIPATH_END)
        {
            params->path->Destroy();
            delete params->path;
            params->path = 0;
            action->time = act_mission->GetGame()->GetGameTime() + 3000;
        }
        else
        {
            if (params->path->GetState() == AIPATH_FAILED)
                return ACTIONRES_BUSY;
            *flags &= ~ACTIONSF_BREATHE;
        }
    runcloser_end:
        if (action->result == 2 && !kind)
        {
            PoseNullRotate();
            action_manager.SignalToChilds(1, action->uid);
        }
        return ACTIONRES_BUSY;
    runcloser_blocked:
        if (params->path->HasBlockedCon())
            AddBlockedCon(&params->path->blocked);
        params->path->Destroy();
        delete params->path;
        params->path = 0;
        AIManager.wayfind.SetBlockedCons(&blocked_cons);
        if (params->actor->GetType() != ACTOR_ENTITY && params->actor->GetType() != ACTOR_PLAYER)
            found = AIManager.wayfind.FindWayFORWARD_V2(pos, other, params->end_dist_sq, params->way_mode, true);
        else
            found = AIManager.wayfind.FindWayFORWARD_V3(pos, other, this, (C_human *)params->actor,
                params->end_dist_sq, params->way_mode, true);
        if (found)
        {
            params->path = AIManager.wayfind.GetOptimalPath();
            params->path->GetNextNormalWaypoint(pos, false);
            action->time = act_mission->GetGame()->GetGameTime() + 5000;
            params->pos = other;
            AIManager.wayfind.ClearBlockedCons();
        }
        else
        {
            action->time = act_mission->GetGame()->GetGameTime() + 2000;
            AIManager.wayfind.ClearBlockedCons();
        }
        goto runcloser_end;
    runcloser_repath:
        if (params->actor->GetType() != ACTOR_ENTITY && params->actor->GetType() != ACTOR_PLAYER)
            found = AIManager.wayfind.FindWayFORWARD_V2(pos, other, params->end_dist_sq, params->way_mode, false);
        else
            found = AIManager.wayfind.FindWayFORWARD_V3(pos, other, this, (C_human *)params->actor,
                params->end_dist_sq, params->way_mode, false);
        if (found)
        {
            params->path = AIManager.wayfind.GetOptimalPath();
            params->path->GetNextNormalWaypoint(pos, false);
            action->time = act_mission->GetGame()->GetGameTime() + 5000;
            params->pos = other;
        }
        else
            action->time = act_mission->GetGame()->GetGameTime() + 5000;
        goto runcloser_end;
    }

    case AIACTION_LOOKAROUND:
    {
        ai_lookaround_params *params = (ai_lookaround_params *)action->params;
        S_vector dir;
        if (GetCar())
            return ACTIONRES_BUSY;
        uint elapsed = act_mission->GetGame()->GetGameTime() - action->time;
        if (rnd(params->wait_max) < elapsed)
        {
            switch (rnd(3))
            {
            case 0:
                {
                    int back = rnd(1);
                    dir = GetFrame()->GetWorldDir();
                    action_manager.AddIdle(action_manager.NewBackLook(dir, 2000, back != 0, action->uid));
                    action->time = act_mission->GetGame()->GetGameTime();
                }
                return ACTIONRES_IDLE;
            case 1:
                dir = GetFrame()->GetWorldDir();
                dir = dir.Cross(world_up);
                action_manager.AddIdle(action_manager.NewSideLook(dir, 1.0f, 2000, action->uid));
                action->time = act_mission->GetGame()->GetGameTime();
                return ACTIONRES_IDLE;
            case 2:
                dir = GetFrame()->GetWorldDir();
                dir = dir.Cross(world_up);
                dir *= -1.0f;
                action_manager.AddIdle(action_manager.NewSideLook(dir, 1.0f, 2000, action->uid));
                action->time = act_mission->GetGame()->GetGameTime();
                return ACTIONRES_IDLE;
            }
        }
        return ACTIONRES_IDLE;
    }

    case AIACTION_FREEZE:
    {
        ai_freeze_params *params = (ai_freeze_params *)action->params;
        uint now = act_mission->GetGame()->GetGameTime();
        if (GetCar())
        {
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        }
        if (action->time < now && !isHearedShooting(now, 2000))
        {
            Do_ShockUp();
            ClearAnimSet();
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_DONE;
        }
        if (params->stage < 3)
        {
            SetAnimSetPanic();
            Do_ShockDown(params->stage);
            params->stage += 3;
        }
        else if (anim_id == 1)
            params->stage -= 3;
        *flags &= ~ACTIONSF_BREATHE;
        return ACTIONRES_BUSY;
    }

    case AIACTION_CLOSEDOOR:
    {
        ai_closedoor_params *params = (ai_closedoor_params *)action->params;
        *flags &= ~ACTIONSF_BREATHE;
        if (!params->door)
            return ACTIONRES_DONE;
        if (action->time + 2000 > act_mission->GetGame()->GetGameTime())
            return ACTIONRES_IDLE;
        if (action->time + 5000 < act_mission->GetGame()->GetGameTime())
            return ACTIONRES_DONE;
        pos = GetFrame()->GetWorldPos();
        other = params->door->GetFrame()->GetWorldPos();
        diff = other - pos;
        dist = diff.Magnitude2();
        if (dist > 9.0f)
            return ACTIONRES_DONE;
        if (dist < 2.0f)
            return ACTIONRES_IDLE;
        switch (params->door->GetState())
        {
        case C_door::STATE_OPEN:
            params->door->SetState(C_door::STATE_CLOSING, this, true, true);
            return ACTIONRES_BUSY;
        case C_door::STATE_CLOSED:
        case C_door::STATE_CLOSING:
            return ACTIONRES_DONE;
        case C_door::STATE_OPENING:
            return ACTIONRES_IDLE;
        }
        return 0;
    }

    case AIACTION_UNKNOWN_E:
        if (*(int *)action->params == 0)
            return ACTIONRES_DONE;       // the original jumps to 0x511923, the `return 1` that ends case 0x1d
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
            return ACTIONRES_DONE;
        if (!params->car->GetPlacementFromTCK1(params->seat, place_pos, place_dir, false))
            return ACTIONRES_DONE;
        if ((params->flags & MOVETOCARF_TIMED) && (params->flags >> 16) > 20000)
            params->flags |= MOVETOCARF_GIVE_UP;
        place_delta = GetFrame()->GetWorldPos() - place_pos;
        delta_2d.x = place_delta.x;
        delta_2d.y = place_delta.z;
        if (delta_2d.Square() < params->end_dist_sq)
        {
            if (HumanLookTo(this, place_pos + place_dir, time, true, false))
            {
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            return ACTIONRES_DONE;
        }
        if (action->time && params->path && !params->path->IsBlocked() && !params->path->IsFailed())
        {
            place_delta = place_pos - params->pos;
            params->pos = place_pos;
            if (!(place_delta.Magnitude2() > params->end_dist_sq))
            {
                if (params->path->specnodes.size() != 0 || params->path->stuck_count > 5)
                {
                    uint spent = params->flags >> 16;
                    params->flags &= 0xffff;
                    params->flags |= (spent + time) << 16;
                }
                params->path->Tick(time, this, params->flags & MOVETOCARF_RUN, true);
                params->path->Update(this);
                if (params->path->special)
                {
                    other.y = 0.0f;
                    other = params->path->special->pos - pos;
                    float radius = params->path->special->radius;
                    if (other.Magnitude2() < radius * radius)
                    {
                        if (!params->path->special->actor)
                            params->path->special->actor =
                                act_mission->FindActorByName(params->path->special->name);
                        params->path->special = 0;
                        return ACTIONRES_BUSY;
                    }
                }
                if (params->path->GetState() != AIPATH_END)
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
                }
                if (params->path)
                {
                    params->path->Destroy();
                    delete params->path;
                    params->path = 0;
                }
                return ACTIONRES_BUSY;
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
                AIManager.wayfind.FindWaySHORTEST(pos, place_pos, params->way_mode, true);
                params->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                action->time = act_mission->GetGame()->GetGameTime();
                if (!params->path)
                    return ACTIONRES_BUSY;
                params->path->GetNextNormalWaypoint(pos, false);
                return ACTIONRES_BUSY;
            }
            if (!(params->path && params->path->IsFailed()))
            {
                if (action->time + 1000 >= act_mission->GetGame()->GetGameTime())
                    return ACTIONRES_BUSY;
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
        found = AIManager.wayfind.FindWaySHORTEST(pos, place_pos, params->way_mode, false);
        if (found)
        {
            params->path = AIManager.wayfind.GetOptimalPath();
            if (params->path)
                params->path->GetNextNormalWaypoint(pos, false);
        }
        action->time = act_mission->GetGame()->GetGameTime();
        return ACTIONRES_BUSY;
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
            action->time = act_mission->GetGame()->GetGameTime();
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
                if (hit->flags & COLLHF_DYNAMIC)
                {
                    C_actor *owner = hit->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_2->flags & COLLHF_DYNAMIC)
                {
                    C_actor *owner = hit_2->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_3->flags & COLLHF_DYNAMIC)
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
                if (hit->flags & COLLHF_DYNAMIC)
                {
                    C_actor *owner = hit->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_2->flags & COLLHF_DYNAMIC)
                {
                    C_actor *owner = hit_2->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_3->flags & COLLHF_DYNAMIC)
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
                if (hit->flags & COLLHF_DYNAMIC)
                {
                    C_actor *owner = hit->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_2->flags & COLLHF_DYNAMIC)
                {
                    C_actor *owner = hit_2->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_3->flags & COLLHF_DYNAMIC)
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
                if (hit->flags & COLLHF_DYNAMIC)
                {
                    C_actor *owner = hit->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_2->flags & COLLHF_DYNAMIC)
                {
                    C_actor *owner = hit_2->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
                if (hit_3->flags & COLLHF_DYNAMIC)
                {
                    C_actor *owner = hit_3->owner;
                    if (owner && owner->GetType() == ACTOR_ENTITY)
                        ((C_entity *)owner)->Event(this, ENTITY_EVENT_STEP_AWAY, 0);
                }
            }
            return ACTIONRES_DONE;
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
            return ACTIONRES_DONE;
        }
        dir = params->pos - GetFrame()->GetWorldPos();
        if (dir.Magnitude2() > 1.0f)
            return ACTIONRES_DONE;
        if (action->time && action->time + 1800 < act_mission->GetGame()->GetGameTime())
        {
            Do_Breath();
            return ACTIONRES_DONE;
        }
        *flags &= ~ACTIONSF_BREATHE;
        return ACTIONRES_BUSY;
    }

    case AIACTION_STRAFE:
    {
        // pos, other and v_2c: the place (a little above), the direction and the side's test move
        ai_strafe_params *p = (ai_strafe_params *)action->params;
        if (p->flags & STRAFEF_DISTANCE) {
            pos = GetFrame()->GetWorldPos() - p->pos;
            if (pos.Magnitude2() - p->radius_sq > 0.0f)
                goto strafe_end;
            if (act_mission->GetGame()->GetGameTime() > p->duration + action->time)
                goto strafe_end;
        } else {
            if (act_mission->GetGame()->GetGameTime() > p->duration + action->time)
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
                    int hit = gifCollision.TestSphereB(pos, v_2c, 0.3f, NULL, NULL, STRAFE_COLL_FLAGS, 0);
                    gifCollision.DynSetNextCollOwner(NULL, NULL);
                    if (hit)
                        goto strafe_end;
                } else if (p->flags & STRAFEF_RIGHT) {
                    v_2c = UpCross(other);
                    v_2c *= 0.6f;
                    gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                    int hit = gifCollision.TestSphereB(pos, v_2c, 0.3f, NULL, NULL, STRAFE_COLL_FLAGS, 0);
                    gifCollision.DynSetNextCollOwner(NULL, NULL);
                    if (hit)
                        goto strafe_end;
                } else if (p->flags & STRAFEF_FRONT) {
                    other *= 0.6f;
                    gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                    int hit = gifCollision.TestSphereB(pos, other, 0.3f, NULL, NULL, STRAFE_COLL_FLAGS, 0);
                    gifCollision.DynSetNextCollOwner(NULL, NULL);
                    if (hit)
                        goto strafe_end;
                } else if (p->flags & STRAFEF_BACK) {
                    other *= 0.6f;
                    gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                    int hit = gifCollision.TestSphereB(pos, -other, 0.3f, NULL, NULL, STRAFE_COLL_FLAGS, 0);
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
            // Go_Back has no run flag, both branches call it (PS2 too)
            if (p->flags & STRAFEF_RUN)
                Go_Back();
            else
                Go_Back();
        }
        *flags &= ~ACTIONSF_BREATHE;
        return ACTIONRES_BUSY;
    strafe_end:
        if (p->flags & STRAFEF_STANDUP)
            Do_Crouched(false);
        return ACTIONRES_DONE;
    }

    case AIACTION_JUMP:
    {
        // pos, other and v_2c: the place (a little above), the direction and the move to test
        ai_jump_params *p = (ai_jump_params *)action->params;
        if (p->flags & JUMPF_DONE) {
            if (p->flags & JUMPF_STANDUP)
                Do_Crouched(false);
            if (IsReady())
                return ACTIONRES_DONE;
        }
        if (p->flags & JUMPF_LEFT) {
            Do_Crouched(true);
            if (p->flags & JUMPF_TESTCOL) {
                pos = GetFrame()->GetWorldPos();
                pos.y += 0.5f;
                other = GetFrame()->GetWorldDir();
                v_2c = CrossUp(other) * 1.25f;
                gifCollision.DynSetNextCollOwnerMult(colls, num_colls, NULL);
                int hit = gifCollision.TestSphereB(pos, v_2c, 0.2f, NULL, NULL, DYNCOLLF_UPPER, 0);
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
                int hit = gifCollision.TestSphereB(pos, v_2c, 0.25f, NULL, NULL, DYNCOLLF_UPPER, 0);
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
                int hit = gifCollision.TestSphereB(pos, v_2c, 0.25f, NULL, NULL, DYNCOLLF_UPPER, 0);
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
        *flags &= ~ACTIONSF_BREATHE;
        return ACTIONRES_BUSY;
    }

    case AIACTION_CORNERLOOK:
    {
        ai_corner_params *p = (ai_corner_params *)action->params;
        switch (p->state) {
        case 2:
            return ACTIONRES_DONE;
        case 1:
            *flags &= ~(ACTIONSF_BREATHE | ACTIONSF_FORCED_BEFORE);
            *flags |= ACTIONSF_FORCED;
            if (IsReady()) {
                p->state = 2;
                return ACTIONRES_BUSY;
            }
            if (p->flags & CORNERF_WATCH) {
                if (GetSensors()->isVisible(p->target)) {
                    Force_CanWorking();
                    return ACTIONRES_DONE;
                }
            }
            return ACTIONRES_BUSY;
        case 0:
            Do_CornerView(p->view);
            p->state = 1;
            *flags &= ~(ACTIONSF_BREATHE | ACTIONSF_FORCED_BEFORE);
            *flags |= ACTIONSF_FORCED;
            return ACTIONRES_BUSY;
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
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_DONE;
        case 1:
            *flags &= ~(ACTIONSF_BREATHE | ACTIONSF_FORCED_BEFORE);
            *flags |= ACTIONSF_FORCED;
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
            return ACTIONRES_BUSY;
        case 0:
            if (!weapon_model) {
                *flags &= ~(ACTIONSF_BREATHE | ACTIONSF_FORCED_BEFORE);
                *flags |= ACTIONSF_FORCED;
                p->state = 2;
                return ACTIONRES_BUSY;
            }
            Do_CornerFire(p->view);
            p->state = 1;
            *flags &= ~(ACTIONSF_BREATHE | ACTIONSF_FORCED_BEFORE);
            *flags |= ACTIONSF_FORCED;
            return ACTIONRES_BUSY;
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
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_DONE;
        case 1:
            *flags &= ~(ACTIONSF_BREATHE | ACTIONSF_FORCED_BEFORE);
            *flags |= ACTIONSF_FORCED;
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
                    return ACTIONRES_BUSY;
                }
            }
            if (IsReady())
                p->state = 2;
            return ACTIONRES_BUSY;
        case 0:
            if (!weapon_model) {
                *flags &= ~(ACTIONSF_BREATHE | ACTIONSF_FORCED_BEFORE);
                *flags |= ACTIONSF_FORCED;
                p->state = 2;
                return ACTIONRES_BUSY;
            }
            Do_CornerFireAimed(p->view);
            p->state = 1;
            *flags &= ~(ACTIONSF_BREATHE | ACTIONSF_FORCED_BEFORE);
            *flags |= ACTIONSF_FORCED;
            return ACTIONRES_BUSY;
        }
        return 0;
    }

    case AIACTION_CORNERTAKEPOS:
    {
        // pos: the target's place (a little above), other: the human's, v_2c the way to the corner, diff the way to the hand
        ai_cornertakepos_params *p = (ai_cornertakepos_params *)action->params;
        if (p->info.corner->user && p->info.corner->user != this
            && p->info.corner->use_time + 5000 > act_mission->GetGame()->GetGameTime()) {
            GetFightModes()->PrefferMode(2, -5.0f);
            GetFightModes()->RequestFinishMode(2);
            return ACTIONRES_DONE;
        }
        p->info.corner->user = this;
        p->info.corner->use_time = act_mission->GetGame()->GetGameTime();
        switch (p->state) {
        case 0:
            Do_Aimed(false);
            pos = p->target->GetFrame()->GetWorldPos();
            other = GetFrame()->GetWorldPos();
            p->target_pos = pos;
            if (p->info.corner) {
                if (!AIManager.wayfind.hasCornerVisHide(p->info.corner, pos, p->info.pos, p->info.dir,
                        &p->info.side, crouching, 1000.0f)) {
                    GetFightModes()->PrefferMode(1, 1.0f);
                    GetFightModes()->PrefferMode(2, -5.0f);
                    GetFightModes()->RequestFinishMode(2);
                    return ACTIONRES_DONE;
                }
                if (!p->path) {
                    AIManager.wayfind.FindWaySHORTEST(other, p->info.pos, ENTITY_AI_WEBF, false);
                    p->path = AIManager.wayfind.GetOptimalPath();
                    if (!p->path) {
                        GetFightModes()->PrefferMode(2, -5.0f);
                        GetFightModes()->RequestFinishMode(2);
                        return ACTIONRES_DONE;
                    }
                    p->path->GetNextNormalWaypoint(other, false);
                }
            } else {
                if (!AIManager.wayfind.FindWayCORNERNEAR(other, pos, ENTITY_AI_WEBF, &p->info, false)) {
                    GetFightModes()->PrefferMode(2, -5.0f);
                    GetFightModes()->RequestFinishMode(2);
                    return ACTIONRES_DONE;
                }
                p->path = AIManager.wayfind.GetOptimalPath();
                if (!p->path) {
                    HumanLookTo(this, pos, kind, true, false);
                    GetFightModes()->PrefferMode(2, -5.0f);
                    GetFightModes()->RequestFinishMode(2);
                    return ACTIONRES_DONE;
                }
                p->path->GetNextNormalWaypoint(other, false);
            }
            p->state = 1;
            p->time = act_mission->GetGame()->GetGameTime() + 2000;
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;

        case 1:
        {
            pos = p->target->GetFrame()->GetWorldPos();
            other = pos - p->target_pos;
            v_2c = GetFrame()->GetWorldPos() - p->info.pos;
            v_2c.y = 0.0f;
            float moved = other.Magnitude2();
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
            if (v_2c.Magnitude2() < 0.12f) {
                p->state = 2;
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            if (moved > 9.0f && act_mission->GetGame()->GetGameTime() > p->time) {
                *flags &= ~ACTIONSF_BREATHE;
                if (p->path) {
                    p->path->Destroy();
                    delete p->path;
                    p->path = NULL;
                }
                p->state = 0;
                return ACTIONRES_BUSY;
            }
            if (!p->path || p->path->IsBlocked() || p->path->IsFailed()) {
                GetFightModes()->PrefferMode(1, 1.0f);
                GetFightModes()->PrefferMode(2, -5.0f);
                GetFightModes()->RequestFinishMode(2);
                return ACTIONRES_DONE;
            }
            if (p->path->stuck_count > 30) {
                GetFightModes()->PrefferMode(1, 1.0f);
                GetFightModes()->PrefferMode(2, -5.0f);
                GetFightModes()->RequestFinishMode(2);
                return ACTIONRES_DONE;
            }
            Do_Crouched(false);
            p->path->Tick(time, this, true, false);
            p->path->Update(this);
            if (p->path->GetState() == AIPATH_END) {
                *flags &= ~ACTIONSF_BREATHE;
                p->state = 2;
            }
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        }

        case 2:
            Do_Aimed(true);
            other = GetFrame()->GetWorldPos() - p->target_pos;
            other.Normalize();
            v_2c = GetFrame()->GetWorldDir();
            if (other.Dot(v_2c) < -0.1f) {
                Turn_Turn();
                return ACTIONRES_BUSY;
            }
            pos = GetFrame()->GetWorldPos() + other;
            if (HumanLookTo(this, pos, kind, true, false)) {
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            *flags &= ~ACTIONSF_BREATHE;
            p->state = 5;
            return ACTIONRES_BUSY;

        case 3:
            *flags &= ~ACTIONSF_BREATHE;
            switch (p->info.side) {
            case 0:
                Do_CornerBreath(C_human::CORNER_RIGHT);
                return ACTIONRES_BUSY;
            case 1:
                Do_CornerBreath(C_human::CORNER_LEFT);
                return ACTIONRES_BUSY;
            case 2:
                Do_CornerBreath(C_human::CORNER_CROUCH);
                return ACTIONRES_BUSY;
            }
            return ACTIONRES_BUSY;

        case 4:
            switch (p->info.side) {
            case 0:
                action_manager.AddJob(action_manager.NewCornerFire(p->target, 0, 0, C_human::CORNER_RIGHT, 0));
                break;
            case 1:
                action_manager.AddJob(action_manager.NewCornerCoverFire(p->target, 0, 0, C_human::CORNER_LEFT, 0));
                action_manager.AddJob(action_manager.NewCornerFire(p->target, 0, 0, C_human::CORNER_LEFT, 0));
                break;
            case 2:
                action_manager.AddJob(action_manager.NewCornerFire(p->target, 0, 0, C_human::CORNER_CROUCH, 0));
                break;
            }
            p->state = 5;
            return ACTIONRES_BUSY;

        case 5:
            if (Can_Aimed())
                Do_Aimed(true);
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_DONE;
        }
        return 0;
    }

    case AIACTION_CORNERFIGHT:
    {
        ai_cornerfight_params *p = (ai_cornerfight_params *)action->params;
        S_vector enemy_pos;
        S_vector to_enemy;

        if (GetFightModes()->ModeMustFinish(2)) {
            GetFightModes()->FinishMode();
            return ACTIONRES_DONE;
        }
        if (script_flags & ESCRIPTF_BLASTFIRE) {
            if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY) {
                C_car *car = p->target->GetCar();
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
                action_manager.DeriveJob(
                    action_manager.NewFollow(player, 1.0f, ENTITY_AI_WEBF, FOLLOWF_TO_PLAYER, NULL, 0));
                AIManager.follow.AddFollower(this, player);
                return ACTIONRES_BUSY;
            }
        }
        if (faction == ENTITY_FACTION_POLICE) {
            ai_police_action *police_action = AIManager.police.MamCisloDejAkci(police_action_id);
            if (police_action) {
                C_human *enemy = p->target;
                if ((enemy->GetCar() || !police_action->on_foot) && enemy->GetCar() != (C_car *)police_action->suspect_car) {
                    Do_Crouched(false);
                    GetFightModes()->PrefferMode(2, -5.0f);
                    GetFightModes()->PrefferMode(1, -5.0f);
                    GetFightModes()->PrefferMode(0, 5.0f);
                    GetFightModes()->FinishMode();
                    return ACTIONRES_DONE;
                }
            }
        }
        // The corner is the entity's unless another one held it in the last five seconds (the time is stored through
        // the params: the original reloads the corner after the call)
        ai_seg_corner *corner = p->info.corner;
        if (corner->user && corner->user != this &&
            (uint)corner->use_time + 5000 > (uint)act_mission->GetGame()->GetGameTime()) {
            GetFightModes()->FinishMode();
            GetFightModes()->PrefferMode(2, -5.0f);
            return ACTIONRES_DONE;
        }
        corner->user = this;
        p->info.corner->use_time = act_mission->GetGame()->GetGameTime();

        switch (p->state) {
        case CORNERFIGHT_STATE_TAKEPOS:
            if (!p->log)
                p->log = GetLogs()->GetLog(p->target);
            action_manager.DeriveJob(action_manager.NewCornerTakePos(p->target, p->info.corner, 0));
            p->state = CORNERFIGHT_STATE_CHECK;
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        case CORNERFIGHT_STATE_CHOOSE:
        {
            pos = GetFrame()->GetWorldPos();
            other = p->info.pos - pos;
            other.y = 0.0f;
            enemy_pos = p->target->GetFrame()->GetWorldPos();
            to_enemy = enemy_pos - pos;
            float k_dist = 1.0f - to_enemy.Magnitude2() / 100.0f;
            if (k_dist < 0.0f)
                k_dist = 0.0f;
            else if (k_dist > 1.0f)
                k_dist = 1.0f;
            *flags &= ~ACTIONSF_BREATHE;
            if (other.Magnitude2() > 0.25f) {
                p->state = CORNERFIGHT_STATE_CHECK;
                return ACTIONRES_BUSY;
            }
            if (p->flags & CORNERFIGHTF_CROUCH)
                Do_Crouched(true);
            Do_CornerBreath(p->view);
            if (act_mission->GetGame()->GetGameTime() - p->job_time < 2000)
                return ACTIONRES_BUSY;
            p->log_time = p->log->contact_time;
            if (p->log->seen_time > p->log_time)
                p->log_time = p->log->seen_time;
            // Each state's score from CORNERFIGHT_TABLE's row (the rows are the states 0 to 3 and 9); the weapon's
            // readiness is weighed by the fourth row's weight in the first four (the original's slip, PS2 the same)
            float k_wait = ((float)(uint)act_mission->GetGame()->GetGameTime() - p->state_time) / 10000.0f + 0.25f;
            float k_anger = p->log->anger;
            float k_fear = p->log->fear;
            float k_state = ((float)(uint)act_mission->GetGame()->GetGameTime() - p->job_time) / 10000.0f;
            float k_last = ((float)(uint)act_mission->GetGame()->GetGameTime() - p->log_time) / 10000.0f;
            float k_hit = GetFightModes()->GetHitStat(2);
            float k_ready = WeaponGetReady();
            int pick = CORNERFIGHT_STATE_FIRE;
            float best = CORNERFIGHT_TABLE[0][0] * k_anger + CORNERFIGHT_TABLE[0][1] * k_fear +
                CORNERFIGHT_TABLE[0][2] * k_state + CORNERFIGHT_TABLE[0][3] * k_last + CORNERFIGHT_TABLE[0][4] * k_hit +
                CORNERFIGHT_TABLE[0][5] * k_dist + CORNERFIGHT_TABLE[3][6] * k_ready;
            if (p->last_job_state == CORNERFIGHT_STATE_FIRE)
                best -= k_wait * CORNERFIGHT_TABLE[0][7];
            float score = CORNERFIGHT_TABLE[1][0] * k_anger + CORNERFIGHT_TABLE[1][1] * k_fear +
                CORNERFIGHT_TABLE[1][2] * k_state + CORNERFIGHT_TABLE[1][3] * k_last + CORNERFIGHT_TABLE[1][4] * k_hit +
                CORNERFIGHT_TABLE[1][5] * k_dist + CORNERFIGHT_TABLE[3][6] * k_ready;
            if (p->last_job_state == CORNERFIGHT_STATE_COVERFIRE)
                score -= k_wait * CORNERFIGHT_TABLE[1][7];
            if (score > best) {
                best = score;
                pick = CORNERFIGHT_STATE_COVERFIRE;
            }
            score = CORNERFIGHT_TABLE[2][0] * k_anger + CORNERFIGHT_TABLE[2][1] * k_fear +
                CORNERFIGHT_TABLE[2][2] * k_state + CORNERFIGHT_TABLE[2][3] * k_last + CORNERFIGHT_TABLE[2][4] * k_hit +
                CORNERFIGHT_TABLE[2][5] * k_dist + CORNERFIGHT_TABLE[3][6] * k_ready;
            if (p->last_job_state == CORNERFIGHT_STATE_LOOK)
                score -= k_wait * CORNERFIGHT_TABLE[2][7];
            if (score > best) {
                best = score;
                pick = CORNERFIGHT_STATE_LOOK;
            }
            score = CORNERFIGHT_TABLE[3][0] * k_anger + CORNERFIGHT_TABLE[3][1] * k_fear +
                CORNERFIGHT_TABLE[3][2] * k_state + CORNERFIGHT_TABLE[3][3] * k_last + CORNERFIGHT_TABLE[3][4] * k_hit +
                CORNERFIGHT_TABLE[3][5] * k_dist + CORNERFIGHT_TABLE[3][6] * k_ready;
            if (p->last_job_state == CORNERFIGHT_STATE_CHOOSE)
                score -= k_wait * CORNERFIGHT_TABLE[3][7];
            if (score > best) {
                best = score;
                pick = CORNERFIGHT_STATE_CHOOSE;
            }
            score = CORNERFIGHT_TABLE[4][0] * k_anger + CORNERFIGHT_TABLE[4][1] * k_fear +
                CORNERFIGHT_TABLE[4][2] * k_state + CORNERFIGHT_TABLE[4][3] * k_last + CORNERFIGHT_TABLE[4][4] * k_hit +
                CORNERFIGHT_TABLE[4][5] * k_dist + CORNERFIGHT_TABLE[4][6] * k_ready;
            if (p->last_job_state == CORNERFIGHT_STATE_ESCAPE)
                score -= k_wait * CORNERFIGHT_TABLE[4][7];
            if (score > best)
                pick = CORNERFIGHT_STATE_ESCAPE;
            if (p->state != pick && pick != CORNERFIGHT_STATE_CHOOSE)
                p->state_time = act_mission->GetGame()->GetGameTime();
            p->state = pick;
            return ACTIONRES_BUSY;
        }
        case CORNERFIGHT_STATE_CHECK:
        {
            *flags &= ~ACTIONSF_BREATHE;
            pos = p->target->GetFrame()->GetWorldPos();
            if (AIManager.wayfind.hasCornerVisHide(p->info.corner, pos, p->info.pos, p->info.dir, &p->info.side, crouching,
                    1000.0f)) {
                pos = p->info.pos - GetFrame()->GetWorldPos();
                pos.y = 0.0f;
                dist = pos.Magnitude();
                if (dist > 1.0f) {
                    p->state = CORNERFIGHT_STATE_ESCAPE;
                    GetFightModes()->PrefferMode(2, -10.0f);
                    return ACTIONRES_BUSY;
                }
                p->state = CORNERFIGHT_STATE_GOTO_COVER;
                p->flags |= (act_mission->GetGame()->GetGameTime() - (int)(dist * -1.8f)) << 4;
                return ACTIONRES_BUSY;
            }
            GetFightModes()->PrefferMode(1, 1.0f);
            GetFightModes()->PrefferMode(2, -10.0f);
            GetFightModes()->FinishMode();
            return ACTIONRES_DONE;
        }
        case CORNERFIGHT_STATE_GOTO_COVER:
        {
            uint until = p->flags >> 4;
            if (until && (uint)act_mission->GetGame()->GetGameTime() > until) {
                if ((uint)act_mission->GetGame()->GetGameTime() + 2000 <= until) {
                    GetFightModes()->PrefferMode(1, 1.0f);
                    GetFightModes()->PrefferMode(2, -10.0f);
                    GetFightModes()->FinishMode();
                    return ACTIONRES_DONE;
                }
                pos = p->info.pos + p->info.dir;
                if (HumanLookTo(this, pos, kind * 2, true, false)) {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
                }
                p->state = CORNERFIGHT_STATE_STRAFE;
                return ACTIONRES_BUSY;
            }
            other = p->info.pos - GetFrame()->GetWorldPos();
            other.y = 0.0f;
            dist = other.Magnitude();
            if (dist > 1.5f) {
                p->state = CORNERFIGHT_STATE_TAKEPOS;
                return ACTIONRES_BUSY;
            }
            if (dist < 0.3f) {
                p->state = CORNERFIGHT_STATE_FACE;
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            if (!HumanMoveTo(this, p->info.pos, time, true, 0, true, false))
                p->state = CORNERFIGHT_STATE_FACE;
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        }
        case CORNERFIGHT_STATE_SIDESTEP:
        {
            uint until = p->flags >> 4;
            if (until && (uint)act_mission->GetGame()->GetGameTime() > until) {
                GetFightModes()->PrefferMode(1, 1.0f);
                GetFightModes()->PrefferMode(2, -10.0f);
                GetFightModes()->FinishMode();
                return ACTIONRES_DONE;
            }
            pos = p->info.pos - GetFrame()->GetWorldPos();
            pos.y = 0.0f;
            dist = pos.Magnitude();
            if (dist < 0.35f) {
                p->state = CORNERFIGHT_STATE_FACE;
                return ACTIONRES_BUSY;
            }
            // The distance stays on the FPU until the reciprocal is stored for operator*= (0x510d4b).
            inverse_length = 1.0f / dist;
            pos *= inverse_length;
            other = GetFrame()->GetWorldDir();
            v_2c = UpCross(other);
            float side = pos.Dot(v_2c);
            if (side > 0.65f) {
                Go_Right(true);
            } else if (side < -0.65f) {
                Go_Left(true);
            } else {
                p->state = CORNERFIGHT_STATE_GOTO_COVER;
            }
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        }
        case CORNERFIGHT_STATE_FACE:
        {
            uint until = p->flags >> 4;
            if (until && (uint)act_mission->GetGame()->GetGameTime() > until) {
                GetFightModes()->PrefferMode(1, 1.0f);
                GetFightModes()->PrefferMode(2, -10.0f);
                GetFightModes()->FinishMode();
                return ACTIONRES_DONE;
            }
            other = p->info.pos + p->info.dir;
            v_2c = GetFrame()->GetWorldDir();
            v_2c.y = 0.0f;
            v_2c.Normalize();
            float facing = v_2c.Dot(p->info.dir);
            if (facing > 0.95f) {
                p->state = CORNERFIGHT_STATE_CHOOSE;
                return ACTIONRES_BUSY;
            }
            if (facing < -0.8f) {
                p->state = CORNERFIGHT_STATE_CHOOSE;
                Turn_Turn();
                return ACTIONRES_BUSY;
            }
            if (!HumanLookTo(this, other, time * 2, true, false)) {
                p->state = CORNERFIGHT_STATE_CHOOSE;
                return ACTIONRES_BUSY;
            }
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        }
        case CORNERFIGHT_STATE_FIRE:
            pos = GetFrame()->GetWorldPos();
            other = p->info.pos - pos;
            other.y = 0.0f;
            if (other.Magnitude2() > 0.35f) {
                p->state = CORNERFIGHT_STATE_CHECK;
                return ACTIONRES_BUSY;
            }
            *flags &= ~ACTIONSF_BREATHE;
            action_manager.DeriveJob(action_manager.NewCornerFire(p->target, 3, 0, p->view, 0));
            p->job_time = act_mission->GetGame()->GetGameTime();
            p->last_job_state = CORNERFIGHT_STATE_FIRE;
            p->state = CORNERFIGHT_STATE_CHECK;
            return ACTIONRES_BUSY;
        case CORNERFIGHT_STATE_COVERFIRE:
            pos = GetFrame()->GetWorldPos();
            other = p->info.pos - pos;
            other.y = 0.0f;
            if (other.Magnitude2() > 0.35f) {
                p->state = CORNERFIGHT_STATE_CHECK;
                return ACTIONRES_BUSY;
            }
            *flags &= ~ACTIONSF_BREATHE;
            action_manager.DeriveJob(action_manager.NewCornerCoverFire(p->target, 3, 0, p->view, 0));
            p->job_time = act_mission->GetGame()->GetGameTime();
            p->last_job_state = CORNERFIGHT_STATE_COVERFIRE;
            p->state = CORNERFIGHT_STATE_CHECK;
            return ACTIONRES_BUSY;
        case CORNERFIGHT_STATE_LOOK:
            pos = GetFrame()->GetWorldPos();
            other = p->info.pos - pos;
            other.y = 0.0f;
            if (other.Magnitude2() > 0.35f) {
                p->state = CORNERFIGHT_STATE_CHECK;
                return ACTIONRES_BUSY;
            }
            *flags &= ~ACTIONSF_BREATHE;
            action_manager.DeriveJob(action_manager.NewCornerLook(p->target, 0, 0, p->view, 0));
            p->job_time = act_mission->GetGame()->GetGameTime();
            p->last_job_state = CORNERFIGHT_STATE_LOOK;
            p->state = CORNERFIGHT_STATE_CHECK;
            return ACTIONRES_BUSY;
        case CORNERFIGHT_STATE_ESCAPE:
            if (p->flags & CORNERFIGHTF_JUMP) {
                Turn_Turn();
                p->state = CORNERFIGHT_STATE_JUMP;
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            if (p->flags & CORNERFIGHTF_STRAFE) {
                Turn_Turn();
                p->state = CORNERFIGHT_STATE_STRAFE;
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            GetFightModes()->PrefferMode(1, 5.0f);
            GetFightModes()->PrefferMode(2, -5.0f);
            GetFightModes()->FinishMode();
            return ACTIONRES_DONE;
        case CORNERFIGHT_STATE_JUMP:
        {
            uint jump_flags;
            switch (p->view) {
            case CORNER_LEFT:
                jump_flags = JUMPF_TESTCOL | JUMPF_RIGHT;
                break;
            case CORNER_RIGHT:
                jump_flags = JUMPF_TESTCOL | JUMPF_LEFT;
                break;
            }
            if (p->flags & CORNERFIGHTF_STANDUP)
                jump_flags |= JUMPF_STANDUP;
            action_manager.DeriveJob(action_manager.NewJump(jump_flags, 0));
            p->flags = 0;
            p->state = CORNERFIGHT_STATE_ESCAPE;
            return ACTIONRES_BUSY;
        }
        case CORNERFIGHT_STATE_STRAFE:
        {
            uint strafe_flags;
            switch (p->view) {
            case CORNER_LEFT:
                strafe_flags = STRAFEF_TESTCOL | STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_RIGHT;
                break;
            case CORNER_RIGHT:
                strafe_flags = STRAFEF_TESTCOL | STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_LEFT;
                break;
            }
            if (p->flags & CORNERFIGHTF_STANDUP)
                strafe_flags |= STRAFEF_STANDUP;
            action_manager.DeriveJob(action_manager.NewStrafe(this, 2000, strafe_flags, 1.5f, 0));
            p->flags = 0;
            p->state = CORNERFIGHT_STATE_ESCAPE;
            return ACTIONRES_BUSY;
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
                action_manager.DeriveJob(
                    action_manager.NewFollow(player, 1.0f, ENTITY_AI_WEBF, FOLLOWF_TO_PLAYER, NULL, 0));
                AIManager.follow.AddFollower(this, player);
                return ACTIONRES_BUSY;
            }
        }
        diff = GetFrame()->GetWorldPos();
        other = q->target->GetFrame()->GetWorldPos();
        v_2c = other - diff;
        float dist2 = v_2c.Magnitude2();
        if (faction == ENTITY_FACTION_POLICE) {
            ai_police_action *police_action = AIManager.police.MamCisloDejAkci(police_action_id);
            if (police_action) {
                C_human *enemy = (C_human *)q->target;
                if ((enemy->GetCar() || !police_action->on_foot) && enemy->GetCar() != (C_car *)police_action->suspect_car) {
                    GetFightModes()->PrefferMode(1, -5.0f);
                    GetFightModes()->PrefferMode(0, 5.0f);
                    GetFightModes()->FinishMode();
                    if (!(q->flags & CROUCHFIGHTF_GUARD)) {
                        if (q->flags & CROUCHFIGHTF_STANDUP)
                            Do_Crouched(false);
                        return ACTIONRES_DONE;
                    }
                    return ACTIONRES_BUSY;
                }
            }
        }
        if (dist2 < 1.0f) {
            if (!action_manager.hasAction(AIACTION_STEPAWAY, 0, false) && !action_manager.hasAction(AIACTION_STRAFE, 0, false)) {
                if (rnd(4) != 3)
                    action_manager.AddModifier(action_manager.NewStrafe(this, 1000, STRAFEF_BACK, 0.5f, action->uid));
                else
                    action_manager.AddModifier(action_manager.NewStepAway(q->target, action->uid));
            }
        } else {
            float range_sq = WeaponGetMaxRange() * WeaponGetMaxRange() * hit_ratio;
            if (dist2 > range_sq) {
                Do_Aimed(false);
                GetFightModes()->PrefferMode(1, -5.0f);
                GetFightModes()->PrefferMode(2, -5.0f);
                GetFightModes()->PrefferMode(0, 5.0f);
                GetFightModes()->FinishMode();
                if (!(q->flags & CROUCHFIGHTF_GUARD)) {
                    if (q->flags & CROUCHFIGHTF_STANDUP)
                        Do_Crouched(false);
                    return ACTIONRES_DONE;
                }
                can_fire = false;
            }
            b_4e = GetSensors()->isVisible(q->target);
            if (b_4e)
                talkman.Say(2, 20000, 10000, 5000, 0, 25, 0);
            if (weapon_ready > 0.98f)
                talkman.Say(4, 0, 0, 400, 0, 5, 2);
            if (!b_4e) {
                visible_ok = GetSensors()->isHearable(q->target, 0, true);
                b_4d = GetSensors()->Sniff(q->target, &q->last_pos, NULL, &q->last_pos_time, NULL);
                if (b_4d && q->last_pos_time + 5000 < (uint)act_mission->GetGame()->GetGameTime())
                    b_4d = false;
                if (q->flags & CROUCHFIGHTF_GUARD)
                    b_6b = true;
                if (!b_4d && !visible_ok && !b_6b) {
                    Do_Aimed(false);
                    if (q->flags & CROUCHFIGHTF_STANDUP)
                        Do_Crouched(false);
                    GetFightModes()->PrefferMode(1, -5.0f);
                    GetFightModes()->PrefferMode(0, 5.0f);
                    GetFightModes()->FinishMode();
                    return ACTIONRES_DONE;
                }
            }
            v_2c.Normalize();
            pos = GetFrame()->GetWorldDir();
            if (q->flags & CROUCHFIGHTF_STAND) {
                if (crouching)
                    Do_Crouched(false);
            } else if (!crouching) {
                Do_Crouched(true);
            }
            if (q->move_time + 1000 <= (uint)act_mission->GetGame()->GetGameTime()) {
                q->hit_stat_change = GetFightModes()->GetHitStat(1) - q->hit_stat;
                q->hit_stat += q->hit_stat_change;
                q->hit_stat_time = act_mission->GetGame()->GetGameTime();
                side = world_up.Cross(pos);
                v_84 = diff - q->pos;
                // How well each move fits, k1 to k4 for the right, left, front and back (the places a step away
                // would reach, by their distance from the fight's place)
                v_6c = v_84 + side;
                float k1 = 1.0f - v_6c.Magnitude2() / q->range_sq;
                if (k1 < 0.0f)
                    k1 = 0.0f;
                v_6c = v_84 - side;
                float k2 = 1.0f - v_6c.Magnitude2() / q->range_sq;
                if (k2 < 0.0f)
                    k2 = 0.0f;
                v_6c = v_84 + pos;
                float k3 = 1.0f - v_6c.Magnitude2() / q->range_sq;
                if (k3 < 0.0f)
                    k3 = 0.0f;
                v_6c = v_84 - pos;
                float k4 = 1.0f - v_6c.Magnitude2() / q->range_sq;
                if (k4 < 0.0f)
                    k4 = 0.0f;
                float threshold = 0.7f;
                int jump_chance;
                if (!(q->flags & CROUCHFIGHTF_GUARD)) {
                    if (rnd(8) == 1)
                        q->pos = diff;
                }
                if (q->hit_stat_change > 0.1f) {
                    jump_chance = 2;
                    k3 *= 0.25f;
                    threshold = 0.035f;
                    switch (q->last_move) {
                    case CROUCHFIGHT_MOVE_RIGHT:
                        k1 -= 0.2f;
                        if (k1 < 0.0f)
                            k1 = 0.0f;
                        break;
                    case CROUCHFIGHT_MOVE_LEFT:
                        k2 -= 0.2f;
                        if (k2 < 0.0f)
                            k2 = 0.0f;
                        break;
                    case CROUCHFIGHT_MOVE_FRONT:
                        k3 -= 0.35f;
                        if (k3 < 0.0f)
                            k3 = 0.0f;
                        break;
                    case CROUCHFIGHT_MOVE_BACK:
                        k4 -= 0.1f;
                        if (k4 < 0.0f)
                            k4 = 0.0f;
                        break;
                    case CROUCHFIGHT_MOVE_NONE:
                        k4 += 0.1f;
                        threshold = 0.0f;
                        break;
                    }
                } else {
                    jump_chance = 16;
                    if (rnd(3) != 1) {
                        q->move_time = act_mission->GetGame()->GetGameTime();
                        goto perceive;
                    }
                    float r = rnd(10) * 0.1f;
                    switch (q->last_move) {
                    case CROUCHFIGHT_MOVE_RIGHT:
                        k3 += r * 0.4f;
                        k2 += 0.05f;
                        k1 += 0.1f;
                        k4 -= 0.15f;
                        break;
                    case CROUCHFIGHT_MOVE_LEFT:
                        k3 += r * 0.4f;
                        k2 += 0.1f;
                        k1 += 0.05f;
                        k4 -= 0.15f;
                        break;
                    case CROUCHFIGHT_MOVE_FRONT:
                        k3 += r * 0.45f;
                        k2 += 0.15f;
                        k1 += 0.15f;
                        k4 -= 0.25f;
                        break;
                    case CROUCHFIGHT_MOVE_BACK:
                        k3 += r * 0.25f;
                        k2 += 0.15f;
                        k1 += 0.15f;
                        k4 -= 0.2f;
                        break;
                    case CROUCHFIGHT_MOVE_NONE:
                        k3 += r * 0.25f;
                        k2 += 0.15f;
                        k1 += 0.15f;
                        k4 -= 0.15f;
                        break;
                    }
                }
                {
                    float best = threshold;
                    int pick = CROUCHFIGHT_MOVE_NONE;
                    uint jump_flags = 0;
                    uint strafe_flags;
                    if (k1 > best) {
                        best = k1;
                        pick = CROUCHFIGHT_MOVE_RIGHT;
                        strafe_flags = STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_RIGHT;
                        if (crouching)
                            strafe_flags = STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_CROUCH | STRAFEF_RIGHT;
                        jump_flags = JUMPF_TESTCOL | JUMPF_RIGHT;
                    }
                    if (k2 > best) {
                        best = k2;
                        pick = CROUCHFIGHT_MOVE_LEFT;
                        strafe_flags = STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_LEFT;
                        if (crouching)
                            strafe_flags = STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_CROUCH | STRAFEF_LEFT;
                        jump_flags = JUMPF_TESTCOL | JUMPF_LEFT;
                    }
                    if (k3 > best) {
                        best = k3;
                        pick = CROUCHFIGHT_MOVE_FRONT;
                        strafe_flags = STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_FRONT;
                        if (crouching)
                            strafe_flags = STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_CROUCH | STRAFEF_FRONT;
                        jump_flags = 0;
                    }
                    if (k4 > best) {
                        pick = CROUCHFIGHT_MOVE_BACK;
                        strafe_flags = STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_BACK;
                        if (crouching)
                            strafe_flags = STRAFEF_DISTANCE | STRAFEF_RUN | STRAFEF_CROUCH | STRAFEF_BACK;
                        jump_flags = 0;
                    }
                    strafe_flags |= STRAFEF_TESTCOL;
                    q->move_time = act_mission->GetGame()->GetGameTime();
                    q->last_move = pick;
                    q->hit_stat_change = 0;
                    if (q->last_move != CROUCHFIGHT_MOVE_NONE) {
                        if (jump_flags && rnd(jump_chance) == 1)
                            action_manager.AddModifier(action_manager.NewJump(jump_flags, action->uid));
                        else
                            action_manager.AddModifier(action_manager.NewStrafe(this, 2000, strafe_flags, 1.0f, action->uid));
                    }
                }
            }
        perceive:
            if (b_4d)
                other = q->last_pos;
            if (visible_ok) {
                if (!GetSensors()->Hear(q->target, &other, NULL, 1))
                    GetSensors()->Hear(q->target, &other, NULL, 2);
                if (!b_4d) {
                    q->last_pos = other;
                    q->last_pos_time = act_mission->GetGame()->GetGameTime();
                }
            }
            if (!b_4e && !b_4d && !visible_ok) {
                if (q->flags & CROUCHFIGHTF_NOHOSTILE) {
                    if (GetSensors()->Sniff(q->target, &other, NULL, NULL, NULL))
                        goto look;
                } else if (q->last_pos_time + 10000 < (uint)act_mission->GetGame()->GetGameTime() &&
                    !action_manager.hasAction(AIACTION_HOSTILECOVERAGE, 0, false)) {
                    std::vector<C_actor *> *watch = new std::vector<C_actor *>;
                    watch->push_back(q->target);
                    action_manager.AddModifier(action_manager.NewHostileCoverage(this, 4000, watch, action->uid));
                }
            } else {
                action_manager.SignalToChilds(1, action->uid);
            look:
                if (HumanLookTo(this, other, time, true, false)) {
                    *flags &= ~ACTIONSF_BREATHE;
                    v_2c.Normalize();
                    pos = GetFrame()->GetWorldDir();
                    if (!(v_2c.Dot(pos) > 0.96f))
                        return ACTIONRES_BUSY;
                }
            }
        }
        if (Can_Aimed())
            Do_Aimed(true);
        if (b_4e && can_fire && CanSafeShoot(q->target, true, false)) {
            pos = q->aim_frame->GetWorldPos();
            if (q->target->GetType() == ACTOR_PLAYER || q->target->GetType() == ACTOR_ENTITY) {
                C_car *car = ((C_human *)q->target)->GetCar();
                if (car) {
                    I3D_frame *neck = q->target->GetFrame()->FindChildFrame("Neck", ENUMF_ALL);
                    if (neck)
                        pos = neck->GetWorldPos();
                    if ((script_flags & ESCRIPTF_BLASTFIRE) && car->GetType() == ACTOR_CAR)
                        car->GetTankPos(pos);
                }
            }
            if (right_hand) {
                v_2c = pos - right_hand->GetWorldPos();
                v_2c.Normalize();
                float aligned = v_2c.Dot(right_hand->GetWorldDir());
                if (aligned < 0.0f)
                    aligned = -aligned;
                if (!(aligned > 0.707f))
                    return ACTIONRES_BUSY;
            }
            Do_Shoot_Timed(true, &pos, q->target);
            Do_Shoot_Timed(false, NULL, NULL);
            return ACTIONRES_BUSY;
        }
        if (Can_Aimed())
            Do_Aimed(true);
        return ACTIONRES_BUSY;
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
        if ((script_flags & ESCRIPTF_FOLLOWPLAYER) ||
            (cur_command < instructions.size() && instructions[cur_command].command == CMD_ENTITY_ACTION_FOLLOW))
        {
            C_human *player = act_mission->GetGame()->GetPlayer();
            if (player && player->GetCar() != GetCar())
            {
                action_manager.DeriveJob(
                    action_manager.NewFollow(player, 1.0f, ENTITY_AI_WEBF, FOLLOWF_TO_PLAYER, NULL, 0));
                AIManager.follow.AddFollower(this, player);
                return ACTIONRES_BUSY;
            }
        }

        // What the entity senses of the target
        target_visible = GetSensors()->isVisible(p->target);
        if (!target_visible)
        {
            b_6b = GetSensors()->isHearable(p->target, 0, true);
            b_4e = GetSensors()->Sniff(p->target, &p->last_pos, &p->last_dir, &p->last_pos_time, NULL);
        }
        // A police action that has the target in a car tells the entity where it is
        if (faction == ENTITY_FACTION_POLICE && (police = AIManager.police.MamCisloDejAkci(police_action_id)) != NULL &&
            (((C_human *)p->target)->GetCar() || !police->on_foot) &&
            ((C_human *)p->target)->GetCar() != (C_car *)police->suspect_car)
        {
            visible_ok = false;
            target_visible = false;
            b_6b = false;
            b_4e = false;
            p->last_pos_time = police->last_pos_time;
            if (p->last_pos_time > 0)
            {
                b_4e = true;
                p->last_pos = police->last_pos;
                p->last_dir = police->last_dir;
            }
        }
        else if (target_visible)
            talkman.Say(2, 20000, 10000, 5000, 0, 25, 0);
        if (weapon_ready > 0.98f)
            talkman.Say(4, 0, 0, 400, 0, 5, 2);

        switch (p->state)
        {
        case NORMALFIGHT_STATE_FINDWAY:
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
            if (AIManager.wayfind.FindWaySHORTEST(pos, other, p->way_mode, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->path_mode = 2;
                p->pos = other;
                p->path_time = act_mission->GetGame()->GetGameTime() + 1500;
                p->state = NORMALFIGHT_STATE_FIGHT;
                return ACTIONRES_BUSY;
            }
            GetFightModes()->PrefferMode(1, 10.0f);
            HumanLookTo(this, other, time, true, false);
            if (faction != ENTITY_FACTION_POLICE)
            {
                p->state = NORMALFIGHT_STATE_GIVE_UP;
                return ACTIONRES_BUSY;
            }
            if (act_mission->GetGame()->GetGameTime() - p->path_time >= 4000)
                Event(this, ENTITY_EVENT_POLICE_NOCAR, NULL);
            p->state = NORMALFIGHT_STATE_FIGHT;
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_FIGHT:
            if (!WeaponIsArmed())
            {
                p->state = NORMALFIGHT_STATE_WAIT_WEAPON;
                return ACTIONRES_BUSY;
            }
            if (!visible_ok)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = NORMALFIGHT_STATE_LOST;
                PoseNullRotate();
                return ACTIONRES_BUSY;
            }
            if (!target_visible)
            {
                log = GetLogs()->GetLog(p->target);
                if (!log)
                {
                    ADD_HOSTILE_COVERAGE();
                    PoseNullRotate();
                    p->state = NORMALFIGHT_STATE_WATCH;
                    if (p->path)
                    {
                        p->path->Destroy();
                        delete p->path;
                    }
                    p->path = NULL;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    return ACTIONRES_BUSY;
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
                        p->state = NORMALFIGHT_STATE_LOST;
                        return ACTIONRES_BUSY;
                    }
                    if (b_6b)
                    {
                        p->sense_time = act_mission->GetGame()->GetGameTime();
                        p->state = NORMALFIGHT_STATE_HEARD;
                        return ACTIONRES_BUSY;
                    }
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_WATCH;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    return ACTIONRES_BUSY;
                }
            }

            // Shoots at the target
            pos = GetFrame()->GetWorldPos();
            other = p->target->GetFrame()->GetWorldPos();
            v_2c = other - pos;
            v_2c.y = 0.0f;
            if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
            {
                C_human *human = (C_human *)p->target;
                if (human->GetCar() && human->GetCar()->GetType() == ACTOR_CAR)
                {
                    C_car *car = human->GetCar();
                    if (!GetCar() && car->GetSpeed() < 0.5f && v_2c.Magnitude2() < 16.0f)
                    {
                        if (car->IsCarUsable(2) && !(script_flags & ESCRIPTF_NEVYHAZUJ))
                        {
                            action_manager.DeriveJob(
                                action_manager.NewKickDriver(human, 100.0f, 0.3f, ENTITY_AI_WEBF, NULL, 0));
                            return ACTIONRES_BUSY;
                        }
                    }
                    if (v_2c.Magnitude2() < 25.0f && !car->IsCarUsable(2))
                    {
                        GetFightModes()->PrefferMode(1, 3.0f);
                        b_4d = true;
                    }
                }
            }
            dist2 = v_2c.Magnitude2();
            if (dist2 < 1.0f && !action_manager.hasAction(AIACTION_STEPAWAY, NULL, false) &&
                !action_manager.hasAction(AIACTION_STRAFE, NULL, false))
            {
                ai_action *modifier;
                if (rnd(4) != 3)
                    modifier = action_manager.NewStrafe(this, 1000, STRAFEF_BACK, 0.5f, action->uid);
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
            if (ai_state_flags & AISTATEF_IN_FIRE_AREA)
            {
                b_4d = true;
                in_range = true;
            }
            visible_ok = CanSafeShoot(p->target, true, false);
            if (target_visible && visible_ok && in_range)
            {
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~ACTIONSF_BREATHE;
            }
            else
            {
                if (p->path && !p->path->IsBlocked() && !p->path->IsFailed() && !b_4d)
                {
                    Do_Crouched(false);
                    v_2c = other - p->pos;
                    dist2 *= 0.01f;
                    if (dist2 > 4.0f)
                        dist2 = 4.0f;
                    dist2 = dist2 * p->path_range * p->path_range;
                    if (p->path_time < act_mission->GetGame()->GetGameTime() && v_2c.Magnitude2() > dist2)
                    {
                        p->path->Destroy();
                        delete p->path;
                        p->path = NULL;
                        p->state = NORMALFIGHT_STATE_FINDWAY;
                    }
                    else
                    {
                        p->path->Tick(time, this, true, !target_visible);
                        p->path->Update(this);
                        if (!p->path->GetState())
                        {
                            p->path->Destroy();
                            delete p->path;
                            p->path = NULL;
                        }
                        else
                            *flags &= ~ACTIONSF_BREATHE;
                        if (p->path && p->path->special)
                        {
                            other.y = 0.0f;
                            v_84 = p->path->special->pos - pos;
                            check_seg_special_1 *link = p->path->special;
                            range = link->radius;
                            if (v_84.Magnitude2() < range * range)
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
                        *flags &= ~ACTIONSF_BREATHE;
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
                        p->state = NORMALFIGHT_STATE_FINDWAY;
                    return ACTIONRES_BUSY;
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
                    I3D_frame *target_neck = p->target->GetFrame()->FindChildFrame("Neck", ENUMF_ALL);
                    if (target_neck)
                        diff = target_neck->GetWorldPos();
                    if ((script_flags & ESCRIPTF_BLASTFIRE) && target_car->GetType() == ACTOR_CAR)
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
                p->state = NORMALFIGHT_STATE_FINDWAY;
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_WAIT_WEAPON:
            if (ai_state_flags & AISTATEF_IN_FIRE_AREA)
                b_4d = true;
            if (WeaponGetReady() > 0.75f)
            {
                p->state = NORMALFIGHT_STATE_FINDWAY_CLOSE;
                return ACTIONRES_BUSY;
            }
            if (!target_visible)
            {
                log = GetLogs()->GetLog(p->target);
                if (!log)
                {
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_WATCH;
                    if (p->path)
                    {
                        p->path->Destroy();
                        delete p->path;
                    }
                    p->path = NULL;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    return ACTIONRES_BUSY;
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
                        p->state = NORMALFIGHT_STATE_LOST;
                        return ACTIONRES_BUSY;
                    }
                    if (b_6b)
                    {
                        p->sense_time = act_mission->GetGame()->GetGameTime();
                        p->state = NORMALFIGHT_STATE_HEARD;
                        return ACTIONRES_BUSY;
                    }
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_WATCH;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    return ACTIONRES_BUSY;
                }
            }
            if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
            {
                C_human *human = (C_human *)p->target;
                if (human->GetCar() && human->GetCar()->GetType() == ACTOR_CAR)
                {
                    C_car *car = human->GetCar();
                    if (!GetCar() && car->GetSpeed() < 0.5f && car->IsCarUsable(2) && !(script_flags & ESCRIPTF_NEVYHAZUJ))
                    {
                        action_manager.DeriveJob(
                            action_manager.NewKickDriver(human, 100.0f, 0.3f, ENTITY_AI_WEBF, NULL, 0));
                        return ACTIONRES_BUSY;
                    }
                }
            }
            pos = GetFrame()->GetWorldPos();
            other = p->target->GetFrame()->GetWorldPos();
            v_2c = other - pos;
            v_2c.y = 0.0f;
            diff = GetFrame()->GetWorldDir();
            len = v_2c.Magnitude() + 0.001f;
            inverse_length = 1.0f / len;
            v_2c *= inverse_length;
            Do_Aimed(len < 1.5f);
            dot = v_2c.Dot(diff);
            if ((target_visible && len < 2.0f) || b_4d)
            {
                if (p->turn_time + 150 < act_mission->GetGame()->GetGameTime())
                {
                    PoseNullRotate();
                    p->turn_time = act_mission->GetGame()->GetGameTime();
                }
                if (dot < cos_behind)
                {
                    Turn_Turn();
                    *flags &= ~ACTIONSF_BREATHE;
                }
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~ACTIONSF_BREATHE;
                if (!b_4d)
                {
                    if (len > 1.5f)
                    {
                        Go_Front(true);
                        *flags &= ~ACTIONSF_BREATHE;
                    }
                    else if (len > 1.0f)
                    {
                        Go_Front(false);
                        *flags &= ~ACTIONSF_BREATHE;
                    }
                    else
                        Do_Breath();
                }
                else
                    Do_Crouched(true);
                if (dot > cos_facing && len < 1.2f)
                {
                    other.y += 1.5f;
                    Do_Breath();
                    Do_Crouched(((C_human *)p->target)->crouching);
                    // The original jumps into AIACTION_CROUCHFIGHT's firing here (0x5124a5)
                    Do_Shoot_Timed(true, &other, p->target);
                    Do_Shoot_Timed(false, NULL, NULL);
                    return ACTIONRES_BUSY;
                }
                return ACTIONRES_BUSY;
            }
            if (p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                Do_Crouched(false);
                v_2c = other - p->pos;
                limit = p->path_range;
                if (v_2c.Magnitude2() > limit * limit)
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
                        *flags &= ~ACTIONSF_BREATHE;
                    if (p->path && p->path->special)
                    {
                        other.y = 0.0f;
                        v_84 = p->path->special->pos - pos;
                        check_seg_special_1 *link = p->path->special;
                        range = link->radius;
                        if (v_84.Magnitude2() < range * range)
                        {
                            if (!link->actor)
                                p->path->special->actor = act_mission->FindActorByName(link->name);
                            p->path->special = NULL;
                            if (p->turn_time + 250 < act_mission->GetGame()->GetGameTime())
                            {
                                PoseNullRotate();
                                p->turn_time = act_mission->GetGame()->GetGameTime();
                            }
                            return ACTIONRES_BUSY;
                        }
                    }
                    if (p->turn_time + 150 < act_mission->GetGame()->GetGameTime())
                        p->turn_time = act_mission->GetGame()->GetGameTime();
                    return ACTIONRES_BUSY;
                }
            }
            p->state = NORMALFIGHT_STATE_FINDWAY;
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_LOST:
            // Lost sight of the target
            Do_Crouched(false);
            if (target_visible)
            {
                *flags &= ~ACTIONSF_BREATHE;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = NORMALFIGHT_STATE_FIGHT;
                return ACTIONRES_BUSY;
            }
            if (!visible_ok)
            {
                pos = GetFrame()->GetWorldPos();
                other = p->last_pos;
                v_2c = other - pos;
                if (v_2c.Magnitude2() < 25.0f && p->sense_time + 8000 < act_mission->GetGame()->GetGameTime())
                {
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_WATCH;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    return ACTIONRES_BUSY;
                }
                if (p->sense_time + 30000 < act_mission->GetGame()->GetGameTime())
                {
                    ADD_HOSTILE_COVERAGE();
                    p->state = NORMALFIGHT_STATE_WATCH;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    return ACTIONRES_BUSY;
                }
            }
            talkman.Say(8, 12000, 5000, 4000, 0, 50, 0);
            if (p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->GetState())
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
                }
                GetSensors()->CancelSmellCon(p->target);
                p->state = NORMALFIGHT_STATE_TURN;
                p->sense_time = act_mission->GetGame()->GetGameTime();
                return ACTIONRES_BUSY;
            }
            if (visible_ok)
            {
                if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
                {
                    ai_blob *blob = TraceHuman((C_human *)p->target, NULL);
                    if (blob)
                    {
                        if (p->last_pos_time < blob->time)
                        {
                            Event(p->target, ENTITY_EVENT_SNIFF, blob);
                            if (p->path)
                            {
                                p->path->Destroy();
                                delete p->path;
                            }
                            p->path = NULL;
                            p->state = NORMALFIGHT_STATE_FINDWAY_LOST;
                            p->sense_time = act_mission->GetGame()->GetGameTime();
                            return ACTIONRES_BUSY;
                        }
                        delete blob;
                    }
                }
            }
            if (!p->path && p->sense_time + 5000 < act_mission->GetGame()->GetGameTime())
            {
                ADD_HOSTILE_COVERAGE();
                p->state = NORMALFIGHT_STATE_WATCH;
                p->path_time = act_mission->GetGame()->GetGameTime();
                return ACTIONRES_BUSY;
            }
            p->state = NORMALFIGHT_STATE_FINDWAY_LOST;
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_FINDWAY_LOST:
            // Looks for a way to where the target was last sensed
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
            other = p->last_pos;
            if (AIManager.wayfind.FindWaySHORTEST(pos, other, p->way_mode, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->path_mode = 2;
                p->state = NORMALFIGHT_STATE_LOST;
                return ACTIONRES_BUSY;
            }
            ADD_HOSTILE_COVERAGE();
            p->state = NORMALFIGHT_STATE_WATCH;
            p->path_time = act_mission->GetGame()->GetGameTime();
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_HEARD:
            Do_Crouched(false);
            if (target_visible)
            {
                *flags &= ~ACTIONSF_BREATHE;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = NORMALFIGHT_STATE_FIGHT;
                return ACTIONRES_BUSY;
            }
            if (GetSensors()->Hear(p->target, &p->last_pos, NULL, 2))
            {
                pos = p->last_pos - GetFrame()->GetWorldPos();
                if (pos.Magnitude2() < 64.0f && pos.y > heard_min_y && pos.y < 1.4f)
                {
                    ai_blob *blob = new ai_blob;
                    blob->pos = p->last_pos;
                    blob->dir = pos;
                    blob->dir.Normalize();
                    blob->time = act_mission->GetGame()->GetGameTime();
                    blob->flags = 0;
                    blob->actor = p->target;
                    Event(NULL, ENTITY_EVENT_SNIFF, blob);
                    p->state = NORMALFIGHT_STATE_FIGHT;
                    return ACTIONRES_BUSY;
                }
                p->sense_time = act_mission->GetGame()->GetGameTime();
                p->last_dir = p->last_pos - GetFrame()->GetWorldPos();
                p->last_dir.Normalize();
                p->state = NORMALFIGHT_STATE_TURN;
                return ACTIONRES_BUSY;
            }
            if (GetSensors()->Hear(p->target, &p->last_pos, NULL, 1))
            {
                p->sense_time = act_mission->GetGame()->GetGameTime();
                p->last_dir = p->last_pos - GetFrame()->GetWorldPos();
                p->last_dir.Normalize();
                p->state = NORMALFIGHT_STATE_TURN;
                return ACTIONRES_BUSY;
            }
            p->state = NORMALFIGHT_STATE_FIGHT;
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_FINDWAY_HEARD:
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
            other = p->last_pos;
            if (AIManager.wayfind.FindWaySHORTEST(pos, other, p->way_mode, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->path_mode = 2;
                p->state = NORMALFIGHT_STATE_HEARD;
                return ACTIONRES_BUSY;
            }
            ADD_HOSTILE_COVERAGE();
            p->state = NORMALFIGHT_STATE_WATCH;
            p->path_time = act_mission->GetGame()->GetGameTime();
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_TURN:
            // Looks where the target went, strafing and looking aside
            pos = GetFrame()->GetWorldPos() + p->last_dir;
            diff = GetFrame()->GetWorldDir();
            if (diff.Dot(p->last_dir) < 0.05f)
            {
                Turn_Turn();
                *flags &= ~ACTIONSF_BREATHE;
                p->state = NORMALFIGHT_STATE_LOOK;
                return ACTIONRES_BUSY;
            }
            strafe = (rnd(256) & (STRAFEF_STANDUP | STRAFEF_CROUCH)) | STRAFEF_FRONT | STRAFEF_RUN;
            action_manager.AddModifier(action_manager.NewStrafe(this, 500, strafe, 1.0f, action->uid));
            action_manager.AddModifier(action_manager.NewSideLook(p->last_dir, 1.0f, 500, action->uid));
            p->state = NORMALFIGHT_STATE_LOOK;
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_LOOK:
            if (target_visible)
            {
                p->state = NORMALFIGHT_STATE_FIGHT;
                talkman.Say(0, 0, 0, 0, 500, 25, SAYF_ONCE);
                return ACTIONRES_BUSY;
            }
            if (b_6b)
            {
                p->state = NORMALFIGHT_STATE_FIGHT;
                return ACTIONRES_BUSY;
            }
            talkman.Say(8, 12000, 5000, 4000, 0, 50, 0);
            if (p->sense_time + 2000 < act_mission->GetGame()->GetGameTime())
            {
                PoseNullRotate();
                ADD_HOSTILE_COVERAGE();
                p->state = NORMALFIGHT_STATE_WATCH;
                p->path_time = act_mission->GetGame()->GetGameTime();
                return ACTIONRES_BUSY;
            }
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_GIVE_UP:
            PoseNullRotate();
            GetFightModes()->PrefferMode(0, -1.0f);
            GetFightModes()->FinishMode();
            talkman.Say(9, 0, 0, 0, 0, 25, SAYF_ONCE);
            return ACTIONRES_DONE;

        case NORMALFIGHT_STATE_FINDWAY_CLOSE:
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
            if (AIManager.wayfind.FindWayRUNAWAY_V1(pos, other, len, p->way_mode, rerouted))
            {
                p->path = AIManager.wayfind.GetOptimalPath();
                p->path->GetNextNormalWaypoint(pos, false);
                p->path_mode = 3;
                p->pos = other;
                p->path_time = act_mission->GetGame()->GetGameTime() + 1500;
                p->state = NORMALFIGHT_STATE_FIGHT;
                return ACTIONRES_BUSY;
            }
            HumanLookTo(this, other, time, true, false);
            GetFightModes()->PrefferMode(1, 1.0f);
            ADD_HOSTILE_COVERAGE();
            p->state = NORMALFIGHT_STATE_WATCH;
            p->path_time = act_mission->GetGame()->GetGameTime();
            return ACTIONRES_BUSY;

        case NORMALFIGHT_STATE_WATCH:
            // Waits for the cover to be taken
            if (faction == ENTITY_FACTION_POLICE)
            {
                GetFightModes()->PrefferMode(0, 3.0f);
                if (target_visible || b_6b || (b_4e && visible_ok))
                {
                    action_manager.SignalToChilds(AIACTIONF_STOP, action->uid);
                    p->state = NORMALFIGHT_STATE_FIGHT;
                    return ACTIONRES_BUSY;
                }
                if (b_4e || !visible_ok)
                {
                    talkman.Say(8, 12000, 5000, 2000, 0, 50, 0);
                    return ACTIONRES_BUSY;
                }
            }
            else if (target_visible || b_6b || b_4e)
            {
                talkman.Say(0, 0, 0, 500, 0, 25, SAYF_FREE | SAYF_ONCE);
                p->state = NORMALFIGHT_STATE_FIGHT;
                return ACTIONRES_BUSY;
            }
            if (group_id)
            {
                ai_group *group = AIManager.groups.GetGroup(group_id);
                if (group)
                    group->GetSniff(this, p->target);
            }
            talkman.Say(8, 12000, 5000, 2000, 0, 50, 0);
            return ACTIONRES_BUSY;

        default:
            return 0;
        }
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
        if (v_2c.Magnitude2() < radius * radius)
            inside = true;
        if (action->time + 10000 < act_mission->GetGame()->GetGameTime())
            ai_state_flags |= AISTATEF_DISMISSED;
        switch (p->state)
        {
        case BARRICADEFIGHT_STATE_WAIT:
            if (HumanLookTo(this, other, time, true, false))
                *flags &= ~ACTIONSF_BREATHE;
            if (inside)
            {
                action->time = act_mission->GetGame()->GetGameTime();
                p->state = BARRICADEFIGHT_STATE_FIGHT;
                if (rnd(3) > 1u)
                    Do_Crouched(true);
            }
            return ACTIONRES_BUSY;
        case BARRICADEFIGHT_STATE_FIGHT:
        {
            if (!inside)
            {
                p->state = BARRICADEFIGHT_STATE_WAIT;
                return ACTIONRES_BUSY;
            }
            if (HumanLookTo(this, other, time, true, false))
                *flags &= ~ACTIONSF_BREATHE;
            GetLogs()->Tick();
            GetVisLogs()->Tick();
            act_mission->GetGame()->GetSoundArena().GetSounds(this);
            WeaponChoose();
            if (!GetSensors()->isVisible(p->target))
            {
                Do_Aimed(false);
                return ACTIONRES_BUSY;
            }
            diff = other - pos;
            float dist2 = diff.Magnitude2();
            if (WeaponGetMaxRange() * WeaponGetMaxRange() < dist2)
            {
                Do_Aimed(false);
                return ACTIONRES_BUSY;
            }
            if (Can_Aimed())
                Do_Aimed(true);
            if (!CanSafeShoot(p->target, true, true))
                return ACTIONRES_BUSY;
            diff = p->target->GetFrame()->GetWorldPos() + S_vector(0.0f, 1.0f, 0.0f);
            if (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY)
            {
                C_human *human = p->target;
                if (human->GetCar())
                {
                    I3D_frame *target_neck = human->GetFrame()->FindChildFrame("Neck", ENUMF_ALL);
                    if (target_neck)
                        diff = target_neck->GetWorldPos();
                }
            }
            if (right_hand)
            {
                v_2c = diff - right_hand->GetWorldPos();
                v_2c.Normalize();
                if (!(v_2c.Dot(right_hand->GetWorldDir()) > 0.707f))
                    return ACTIONRES_BUSY;
            }
            Do_Shoot_Timed(true, &diff, p->target);
            Do_Shoot_Timed(false, NULL, NULL);
            return ACTIONRES_BUSY;
        }
        }
        return 0;
    }

    case AIACTION_FOLLOWINRAIL:
    {
        ai_followinrail_params *p = (ai_followinrail_params *)action->params;
        if (!GetCar() || GetCar()->GetType() != ACTOR_RAILWAY)
            return ACTIONRES_DONE;
        switch (p->state)
        {
        case FOLLOWINRAIL_STATE_WALK:
            pos = GetFrame()->GetPos();
            other = p->pos - pos;
            other.y = 0.0f;
            if (other.Magnitude2() > 1.0f)
            {
                p->state = FOLLOWINRAIL_STATE_WALKED;
                return ACTIONRES_BUSY;
            }
            Go_Front(false);
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        case FOLLOWINRAIL_STATE_WALKED:
            p->state = FOLLOWINRAIL_STATE_WATCH;
            return ACTIONRES_BUSY;
        case FOLLOWINRAIL_STATE_WATCH:
            if (HumanLookTo(this, p->human->GetPos(), time, true, true))
                *flags &= ~ACTIONSF_BREATHE;
            if (GetCar() != p->human->GetCar())
                p->state = FOLLOWINRAIL_STATE_LOOK;
            return ACTIONRES_BUSY;
        case FOLLOWINRAIL_STATE_LOOK:
            if (HumanLookTo(this, p->pos, time, true, true))
            {
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            p->state = FOLLOWINRAIL_STATE_WAIT_STOP;
            return ACTIONRES_BUSY;
        case FOLLOWINRAIL_STATE_WAIT_STOP:
        {
            C_railway *railway = (C_railway *)GetCar();
            if (!railway->isInStop())
                return ACTIONRES_BUSY;
            railway->Lock();
            p->state = FOLLOWINRAIL_STATE_GET_OUT;
            return ACTIONRES_BUSY;
        }
        case FOLLOWINRAIL_STATE_GET_OUT:
        {
            C_railway *railway = (C_railway *)GetCar();
            if (HumanLookTo(this, p->pos, time, true, true))
            {
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            pos = GetFrame()->GetPos();
            other = p->pos - pos;
            other.y = 0.0f;
            if (other.Magnitude2() < 0.09f)
            {
                Use_Actor(GetCar(), HUMAN_USE_OUT, 0, 0);
                railway->Unlock();
                return ACTIONRES_DONE;
            }
            *flags &= ~ACTIONSF_BREATHE;
            Go_Front(false);
            return ACTIONRES_BUSY;
        }
        }
        return 0;
    }

    case AIACTION_POLICEACTION:
    {
        ai_policeaction_params *p = (ai_policeaction_params *)action->params;
        b_4d = false;
        heard = false;
        bool same_car = true;
        target_visible = GetSensors()->isVisible(p->target);
        ai_police_action *police_action = AIManager.police.MamCisloDejAkci(police_action_id);
        if (GetFaction() != ENTITY_FACTION_POLICE && p->mode == POLICEACTION_MODE_ARREST)
        {
            mafiaIndicators.AddFlags(INDF_SYMBOL);
            mafiaIndicators.SetSymbol(2, target_visible ? 1.0f : 0.4f);
        }
        if (!target_visible)
        {
            heard = GetSensors()->isHearable(p->target, 0, true);
            b_4d = GetSensors()->Sniff(p->target, &p->last_pos, &p->last_dir, &p->last_pos_time, NULL);
        }
        if (police_action)
        {
            C_human *target = p->target;
            if ((target->GetCar() || !police_action->on_foot) && target->GetCar() != police_action->suspect_car)
            {
                same_car = false;
                target_visible = false;
                heard = false;
                b_4d = false;
                p->last_pos_time = police_action->last_pos_time;
                if (p->last_pos_time > 0)
                {
                    b_4d = true;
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
                p->path_time = act_mission->GetGame()->GetGameTime() + 1000;
                p->state = POLICEACTION_STATE_CHASE;
                return ACTIONRES_BUSY;
            }
            p->state_time = act_mission->GetGame()->GetGameTime() + 3000;
            p->state = POLICEACTION_STATE_SEARCH;
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_CHASE:
        {
            pos = GetFrame()->GetWorldPos();
            other = p->target->GetFrame()->GetWorldPos();
            v_2c = other - pos;
            float dist2 = v_2c.Magnitude2();
            if (dist2 < 16.0f && AIManager.police.HosiPrkynkujete(p->target))
            {
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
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
                    p->chase_timer += time;
                    if (p->mode == POLICEACTION_MODE_FINE && p->chase_timer > 15000)
                        AIManager.police.PlukovnikuRadsiHoZatknemNebudemSeSrat(p->target);
                    if (p->call_time < act_mission->GetGame()->GetGameTime())
                    {
                        if (rnd(2) == 1)
                            talkman.Say(15, 0, 0, 0, 0, 100, SAYF_FREE | SAYF_ONCE);
                        else
                        {
                            I3D_sound *sound = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
                            if (sound)
                            {
                                if (sound_table.ConstructSound(sound, SOUND_POLICE_WHISTLE))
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
                        p->call_time = act_mission->GetGame()->GetGameTime() + rnd(3000) + 4000;
                    }
                }
            }
            C_human *target = p->target;
            if (p->mode == POLICEACTION_MODE_FINE && target->GetCar() && target->GetCar()->GetType() == ACTOR_CAR &&
                target->GetCar()->GetSpeed() < 1.0f && dist2 < fine_dist_sq)
            {
                if (p->warn_time + 5000 < act_mission->GetGame()->GetGameTime())
                {
                    p->warn_count++;
                    talkman.Say(14, 0, 0, 0, 0, 100, SAYF_FREE | SAYF_ONCE);
                    p->warn_time = act_mission->GetGame()->GetGameTime();
                    AIManager.police.PanoveJaUzHoVarovalZmetka(p->target, this);
                    if (p->warn_count > 3 && p->warn_time + 7000 > act_mission->GetGame()->GetGameTime())
                    {
                        AIManager.police.PlukovnikuRadsiHoZatknemNebudemSeSrat(p->target);
                        return ACTIONRES_BUSY;
                    }
                }
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            if (p->mode == POLICEACTION_MODE_ARREST && target->GetCar() && target->GetCar()->GetType() == ACTOR_CAR)
            {
                C_car *car = target->GetCar();
                if (!GetCar() && car->GetSpeed() < 0.5f)
                {
                    if (!AIManager.police.HosiPrkynkujete(p->target) && car->IsCarUsable(CARUSABLE_WHEELS))
                    {
                        action_manager.DeriveJob(
                            action_manager.NewKickDriver(target, 100.0f, 0.3f, ENTITY_AI_WEBF, NULL, 0));
                        return ACTIONRES_BUSY;
                    }
                }
                if (dist2 < 16.0f && !car->IsCarUsable(CARUSABLE_WHEELS))
                {
                    if (HumanLookTo(this, other, time, true, false))
                        *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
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
                return ACTIONRES_BUSY;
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
                p->state_time = act_mission->GetGame()->GetGameTime();
                PoseNullRotate();
                return ACTIONRES_BUSY;
            }
            if (!target_visible && log->seen_time + 2000 < act_mission->GetGame()->GetGameTime())
            {
                Do_Aimed(false);
                PoseNullRotate();
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                if (b_4d)
                {
                    p->state_time = act_mission->GetGame()->GetGameTime();
                    p->state = POLICEACTION_STATE_GOTO_LAST;
                    return ACTIONRES_BUSY;
                }
                if (heard)
                {
                    p->state_time = act_mission->GetGame()->GetGameTime();
                    p->state = POLICEACTION_STATE_HEARD;
                    return ACTIONRES_BUSY;
                }
                p->state = POLICEACTION_STATE_SEARCH;
                return ACTIONRES_BUSY;
            }
            if (dist2 < 1.0f && p->target->IsReady() && !GetCar() && !p->target->GetCar())
            {
                p->state_time = act_mission->GetGame()->GetGameTime() + 800;
                p->state = POLICEACTION_STATE_ARREST_PLACE;
                if (p->mode == POLICEACTION_MODE_ARREST)
                {
                    if (p->target->inventory.GetWeaponInRightHand())
                        talkman.Say(17, 0, 0, 1000, 0, 100, SAYF_FREE | SAYF_RANDOM_DELAY | SAYF_ONCE);
                    else
                        talkman.Say(16, 0, 0, 1000, 0, 100, SAYF_FREE | SAYF_RANDOM_DELAY | SAYF_ONCE);
                }
                AIManager.police.SrackyPryc();
                AIManager.police.MamHoZmrdaUzHoNechte(p->target, this);
                AIManager.police.MakamSefe(true);
                if (p->target->GetType() != ACTOR_PLAYER)
                    return ACTIONRES_BUSY;
                AIManager.police.VseckyUbozakyStopni(this, p->target);
                ((C_player *)p->target)->LockControls(true);
                p->target->EraseDynColls();
                EraseDynColls();
                act_mission->GetGame()->GetShvestky()->SetArrestingPlayer(true);
                act_mission->GetGame()->GetShvestky()->DobreMiPokuril_MuzeJitDom(p->target, true);
                C_railway::SetSalinaVKine(true);
                return ACTIONRES_BUSY;
            }
            if (dist2 < 9.0f && !p->target->IsReady())
            {
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            if (p->target->GetCar() && dist2 < 9.0f)
            {
                if (HumanLookTo(this, other, time, true, false))
                    *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            uint seen = log->shot_time;
            if (act_mission->GetGame()->GetGameTime() - seen < 2000 && seen > 0)
            {
                AIManager.police.PlukovnikuRadsiHoSejmemNebudemSeSrat(p->target);
                return ACTIONRES_BUSY;
            }
            // dist2 takes how far the target may have moved from where the way leads (PC and PS2 both copy the
            // squared distance away here and put the tolerance in its place)
            dist = dist2;
            dist2 = dist2 > 100.0f ? 9.0f : 1.0f;
            if (!p->path || p->path->IsBlocked() || p->path->IsFailed())
            {
                p->state = POLICEACTION_STATE_FINDWAY;
                return ACTIONRES_BUSY;
            }
            Do_Crouched(false);
            v_2c = other - p->target_pos;
            if (p->path_time < act_mission->GetGame()->GetGameTime() && v_2c.Magnitude2() > dist2)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = POLICEACTION_STATE_FINDWAY;
                return ACTIONRES_BUSY;
            }
            p->path->Tick(time, this, dist > 4.0f, !target_visible);
            p->path->Update(this);
            if (p->path->GetState())
                *flags &= ~ACTIONSF_BREATHE;
            if (p->path->special)
            {
                other.y = 0.0f;
                v_84 = p->path->special->pos - pos;
                check_seg_special_1 *node = p->path->special;
                float node_radius = node->radius;
                if (v_84.Magnitude2() < node_radius * node_radius)
                {
                    if (!node->actor)
                        p->path->special->actor = act_mission->FindActorByName(node->name);
                    p->path->special = NULL;
                }
            }
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_GOTO_LAST:
        {
            Do_Crouched(false);
            if (target_visible)
            {
                *flags &= ~ACTIONSF_BREATHE;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->call_time += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                return ACTIONRES_BUSY;
            }
            if (!same_car)
            {
                pos = GetFrame()->GetWorldPos();
                other = p->last_pos;
                v_2c = other - pos;
                if (v_2c.Magnitude2() < 25.0f && p->state_time + 8000 < act_mission->GetGame()->GetGameTime())
                {
                    p->state = POLICEACTION_STATE_SEARCH;
                    return ACTIONRES_BUSY;
                }
                if (p->state_time + 30000 < act_mission->GetGame()->GetGameTime())
                {
                    p->state = POLICEACTION_STATE_SEARCH;
                    p->path_time = act_mission->GetGame()->GetGameTime();
                    return ACTIONRES_BUSY;
                }
            }
            if (p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->GetState())
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
                }
                p->state = POLICEACTION_STATE_TURN;
                p->state_time = act_mission->GetGame()->GetGameTime();
                GetSensors()->CancelSmellCon(p->target);
                return ACTIONRES_BUSY;
            }
            if (same_car && (p->target->GetType() == ACTOR_PLAYER || p->target->GetType() == ACTOR_ENTITY))
            {
                ai_blob *blob = TraceHuman(p->target, NULL);
                if (blob)
                {
                    if (p->last_pos_time < blob->time)
                    {
                        Event(p->target, ENTITY_EVENT_SNIFF, blob);
                        if (p->path)
                        {
                            p->path->Destroy();
                            delete p->path;
                        }
                        p->path = NULL;
                        p->state = POLICEACTION_STATE_FINDWAY_LAST;
                        return ACTIONRES_BUSY;
                    }
                    delete blob;
                }
            }
            if (!p->path && p->state_time + 5000 < act_mission->GetGame()->GetGameTime())
            {
                p->state = POLICEACTION_STATE_SEARCH;
                p->chase_timer += 5000;
                return ACTIONRES_BUSY;
            }
            if (!b_4d)
            {
                p->state = POLICEACTION_STATE_SEARCH;
                return ACTIONRES_BUSY;
            }
            p->state = POLICEACTION_STATE_FINDWAY_LAST;
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_FINDWAY_LAST:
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
                return ACTIONRES_BUSY;
            }
            GetSensors()->CancelSmellCon(p->target);
            p->state = POLICEACTION_STATE_SEARCH;
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_HEARD:
        {
            Do_Crouched(false);
            if (target_visible)
            {
                *flags &= ~ACTIONSF_BREATHE;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->call_time += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                return ACTIONRES_BUSY;
            }
            if (GetSensors()->Hear(p->target, &p->last_pos, NULL, 2))
            {
                AIManager.police.PlukovnikuRadsiHoSejmemNebudemSeSrat(p->target);
                return ACTIONRES_DONE;
            }
            if (GetSensors()->Hear(p->target, &p->last_pos, NULL, 1))
            {
                p->state_time = act_mission->GetGame()->GetGameTime();
                p->last_dir = p->last_pos - GetFrame()->GetWorldPos();
                p->last_dir.NormalizeStepwiseYZX();
                p->state = POLICEACTION_STATE_TURN;
                return ACTIONRES_BUSY;
            }
            p->call_time += 2000;
            p->state = POLICEACTION_STATE_CHASE;
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_FINDWAY_HEARD:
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
                p->state_time = act_mission->GetGame()->GetGameTime();
                p->state = POLICEACTION_STATE_HEARD;
                return ACTIONRES_BUSY;
            }
            p->state = POLICEACTION_STATE_SEARCH;
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_TURN:
        {
            pos = GetFrame()->GetWorldPos() + p->last_dir;
            diff = GetFrame()->GetWorldDir();
            if (diff.Dot(p->last_dir) < 0.05f)
            {
                Turn_Turn();
                *flags &= ~ACTIONSF_BREATHE;
                p->state = POLICEACTION_STATE_LOOK;
                p->state_time = act_mission->GetGame()->GetGameTime();
                return ACTIONRES_BUSY;
            }
            uint strafe = (rnd(256) & (STRAFEF_STANDUP | STRAFEF_CROUCH)) | STRAFEF_FRONT | STRAFEF_RUN;
            action_manager.AddModifier(action_manager.NewStrafe(this, 1000, strafe, 1.0f, action->uid));
            action_manager.AddModifier(action_manager.NewSideLook(p->last_dir, 1.0f, 500, action->uid));
            p->state = POLICEACTION_STATE_LOOK;
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_LOOK:
            if (target_visible)
            {
                p->call_time += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                return ACTIONRES_BUSY;
            }
            if (heard)
            {
                p->call_time += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                return ACTIONRES_BUSY;
            }
            if (p->state_time + 3000 < act_mission->GetGame()->GetGameTime())
            {
                p->state = POLICEACTION_STATE_SEARCH;
                p->chase_timer += 5000;
                return ACTIONRES_BUSY;
            }
            return ACTIONRES_BUSY;

        case POLICEACTION_STATE_WAIT:
            p->chase_timer += time;
            if (p->state_time < act_mission->GetGame()->GetGameTime())
            {
                p->call_time += 2000;
                p->state = POLICEACTION_STATE_CHASE;
            }
            return ACTIONRES_BUSY;

        case POLICEACTION_STATE_SEARCH:
        {
            ai_action *modifier;
            if (target_visible || heard || (b_4d && same_car))
            {
                p->call_time += 2000;
                p->state = POLICEACTION_STATE_CHASE;
                action_manager.SignalToChilds(AIACTIONF_STOP, action->uid);
                return ACTIONRES_BUSY;
            }
            p->chase_timer += time;
            p->look_timer += time;
            if (p->look_delay < p->look_timer)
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
                p->look_timer = 0;
                p->look_delay = rnd(10000);
            }
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_ARREST_PLACE:
        {
            S_vector offset;
            p->target->Do_WeaponDrop();
            if (p->state_time > act_mission->GetGame()->GetGameTime())
                return ACTIONRES_BUSY;
            WeaponChoose(8);
            if (p->target->vehicle_action)
                return ACTIONRES_IDLE;
            action_manager.SignalToChilds(AIACTIONF_ABORT, action->uid);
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
                tDynamicCollObject *hit = (tDynamicCollObject *)666;
                offset = diff * 1.5692892f;
                for (uint i = 0; hit && i < 32; i++)
                {
                    v_2c = other + offset;
                    hit = gifCollision.TestLineHDynamic(other + S_vector(0.0f, 0.75f, 0.0f), v_2c - other, NULL, NULL,
                        DYNCOLLF_UPPER | DYNCOLLF_TRIGGER | DYNCOLLF_UNKNOWN_10000 | DYNCOLLF_SEAGULL);
                    if (hit)
                        AIManager.RotateVect(offset, 0.196f);
                }
                diff = v_2c - other;
                diff.y = 0.0f;
                diff.Normalize();
                AIManager.RotateVect(diff, 0.09948f);
                break;
            }
            case POLICEACTION_MODE_ARREST:
            {
                tDynamicCollObject *hit = (tDynamicCollObject *)666;
                offset = diff * 1.16636f;
                for (uint i = 0; hit && i < 32; i++)
                {
                    v_2c = other + offset;
                    hit = gifCollision.TestLineHDynamic(other + S_vector(0.0f, 0.75f, 0.0f), v_2c - other, NULL, NULL,
                        DYNCOLLF_UPPER | DYNCOLLF_TRIGGER | DYNCOLLF_UNKNOWN_10000 | DYNCOLLF_SEAGULL);
                    if (hit)
                        AIManager.RotateVect(offset, 0.196f);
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
            p->state_time = 0;
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_ARREST:
        {
            uint length_this;
            uint length_target;
            if (p->state_time > act_mission->GetGame()->GetGameTime())
            {
                Do_Breath();
                p->target->Do_Breath();
                return ACTIONRES_BUSY;
            }
            *flags &= ~ACTIONSF_BREATHE;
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
            p->state_time = length_this > length_target ? length_this : length_target;
            p->state_time += act_mission->GetGame()->GetGameTime();
            if (p->mode == POLICEACTION_MODE_ARREST)
                AIManager.police.PlukovnikuMamZmrdaPlayera();
            p->state = POLICEACTION_STATE_END;
            return ACTIONRES_BUSY;
        }

        case POLICEACTION_STATE_END:
            if (act_mission->GetGame()->GetGameTime() <= p->state_time)
            {
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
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
                act_mission->GetGame()->GetShvestky()->SetArrestingPlayer(false);
                act_mission->GetGame()->ScoreSet(act_mission->GetGame()->GetScore() - 1000);
            }
            Event(this, ENTITY_EVENT_POLICE_NOCAR, NULL);
            return ACTIONRES_DONE;
        }
        return 0;
    }

    case AIACTION_SEARCH:
        {
            ai_search_params *params = (ai_search_params *)action->params;
            if (action->flags && (action->flags & AIACTIONF_STOP))
            {
                PoseNullRotate();
                return ACTIONRES_DONE;
            }
            Do_Aimed(false);
            switch (params->state)
            {
            case SEARCH_STATE_FINDWAY:
                rerouted = false;
                if (params->path && params->path->IsBlocked())
                {
                    rerouted = true;
                    if (params->path->HasBlockedCon())
                        AddBlockedCon(&params->path->blocked);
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
                    search->max_dist_sq = 2.0f;
                    search->max_center_dist_sq = params->max_center_dist_sq;
                    search->best_weight = -66666.0f;
                    search->best_node = -1;
                    bool found = AIManager.wayfind.FindWaySEARCH(search, params->way_mode, 7, rerouted);
                    delete search;
                    if (found)
                    {
                        params->path = AIManager.wayfind.GetOptimalPath();
                        params->path->GetNextNormalWaypoint(pos, false);
                        params->state = SEARCH_STATE_WALK;
                        return ACTIONRES_BUSY;
                    }
                }
                params->look_until = act_mission->GetGame()->GetGameTime() + rnd(2000) + 2000;
                params->look_timer = 0;
                params->back_look_timer = 0;
                params->state = SEARCH_STATE_LOOK;
                return ACTIONRES_BUSY;
            case SEARCH_STATE_WALK:
                pos = GetFrame()->GetWorldPos();
                if (params->path && !params->path->IsBlocked() && !params->path->IsFailed())
                {
                    Do_Crouched(false);
                    params->path->Tick(time, this, true, true);
                    params->path->Update(this);
                    if (params->path->GetState())
                    {
                        *flags &= ~ACTIONSF_BREATHE;
                        if (params->path->special)
                        {
                            other.y = 0.0f;
                            v_84 = params->path->special->pos - pos;
                            if (v_84.Magnitude2() < params->path->special->radius * params->path->special->radius)
                            {
                                if (!params->path->special->actor)
                                    params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                                params->path->special = NULL;
                                return ACTIONRES_BUSY;
                            }
                        }
                        return ACTIONRES_BUSY;
                    }
                    params->look_until = act_mission->GetGame()->GetGameTime() + rnd(2000) + 2000;
                    params->look_timer = 0;
                    params->back_look_timer = 0;
                    params->state = SEARCH_STATE_LOOK;
                    params->path->Destroy();
                    delete params->path;
                    params->path = NULL;
                    return ACTIONRES_BUSY;
                }
                params->state = SEARCH_STATE_FINDWAY;
                return ACTIONRES_BUSY;
            case SEARCH_STATE_WALK2:
                pos = GetFrame()->GetWorldPos();
                if (params->path && !params->path->IsBlocked() && !params->path->IsFailed())
                {
                    Do_Crouched(false);
                    params->path->Tick(time, this, true, false);
                    params->path->Update(this);
                    if (params->path->GetState())
                        *flags &= ~ACTIONSF_BREATHE;
                    if (params->path->special)
                    {
                        other.y = 0.0f;
                        v_84 = params->path->special->pos - pos;
                        if (v_84.Magnitude2() < params->path->special->radius * params->path->special->radius)
                        {
                            if (!params->path->special->actor)
                                params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                            params->path->special = NULL;
                            return ACTIONRES_BUSY;
                        }
                    }
                }
                params->state = SEARCH_STATE_FINDWAY2;
                return ACTIONRES_BUSY;
            case SEARCH_STATE_FINDWAY2:
                rerouted = false;
                if (params->path && params->path->IsBlocked())
                {
                    rerouted = true;
                    if (params->path->HasBlockedCon())
                        AddBlockedCon(&params->path->blocked);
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
                if (AIManager.wayfind.FindWaySHORTEST(pos, other, params->way_mode, rerouted))
                {
                    params->path = AIManager.wayfind.GetOptimalPath();
                    params->path->GetNextNormalWaypoint(pos, false);
                    params->state = SEARCH_STATE_WALK2;
                    return ACTIONRES_BUSY;
                }
                params->look_until = act_mission->GetGame()->GetGameTime() + rnd(2000) + 2000;
                params->look_timer = 0;
                params->back_look_timer = 0;
                params->state = SEARCH_STATE_LOOK;
                return ACTIONRES_BUSY;
            case SEARCH_STATE_LOOK:
                if (params->look_until < act_mission->GetGame()->GetGameTime())
                {
                    params->state = SEARCH_STATE_WALK;
                    return ACTIONRES_BUSY;
                }
                params->look_timer += time;
                params->back_look_timer += time;
                if (rnd(10000) < params->look_timer)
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
                    params->look_timer = 0;
                    return ACTIONRES_BUSY;
                }
                if (rnd(16000) != params->back_look_timer)
                    return ACTIONRES_BUSY;
                pos = GetFrame()->GetWorldDir();
                action_manager.NewModifier(action_manager.NewBackLook(pos, 2000, true, action->uid));
                params->back_look_timer = 0;
                return ACTIONRES_BUSY;
            }
            // The default path at 0x517392 returns zero for an unknown search state.
            break;
        }
    case AIACTION_KICKDRIVER:
        {
            S_vector target_pos;
            S_vector seat_dir;
            S_vector diff;
            S_vector2 flat;
            ai_kickdriver_params *params = (ai_kickdriver_params *)action->params;
            if (params->state == KICKDRIVER_STATE_KICKED)
            {
                action->time = act_mission->GetGame()->GetGameTime();
                params->state = KICKDRIVER_STATE_WAIT;
                return ACTIONRES_BUSY;
            }
            if (params->state == KICKDRIVER_STATE_WAIT)
            {
                target_pos = params->human->GetFrame()->GetWorldPos();
                // The result is written in both exits; one return after the test compiles worse
                if (params->human->vehicle_action && HumanLookTo(this, target_pos, time, true, false))
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return act_mission->GetGame()->GetGameTime() - action->time > 5000 ? 1 : 3;
                }
                return act_mission->GetGame()->GetGameTime() - action->time > 5000 ? 1 : 3;
            }
            ai_character_log *log = GetLogs()->GetLog(params->human);
            if (!log)
                return ACTIONRES_DONE;
            if (act_mission->GetGame()->GetGameTime() - log->seen_time > 20000)
                return ACTIONRES_DONE;
            if (GetCar())
            {
                Use_Actor(GetCar(), HUMAN_USE_OUT, 0, 0);
                return ACTIONRES_BUSY;
            }
            if (!params->human->GetCar())
                return ACTIONRES_DONE;
            if (params->human->GetCar()->GetType() != ACTOR_CAR)
                return ACTIONRES_DONE;
            if (params->car != params->human->GetCar())
                return ACTIONRES_DONE;
            int seat = -1;
            for (uint i = 0; i < params->car->GetNumSeats(); i++)
            {
                if (params->car->GetOwner(i) == params->human)
                    seat = i;
            }
            if (seat == -1)
                return ACTIONRES_DONE;
            if (!params->car->GetPlacementFromTCK1(seat, target_pos, seat_dir, false))
                return ACTIONRES_DONE;
            params->car = params->human->GetCar();
            diff = GetFrame()->GetWorldPos() - params->human->GetFrame()->GetWorldPos();
            if (diff.Magnitude2() > params->max_dist_sq)
                return ACTIONRES_DONE;
            diff = GetFrame()->GetWorldPos() - target_pos;
            flat.x = diff.x;
            flat.y = diff.z;
            float flat_sq = flat.Square();
            // The original jumps into the throwing out of the branch below; written out twice it compiles worse
            if (flat_sq < params->door_dist_sq)
                goto throw_out;
            if (flat_sq < 25.0f && !params->car->IsCarUsable(CARUSABLE_WHEELS))
            {
                if (action_manager.hasAction(AIACTION_NORMALFIGHT, NULL, false))
                    return ACTIONRES_DONE;
                if (action_manager.hasAction(AIACTION_CROUCHFIGHT, NULL, false))
                    return ACTIONRES_DONE;
                if (action_manager.hasAction(AIACTION_CORNERFIGHT, NULL, false))
                    return ACTIONRES_DONE;
                if (action_manager.hasAction(AIACTION_FIRE, NULL, false))
                    return ACTIONRES_DONE;
                if (action_manager.hasAction(AIACTION_POLICEACTION, NULL, false))
                    return ACTIONRES_DONE;
            throw_out:
                if (HumanLookTo(this, target_pos + seat_dir, time, true, false))
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
                }
                Do_ThrowCocotFromCar(params->car, seat);
                params->state = KICKDRIVER_STATE_KICKED;
                return ACTIONRES_BUSY;
            }
            if (action->time && params->path && !params->path->IsBlocked() && !params->path->IsFailed())
            {
                diff = target_pos - params->pos;
                diff.y = 0.0f;
                float sq = diff.Magnitude2();
                if (sq > params->door_dist_sq)
                {
                    if (flat.Square() > 16.0f)
                    {
                        if (sq > 4.0f)
                        {
                            params->path->Destroy();
                            delete params->path;
                            params->path = NULL;
                            if (HumanLookTo(this, target_pos, time, true, false))
                                *flags &= ~ACTIONSF_BREATHE;
                            return ACTIONRES_BUSY;
                        }
                    }
                    else if (params->path)
                    {
                        params->path->Destroy();
                        delete params->path;
                        params->path = NULL;
                        if (HumanLookTo(this, target_pos, time, true, false))
                            *flags &= ~ACTIONSF_BREATHE;
                        if (action->time + 400 >= act_mission->GetGame()->GetGameTime())
                            return ACTIONRES_BUSY;
                        goto restart_path;
                    }
                }
                params->path->Tick(time, this, true, true);
                params->path->Update(this);
                if (params->path->special)
                {
                    other.y = 0.0f;
                    other = params->path->special->pos - pos;
                    if (other.Magnitude2() < params->path->special->radius * params->path->special->radius)
                    {
                        if (!params->path->special->actor)
                            params->path->special->actor = act_mission->FindActorByName(params->path->special->name);
                        params->path->special = NULL;
                        return ACTIONRES_BUSY;
                    }
                }
                if (params->path->GetState())
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
                }
                goto restart_path;
            }
            if (params->path && params->path->IsBlocked())
            {
                if (params->path)       // tested twice, as the original does (one test compiles worse)
                {
                    if (params->path->HasBlockedCon())
                        AddBlockedCon(&params->path->blocked);
                    params->path->Destroy();
                    delete params->path;
                    params->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                AIManager.wayfind.FindWaySHORTEST(pos, target_pos, params->way_mode, true);
                params->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                action->time = act_mission->GetGame()->GetGameTime();
                if (!params->path)
                    return ACTIONRES_BUSY;
                params->path->GetNextNormalWaypoint(pos, false);
                return ACTIONRES_BUSY;
            }
            if ((params->path && params->path->IsFailed())
                || action->time + 1000 < act_mission->GetGame()->GetGameTime())
            {
            restart_path:
                if (params->path)
                {
                    params->path->Destroy();
                    delete params->path;
                    params->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.FindWaySHORTEST(pos, target_pos, params->way_mode, false);
                params->path = AIManager.wayfind.GetOptimalPath();
                action->time = act_mission->GetGame()->GetGameTime();
                if (!params->path)
                    return ACTIONRES_BUSY;
                params->path->GetNextNormalWaypoint(pos, false);
                params->pos = target_pos;
                return ACTIONRES_BUSY;
            }
            if (HumanLookTo(this, target_pos, time, true, false))
                *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        }
    case AIACTION_HOSTILECOVERAGE:
        {
            ai_hostilecoverage_params *params = (ai_hostilecoverage_params *)action->params;
            if (action->flags && (action->flags & AIACTIONF_STOP))
            {
                PoseNullRotate();
                return ACTIONRES_DONE;
            }
            if (GetCar())
                return ACTIONRES_BUSY;
            uint now = act_mission->GetGame()->GetGameTime();
            switch (params->state)
            {
            case HOSTILECOVERAGE_STATE_NEW:
                PoseNullRotate();
                if (params->look_dot > 0.7f)
                {
                    params->state = HOSTILECOVERAGE_STATE_POSE;
                    break;
                }
                if (params->look_dot < -0.7f)
                {
                    Turn_Turn();
                    params->state = HOSTILECOVERAGE_STATE_POSE_TURNED;
                }
                params->state = HOSTILECOVERAGE_STATE_LOOK;
                return ACTIONRES_BUSY;
            case HOSTILECOVERAGE_STATE_POSE:
                v_2c = neck->GetWorldPos() + params->look_dir * 10.0f;
                if (aimed)
                    PoseSetPoseAimed(v_2c);
                else
                    PoseSetPoseNormal(v_2c);
                params->state = HOSTILECOVERAGE_STATE_WATCH;
                return ACTIONRES_BUSY;
            case HOSTILECOVERAGE_STATE_POSE_TURNED:
                v_2c = neck->GetWorldPos() + params->look_dir * 10.0f;
                if (aimed)
                    PoseSetPoseAimed(v_2c);
                else
                    PoseSetPoseNormal(v_2c);
                params->state = HOSTILECOVERAGE_STATE_WATCH;
                return ACTIONRES_BUSY;
            case HOSTILECOVERAGE_STATE_LOOK:
                other = neck->GetWorldPos() + params->look_dir * 10.0f;
                if (HumanLookTo(this, other, time, true, false))
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
                }
                params->state = HOSTILECOVERAGE_STATE_WATCH;
                break;
            }
            pos = neck->GetWorldPos();
            other = neck->GetWorldDir();
            diff = params->coverage.pos - pos;
            if (diff.Magnitude2() > 0.25f)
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
            if (now <= params->next_time)
                return ACTIONRES_BUSY;
            uint look = params->coverage.GetLook(v_2c);
            params->next_time = now + rnd(params->interval) + params->interval;
            if (look == params->look)
                return ACTIONRES_BUSY;
            params->state = HOSTILECOVERAGE_STATE_NEW;
            params->look_dir = v_2c;
            params->look_dir.y = 0.0f;
            params->look = look;
            params->look_dot = other.Dot(v_2c);
            return ACTIONRES_BUSY;
        }
    case AIACTION_CARJUMP:
        {
            ai_carjump_params *params = (ai_carjump_params *)action->params;
            S_vector velocity;
            S_vector to_car;
            S_vector rel;
            float limit;                        // the squared distance to the car found, for both kinds of car
            if (action->flags && (action->flags & AIACTIONF_ABORT))
                return ACTIONRES_DONE;
            if (GetCar())
                return ACTIONRES_BUSY;
            if ((params->flags & CARJUMPF_ASKED) && params->check_time + 1000 > act_mission->GetGame()->GetGameTime())
                return ACTIONRES_IDLE;
            params->check_time = act_mission->GetGame()->GetGameTime();
            if (GetCar())
                return ACTIONRES_IDLE;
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
                        // The negated compares of both searches are the original's (`<=` lowers the match)
                        if (!(fabs(rel.y) > 2.0))
                        {
                            float speed = ((C_car *)act)->GetSpeed();
                            if (!(speed < 0.7f))
                            {
                                float reach = speed * 1.8f;
                                dist = rel.Magnitude();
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
                            if (to_car.Magnitude2() > limit)
                                found = NULL;
                        }
                        if (found)
                            goto jump;
                    }
                    if (act->GetType() == ACTOR_TRAFFIC_CAR)
                    {
                        // A copy of the vector, as the original calls its copy constructor here (0x518c4f)
                        std::vector<C_traffic_car::S_ELEMENT *> elems = C_traffic_car::GetElems();
                        uint j = elems.size();
                        if (j)
                        {
                            do
                            {
                                j--;
                                C_car *car = elems[j]->orig_car;
                                if (!car)
                                    car = elems[j]->car;
                                rel = this->pos - car->GetPos();
                                if (!(fabs(rel.y) > 2.0))
                                {
                                    float speed = car->GetSpeed();
                                    if (!(speed < 0.7f))
                                    {
                                        float reach = speed * 1.8f;
                                        dist = rel.Magnitude();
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
                            if (to_car.Magnitude2() > limit)
                                found = NULL;
                        }
                        if (found)
                            goto jump;
                    }
                } while (i);
            }
            if (params->flags & CARJUMPF_ASKED)
                return ACTIONRES_IDLE;
            return ACTIONRES_DONE;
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
            if (params->flags & CARJUMPF_ASKED)
                return ACTIONRES_BUSY;
            return ACTIONRES_DONE;
        }

    case AIACTION_CARSTOP:
    {
        ai_car_params *p = (ai_car_params *)action->params;
        S_vector delta;
        bool had_way;
        if (action->flags && (action->flags & AIACTIONF_ABORT))
            return ACTIONRES_DONE;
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
                return ACTIONRES_BUSY;
            AIManager.wayfind.FindWaySHORTEST(delta, p->pos, p->way_mode, had_way);
            p->path = AIManager.wayfind.GetOptimalPath();
            if (p->path)
                p->state = CARSTOP_STATE_WALK;
            p->time = now + 1500;
            return ACTIONRES_BUSY;

        case CARSTOP_STATE_WALK:
            delta = GetFrame()->GetWorldPos() - p->car->GetFrame()->GetWorldPos();
            if (delta.Magnitude2() < 16.0f)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = CARSTOP_STATE_DODGE;
                return ACTIONRES_BUSY;
            }
            delta = GetFrame()->GetWorldPos() - p->pos;
            delta.y = 0.0f;
            if (delta.Magnitude2() < 0.1f)
            {
                p->state = CARSTOP_STATE_KNOCK;
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                return ACTIONRES_BUSY;
            }
            if (action->time && p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->special)
                {
                    delta = GetFrame()->GetWorldPos();
                    other = p->path->special->pos - delta;
                    other.y = 0.0f;
                    float radius = p->path->special->radius;
                    if (other.Magnitude2() < radius * radius)
                    {
                        if (!p->path->special->actor)
                            p->path->special->actor = act_mission->FindActorByName(p->path->special->name);
                        p->path->special = NULL;
                        *flags &= ~ACTIONSF_BREATHE;
                        return ACTIONRES_BUSY;
                    }
                }
                if (p->path->GetState())
                    *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            p->state = CARSTOP_STATE_FINDWAY;
            return ACTIONRES_BUSY;

        case CARSTOP_STATE_KNOCK:
            other = p->car->GetFrame()->GetWorldPos();
            delta = GetFrame()->GetWorldPos() - other;
            if (delta.Magnitude2() < 16.0f)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = CARSTOP_STATE_DODGE;
                return ACTIONRES_BUSY;
            }
            if (!HumanLookTo(this, other, time, true, false))
            {
                Do_Holster();
                Do_Aimed(false);
                // STRING: GAME 0x634f38
                Do_PlayAnim("BuseniNaDvere.I3D", true, false);
            }
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;

        case CARSTOP_STATE_DODGE:
        {
            v_2c = GetFrame()->GetWorldDir();
            other = p->car->GetFrame()->GetWorldPos();
            delta = GetFrame()->GetWorldPos();
            other -= delta;
            dist = other.Magnitude();
            other /= dist;
            if (other.Dot(v_2c) > 0.866f)
            {
                if (dist < 3.0f && p->car->GetSpeed() > 3.0f)
                {
                    if (p->car->GetSpeed() > 8.0f)
                    {
                        action_manager.AddModifier(action_manager.NewCarJump(CARJUMPF_ASKED, action->uid));
                        return ACTIONRES_BUSY;
                    }
                    Go_Back();
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
                }
                if (!HumanLookTo(this, other, time, true, false))
                {
                    Do_Holster();
                    Do_Aimed(false);
                    Do_PlayAnim("BuseniNaDvere.I3D", true, false);
                }
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            if (HumanLookTo(this, other, time, true, false))
                *flags &= ~ACTIONSF_BREATHE;
            if (dist < 3.0f && p->car->GetSpeed() > 3.0f)
            {
                if (p->car->GetSpeed() > 9.0f)
                {
                    action_manager.AddModifier(action_manager.NewCarJump(CARJUMPF_ASKED, action->uid));
                    return ACTIONRES_BUSY;
                }
                delta = UpCross(v_2c);
                if (delta.Dot(other) > 0.0f)
                    Go_Left(true);
                else
                    Go_Right(true);
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            return ACTIONRES_BUSY;
        }
        }
        break;
    }

    case AIACTION_CARAIM:
    {
        ai_car_params *p = (ai_car_params *)action->params;
        S_vector delta;
        bool had_way;
        if (action->flags && (action->flags & AIACTIONF_ABORT))
            return ACTIONRES_DONE;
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
                return ACTIONRES_BUSY;
            AIManager.wayfind.FindWaySHORTEST(delta, p->pos, p->way_mode, had_way);
            p->path = AIManager.wayfind.GetOptimalPath();
            if (p->path)
                p->state = CARAIM_STATE_WALK;
            p->time = now + 1500;
            return ACTIONRES_BUSY;

        case CARAIM_STATE_WALK:
            delta = GetFrame()->GetWorldPos() - p->pos;
            if (delta.Magnitude2() < 25.0f)
            {
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                }
                p->path = NULL;
                p->state = CARAIM_STATE_AIM;
                return ACTIONRES_BUSY;
            }
            if (action->time && p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->special)
                {
                    delta = GetFrame()->GetWorldPos();
                    other = p->path->special->pos - delta;
                    other.y = 0.0f;
                    float radius = p->path->special->radius;
                    if (other.Magnitude2() < radius * radius)
                    {
                        if (!p->path->special->actor)
                            p->path->special->actor = act_mission->FindActorByName(p->path->special->name);
                        p->path->special = NULL;
                        *flags &= ~ACTIONSF_BREATHE;
                        return ACTIONRES_BUSY;
                    }
                }
                if (p->path->GetState())
                    *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            p->state = CARAIM_STATE_FINDWAY;
            return ACTIONRES_BUSY;

        case CARAIM_STATE_AIM:
            other = p->car->GetFrame()->GetWorldPos();
            Do_Aimed(true);
            if (HumanLookTo(this, other, time, true, false))
            {
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            Do_Aimed(true);
            return ACTIONRES_BUSY;
        }
        break;
    }

    case AIACTION_POLICECALL:
    {
        ai_policecall_params *p = (ai_policecall_params *)action->params;
        uint now = act_mission->GetGame()->GetGameTime();
        if (p->deadline < now)
            return ACTIONRES_DONE;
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
                if (!(pos.Magnitude2() > 1.0f))
                    goto policecall_phone_found;
            }
            for (int i = Min(p->phone, phones.size() - 1); i >= 0; i--)
            {
                if (phones[i].frame)
                    pos = phones[i].frame->GetWorldPos() - p->phone_pos;
                else
                    pos = phones[i].cache_model->pos - p->phone_pos;
                if (pos.Magnitude2() < 1.0f)
                {
                    p->phone = i;
                    goto policecall_phone_found;
                }
            }
            return ACTIONRES_DONE;
        }
    policecall_phone_found:
        switch (p->state)
        {
        case POLICECALL_STATE_WALK:
            if (p->path && p->path->stuck_count > 30)
            {
                if (!action_manager.hasAction(AIACTION_STRAFEHIM, NULL, false))
                    action_manager.AddModifier(action_manager.NewStrafeHim(this, 0, action->uid));
                return ACTIONRES_BUSY;
            }
            pos = p->pos - GetFrame()->GetWorldPos();
            pos.y = 0.0f;
            if (pos.Magnitude2() < 0.09f)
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
            if (action->time && p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, true);
                p->path->Update(this);
                if (p->path->special)
                {
                    // y is cleared before the difference overwrites it (the original and PS2 alike)
                    other.y = 0.0f;
                    other = p->path->special->pos - pos;
                    float radius = p->path->special->radius;
                    if (other.Magnitude2() < radius * radius)
                    {
                        if (!p->path->special->actor)
                            p->path->special->actor = act_mission->FindActorByName(p->path->special->name);
                        p->path->special = NULL;
                        return ACTIONRES_BUSY;
                    }
                }
                if (p->path->GetState())
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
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
                AIManager.wayfind.FindWaySHORTEST(pos, p->pos, p->way_mode, true);
                p->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                if (p->path)
                    p->path->GetNextNormalWaypoint(pos, false);
                else
                    return ACTIONRES_DONE;
                return ACTIONRES_BUSY;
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
            AIManager.wayfind.FindWaySHORTEST(pos, p->pos, p->way_mode, true);
            p->path = AIManager.wayfind.GetOptimalPath();
            AIManager.wayfind.ClearBlockedCons();
            if (p->path)
                p->path->GetNextNormalWaypoint(pos, false);
            else
                return ACTIONRES_DONE;
            return ACTIONRES_BUSY;

        case POLICECALL_STATE_FACE:
            pos = p->phone_pos - GetFrame()->GetWorldPos();
            pos.y = 0.0f;
            if (pos.Magnitude2() > 0.25f)
            {
                p->state = POLICECALL_STATE_COME;
                return ACTIONRES_BUSY;
            }
            pos = GetFrame()->GetWorldPos() + (p->phone_pos - p->pos);
            if (HumanLookTo(this, pos, time, true, false))
            {
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            if (p->path)
            {
                p->path->Destroy();
                delete p->path;
            }
            p->path = NULL;
            p->state = POLICECALL_STATE_DIAL;
            return ACTIONRES_BUSY;

        case POLICECALL_STATE_COME:
            if (p->path && p->path->stuck_count > 10)
                return ACTIONRES_DONE;
            pos = p->phone_pos - GetFrame()->GetWorldPos();
            pos.y = 0.0f;
            if (pos.Magnitude2() < 0.01f)
            {
                p->state = POLICECALL_STATE_FACE;
                Do_Breath();
                return ACTIONRES_BUSY;
            }
            if (action->time && p->path && !p->path->IsBlocked() && !p->path->IsFailed())
            {
                p->path->Tick(time, this, true, false);
                p->path->Update(this);
                if (p->path->special)
                {
                    other.y = 0.0f;
                    other = p->path->special->pos - pos;
                    float radius = p->path->special->radius;
                    if (other.Magnitude2() < radius * radius)
                    {
                        if (!p->path->special->actor)
                            p->path->special->actor = act_mission->FindActorByName(p->path->special->name);
                        p->path->special = NULL;
                        return ACTIONRES_BUSY;
                    }
                }
                if (p->path->GetState())
                {
                    *flags &= ~ACTIONSF_BREATHE;
                    return ACTIONRES_BUSY;
                }
                if (p->path)
                {
                    p->path->Destroy();
                    delete p->path;
                    p->path = NULL;
                }
                pos = GetFrame()->GetWorldPos();
                AIManager.wayfind.SetBlockedCons(&blocked_cons);
                AIManager.wayfind.FindWaySHORTEST(pos, p->pos, p->way_mode, true);
                p->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                if (p->path)
                    p->path->GetNextNormalWaypoint(pos, false);
                else
                    return ACTIONRES_DONE;
                return ACTIONRES_BUSY;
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
                AIManager.wayfind.FindWaySHORTEST(pos, p->phone_pos, p->way_mode, true);
                p->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                if (p->path)
                    p->path->GetNextNormalWaypoint(pos, false);
                else
                    return ACTIONRES_DONE;
                return ACTIONRES_BUSY;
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
                AIManager.wayfind.FindWaySHORTEST(pos, p->phone_pos, p->way_mode, true);
                p->path = AIManager.wayfind.GetOptimalPath();
                AIManager.wayfind.ClearBlockedCons();
                if (p->path)
                    p->path->GetNextNormalWaypoint(pos, false);
                else
                    return ACTIONRES_DONE;
                return ACTIONRES_BUSY;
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
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;

        case POLICECALL_STATE_TALK:
            if (anim_id != ANIM_BREATH01A)
            {
                p->state = POLICECALL_STATE_COME;
                return ACTIONRES_BUSY;
            }
            if (p->deadline - now < 5000)
                p->state = POLICECALL_STATE_REPORT;
            *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;

        case POLICECALL_STATE_REPORT:
        {
            if (anim_id != ANIM_BREATH01A)
            {
                p->state = POLICECALL_STATE_COME;
                return ACTIONRES_BUSY;
            }
            ai_police_action *police_action = AIManager.police.CoVlastneRobimPlukovniku(this);
            if (police_action)
                act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(police_action->suspect);
            else
                act_mission->GetGame()->GetShvestky()->NabonzovalJsemHo(act_mission->GetGame()->GetPlayer());
            p->state = POLICECALL_STATE_HANGUP;
            return ACTIONRES_BUSY;
        }

        case POLICECALL_STATE_HANGUP:
            if (anim_id == ANIM_BREATH01A && p->deadline - now >= 3000)
            {
                *flags &= ~ACTIONSF_BREATHE;
                return ACTIONRES_BUSY;
            }
            p->state = POLICECALL_STATE_WALK;
            p->phone = -1;
            return ACTIONRES_BUSY;
        }
        break;
    }

    case AIACTION_STRAFEHIM:
    {
        ai_strafehim_params *p = (ai_strafehim_params *)action->params;
        S_vector dir;
        S_vector from;
        if (!p->human->GetAlive())
            return ACTIONRES_DONE;
        if (act_mission->GetGame()->GetGameTime() > p->time)
            return ACTIONRES_DONE;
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
                *flags &= ~ACTIONSF_BREATHE;
            return ACTIONRES_BUSY;
        }
        from = p->human->GetFrame()->GetWorldPos();
        from.y += 0.6f;
        dir = p->human->GetFrame()->GetWorldDir();
        for (int i = 0; i < 8; i++)
        {
            if (!gifCollision.TestSphereB(from, dir * 0.7f, 0.3f, NULL, NULL, STRAFE_COLL_FLAGS, 0))
            {
                p->flags |= i | STRAFEDIR_CHOSEN;
                if (p->human->GetType() == ACTOR_PLAYER)
                {
                    AIManager.groups.LockUntil(act_mission->GetGame()->GetGameTime() + 800);
                    ((C_player *)p->human)->LockControls(true);
                }
                return ACTIONRES_BUSY;
            }
            RotateDir(dir, -0.7853981f);
        }
        return ACTIONRES_DONE;
    }

    case AIACTION_STRAFEBEWARE:
    {
        ai_strafebeware_params *p = (ai_strafebeware_params *)action->params;
        S_vector dir;
        S_vector from;
        S_vector rdir;
        S_vector2 a2;
        S_vector2 b2;
        *flags &= ~ACTIONSF_BREATHE;
        if (act_mission->GetGame()->GetGameTime() > p->time)
            return ACTIONRES_DONE;
        if (p->flags & STRAFEDIR_CHOSEN)
        {
            switch (p->flags & STRAFEDIR_MASK)
            {
            case STRAFEDIR_FRONT:
                Go_Front(false);
                return ACTIONRES_BUSY;
            case STRAFEDIR_FRONT_RIGHT:
                Go_FrontRight(false);
                return ACTIONRES_BUSY;
            case STRAFEDIR_RIGHT:
                Go_Right(false);
                return ACTIONRES_BUSY;
            case STRAFEDIR_BACK_RIGHT:
                Go_BackRight();
                return ACTIONRES_BUSY;
            case STRAFEDIR_BACK:
                Go_Back();
                return ACTIONRES_BUSY;
            case STRAFEDIR_BACK_LEFT:
                Go_BackLeft();
                return ACTIONRES_BUSY;
            case STRAFEDIR_LEFT:
                Go_Left(false);
                return ACTIONRES_BUSY;
            case STRAFEDIR_FRONT_LEFT:
                Go_FrontLeft(false);
                return ACTIONRES_BUSY;
            }
            return ACTIONRES_BUSY;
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
            RotateDir(rdir, Dir8IndicesBeware[k] * -0.7853981f);
            if (!gifCollision.TestSphereB(from, rdir * 0.8f, 0.3f, NULL, NULL, STRAFE_COLL_FLAGS, 0))
            {
                p->flags |= Dir8IndicesBeware[k] | STRAFEDIR_CHOSEN;
                return ACTIONRES_BUSY;
            }
        }
        return ACTIONRES_DONE;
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
        ai_state_priority = 0;
        return;
    }
    action_flags = (action_flags & ~ACTIONSF_UNKNOWN_2) | ACTIONSF_BREATHE;
    int i;
    uint result = actionTick(job, time, ACTIONKIND_JOB, &action_flags);
    job->result = result;
    switch (result)
    {
    case ACTIONRES_DONE:
        action_manager.NextJob();
        if (GetCar() && GetCar()->GetType() != ACTOR_CAR)
            Do_Breath();
        if (!GetCar())
            Do_Breath();
        break;
    case ACTIONRES_IDLE:
        for (i = (int)action_manager.GetModifiers().size() - 1; i >= 0; i--)
        {
            ai_action *modifier = action_manager.GetModifiers()[i];
            if (modifier->job_uid != job->uid && modifier->parent_id != job->uid)
                break;
            switch (actionTick(modifier, time, ACTIONKIND_MODIFIER, &action_flags))
            {
            case ACTIONRES_DONE:
                action_manager.NextModifier();
                break;
            }
        }
        for (i = (int)action_manager.GetIdles().size() - 1; i >= 0; i--)
        {
            ai_action *idle = action_manager.GetIdles()[i];
            if (idle->job_uid != job->uid && idle->parent_id != job->uid)
                break;
            switch (actionTick(idle, time, ACTIONKIND_IDLE, &action_flags))
            {
            case ACTIONRES_DONE:
                action_manager.NextIdle();
                break;
            }
        }
        break;
    case ACTIONRES_BUSY:
        for (i = (int)action_manager.GetModifiers().size() - 1; i >= 0; i--)
        {
            ai_action *modifier = action_manager.GetModifiers()[i];
            if (modifier->job_uid != job->uid && modifier->parent_id != job->uid)
                break;
            switch (actionTick(modifier, time, ACTIONKIND_MODIFIER, &action_flags))
            {
            case ACTIONRES_DONE:
                action_manager.NextModifier();
                break;
            }
        }
        break;
    }
    if ((action_flags & ACTIONSF_BREATHE) && IsReady())
    {
        if (!GetCar())
            Do_Breath();
        if (GetCar() && GetCar()->GetType() != ACTOR_CAR)
            Do_Breath();
    }
}

// FUNCTION: GAME 0x51b2f0
void C_entity::Update(uint time)
{
    if (party_time < act_mission->GetGame()->GetGameTime() && party_target)
    {
        uint index;
        ai_fight_followship *party = AIManager.GetFight().GetParty(this, party_target, &index);
        if (!party)
            AIManager.fight.LeaveParty(this, NULL);
        else if (party->GetType() != FIGHTPARTY_IN_CAR)
            AIManager.fight.LeaveParty(this, NULL);
        if (ai_state != ENTITY_STATE_FIGHT)
            party_target = NULL;
    }
    C_human::Update(time);
    if (frame && (ai_state >= ENTITY_STATE_BLOCKED || frame->IsOn()))
        return;
    std::vector<C_actor *> &actors = act_mission->GetGame()->GetActiveActors();
    for (uint i = 0; i < actors.size(); i++)
    {
        if (actors[i]->GetType() == ACTOR_ENTITY)
            ((C_entity *)actors[i])->InvalidateActor(this);
    }
    if (!frame)
    {
        AIManager.GetPolice().ZinvalidujAktora(this);
        AIManager.GetGroups().InvalidateActor(this);
        AIManager.GetFollow().Invalidate(this);
        AIManager.GetFight().Invalidate(this);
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
    AIManager.GetFollow().Event(2, this);
    AIManager.GetFight().LeaveParty(this, NULL);
}

// The parameters' copy, which ExtrudeParams cuts into the commas' parameters, so that the script's own text stays whole
// for C_program::DecodeParams, and which each way out frees (PS2 frees the first member too, which nothing sets; the
// name is ours). The destructor's copy follows DecodeParams, whose unwinding alone calls it
struct S_params_copy
{
    void *unknown;
    char *text;

    S_params_copy()
    {
        unknown = NULL;
        text = NULL;
    }
    // FUNCTION: GAME 0x51cd90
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
            *v = act_mission->GetWebPath()->GetNodes()[n].GetPos();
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
        ins.params = new S_entity_action_follow_params;
        S_entity_action_follow_params *v = (S_entity_action_follow_params *)ins.params;
        if (num == 2)
        {
            v->reg = atoi(p[0]);
            v->flags = FOLLOWF_LINK;
            v->frame_reg = 0;
            v->dist = (float)atof(p[1]);
            return true;
        }
        else if (num > 2)
        {
            v->reg = atoi(p[0]);
            v->dist = (float)atof(p[1]);
            v->flags = FOLLOWF_LINK;
            v->frame_reg = 0;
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
                    v->frame_reg = atoi(p[i + 1]);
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
        ins.params = new S_runcloserto_params;
        S_runcloserto_params *v = (S_runcloserto_params *)ins.params;
        if (num == 3)
        {
            v->reg = atoi(p[0]);
            v->value1 = (float)atof(p[1]);
            v->value2 = (float)atof(p[2]);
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
        ins.params = new S_move_to_frame_params;
        S_move_to_frame_params *v = (S_move_to_frame_params *)ins.params;
        v->flags = 0;
        if (num == 3)
        {
            v->reg = atoi(p[0]);
            if (!_stricmp(p[2], "run"))
                v->flags |= MOVETOFRAMEF_RUN;
            v->value = (float)atof(p[1]);
            return true;
        }
        else if (num == 2)
        {
            v->reg = atoi(p[0]);
            v->value = (float)atof(p[1]);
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
        ins.params = new S_watch_params;
        S_watch_params *v = (S_watch_params *)ins.params;
        if (num == 5)
        {
            v->watcher_reg = atoi(p[0]);
            v->target_reg = atoi(p[1]);
            v->result_reg = atoi(p[2]);
            v->threshold = (float)atof(p[3]);
            v->range = (float)atof(p[4]);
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
            S_entity_move_params *p = (S_entity_move_params *)ins.params;
            if (p->node.reg == -1)
                // STRING: GAME 0x636128
                sprintf(s, "Entity_Move %.0f, %s", p->node.value,
                    p->run ? "run" :
                    // STRING: GAME 0x636140
                    "walk");
            else
                // STRING: GAME 0x636110
                sprintf(s, "Entity_Move flt[%i], %s", p->node.reg, p->run ? "run" : "walk");
            break;
        }
        case CMD_ENTITY_PLAYANIM:
        {
            S_playanim_params *p = (S_playanim_params *)ins.params;
            // STRING: GAME 0x6360e4
            sprintf(s, "Entity_Playanim %s,%d,%s", p->anim, p->result_reg,
                // STRING: GAME 0x636108
                p->simple ? "single" :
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
            S_vector *v = (S_vector *)ins.params;
            // STRING: GAME 0x6360b0
            sprintf(s, "Entity_LookTo(%.2f,%.2f,%.2f)", v->x, v->y, v->z);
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
            S_entity_talk_params *p = (S_entity_talk_params *)ins.params;
            // STRING: GAME 0x63607c
            sprintf(s, "Entity_Talk(%d,%d)", p->reg, p->speech, p->kind);
            break;
        }
        case CMD_ENTITY_STOP:
            // STRING: GAME 0x63606c
            sprintf(s, "Entity_Stop()");
            break;
        case CMD_ENTITY_USECAR:
        {
            S_entity_usecar_params *p = (S_entity_usecar_params *)ins.params;
            // STRING: GAME 0x636050
            sprintf(s, "Enemy_UseCar act[%i], %i", p->reg, p->seat);
            break;
        }
        case CMD_COMPAREOWNERWITH:
        {
            S_entity_compareowner_params *p = (S_entity_compareowner_params *)ins.params;
            // STRING: GAME 0x63602c
            sprintf(s, "CompareOwnerWith act[%i], %i, %i", p->reg, p->value_same, p->value_other);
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
            S_entity_car_hunt_params *p = (S_entity_car_hunt_params *)ins.params;
            // STRING: GAME 0x635fd8
            sprintf(s, "Entity_CarHunt(%d,%d,%d,%d,%f)", p->car_reg, p->target_reg, p->how, p->time, p->factor * .01f);
            break;
        }
        case CMD_ENTITY_CAR_ESCAPE:
        {
            S_entity_car_escape_params *p = (S_entity_car_escape_params *)ins.params;
            // STRING: GAME 0x635fb0
            sprintf(s, "Entity_CarEscape(%d,%d,%d,%d,%f,%f,%f)", p->car_reg, p->target_reg, p->frame_reg, p->stop,
                p->speed, p->dist, p->factor);
            break;
        }
        case CMD_ENTITY_CAR_MOVETO:
        {
            S_entity_car_moveto_params *p = (S_entity_car_moveto_params *)ins.params;
            // STRING: GAME 0x635f8c
            sprintf(s, "Entity_CarMoveTo(%d,%d,%d,%d,%d)", p->car_reg, p->frame_reg, p->back, p->stop, p->flags);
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
            S_entity_action_follow_params *p = (S_entity_action_follow_params *)ins.params;
            // STRING: GAME 0x635f28
            sprintf(s, "Entity_ActionFollow(%d,%f,%s,%d)", p->reg, p->dist,
                (p->flags & FOLLOWF_CROUCH) ? "CROUCH" :
                "",
                p->frame_reg);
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
            S_int_float_params *p = (S_int_float_params *)ins.params;
            // STRING: GAME 0x635ef4
            sprintf(s, "Entity_ActionFire(%d,%f)", p->value1, p->value2);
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
            S_entity_flags_params *p = (S_entity_flags_params *)ins.params;
            // STRING: GAME 0x635ebc
            sprintf(s, "Entity_ActionRunaway(%d,%f,%d)", p->value, p->distance, p->flags);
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
            S_runcloserto_params *p = (S_runcloserto_params *)ins.params;
            // STRING: GAME 0x635e5c
            sprintf(s, "Entity_ActionRunCloserTo(%d,%f,%f)", p->reg, p->value1, p->value2);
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
            S_move_to_frame_params *p = (S_move_to_frame_params *)ins.params;
            // STRING: GAME 0x635e14
            sprintf(s, "EntityMoveToFrame(%d,%f)", p->reg, p->value, p->flags);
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
            S_int_float_params *p = (S_int_float_params *)ins.params;
            // STRING: GAME 0x635de8
            sprintf(s, "Entity_BoxGoto(%d,%f)", p->value1, p->value2);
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
            S_entity_state_params *p = (S_entity_state_params *)ins.params;
            // STRING: GAME 0x635d8c
            sprintf(s, "Entity_SetState(%d,%d,%d,%f)", p->state, p->substate, p->lock);
            break;
        }
        case CMD_ENTITY_LOCKSTATE:
        {
            S_entity_state_params *p = (S_entity_state_params *)ins.params;
            // STRING: GAME 0x635d68
            sprintf(s, "Entity_LockState(%d,%d,%d,%d,%f)", p->state, p->substate, p->lock, p->time);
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
            S_int_float_params *p = (S_int_float_params *)ins.params;
            // STRING: GAME 0x635cc8
            sprintf(s, "Entity_NaserSe(%d,%f)", p->value1, p->value2);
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
            S_watch_params *p = (S_watch_params *)ins.params;
            // STRING: GAME 0x635c28
            sprintf(s, "Entity_Watch(%d,%d,%d,%f,%f)", p->watcher_reg, p->target_reg, p->result_reg, p->threshold,
                p->range);
            break;
        }
        case CMD_ENTITY_GROUP_ADDCAR:
        {
            S_group_addcar_params *p = (S_group_addcar_params *)ins.params;
            // STRING: GAME 0x635c08
            sprintf(s, "Entity_GroupAddCar(%d,%d,%f)", p->group_reg, p->actor_reg, p->factor * .01f);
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

// The entity's script commands (PS2 name); the others are C_program's
// FUNCTION: GAME 0x51fda0
void C_entity::Process(uint time)
{
    VC6_LIMIT_INLINING(1);
    if (cur_command >= instructions.size())
    {
        ai_priority = 0.0f;
        return;
    }
    // Whether the command's time counts: not for C_program's commands, whose Process counts it (PS2's flag, kept on
    // its stack)
    bool add_time = true;
    // The script's wait on the AI's job (0x2000 asks to go on), unless the job is done (0x200)
    if ((script_flags & ESCRIPTF_NEXT) && !(script_flags & ESCRIPTF_JOB_DONE))
    {
        NextCommand(NULL);
        script_flags &= ~ESCRIPTF_NEXT;
    }
    switch (instructions[cur_command].command)
    {
    case CMD_ENTITY_MOVE:
    {
        if (command_state != 1)
        {
            S_vector my_pos;
            S_entity_move_params *p = (S_entity_move_params *)instructions[cur_command].params;
            if (num_float_regs > p->node.reg)
            {
                int id = (int)(p->node.reg < 0 ? p->node.value : float_regs[p->node.reg]);
                if (id != -1)
                {
                    int node = act_mission->GetWebPath()->FindNodeID(id);
                    if (node != -1)
                    {
                        S_vector pos = act_mission->GetWebPath()->nodes[node].GetPos();
                        // unused (PS2 computes it too)
                        my_pos = GetFrame()->GetWorldPos();
                        uint run = p->run != 0; // the compare, not the bool, gives the original's code
                        Do_Crouched(false);
                        Do_Aimed(false);
                        ai_action *job = action_manager.NewMove(pos, 0, ENTITY_SCRIPT_WEBF, run, 0.0f, NULL, 0);
                        action_manager.AddJob(job);
                        ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
                        command_state = 1;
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
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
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
    {
        anim_id = 0;
        Do_Breath();
        script_flags &= ~ESCRIPTF_ANIM;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_LOOKTO:
    {
        S_vector *p = (S_vector *)instructions[cur_command].params;
        look_pos = *p;
        script_flags &= ~ESCRIPTF_STOPPED;
        script_flags |= ESCRIPTF_JOB;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_LOOK:
    {
        S_vector pos;
        int *p = (int *)instructions[cur_command].params;
        if ((uint)p[0] < (uint)num_actor_regs && actor_regs[p[0]] && actor_regs[p[0]]->GetFrame())
        {
            pos = actor_regs[p[0]]->GetFrame()->GetWorldPos();
            look_pos = pos;
            int t = actor_regs[p[0]]->GetType();
            if (t >= ACTOR_PLAYER && (t <= ACTOR_HUMAN || t == ACTOR_ENTITY))
            {
                look_pos += S_vector(0.0f, 1.5f, 0.0f);
            }
            script_flags &= ~ESCRIPTF_STOPPED;
            script_flags |= ESCRIPTF_JOB;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_WAIT:
    {
        if (script_flags & ESCRIPTF_TALKING)
        {
            if (DabingIsSpeaking(command_state))
            {
                break;
            }
            script_flags &= ~ESCRIPTF_TALKING;
            act_mission->GetGame()->DelHumanTalk(NULL, command_state);
            if (!(script_flags & ESCRIPTF_STOPPED))
            {
                break;
            }
            command_state = 0;
        }
        else if (!(script_flags & ESCRIPTF_STOPPED))
        {
            break;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_TALK:
    {
        S_entity_talk_params *p = (S_entity_talk_params *)instructions[cur_command].params;
        if (p->reg == -1)
        {
            command_state = DabingGetFreeChanel();
            DabingSetHuman(command_state, this);
            DabingSpeak(command_state, p->speech, true, p->kind);
            script_flags |= ESCRIPTF_TALKING;
            act_mission->GetGame()->AddHumanTalk(this, command_state);
        }
        if ((uint)p->reg < (uint)num_actor_regs && actor_regs[p->reg])
        {
            const int &t = actor_regs[p->reg]->GetType();
            if (t >= ACTOR_PLAYER && (t <= ACTOR_HUMAN || t == ACTOR_ENTITY))
            {
                command_state = DabingGetFreeChanel();
                DabingSetHuman(command_state, (C_human *)actor_regs[p->reg]);
                DabingSpeak(command_state, p->speech, true, p->kind);
                script_flags |= ESCRIPTF_TALKING;
                act_mission->GetGame()->AddHumanTalk((C_human *)actor_regs[p->reg], command_state);
            }
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_STOP:
    {
        script_walking = 0;
        script_flags &= ~(ESCRIPTF_ANIM | ESCRIPTF_RUN | ESCRIPTF_JOB);
        script_flags |= ESCRIPTF_STOPPED;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_USECAR:
    {
        S_entity_usecar_params *p = (S_entity_usecar_params *)instructions[cur_command].params;
        if (p->reg >= 0 && p->reg < num_actor_regs)
        {
            if (!GetCar() && !GetUsingCar())
            {
                if (!actor_regs[p->reg])
                {
                    break;
                }
                if (actor_regs[p->reg]->GetType() != ACTOR_CAR)
                {
                    break;
                }
                if (!((C_car *)actor_regs[p->reg])->GetOwner(p->seat))
                {
                    if (((C_car *)actor_regs[p->reg])->GetSpeed() > 0.1f)
                    {
                        break;
                    }
                    // Match the X, Z, Y sum at 0x520331. Rounding can put a car on either side of the entry limit.
                    S_vector delta = GetFrame()->GetWorldPos() - actor_regs[p->reg]->GetFrame()->GetWorldPos();
                    float sq = delta.x * delta.x;
                    sq += delta.z * delta.z;
                    sq += delta.y * delta.y;
                    if (sq < 9.0f)
                    {
                        Use_Actor(actor_regs[p->reg], HUMAN_USE_IN, p->seat, 0);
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
            {
                NextCommand(NULL);
            }
            break;
        }
        if (!IsReady())
        {
            break;
        }
        if (GetCar() && GetCar()->GetType() == ACTOR_CAR && !GetUsingCar())
        {
            if (GetCar()->GetSpeed() < 0.5f)
            {
                Use_Actor(GetCar(), HUMAN_USE_OUT, 0, 0);
            }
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
        C_car *owner_car = GetCar();
        if (p->reg < 0 || p->reg >= num_actor_regs)
        {
            NextCommand(NULL);
            break;
        }
        if (owner_car && owner_car->GetType() == ACTOR_CAR && car_action_time >= 0)
        {
            owner_car = NULL;
        }
        char label[128];
        if (owner_car == actor_regs[p->reg])
        {
            sprintf(label, "%i", p->value_same);
        }
        else
        {
            sprintf(label, "%i", p->value_other);
        }
        NextCommand(label);
        break;
    }
    case CMD_ENTITY_FINDCORNER:
    {
        S_vector pos_a, pos_b;
        int *p = (int *)instructions[cur_command].params;
        pos_a = GetFrame()->GetWorldPos();
        pos_b = pos_a;
        if (p[0] < num_actor_regs && p[0] >= 0 && actor_regs[p[0]])
        {
            pos_b = actor_regs[p[0]]->GetFrame()->GetWorldPos();
        }
        if (AIManager.wayfind.FindWayCORNERNEAR(pos_a, pos_b, ENTITY_SCRIPT_WEBF, NULL, false))
        {
            script_walking = 1;
            if (path)
            {
                path->Destroy();
                delete path;
                path = NULL;
            }
            path = AIManager.wayfind.GetOptimalPath();
            if (path)
            {
                path->GetNextNormalWaypoint(GetFrame()->GetPos(), false);
            }
            script_flags &= ~ESCRIPTF_STOPPED;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_MOVE_TO_CAR:
    {
        S_entity_move_to_car_params *p = (S_entity_move_to_car_params *)instructions[cur_command].params;
        uint run = 0;
        if (command_state != 1 && (uint)p->reg < (uint)num_actor_regs && actor_regs[p->reg] &&
            actor_regs[p->reg]->GetType() == ACTOR_CAR)
        {
            if (p->run)
            {
                run |= MOVETOCARF_RUN;
            }
            ai_action *job = action_manager.NewMoveToCar((C_car *)actor_regs[p->reg], 200.0f, 0.3f, p->seat, run,
                ENTITY_SCRIPT_WEBF, NULL, 0);
            action_manager.AddJob(job);
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_CAR_HUNT:
    {
        S_entity_car_hunt_params *p = (S_entity_car_hunt_params *)instructions[cur_command].params;
        if ((uint)p->car_reg >= (uint)num_actor_regs || (uint)p->target_reg >= (uint)num_actor_regs)
        {
            break;
        }
        C_car *hunter = (C_car *)actor_regs[p->car_reg];
        C_actor *target = actor_regs[p->target_reg];
        if (!hunter || !target)
        {
            break;
        }
        if (command_state != 1)
        {
            act_mission->GetGame()->GetSledovacka()->AddCarHunt(hunter, target, p->how, p->time,
                S_vector(0.0f, 0.0f, 0.0f), (float)p->factor * 0.01f);
            command_state = 1;
        }
        switch (act_mission->GetGame()->GetSledovacka()->ActionStatus(hunter))
        {
        case C_sledovacka::STATUS_DONE:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(hunter);
            command_state = 0;
            if ((uint)p->result_reg < (uint)num_float_regs)
            {
                float_regs[p->result_reg] = 0.0f;
            }
            NextCommand(NULL);
            break;
        case C_sledovacka::STATUS_FAILED:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(hunter);
            hunter->SetDriver(true);
            if ((uint)p->result_reg < (uint)num_float_regs)
            {
                float_regs[p->result_reg] = 1.0f;
            }
            break;
        case C_sledovacka::STATUS_DRIVER_DEAD:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(hunter);
            Death();
            command_state = 0;
            if ((uint)p->result_reg < (uint)num_float_regs)
            {
                float_regs[p->result_reg] = 2.0f;
            }
            NextCommand(NULL);
            break;
        }
        break;
    }
    case CMD_ENTITY_CAR_ESCAPE:
    {
        S_vector pos;
        S_entity_car_escape_params *p = (S_entity_car_escape_params *)instructions[cur_command].params;
        if ((uint)p->car_reg >= (uint)num_actor_regs || (uint)p->target_reg >= (uint)num_actor_regs ||
            (uint)p->frame_reg >= (uint)num_frame_regs)
        {
            break;
        }
        C_car *escaper = (C_car *)actor_regs[p->car_reg];
        C_actor *target = actor_regs[p->target_reg];
        if (!escaper || !target)
        {
            break;
        }
        I3D_frame *place = frame_regs[p->frame_reg];
        if (!place)
        {
            break;
        }
        pos = place->GetWorldPos();
        if (command_state != 1)
        {
            act_mission->GetGame()->GetSledovacka()->AddCarEscape(escaper, target, pos, p->stop != 0, p->speed, p->dist,
                p->factor);
            command_state = 1;
        }
        switch (act_mission->GetGame()->GetSledovacka()->ActionStatus(escaper))
        {
        case C_sledovacka::STATUS_DONE:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(escaper);
            command_state = 0;
            NextCommand(NULL);
            break;
        case C_sledovacka::STATUS_FAILED:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(escaper);
            escaper->SetDriver(true);
            break;
        case C_sledovacka::STATUS_DRIVER_DEAD:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(escaper);
            Death();
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        break;
    }
    case CMD_ENTITY_CAR_MOVETO:
    {
        S_vector pos;
        S_entity_car_moveto_params *p = (S_entity_car_moveto_params *)instructions[cur_command].params;
        if ((uint)p->car_reg >= (uint)num_actor_regs || (uint)p->frame_reg >= (uint)num_frame_regs)
        {
            break;
        }
        C_car *mover = (C_car *)actor_regs[p->car_reg];
        if (!GetCar() || GetCar() != mover)
        {
            NextCommand(NULL);
            break;
        }
        if (!mover)
        {
            break;
        }
        I3D_frame *place = frame_regs[p->frame_reg];
        if (!place)
        {
            break;
        }
        pos = place->GetWorldPos();
        if (command_state != 1)
        {
            act_mission->GetGame()->GetSledovacka()->AddCarMoveTo(mover, pos, p->back == 1, p->stop != 0, p->flags);
            command_state = 1;
        }
        switch (act_mission->GetGame()->GetSledovacka()->ActionStatus(mover))
        {
        case C_sledovacka::STATUS_DONE:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(mover);
            command_state = 0;
            NextCommand(NULL);
            break;
        case C_sledovacka::STATUS_FAILED:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(mover);
            mover->SetDriver(true);
            break;
        case C_sledovacka::STATUS_DRIVER_DEAD:
            act_mission->GetGame()->GetSledovacka()->RemoveCar(mover);
            Death();
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        break;
    }
    case CMD_ENTITY_BLUESCREEN:
    case CMD_ENTITY_TEXT:
    {
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_MOVE:
    {
        if (command_state != 1)
        {
            S_entity_action_move_params *p = (S_entity_action_move_params *)instructions[cur_command].params;
            int node = act_mission->GetWebPath()->FindNodeID(p->node);
            if (node == -1)
            {
                command_state = 0;
                NextCommand(NULL);
                break;
            }
            S_vector pos;
            pos = act_mission->GetWebPath()->nodes[node].GetPos();
            ai_action *job = action_manager.NewMove(pos, p->mode, ENTITY_SCRIPT_WEBF, 0, 0.4f, NULL, 0);
            Do_Crouched(false);
            Do_Aimed(false);
            action_manager.AddJob(job);
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_FOLLOW:
    {
        S_vector pos;
        S_entity_action_follow_params *p = (S_entity_action_follow_params *)instructions[cur_command].params;
        if (command_state != 1 && (uint)p->reg < (uint)num_actor_regs && actor_regs[p->reg])
        {
            uint flags = p->flags & ~FOLLOWF_NONEXT;
            Do_Aimed(false);
            ai_action *follow = action_manager.NewFollow(actor_regs[p->reg], p->dist, ENTITY_SCRIPT_WEBF, flags,
                NULL, 0);
            ai_action *turn = action_manager.NewTurnTo(actor_regs[p->reg], follow->uid);
            action_manager.AddJob(follow);
            action_manager.AddIdle(turn);
            if ((p->flags & FOLLOWF_TARGET) && (uint)p->frame_reg < (uint)num_frame_regs && frame_regs[p->frame_reg])
            {
                pos = frame_regs[p->frame_reg]->GetWorldPos();
                AIManager.follow.AddFollower(this, actor_regs[p->reg], pos);
            }
            else
            {
                AIManager.follow.AddFollower(this, actor_regs[p->reg]);
            }
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
            if (p->flags & FOLLOWF_NONEXT)
            {
                script_flags |= ESCRIPTF_NONEXT;
            }
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        if (p->flags & FOLLOWF_NONEXT)
        {
            command_state = 0;
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ENTER_DOOR:
    {
        S_vector pos_a, pos_b, d;
        int *p = (int *)instructions[cur_command].params;
        if (script_flags & ESCRIPTF_ENTER_DOOR)
        {
            switch (command_state)
            {
            case 0:
            {
                pos_a = GetFrame()->GetWorldPos();
                pos_b = actor_regs[p[0]]->GetFrame()->GetWorldPos();
                d = pos_b - pos_a;
                d.y = 0.0f;
                if (!(d.Magnitude() < 1.0f))
                {
                    break;
                }
                if (path)
                {
                    path->Destroy();
                    delete path;
                }
                path = NULL;
                C_actor *door = actor_regs[p[0]];
                if (((C_door *)door)->GetState() == C_door::STATE_CLOSED)
                {
                    Use_Actor(door, 0, 0, 0);
                    break;
                }
                script_walking = 0;
                script_flags &= ~ESCRIPTF_STOPPED;
                script_flags |= ESCRIPTF_JOB;
                look_pos = pos_b;
                command_state = 1;
                break;
            }
            case 1:
            {
                if (!(script_flags & ESCRIPTF_STOPPED))
                {
                    break;
                }
                if (((C_door *)actor_regs[p[0]])->GetState() != C_door::STATE_OPEN)
                {
                    break;
                }
                pos_a = GetFrame()->GetWorldPos();
                pos_b = actor_regs[p[0]]->GetFrame()->GetWorldPos();
                d = pos_b - pos_a;
                d.y = 0.0f;
                d.Normalize();
                pos_b += d;
                if (path)
                {
                    path->Destroy();
                    delete path;
                    path = NULL;
                }
                AIManager.wayfind.FindWaySHORTEST(pos_a, pos_b, ENTITY_SCRIPT_WEBF, false);
                path = AIManager.wayfind.GetOptimalPath();
                if (path)
                {
                    path->GetNextNormalWaypoint(pos_a, false);
                    command_state = p[1] == 0 ? 4 : 2;
                    script_flags &= ~ESCRIPTF_STOPPED;
                    script_walking = 1;
                    break;
                }
                script_flags |= ESCRIPTF_STOPPED;
                NextCommand(NULL);
                break;
            }
            case 2:
            {
                if (!(script_flags & ESCRIPTF_STOPPED))
                {
                    break;
                }
                pos_b = actor_regs[p[0]]->GetFrame()->GetWorldPos();
                script_flags &= ~ESCRIPTF_STOPPED;
                script_flags |= ESCRIPTF_JOB;
                look_pos = pos_b;
                command_state = 3;
                break;
            }
            case 3:
            {
                if (!(script_flags & ESCRIPTF_STOPPED))
                {
                    break;
                }
                Use_Actor(actor_regs[p[0]], 0, 0, 0);
                command_state = 4;
                break;
            }
            case 4:
            {
                if (!(script_flags & ESCRIPTF_STOPPED))
                {
                    break;
                }
                script_flags &= ~ESCRIPTF_ENTER_DOOR;
                NextCommand(NULL);
                break;
            }
            }
        }
        else
        {
            if ((uint)p[0] < (uint)num_actor_regs && actor_regs[p[0]] && actor_regs[p[0]]->GetType() == ACTOR_DOOR)
            {
                pos_a = GetFrame()->GetWorldPos();
                pos_b = actor_regs[p[0]]->GetFrame()->GetWorldPos();
                AIManager.wayfind.FindWaySHORTEST(pos_a, pos_b, ENTITY_SCRIPT_WEBF, false);
                if (path)
                {
                    path->Destroy();
                    delete path;
                    path = NULL;
                }
                path = AIManager.wayfind.GetOptimalPath();
                if (path)
                {
                    path->GetNextNormalWaypoint(pos_a, false);
                    command_state = 0;
                    script_flags |= ESCRIPTF_ENTER_DOOR;
                    script_flags &= ~ESCRIPTF_STOPPED;
                    script_walking = 1;
                    break;
                }
            }
            NextCommand(NULL);
        }
        break;
    }
    case CMD_ENTITY_ACTION_FIRE:
    {
        S_int_float_params *p = (S_int_float_params *)instructions[cur_command].params;
        if (command_state != 1 && (uint)p->value1 < (uint)num_actor_regs && actor_regs[p->value1])
        {
            WeaponChoose();
            float range;
            if (p->value2 < 0.0f)
            {
                range = WeaponGetBestRange();
            }
            else
            {
                range = p->value2;
            }
            if (GetCar())
            {
                uint fire_flags = (script_flags & ESCRIPTF_NAPRDELIVAUTE ? FIREF_NO_SEAT_SWITCH : 0) | FIREF_UNKNOWN_4;
                ai_action *fire = action_manager.NewFire(actor_regs[p->value1], -1.0f, fire_flags, 0);
                action_manager.NewJob(fire);
            }
            else
            {
                uint fire_flags = (script_flags & ESCRIPTF_NAPRDELIVAUTE ? FIREF_NO_SEAT_SWITCH : 0) | FIREF_UNKNOWN_4;
                ai_action *follow = action_manager.NewFollow(actor_regs[p->value1], range, ENTITY_SCRIPT_WEBF, FOLLOWF_RUN,
                    NULL, 0);
                ai_action *turn = action_manager.NewTurnTo(actor_regs[p->value1], follow->uid);
                ai_action *fire = action_manager.NewFire(actor_regs[p->value1], -1.0f, fire_flags, follow->uid);
                action_manager.NewJob(follow);
                action_manager.NewIdle(turn);
                action_manager.NewModifier(fire);
                action_manager.AddModifier(action_manager.NewCarJump(CARJUMPF_ASKED, follow->uid));
            }
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_USE_RAILWAY:
    {
        S_vector my_pos, entry, dir;
        float *p = (float *)instructions[cur_command].params;
        if (script_flags & ESCRIPTF_RAILWAY)
        {
            switch (command_state)
            {
            case 0:
            {
                S_vector d = GetFrame()->GetWorldPos() - walk_target;
                if ((script_flags & ESCRIPTF_STOPPED) || d.Magnitude2() < 0.25f)
                {
                    if (path)
                    {
                        path->Destroy();
                        delete path;
                        path = NULL;
                        script_flags |= ESCRIPTF_STOPPED;
                        script_flags &= ~ESCRIPTF_JOB;
                        script_walking = 0;
                    }
                    Use_Actor(used_railway, HUMAN_USE_IN, 0, 0);
                    command_state = 1;
                }
                break;
            }
            case 1:
            {
                if (!IsReady())
                {
                    break;
                }
                used_railway->Unlock();
                walk_target = GetFrame()->GetPos();
                command_state = 2;
                break;
            }
            case 2:
            {
                C_railway *rail = used_railway;
                S_vector d = walk_target - GetFrame()->GetPos();
                float sq = d.Magnitude2();
                Go_Front(false);
                // The original's two equal arms
                if (rail->IsMetro())
                {
                    sq -= 1.0f;
                }
                else
                {
                    sq -= 1.0f;
                }
                if (!(sq > 0.0f))
                {
                    break;
                }
                Do_Breath();
                command_state = 3;
                break;
            }
            case 3:
            {
                Turn_Turn();
                command_state = 4;
                break;
            }
            case 4:
            {
                if (!IsReady())
                {
                    break;
                }
                command_state = 5;
                break;
            }
            case 5:
            {
                used_railway = NULL;
                Do_Breath();
                command_state = 0;
                script_flags &= ~ESCRIPTF_RAILWAY;
                NextCommand(NULL);
                break;
            }
            }
            break;
        }
        std::vector<C_actor *> &actors = act_mission->GetGame()->GetActiveActors();
        my_pos = GetFrame()->GetWorldPos();
        for (uint i = 0; i < actors.size(); i++)
        {
            C_railway *rail = (C_railway *)actors[i];
            if (rail->GetType() != ACTOR_RAILWAY)
            {
                continue;
            }
            if (!rail->isInStation())
            {
                continue;
            }
            S_vector d = rail->GetFrame()->GetWorldPos() - my_pos;
            // written out: Square() lowers the score a little
            if (!(d.x * d.x + d.y * d.y + d.z * d.z < p[0]))
            {
                continue;
            }
            uint wagon;
            rail->GetOuterEntry(my_pos, &entry, &dir, &wagon);
            rail->Lock();
            script_walking = 1;
            used_railway = rail;
            command_state = 0;
            walk_target = entry;
            if (path)
            {
                path->Destroy();
                delete path;
                path = NULL;
            }
            AIManager.wayfind.FindWaySHORTEST(my_pos, entry, -13, false);
            path = AIManager.wayfind.GetOptimalPath();
            path->GetNextNormalWaypoint(my_pos, false);
            path->DelayTest();
            script_flags &= ~ESCRIPTF_STOPPED;
            script_flags |= ESCRIPTF_RAILWAY;
            return;
        }
        break;
    }
    case CMD_ENTITY_ACTION_RUNAWAY:
    {
        S_entity_flags_params *p = (S_entity_flags_params *)instructions[cur_command].params;
        if (command_state != 1 && (uint)p->value < (uint)num_actor_regs && actor_regs[p->value])
        {
            ai_action *job = action_manager.NewRunawayDist(actor_regs[p->value], p->distance, p->flags, 5000,
                ENTITY_SCRIPT_WEBF, NULL, 0);
            action_manager.NewJob(job);
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_SIDELOOK:
    {
        S_vector dir(0.0f, 0.0f, 1.0f);
        int *p = (int *)instructions[cur_command].params;
        if (command_state != 1 && (uint)p[0] < (uint)num_actor_regs && actor_regs[p[0]])
        {
            if (actor_regs[p[0]]->GetFrame())
            {
                dir = actor_regs[p[0]]->GetFrame()->GetWorldPos() - GetFrame()->GetWorldPos();
            }
            ai_action *job = action_manager.NewSideLook(dir, 1.0f, p[1], 0);
            action_manager.NewJob(job);
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_BACKLOOK:
    {
        if (command_state != 1)
        {
            // unused (PS2 computes it too, and calls rnd)
            S_vector dir;
            dir = GetFrame()->GetWorldDirYZX();
            rnd(2);
            if (!action_manager.hasAction(AIACTION_HOSTILECOVERAGE, NULL, false))
            {
                ai_action *job = action_manager.NewHostileCoverage(this, 2000, NULL, 0);
                action_manager.NewJob(job);
            }
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    // The job commands (RUNCLOSERTO, MOVE_TO_FRAME, BOX_GOTO, STEPAWAY, STRAFE, JUMP, KICKDRIVER, PHONECALL) give the entity a
    // job, start its AI on it and wait until the job is done; they go on at once where their register or actor isn't there
    case CMD_ENTITY_ACTION_RUNCLOSERTO:
    {
        S_runcloserto_params *p = (S_runcloserto_params *)instructions[cur_command].params;
        if (command_state != 1)
        {
            C_actor *act;
            if (p->reg < num_actor_regs && (act = actor_regs[p->reg]))
            {
                ai_action *job = action_manager.NewRunCloserTo(act, p->value1, p->value2, 1, ENTITY_SCRIPT_WEBF, NULL, 0);
                action_manager.NewJob(job);
                ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
                command_state = 1;
                script_flags |= ESCRIPTF_JOB_RUNNING;
            }
            else
            {
                NextCommand(NULL);
            }
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    // Whether the entity switches its state itself
    case CMD_ENTITY_VIDIM:
    {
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
    }
    // Gets off a railway vehicle in a station: locks it, walks to its entry, gets out and lets it go again
    case CMD_ENTITY_EXIT_RAILWAY:
    {
        switch (command_state)
        {
        case 3:
            if (IsReady())
            {
                C_railway *railway = used_railway;
                used_railway = NULL;
                railway->Unlock();
                command_state = 0;
                NextCommand(NULL);
            }
            break;
        case 2:
        {
            S_vector d;
            C_railway *railway = used_railway;
            if (!HumanLookTo(this, walk_target, time, true, true))
            {
                Go_Front(false);
                d = walk_target - GetFrame()->GetPos();
                // written out: Square() lowers the score a little
                if (d.x * d.x + d.y * d.y + d.z * d.z < 0.04f)
                {
                    command_state = 3;
                    Use_Actor(railway, HUMAN_USE_OUT, 0, 0);
                }
            }
            break;
        }
        case 1:
            if (!HumanLookTo(this, walk_target, time, true, true))
            {
                command_state = 2;
                Do_Breath();
            }
            break;
        }
        if (command_state == 0)
        {
            C_railway *railway = (C_railway *)GetCar();
            if (railway && railway->GetType() == ACTOR_RAILWAY)
            {
                if (railway->isInStation())
                {
                    uint wagon;
                    railway->Lock();
                    railway->GetInnerEntry(GetFrame()->GetPos(), &walk_target, &walk_dir, &wagon);
                    command_state = 1;
                    used_railway = railway;
                }
            }
            else
            {
                NextCommand(NULL);
            }
        }
        break;
    }
    case CMD_ENTITY_MOVE_TO_FRAME:
    {
        S_vector pos;
        S_move_to_frame_params *p = (S_move_to_frame_params *)instructions[cur_command].params;
        I3D_frame *frm;
        if (p->reg >= num_frame_regs || !(frm = frame_regs[p->reg]))
        {
            NextCommand(NULL);
            break;
        }
        if (command_state != 1)
        {
            pos = frm->GetWorldPos();
            ai_action *job = action_manager.NewMove(pos, MOVE_MODE_SHORTEST, ENTITY_SCRIPT_WEBF, p->flags | MOVEF_STOP_NEAR, p->value, NULL, 0);
            action_manager.AddJob(job);
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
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
            {
                break;
            }
            if (state >= ENTITY_STATE_STOPPED)
            {
                float_regs[*p] = (float)(state - ENTITY_STATE_STOPPED);
            }
            else if (state >= ENTITY_STATE_BLOCKED)
            {
                float_regs[*p] = (float)(state - ENTITY_STATE_BLOCKED);
            }
            else
            {
                float_regs[*p] = (float)state;
            }
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_BOX_GOTO:
    {
        S_vector pos;
        S_int_float_params *p = (S_int_float_params *)instructions[cur_command].params;
        I3D_frame *box_dest = act_mission->GetGame()->BoxPlacementGetEnemyDest(this, p->value1);
        if (!box_dest)
        {
            NextCommand(NULL);
            break;
        }
        pos = box_dest->GetWorldPos();
        if (command_state != 1)
        {
            ai_action *job = action_manager.NewMove(pos, MOVE_MODE_SHORTEST, ENTITY_SCRIPT_WEBF, MOVEF_STOP_NEAR, p->value2, NULL, 0);
            action_manager.AddJob(job);
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_BOX_TAKE:
    {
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
    }
    case CMD_ENTITY_BOX_PUT:
    {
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
    }
    case CMD_ENTITY_ACTION_STEPAWAY:
    {
        uint *p = (uint *)instructions[cur_command].params;
        if (command_state != 1)
        {
            C_actor *act;
            if (*p < num_actor_regs && (act = actor_regs[*p]))
            {
                ai_action *job = action_manager.NewStepAway(act, 0);
                action_manager.AddJob(job);
                ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
                command_state = 1;
                script_flags |= ESCRIPTF_JOB_RUNNING;
            }
            else
            {
                NextCommand(NULL);
            }
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_STRAFE:
    {
        S_entity_strafe_params *p = (S_entity_strafe_params *)instructions[cur_command].params;
        if (command_state != 1)
        {
            ai_action *job = action_manager.NewStrafe(this, (int)p->time, p->flags, p->time, 0);
            action_manager.AddJob(job);
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_JUMP:
    {
        S_jump_params *p = (S_jump_params *)instructions[cur_command].params;
        if (command_state != 1)
        {
            ai_action *job = action_manager.NewJump(p->flags, 0);
            action_manager.AddJob(job);
            ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
            command_state = 1;
            script_flags |= ESCRIPTF_JOB_RUNNING;
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_USE_DETECTOR:
    {
        uint *p = (uint *)instructions[cur_command].params;
        C_actor *act;
        if (*p < num_actor_regs && (act = actor_regs[*p]) != NULL)
        {
            ((C_detector *)act)->UseDetector();
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_SETSTATE:
    {
        S_entity_state_params *p = (S_entity_state_params *)instructions[cur_command].params;
        ForceAI(p->state, p->substate, 0, p->time);
        ai_flags = ENTITYF_NOSTATESWITCH;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_LOCKSTATE:
    {
        S_entity_state_params *p = (S_entity_state_params *)instructions[cur_command].params;
        uint locked_state;
        float locked_time;
        switch (p->lock)
        {
        case ENTITY_LOCK_UNLOCK:
        {
            UnlockSubstate(p->state);
            break;
        }
        case ENTITY_LOCK_NOW:
        {
            action_manager.Clear(false);
            LockSubstate(p->state, p->substate, p->time, 0, true);
            if (p->state == ENTITY_STATE_FIGHT && (p->substate == ENTITY_SUB_FIGHT_GUARD ||
                p->substate == ENTITY_SUB_FIGHT_GUARD_STAND || p->substate == ENTITY_SUB_FIGHT_GUARD_NOHOSTILE))
            {
                script_flags |= ESCRIPTF_IGNORE_CORPSE;
                if (!hasLockedSubstate(ENTITY_STATE_HOSTILE, &locked_state, &locked_time))
                {
                    LockSubstate(ENTITY_STATE_HOSTILE, ENTITY_SUB_HOSTILE_HOSTILE, ENTITY_LOCK_LONG, 0, false);
                }
            }
            break;
        }
        case ENTITY_LOCK_NONE:
        {
            LockSubstate(p->state, p->substate, p->time, 0, false);
            if (p->state == ENTITY_STATE_FIGHT && (p->substate == ENTITY_SUB_FIGHT_GUARD ||
                p->substate == ENTITY_SUB_FIGHT_GUARD_STAND || p->substate == ENTITY_SUB_FIGHT_GUARD_NOHOSTILE))
            {
                script_flags |= ESCRIPTF_IGNORE_CORPSE;
                if (!hasLockedSubstate(ENTITY_STATE_HOSTILE, &locked_state, &locked_time))
                {
                    LockSubstate(ENTITY_STATE_HOSTILE, ENTITY_SUB_HOSTILE_HOSTILE, ENTITY_LOCK_LONG, 0, false);
                }
            }
            break;
        }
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
            pos = actor_regs[*p]->GetFrame()->GetWorldPos() - GetFrame()->GetWorldPos();
            pos = GetFrame()->GetWorldPos() - pos;
            if (HumanLookTo(this, pos, time, true, true))
            {
                break;
            }
        }
        Do_Breath();
        NextCommand(NULL);
        break;
    }
    // Forgets what the entity saw, heard and smelled, and the locked states
    case CMD_ENTITY_BRAINWASH:
    {
        GetLogs()->Clear();
        GetSensors()->Init(this);
        locked_state = ENTITY_STATE_NONE;
        locked_substate = 0;
        substate_locks.clear();
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_KICKDRIVER:
    {
        uint *p = (uint *)instructions[cur_command].params;
        if (command_state != 1)
        {
            C_human *human;
            if (*p < num_actor_regs && (human = (C_human *)actor_regs[*p]))
            {
                ai_action *job = action_manager.NewKickDriver(human, 50.0f, 0.3f, ENTITY_AI_WEBF, NULL, 0);
                action_manager.NewJob(job);
                ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
                command_state = 1;
                script_flags |= ESCRIPTF_JOB_RUNNING;
            }
            else
            {
                NextCommand(NULL);
            }
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_GROUP_NEW:
    {
        uint *p = (uint *)instructions[cur_command].params;
        if (*p < num_float_regs)
        {
            float_regs[*p] = (float)AIManager.groups.NewGroup();
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_GROUP_ADD:
    {
        S_group_add_params *p = (S_group_add_params *)instructions[cur_command].params;
        if (p->group_reg < num_float_regs && p->actor_reg < num_actor_regs && actor_regs[p->actor_reg]
            && actor_regs[p->actor_reg]->GetType() == ACTOR_ENTITY)
        {
            ai_group *group = AIManager.groups.GetGroup((uint)float_regs[p->group_reg]);
            if (group)
            {
                group->Add((C_entity *)actor_regs[p->actor_reg], p->role);
            }
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_GROUP_DEL:
    {
        S_group_del_params *p = (S_group_del_params *)instructions[cur_command].params;
        if (p->group_reg < num_float_regs && p->actor_reg < num_actor_regs && actor_regs[p->actor_reg]
            && actor_regs[p->actor_reg]->GetType() == ACTOR_ENTITY)
        {
            ai_group *group = AIManager.groups.GetGroup((uint)float_regs[p->group_reg]);
            if (!group)
            {
                NextCommand(NULL);
                break;
            }
            group->Del((C_entity *)actor_regs[p->actor_reg]);
            C_entity *entity = (C_entity *)actor_regs[p->actor_reg];
            if (group->id == entity->GetGroupId())
            {
                entity->group_id = 0;
            }
        }
        NextCommand(NULL);
        break;
    }
    // Tells the police to arrest the player by this entity
    case CMD_ENTITY_ARREST_PLAYER:
    {
        std::vector<C_actor *> arrest;
        arrest.insert(arrest.end(), this);
        AIManager.police.MamProVasAkciHosi(act_mission->GetGame()->GetPlayer(), POLICEACT_ARREST_CAR, arrest, true, NULL);
        ai_flags |= ENTITYF_NOSTATESWITCH;
        mafiaIndicators.AddFlags(INDF_SYMBOL);
        mafiaIndicators.SetSymbol(2, 1.0f);
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_NASERSE:
    {
        S_int_float_params *p = (S_int_float_params *)instructions[cur_command].params;
        C_actor *act;
        if ((uint)p->value1 < num_actor_regs && (act = actor_regs[p->value1]))
        {
            Event(act, ENTITY_EVENT_UNDER_ATTACK, &p->value2);
            act = actor_regs[p->value1];
            if (act->GetType() == ACTOR_PLAYER || act->GetType() == ACTOR_ENTITY)
            {
                ai_blob *blob = ((C_human *)act)->GetBlobLog().GetBlob(0);
                if (blob)
                {
                    Event(actor_regs[p->value1], ENTITY_EVENT_SNIFF, blob);
                }
            }
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTIONSCLEAR:
    {
        action_manager.Clear(false);
        NextCommand(NULL);
        break;
    }
    // Blocks the web's node of that id and the connections to it
    case CMD_ENTITY_BLOCK_CHECKPOINT:
    {
        ushort *p = (ushort *)instructions[cur_command].params;
        int node = act_mission->GetWebPath()->FindNodeID(*p);
        for (uint i = 0; i < act_mission->GetWebPath()->num_nodes; i++)
        {
            for (uint j = 0; j < act_mission->GetWebPath()->GetNode(i).num_conns; j++)
            {
                if (act_mission->GetWebPath()->GetNode(i).GetConn(j)->node == node)
                {
                    act_mission->GetWebPath()->GetNode(i).GetConn(j)->flags |= WEBF_BLOCKED;
                }
            }
        }
        act_mission->GetWebPath()->GetNode(node).flags |= WEBF_BLOCKED;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_SHUT_UP:
    {
        if (*(int *)instructions[cur_command].params != 0)
        {
            GetTalkman().enabled = false;
        }
        else
        {
            GetTalkman().enabled = true;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_DEBUG_GRAPHS:
    {
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_CARJUMP:
    {
        uint *p = (uint *)instructions[cur_command].params;
        ai_action *job = action_manager.NewCarJump(*p, 0);
        action_manager.NewJob(job);
        ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_PODVADIM_JAK:
    {
        if (*(uint *)instructions[cur_command].params > 0)
        {
            script_flags |= ESCRIPTF_PODVADIM_JAK;
        }
        else
        {
            script_flags &= ~ESCRIPTF_PODVADIM_JAK;
        }
        NextCommand(NULL);
        break;
    }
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
        S_vector eye, dir, center, to;
        if (p->watcher_reg < num_actor_regs && actor_regs[p->watcher_reg] && p->target_reg < num_actor_regs
            && actor_regs[p->target_reg] && p->result_reg < num_float_regs)
        {
            if (actor_regs[p->watcher_reg]->GetType() == ACTOR_PLAYER || actor_regs[p->watcher_reg]->GetType() == ACTOR_ENTITY)
            {
                watcher = (C_human *)actor_regs[p->watcher_reg];
            }
            if (actor_regs[p->target_reg]->GetType() == ACTOR_PLAYER || actor_regs[p->target_reg]->GetType() == ACTOR_ENTITY)
            {
                target = (C_human *)actor_regs[p->target_reg];
                target_human = true;
            }
            eye = watcher->GetFrame()->FindChildFrame("Neck", ENUMF_ALL)->GetWorldPos();
            dir = watcher->GetFrame()->FindChildFrame("Neck", ENUMF_ALL)->GetWorldDir();
            // The human hierarchy test uses the initial neck direction as its endpoint, even after dir
            // becomes the ray to a body part. The PC keeps that direction at esp+1c (0x522a55, 0x522eb3).
            center = dir;
            I3D_COLLISION col;
            if (!target_human)
            {
                I3D_bvolume bvol = actor_regs[p->target_reg]->GetFrame()->GetHRBoundVolume();
                center = (bvol.bbox.max + bvol.bbox.min) * 0.5f;
                to = center - eye;
                f = to.Magnitude();
                if (f > p->range)
                {
                    seen = 0.0f;
                }
                else
                {
                    to /= f + 0.0001f;
                    seen = DotProduct(dir, to);
                    if (gifCollision.TestLineH(eye, center - eye, NULL, NULL, COLF_ALL, COLF2_SEE_THROUGH))
                    {
                        seen = 0.0f;
                    }
                    else if (gifCollision.FindDynamicCollsInLine(eye, dir, colls, WATCH_COLL_FLAGS) > 0)
                    {
                        // Other owner types keep the preceding hit. The PC seeds it at 0x522bf9 from
                        // the slot that held the 0.5f scale for the centre, so the first one blocks.
                        int object_hit = 1;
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
                                {
                                    object_hit = act_mission->GetScene()->TestColHierarchy(eye, center - eye,
                                        owner->GetFrame(), col, COLF_COLORKEY, NULL, 0, NULL) != NULL;
                                }
                                }
                                if (object_hit)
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
                // For a human the same slot holds the zero mask (0x522d72). Keep the hit across parts.
                int part_hit = 0;
                mask = 0;
                to = target->GetFrame()->GetWorldPos() - watcher->GetFrame()->GetWorldPos();
                f = to.Magnitude();
                if (f > p->range)
                {
                    seen = 0.0f;
                }
                else
                {
                    to /= f + 0.0001f;
                    f = DotProduct(dir, to);
                    for (uint i = 0; i < WATCH_PARTS; i++)
                    {
                        I3D_frame *part = target->GetFrame()->FindChildFrame(VisBoneNames[i], ENUMF_ALL);
                        if (!part)
                        {
                            continue;
                        }
                        dir = part->GetWorldPos() - eye;
                        if (gifCollision.TestLineH(eye, dir, NULL, NULL, COLF_ALL, COLF2_SEE_THROUGH))
                        {
                            continue;
                        }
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
                                    {
                                        part_hit = act_mission->GetScene()->TestColHierarchy(eye, center - eye,
                                            owner->GetFrame(), col, COLF_COLORKEY, NULL, 0, NULL) != NULL;
                                    }
                                    }
                                    if (part_hit)
                                    {
                                        blocked = true;
                                        break;
                                    }
                                }
                            }
                        }
                        if (!blocked)
                        {
                            mask |= 1 << i;
                        }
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
                {
                    seen += body_w[k];
                }
            }
            seen *= f;
            if (seen >= p->threshold)
            {
                float_regs[p->result_reg] = 1.0f;
            }
            else
            {
                float_regs[p->result_reg] = 0.0f;
            }
        }
        else
        {
            if (seen >= p->threshold)
            {
                float_regs[p->result_reg] = 1.0f;
            }
            else
            {
                float_regs[p->result_reg] = 0.0f;
            }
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
        float damage;
        S_group_del_params *p = (S_group_del_params *)instructions[cur_command].params;
        if (p->group_reg < num_float_regs && p->actor_reg < num_actor_regs && actor_regs[p->actor_reg])
        {
            ai_group *group = AIManager.groups.GetGroup((uint)float_regs[p->group_reg]);
            if (!group)
            {
                NextCommand(NULL);
                break;
            }
            damage = 1000.0f;
            Event(actor_regs[p->actor_reg], ENTITY_EVENT_UNDER_ATTACK, &damage);
            group->UnderAttack(this, actor_regs[p->actor_reg], 100.0f);
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_NAROHYSEVYSER:
    {
        // The corner mode's weights cleared: a loop over the five (PS2's), which VC6 makes an inlined memset
        for (uint i = 0; i < 5; i++)
        {
            GetFightModes()->modes[FIGHTMODE_CORNER].weight[i] = 0.0f;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_ACTION_PHONECALL:
    {
        uint *p = (uint *)instructions[cur_command].params;
        std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->GetTelephones();
        if (command_state != 1)
        {
            if (*p < phones.size())
            {
                ai_action *job = action_manager.NewPoliceCall(*p, 40000, ENTITY_AI_WEBF, NULL, 0);
                action_manager.NewJob(job);
                ForceAI(ENTITY_STATE_SCRIPT, 1, 0, 0.0f);
                command_state = 1;
                script_flags |= ESCRIPTF_JOB_RUNNING;
            }
        }
        if (script_flags & ESCRIPTF_JOB_DONE)
        {
            if (!(script_flags & ESCRIPTF_JOB_DONE2))
            {
                break;
            }
            script_flags &= ~(ESCRIPTF_JOB_DONE2 | ESCRIPTF_JOB_RUNNING);
            command_state = 0;
            NextCommand(NULL);
            break;
        }
        command_state = 0;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_NAPRDELIVAUTE:
    {
        if (*(int *)instructions[cur_command].params == 1)
        {
            script_flags |= ESCRIPTF_NAPRDELIVAUTE;
        }
        else
        {
            script_flags &= ~ESCRIPTF_NAPRDELIVAUTE;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_FOLLOWPLAYER:
    {
        if (*(int *)instructions[cur_command].params == 1)
        {
            script_flags |= ESCRIPTF_FOLLOWPLAYER;
        }
        else
        {
            script_flags &= ~ESCRIPTF_FOLLOWPLAYER;
        }
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_AZ_PO_PANICE_HOVNO:
    {
        script_flags |= ESCRIPTF_AZ_PO_PANICE;
        NextCommand(NULL);
        break;
    }
    case CMD_ENEMY_NEVYHAZUJ:
    {
        script_flags |= ESCRIPTF_NEVYHAZUJ;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_IGNORE_CORPSE:
    {
        script_flags |= ESCRIPTF_IGNORE_CORPSE;
        NextCommand(NULL);
        break;
    }
    case CMD_ENTITY_BLASTFIRE:
    {
        script_flags |= ESCRIPTF_BLASTFIRE;
        NextCommand(NULL);
        break;
    }
    default:
    {
        C_program::Process(time);
        add_time = false;
        break;
    }
    }
    if (add_time)
    {
        command_time += time;
    }
}
// C_entity::Process's code ends at its final `jmp` 0x52323f; the row's window ran on into the 0x40-entry
// command jump table at 0x523240 (data, not code). The marker bounds the row before the table
// (donor boundary annotation; no code change).
// GLOBAL: GAME 0x523240
// C_entity_unknown_523240

// FUNCTION: GAME 0x523540
void C_entity::scriptTick(uint time)
{
    S_vector pos;
    if (!alive)
        return;
    if (action_state != HUMAN_ACTION_STAND && action_state != HUMAN_ACTION_WALK && action_state != HUMAN_ACTION_CAR)
        return;
    if (anim_machine.IsBlocking())
        return;
    if (action_state == HUMAN_ACTION_CAR)
        return;
    switch (script_walking) {
    case 1:
        if (path) {
            switch (path->GetState()) {
            case AIPATH_NORMAL: {
                bool reached = false;
                if (!path->isLastNormalWaypoint()) {
                    S_vector wp = path->GetNodePos();
                    pos = frame->GetWorldPos() - wp;
                    if (path->GetReachSq() > pos.Magnitude2())
                        reached = true;
                }
                if (!reached) {
                    if (HumanMoveTo(this, path->GetTarget(), time, (script_flags & ESCRIPTF_RUN) != 0, 0, true, true))
                        break;
                }
                path->GetNextNormalWaypoint(frame->GetPos(), false);
                switch (path->GetState()) {
                case AIPATH_END:
                    script_walking = 0;
                    script_flags |= ESCRIPTF_STOPPED;
                    Do_Breath();
                    break;
                case AIPATH_NORMAL:
                    switch (path->UpdateSpec(frame->GetPos(), true, this)) {
                    case 2:
                        path->GetNextSpecWaypoint(frame->GetPos());
                        break;
                    }
                    break;
                }
                break;
            }
            case AIPATH_SPECIAL: {
                if (HumanMoveTo(this, path->GetTarget(), time, (script_flags & ESCRIPTF_RUN) != 0, 0, true, true))
                    break;
                path->GetNextSpecWaypoint(frame->GetPos());
                if (path->GetState() != AIPATH_END)
                    break;
                S_vector dir = frame->GetDir();
                pos = dir * 0.5f + frame->GetPos();
                switch (path->UpdateSpec(pos, true, this)) {
                case 1:
                    path->GetNormalWaypoint(frame->GetPos());
                    break;
                case 2:
                    path->GetNextSpecWaypoint(frame->GetPos());
                    break;
                }
                break;
            }
            case AIPATH_BLOCKED:
                pos = frame->GetWorldPos();
                if (path->GetBlocked().time > 0)
                    AddBlockedCon(&path->GetBlocked());
                if (path) {
                    path->Destroy();
                    delete path;
                }
                path = 0;
                AIManager.GetWayfind().SetBlockedCons(&blocked_cons);
                AIManager.GetWayfind().FindWaySHORTEST(pos, walk_target, ENTITY_SCRIPT_WEBF, true);
                AIManager.GetWayfind().SetBlockedCons(NULL);
                path = AIManager.wayfind.GetOptimalPath();
                if (path) {
                    path->GetNextNormalWaypoint(pos, false);
                    break;
                }
                walk_retry_time = act_mission->GetGame()->GetGameTime() + 5500;
                Do_Breath();
                break;
            case AIPATH_FAILED:
                pos = frame->GetWorldPos();
                if (path) {
                    path->Destroy();
                    delete path;
                }
                path = 0;
                AIManager.GetWayfind().FindWaySHORTEST(pos, walk_target, ENTITY_SCRIPT_WEBF, false);
                path = AIManager.wayfind.GetOptimalPath();
                if (path) {
                    path->GetNextNormalWaypoint(pos, false);
                    break;
                }
                walk_retry_time = act_mission->GetGame()->GetGameTime() + 5500;
                Do_Breath();
                break;
            case AIPATH_END:
                script_walking = 0;
                script_flags |= ESCRIPTF_STOPPED;
                Do_Breath();
                break;
            }
        } else if (act_mission->GetGame()->GetGameTime() > walk_retry_time) {
            pos = frame->GetWorldPos();
            AIManager.GetWayfind().FindWaySHORTEST(pos, walk_target, ENTITY_SCRIPT_WEBF, false);
            path = AIManager.GetWayfind().GetOptimalPath();
            if (path)
                path->GetNextNormalWaypoint(pos, false);
        }
        break;
    case 0:
        if (script_flags & ESCRIPTF_JOB) {
            if (!HumanLookTo(this, look_pos, time, true, true)) {
                script_flags = (script_flags & ~ESCRIPTF_JOB) | ESCRIPTF_STOPPED;
                Do_Breath();
            }
        }
        break;
    }
    if (path)
        path->Update(this);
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
    return head_dir;
}

// FUNCTION: GAME 0x523c70
S_vector C_entity::GetHeadPos()
{
    return head_pos;
}

// FUNCTION: GAME 0x523ca0
void C_entity::ScriptSwitch()
{
    if (ai_state != ENTITY_STATE_SCRIPT)
        return;
    switch (ai_substate) {
    case ENTITY_SUB_SCRIPT:
        if (ai_priority < ai_state_priority) {
            script_flags &= ESCRIPTF_KEEP_SCRIPT;
            LeaveCompactBlock(false);
            ai_substate = 1;
        }
        break;
    case 1:
        if (ai_priority > ai_state_priority) {
            ai_substate = ENTITY_SUB_SCRIPT;
            if (script_flags & ESCRIPTF_JOB_DONE)
                script_flags |= ESCRIPTF_JOB_DONE2;
        }
        break;
    }
}

// FUNCTION: GAME 0x523d30
void C_entity::ForceAI(uint state, uint substate, uint flags, float param)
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
    if (ai_state == ENTITY_STATE_SCRIPT && ai_substate == ENTITY_SUB_SCRIPT || ai_state == ENTITY_STATE_1) {
        if (faction == ENTITY_FACTION_DEFAULT && state == ENTITY_STATE_PANIC)
            FreeHand();
        if (ai_state != ENTITY_STATE_1)
            SetEvent(EVENT_ENEMY_TO_AI);
    }
    if (ai_state != state && group_id) {
        if (state == ENTITY_STATE_FIGHT) {
            ai_group *group = AIManager.GetGroups().GetGroup(group_id);
            if (group)
                group->UnderAttack(this, fight_target, 1.0f);
        } else if (state == ENTITY_STATE_PANIC) {
            ai_group *group = AIManager.GetGroups().GetGroup(group_id);
            if (group) {
                ai_character_log *log = logs.GetLog(flee_from);
                if (log && log->relation == LOGREL_ENEMY)
                    group->UnderAttack(this, flee_from, 1.0f);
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
    ai_substate = substate;
    ai_state_priority = 1.0f;
    ai_state_param = param;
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
bool C_entity::ForceScript(bool keep_running)
{
    if (ai_state == ENTITY_STATE_SCRIPT && keep_running)
        return true;
    if (faction == ENTITY_FACTION_DEFAULT && ai_state == ENTITY_STATE_PANIC && (ai_flags & ENTITYF_NORETURNFROMPANIC))
        return false;
    AIManager.GetFollow().Event(3, this);
    if (isFakeScript())
        return false;
    if (anim_set == 3)
        Do_ShockUp();
    anim_set = 0;
    SetEvent(EVENT_ENEMY_TO_SCRIPT);
    ai_state = ENTITY_STATE_SCRIPT;
    ai_substate = ENTITY_SUB_SCRIPT;
    ai_state_flags = 0;
    ai_state_priority = 0.0f;
    Do_Aimed(false);
    action_manager.Clear(false);
    Do_Breath();
    PoseNullRotate();
    Do_Aimed(false);
    command_state = 0;
    if (!keep_running) {
        if (script_flags & ESCRIPTF_NONEXT) {
            script_flags &= ~ESCRIPTF_NONEXT;
            script_flags |= ESCRIPTF_NEXT;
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
            ai_group *group = AIManager.GetGroups().GetGroup(group_id);
            if (group)
                group->UnderAttack(this, act, 50.0f);
            switch (faction) {
            case ENTITY_FACTION_DEFAULT:
                talkman.Say(0xb, 0, 0, 500, 500, 50, 70);
                break;
            case ENTITY_FACTION_3:
            case ENTITY_FACTION_MAFIOSO:
            case ENTITY_FACTION_5:
            case ENTITY_FACTION_ARMED_DRIVER:
                if (group && ai_state != ENTITY_STATE_PANIC)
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
        con->time = act_mission->GetGame()->GetGameTime();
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
            ai_police_action *action = AIManager.GetPolice().CoVlastneRobimPlukovniku(this);
            if (!action) {
                DismissPoliceAction();
                break;
            }
            if (action->members.empty() || action->members[0] == this) {
                if (action->car) {
                    C_actor::DelFrameForPossibleColl(action->car->GetFrame());
                    C_sledovacka::EnableChangeTables(true);
                }
            }
            if (action->flags & POLICEACT_F_NO_CAR) {
                if (car)
                    break;
                if (!alive)
                    break;
                if (action_state != HUMAN_ACTION_STAND && action_state != HUMAN_ACTION_WALK &&
                    action_state != HUMAN_ACTION_CAR)
                    break;
                if (anim_machine.IsBlocking())
                    break;
            }
            DismissPoliceAction();
        }
        break;
    case ENTITY_EVENT_DISMISS:
        ai_state_flags |= AISTATEF_DISMISSED;
        break;
    case ENTITY_EVENT_POLICE_KILL: {
        ai_police_action *action = AIManager.GetPolice().CoVlastneRobimPlukovniku(this);
        if (action->state == POLICEACT_ENDED)
            action->TakZnovuDoToho();
        if (car)
            SpawnPolice(action->suspect, ENTITY_SUB_POLICE_FIRE, 0, 0.0f, action->id);
        else
            SpawnPolice(action->suspect, ENTITY_SUB_POLICE_FIGHT, 0, 0.0f, action->id);
        break;
    }
    case ENTITY_EVENT_POLICE_ARREST: {
        ai_police_action *action = AIManager.GetPolice().CoVlastneRobimPlukovniku(this);
        if (action->state == POLICEACT_ENDED)
            action->TakZnovuDoToho();
        if (car)
            SpawnPolice(action->suspect, ENTITY_SUB_POLICE_IN_CAR, 0, 0.0f, action->id);
        else
            SpawnPolice(action->suspect, ENTITY_SUB_POLICE_ACTION, 0, 0.0f, action->id);
        break;
    }
    case ENTITY_EVENT_POLICE_GET_OUT:
        if (ai_state == ENTITY_STATE_POLICE)
            ai_substate = ENTITY_SUB_POLICE_GET_OUT;
        break;
    case ENTITY_EVENT_POLICE_TO_CAR:
        if (ai_state == ENTITY_STATE_POLICE)
            ai_substate = ENTITY_SUB_POLICE_TO_CAR;
        break;
    case ENTITY_EVENT_POLICE_NOCAR:
        if (ai_state == ENTITY_STATE_POLICE) {
            ai_police_action *action = AIManager.GetPolice().CoVlastneRobimPlukovniku(this);
            if (!action)
                Event(this, ENTITY_EVENT_POLICE_LEAVE, NULL);
            else if (action->car)
                ai_substate = ENTITY_SUB_POLICE_RIDE;
            else
                Event(this, ENTITY_EVENT_POLICE_LEAVE, NULL);
        }
        break;
    case ENTITY_EVENT_POLICE_CALL: {
        uint caller = *(uint *)data;
        if (ai_state == ENTITY_STATE_POLICE) {
            ai_police_action *action = AIManager.GetPolice().CoVlastneRobimPlukovniku(this);
            if (action && !action->car) {
                if (ai_substate != ENTITY_SUB_POLICE_CALL)
                    action_manager.NewJob(action_manager.NewPoliceCall(caller, 20000, ENTITY_AI_WEBF, NULL, 0));
                ai_substate = ENTITY_SUB_POLICE_CALL;
            }
        }
        break;
    }
    case ENTITY_EVENT_POLICE_PATROL: {
        ai_action *job = action_manager.GetBaseJob();
        if (job && job->type == AIACTION_POLICEACTION) {
            ai_policeaction_params *params = (ai_policeaction_params *)job->params;
            if (params->target == data && act != this)
                params->warn_time = act_mission->GetGame()->GetGameTime() + 1000;
        }
        break;
    }
    case ENTITY_EVENT_POLICE_RELEASE:
        if (ai_state == ENTITY_STATE_POLICE) {
            ai_police_action *action = AIManager.GetPolice().CoVlastneRobimPlukovniku(this);
            if (action && data == action->suspect)
                AIManager.GetPolice().PlukovnikuRadsiHoSejmemNebudemSeSrat(action->suspect);
        }
        break;
    case ENTITY_EVENT_THROWN_FROM_CAR:
        if (ai_state == ENTITY_STATE_POLICE) {
            ai_police_action *action = AIManager.GetPolice().CoVlastneRobimPlukovniku(this);
            if (action) {
                if (action->state == POLICEACT_ENDED && action->suspect != act)
                    ai_state_flags &= ~AISTATEF_DISMISSED;
                else
                    action->flags |= POLICEACT_F_RESTART;
            }
        }
        break;
    case ENTITY_EVENT_IN_FIRE_LINE:
        ai_state_flags |= AISTATEF_IN_FIRE_LINE;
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
    case AIACTION_POSETO:
        delete (ai_poseto_params *)action->params;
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
    case AIACTION_LOOKAROUND: {
        ai_lookaround_params *params = (ai_lookaround_params *)action->params;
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
            // clear and erase inline, but the original calls copy (0x524897),
            // _Destroy and the vector destructor (0x5248b9) out of line.
            VC6_LIMIT_INLINING(30);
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
    case AIACTION_LOOKAROUND:
        path = ((ai_lookaround_params *)action->params)->path;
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
        if (path->GetObstacle() == act)
            path->SetObstacle(NULL);
        for (uint i = 0; i < path->GetSpecnodes().size(); i++) {
            if (path->GetSpecnodes()[i].actor == act) {
                path->SetSpecIndex(-1);
                path->GetSpecnodes().clear();
                path->state = AIPATH_BLOCKED;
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
ai_action *ai_action_manager::NewMove(S_vector &pos, uint mode, uint way_mode, uint flags, float dist,
    ai_path *path, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_move_params *params = new ai_move_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_MOVE;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_move_params);
    action->params = params;
    params->pos = pos;
    params->mode = mode;
    params->way_mode = way_mode;
    params->flags = flags;
    params->dist = dist;
    params->path = path;
    action->time = path ? act_mission->GetGame()->GetGameTime() : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524d30
ai_action *ai_action_manager::NewFollow(C_actor *act, float dist, uint way_mode, uint flags, ai_path *path,
    uint job_uid)
{
    ai_action *action = new ai_action;
    ai_follow_params *params = new ai_follow_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_FOLLOW;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_follow_params);
    action->params = params;
    params->target = (C_human *)act;
    params->dist = dist;
    params->flags = flags;
    params->way_mode = way_mode;
    params->path = path;
    action->time = path ? act_mission->GetGame()->GetGameTime() : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524dc0
ai_action *ai_action_manager::NewTurnTo(C_actor *act, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_turnto_params *params = new ai_turnto_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_TURNTO;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_turnto_params);
    action->params = params;
    params->target = act;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524e20
ai_action *ai_action_manager::NewFire(C_actor *act, float dist, uint flags, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_fire_params *params = new ai_fire_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_FIRE;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_fire_params);
    action->params = params;
    params->target = (C_human *)act;
    params->dist = dist;
    if (dist >= 0.0f)
        params->flags = FIREF_DIST;
    else
        params->flags = 0;
    params->flags |= flags;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524ec0
ai_action *ai_action_manager::NewFollowLink(C_human *human, uint way_mode, uint flags, float dist,
    ai_path *path, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_followlink_params *params = new ai_followlink_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_FOLLOWLINK;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_followlink_params);
    action->params = params;
    params->human = human;
    params->rail = 0;
    params->way_mode = way_mode;
    params->flags = flags;
    params->dist_sq = dist * dist;
    params->path = path;
    action->time = path ? act_mission->GetGame()->GetGameTime() : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524f60
ai_action *ai_action_manager::NewBlockedWay(uint until, uint unknown2, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_blockedway_params *params = new ai_blockedway_params;
    action->uid = GenUID();
    action->type = AIACTION_BLOCKEDWAY;
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->params_size = sizeof(ai_blockedway_params);
    action->flags = 0;
    action->result = 0;
    action->params = params;
    params->until = until;
    params->unknown_4 = unknown2;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x524fd0
ai_action *ai_action_manager::NewRunawayDist(C_actor *act, float dist, uint last_shock, uint look_wait,
    uint way_mode, ai_path *path, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_runawaydist_params *params = new ai_runawaydist_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_RUNAWAYDIST;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_runawaydist_params);
    action->params = params;
    params->actor = act;
    params->dist = dist > 1.0f ? dist : 20.0f;
    params->way_mode = way_mode;
    params->path = path;
    params->last_shock = last_shock;
    params->unknown_14 = 0;
    params->look_wait = look_wait;
    params->timer = 0;
    action->time = path ? act_mission->GetGame()->GetGameTime() : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525090
ai_action *ai_action_manager::NewSideLook(S_vector &pos, float unknown, uint duration, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_sidelook_params *params = new ai_sidelook_params;
    action->uid = GenUID();
    action->type = AIACTION_SIDELOOK;
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->params_size = sizeof(ai_sidelook_params);
    action->flags = 0;
    action->result = 0;
    action->params = params;
    params->unknown_c = unknown;
    params->duration = duration;
    params->state = 0;
    params->pos = pos;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525120
ai_action *ai_action_manager::NewBackLook(S_vector &pos, uint duration, bool backwards, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_backlook_params *params = new ai_backlook_params;
    action->uid = GenUID();
    action->type = AIACTION_BACKLOOK;
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->params_size = sizeof(ai_backlook_params);
    action->flags = 0;
    action->result = 0;
    action->params = params;
    params->duration = duration;
    params->state = 0;
    S_vector dir = backwards ? pos.Cross(world_up) : -pos.Cross(world_up);
    params->pos = dir;
    params->dir = -pos;
    params->pos = (params->dir + params->pos) * 0.5f;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5252c0
ai_action *ai_action_manager::NewUnLink(uint unknown, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_unlink_params *params = new ai_unlink_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_UNLINK;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_unlink_params);
    action->params = params;
    params->unknown_0 = unknown;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525330
ai_action *ai_action_manager::NewRunCloserTo(C_actor *act, float dist, float end_dist, uint flags,
    uint way_mode, ai_path *path, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_runcloserto_params *params = new ai_runcloserto_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_RUNCLOSERTO;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_runcloserto_params);
    action->params = params;
    params->actor = act;
    params->flags = flags;
    params->way_mode = way_mode;
    params->dist_sq = dist * dist;
    params->end_dist_sq = end_dist * end_dist;
    params->path = path;
    params->pos = act->GetFrame()->GetWorldPos();
    if (params->path)
        action->time = act_mission->GetGame()->GetGameTime();
    else
        action->time = 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525410
ai_action *ai_action_manager::NewFreeze(uint time, uint stage, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_freeze_params *params = new ai_freeze_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_FREEZE;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_freeze_params);
    action->params = params;
    params->stage = stage;
    action->time = act_mission->GetGame()->GetGameTime() + time;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525480
ai_action *ai_action_manager::NewMoveToCar(C_car *car, float dist, float end_dist, uint seat, uint flags,
    uint way_mode, ai_path *path, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_movetocar_params *params = new ai_movetocar_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_MOVETOCAR;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_movetocar_params);
    action->params = params;
    S_vector dir;
    params->dist_sq = dist * dist;
    params->car = car;
    params->seat = seat;
    params->flags = flags;
    params->way_mode = way_mode;
    params->end_dist_sq = end_dist * end_dist;
    params->path = path;
    car->GetPlacementFromTCK1(seat, params->pos, dir, false);
    action->time = 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525520
ai_action *ai_action_manager::NewStepAway(C_actor *act, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_stepaway_params *params = new ai_stepaway_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_STEPAWAY;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_stepaway_params);
    action->params = params;
    params->actor = act;
    params->state = 0;
    action->time = 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525580
ai_action *ai_action_manager::NewStrafe(C_actor *act, uint duration, uint flags, float radius, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_strafe_params *params = new ai_strafe_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_STRAFE;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_strafe_params);
    action->params = params;
    params->duration = duration;
    params->radius_sq = radius * radius;
    params->flags = flags;
    params->pos = act->GetFrame()->GetWorldPos();
    params->time = act_mission->GetGame()->GetGameTime();
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525640
ai_action *ai_action_manager::NewJump(uint flags, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_jump_params *params = new ai_jump_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_JUMP;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_jump_params);
    action->params = params;
    params->flags = flags;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5256b0
ai_action *ai_action_manager::NewCornerLook(C_actor *act, uint flags, uint state, C_human::E_corner_view view,
    uint job_uid)
{
    ai_action *action = new ai_action;
    ai_corner_params *params = new ai_corner_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_CORNERLOOK;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_corner_params);
    action->params = params;
    params->target = act;
    params->flags = flags;
    params->state = state;
    params->view = view;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525730
ai_action *ai_action_manager::NewCornerCoverFire(C_actor *act, uint flags, uint state, C_human::E_corner_view view,
    uint job_uid)
{
    ai_action *action = new ai_action;
    ai_corner_params *params = new ai_corner_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_CORNERCOVERFIRE;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_corner_params);
    action->params = params;
    params->target = act;
    params->flags = flags;
    params->state = state;
    params->view = view;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5257b0
ai_action *ai_action_manager::NewCornerFire(C_actor *act, uint flags, uint state, C_human::E_corner_view view,
    uint job_uid)
{
    ai_action *action = new ai_action;
    ai_corner_params *params = new ai_corner_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_CORNERFIRE;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_corner_params);
    action->params = params;
    params->target = act;
    params->flags = flags;
    params->state = state;
    params->view = view;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525830
ai_action *ai_action_manager::NewCornerTakePos(C_actor *act, ai_seg_corner *corner, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_cornertakepos_params *params = new ai_cornertakepos_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_CORNERTAKEPOS;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_cornertakepos_params);
    action->params = params;
    params->target = act;
    params->state = 0;
    params->info.corner = corner;
    params->path = 0;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5258b0
ai_action *ai_action_manager::NewCornerFight(C_actor *act, ai_corner_hide_info *info, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_cornerfight_params *params = new ai_cornerfight_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_CORNERFIGHT;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_cornerfight_params);
    action->params = params;
    params->target = (C_human *)act;
    params->info = *info;
    switch (info->side) {
    case 0:
        params->view = C_human::CORNER_RIGHT;
        break;
    case 1:
        params->view = C_human::CORNER_LEFT;
        break;
    case 2:
        params->view = C_human::CORNER_CROUCH;
        break;
    }
    params->flags = rnd(16) | CORNERFIGHTF_STRAFE;
    if (params->info.corner->flags & 1)
        params->flags |= CORNERFIGHTF_CROUCH;
    params->state = CORNERFIGHT_STATE_TAKEPOS;
    params->last_job_state = 8;
    params->job_time = act_mission->GetGame()->GetGameTime();
    params->state_time = act_mission->GetGame()->GetGameTime();
    params->log = 0;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5259b0
ai_action *ai_action_manager::NewCrouchFight(C_actor *enemy, C_actor *entity, float range, uint flags, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_crouchfight_params *params = new ai_crouchfight_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_CROUCHFIGHT;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_crouchfight_params);
    action->params = params;
    params->pos = entity->GetFrame()->GetWorldPos();
    params->range_sq = range * range;
    params->last_pos = enemy->GetFrame()->GetWorldPos();
    params->hit_stat = ((C_entity *)entity)->GetFightModes()->GetHitStat(FIGHTMODE_CROUCH);
    params->hit_stat_time = act_mission->GetGame()->GetGameTime();
    params->last_pos_time = act_mission->GetGame()->GetGameTime();
    params->hit_stat_change = 0;
    params->move_time = params->hit_stat_time;
    params->flags = rnd(4) | flags;
    params->last_move = CROUCHFIGHT_MOVE_NONE;
    params->target = (C_human *)enemy;
    params->aim_frame = enemy->GetFrame()->FindChildFrame("Back2", ENUMF_ALL);
    if (!params->aim_frame)
        params->aim_frame = enemy->GetFrame();
    action->time = act_mission->GetGame()->GetGameTime();
    if (((C_entity *)entity)->GetSensors()->isVisible(enemy)) {
        if (((C_entity *)entity)->WeaponIsArmed())
            ((C_entity *)entity)->GetTalkman().Say(0, 5000, 2000, 0, 0, 20, SAYF_ONCE);
        ((C_entity *)entity)->GetTalkman().Say(1, 5000, 2000, 0, 0, 20, SAYF_ONCE);
    }
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525b60
ai_action *ai_action_manager::NewNormalFight(C_actor *enemy, C_actor *entity, float path_range, uint way_mode,
    uint job_uid)
{
    ai_action *action = new ai_action;
    ai_normal_fight_params *params = new ai_normal_fight_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_NORMALFIGHT;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_normal_fight_params);
    action->params = params;
    params->target = enemy;
    params->aim_frame = enemy->GetFrame()->FindChildFrame("Back2", ENUMF_ALL);
    if (!params->aim_frame)
        params->aim_frame = enemy->GetFrame();
    params->path_range = path_range;
    params->pos = enemy->GetFrame()->GetWorldPos();
    params->last_pos_time = params->path_time = act_mission->GetGame()->GetGameTime();
    params->turn_time = 0;
    params->way_mode = way_mode;
    params->state = 1;
    params->path_mode = 0;
    params->path = 0;
    params->unknown_44 = 0;
    params->unknown_48 = 0;
    params->sense_time = params->path_time;
    action->time = act_mission->GetGame()->GetGameTime();
    if (((C_entity *)entity)->GetSensors()->isVisible(enemy)) {
        if (((C_entity *)entity)->WeaponIsArmed())
            ((C_entity *)entity)->GetTalkman().Say(0, 5000, 2000, 0, 0, 20, SAYF_ONCE);
        ((C_entity *)entity)->GetTalkman().Say(1, 5000, 2000, 0, 0, 20, SAYF_ONCE);
    }
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525cb0
ai_action *ai_action_manager::NewBarricadeFight(C_actor *enemy, C_actor *entity, float value, float radius,
    uint job_uid)
{
    ai_action *action = new ai_action;
    ai_barricadefight_params *params = new ai_barricadefight_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_BARRICADEFIGHT;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_barricadefight_params);
    action->params = params;
    params->pos = entity->GetFrame()->GetWorldPos();
    params->unknown_c = value;
    params->radius = radius;
    params->state = BARRICADEFIGHT_STATE_WAIT;
    params->target = (C_human *)enemy;
    action->time = act_mission->GetGame()->GetGameTime() + 60000;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525d70
ai_action *ai_action_manager::NewFollowInRail(C_human *human, C_human *entity, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_followinrail_params *params = new ai_followinrail_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_FOLLOWINRAIL;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_followinrail_params);
    action->params = params;
    S_vector dir;
    uint wagon;
    if (entity->GetCar())
        ((C_railway *)entity->GetCar())->GetInnerEntry(entity->GetFrame()->GetPos(), &params->pos, &dir, &wagon);
    params->state = FOLLOWINRAIL_STATE_WALK;
    params->human = human;
    action->time = act_mission->GetGame()->GetGameTime() + 2000;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525e30
ai_action *ai_action_manager::NewPoliceAction(C_actor *act, uint mode, float value, uint way_mode, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_policeaction_params *params = new ai_policeaction_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_POLICEACTION;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_policeaction_params);
    action->params = params;
    params->target = (C_human *)act;
    params->mode = mode;
    params->path_range = value;
    params->target_pos = act->GetFrame()->GetWorldPos();
    params->path_time = act_mission->GetGame()->GetGameTime();
    params->last_pos_time = params->path_time;
    params->state_time = params->path_time;
    params->way_mode = way_mode;
    params->state = POLICEACTION_STATE_CHASE;
    params->path = 0;
    params->look_timer = 0;
    params->look_delay = rnd(4000);
    params->call_time = 0;
    params->chase_timer = 0;
    params->warn_time = act_mission->GetGame()->GetGameTime();
    params->warn_count = 0;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x525f30
ai_action *ai_action_manager::NewSearch(C_actor *act, float range, uint way_mode, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_search_params *params = new ai_search_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_SEARCH;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_search_params);
    action->params = params;
    const S_vector &act_pos = act->GetFrame()->GetWorldPos();
    params->pos = act_pos;
    params->pos2 = act_pos;
    params->max_center_dist_sq = range * range;
    params->look_until = 0;
    params->way_mode = way_mode;
    params->state = 1;
    params->path = 0;
    params->look_timer = 0;
    params->back_look_timer = 0;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x526000
ai_action *ai_action_manager::NewKickDriver(C_human *human, float dist, float door_dist, uint way_mode, ai_path *path,
    uint job_uid)
{
    ai_action *action = new ai_action;
    ai_kickdriver_params *params = new ai_kickdriver_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_KICKDRIVER;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_kickdriver_params);
    action->params = params;
    params->human = human;
    params->car = NULL;
    params->state = 0;
    if (human->GetCar() && human->GetCar()->GetType() == ACTOR_CAR)
        params->car = human->GetCar();
    params->max_dist_sq = dist * dist;
    params->door_dist_sq = door_dist * door_dist;
    params->way_mode = way_mode;
    params->path = path;
    params->pos = S_vector(0.0f, 666.0f, 0.0f);
    action->time = path ? act_mission->GetGame()->GetGameTime() : 0;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5260f0
ai_action *ai_action_manager::NewHostileCoverage(C_actor *act, uint interval, std::vector<C_actor *> *actors,
    uint job_uid)
{
    ai_action *action = new ai_action;
    ai_hostilecoverage_params *params = new ai_hostilecoverage_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_HOSTILECOVERAGE;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_hostilecoverage_params);
    action->params = params;
    params->interval = interval;
    params->look_dir = S_vector(0.0f, 0.0f, 0.0f);
    params->look = 666;
    params->state = 4;
    params->next_time = act_mission->GetGame()->GetGameTime() + 500;
    action->time = act_mission->GetGame()->GetGameTime();
    S_vector head = act->GetFrame()->GetWorldPos();
    params->coverage.Compute(head);
    if (actors) {
        for (uint i = 0; i < actors->size(); i++) {
            S_vector dir;
            if (!((C_entity *)act)->GetSensors()->Sniff((*actors)[i], &dir, NULL, NULL, NULL))
                continue;
            ai_character_log *log = ((C_entity *)act)->GetLogs()->GetLog((*actors)[i]);
            dir -= head;
            dir.Normalize();
            if (log)
                params->coverage.Preffer(dir, log->ohrozeni, true);
            else
                params->coverage.Preffer(dir, 1.0f, true);
        }
    }
    params->entity = act;
    params->actors = actors;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5263e0
ai_action *ai_action_manager::NewCarJump(uint flags, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_carjump_params *params = new ai_carjump_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_CARJUMP;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_carjump_params);
    action->params = params;
    params->flags = flags;
    params->check_time = 0;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x526450
ai_action *ai_action_manager::NewCarStop(C_actor *act, C_car *car, uint way_mode, S_vector &pos, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_car_params *params = new ai_car_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_CARSTOP;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_car_params);
    action->params = params;
    params->state = CARSTOP_STATE_FINDWAY;
    params->pos = pos;
    params->path = 0;
    params->car = car;
    params->way_mode = way_mode;
    params->time = 0;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5264e0
ai_action *ai_action_manager::NewCarAim(C_actor *act, C_car *car, uint way_mode, S_vector &pos, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_car_params *params = new ai_car_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_CARAIM;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_car_params);
    action->params = params;
    params->state = CARAIM_STATE_FINDWAY;
    params->pos = pos;
    params->path = 0;
    params->car = car;
    params->way_mode = way_mode;
    params->time = 0;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x526570
ai_action *ai_action_manager::NewPoliceCall(uint phone, uint time, uint way_mode, ai_path *path, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_policecall_params *params = new ai_policecall_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_POLICECALL;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_policecall_params);
    action->params = params;
    params->state = POLICECALL_STATE_WALK;
    std::vector<C_game::S_Telephone> &phones = act_mission->GetGame()->telephones;
    S_vector pos, dir, side;
    if (phones[phone].frame) {
        pos = phones[phone].frame->GetWorldPos();
        dir = phones[phone].frame->GetWorldDir();
    } else {
        S_vector n(0.0f, 0.0f, 1.0f);
        pos = phones[phone].cache_model->pos;
        dir = n;
        dir *= phones[phone].cache_model->rot.RotationMatrix();
    }
    switch ((int)phones[phone].phone_box) {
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
    params->way_mode = way_mode;
    params->phone = phone;
    params->deadline = act_mission->GetGame()->GetGameTime() + time;
    params->next_check = 0;
    action->time = act_mission->GetGame()->GetGameTime();
    return action;
}

// PS2 name
// FUNCTION: GAME 0x5269f0
ai_action *ai_action_manager::NewStrafeHim(C_human *human, uint flags, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_strafehim_params *params = new ai_strafehim_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_STRAFEHIM;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_strafehim_params);
    action->params = params;
    params->human = human;
    params->flags = flags;
    action->time = act_mission->GetGame()->GetGameTime();
    params->time = action->time + 800;
    return action;
}

// PS2 name
// FUNCTION: GAME 0x526a70
ai_action *ai_action_manager::NewStrafeBeware(ai_fire_area *area, uint flags, uint job_uid)
{
    ai_action *action = new ai_action;
    ai_strafebeware_params *params = new ai_strafebeware_params;
    action->uid = GenUID();
    action->job_uid = job_uid;
    action->parent_id = job_uid;
    action->type = AIACTION_STRAFEBEWARE;
    action->flags = 0;
    action->result = 0;
    action->params_size = sizeof(ai_strafebeware_params);
    action->params = params;
    params->area = *area;
    params->flags = flags;
    action->time = act_mission->GetGame()->GetGameTime();
    params->time = action->time + 800;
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
        if (modifiers[i]->job_uid != uid)
            i = -1; // ends the walk as the original does: break gives other code
        else
            modifiers[i]->parent_id = parent;
    }
}

// FUNCTION: GAME 0x527550
void ai_action_manager::AdoptIdles(uint uid, uint parent)
{
    for (int i = idles.size() - 1; i >= 0; i--)
    {
        if (idles[i]->job_uid != uid)
            i = -1; // as above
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
    action->parent_id = job->uid; // the original's slip: job is NULL where there is no job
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
            if (idles[i]->job_uid != jobs[n - 1]->uid)
                break;
            DestroyAction(idles[i]);
            idles.erase(idles.begin() + i--);
        }
        for (i = modifiers.size() - 1; i >= 0;)
        {
            if (modifiers[i]->job_uid != jobs[n - 1]->uid)
                break;
            DestroyAction(modifiers[i]);
            modifiers.erase(modifiers.begin() + i--);
        }
        DestroyAction(jobs[n - 1]);
        jobs.erase(jobs.begin() + (n - 1));
        for (i = 0; i < n - 1; i++)
            jobs[i]->time = 0;
    }
    else if (n)
    {
        for (i = idles.size() - 1; i >= 0;)
        {
            if (idles[i]->job_uid != jobs[0]->uid)
                break;
            DestroyAction(idles[i]);
            idles.erase(idles.begin() + i--);
        }
        for (i = modifiers.size() - 1; i >= 0;)
        {
            if (modifiers[i]->job_uid != jobs[0]->uid)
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
        if (action->uid == idles[i]->job_uid || action->uid == idles[i]->parent_id)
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
        if (modifiers[i]->job_uid != uid)
            break;
        modifiers[i]->flags |= signal;
    }
    for (i = idles.size() - 1; i >= 0; i--)
    {
        if (idles[i]->job_uid != uid)
            break;
        idles[i]->flags |= signal;
    }
}

// FUNCTION: GAME 0x527bf0
void ai_character::Init(void *owner)
{
    unknown_0 = 0;
    intelligence_bonus = 0;
    morale_bonus = 0;
    unknown_c = 0;
    aggresivity_bonus = 0;
    sight_bonus = 0;
    hearing_bonus = 0;
    unknown_1c = 0;
    unknown_20 = 0;
    this->owner = (C_human *)owner;
}

// FUNCTION: GAME 0x527c20
float ai_character::GetMoralka()
{
    return owner->GetProperty(HUMAN_PROPERTY_MORALE) + morale_bonus;
}

// FUNCTION: GAME 0x527c30
float ai_character::GetInteligence()
{
    return owner->GetProperty(HUMAN_PROPERTY_INTELLIGENCE) + intelligence_bonus;
}

// FUNCTION: GAME 0x527c40
float ai_character::GetAgresivita()
{
    return owner->GetProperty(HUMAN_PROPERTY_AGGRESIVITY) + aggresivity_bonus;
}

// FUNCTION: GAME 0x527c50
float ai_character::GetZrak()
{
    return owner->GetProperty(HUMAN_PROPERTY_SIGHT) + sight_bonus;
}

// FUNCTION: GAME 0x527c60
float ai_character::GetSluch()
{
    return owner->GetProperty(HUMAN_PROPERTY_HEARING) + hearing_bonus;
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
    uint id = inv->GetRightHand().id;
    S_item_def *item;
    uint ammo;
    int spare;
    uint state;
    if (id == 0 && weapon_state != 3) {
        if (inv->HaveItems(&items, ITEMF_WEAPON)) {
            for (uint i = 0; i < items.size(); i++) {
                id = items[i].id;
                if (inv->GetAmmoByID(id, &spare) || spare) {
                    inv->SelectByID(id, &dropped);
                    Do_ChangeWeapon(0, dropped.size() != 0);
                    weapon_changing = 0xf;
                    DropOutItems(dropped);
                    item = inv->GetWeaponInRightHand();
                    ammo = inv->GetAmmo(&spare);
                    weapon_min_range = item->min_range;
                    weapon_max_range = item->range;
                    weapon_best_range = item->best_range;
                    weapon_rozptyl = item->accuracy;
                    weapon_armed = true;
                    weapon_ready = 0.0f;
                    weapon_state = 4;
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
        weapon_min_range = item->min_range;
        weapon_max_range = item->range;
        weapon_best_range = item->best_range;
        weapon_rozptyl = item->accuracy;
        weapon_armed = false;
        weapon_ready = 0.0f;
        if (weapon_state != 6)
            weapon_state = weapon_state == 2 ? 6 : 3;
        WeaponTimingSetup(id);
        if (hasLockedSubstate(3, &state, NULL)) {
            if (state >= 5 && state <= 7)
                UnlockSubstate(3);
        }
        return;
    }
    if (weapon_kind > WEAPON_KIND_FISTS && weapon_kind <= WEAPON_KIND_SMG) {
        weapon_changing = 0;
        if (weapon_state == 2)
            weapon_state = 4;
        if (weapon_state == 1) {
            if (inv->HaveItems(&items, ITEMF_MELEE)) {
                id = items[0].id;
                inv->SelectByID(id, &dropped);
                Do_ChangeWeapon(0, dropped.size() != 0);
                DropOutItems(dropped);
                item = inv->GetWeaponInRightHand();
                spare = 0;
                weapon_min_range = item->min_range;
                weapon_max_range = item->range;
                weapon_best_range = item->best_range;
                weapon_rozptyl = item->accuracy;
                weapon_armed = false;
                weapon_ready = 0.0f;
                weapon_state = 3;
                WeaponTimingSetup(id);
            }
            S_item_def *hands = gameItemTable;
            Do_Holster();
            weapon_min_range = hands->min_range;
            weapon_max_range = hands->range;
            weapon_best_range = hands->best_range;
            weapon_rozptyl = hands->accuracy;
            weapon_armed = false;
            weapon_ready = 0.0f;
            weapon_state = 3;
            WeaponTimingSetup(0);
            if (hasLockedSubstate(3, &state, NULL)) {
                if (state >= 5 && state <= 7)
                    UnlockSubstate(3);
            }
            return;
        }
        weapon_armed = true;
        item = inv->GetWeaponInRightHand();
        ammo = inv->GetAmmo(&spare);
    } else {
        if (weapon_state == 1)
            weapon_state = 3;
        if (weapon_state == 2) {
            if (inv->HaveItems(&items, ITEMF_WEAPON)) {
                id = items[0].id;
                if (inv->GetAmmoByID(id, &spare) || spare) {
                    inv->SelectByID(id, &dropped);
                    Do_ChangeWeapon(0, dropped.size() != 0);
                    weapon_changing = 0xf;
                    DropOutItems(dropped);
                    item = inv->GetWeaponInRightHand();
                    ammo = inv->GetAmmo(&spare);
                    weapon_min_range = item->min_range;
                    weapon_max_range = item->range;
                    weapon_best_range = item->best_range;
                    weapon_rozptyl = item->accuracy;
                    weapon_armed = true;
                    weapon_ready = 0.0f;
                    weapon_state = 4;
                    WeaponTimingSetup(id);
                    goto timing;
                }
            }
            weapon_state = 6;
        }
        weapon_armed = false;
        weapon_ready = 0.0f;
        if (!weapon_changing) {
            if (hasLockedSubstate(3, &state, NULL)) {
                if (state >= 5 && state <= 7)
                    UnlockSubstate(3);
            }
        }
        return;
    }
timing:
    if (weapon_check_time + 500 < act_mission->GetGame()->GetGameTime()) {
        weapon_check_time = act_mission->GetGame()->GetGameTime();
        if (ammo == 0) {
            if (spare == 0) {
                weapon_ready = 1.0f;
                weapon_armed = false;
                Do_Holster();
                return;
            }
            if (fire_action->action == FIRE_ACTION_RELOAD) {
                weapon_ready = 1.0f;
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
        weapon_ready = 1.0f - (float)(total * ammo) / 4000.0f;
        if (weapon_ready > 1.0f)
            weapon_ready = 1.0f;
        if (weapon_ready < 0.0f)
            weapon_ready = 0.0f;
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
    for (uint i = 0; i < items.size(); i++) {
        uint item_id = items[i].id;
        if (item_id == id) {
            inventory.SelectByID(item_id, &dropped);
            Do_ChangeWeapon(0, dropped.size() != 0);
            weapon_changing = 0xf;
            DropOutItems(dropped);
            weapon_check = 0;
            if (gameItemTable[items[i].id].flags & ITEMF_WEAPON) {
                weapon_armed = true;
                weapon_ready = 0.0f;
                weapon_state = 4;
            } else {
                weapon_armed = false;
                weapon_ready = 0.0f;
                weapon_state = 3;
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
    return weapon_max_range;
}

// FUNCTION: GAME 0x5285d0
float C_entity::WeaponGetBestRange()
{
    return weapon_best_range;
}

// FUNCTION: GAME 0x5285e0
float C_entity::WeaponGetRozptyl()
{
    return weapon_rozptyl;
}

// FUNCTION: GAME 0x5285f0
float C_entity::WeaponGetReady()
{
    return weapon_ready;
}

// FUNCTION: GAME 0x528600
bool C_entity::WeaponIsArmed()
{
    return weapon_armed;
}

// FUNCTION: GAME 0x528610
void C_entity::WeaponGetInfo()
{
    S_item_def *item = inventory.GetWeaponInRightHand();
    weapon_min_range = item->min_range;
    weapon_max_range = item->range;
    weapon_best_range = item->best_range;
    weapon_rozptyl = item->accuracy;
    if (weapon_kind > WEAPON_KIND_FISTS && weapon_kind <= WEAPON_KIND_SMG) {
        weapon_armed = true;
        weapon_ready = 0.0f;
    } else {
        weapon_armed = false;
        weapon_ready = 0.0f;
    }
}

// Shoots in bursts: the entity fires until burst_end_time, and once the burst and the pause after it are over the next
// burst's end and pause's end are drawn
// FUNCTION: GAME 0x528680
void C_entity::Do_Shoot_Timed(bool shoot, S_vector *dir, C_actor *act)
{
    uint time = act_mission->GetGame()->GetGameTime();
    if (shoot) {
        if (act && (act->GetType() == ACTOR_PLAYER || act->GetType() == ACTOR_ENTITY)) {
            if (((C_human *)act)->GetVehicleAction() || fire_action[fire_step].action != FIRE_ACTION_END)
                return;
        }
        if (burst_end_time < time) {
            if (pause_end_time < time) {
                burst_end_time = rnd(burst_duration_range) + burst_duration + time;
                pause_end_time = rnd(pause_duration_range) + pause_duration + burst_end_time;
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
        burst_duration = 600;
        pause_duration_range = 1000;
        pause_duration = 1000;
        burst_duration_range = 1500;
        break;
    case WEAPON_KIND_RIFLE:
        burst_duration = 2000;
        pause_duration_range = 1000;
        pause_duration = 2500;
        burst_duration_range = 3000;
        break;
    case WEAPON_KIND_SMG:
        if (id == GAMEITEM_THOMPSON) {
            burst_duration = 2000;
            pause_duration_range = 750;
            pause_duration = 1500;
            burst_duration_range = 2000;
        } else {
            burst_duration = 1000;
            pause_duration_range = 500;
            pause_duration = 2000;
            burst_duration_range = 3000;
        }
        break;
    default:
        burst_duration = 2500;
        pause_duration_range = 1500;
        pause_duration = 1000;
        burst_duration_range = 2000;
    }
    uint time = act_mission->GetGame()->GetGameTime();
    burst_end_time = rnd(burst_duration_range) + burst_duration + time;
    pause_end_time = rnd(pause_duration_range) + pause_duration + burst_end_time;
}

// FUNCTION: GAME 0x528890
void C_entity::InvalidateActor(C_actor *act)
{
    if (!act->GetFrame())
        return;
    sensors.CancelVisualCon(act);
    sensors.CancelSoundCon(act, 1);
    sensors.CancelSoundCon(act, 2);
    sensors.CancelSoundCon(act, 3);
    sensors.CancelSoundCon(act, 4);
    sensors.CancelSmellCon(act);
    logs.Destroy(act);
    vis_logs.DelEntity(act, act->GetType() == ACTOR_PLAYER);
    if (ai_state == ENTITY_STATE_POLICE) {
        if (act->GetType() == ACTOR_PLAYER || act->GetType() == ACTOR_ENTITY || act->GetType() == ACTOR_CAR)
            AIManager.GetPolice().ZinvalidujAktora(act);
    }
    if (fight_modes.GetEnemy() == act)
        fight_modes.Invalidate();
    move_coll = NULL;
    if (flee_from == act)
        flee_from = NULL;
    if (fight_target == act)
        fight_target = NULL;
    action_manager.Invalidate(act);
    ghost.Invalidate(act);
    if (GetTarget() == act)
        action_manager.Clear(false);
}

// FUNCTION: GAME 0x5289b0
void C_entity::InvalidateSelf()
{
    neck = frame->FindChildFrame("Neck", ENUMF_ALL);
    if (!neck)
        neck = frame->FindChildFrame("neck", ENUMF_ALL);
}

// FUNCTION: GAME 0x5289f0
bool C_entity::CanSafeShoot(C_actor *act, bool ignore_rel3, bool ignore_rel2)
{
    S_vector pos = frame->GetWorldPos();
    S_vector target = act->GetFrame()->GetWorldPos();
    S_vector dir;
    S_vector other_pos;
    S_vector odir;
    dir = target - pos;
    float len = dir.Magnitude() + 0.0001f;
    dir /= len;
    float cos_limit;
    if (len > 3.0f)
        cos_limit = (float)cos(WeaponGetRozptyl() * 0.0008f / PI + 0.17f);
    else
        cos_limit = 0.0f;
    for (uint i = 0; i < AIVISLOGS_ENTRIES; i++) {
        C_actor *other = vis_logs.GetEntry(i).actor;
        if (other && other != act) {
            switch (other->GetType()) {
            case ACTOR_PLAYER:
            case ACTOR_ENTITY:
                uint rel;
                if (logs.hasLog(other, &rel)) {
                    switch (rel) {
                    case LOGREL_ENEMY:
                        continue;
                    case LOGREL_NEUTRAL:
                        if (!ignore_rel3) {
                            other_pos = other->GetFrame()->GetWorldPos();
                            odir = other_pos - pos;
                            float olen = odir.Magnitude() + 0.0001f;
                            odir /= olen;
                            if (olen - len > 1.0f)
                                break;
                            if (dir.Dot(odir) > cos_limit) {
                                if (other->GetType() == ACTOR_ENTITY)
                                    ((C_entity *)other)->Event(this, ENTITY_EVENT_IN_FIRE_LINE, NULL);
                                return false;
                            }
                        }
                        break;
                    case LOGREL_SUSPECT:
                        if (!ignore_rel2) {
                            other_pos = other->GetFrame()->GetWorldPos();
                            odir = other_pos - pos;
                            float olen = odir.Magnitude() + 0.0001f;
                            odir /= olen;
                            if (olen - len > 1.0f)
                                break;
                            if (dir.Dot(odir) > cos_limit) {
                                if (other->GetType() == ACTOR_ENTITY)
                                    ((C_entity *)other)->Event(this, ENTITY_EVENT_IN_FIRE_LINE, NULL);
                                return false;
                            }
                        }
                        break;
                    case LOGREL_FRIEND:
                        other_pos = other->GetFrame()->GetWorldPos();
                        odir = other_pos - pos;
                        float olen = odir.Magnitude() + 0.0001f;
                        odir /= olen;
                        if (olen - len > 1.0f)
                            break;
                        if (dir.Dot(odir) > cos_limit) {
                            if (other->GetType() == ACTOR_ENTITY)
                                ((C_entity *)other)->Event(this, ENTITY_EVENT_IN_FIRE_LINE, NULL);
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
ai_blob *C_entity::TraceHuman(C_human *human, ai_blob *unused)
{
    S_vector pos = frame->GetWorldPos();
    S_vector dir;
    for (uint i = 0; i < 16; i++) {
        ai_blob *blob = human->GetBlobLog().GetBlob(i);
        if (blob) {
            dir = blob->pos - pos;
            if (!gifCollision.TestLineH(pos, dir, NULL, NULL, COLF_ALL, COLF2_SEE_THROUGH))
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
    if (IsEventID(EVENT_USE_AB, &action)) {
        using_object.pos = S_vector(0.0f, 1.0f, 0.0f);
        using_object.radius_sq = 0.7f;
        using_object.matrix = &frame->GetMatrix();
        using_object.flags = 0;
        using_object.frame = frame;
        using_object.actor = this;
        using_object.item.id = GAMEITEM_SPECIAL_ACTION;
        using_object.item.ammo_loaded = action;
        using_object.item.using_object = &using_object;
        act_mission->GetGame()->GetUsingObject().AddObject(&using_object);
    }
}

static inline bool FightNeedsEnemy(uint substate)
{
    switch (substate) {
    case ENTITY_SUB_FIGHT_DOGFIGHT:
    case ENTITY_SUB_FIGHT_GUARD_NOHOSTILE:
    case ENTITY_SUB_FIGHT_GUARD:
    case ENTITY_SUB_FIGHT_GUARD_STAND:
        return true;
    default:
        return false;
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
        flee_from = fear ? fear->character : NULL;
        fight_target = angry ? angry->character : NULL;
        return;
    }
    ai_character_log *fear = logs.GetMaxFearCharacter();
    ai_character_log *angry = logs.GetMaxAngryCharacter();
    ai_character_log *death = logs.GetMaxDeathCharacter();
    flee_from = fear ? fear->character : NULL;
    fight_target = angry ? angry->character : NULL;
    switch (faction) {
    case ENTITY_FACTION_DEFAULT:
        if (fear && fear->fear > 1.0f) {
            if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time)) {
                ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
                return;
            }
            ForceAI(ENTITY_STATE_PANIC, ENTITY_SUB_PANIC_RUNAWAY, 0, 0.0f);
            return;
        }
        if (fear && fear->fear > 0.4f) {
            if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time)) {
                ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
                return;
            }
            ForceAI(ENTITY_STATE_PANIC, ENTITY_SUB_PANIC_FREEZE, 0, 0.0f);
            return;
        }
        if (!(script_flags & ESCRIPTF_IGNORE_CORPSE) && death && death->ohrozeni > 0.5f) {
            flee_from = death->character;
            if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time)) {
                ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
                break;
            }
            ForceAI(ENTITY_STATE_PANIC, ENTITY_SUB_PANIC_RUNAWAY, 0, 0.0f);
            break;
        }
        flee_from = NULL;
        fight_target = NULL;
        ForceScript(true);
        return;
    case ENTITY_FACTION_MAFIOSO:
    case ENTITY_FACTION_5:
    case ENTITY_FACTION_ARMED_DRIVER:
        if (fear && angry) {
            diff = angry->anger - fear->fear;
            switch (angry->relation) {
            case LOGREL_ENEMY:
                hi = 0.0f;
                lo = 0.0f;
                break;
            case LOGREL_SUSPECT:
            case LOGREL_NEUTRAL:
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
                if (FightNeedsEnemy(substate))
                    fight_modes.SetEnemy(fight_target);
                ForceAI(ENTITY_STATE_FIGHT, substate, 0, lock_time);
                return;
            }
            if (diff < lo) {
                if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time)) {
                    ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
                    break;
                }
                ForceAI(ENTITY_STATE_PANIC, ENTITY_SUB_PANIC_RUNAWAY, 0, 0.0f);
                break;
            }
        } else if (!(script_flags & ESCRIPTF_IGNORE_CORPSE) && death && death->ohrozeni > 0.5f) {
            if (hasLockedSubstate(ENTITY_STATE_HOSTILE, &substate, &lock_time)) {
                if (lock_time < 1000000.0f)
                    ForceAI(ENTITY_STATE_HOSTILE, substate, 0, lock_time);
                return;
            }
            ForceAI(ENTITY_STATE_HOSTILE, ENTITY_SUB_HOSTILE_SEARCH, 0, 40.0f);
            return;
        }
        flee_from = NULL;
        fight_target = NULL;
        logs.GetMaxOhrozeni();
        ForceScript(true);
        return;
    case ENTITY_FACTION_3:
        if (fear && angry) {
            diff = angry->anger - fear->fear;
            uint type = angry->relation;
            switch (type) {
            case LOGREL_ENEMY:
                hi = 0.0f;
                lo = 0.0f;
                break;
            case LOGREL_SUSPECT:
            case LOGREL_NEUTRAL:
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
                if (FightNeedsEnemy(substate))
                    fight_modes.SetEnemy(fight_target);
                ForceAI(ENTITY_STATE_FIGHT, substate, 0, lock_time);
                break;
            }
            if (diff < lo) {
                if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time)) {
                    ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
                    break;
                }
                ForceAI(ENTITY_STATE_PANIC, ENTITY_SUB_PANIC_RUNAWAY, 0, 0.0f);
                break;
            }
        }
        flee_from = NULL;
        fight_target = NULL;
        if (hasLockedSubstate(ENTITY_STATE_HOSTILE, &substate, &lock_time) && lock_time < 1000000.0f) {
            ForceAI(ENTITY_STATE_HOSTILE, substate, 0, lock_time);
            return;
        }
        if (!(script_flags & ESCRIPTF_IGNORE_CORPSE) && death && death->ohrozeni > 0.5f)
            ForceAI(ENTITY_STATE_HOSTILE, ENTITY_SUB_HOSTILE_SEARCH, 0, 40.0f);
        ForceScript(true);
        return;
    case ENTITY_FACTION_FRIEND:
        if (fear && angry) {
            diff = angry->anger - fear->fear;
            switch (angry->relation) {
            case LOGREL_ENEMY:
                hi = 0.0f;
                lo = 0.0f;
                break;
            case LOGREL_SUSPECT:
            case LOGREL_NEUTRAL:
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
                if (FightNeedsEnemy(substate))
                    fight_modes.SetEnemy(fight_target);
                ForceAI(ENTITY_STATE_FIGHT, substate, 0, lock_time);
                break;
            }
            if (diff < lo) {
                if (hasLockedSubstate(ENTITY_STATE_PANIC, &substate, &lock_time)) {
                    ForceAI(ENTITY_STATE_PANIC, substate, 0, lock_time);
                    break;
                }
                ForceAI(ENTITY_STATE_PANIC, ENTITY_SUB_PANIC_RUNAWAY, 0, 0.0f);
                break;
            }
        }
        flee_from = NULL;
        fight_target = NULL;
        logs.GetMaxOhrozeni();
        if (!ForceScript(true) && !action_manager.GetBaseJob())
            Do_Breath();
        return;
    }
}

// FUNCTION: GAME 0x5297e0
void C_entity::SpawnPolice(C_human *human, uint substate, uint action_mode, float radius, uint action_id)
{
    ai_action *job;
    Event(human, ENTITY_EVENT_SPAWN_POLICE, NULL);
    fight_modes.SetEnemy(human);
    police_action_id = action_id;
    ai_blob *blob = human->GetBlobLog().GetBlob(0);
    if (blob != NULL) {
        ai_smell_contact *con = sensors.AnalyzeBlob(blob);
        if (con != NULL) {
            if (con->level > 0.0f)
                sensors.NewSmellCon(con);
            if (con->blob != NULL) {
                delete con->blob;
                con->blob = NULL;
            }
            delete con;
        }
    }
    switch (substate) {
    case ENTITY_SUB_POLICE_FIGHT:
        ForceAI(ENTITY_STATE_POLICE, ENTITY_SUB_POLICE_FIGHT, 0, 0.0f);
        break;
    case ENTITY_SUB_POLICE_FIRE:
        ForceAI(ENTITY_STATE_POLICE, ENTITY_SUB_POLICE_FIRE, 0, 0.0f);
        break;
    case ENTITY_SUB_POLICE_BARRICADE:
        job = action_manager.GetBaseJob();
        if (job == NULL || job->type != AIACTION_BARRICADEFIGHT ||
                ((ai_barricadefight_params *)job->params)->target != human) {
            job = action_manager.NewBarricadeFight(human, this, 5.0f, radius, 0);
            action_manager.NewJob(job);
            action_manager.AddModifier(action_manager.NewCarJump(CARJUMPF_ASKED, job->uid));
        }
        ForceAI(ENTITY_STATE_POLICE, ENTITY_SUB_POLICE_BARRICADE, 0, 0.0f);
        break;
    case ENTITY_SUB_POLICE_IN_CAR:
        action_manager.Clear(false);
        ForceAI(ENTITY_STATE_POLICE, ENTITY_SUB_POLICE_IN_CAR, 0, 0.0f);
        break;
    case ENTITY_SUB_POLICE_ACTION:
        job = action_manager.GetBaseJob();
        if (job != NULL && job->type == AIACTION_POLICEACTION) {
            ai_policeaction_params *p = (ai_policeaction_params *)job->params;
            if (p->target == human && p->mode == (int)action_mode) {
                ForceAI(ENTITY_STATE_POLICE, ENTITY_SUB_POLICE_ACTION, 0, 0.0f);
                break;
            }
        }
        job = action_manager.NewPoliceAction(human, action_mode, 5.0f, ENTITY_AI_WEBF, 0);
        action_manager.NewJob(job);
        action_manager.AddModifier(action_manager.NewCarJump(CARJUMPF_ASKED, job->uid));
        ForceAI(ENTITY_STATE_POLICE, ENTITY_SUB_POLICE_ACTION, 0, 0.0f);
        break;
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
    locked_substate = param;
    if (lock_state)
        locked_state = state;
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
    return locked_state != ENTITY_STATE_NONE ? true : false;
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
        ai_vis_entry &e = vis_logs.GetEntry(i);
        if (e.actor && !e.actor->IsNotSaved())
            sprintf(name, e.actor->GetFrame()->GetName());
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
        ai_vis_entry &e = vis_logs.GetEntry(i);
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
        C_actor *act = sensors.GetVisual(i).act;
        if (sensors.GetVisual(i).state && act && !act->IsNotSaved())
            id = sensors.GetVisual(i).act->GetNumber();
        else
            id = -1;
        MemWrite(buf, &id, 1, 4);
        MemWrite(buf, &sensors.GetVisual(i).first_time, 1, 4);
        MemWrite(buf, &sensors.GetVisual(i).time, 1, 4);
        MemWrite(buf, &sensors.GetVisual(i).state, 1, 4);
        MemWrite(buf, &sensors.GetVisual(i).level, 1, 4);
        MemWrite(buf, &sensors.GetVisual(i).level_change, 1, 4);
    }
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        C_actor *act = sensors.GetSound(i).act;
        if (sensors.GetSound(i).id && act && !act->IsNotSaved())
            id = sensors.GetSound(i).act->GetNumber();
        else
            id = -1;
        MemWrite(buf, &id, 1, 4);
        MemWrite(buf, &sensors.GetSound(i).time, 1, 4);
        MemWrite(buf, &sensors.GetSound(i).id, 1, 4);
        MemWrite(buf, &sensors.GetSound(i).level, 1, 4);
        MemWrite(buf, &sensors.GetSound(i).level_change, 1, 4);
        MemWrite(buf, &sensors.GetSound(i).pos, 1, 12);
    }
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        C_actor *act = sensors.GetSmell(i).act;
        if (sensors.GetSmell(i).state && act && !act->IsNotSaved())
            id = sensors.GetSmell(i).act->GetNumber();
        else
            id = -1;
        MemWrite(buf, &id, 1, 4);
        MemWrite(buf, &sensors.GetSmell(i).first_time, 1, 4);
        MemWrite(buf, &sensors.GetSmell(i).time, 1, 4);
        MemWrite(buf, &sensors.GetSmell(i).state, 1, 4);
        MemWrite(buf, &sensors.GetSmell(i).level, 1, 4);
        MemWrite(buf, &sensors.GetSmell(i).level_change, 1, 4);
        if (sensors.GetSmell(i).blob)
        {
            MemWrite(buf, &sensors.GetSmell(i).blob->pos, 1, 12);
            MemWrite(buf, &sensors.GetSmell(i).blob->dir, 1, 12);
            MemWrite(buf, &sensors.GetSmell(i).blob->time, 1, 4);
            MemWrite(buf, &sensors.GetSmell(i).blob->flags, 1, 4);
            id = sensors.GetSmell(i).blob->actor ? sensors.GetSmell(i).blob->actor->GetNumber() : -1;
            MemWrite(buf, &id, 1, 4);
        }
        else
        {
            // Assigned, not constructed in place: the original's code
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
        MemRead(buf, &sensors.GetVisual(i).first_time, 1, 4);
        MemRead(buf, &sensors.GetVisual(i).time, 1, 4);
        MemRead(buf, &sensors.GetVisual(i).state, 1, 4);
        MemRead(buf, &sensors.GetVisual(i).level, 1, 4);
        MemRead(buf, &sensors.GetVisual(i).level_change, 1, 4);
        sensors.GetVisual(i).act = act_mission->GetGame()->GetActorFromGUID(id);
        if (!sensors.GetVisual(i).act)
            sensors.GetVisual(i).state = 0;
    }
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        MemRead(buf, &id, 1, 4);
        MemRead(buf, &sensors.GetSound(i).time, 1, 4);
        MemRead(buf, &sensors.GetSound(i).id, 1, 4);
        MemRead(buf, &sensors.GetSound(i).level, 1, 4);
        MemRead(buf, &sensors.GetSound(i).level_change, 1, 4);
        MemRead(buf, &sensors.GetSound(i).pos, 1, 12);
        sensors.GetSound(i).act = act_mission->GetGame()->GetActorFromGUID(id);
        if (!sensors.GetSound(i).act)
            sensors.GetSound(i).id = 0;
    }
    for (i = 0; i < AISENSORS_CONTACTS; i++)
    {
        MemRead(buf, &id, 1, 4);
        MemRead(buf, &sensors.GetSmell(i).first_time, 1, 4);
        MemRead(buf, &sensors.GetSmell(i).time, 1, 4);
        MemRead(buf, &sensors.GetSmell(i).state, 1, 4);
        MemRead(buf, &sensors.GetSmell(i).level, 1, 4);
        MemRead(buf, &sensors.GetSmell(i).level_change, 1, 4);
        sensors.GetSmell(i).act = act_mission->GetGame()->GetActorFromGUID(id);
        if (!sensors.GetSmell(i).act)
            sensors.GetSmell(i).state = 0;
        sensors.GetSmell(i).blob = new ai_blob;
        MemRead(buf, &sensors.GetSmell(i).blob->pos, 1, 12);
        MemRead(buf, &sensors.GetSmell(i).blob->dir, 1, 12);
        MemRead(buf, &sensors.GetSmell(i).blob->time, 1, 4);
        MemRead(buf, &sensors.GetSmell(i).blob->flags, 1, 4);
        MemRead(buf, &id, 1, 4);
        sensors.GetSmell(i).blob->actor = act_mission->GetGame()->GetActorFromGUID(id);
        if (!sensors.GetSmell(i).blob->actor || sensors.GetSmell(i).blob->time == -1 || !sensors.GetSmell(i).act)
        {
            delete sensors.GetSmell(i).blob;
            sensors.GetSmell(i).blob = NULL;
            sensors.GetSmell(i).state = 0;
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
    for (uint i = 0; i < logs.GetLogs().size(); i++)
    {
        if (!logs.GetLogs()[i].character->IsNotSaved())
            size += ENTITY_NAME_LEN + 0x50;
    }
    return size + 0x24;
}

// Copy the records and advance the save buffer by the number of bytes transferred.
// FUNCTION: GAME 0x5334f0 FOLDED
void C_entity::MemWrite(void **buf, const void *src, int count, int size)
{
    int n = count * size;
    memcpy(*buf, src, n);
    *buf = (uchar *)*buf + n;
}

// Write the count and records of characters included in the save, followed by the log's own state.
// FUNCTION: GAME 0x52a5a0
bool C_entity::SaveLogs(void **buf)
{
    uint count = logs.logs.size();
    int num = 0;
    for (uint i = 0; i < count; i++)
    {
        if (!logs.logs[i].character->not_saved)
            num++;
    }
    MemWrite(buf, &num, 1, 4);
    for (uint j = 0; j < logs.logs.size(); j++)
    {
        char name[ENTITY_NAME_LEN];
        if (logs.logs[j].character->not_saved)
            continue;
        sprintf(name, logs.logs[j].character->frame->GetName());
        MemWrite(buf, name, ENTITY_NAME_LEN, 1);
        MemWrite(buf, &logs.logs[j].encounters, 1, 4);
        MemWrite(buf, &logs.logs[j].relation, 1, 4);
        MemWrite(buf, &logs.logs[j].damage_dealt, 1, 4);
        MemWrite(buf, &logs.logs[j].damage_taken, 1, 4);
        MemWrite(buf, &logs.logs[j].provocation, 1, 4);
        MemWrite(buf, &logs.logs[j].contact_time, 1, 4);
        MemWrite(buf, &logs.logs[j].contact_end, 1, 4);
        MemWrite(buf, &logs.logs[j].event_time, 1, 4);
        MemWrite(buf, &logs.logs[j].seen_time, 1, 4);
        MemWrite(buf, &logs.logs[j].heard_time, 1, 4);
        MemWrite(buf, &logs.logs[j].smelled_time, 1, 4);
        MemWrite(buf, &logs.logs[j].armed_time, 1, 4);
        MemWrite(buf, &logs.logs[j].shot_time, 1, 4);
        MemWrite(buf, &logs.logs[j].tick_time, 1, 4);
        MemWrite(buf, &logs.logs[j].damage_rate, 1, 4);
        MemWrite(buf, &logs.logs[j].damage_rate_avg, 1, 4);
        MemWrite(buf, &logs.logs[j].hostility, 1, 4);
        MemWrite(buf, &logs.logs[j].ohrozeni, 1, 4);
        MemWrite(buf, &logs.logs[j].anger, 1, 4);
        MemWrite(buf, &logs.logs[j].fear, 1, 4);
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
    logs.GetLogs().clear();
    // Counts down, as the original's: counting up gives other code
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
        logs.GetLogs().push_back(log);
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
    MemWrite(buf, &character.intelligence_bonus, 1, 4);
    MemWrite(buf, &character.morale_bonus, 1, 4);
    MemWrite(buf, &character.unknown_c, 1, 4);
    MemWrite(buf, &character.aggresivity_bonus, 1, 4);
    MemWrite(buf, &character.sight_bonus, 1, 4);
    MemWrite(buf, &character.hearing_bonus, 1, 4);
    MemWrite(buf, &character.unknown_1c, 1, 4);
    MemWrite(buf, &character.unknown_20, 1, 4);
    return true;
}

// The record SaveCharacter wrote
// FUNCTION: GAME 0x52ab80
bool C_entity::LoadCharacter(void **buf)
{
    MemRead(buf, &character.unknown_0, 1, 4);
    MemRead(buf, &character.intelligence_bonus, 1, 4);
    MemRead(buf, &character.morale_bonus, 1, 4);
    MemRead(buf, &character.unknown_c, 1, 4);
    MemRead(buf, &character.aggresivity_bonus, 1, 4);
    MemRead(buf, &character.sight_bonus, 1, 4);
    MemRead(buf, &character.hearing_bonus, 1, 4);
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

// FUNCTION: GAME 0x532150 FOLDED
void C_entity::MemRead(void **buf, void *dst, int count, int size)
{
    int n = count * size;
    memcpy(dst, *buf, n);
    *buf = (uchar *)*buf + n;
}

// The entity's state: its positions, its numbers, the name of its actor ("<none>" for none), its modifiers, the talk, the
// blocked ways and the substate locks, the last two each by their count (PS2 names)
// FUNCTION: GAME 0x52aca0
bool C_entity::SaveState(void **buf)
{
    char name[ENTITY_NAME_LEN];
    uint n;
    if (used_railway)
        sprintf(name, used_railway->frame->GetName());
    else
        sprintf(name, "<none>");
    MemWrite(buf, &look_pos, 1, 12);
    MemWrite(buf, &walk_target, 1, 12);
    MemWrite(buf, &walk_dir, 1, 12);
    MemWrite(buf, &script_flags, 1, 4);
    MemWrite(buf, &command_state, 1, 4);
    MemWrite(buf, &script_walking, 1, 4);
    MemWrite(buf, &walk_retry_time, 1, 4);
    MemWrite(buf, name, ENTITY_NAME_LEN, 1);
    MemWrite(buf, &ai_state, 1, 4);
    MemWrite(buf, &ai_substate, 1, 4);
    MemWrite(buf, &ai_state_flags, 1, 4);
    MemWrite(buf, &faction, 1, 4);
    MemWrite(buf, &ai_flags, 1, 4);
    MemWrite(buf, &ai_state_priority, 1, 4);
    MemWrite(buf, &ai_state_param, 1, 4);
    MemWrite(buf, &action_flags, 1, 4);
    MemWrite(buf, &group_id, 1, 4);
    MemWrite(buf, &weapon_min_range, 1, 0x20);
    MemWrite(buf, &head_dir, 1, 12);
    n = blocked_cons.size();
    MemWrite(buf, &n, 1, 4);
    for (uint i = 0; i < blocked_cons.size(); i++)
        MemWrite(buf, &blocked_cons[i], 1, sizeof(blocked_con));
    MemWrite(buf, &anger_scale, 1, 3 * sizeof(ai_modifier));
    MemWrite(buf, talkman.slots, 4, sizeof(ai_talk_slot));
    MemWrite(buf, &locked_state, 1, 4);
    MemWrite(buf, &locked_substate, 1, 4);
    n = substate_locks.size();
    MemWrite(buf, &n, 1, 4);
    for (uint j = 0; j < substate_locks.size(); j++)
        MemWrite(buf, &substate_locks[j], 1, sizeof(ai_substate_lock));
    return true;
}

// The record SaveState wrote: the blocked ways and the substate locks are cleared and read again
// FUNCTION: GAME 0x52af90
bool C_entity::LoadState(void **buf)
{
    char name[ENTITY_NAME_LEN];
    blocked_con con;
    ai_substate_lock lock;
    uint n;
    MemRead(buf, &look_pos, 1, 12);
    MemRead(buf, &walk_target, 1, 12);
    MemRead(buf, &walk_dir, 1, 12);
    MemRead(buf, &script_flags, 1, 4);
    MemRead(buf, &command_state, 1, 4);
    MemRead(buf, &script_walking, 1, 4);
    MemRead(buf, &walk_retry_time, 1, 4);
    MemRead(buf, name, ENTITY_NAME_LEN, 1);
    MemRead(buf, &ai_state, 1, 4);
    MemRead(buf, &ai_substate, 1, 4);
    MemRead(buf, &ai_state_flags, 1, 4);
    MemRead(buf, &faction, 1, 4);
    MemRead(buf, &ai_flags, 1, 4);
    MemRead(buf, &ai_state_priority, 1, 4);
    MemRead(buf, &ai_state_param, 1, 4);
    MemRead(buf, &action_flags, 1, 4);
    MemRead(buf, &group_id, 1, 4);
    MemRead(buf, &weapon_min_range, 1, 0x20);
    MemRead(buf, &head_dir, 1, 12);
    MemRead(buf, &n, 1, 4);
    blocked_cons.clear();
    // Counts down, as the original's: counting up gives other code
    for (uint i = n; i > 0; i--)
    {
        MemRead(buf, &con, 1, sizeof(blocked_con));
        AddBlockedCon(&con);
    }
    MemRead(buf, &anger_scale, 1, 3 * sizeof(ai_modifier));
    MemRead(buf, talkman.slots, 4, sizeof(ai_talk_slot));
    substate_locks.clear();
    MemRead(buf, &locked_state, 1, 4);
    MemRead(buf, &locked_substate, 1, 4);
    MemRead(buf, &n, 1, 4);
    // Counts down in n itself, as the original's
    for (; n > 0; n--)
    {
        MemRead(buf, &lock, 1, sizeof(ai_substate_lock));
        substate_locks.push_back(lock);
    }
    used_railway = (C_railway *)act_mission->FindActorByName(name);
    return true;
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
    case AIACTION_POSETO:
        size += 0x20;
        break;
    case AIACTION_TURNTO:
        size += 0x20;
        break;
    case AIACTION_FIRE:
        size += 0x28;
        break;
    case AIACTION_OPENDOOR:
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
    case AIACTION_LOOKAROUND:
        size += 0xc;
        break;
    case AIACTION_FREEZE:
        size += 4;
        break;
    case AIACTION_CLOSEDOOR:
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
    for (i = 0; i < action_manager.GetJobs().size(); i++)
        size += GetActionSize(action_manager.GetJobs()[i]->type) + 0x20;
    size += 4;
    for (i = 0; i < action_manager.GetModifiers().size(); i++)
        size += GetActionSize(action_manager.GetModifiers()[i]->type) + 0x20;
    size += 4;
    for (i = 0; i < action_manager.GetIdles().size(); i++)
        size += GetActionSize(action_manager.GetIdles()[i]->type) + 0x20;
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
            n = action_manager.GetJobs().size();
            break;
        case 1:
            n = action_manager.GetModifiers().size();
            break;
        case 2:
            n = action_manager.GetIdles().size();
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
                a = action_manager.GetJobs()[i];
                break;
            case 1:
                a = action_manager.GetModifiers()[i];
                break;
            case 2:
                a = action_manager.GetIdles()[i];
                break;
            }
            MemWrite(buf, &a->type, 1, 4);
            MemWrite(buf, &a->uid, 1, 4);
            MemWrite(buf, &a->job_uid, 1, 4);
            MemWrite(buf, &a->parent_id, 1, 4);
            MemWrite(buf, &a->time, 1, 4);
            MemWrite(buf, &a->params_size, 1, 4);
            MemWrite(buf, &a->flags, 1, 4);
            MemWrite(buf, &a->result, 1, 4);
            switch (a->type)
            {
            case AIACTION_MOVE:
            {
                ai_move_params *p = (ai_move_params *)a->params;
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->mode, 1, 4);
                MemWrite(buf, &p->way_mode, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->dist, 1, 4);
                break;
            }
            case AIACTION_FOLLOW:
            {
                ai_follow_params *p = (ai_follow_params *)a->params;
                sprintf(name, p->target->GetFrame()->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->dist, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->way_mode, 1, 4);
                break;
            }
            case AIACTION_POSETO:
            {
                ai_poseto_params *p = (ai_poseto_params *)a->params;
                sprintf(name, p->actor->GetFrame()->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                break;
            }
            case AIACTION_TURNTO:
            {
                ai_turnto_params *p = (ai_turnto_params *)a->params;
                sprintf(name, p->target->GetFrame()->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                break;
            }
            case AIACTION_FIRE:
            {
                ai_fire_params *p = (ai_fire_params *)a->params;
                sprintf(name, p->target->GetFrame()->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->dist, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                break;
            }
            case AIACTION_OPENDOOR:
            {
                ai_opendoor_params *p = (ai_opendoor_params *)a->params;
                sprintf(name, p->door->GetFrame()->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                break;
            }
            case AIACTION_FOLLOWLINK:
            {
                ai_followlink_params *p = (ai_followlink_params *)a->params;
                sprintf(name, p->human->GetFrame()->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                if (p->rail)
                    sprintf(name, p->rail->GetFrame()->GetName());
                else
                    sprintf(name, "<none>");
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->way_mode, 1, 4);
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
                sprintf(name, p->actor->GetFrame()->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->dist, 1, 4);
                MemWrite(buf, &p->way_mode, 1, 4);
                MemWrite(buf, &p->last_shock, 1, 4);
                MemWrite(buf, &p->look_wait, 1, 4);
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
                sprintf(name, p->actor->GetFrame()->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->dist_sq, 1, 4);
                MemWrite(buf, &p->end_dist_sq, 1, 4);
                MemWrite(buf, &p->way_mode, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                break;
            }
            case AIACTION_LOOKAROUND:
            {
                ai_lookaround_params *p = (ai_lookaround_params *)a->params;
                MemWrite(buf, &p->wait_max, 1, 4);
                MemWrite(buf, &p->unknown_4, 1, 4);
                MemWrite(buf, &p->unknown_8, 1, 4);
                break;
            }
            case AIACTION_FREEZE:
            {
                ai_freeze_params *p = (ai_freeze_params *)a->params;
                MemWrite(buf, &p->stage, 1, 4);
                break;
            }
            case AIACTION_CLOSEDOOR:
            {
                // The same code as AIACTION_OPENDOOR's: the original's table sends both to one copy
                ai_closedoor_params *p = (ai_closedoor_params *)a->params;
                sprintf(name, p->door->GetFrame()->GetName());
                MemWrite(buf, name, AIACTION_NAME_LEN, 1);
                break;
            }
            case AIACTION_STEPAWAY:
            {
                ai_stepaway_params *p = (ai_stepaway_params *)a->params;
                int number = p->actor->GetNumber();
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
                for (seg_index = 0; seg_index < AIManager.GetSegments().NumSegments(); seg_index++)
                {
                    check_seg *seg = AIManager.GetSegments().GetSegment(seg_index);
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
                id = ((C_actor *)p->target)->GetNumber();
                MemWrite(buf, &seg_index, 1, 4);
                MemWrite(buf, &special_index, 1, 4);
                MemWrite(buf, &p->info.pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->info.dir, 1, sizeof(S_vector));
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
                int number = p->target->GetNumber();
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->view, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_CORNERCOVERFIRE:
            {
                ai_corner_params *p = (ai_corner_params *)a->params;
                int number = p->target->GetNumber();
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->view, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_CORNERFIRE:
            {
                ai_corner_params *p = (ai_corner_params *)a->params;
                int number = p->target->GetNumber();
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
                for (seg_index = 0; seg_index < AIManager.GetSegments().NumSegments(); seg_index++)
                {
                    check_seg *seg = AIManager.GetSegments().GetSegment(seg_index);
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
                id = p->target->GetNumber();
                MemWrite(buf, &seg_index, 1, 4);
                MemWrite(buf, &special_index, 1, 4);
                MemWrite(buf, &p->info.pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->info.dir, 1, sizeof(S_vector));
                MemWrite(buf, &p->info.side, 1, 4);
                MemWrite(buf, &p->info.distance, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->last_job_state, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->job_time, 1, 4);
                MemWrite(buf, &p->log_time, 1, 4);
                MemWrite(buf, &p->state_time, 1, 4);
                MemWrite(buf, &p->view, 1, 4);
                MemWrite(buf, &id, 1, 4);
                break;
            }
            case AIACTION_CROUCHFIGHT:
            {
                ai_crouchfight_params *p = (ai_crouchfight_params *)a->params;
                int number = p->target->GetNumber();
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->last_pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->range_sq, 1, 4);
                MemWrite(buf, &p->hit_stat, 1, 4);
                MemWrite(buf, &p->hit_stat_change, 1, 4);
                MemWrite(buf, &p->hit_stat_time, 1, 4);
                MemWrite(buf, &p->move_time, 1, 4);
                MemWrite(buf, &p->move_time, 1, 4);
                MemWrite(buf, &p->last_pos_time, 1, 4);
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->last_move, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_NORMALFIGHT:
            {
                ai_normal_fight_params *p = (ai_normal_fight_params *)a->params;
                int number = p->target->GetNumber();
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->last_pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->last_dir, 1, sizeof(S_vector));
                MemWrite(buf, &p->path_range, 1, 4);
                MemWrite(buf, &p->path_time, 1, 4);
                MemWrite(buf, &p->last_pos_time, 1, 4);
                MemWrite(buf, &p->sense_time, 1, 4);
                MemWrite(buf, &p->turn_time, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->way_mode, 1, 4);
                MemWrite(buf, &p->path_mode, 1, 4);
                MemWrite(buf, &p->unknown_44, 1, 4);
                MemWrite(buf, &p->unknown_48, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_BARRICADEFIGHT:
            {
                ai_barricadefight_params *p = (ai_barricadefight_params *)a->params;
                int number = p->target->GetNumber();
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
                int number = p->human->GetNumber();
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
                MemWrite(buf, &p->max_center_dist_sq, 1, 4);
                MemWrite(buf, &p->look_until, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &p->way_mode, 1, 4);
                MemWrite(buf, &p->look_timer, 1, 4);
                MemWrite(buf, &p->back_look_timer, 1, 4);
                break;
            }
            case AIACTION_KICKDRIVER:
            {
                ai_kickdriver_params *p = (ai_kickdriver_params *)a->params;
                int number = ((C_actor *)p->car)->GetNumber();
                int number2 = ((C_actor *)p->human)->GetNumber();
                MemWrite(buf, &p->pos, 1, sizeof(S_vector));
                MemWrite(buf, &p->max_dist_sq, 1, 4);
                MemWrite(buf, &p->door_dist_sq, 1, 4);
                MemWrite(buf, &p->way_mode, 1, 4);
                MemWrite(buf, &p->state, 1, 4);
                MemWrite(buf, &number, 1, 4);
                MemWrite(buf, &number2, 1, 4);
                break;
            }
            case AIACTION_STRAFEHIM:
            {
                ai_strafehim_params *p = (ai_strafehim_params *)a->params;
                int number = p->human->GetNumber();
                MemWrite(buf, &p->flags, 1, 4);
                MemWrite(buf, &p->time, 1, 4);
                MemWrite(buf, &number, 1, 4);
                break;
            }
            case AIACTION_STRAFEBEWARE:
            {
                ai_strafebeware_params *p = (ai_strafebeware_params *)a->params;
                MemWrite(buf, &p->area, 1, sizeof(ai_fire_area));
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
            MemRead(buf, &a->job_uid, 1, 4);
            MemRead(buf, &a->parent_id, 1, 4);
            MemRead(buf, &a->time, 1, 4);
            MemRead(buf, &a->params_size, 1, 4);
            MemRead(buf, &a->flags, 1, 4);
            MemRead(buf, &a->result, 1, 4);
            switch (a->type)
            {
            case AIACTION_MOVE:
            {
                ai_move_params *p = new ai_move_params;
                memset(p, 0, sizeof(ai_move_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->mode, 1, 4);
                MemRead(buf, &p->way_mode, 1, 4);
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
                MemRead(buf, &p->way_mode, 1, 4);
                p->target = (C_human *)act_mission->FindActorByName(name);
                a->params = p;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_POSETO:
            {
                ai_poseto_params *p = new ai_poseto_params;
                memset(p, 0, sizeof(ai_poseto_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                p->actor = act_mission->FindActorByName(name);
                a->params = p;
                if (!p->actor)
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
            case AIACTION_OPENDOOR:
            {
                ai_opendoor_params *p = new ai_opendoor_params;
                memset(p, 0, sizeof(ai_opendoor_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                p->door = (C_door *)act_mission->FindActorByName(name);
                a->params = p;
                if (!p->door)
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
                MemRead(buf, &p->way_mode, 1, 4);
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
                MemRead(buf, &p->way_mode, 1, 4);
                MemRead(buf, &p->last_shock, 1, 4);
                MemRead(buf, &p->look_wait, 1, 4);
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
                MemRead(buf, &p->dist_sq, 1, 4);
                MemRead(buf, &p->end_dist_sq, 1, 4);
                MemRead(buf, &p->way_mode, 1, 4);
                MemRead(buf, &p->flags, 1, 4);
                p->actor = act_mission->FindActorByName(name);
                a->params = p;
                if (!p->actor)
                    ok = false;
                break;
            }
            case AIACTION_LOOKAROUND:
            {
                ai_lookaround_params *p = new ai_lookaround_params;
                memset(p, 0, sizeof(ai_lookaround_params));
                MemRead(buf, &p->wait_max, 1, 4);
                MemRead(buf, &p->unknown_4, 1, 4);
                MemRead(buf, &p->unknown_8, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_FREEZE:
            {
                ai_freeze_params *p = new ai_freeze_params;
                memset(p, 0, sizeof(ai_freeze_params));
                MemRead(buf, &p->stage, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_CLOSEDOOR:
            {
                // The same code as AIACTION_OPENDOOR's: the original's table sends both to one copy
                ai_closedoor_params *p = new ai_closedoor_params;
                memset(p, 0, sizeof(ai_closedoor_params));
                MemRead(buf, name, AIACTION_NAME_LEN, 1);
                p->door = (C_door *)act_mission->FindActorByName(name);
                a->params = p;
                if (!p->door)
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
                    check_seg *seg = AIManager.GetSegments().GetSegment(seg_index);
                    if (seg)
                        seg->GetSpecial(special_index, &id, &data);
                }
                if (id == 2)
                    p->info.corner = (ai_seg_corner *)data;
                MemRead(buf, &p->info.pos, 1, sizeof(S_vector));
                MemRead(buf, &p->info.dir, 1, sizeof(S_vector));
                MemRead(buf, &p->info.side, 1, 4);
                MemRead(buf, &p->info.distance, 1, 4);
                MemRead(buf, &p->target_pos, 1, sizeof(S_vector));
                MemRead(buf, &p->time, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &id, 1, 4);
                p->target = (C_actor *)act_mission->GetGame()->GetActorFromGUID(id);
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
                    check_seg *seg = AIManager.GetSegments().GetSegment(seg_index);
                    if (seg)
                        seg->GetSpecial(special_index, &id, &data);
                }
                if (id == 2)
                    p->info.corner = (ai_seg_corner *)data;
                MemRead(buf, &p->info.pos, 1, sizeof(S_vector));
                MemRead(buf, &p->info.dir, 1, sizeof(S_vector));
                MemRead(buf, &p->info.side, 1, 4);
                MemRead(buf, &p->info.distance, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &p->last_job_state, 1, 4);
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->job_time, 1, 4);
                MemRead(buf, &p->log_time, 1, 4);
                MemRead(buf, &p->state_time, 1, 4);
                MemRead(buf, &p->view, 1, 4);
                MemRead(buf, &id, 1, 4);
                p->target = (C_human *)act_mission->GetGame()->GetActorFromGUID(id);
                p->log = logs.GetLog(p->target);
                a->params = p;
                if (!p->info.corner)
                    ok = false;
                if (!p->target)
                    ok = false;
                break;
            }
            case AIACTION_CROUCHFIGHT:
            {
                ai_crouchfight_params *p = new ai_crouchfight_params;
                memset(p, 0, sizeof(ai_crouchfight_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->last_pos, 1, sizeof(S_vector));
                MemRead(buf, &p->range_sq, 1, 4);
                MemRead(buf, &p->hit_stat, 1, 4);
                MemRead(buf, &p->hit_stat_change, 1, 4);
                MemRead(buf, &p->hit_stat_time, 1, 4);
                MemRead(buf, &p->move_time, 1, 4);
                MemRead(buf, &p->move_time, 1, 4);
                MemRead(buf, &p->last_pos_time, 1, 4);
                MemRead(buf, &p->flags, 1, 4);
                MemRead(buf, &p->last_move, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->target = (C_human *)act_mission->GetGame()->GetActorFromGUID(number);
                p->aim_frame = p->target->GetFrame()->FindChildFrame("Back2", ENUMF_ALL);
                a->params = p;
                if (!p->target)
                    ok = false;
                if (!p->aim_frame)
                    ok = false;
                break;
            }
            case AIACTION_NORMALFIGHT:
            {
                ai_normal_fight_params *p = new ai_normal_fight_params;
                memset(p, 0, sizeof(ai_normal_fight_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->last_pos, 1, sizeof(S_vector));
                MemRead(buf, &p->last_dir, 1, sizeof(S_vector));
                MemRead(buf, &p->path_range, 1, 4);
                MemRead(buf, &p->path_time, 1, 4);
                MemRead(buf, &p->last_pos_time, 1, 4);
                MemRead(buf, &p->sense_time, 1, 4);
                MemRead(buf, &p->turn_time, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &p->way_mode, 1, 4);
                MemRead(buf, &p->path_mode, 1, 4);
                MemRead(buf, &p->unknown_44, 1, 4);
                MemRead(buf, &p->unknown_48, 1, 4);
                int number;
                MemRead(buf, &number, 1, 4);
                p->target = act_mission->GetGame()->GetActorFromGUID(number);
                p->aim_frame = p->target->GetFrame()->FindChildFrame("Back2", ENUMF_ALL);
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
                MemRead(buf, &p->max_center_dist_sq, 1, 4);
                MemRead(buf, &p->look_until, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                MemRead(buf, &p->way_mode, 1, 4);
                MemRead(buf, &p->look_timer, 1, 4);
                MemRead(buf, &p->back_look_timer, 1, 4);
                a->params = p;
                break;
            }
            case AIACTION_KICKDRIVER:
            {
                ai_kickdriver_params *p = new ai_kickdriver_params;
                memset(p, 0, sizeof(ai_kickdriver_params));
                MemRead(buf, &p->pos, 1, sizeof(S_vector));
                MemRead(buf, &p->max_dist_sq, 1, 4);
                MemRead(buf, &p->door_dist_sq, 1, 4);
                MemRead(buf, &p->way_mode, 1, 4);
                MemRead(buf, &p->state, 1, 4);
                int number, number2;
                MemRead(buf, &number, 1, 4);
                MemRead(buf, &number2, 1, 4);
                p->car = (C_car *)act_mission->GetGame()->GetActorFromGUID(number);
                p->human = (C_human *)act_mission->GetGame()->GetActorFromGUID(number2);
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
                MemRead(buf, &p->area, 1, sizeof(ai_fire_area));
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
                action_manager.GetJobs().push_back(a);
                break;
            case 1:
                action_manager.GetModifiers().push_back(a);
                break;
            case 2:
                action_manager.GetIdles().push_back(a);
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
    // The compares written !(a > b) here and below are the original's: <= gives another test
    if (!(len > area->range)) {
        dir /= len;
        S_vector to_act = act->GetFrame()->GetWorldPos() - entity->GetFrame()->GetWorldPos();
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
    if (player->GetWeaponModel()) {
        S_vector diff = frame->GetWorldPos() - player->GetFrame()->GetWorldPos();
        S_vector dir = diff;
        float len = diff.Magnitude() + 0.00001f;
        if (!(len > area->range)) {
            dir /= len;
            // The way the player faces along the ground, tilted as the weapon is
            S_vector shot_dir = player->GetFrame()->GetWorldDir();
            shot_dir.y = player->GetWeaponModel()->GetWorldDir().y;
            shot_dir.Normalize();
            float dot = shot_dir.Dot(dir);
            if (len < 10.0f) {
                if (area->cos_far > 0.86f)
                    area->cos_far = 0.86f;
                if (area->cos_near > 0.94f)
                    area->cos_near = 0.94f;
            }
            if (dot > area->cos_far) {
                area->pos = player->GetFrame()->GetWorldPos();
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
    area->cos_far = (float)cos(WeaponGetRozptyl() * 0.0008f / PI + 0.17f);
    area->cos_near = (float)cos(WeaponGetRozptyl() * 0.0016f / PI + 0.17f);
}

// FUNCTION: GAME 0x52e5f0
void C_entity::GetPlayerFireMetrics(C_player *player, ai_fire_area *area)
{
    if (!player->GetInventory().GetWeaponInRightHand()) {
        area->range = 1.5f;
        area->cos_far = 0.0f;
        area->cos_near = 0.0f;
        return;
    }
    area->range = player->GetInventory().GetWeaponInRightHand()->range;
    if (area->range < 4.0f) {
        area->cos_far = 0.0f;
        area->cos_near = 0.0f;
        return;
    }
    area->cos_far = (float)cos(player->GetInventory().GetWeaponInRightHand()->accuracy * 0.0008f / PI + 0.17f);
    area->cos_near = (float)cos(player->GetInventory().GetWeaponInRightHand()->accuracy * 0.0016f / PI + 0.17f);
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
        return ((ai_normal_fight_params *)job->params)->target;
    case AIACTION_CROUCHFIGHT:
        return ((ai_crouchfight_params *)job->params)->target;
    case AIACTION_CORNERFIGHT:
        return ((ai_cornerfight_params *)job->params)->target;
    case AIACTION_FIRE:
        return ((ai_fire_params *)job->params)->target;
    default:
        if (action_manager.hasAction(AIACTION_FIRE, &job, false))
            return ((ai_fire_params *)job->params)->target;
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
    if (anim_machine.IsExtOn() && anim_machine.IsExtBlocking())
        return;
    if (beware_time > time)
        return;
    beware_time = time + 500;
    if (action_manager.hasAction(AIACTION_STRAFEBEWARE, NULL, true))
        return;
    ai_state_flags &= ~AISTATEF_IN_FIRE_AREA;
    for (uint i = 0; i < logs.GetLogs().size(); i++) {
        ai_character_log *log = &logs.GetLogs()[i];
        if (!log->contact_time)
            continue;
        uint seen = log->armed_time;
        uint shot = log->shot_time;
        int type = log->character->GetType();
        if (type == ACTOR_PLAYER || type == ACTOR_ENTITY) {
            if (((C_human *)log->character)->GetStrikeTime() > shot)
                shot = ((C_human *)log->character)->GetStrikeTime();
            if (((C_human *)log->character)->IsAimed())
                seen = time;
        }
        bool recent = false;
        if ((ai_state_flags & AISTATEF_IN_FIRE_LINE) && time - seen < 2000)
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
            ai_state_flags = (ai_state_flags & ~AISTATEF_IN_FIRE_LINE) | AISTATEF_IN_FIRE_AREA;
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
            ai_state_flags = (ai_state_flags & ~AISTATEF_IN_FIRE_LINE) | AISTATEF_IN_FIRE_AREA;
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
bool C_entity::isHearedShooting(uint now, uint window)
{
    for (uint i = 0; i < SENSE_NUM_CONTACTS; i++) {
        if (sensors.GetSound(i).id == ARENA_SOUND_SHOT && sensors.GetSound(i).time + window > now)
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
    for (uint i = 0; i < FIGHTMODES; i++) {
        ai_fight_mode *mode = &modes[i];
        mode->last_time = 0;
        mode->preffer_time = 0;
        mode->preffer = 0;
        mode->finish_requested = false;
        mode->score = 0;
        mode->hit_stat = 0;
        mode->priority = 1.0f;
        switch (i) {
        case FIGHTMODE_NORMAL:
            mode->corner_info = NULL;
            mode->weight[0] = 0.5f;
            mode->weight[1] = 0.1f;
            mode->weight[2] = 0.5f;
            mode->weight[3] = 0.1f;
            mode->weight[4] = -0.5f;
            break;
        case FIGHTMODE_CROUCH:
            mode->corner_info = NULL;
            mode->weight[0] = 0.35f;
            mode->weight[1] = 0.35f;
            mode->weight[2] = 0.5f;
            mode->weight[3] = 0.75f;
            mode->weight[4] = -0.5f;
            break;
        case FIGHTMODE_CORNER:
            mode->corner_info = (ai_corner_hide_info *)operator new(sizeof(ai_corner_hide_info));
            mode->weight[0] = 0.4f;
            mode->weight[1] = 0.9f;
            mode->weight[2] = 0.9f;
            mode->weight[3] = 1.0f;
            mode->weight[4] = -0.45f;
            break;
        case FIGHTMODE_UNKNOWN_3:
            mode->corner_info = NULL;
            mode->weight[0] = -0.5f;
            mode->weight[1] = -1.0f;
            mode->weight[2] = 0.5f;
            mode->weight[3] = 1.0f;
            mode->weight[4] = -0.5f;
            break;
        case FIGHTMODE_UNKNOWN_4:
            mode->corner_info = NULL;
            mode->weight[0] = 0.0f;
            mode->weight[1] = 0.0f;
            mode->weight[2] = -100.0f;
            mode->weight[3] = -1000.0f;
            mode->weight[4] = 0.0f;
            break;
        case FIGHTMODE_NONE:
            mode->corner_info = NULL;
            mode->weight[0] = 0.1f;
            mode->weight[1] = 0.1f;
            mode->weight[2] = 0.1f;
            mode->weight[3] = 0.0f;
            mode->weight[4] = 0.0f;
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
        repeat = FIGHTMODES;
    uint now = act_mission->GetGame()->GetGameTime();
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
                S_vector from = owner->GetFrame()->GetWorldPos();
                S_vector to = enemy->GetFrame()->GetWorldPos();
                if ((from - to).Magnitude2() < 16.0f) {
                    modes[cycle].priority = 0.0f;
                } else if (AIManager.GetWayfind().FindCORNERNEAR(from, to, modes[cycle].corner_info)) {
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
            float since = (act_mission->GetGame()->GetGameTime() - modes[cycle].last_time) / 10000.0f;
            if (since > 1.0f)
                since = 1.0f;
            else if (since < 0.0f)
                since = 0.0f;
            float fresh = 1.0f - (act_mission->GetGame()->GetGameTime() - modes[cycle].preffer_time) / 10000.0f;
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
        modes[prev_mode].last_time = act_mission->GetGame()->GetGameTime();
    prev_mode = mode;
    mode = best_mode;
}

// FUNCTION: GAME 0x52f070
void ai_fight_modes::Hit(float amount, bool decrease)
{
    if (decrease)
        modes[mode].hit_stat -= amount * modes[mode].weight[4] * 0.01f;
    else
        modes[mode].hit_stat += amount * modes[mode].weight[4] * 0.01f;
}

// Starts the chosen mode's fight against the enemy, unless the base job fights him that way already; FIGHTMODE_NONE
// clears the jobs and the hits and raises the anger for ten seconds (PS2 computes the rate from the time)
// FUNCTION: GAME 0x52f0b0
void ai_fight_modes::Select()
{
    C_entity *ent = owner;
    ai_action_manager *actions = &ent->GetActionManager();
    ai_action *job = actions->GetBaseJob();
    C_actor *act = enemy;
    if (!act)
        return;
    switch (mode) {
    case FIGHTMODE_NORMAL: {
        if (job && job->type == AIACTION_NORMALFIGHT && ((ai_normal_fight_params *)job->params)->target == act)
            return;
        ai_action *fight;
        if (ent->WeaponIsArmed())
            fight = actions->NewNormalFight(act, ent, 5.0f, ENTITY_AI_WEBF, 0);
        else
            fight = actions->NewNormalFight(act, ent, 2.0f, ENTITY_AI_WEBF, 0);
        owner->GetActionManager().NewJob(fight);
        owner->action_manager.AddModifier(owner->GetActionManager().NewCarJump(CARJUMPF_ASKED, fight->uid));
        break;
    }
    case FIGHTMODE_CROUCH: {
        C_human *human = NULL;
        if (act->GetType() == ACTOR_ENTITY || act->GetType() == ACTOR_PLAYER)
            human = (C_human *)act;
        if (job && job->type == AIACTION_CROUCHFIGHT && ((ai_crouchfight_params *)job->params)->target == act)
            return;
        ai_action *fight = actions->NewCrouchFight(act, ent, 15.0f, human && human->GetCar() ? 8 : 0, 0);
        owner->GetActionManager().NewJob(fight);
        owner->action_manager.AddModifier(owner->GetActionManager().NewCarJump(CARJUMPF_ASKED, fight->uid));
        break;
    }
    case FIGHTMODE_CORNER: {
        if (job && job->type == AIACTION_CORNERFIGHT && ((ai_cornerfight_params *)job->params)->target == act)
            return;
        ai_action *fight = actions->NewCornerFight(act, modes[FIGHTMODE_CORNER].corner_info, 0);
        owner->GetActionManager().NewJob(fight);
        owner->action_manager.AddModifier(owner->GetActionManager().NewCarJump(CARJUMPF_ASKED, fight->uid));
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
    modes[mode].preffer_time = act_mission->GetGame()->GetGameTime();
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
    uint now = act_mission->GetGame()->GetGameTime();
    // Walks a pointer through the slots, as the original does
    ai_talk_slot *sp = slots;
    for (uint i = 0; i < AITALK_SLOTS; i++, sp++) {
        ai_talk_slot &s = *sp;
        if (!(s.flags & (TALKF_SAID | TALKF_ONCE)))
            s.flags |= TALKF_AUTO_ONCE | TALKF_ONCE;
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
                s.next_time = s.delay - (s.delay_range / 2) + (now + rnd(s.delay_range));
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
    for (i = 0; i < AITALK_SLOTS; i++) {
        if (type == slots[i].type) {
            slots[i].flags |= TALKF_SAID;
            if (slots[i].flags & TALKF_AUTO_ONCE)
                slots[i].flags &= ~(TALKF_AUTO_ONCE | TALKF_ONCE);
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
    for (i = 0; i < AITALK_SLOTS; i++) {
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
    slots[slot].next_time = act_mission->GetGame()->GetGameTime() + wait;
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
    for (uint i = 0; i < AITALK_SLOTS; i++) {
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
    for (uint i = 0; i < AITALK_SLOTS; i++)
        slots[i].flags &= ~TALKF_SAID;
}

// FUNCTION: GAME 0x52f660
void ai_space_coverage::Compute(S_vector &pos)
{
    space = AIManager.TestSpace8RExt(pos, 10.0f, &threshold);
    this->pos = pos;
    next_time = act_mission->GetGame()->GetGameTime();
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
        if (act_mission->GetGame()->GetGameTime() > next_time) {
            for (uint i = 0; i < 8; i++) {
                if (!(space & (1 << i)) && preffer[i] < 0.1f)
                    continue;
                if (i == look)
                    continue;
                if ((i + 1 & 7) == look)
                    coverage[i] = coverage[i] - 0.05f;
                if ((i - 1 & 7) == look)
                    coverage[i] = coverage[i] - 0.05f;
                coverage[i] = coverage[i] + (preffer[i] + 0.1f);
            }
            next_time = act_mission->GetGame()->GetGameTime() + 1000;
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
// action or a fire (PS2 name)
// FUNCTION: GAME 0x52f850
bool C_entity::IsInDanger()
{
    std::vector<C_actor *> &actors = act_mission->GetGame()->GetActiveActors();
    for (uint i = 0; i < actors.size(); i++)
    {
        C_actor *actor = actors[i];
        if (actor->GetType() == ACTOR_ENTITY)
        {
            ai_action_manager &manager = ((C_entity *)actor)->action_manager;
            ai_action *job = manager.GetJob(AIACTION_NORMALFIGHT);
            if (job && ((ai_normal_fight_params *)job->params)->target == this)
                return true;
            job = manager.GetJob(AIACTION_CROUCHFIGHT);
            if (job && ((ai_crouchfight_params *)job->params)->target == this)
                return true;
            job = manager.GetJob(AIACTION_CORNERFIGHT);
            if (job && ((ai_cornerfight_params *)job->params)->target == this)
                return true;
            job = manager.GetJob(AIACTION_POLICEACTION);
            if (job && ((ai_policeaction_params *)job->params)->target == this)
                return true;
            job = manager.GetJob(AIACTION_FIRE);
            if (job && ((ai_fire_params *)job->params)->target == this)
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
            ghost.SetChanged(true);
        }
        else
        {
            I3D_frame *frm = ghost.actors[i].act->GetFrame();
            S_vector d = ghost.actors[i].pos - frm->GetWorldPos();
            if (d.Magnitude2() > ghost.actors[i].radius_sq)
            {
                ghost.actors.erase(ghost.actors.begin() + i);
                ghost.SetChanged(true);
            }
        }
    }
    if (ghost.changed)
    {
        ghost.changed = false;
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
    item.radius_sq = radius;
    item.pos = act->GetFrame()->GetWorldPos();
    actors.push_back(item);
    changed = true;
}

// Each of the human's own collisions (PS2 name)
// FUNCTION: GAME 0x52fde0
void ai_ghost::AddHuman(C_human *human, uint time, float radius)
{
    for (uint i = 0; i < (uint)human->NumColls(); i++)
        Add(human, human->GetColls()[i], time, radius);
}

// FUNCTION: GAME 0x52fe30
void ai_ghost::Init()
{
    changed = false;
    actors.clear();
}

// FUNCTION: GAME 0x52fe70
void ai_ghost::Reset()
{
    changed = true;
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
    ai_state += ENTITY_STATE_BLOCKED;
    Do_Breath();
    if (hide && frame->IsOn() && alive && !(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)))
    {
        script_flags |= ESCRIPTF_HIDDEN;
        frame->SetOn(false);
        act_mission->GetGame()->DelFrameForShadow(frame, SHADOW_TYPE_HUMAN);
        shadow = 0;
        voice->SetOn(false, true);
    }
}

// PS2's is empty
// FUNCTION: GAME 0x52ffe0
void C_entity::VzbudSeUzSouTitulky()
{
    if (ai_state >= ENTITY_STATE_BLOCKED)
        ai_state -= ENTITY_STATE_BLOCKED;
    if (script_flags & ESCRIPTF_HIDDEN)
    {
        frame->SetOn(true);
        if (act_mission->GetGame()->IsInitialized() && !car)
            shadow = act_mission->GetGame()->AddFrameForShadow(frame, SHADOW_TYPE_HUMAN, SHADOW_TYPE_HUMAN, NULL, NULL);
    }
    script_flags &= ~ESCRIPTF_HIDDEN;
    if (ai_state < ENTITY_STATE_BLOCKED)
        ResetAfterBlock();
    talkman.NewFrame();
}

// A blocked way goes among the entity's unless it is there: a blocked node (BLOCKED_CON_NODE) by its first member,
// others by their three first (PS2 name)
// FUNCTION: GAME 0x530080
void C_entity::AddBlockedCon(blocked_con *con)
{
    if (con->conn == BLOCKED_CON_NODE)
    {
        for (int i = blocked_cons.size() - 1; i >= 0; i--)
        {
            if (blocked_cons[i].conn == BLOCKED_CON_NODE && con->node == blocked_cons[i].node)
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

// The file's initializers by their compiler names: the original's .CRT$XCU entries and what they call, in the
// table's order
// The entity initializer at 0x505400 jumps here, before the groups file uses the same $E number.
// SYNTHETIC: GAME 0x505410
// $E59

// SYNTHETIC: GAME 0x0044c530
// $E69

// SYNTHETIC: GAME 0x005d8a60
// $E69

// SYNTHETIC: GAME 0x530360
// $E70

// SYNTHETIC: GAME 0x005bce00
// $E68

// SYNTHETIC: GAME 0x005d8a70
// $E68

// SYNTHETIC: GAME 0x530380
// $E69

// Event's body and switch table end at 0x524647; the eight bytes 0x524648-0x52464f are the aligner's 0x90 fill
// inside the original row's extent before the next entity at 0x524650, and no branch of the body (0x5240a0-0x524647,
// 18 targets, max 0x5245db) enters them. Donor de7efb780 GLOBAL 0x524648 marks the first fill byte so the scored
// window ends at the body's own end; annotation only, no body, call or codegen change.
// GLOBAL: GAME 0x524648
// C_entity_Event_unknown_524648
