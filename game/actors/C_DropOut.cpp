// The parts that fall off the cars (PS2 C_DropOut.cpp; the PC's file is most likely the one at 0x443a30-0x44442c,
// docs/game-files.md, between C_drop_in_weapon.cpp and C_ff_manager.cpp as PS2's sorts), which starts with the
// constructor: physical things the cars' wheels and deform zones turn into. Once a part comes to rest it goes into the
// arena of parts at rest, whose oldest leaves the game when a newer one finds it full.

#include "actors/C_DropOut.h"

#include "mission/C_recorder.h"
#include "mission/Mission.h"
#include "mission/game.h"

#include <string.h>

// Zero-initialized, so they follow the file's hashed globals in their declaration order, PS2's
// GLOBAL: GAME 0x63d6d8
C_DropOut **C_DropOut::arena = NULL;
// GLOBAL: GAME 0x63d6dc
int C_DropOut::arena_size = 0;
// GLOBAL: GAME 0x63d6e0
int C_DropOut::arena_last = 0;
// GLOBAL: GAME 0x63d6e4
int C_DropOut::dropout_count = 0;

// The first part allocates the arena, empty
// FUNCTION: GAME 0x443a30
C_DropOut::C_DropOut()
{
    type = ACTOR_DROP_OUT;
    kind = 0;
    if (!dropout_count)
    {
        arena_size = DROPOUT_ARENA_SIZE;
        arena = new C_DropOut *[DROPOUT_ARENA_SIZE];
        arena_last = 0;
        memset(arena, 0, arena_size * sizeof(C_DropOut *));
    }
    dropout_count++;
}

// The last part frees the arena
// FUNCTION: GAME 0x443af0
C_DropOut::~C_DropOut()
{
    dropout_count--;
    if (!dropout_count && arena)
    {
        delete[] arena;
        arena = NULL;
    }
}

// The part's frame is a new object, a copy of the car's frame placed where that one is in the world, in its sector
// FUNCTION: GAME 0x443b30
bool C_DropOut::Init(I3D_frame *frm)
{
    frame = driver->CreateVisual(I3D_VISUAL_OBJECT);
    frame->Duplicate(frm);
    frame->SetOn(true);
    frame->SetPos(frm->GetWorldPos());
    frame->SetRot(frm->GetWorldRot());
    frame->SetScale(frm->GetWorldScale());
    act_mission->GetScene()->SetFrameSector(frame);
    frame->Update();
    if (!C_PhThing::Init(frame))
    {
        frame->LinkTo(NULL, 0);
        frame->Release();
        return false;
    }
    return true;
}

// FUNCTION: GAME 0x443d10
void C_DropOut::GameInit()
{
    C_PhThing::GameInit();
    not_saved = true;
    fading = false;
}

// Out of a cutscene's records, and the frame released
// FUNCTION: GAME 0x443d30
void C_DropOut::GameDone()
{
    C_PhThing::GameDone();
    if (act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_RECORDED))
    {
        cutscene.RewindActor(this);
        cutscene.DetachActor(this);
    }
    frame->LinkTo(NULL, 0);
    frame->Release();
    frame = NULL;
}

// FUNCTION: GAME 0x443d80
void C_DropOut::AI(uint time)
{
    if (!fading)
        C_PhThing::AI(time);
    else
        SetActState(ACTSTATE_NONE);
}

// FUNCTION: GAME 0x443da0
void C_DropOut::Update(uint time)
{
    if (!fading)
        C_PhThing::Update(time);
    else
        SetActState(ACTSTATE_NONE);
}

// At rest (ACTSTATE_INACTIVE) the part goes last into the arena, which a full arena makes room for by taking its oldest
// out of the game; a part recorded for a cutscene stays out of it. Out of the game (ACTSTATE_NONE) or moving again it
// leaves the arena, out of the game also the game's actors.
// FUNCTION: GAME 0x443dc0
void C_DropOut::ChangeState()
{
    C_PhThing::ChangeState();
    if (act_state == ACTSTATE_INACTIVE)
    {
        if (act_flags & ACTF_CUTSCENE_RECORDED)
            return;
        if (arena_last >= arena_size)
        {
            arena[0]->SetActState(ACTSTATE_NONE);
            memmove(arena, arena + 1, (arena_size - 1) * sizeof(C_DropOut *));
            arena_last = arena_size - 1;
        }
        arena[arena_last] = this;
        arena_last++;
    }
    else if (act_state == ACTSTATE_NONE)
    {
        int i = arena_size;
        while (i--)
        {
            if (this == arena[i])
            {
                if (i + 1 < arena_size)
                    memmove(&arena[i], &arena[i + 1], (arena_size - (i + 1)) * sizeof(C_DropOut *));
                arena_last--;
                if (arena_last < 0)
                    arena_last = 0;
            }
        }
        act_mission->GetGame()->InvalidateActor(this, false);
        act_mission->GetGame()->RemoveTemporaryActor(this);
    }
    else if (act_state == ACTSTATE_ACTIVE)
    {
        int i = arena_size;
        while (i--)
        {
            if (this == arena[i])
            {
                if (i + 1 < arena_size)
                    memmove(&arena[i], &arena[i + 1], (arena_size - (i + 1)) * sizeof(C_DropOut *));
                arena_last--;
                if (arena_last < 0)
                    arena_last = 0;
            }
        }
    }
}

