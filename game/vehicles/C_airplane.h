#pragma once

#include "actors/C_actor.h"

class C_web_node;
class I3D_sound;
struct tDynamicCollObject;

// C_airplane::state (the names are ours): Start with no speed puts the plane in AIRPLANE_STATE_STANDING (the engines
// idle, the propellers still), Start with a speed and Start2 in AIRPLANE_STATE_FLYING; AI does nothing in NONE, where
// NextNode puts a plane that has no node left to go to and the plane ends
#define AIRPLANE_STATE_NONE 0
#define AIRPLANE_STATE_STANDING 1
#define AIRPLANE_STATE_FLYING 2

// The version of the airplane's data SaveData writes (a byte, which LoadData reads and doesn't test; the name is ours)
#define AIRPLANE_DATA_VERSION 1

// The version of the airplane's saved games (S_airplane_savegame::version; the name is ours)
#define AIRPLANE_SAVEGAME_VERSION 2

// The engines' sounds (E_AIRPLANE_SOUND) and the collision parts (the frames "Dummy01" to "Dummy04"; the names are ours)
#define AIRPLANE_SOUNDS 3
#define AIRPLANE_PARTS 4

// The airplane's part of a saved game, after C_actor's (the name is ours), 0x7c bytes (SaveGameGetSize's 124): what
// SaveGameSave writes. The nodes are saved as their indices in the web's array
struct S_airplane_savegame
{
    uchar version;                      // 0x0, AIRPLANE_SAVEGAME_VERSION
    int state;                          // 0x4
    S_vector pos;                       // 0x8
    float speed;                        // 0x14
    float turn_progress;                // 0x18
    S_quat rot;                         // 0x1c
    S_quat rot_init;                    // 0x2c, the class's (the name is a guess)
    uchar unknown_3c[0x20];             // 0x3c, not written (PS2's SaveGameSave writes nothing there either)
    int node;                           // 0x5c, index into the web's nodes
    int prev_node;                      // 0x60
    float propeller_angle;              // 0x64
    float propeller_turn;               // 0x68
    bool show_on_vrt;                   // 0x6c
    bool show_vrt;                      // 0x6d
    float engine_energy_left;           // 0x70
    float engine_energy_right;          // 0x74
    int sound_new;                      // 0x78
};

// The airplanes (PS2 C_airplane, C_airplane.cpp), 0x3f0 bytes (PS2's 0x400). They follow the mission's path web from
// node to node (NextNode, AI_fly), turn their propellers (Vrtule: the frames "vrt<n>" when still, "on_vrt<n>" when
// running), play the engines' sounds (sound ids 0x82 to 0x84) and smoke from an engine that is hit. The constructor,
// which C_mission::CreateActor calls for ACTOR_AIRPLANE. The member names are ours, from what the code does.
// VTABLE: GAME 0x623318
class C_airplane : public C_actor
{
public:
    // The engines' sounds (PS2 name, which GameInit, Start, Start2 and AI call PlaySound with; the names are guesses,
    // after what the plane is doing when each is played): sound_ids[n] is the id of sound n
    enum E_AIRPLANE_SOUND
    {
        AIRPLANE_SOUND_IDLE,
        AIRPLANE_SOUND_TAKEOFF,
        AIRPLANE_SOUND_FLIGHT
    };

