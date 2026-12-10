// The smoke trails, the pieces an explosion throws up (PS2's file, between C_sledovacka.cpp and C_trf_c.cpp as here;
// the PC's file is the one at 0x4aa2b0-0x4aa48c, docs/game-files.md), which starts with the constructor: a bottle's
// physics, the frame ticked with it, and out of the game once the piece rests or falls too fast.

#include "actors/C_smoke_trail.h"

#include "mission/Mission.h"
#include "mission/game.h"

// FUNCTION: GAME 0x4aa2b0
C_smoke_trail::C_smoke_trail()
{
    use_coll = false;
    unknown_6d = false;
    type = ACTOR_SMOKE_TRAIL;
}

// Declared, empty: it stores the vtable again before the base's
// FUNCTION: GAME 0x4aa300
C_smoke_trail::~C_smoke_trail()
{
}

// The base's result converted again, as C_cartridge's, which the linker folded it with
// FUNCTION: GAME 0x430830 FOLDED
bool C_smoke_trail::Init(I3D_frame *frm)
{
    if (!frm)
        return false;
    return C_bottle::Init(frm) ? true : false;
}

// The bottle's step, and the piece out of the game where the bottle's stops it
// FUNCTION: GAME 0x4aa310
void C_smoke_trail::AI(uint time)
{
    C_bottle::AI(time);
    if (speed <= MRG_ZERO && fall_speed <= MRG_ZERO || fall_speed > 50.0f)
    {
        act_mission->GetGame()->InvalidateActor(this, false);
        act_mission->GetGame()->RemoveTemporaryActor(this);
    }
}

// FUNCTION: GAME 0x4aa380
void C_smoke_trail::Update(uint time)
{
    C_bottle::Update(time);
    frame->Tick(time);
}

// The base's: the original's jumps there, a copy the linker folded
// FUNCTION: GAME 0x443860 FOLDED
void C_smoke_trail::NetDirect(uint time)
{
    C_bottle::NetDirect(time);
}

// The bottle's, with a piece's radius and axis and no states
// FUNCTION: GAME 0x4aa3a0
void C_smoke_trail::GameInit()
{
    C_bottle::GameInit();
    axis = S_vector(0.0f, 1.0f, 0.0f);
    set_states = false;
    radius = .1f;
    not_saved = true;
}

// The bottle's, then the frame turned off, unlinked and released
// FUNCTION: GAME 0x4aa400
void C_smoke_trail::GameDone()
{
    C_bottle::GameDone();
    if (frame)
    {
        frame->SetOn(false);
        frame->LinkTo(NULL, 0);
        frame->Release();
    }
}

// The linker's folded copy of the out-of-line kind (0x4aa430)
int C_smoke_trail::SaveGameGetSize()
{
    return 0;
}

// The linker's folded copies of the out-of-line kind (0x4aa440)
bool C_smoke_trail::SaveGameSave(void **buf)
{
    return true;
}

bool C_smoke_trail::SaveGameLoad(void **buf)
{
    return true;
}

// False, as C_actor's: the linker's folded copies of the out-of-line kind (0x4aa450, 0x4bd260)
bool C_smoke_trail::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    return false;
}

bool C_smoke_trail::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    return false;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4aa460
// $E25

// SYNTHETIC: GAME 0x4aa480
// $E24