// FUNCTION: GAME 0x443f30
void C_DropOut::InitWheel(S_DROPOUT_WHEEL *wheel)
{
    C_PhThing::InitWheel(wheel);
}

// FUNCTION: GAME 0x443f40
void C_DropOut::InitBox(S_DROPOUT_BOX *box)
{
    C_PhThing::InitBox((S_THING_BOX *)box);
    kind = box->kind;
}

// FUNCTION: GAME 0x443f60
bool C_DropOut::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    if (!fading)
        C_PhThing::Collision(act, v1, v2, v3, f, frm);
    else
        SetActState(ACTSTATE_NONE);
    return true;
}

// FUNCTION: GAME 0x443fa0
bool C_DropOut::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    if (!fading)
        C_PhThing::Hit(type, v1, v2, v3, f, act, u, frm);
    else
        SetActState(ACTSTATE_NONE);
    return true;
}

// Plays the records for a step of the time: the frame between the current record and the next by the cutscene's
// time, moved along the line and slerped, in its sector. The linker folded it with C_dyn_object's, the same code.
// FUNCTION: GAME 0x443ff0 FOLDED
void C_DropOut::PlayStep(int time)
{
    S_dropout_record *rec = (S_dropout_record *)records->GetCur();
    S_dropout_record *next = (S_dropout_record *)records->GetNext();
    if (cutscene.scaled_time <= rec->time)
    {
        frame->SetPos(rec->pos);
        frame->SetRot(rec->rot);
    }
    else if (next != rec && cutscene.scaled_time <= next->time)
    {
        double f = (double)(cutscene.scaled_time - rec->time) / (next->time - rec->time);
        frame->SetPos(rec->pos * (1.0 - f) + next->pos * f);
        S_quat rot = rec->rot;
        rot = rot.Slerp(next->rot, f, true);
        frame->SetRot(rot);
    }
    else
    {
        frame->SetPos(next->pos);
        frame->SetRot(next->rot);
    }
    frame->Update();
    act_mission->GetScene()->SetFrameSector(frame);
}

// Adds the part to the cutscene, with the size of its records
// FUNCTION: GAME 0x4442a0
bool C_DropOut::AddToCutscene()
{
    cutscene.AddActor(this, sizeof(S_dropout_record), sizeof(S_dropout_record), sizeof(S_dropout_record));
    return true;
}

// Records the frame at the time; a part at rest only every DROPOUT_REC_REST_TIME ms, where it stays as the last
// record has it: the record's type, -1 for none. An empty arena jumps straight into the record block: the original's
// `test ebp,ebp; je 0x444397` (0x444318-0x444339), not a store of `add = true` and a second test.
// FUNCTION: GAME 0x4442c0
int C_DropOut::RecordKey(int time)
{
    volatile bool force = false;
    S_dropout_record *cur = (S_dropout_record *)records->GetCur();
    S_vector pos = frame->GetPos();
    S_quat rot = frame->GetRot();
    if (!cur)
        goto record;
    {
        if (act_state != ACTSTATE_INACTIVE || time - records->GetLastKeyTime() >= DROPOUT_REC_REST_TIME)
            force = true;
        if (act_state == ACTSTATE_INACTIVE)
        {
            pos = cur->pos;
            rot = cur->rot;
        }
    }
    if (force)
    {
record:
        S_dropout_record *rec = (S_dropout_record *)AddRecord(records, DROPOUT_REC_TYPE);
        rec->time = time;
        rec->type = DROPOUT_REC_TYPE;
        rec->pos = pos;
        // Keep the four rotation words together on the stack. VC6 holds pos.x and time across AddRecord.
        const S_quat *const &saved = &rot;
        rec->rot = *saved;
        return DROPOUT_REC_TYPE;
    }
    return -1;
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_DropOut::PlayRecord(int time)
{
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x00449030
// $E29

// SYNTHETIC: GAME 0x444400
// $E30

// SYNTHETIC: GAME 0x444420
// $E29
