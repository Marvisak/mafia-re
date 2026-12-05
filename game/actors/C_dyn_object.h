#pragma once

#include "actors/C_actor.h"

// An object's record of a cutscene (AddToCutscene gives 0x28 bytes for the first two types, 0x30 for the third; the
// names are ours): what PlayStep reads, where the frame was at the time
struct S_dyn_object_record
{
    int time;                           // 0x0, S_cutscene_record's
    int type;                           // 0x4
    S_vector pos;                       // 0x8, the frame's position
    S_quat rot;                         // 0x14, its rotation
    uchar unknown_24[4];                // 0x24
};

// The objects of dynamic parts (PC only, the name is ours: it takes its model's frames named dynA, dynB and dynS,
// a part of 0xc8 bytes each from 0x130 on), 0xc9c bytes. Only the constructor so far, which C_mission::CreateActor
// calls for ACTOR_DYN_OBJECT.
// VTABLE: GAME 0x6234f8
class C_dyn_object : public C_actor
{
public:
    C_dyn_object();
    virtual ~C_dyn_object();
    // The vtable's other overrides (the slots' names are C_actor's): stubs that log and run the base's, but the
    // linker's folded constant functions and those that only call the base's
    virtual int RecordKey(int a);
    virtual void PlayRecord(int a);
    virtual void PlayStep(int time);
    virtual S_vector GetRecordPos(int a);
    virtual S_quat GetRecordRot(int a);
    virtual bool AddToCutscene();
    virtual void AI(uint time);
    virtual bool Init(I3D_frame *frm);
    virtual bool SaveData(C_chunk *chunk);
    virtual bool LoadData(C_chunk *chunk);
    virtual void DuplicateFrom(C_actor *act) {}
    virtual void GameInit();
    virtual void GameDone();
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);

    // C_railway::Collide's, with the place of the hit: gives two vectors, a float and a matrix (the name and the
    // parameters are placeholders)
    void unknown_414150(const S_vector &pos, S_vector &v1, S_vector &v2, float &f, S_matrix &m);

    // A point's place from the object's centre, its velocity, the weight and the rotation an impulse along axis
    // there makes, as C_PhThing's (0x413f30; the name and the parameters' names are C_PhThing's)
    void GetRVelMassJ(const S_vector &point, const S_vector &axis, S_vector *rel, S_vector *point_vel,
        float *mass, S_vector *rot_response);

    uchar unknown_70[0xc2c];            // 0x70
};

// SYNTHETIC: GAME 0x4189b0
// C_dyn_object::`scalar deleting destructor'
