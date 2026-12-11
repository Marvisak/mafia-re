#pragma once

#include "actors/C_actor.h"
#include "actors/C_animations.h"
#include "tools.h"

class C_car;
class C_web_node;
class I3D_model;
class I3D_sound;
struct tDynamicCollObject;

// C_pumper::CanPump's results (the names are ours): 1 the car can be refuelled, 2 the attendant is busy (the action
// button does nothing)
#define PUMPER_CAN_PUMP 1
#define PUMPER_BUSY 2

// C_pumper::state (the names are ours, by what ChooseNextAction does in them). The service: Start's START, the
// player's words (PLAYER_TALK), the walk to the pump (WALK), AT_PUMP, PUMP, TURN, TALK_PREPARE, the attendant's words
// (TALK), the player's answer (PLAYER_REPLY) and the walk back; between cars IDLE and the idle animations, NUDA_* and
// SMOKE_*. IsPumping is true for WALK and TURN to AT_PUMP; collisions and hits put the attendant in PUMPER_STATE_PANIC
// (PumperPanic), which IsInPanic tests and AI ends.
#define PUMPER_STATE_WALK 0                     // AI_walk to the next node
#define PUMPER_STATE_IDLE 1
#define PUMPER_STATE_TURN 2                     // "turn1.I3D" after the pumping
#define PUMPER_STATE_UNKNOWN_3 3                // nothing sets it
#define PUMPER_STATE_TALK_PREPARE 4
#define PUMPER_STATE_PUMP 5                     // ANIM_PUMPAR
#define PUMPER_STATE_TALK 6                     // dabing_id
#define PUMPER_STATE_START 7                    // Start's
#define PUMPER_STATE_PLAYER_TALK 8              // PUMPER_SPEECH_PLAYER_START
#define PUMPER_STATE_PLAYER_REPLY 9             // PUMPER_SPEECH_PLAYER_END
#define PUMPER_STATE_AT_PUMP 0xa
#define PUMPER_STATE_NUDA_PLAY 0xb              // "Nuda01.I3D" to "Nuda03.I3D"
#define PUMPER_STATE_NUDA_WAIT 0xc              // "NudaStativ.I3D", repeats times
#define PUMPER_STATE_SMOKE_LOOP 0xd             // "KurakLoop.I3D"
#define PUMPER_STATE_SMOKE_PUFF 0xe             // "KurakPotahnuti.I3D"
#define PUMPER_STATE_SMOKE_LIGHT 0xf            // "KurakZapaleni.I3D"
#define PUMPER_STATE_SMOKE_TOSS 0x10            // "KurakZahozeni.I3D"
#define PUMPER_STATE_PANIC 0x11

// The attendant's own animations (PS2's E_anim_pumper_spec, GetSpecAnimName's names): the ids from 0x10000 on, past
// _anim_info_'s indices (the names are ours, after the files)
#define PUMPER_ANIM_NUDA01 0x10000              // "Nuda01.I3D"
#define PUMPER_ANIM_NUDA02 0x10001              // "Nuda02.I3D"
#define PUMPER_ANIM_NUDA03 0x10002              // "Nuda03.I3D"
#define PUMPER_ANIM_NUDA_STATIV 0x10003         // "NudaStativ.I3D"
#define PUMPER_ANIM_KURAK_ZAPALENI 0x10004      // "KurakZapaleni.I3D"
#define PUMPER_ANIM_KURAK_ZAHOZENI 0x10005      // "KurakZahozeni.I3D"
#define PUMPER_ANIM_KURAK_POTAHNUTI 0x10006     // "KurakPotahnuti.I3D"
#define PUMPER_ANIM_KURAK_LOOP 0x10007          // "KurakLoop.I3D"
#define PUMPER_ANIM_TURN1 0x10008               // "turn1.I3D"

// The speeches (DabingSpeak's ids; the names are ours): the attendant's when Start takes a car, the player's answer
// (ChooseNextAction's PUMPER_STATE_START) and the player's words when the attendant is done (PUMPER_STATE_TALK); the
// attendant's own when he is done is dabing_id
#define PUMPER_SPEECH_SERVE 28940023
#define PUMPER_SPEECH_PLAYER_START 14940003
#define PUMPER_SPEECH_PLAYER_END 9990501