    C_airplane();
    virtual ~C_airplane();
    // The vtable's other overrides (the slots' names are C_actor's)
    virtual void AI(uint time);
    virtual void Update(uint time);
    virtual void NetDirect(uint time);
    virtual bool Init(I3D_frame *frm);
    virtual bool SaveData(C_chunk *chunk);
    virtual bool LoadData(C_chunk *chunk);
    virtual void DuplicateFrom(C_actor *act);
    virtual int SaveGameGetSize();
    virtual bool SaveGameSave(void **buf);
    virtual bool SaveGameLoad(void **buf);
    virtual void GameInit();
    virtual void GameDone();
    virtual void ChangeState();
    // PS2 overrides it (an empty function, 8 bytes); the PC's slot is C_actor's folded empty function, so the
    // out-of-line empty copy is the one the linker keeps (as NetDirect's)
    virtual void Death();
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);
    virtual int GetMaterialID(I3D_frame *frm);

    // Takes off (PS2 name): the scripts' AIRPLANE_START gives the speed in m/s and the id of the node the plane
    // starts at (C_web_path::FindNodeID's); a speed of 0 or less leaves the plane standing
    void Start(uint node_id, float new_speed);
    // PS2 name, the scripts' AIRPLANE_START2: puts a plane that isn't flying into flight
    void Start2();
    // PS2 name; the scripts' AIRPLANE_ISDESTROYED
    bool IsDestroyed();
    // Shows the damage on the HUD's bar or hides it (PS2 name); the scripts' AIRPLANESHOWDAMAGE
    void ShowDamageIndicator(bool show);

    // PS2 names, in the PC's order (the file's): the next node of the path (the node after the one the plane goes to,
    // taken from its connections; none ends the plane), the flight towards it (the turn, the speed, the
    // collision objects' placing), the propellers' frames (set on or off by which kind is shown, turned each tick), the
    // smoke of the damaged engines, the three engine positions and the sounds
    void NextNode();
    void AI_fly(uint time);
    void Vrtule(uint time);
    void InitVrtule();
    void UpdateParticles();
    // The engines' positions in the world (PS2 name, the parameters' names are ours): the two engines, at -2.9 and +2.9
    // on the side axis; the third, a point (0, 0.7, 7.5) ahead of and above the plane in its frame, isn't used by any
    // caller (GameInit passes a dummy)
    void GetEnginesPos(S_vector &engine_left, S_vector &engine_right, S_vector &nose);
    // The same without the rotation (PC only, the name is ours): where UpdateParticles gets the positions of the smoke
    // it links to the plane's frame (UpdateParticles calls it, PS2's calls GetEnginesPos). It doesn't use this
    void GetEnginesPosLocal(S_vector &engine_left, S_vector &engine_right, S_vector &nose);
    void InitSounds();
    void ReleaseSounds();
    // Plays sound n of the three, stopping the one playing (which fades out as the new one fades in; PS2 name)
    void PlaySound(E_AIRPLANE_SOUND sound);
    void TickSounds(uint time);

