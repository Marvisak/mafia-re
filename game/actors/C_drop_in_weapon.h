#pragma once

#include "actors/C_PhThings.h"
#include "actors/g_inventory.h"
#include "tools.h"

// A weapon put down, a physical thing the player can pick up (PS2 C_drop_in_weapon, C_drop_in_weapon.cpp), 0x3d4
// bytes (PS2's 0x690): the script's UNLINKFROMHAND's and CREATEWEAPONFROMFRAME's, C_human's dropped weapons and the
// boxes the player puts down (GAMEITEM_NONE).
// VTABLE: GAME 0x623c28
class C_drop_in_weapon : public C_PhThing
{
    friend class C_dog;
    friend class C_human;
    friend class C_program;
public:
    C_drop_in_weapon();
    virtual ~C_drop_in_weapon();
    // The vtable's other overrides (the slots' names are C_actor's). Those that only call the base's are defined in the
    // .cpp, where PS2 has them: the original's copies lie there (AI after the destructor, Init and DuplicateFrom after
    // ChangeState), where no copy of a function defined in the class would, and the linker folds a copy only with
    // others of its kind, so the classes whose vtables share them define theirs in their .cpp too.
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
    virtual void DuplicateFrom(C_actor *act);
    virtual void GameInit();
    virtual void GameDone();
    virtual void ChangeState();
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);

private:
    // 0x38c (PS2 0x640), the weapon, or a box's GAMEITEM_NONE with its number in ammo_loaded (the name is ours)
    S_GameItem item;
    // 0x39c, a weapon's for the player while the actor is in the game, GameInit's (the name is ours)
    C_using_object::S_using_object using_object;

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    S_GameItem &GetItem()
    {
        return item;
    }
};

// SYNTHETIC: GAME 0x443620
// C_drop_in_weapon::`scalar deleting destructor'
