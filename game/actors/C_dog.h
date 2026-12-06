#pragma once

#include "actors/C_actor.h"
#include "actors/C_animations.h"
#include "ai/jp_ai_main.h"
#include "tools.h"

class C_web_node;
class ai_path;
struct tDynamicCollObject;

// The animations' numbers (C_dog::anim and next_anim, SetAnim's switch; the names are ours, after the files SetAnim
// starts for them, "D<name>.I3D")
#define DOGANIM_BREATH 0                // "Dbreath.i3d"
#define DOGANIM_WALK 1                  // "Dwalk.i3d"
#define DOGANIM_RUN 2                   // "Drun.i3d"
#define DOGANIM_SIT 3                   // "Dsit.i3d"
#define DOGANIM_STAND 4                 // "Dstand.i3d"
#define DOGANIM_HIT 5                   // "Dhit.I3D"
#define DOGANIM_DEATH 6                 // "Ddeath.I3D"
#define DOGANIM_SITTING 7               // "Dsitting.i3d"
#define DOGANIM_BARK1 8                 // "Dbark1.i3d"
#define DOGANIM_TURN_L 9                // "DturnL.I3D"
#define DOGANIM_TURN_R 10               // "DturnR.I3D"
#define DOGANIM_ATTACK 11               // "Datack.I3D"
#define DOGANIM_DRB 12                  // "Ddrb.I3D"

// SaveData's version byte (the name is ours)
#define DOG_DATA_VERSION 1

// SaveGameSave's version byte (S_dog_savegame::version; the name is ours)
#define DOG_SAVEGAME_VERSION 6

// The sounds a dog has (C_dog::sounds, sound_ids; the name is ours)
#define DOG_NUM_SOUNDS 5

// The dog's part of a saved game, after C_actor's (SaveGameSave's; the name is ours), 0x64 bytes: PS2's is bigger. The
// names are the members' they come from, which the original's order of fields shows. The nodes are indices into the
// web's nodes, -1 for none.
struct S_dog_savegame
{
    uchar version;                      // 0x0, 6
    S_vector pos;                       // 0x4, C_actor::pos
    S_vector dir;                       // 0x10, C_actor::dir
    S_vector goal;                      // 0x1c
    S_vector ground_normal;             // 0x28
    float energy;                       // 0x34
    uint anim;                          // 0x38, loaded into next_anim
    float anim_time;                    // 0x3c, how far the active animation is, 0 to 1 (SetAnim's start)
    int state;                          // 0x40
    uchar blood_drops;                  // 0x44
    bool anim_once;                     // 0x45
    bool anim_use_track;                // 0x46
    bool unknown_e7;                    // 0x47
    bool unknown_30f;                   // 0x48
    uint enemy_period;                  // 0x4c, enemy_timer's
    uint enemy_time;                    // 0x50
    uint ground_time;                   // 0x54, ground_timer's time
    uint blood_time;                    // 0x58, blood_timer's time
    int node;                           // 0x5c
    int last_node;                      // 0x60
};

// The dogs (PS2 C_dog, C_dog.cpp), 0x310 bytes (PS2's 0x350; C_mission::CreateActor's new pushes 0x310), in PS2's
// order. C_mission::CreateActor creates it for ACTOR_DOG. Members without a name are placeholders by their offset;
// the names are ours.
// VTABLE: GAME 0x623a70
class C_dog : public C_actor
{
public:
    // The dogs' states (C_dog::state, PS2's C_dog::E_state; the names are placeholders, by value). ChooseAction sets
    // one and its animation: the numbers 0 to 0x10 it knows (its jump table), AI's 0 to 0x11
    enum E_state
    {
        DOG_STATE_0,                        // ChooseNextCheckPoint(false), DOGANIM_RUN
        DOG_STATE_1,                        // ChooseNextCheckPoint(false), DOGANIM_WALK
        DOG_STATE_2,                        // DOGANIM_BARK1, once
        DOG_STATE_3,                        // DOGANIM_SIT, once
        DOG_STATE_4,                        // nothing but the state
        DOG_STATE_5,                        // picks the nearest web node, then a state 0 or 1 at random
        DOG_STATE_6,                        // DOGANIM_BREATH
        DOG_STATE_7,                        // nothing but the state
        DOG_STATE_8,                        // nothing but the state
        DOG_STATE_9,                        // DOGANIM_BREATH, a timer of 1000 to 1999 ms (timer_22c)
        DOG_STATE_10,                       // takes the enemy's place as the goal (UpdatePath), DOGANIM_BREATH
        DOG_STATE_11,                       // nothing but the state
        DOG_STATE_12,                       // DOGANIM_BREATH, timer_2ec of 300 ms
        DOG_STATE_13,                       // DOGANIM_STAND, once
        DOG_STATE_14,                       // stops the sounds, DOGANIM_HIT
        DOG_STATE_15,                       // stops the sounds, DOGANIM_DEATH, once and on the track, blood
        DOG_STATE_16,                       // "Dbark3.I3D" at random: DOGANIM_SITTING, else DOG_STATE_17's
        DOG_STATE_17                        // DOGANIM_DRB
    };