// The notes of the attendant's animations (pumper_notify_callback's param1; the names are ours, by their use)
#define PUMPER_NOTE_STEP_R 1                    // the steps' sound, as C_human's NOTE_STEP_R and NOTE_STEP_L
#define PUMPER_NOTE_STEP_L 2
// StartPumpFuel and EndPumpFuel: GameInit takes the pumping's time (pump_time) from their times in ANIM_PUMPAR
#define PUMPER_NOTE_START_FUEL 0x2a
#define PUMPER_NOTE_END_FUEL 0x2b
#define PUMPER_NOTE_SOUND_1 0x2e                // PlaySound(1, true)
#define PUMPER_NOTE_SOUND_5 0x2f                // PlaySound(5, true)
#define PUMPER_NOTE_SOUND_2 0x30                // PlaySound(2, true)
#define PUMPER_NOTE_SOUND_4 0x31                // PlaySound(4, true)
#define PUMPER_NOTE_CIGARO_BOX_ON 0x3c          // the cigarettes' models on and off (the names are guesses)
#define PUMPER_NOTE_CIGARO_ON 0x3d
#define PUMPER_NOTE_SMOKE 0x3e                  // the cigarettes' smoke, which the particles' timer ends after a second
#define PUMPER_NOTE_CIGARO_BOX_OFF 0x3f
#define PUMPER_NOTE_CIGARO_OFF 0x40             // and the smoke of the first cigarette
#define PUMPER_NOTE_BREATH 0x41                 // the breath at the neck, which the timer ends after 6.5 seconds
#define PUMPER_NOTE_CIGARO_BOX_TO_X 0x42        // one model off, the other on
#define PUMPER_NOTE_X_TO_CIGARO_BOX 0x43
#define PUMPER_NOTE_CIGARO_TO_X 0x44
#define PUMPER_NOTE_X_TO_CIGARO 0x45

// The particles' effects of the notes (the names are ours)
#define PUMPER_PARTICLE_CIGARO 0x18
#define PUMPER_PARTICLE_BREATH 0x19
#define PUMPER_PARTICLE_XCIGARO 0x27

// The attendant's sounds (sounds[], the names are ours, by their use): the sound table's numbers from
// PUMPER_SOUND_FIRST on, but the first's PUMPER_SOUND_FIRST_ID; PlaySound's numbers
#define PUMPER_SOUND_FIRST 0x78
#define PUMPER_SOUND_FIRST_ID 30
#define PUMPER_SOUND_FUEL 3                     // StartPumpFuel's loop, EndPumpFuel's end
#define PUMPER_NUM_SOUNDS 6

// CanPump's limits and texts (the names are ours)
#define PUMPER_FUEL_RANGE 6.0f
#define PUMPER_CAR_RANGE 4.0f
#define PUMPER_CAR_SPEED 0.1001f
#define PUMPER_CAR_ANGLE (PI / 4)
#define PUMPER_TEXT_POLICE 0x325
#define PUMPER_TEXT_PARK 0x324

// The version of the data SaveData writes (a byte, which LoadData reads and doesn't test; the name is ours)
#define PUMPER_DATA_VERSION 1

// The version of the attendant's saved games (S_pumper_savegame::version; the name is ours)
#define PUMPER_SAVEGAME_VERSION 5

