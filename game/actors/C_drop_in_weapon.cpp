// The weapons put down (PS2 C_drop_in_weapon.cpp; the PC's file is most likely the one at 0x4435b0-0x443a2c,
// docs/game-files.md, between C_driver.cpp and C_ff_manager.cpp as PS2's sorts), which starts with the constructor: a
// physical thing the player can pick up through its using object, or a box the player put down (GAMEITEM_NONE, the
// box's number in the item's ammo_loaded), which goes back to the scripts' boxes once it rests.

#include "actors/C_drop_in_weapon.h"

#include "mission/Mission.h"
#include "mission/game.h"
#include "g_material.h"

// FUNCTION: GAME 0x4435b0
C_drop_in_weapon::C_drop_in_weapon()
{
    type = ACTOR_DROP_IN_WEAPON;
}

// Declared, empty: it stores the vtable again before the base's
// FUNCTION: GAME 0x443640
C_drop_in_weapon::~C_drop_in_weapon()
{
}

// The base's: the original's jumps there (C_public_physics's vtable shares the copy)
// FUNCTION: GAME 0x443650 FOLDED
void C_drop_in_weapon::AI(uint time)
{
    C_PhThing::AI(time);
}

// The using object follows the frame, 0.4 m above it
// FUNCTION: GAME 0x443660
void C_drop_in_weapon::Update(uint time)
{
    C_PhThing::Update(time);
    using_object.pos = frame->GetWorldPos();
    using_object.pos.y += .4f;
}

// The base's: the original's jumps there, a copy the linker folded. The original keeps DuplicateFrom's (0x443860,
// after Init), ours this one: LINK's choice of survivor, open
// FUNCTION: GAME 0x443860 FOLDED
void C_drop_in_weapon::NetDirect(uint time)
{
    C_PhThing::NetDirect(time);
}

// Once the thing rests (ACTSTATE_INACTIVE) the actor leaves the game: a weapon's frame stays as a using object of its
// own, which frees the frame, a box goes back to the scripts' boxes. Out of the game (ACTSTATE_NONE) a weapon's frame
// is unlinked and released.
// FUNCTION: GAME 0x4436c0
void C_drop_in_weapon::ChangeState()
{
    switch (act_state)
    {
    case ACTSTATE_INACTIVE:
        act_mission->GetGame()->InvalidateActor(this, false);
        act_mission->GetGame()->RemoveTemporaryActor(this);
        act_mission->GetGame()->GetUsingObject().DelObject(&using_object);
        if (item.id > GAMEITEM_NONE)
        {
            C_using_object::S_using_object *obj = new C_using_object::S_using_object;
            obj->pos = frame->GetWorldPos();
            obj->radius_sq = .5f;
            obj->matrix = NULL;
            obj->pos.y += .4f;
            obj->flags = USINGF_DELETE | USINGF_FRAME;
            obj->frame = frame;
            obj->actor = NULL;
            obj->item = item;
            obj->item.using_object = obj;
            act_mission->GetGame()->GetUsingObject().AddObject(obj);
        }
        else
        {
            act_mission->GetGame()->BoxPlacementAdd(frame, item.ammo_loaded);
            act_mission->GetGame()->BoxPlacementRecompile();
        }
        break;
    case ACTSTATE_NONE:
        act_mission->GetGame()->GetUsingObject().DelObject(&using_object);
        if (item.id > GAMEITEM_NONE && frame)
        {
            frame->LinkTo(NULL, 0);
            frame->Release();
            frame = NULL;
        }
        break;
    }
}

// The base's: the original's jumps there (C_public_physics's vtable shares the copy)
// FUNCTION: GAME 0x443850 FOLDED
bool C_drop_in_weapon::Init(I3D_frame *frm)
{
    return C_PhThing::Init(frm);
}

// The base's: the original's jumps there, the copy the linker keeps of the forwarders to C_actor's empty function,
// which 14 slots of nine classes' vtables share
// FUNCTION: GAME 0x443860 FOLDED
void C_drop_in_weapon::DuplicateFrom(C_actor *act)
{
    C_PhThing::DuplicateFrom(act);
}

// A weapon's using object for the player, 0.4 m above the frame, with the actor's item
// FUNCTION: GAME 0x443870
void C_drop_in_weapon::GameInit()
{
    C_PhThing::GameInit();
    coll.flags = DYNCOLLF_DROPPED;
    if (item.id > GAMEITEM_NONE)
    {
        using_object.pos = frame->GetWorldPos();
        using_object.radius_sq = .5f;
        using_object.pos.y += .4f;
        using_object.frame = frame;
        using_object.matrix = NULL;
        using_object.flags = 0;
        using_object.actor = this;
        using_object.item = item;
        using_object.item.using_object = &using_object;
        act_mission->GetGame()->GetUsingObject().AddObject(&using_object);
    }
}

// The frame stays where the thing lies: its placement is taken as the one the base's GameDone puts back. A weapon
// still in the game is unlinked and released.
// FUNCTION: GAME 0x443950
void C_drop_in_weapon::GameDone()
{
    if (frame)
    {
        saved_pos = frame->GetPos();
        saved_rot = frame->GetRot();
        saved_parent = frame->GetParent();
    }
    C_PhThing::GameDone();
    if (item.id > GAMEITEM_NONE && act_state == ACTSTATE_ACTIVE && frame)
    {
        frame->LinkTo(NULL, 0);
        frame->Release();
    }
}

// False, as C_actor's: the linker's folded copies of the out-of-line kind (0x4aa450, 0x4bd260)
bool C_drop_in_weapon::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    return false;
}

bool C_drop_in_weapon::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    return false;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x443a00
// $E25

// SYNTHETIC: GAME 0x443a20
// $E24