private:
    float acceleration;                 // 0x70, 5.0 (the name is a guess): AI_fly's speed gain in m/s per second
    float max_speed;                    // 0x74, 25.0 (the name is a guess): the speed the engines' pitch follows
    float start_speed;                  // 0x78, 0.0: the speed GameInit starts with
    float propeller_speed;              // 0x7c, 5.0 (the name is a guess): the speed from which the running propellers show
    float taxi_speed;                   // 0x80, 9.0 (the name is a guess): the speed AI_fly stands up to
    float turn_factor;                  // 0x84, 1.0, saved: NextNode scales the turn by it (the name is a guess)
    float pitch_min;                    // 0x88, 0.8 (the name is a guess): the engines' frequency at a standstill
    float pitch_max;                    // 0x8c, 1.5 (the name is a guess): the engines' frequency at max_speed
    int sound_ids[AIRPLANE_SOUNDS];                   // 0x90, 0x82 to 0x84: the sounds of E_AIRPLANE_SOUND, C_sound_table's ids
    float propeller_turn_start;         // 0x9c, 0.01 (the name is a guess)
    float propeller_turn_max;           // 0xa0, 0.1 (the name is a guess)
    float propeller_turn_accel;         // 0xa4, 0.015 (the name is a guess)
    float max_energy;                   // 0xa8, 400.0: what each engine's energy starts at (the name is a guess)
    int particle_damaged;               // 0xac, 9: UpdateParticles' particle for an engine below half its energy
    int particle_destroyed;             // 0xb0, 6: and for an engine with none left
    int state;                          // 0xb4, AIRPLANE_STATE_*
    float speed;                        // 0xb8, Start's, in m/s
    float turn_progress;                // 0xbc, 0 from NextNode: the part of the turn to the next node done (Slerp's t)
    // The five rotations (the names are guesses but for rot, which AI_fly gives the frame): GameInit makes rot_pitch
    // of the frame's direction and sets the others from the frame's; rot and rot_init are saved. NextNode multiplies
    // rot_pitch (a turn about the side axis, the nose's pitch) into rot_to; nothing but the save reads rot_init, PS2
    // neither: the rotation at the game's start (the name is a guess)
    S_quat rot_pitch;                   // 0xc0
    S_quat rot;                         // 0xd0, the current
    S_quat rot_init;                    // 0xe0
    S_quat rot_from;                    // 0xf0, the turn's start
    S_quat rot_to;                      // 0x100, and its end
    C_web_node *node;                   // 0x110, the node the plane goes to (saved as its index)
    C_web_node *prev_node;              // 0x114, the one before it, NULL from GameInit and Start
    // The propellers' frames: vrt<n> from 1 on (the blades, shown standing) and on_vrt<n> (the blurred ones), the
    // frames of the actor's frame that GameInit finds
    std::vector<I3D_frame *> vrt;       // 0x118
    std::vector<I3D_frame *> on_vrt;    // 0x128
    float propeller_angle;              // 0x138, in radians (Vrtule wraps it at 2 * PI): saved
    float propeller_turn;               // 0x13c, the propellers' speed, propeller_turn_start from GameInit: saved
    S_vector propeller_axis;            // 0x140, Vrtule's SetDir takes it and the angle
    I3D_sound *sounds[AIRPLANE_SOUNDS];               // 0x14c, made by InitSounds, linked to the actor's frame
    int sound_old;                      // 0x158, the sound fading out, -1 for none
    int sound_new;                      // 0x15c, the sound playing, -1 for none (saved)
    float sound_old_volume;             // 0x160, the fading one's, down from 1
    float sound_new_volume;             // 0x164, the new one's, up to 1
    bool show_on_vrt;                   // 0x168, the running propellers are on (saved)
    bool show_vrt;                      // 0x169, the standing ones are
    bool show_damage;                   // 0x16a, ShowDamageIndicator's
    // The collision objects: two for the body (tDynamicCollObject::type 0x42, placed by GetEnginesPos) and one for
    // each of the frames "Dummy01" to "Dummy04" (type 0x40, their matrices at part_matrix and part_inv)
    tDynamicCollObject *coll_engine_left;   // 0x16c, GetEnginesPos's first engine, radius 0.9
    tDynamicCollObject *coll_engine_right;  // 0x170, the second
    tDynamicCollObject *coll_parts[AIRPLANE_PARTS];  // 0x174
    S_matrix inv_matrix;                // 0x184, the inverse of the frame's world matrix when GameInit took it
    int start_node_id;                  // 0x1c4, Start's node id (0x29a from the constructor): AI stops a standing plane at the one after
    float engine_energy_left;           // 0x1c8, GetEnginesPos's first engine, at -2.9 on the side axis (+x is right)
    float engine_energy_right;          // 0x1cc, the second
    int smoke_particle_left;            // 0x1d0, the engine's smoke (C_effects' particle), -1 for none
    int smoke_particle_right;           // 0x1d4
    int smoke_state_left;               // 0x1d8, which particle it is: 0 none, AIRPLANE_SMOKE_DAMAGED or _DESTROYED
    int smoke_state_right;              // 0x1dc
    I3D_frame *part_frames[AIRPLANE_PARTS];          // 0x1e0, the frames "Dummy01" to "Dummy04", NULL where there is none
    S_matrix part_matrix[AIRPLANE_PARTS];            // 0x1f0, their world matrices, scaled by the frames' own scale
    S_matrix part_inv[AIRPLANE_PARTS];               // 0x2f0, and the inverses (the collision objects point at both)
};

// What smoke_state_left and smoke_state_right say (the names are ours, after the particles UpdateParticles creates)
#define AIRPLANE_SMOKE_NONE 0
#define AIRPLANE_SMOKE_DAMAGED 1
#define AIRPLANE_SMOKE_DESTROYED 2

// The sound ids (C_sound_table's) of the three sounds and the particles (C_effects') of the damaged and the destroyed
// engine's smoke, which the constructor starts the settings with (the names are ours)
#define AIRPLANE_SNDID_IDLE 0x82
#define AIRPLANE_SNDID_TAKEOFF 0x83
#define AIRPLANE_SNDID_FLIGHT 0x84
#define AIRPLANE_PARTICLE_DAMAGED 9
#define AIRPLANE_PARTICLE_DESTROYED 6

// SYNTHETIC: GAME 0x409500
// C_airplane::`scalar deleting destructor'

// The quaternions' product, out of line where NextNode's and AI_fly's budget left it (I3d_math.h)
// LIBRARY: GAME 0x40c530
// ??DS_quat@@QBE?AU0@ABU0@@Z
