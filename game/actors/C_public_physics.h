#pragma once

#include "actors/C_PhThings.h"

// The public physics that came into the game while it runs that GameInit keeps; past this many the oldest is taken
// out (PC only; the name is ours)
#define MAX_SPAWNED_THINGS 30

// The public physics (PS2 C_public_physics, C_public_physics.cpp), a physical thing without members of its own,
// 0x38c bytes (PS2's 0x650): C_mission::CreateActor's for ACTOR_PUBLIC_PHYSICS, and the things C_human::FreeHand
// drops.
// VTABLE: GAME 0x6248f8
class C_public_physics : public C_PhThing
{
public:
    C_public_physics();
    virtual ~C_public_physics();
    // The vtable's other overrides (the slots' names are C_actor's)
    // The base's: the original's jumps there, a copy the linker folded
    // FUNCTION: GAME 0x443650 FOLDED
    virtual void AI(uint time)
    {
        C_PhThing::AI(time);
    }
    // The base's: the original's jumps there, a copy the linker folded
    // FUNCTION: GAME 0x432090 FOLDED
    virtual void Update(uint time)
    {
        C_PhThing::Update(time);
    }
    // The base's: the original's jumps there, a copy the linker folded
    // FUNCTION: GAME 0x443860 FOLDED
    virtual void NetDirect(uint time)
    {
        C_PhThing::NetDirect(time);
    }
    // The base's: the original's jumps there, a copy the linker folded
    // FUNCTION: GAME 0x443850 FOLDED
    virtual bool Init(I3D_frame *frm)
    {
        return C_PhThing::Init(frm);
    }
    // The base's: the original's jumps there, a copy the linker folded
    // FUNCTION: GAME 0x443860 FOLDED
    virtual void DuplicateFrom(C_actor *act)
    {
        C_PhThing::DuplicateFrom(act);
    }
    virtual void GameInit();
    virtual void GameDone();
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);

    // The things GameInit took into the game while it runs (temporary actors), the oldest first, which C_game::Init
    // clears (PC only; the name is ours, one whose .bss bucket, 996, puts it after its destructor's guard, as the
    // original has them)
    static std::vector<C_public_physics *> spawned_things;
};

// SYNTHETIC: GAME 0x47c3c0
// C_public_physics::`scalar deleting destructor'

// The guard spawned_things' destructor tests and sets (0x63d788), as our PDB names it. Two .CRT$XCU entries have the
// name too, unnamed_71.cpp's (0x62e1cc) and C_scatter.cpp's (0x62e214), and reccmp pairs globals of one name in
// address order, so all three are annotated: the names hold while no other object has a $S22
// GLOBAL: GAME 0x62e1cc
// $S22

// GLOBAL: GAME 0x62e214
// $S22

// GLOBAL: GAME 0x63d788
// $S22