    C_dog();
    virtual ~C_dog();
    // The vtable's other overrides (the slots' names are C_actor's)
    virtual void AI(uint time);
    virtual void Update(uint time);
    virtual bool Init(I3D_frame *frm);
    virtual bool SaveData(C_chunk *chunk);
    virtual bool LoadData(C_chunk *chunk);
    virtual void DuplicateFrom(C_actor *act);
    virtual int SaveGameGetSize();
    virtual bool SaveGameSave(void **buf);
    virtual bool SaveGameLoad(void **buf);
    virtual void GameInit();
    virtual void GameDone();
    virtual void Death();
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);
    virtual void cbCollTester(tDynamicCollObject *obj);

    // PS2 names, in PS2's order (the types PS2's but where noted; PS2's ChangeSceneInit and ChangeSceneDone aren't on
    // the PC)
    // The dogs' animations' tracks
    static void LoadTCK();
    // The head the dog's hit takes off (the model "hlavapsa" made again at the dog's "f" frame, which is scaled away,
    // and thrown along the hit's direction as a dropped weapon)
    void LoseHead(const S_vector &hit_dir);
    // The path to the goal: what its state is (the PC's result is the path's state, 0 to 3, 2 for none)
    int SolvePath(uint time);
    // The walk or the run along the path, by the PC's by-value vector (PS2's takes a reference: ret 0x10 here), and the
    // turn to a direction; true once it is done
    bool AI_walk_run(uint time, S_vector v);
    bool AI_turn(uint time, S_vector v);
    // Sets the state and the animation it starts; where random is not 0 the state is a random number below it
    void ChooseAction(E_state state, uchar random);
    // Starts next_anim where it isn't anim yet, from the start of its time
    void SetAnim(float start);
    // Moves the dog by the vector where the way is free (a sphere test): false where it isn't
    bool TestCollision(S_vector &move);
    // Chooses the node after the current one, other than the last one and not a blocked way; where none is found,
    // goes back (swaps node and last_node)
    void ChooseNextCheckPoint(bool second);
    // Whether the way from the current node to the node is blocked
    bool IsBlocked(uint node);
    // Puts the dog on the ground under it (a vertical line test)
    void ground(uint time);
    // The blood footprints, by the notes of the animations (the note's number)
    void BloodStep(uint note);
    void InitSounds();
    void InitSound(uint i);
    void ReleaseSounds();
    I3D_sound *GetSound(uint i);
    void StopSound(uint i);
    // The dog gives up the attack and goes back to its way
    void ReturnFromAttackAI();
    // Looks for the player (the dog's enemy), true where the dog has taken him up
    bool TestEnemy();
    // A new way to the goal, without the blocked ways (PS2 names): false for no path
    bool UnblockPath();
    bool UpdatePath(const S_vector &goal);

    float walk_speed;                   // 0x70, 1.0 from the constructor (AI_walk_run's limit in DOG_STATE_1)
    float run_speed;                    // 0x74, 5.5 (the limit otherwise)
    float acceleration;                 // 0x78, 4.0
    float max_energy;                   // 0x7c, 100.0, GameInit's energy
    float damage;                       // 0x80, 40.0, the bite's (AI passes it to Hit)
    float attack_range;                 // 0x84, 20.0, TestEnemy's distance
    bool unknown_88;                    // 0x88, true (copied to unknown_30f by GameInit)
    bool unknown_89;                    // 0x89, false (BloodStep's, cbCollTester sets it)
    // SaveData and LoadData write and read these (0x70 to 0x88): 0x70, 0x74, 0x78, 0x7c, the sounds, 0x80, 0x84, 0x88
    int sound_ids[DOG_NUM_SOUNDS];      // 0x8c, the sound table's: 0x7f, 0x7f, 0x7e, 0x81, 0x80 from the constructor
    I3D_sound *sounds[DOG_NUM_SOUNDS];  // 0xa0, InitSound's
    E_state state;                      // 0xb4, DOG_STATE_*, 0xc from the constructor
    S_vector move_dir;                  // 0xb8, the dog's direction (AI_turn turns it, Update takes it to the frame)
    uchar unknown_c4[0xc];              // 0xc4
    float energy;                       // 0xd0, max_energy from GameInit
    float speed;                        // 0xd4, AI_walk_run's
    int unknown_d8;                     // 0xd8
    uint anim;                          // 0xdc, the animation SetAnim started (DOGANIM_*)
    uint next_anim;                     // 0xe0, the one ChooseAction chose
    bool anim_once;                     // 0xe4, SetAnim's once
    bool anim_use_track;                // 0xe5, SetAnim's use_track
    bool unknown_e6;                    // 0xe6, true from GameInit
    // 0xe7, false from GameInit: AI starts the extended animation once, then waits for its time
    bool unknown_e7;
    C_animations_machine_de_luxe anim_machine;  // 0xe8
    // 0x210, the extended animation: ChooseAction's "Dbark3.I3D", which AI plays with SetExtendedAnim and releases at
    // its end
    I3D_animation_set *ext_anim;
    S_timer anim_timer;                 // 0x214, ChooseAction's: the extended animation's length, which AI waits for
    S_timer timer_21c;                  // 0x21c, the constructor's only
    S_timer blood_timer;                // 0x224, Update's, 2000 ms from the constructor: the wounded dog bleeds
    // 0x22c, ChooseAction sets it in DOG_STATE_9 (1000 to 1999 ms), AI waits for it before DOG_STATE_6
    S_timer timer_22c;
    // 0x234, the dog's own collisions, which its tests leave out (jp_ai_checkpoints.cpp's DynSetNextCollOwnerMult)
    tDynamicCollObject *colls[2];
    S_vector goal;                      // 0x23c, where the dog heads (UpdatePath's)
    S_vector ground_normal;             // 0x248, ground's
    S_matrix inv_matrix;                // 0x254, the inverse of the frame's world matrix, the collisions'
    S_matrix matrix;                    // 0x294, a copy of the frame's world matrix (Update)
    C_web_node *node;                   // 0x2d4, the node the dog is at
    C_web_node *last_node;              // 0x2d8, the one before
    S_timer ground_timer;               // 0x2dc, ground's
    S_timer enemy_timer;                // 0x2e4, TestEnemy's, 1000 ms from the constructor, 2000 ms after a test
    S_timer timer_2ec;                  // 0x2ec, ChooseAction's DOG_STATE_12
    C_actor *enemy;                     // 0x2f4, the player's, while the dog attacks him
    ai_path *path;                      // 0x2f8, the way to the goal, which GetOptimalPath allocates (UpdatePath)
    std::vector<blocked_con> blocked_cons;  // 0x2fc, the ways the path leaves out (ai_wayfind::SetBlockedCons)
    // 0x30c, the blood the dog has left of a wound: Update and Hit count it up and add blood below 10; 10 from the
    // constructor, 0 from GameInit (saved; the name is ours)
    uchar blood_drops;
    // 0x30d and 0x30e, the bloody paw prints: how many cbCollTester gives the dog stepping in blood (10), and how many
    // are left, which BloodStep counts down and fades the prints by (the names are ours)
    uchar track_steps_max;
    uchar track_steps;
    bool unknown_30f;                   // 0x30f, GameInit copies unknown_88 (Update tests it: TestEnemy runs only then)
};

// SYNTHETIC: GAME 0x434230
// C_dog::`scalar deleting destructor'

// The dog's animations' notes (PS2 name; the frame's callback GameInit sets on "notify"): the steps' sound and the
// bark's. Returns 0.
uint __stdcall dog_notify_callback(I3D_frame *frm, LS3D_CALLBACK_MESSAGE message, uint param1, uint param2);
