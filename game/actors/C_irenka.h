#pragma once

#include "actors/C_actor.h"
#include "collision/g_colls.h"

// PS2's C_irenka (C_irenka.cpp, a Czech name), 0x10c bytes (PS2's 0x140): the road block's spike strip
// (C_shvestky's "barrier.i3d" models), a thin box across the road. A car's collision with it asks ZapichameSi
// whether a tyre crossed the strip's line, and bursts the tyre if so (C_car::Collision_Filter_Body).
// VTABLE: GAME 0x623e08
class C_irenka : public C_actor
{
public:
    C_irenka();
    virtual ~C_irenka();
    // The vtable's other overrides (the slots' names are C_actor's), the linker's folded constant functions among
    // them
    virtual void AI(uint time);
    virtual void Update(uint time);
    virtual void NetDirect(uint time);
    virtual bool Init(I3D_frame *frm);
    virtual int SaveGameGetSize();
    virtual bool SaveGameSave(void **buf)
    {
        return true;
    }
    virtual bool SaveGameLoad(void **buf)
    {
        return true;
    }
    virtual void GameInit();
    virtual void GameDone();

    // The strip taken out of the game (PS2 name; C_shvestky::FreeTempIris): its frame unlinked and off, its collision
    // erased
    void Deactivate();
    // The strip put into the game where its frame stands (PC only, C_shvestky::CreateIris; the name is ours): the
    // frame in its sector and on, the line and the collision moved there
    void Activate();
    // Whether a tyre moving along the line from `from` to `to` crosses the strip (PS2 name, Czech "we'll prick
    // ourselves"): in x and z, both segments' parameters of the crossing within 0 to 1, a short move lengthened to
    // 0.1 first
    bool ZapichameSi(const S_vector &from, const S_vector &to);

    // 0x70, set by C_shvestky for the road block's strips, whose frames it created: GameDone unlinks and releases the
    // frame (the name is ours)
    bool road_block;
    // 0x74, the strip's collision, a box of the frame's bound volume narrowed to 0.1 by 1 (DYNCOLL_UNKNOWN_40, in the
    // moving objects' grid while the strip is in the game; the name is ours)
    tDynamicCollObject coll;
    S_matrix inv_matrix;                // 0xbc, the world matrix's inverse, the collision's (the name is ours)
    // 0xfc, the strip's line in world x and z, the ends of the frame's z axis through its box (the names are ours)
    S_vector2 line_start;
    S_vector2 line_end;                 // 0x104
};

// SYNTHETIC: GAME 0x445880
// C_irenka::`scalar deleting destructor'
