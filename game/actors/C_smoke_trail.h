#pragma once

#include "actors/C_bottle.h"

// The smoke trails (PS2's class), ACTOR_SMOKE_TRAIL, 0x138 bytes: a bottle's physics. C_game::Init creates the game's
// from 2stone.i3d, and C_game::NewSmokeTrail throws one up from an explosion.
// VTABLE: GAME 0x624c00
class C_smoke_trail : public C_bottle
{
public:
    C_smoke_trail();
    virtual ~C_smoke_trail();
    // The vtable's other overrides (the slots' names are C_actor's), but the linker's folded constant functions and
    // those that only call the base's
    virtual void AI(uint time);
    virtual void Update(uint time);
    virtual void NetDirect(uint time);
    virtual bool Init(I3D_frame *frm);
    // True, as C_actor's: PS2 has them among the class's copies at its file's end (the original's slots point
    // at the folded copy of the in-class kind, 0x4aa490)
    virtual bool SaveData(C_chunk *chunk)
    {
        return true;
    }
    virtual bool LoadData(C_chunk *chunk)
    {
        return true;
    }
    virtual int SaveGameGetSize();
    virtual bool SaveGameSave(void **buf);
    virtual bool SaveGameLoad(void **buf);
    virtual void GameInit();
    virtual void GameDone();
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);
};

// SYNTHETIC: GAME 0x4aa2e0
// C_smoke_trail::`scalar deleting destructor'
