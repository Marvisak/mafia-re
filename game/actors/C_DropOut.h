#pragma once

#include "actors/C_PhThings.h"

// A part of a car that falls off (PS2 S_DROPOUT_BOX; the members' names are ours): a box thing's and its kind, which
// C_car::Drop_Out fills
struct S_DROPOUT_BOX
{
    float weight;                       // 0x0
    S_vector velocity;                  // 0x4
    float friction;                     // 0x10
    int kind;                           // 0x14, DROPOUT_*: the bumper, a light, the number plate...
};

// A wheel that falls off (PS2 S_DROPOUT_WHEEL) is a physical thing's wheel
typedef S_THING_WHEEL S_DROPOUT_WHEEL;

// The kinds of S_DROPOUT_BOX::kind and C_car::Drop_Out's (1 is a wheel; the names are ours)
#define DROPOUT_WHEEL 1
#define DROPOUT_BUMPER 2
#define DROPOUT_LIGHT 3
#define DROPOUT_SPZ 4
#define DROPOUT_MIRROR 5
#define DROPOUT_WING 6
#define DROPOUT_DOOR 7
// The weight under which a box falls with the light sound, and the hit sounds (the names are guesses)
#define DROPOUT_LIGHT_WEIGHT 5.0f
#define DROPOUT_SOUND_LIGHT 13
#define DROPOUT_SOUND_HEAVY 7

// A part that fell off a car (PS2 C_DropOut, C_DropOut.cpp; ACTOR_DROP_OUT), 0x394 bytes: a physical thing the car's
// wheels, bumpers, lights... turn into, which stays in the world for a while. Its constructor isn't written yet, so its
// vtable (0x623cc0) has no marker; the overrides are stubs.
class C_DropOut : public C_PhThing
{
public:
    C_DropOut();
    virtual ~C_DropOut();
    // The vtable's overrides (the slots' names are C_actor's)
    virtual int RecordKey(int a);
    // The linker's folded empty function of the out-of-line kind (0x4ab130)
    virtual void PlayRecord(int a);
    virtual void PlayStep(int a);
    virtual bool AddToCutscene();
    virtual void AI(uint time);
    virtual void Update(uint time);
    virtual bool Init(I3D_frame *frm);
    virtual void GameInit();
    virtual void GameDone();
    virtual void ChangeState();
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);
    // PS2 names: a wheel's thing, or a box's with its kind
    void InitWheel(S_DROPOUT_WHEEL *wheel);
    void InitBox(S_DROPOUT_BOX *box);

    int kind;                           // 0x38c, the box's (the name is a guess)
    int unknown_390;                    // 0x390
};

// SYNTHETIC: GAME 0x443ad0
// C_DropOut::`scalar deleting destructor'
