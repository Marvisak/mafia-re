#pragma once

#include "actors/C_actor.h"
#include "collision/g_colls.h"

#include <vector>

struct tCLineParam;

// One of the scattered objects (0x74 bytes, C_scatter::objects' elements; the names are ours, by what AI does with
// them): its collision, whose owner is the scatter (DYNCOLL_SCATTER), then how its frame leans. AI moves dir by the
// force and by its last move, sets the frame's direction by it, and makes the force the spring's pull back to upright;
// a line's hit adds a push to the force (LineHit).
struct S_scatter_object
{
    tDynamicCollObject coll;            // 0x0
    S_vector dir;                       // 0x48, the up direction the frame leans to, its y kept 1 (a guess)
    S_vector last_dir;                  // 0x54, the one before AI's last move (a guess)
    S_vector force;                     // 0x60
    float stiffness;                    // 0x6c, the spring's, random from the creation (a guess)
    I3D_frame *frame;                   // 0x70, the copy of the frame's object
};

// The models a scatter has (the frame's first children)
#define SCATTER_MODELS 7

// The objects scattered around a frame (PC only, the name is ours): copies of up to seven of its frame's objects,
// the number of each from 0x84 on, put at random within a radius (0x80) on the ground below, 0xa0 bytes. The mission's
// file has its data (SaveData and LoadData: the radius, then the numbers); C_mission::CreateActor makes it for
// ACTOR_SCATTER.
// VTABLE: GAME 0x6257d0
class C_scatter : public C_actor
{
public:
    C_scatter();
    virtual ~C_scatter();
    // The vtable's other overrides (the slots' names are C_actor's): stubs that log and run the base's, but the
    // linker's folded constant functions and those that only call the base's
    virtual void AI(uint time);
    virtual bool Init(I3D_frame *frm);
    virtual bool SaveData(C_chunk *chunk);
    virtual bool LoadData(C_chunk *chunk);
    virtual void DuplicateFrom(C_actor *act);
    virtual int SaveGameGetSize()
    {
        return 0;
    }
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
    // A line test hit one of its objects' collisions (g_collision::LineInDynamicsInnerDyn; the name is ours): the
    // object pushed along the line
    void LineHit(tDynamicCollObject *obj, tCLineParam &p);

private:
    // 0x70, the scattered objects: GameInit makes counts[i] of them of the frame's ith child (the first is the child
    // itself), GameDone gives the frames back (the name is ours)
    std::vector<S_scatter_object> objects;
    float radius;                       // 0x80, of the circle they lie in: the data's, 1 from the constructor
    // 0x84, the number of objects of each of the frame's first children: the data's, 0 from the constructor
    uint counts[SCATTER_MODELS];
};

// TEMPLATE: GAME 0x58ee00
// ?insert@?$vector@US_scatter_object@@V?$allocator@US_scatter_object@@@std@@@std@@QAEXPAUS_scatter_object@@IABU3@@Z

// SYNTHETIC: GAME 0x58e3a0
// C_scatter::`scalar deleting destructor'