// The attendant's part of a saved game, after C_actor's (the name is ours), 0x60 bytes: SaveGameSave's
struct S_pumper_savegame
{
    uchar version;                      // 0x0, PUMPER_SAVEGAME_VERSION
    float unknown_cc;                   // 0x4, C_pumper::unknown_cc
    int state;                          // 0x8
    S_vector pos;                       // 0xc
    S_vector dir;                       // 0x18
    uint next_anim;                     // 0x24 (anim is started again from it by SetAnim)
    bool anim_once;                     // 0x28
    bool anim_use_track;                // 0x29
    float anim_time;                    // 0x2c, how far the active animation is, 0 to 1 (SetAnim's start)
    int model_anim_time;                // 0x30, the model's animation 0 time
    int node;                           // 0x34, index into the web's nodes, -1 for none
    int last_node;                      // 0x38
    int unknown_214;                    // 0x3c, a node's index too
    int car;                            // 0x40, the car's C_actor::number, -1 for none
    int pump_time;                      // 0x44, saved, not loaded
    float fuel_rate;                    // 0x48
    bool pumping;                       // 0x4c
    uint timer_period;                  // 0x50, wait_timer's
    uint timer_time;                    // 0x54
    uchar repeats;                      // 0x58
    bool cigaro_on;                     // 0x59, the cigarettes' models' FRMFLAGS_ON
    bool cigaro_box_on;                 // 0x5a
    bool xcigaro_on;                    // 0x5b
    bool xcigaro_box_on;                // 0x5c
};

// The petrol pump attendants (PS2 C_pumper, C_pumper.cpp), 0x2ac bytes (PS2's 0x2e0), in PS2's order. Members
// without a name are placeholders by their offset.
// VTABLE: GAME 0x624990
class C_pumper : public C_actor
{
public:
    C_pumper();
    virtual ~C_pumper();
    // The vtable's overrides (the slots' names are C_actor's)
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
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);

    // PS2 names, in PS2's order (the parameters' and results' types PS2's, but where noted)
    // Walks to the next node, turns to the direction (the PC's AI_turn takes 0x10 bytes of parameters, PS2's a time
    // and a vector's reference)
    void AI_walk(uint time);
    bool AI_turn(uint time, S_vector target);
    // Puts the attendant onto the ground under it
    void ground();
    // Starts next_anim where it isn't anim yet, from the start of its time
    void SetAnim(float start);
    void ChooseNextAction();
    // The next node of the web from node, other than last_node, of those with WEBF_WALK_AREA: NULL for none
    void NextNode();
    // The attendant refuels the car
    bool Start(C_car *car);
    // Whether the attendant can serve the car, PUMPER_*
    int CanPump(C_car *car);
    // The fuel's sound on and off; EndPumpFuel fills the car's tank and takes 500 from the score
    void StartPumpFuel();
    void EndPumpFuel();
    // The sounds: each from the mission's kept ones or made of the sound table's sound_ids[i], linked to the frame;
    // ReleaseSounds gives them back to the mission
    void InitSounds();
    void InitSound(uint i);
    void ReleaseSounds();
    // The name of one of the attendant's own animations, PUMPER_ANIM_*: NULL for another id (PS2's parameter is an
    // E_anim_pumper_spec)
    const char *GetSpecAnimName(uint id);
    // The collisions and hits frighten the attendant, who becomes a panicking pedestrian: the result, NULL for none,
    // is the frame Collision and Hit pass on to the game's don_ocas
    I3D_frame *PumperPanic();
    // Turns the sound on or off
    void PlaySound(uint i, bool on);
    // Takes both collisions out of the game and deletes them
    void ReleaseColls();
    bool IsPumping();
    bool IsInPanic();
    // Whether the mission's attendant of the id can pump (the script's PUMPER_CANWORK): 1 or 0, -1 without one
    static int ScriptCanPump(uint id);

