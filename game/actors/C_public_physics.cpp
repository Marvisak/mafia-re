// The public physics (PS2 C_public_physics.cpp; the PC's file is the one at 0x47c320-0x47c53c, docs/game-files.md),
// whose constructor (0x47c3a0) comes after the initializer of its list of temporary ones.

#include "actors/C_public_physics.h"

#include "mission/Mission.h"
#include "mission/game.h"

// GLOBAL: GAME 0x63d78c
std::vector<C_public_physics *> C_public_physics::spawned_things;

// FUNCTION: GAME 0x47c3a0
C_public_physics::C_public_physics()
{
    type = ACTOR_PUBLIC_PHYSICS;
}

// Declared, empty: it stores the vtable again before the base's
// FUNCTION: GAME 0x47c3e0
C_public_physics::~C_public_physics()
{
}

// The overrides that only call the base's (PS2's the same, in this order), each a copy the linker folded: the
// original keeps C_drop_in_weapon's of AI, Init and DuplicateFrom (NetDirect's too) and C_crash_obj's of Update
// FUNCTION: GAME 0x443650 FOLDED
void C_public_physics::AI(uint time)
{
    C_PhThing::AI(time);
}

// FUNCTION: GAME 0x432090 FOLDED
void C_public_physics::Update(uint time)
{
    C_PhThing::Update(time);
}

// FUNCTION: GAME 0x443860 FOLDED
void C_public_physics::NetDirect(uint time)
{
    C_PhThing::NetDirect(time);
}

// FUNCTION: GAME 0x443850 FOLDED
bool C_public_physics::Init(I3D_frame *frm)
{
    return C_PhThing::Init(frm);
}

// FUNCTION: GAME 0x443860 FOLDED
void C_public_physics::DuplicateFrom(C_actor *act)
{
    C_PhThing::DuplicateFrom(act);
}

// The base's, then the frame kept (PS2's the same). The PC also counts the things that come into the game while it
// runs: past MAX_SPAWNED_THINGS the oldest is taken out of the game.
// FUNCTION: GAME 0x47c3f0
void C_public_physics::GameInit()
{
    C_PhThing::GameInit();
    not_saved = true;
    frame->m_RefCount++;
    if (act_mission->GetGame()->IsInitialized())
    {
        bool found = false;
        for (int i = spawned_things.size(); i--;)
        {
            if (spawned_things[i] == this)
            {
                found = true;
                break;
            }
        }
        if (!found)
            spawned_things.push_back(this);
        if (spawned_things.size() > MAX_SPAWNED_THINGS)
        {
            act_mission->GetGame()->InvalidateActor(spawned_things[0], false);
            act_mission->GetGame()->RemoveTemporaryActor(spawned_things[0]);
            spawned_things.erase(spawned_things.begin());
        }
    }
}

// The base's, then GameInit's reference released (PS2's the same)
// FUNCTION: GAME 0x47c4d0
void C_public_physics::GameDone()
{
    C_PhThing::GameDone();
    frame->Release();
}

// FUNCTION: GAME 0x47c4f0
bool C_public_physics::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    return C_PhThing::Collision(act, v1, v2, v3, f, frm);
}

// FUNCTION: GAME 0x47c500
bool C_public_physics::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    C_actor *act, uint u, I3D_frame *frm)
{
    return C_PhThing::Hit(type, v1, v2, v3, f, act, u, frm);
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x47c350
// $E23

// SYNTHETIC: GAME 0x47c360
// $E21

// SYNTHETIC: GAME 0x00449020
// $E32

// SYNTHETIC: GAME 0x004bd700
// $E32

// SYNTHETIC: GAME 0x47c510
// $E32

// SYNTHETIC: GAME 0x47c530
// $E31
