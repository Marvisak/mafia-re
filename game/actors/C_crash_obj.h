#pragma once

#include "actors/C_PhThings.h"

// The letters of a crash object's frame's property string (after its first ';', upper-cased) and what each sets in
// flags (the names are ours, the letters' meanings from what the code does with them): G breaks the glass, D
// throws debris, F sets a fire, S makes sparks, E explodes, + breaks off crash models (SetModelFileName's), L the
// particle at option level 2 and above, X the health (a number follows), H a hydrant, Z no physics, M, N, I, V and
// T numbers (a following number each)
#define CRASHF_HEALTH 0x1               // X
#define CRASHF_GLASS 0x2                // G
#define CRASHF_DEBRIS 0x4               // D
#define CRASHF_FIRE 0x8                 // F
#define CRASHF_SPARKS 0x10              // S
#define CRASHF_EXPLODE 0x20             // E
#define CRASHF_MODEL 0x40               // +
#define CRASHF_PARTICLE 0x80            // L
#define CRASHF_DESTROY 0x8000           // set by DestroyOuterMostCrashObject: AI takes the object out

// The pieces a crash breaks off (PS2 C_crash_obj, C_crash_obj.cpp), a physical thing of type 0x1a, 0x3c0 bytes: its
// constructor (0x431b40) is called by a helper of the file's (0x4311d0) that walks a model's frames.
// VTABLE: GAME 0x623918
class C_crash_obj : public C_PhThing
{
public:
    C_crash_obj();
    virtual ~C_crash_obj();
    // The vtable's other overrides (the slots' names are C_actor's)
    virtual void AI(uint time);
    // The base's: the original's jumps there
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
    virtual bool Init(I3D_frame *frm);
    // The base's: the original's jumps there, a copy the linker folded
    // FUNCTION: GAME 0x443860 FOLDED
    virtual void DuplicateFrom(C_actor *act)
    {
        C_PhThing::DuplicateFrom(act);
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
    // N's number: its copy follows the file's end, as /YX's deferred copies do
    // FUNCTION: GAME 0x432870
    virtual int GetMaterialID(I3D_frame *frm)
    {
        return material_id;
    }
    // The model's file name (PS2 name), which CreateActor gives the pieces
    void SetModelFileName(char *name);
    // Of the game's temporary actors, the crash object farthest from the camera gets flag 0x8000 at its 0x38c (PS2
    // name): C_game::Tick calls it while there are more than 20
    static void DestroyOuterMostCrashObject();

    uint flags;                         // 0x38c, CRASHF_*
    // 0x390, X's number: the hits take their power off it, below 0 the object breaks in AI (the name is ours)
    float health;
    // 0x394, M's number, 10 from the constructor: CreateActor gives the pieces' boxes their weight from it and
    // divides their speed by it (the name is ours)
    float piece_weight;
    // 0x398, how many models AI has made the pieces of: its number ends their file's name (the name is ours)
    uchar crash_number;
    char *model_name;                   // 0x39c, SetModelFileName's, without the number and the extension
    // 0x3a0 and 0x3ac, what the last hit gives CreateCrashActors as its direction and position: Collision's v2 and its
    // opposite, Hit's v1 and v2 - v1 (the names are ours)
    S_vector crash_dir;
    S_vector crash_pos;
    float power;                        // 0x3b8, the last hit's: Collision's v2's length, Hit's f (the name is ours)
    uchar particle;                     // 0x3bc, L's number: the effects' particle AI starts
    uchar material_id;                  // 0x3bd, N's number, which GetMaterialID returns (the name is ours)
    // 0x3be, true from Init; Z clears it: the thing then isn't moved by the physics (the name is ours)
    bool has_physics;

    // How many there are in the game (PS2 name): GameInit (0x432460) counts it up, GameDone (0x432470) down, as PS2's,
    // and C_game::Init clears it
    static int count;
};

// The crash actors of a model, broken off at pos along dir with the power (PS2 name; the parameters' names are ours,
// the last five's meaning isn't known), which C_game::DestroyControlSignal calls with the model's file name
bool CreateCrashActors(I3D_frame *frm, S_vector &pos, S_vector &dir, float power, char *name, bool unknown1,
    uchar unknown2, int unknown3, bool unknown4, bool unknown5);
// The crash model a shot breaks off the frame (PS2 name; the parameters' names are ours): at pos along dir, with
// the shot's power
bool CreateCrashModel(I3D_frame *frm, S_vector &pos, S_vector &dir, float power);

// SYNTHETIC: GAME 0x431bb0
// C_crash_obj::`scalar deleting destructor'