private:
    float walk_speed;                   // 0x70, metres a second (AI_walk), 2.0 from the constructor
    float unknown_74;                   // 0x74, 0.5 from the constructor, nothing reads it
    // 0x78 and 0x7c, the ids (C_web_node::id) of two of the web's nodes, SaveData's: home_node_id (666 from the
    // constructor) where the attendant waits, gives the car back and goes back to after a panic (AI), pump_node_id
    // (667) the pump's, where he walks to refuel (ChooseNextAction)
    int home_node_id;
    int pump_node_id;
    int id;                             // 0x80, the script's (ScriptCanPump's), GameInit's frames' "%i"
    int dabing_id;                      // 0x84, his words when he is done (DabingSpeak's), 301004 from the constructor
    int sound_ids[PUMPER_NUM_SOUNDS];   // 0x88, the sound table's, InitSound's
    // 0xa0 to 0xa8, C_effects' particles of the notes (PUMPER_PARTICLE_*), -1 for none
    int cigaro_particle;
    int breath_particle;
    int xcigaro_particle;
    S_timer particle_timer;             // 0xac, ends the particles (pumper_notify_callback, Update)
    I3D_sound *sounds[PUMPER_NUM_SOUNDS];   // 0xb4, InitSound's
    float unknown_cc;                   // 0xcc, saved and loaded only
    int state;                          // 0xd0, PUMPER_STATE_*
    // 0xd4 and 0xd8, _anim_info_'s indices or PUMPER_ANIM_*: SetAnim starts next_anim where it isn't anim yet
    uint anim;
    uint next_anim;
    bool anim_once;                     // 0xdc, SetAnim's once
    bool anim_use_track;                // 0xdd, SetAnim's use_track
    C_animations_machine_de_luxe anims; // 0xe0
    I3D_animation_set *hadice_anim;     // 0x208, the hose's ANIM_PUMPAR_HADICE (GameInit)
    C_web_node *node;                   // 0x20c, NextNode's
    C_web_node *last_node;              // 0x210
    C_web_node *unknown_214;            // 0x214, saved and loaded only
    // 0x218 and 0x21c, the scene's frames "_pumpa%i", which a car to refuel stands by (CanPump), and
    // "_pumpa_camera%i", which the camera looks at while the attendant works (Start)
    I3D_frame *pump_frame;
    I3D_frame *camera_frame;
    tDynamicCollObject *colls[2];       // 0x220, ground's and ReleaseColls'
    S_timer ground_timer;               // 0x228, Update puts the attendant on the ground at each period
    int dabing_channel;                 // 0x230, DabingGetFreeChanel's
    I3D_model *hadice;                  // 0x234, the hose, "_pumpa_hadice%i", which ANIM_PUMPAR_HADICE moves
    // 0x238 to 0x244, the cigarettes' models (the frames' names "_pumpa_cigaro%i" and so on)
    I3D_model *cigaro;
    I3D_model *cigaro_box;
    I3D_model *xcigaro;
    I3D_model *xcigaro_box;
    I3D_frame *pumpa_pumpa;             // 0x248, the scene's "_pumpa_pumpa%i": AI's panic ends only while it is on
    C_car *car;                         // 0x24c, the car refuelled (EndPumpFuel's)
    // 0x250 and 0x254, the pumping's time in ms, from ANIM_PUMPAR's notes (at least 1000), and the fuel it pours in
    // a ms (ChooseNextAction, AI)
    uint pump_time;
    float fuel_rate;
    bool pumping;                       // 0x258, StartPumpFuel's and EndPumpFuel's
    S_timer wait_timer;                 // 0x25c, the idle states' wait (AI, ChooseNextAction)
    uchar repeats;                      // 0x264, the idle animations' repeats left (ChooseNextAction)
    S_matrix inv_matrix;                // 0x268, the inverse of the frame's world matrix, the collisions'
    I3D_frame *hadice_parent;           // 0x2a8, the hose's parent, which GameDone links it back to

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    int GetCigaroParticle() const
    {
        return cigaro_particle;
    }
    void SetCigaroParticle(int value)
    {
        cigaro_particle = value;
    }
    void SetBreathParticle(int value)
    {
        breath_particle = value;
    }
    void SetXcigaroParticle(int value)
    {
        xcigaro_particle = value;
    }
    S_timer &GetParticleTimer()
    {
        return particle_timer;
    }
    I3D_model *GetCigaro() const
    {
        return cigaro;
    }
    I3D_model *GetCigaroBox() const
    {
        return cigaro_box;
    }
    I3D_model *GetXcigaro() const
    {
        return xcigaro;
    }
    I3D_model *GetXcigaroBox() const
    {
        return xcigaro_box;
    }
};

// SYNTHETIC: GAME 0x47c6e0
// C_pumper::`scalar deleting destructor'

// The models' and animations' notes of the attendant's frame (PS2 name), C_human's human_notify_callback's kind
uint __stdcall pumper_notify_callback(I3D_frame *frm, LS3D_CALLBACK_MESSAGE message, uint param1, uint param2);
