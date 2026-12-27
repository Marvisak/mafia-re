#pragma once

#include "actors/C_human.h"
#include "ai/jp_ai_main.h"
#include "mission/C_program.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "tools.h"

#include <vector>

// The AI's humans (PS2's classes, jp_ai_entity.cpp's; the members' names ours where PS2 shows none). The PC's file has
// PS2's functions in PS2's order but those PS2 has and the PC lacks (inlined or never written).

class ai_path;
class C_door;

class C_car;
struct ai_character_log;
class C_entity;
class C_door;
class C_player;
class C_railway;
struct ai_seg_corner;
struct ai_character_log;
struct tDynamicCollObject;
// An area a fight fires into (PS2 ai_fire_area), 0x28 bytes: where a shooter stands, the way it shoots and how wide
// (C_entity::GetFireMetrics and GetPlayerFireMetrics set the range and the two cosines from the weapon,
// isInEntityFireArea and isInPlayerFireArea the rest for one that is in it; the names are ours)
struct ai_fire_area
{
    S_vector pos;                       // 0x0, the shooter's position
    S_vector dir;                       // 0xc, the way it shoots (a unit vector)
    float range;                        // 0x18, the weapon's range
    float cos_near;                     // 0x1c, the cosine of the angle within which a shot lands (the name is a guess)
    float cos_far;                      // 0x20, the same wider (the name is a guess)
    // 0x24, the cosine the one in the area is at: the shooting direction and the way to it
    float cos_dot;
};
struct ai_corner_hide_info;

// The entity's script commands (C_entity::DecodeInstruction's table: each is spelled ENEMY_x and ENTITY_x; the
// instruction's command is 0x1000 + the job's number, which C_entity::Process switches on)
#define CMD_ENTITY_MOVE                    0x1000
#define CMD_ENTITY_PLAYANIM                0x1001
#define CMD_ENTITY_STOPANIM                0x1002
#define CMD_ENTITY_LOOKTO                  0x1003
#define CMD_ENTITY_WAIT                    0x1004
#define CMD_ENTITY_LOOK                    0x1005
#define CMD_ENTITY_TALK                    0x1006
#define CMD_ENTITY_STOP                    0x1007
#define CMD_ENTITY_USECAR                  0x1008
#define CMD_COMPAREOWNERWITH               0x1009
#define CMD_ENTITY_FINDCORNER              0x100a
#define CMD_ENTITY_MOVE_TO_CAR             0x100b
#define CMD_ENTITY_CAR_HUNT                0x100c
#define CMD_ENTITY_CAR_ESCAPE              0x100d
#define CMD_ENTITY_CAR_MOVETO              0x100e
#define CMD_ENTITY_BLUESCREEN              0x100f
#define CMD_ENTITY_TEXT                    0x1010
#define CMD_ENTITY_ACTION_MOVE             0x1011
#define CMD_ENTITY_ACTION_FOLLOW           0x1012
#define CMD_ENTITY_ENTER_DOOR              0x1013
#define CMD_ENTITY_ACTION_FIRE             0x1014
#define CMD_ENTITY_USE_RAILWAY             0x1015
#define CMD_ENTITY_ACTION_RUNAWAY          0x1016
#define CMD_ENTITY_ACTION_SIDELOOK         0x1017
#define CMD_ENTITY_ACTION_BACKLOOK         0x1018
#define CMD_ENTITY_ACTION_RUNCLOSERTO      0x1019
#define CMD_ENTITY_VIDIM                   0x101a
#define CMD_ENTITY_EXIT_RAILWAY            0x101b
#define CMD_ENTITY_MOVE_TO_FRAME           0x101c
#define CMD_ENTITY_GETSTATE                0x101d
#define CMD_ENTITY_BOX_GOTO                0x101e
#define CMD_ENTITY_BOX_TAKE                0x101f
#define CMD_ENTITY_BOX_PUT                 0x1020
#define CMD_ENTITY_ACTION_STEPAWAY         0x1021
#define CMD_ENTITY_ACTION_STRAFE           0x1022
#define CMD_ENTITY_ACTION_JUMP             0x1023
#define CMD_ENTITY_USE_DETECTOR            0x1024
#define CMD_ENTITY_SETSTATE                0x1025
#define CMD_ENTITY_LOCKSTATE               0x1026
#define CMD_ENTITY_TURNBACK                0x1027
#define CMD_ENTITY_BRAINWASH               0x1028
#define CMD_ENTITY_KICKDRIVER              0x1029
#define CMD_ENTITY_GROUP_NEW               0x102a
#define CMD_ENTITY_GROUP_ADD               0x102b
#define CMD_ENTITY_GROUP_DEL               0x102c
#define CMD_ENTITY_ARREST_PLAYER           0x102d
#define CMD_ENTITY_NASERSE                 0x102e
#define CMD_ENTITY_ACTIONSCLEAR            0x102f
#define CMD_ENTITY_BLOCK_CHECKPOINT        0x1030
#define CMD_ENTITY_SHUT_UP                 0x1031
#define CMD_ENTITY_DEBUG_GRAPHS            0x1032
#define CMD_ENTITY_ACTION_CARJUMP          0x1033
#define CMD_ENTITY_PODVADIM_JAK            0x1034
#define CMD_ENTITY_WATCH                   0x1035
#define CMD_ENTITY_GROUP_ADDCAR            0x1036
#define CMD_ENTITY_GROUP_CHCIPNI_HAJZLE    0x1037
#define CMD_ENTITY_NAROHYSEVYSER           0x1038
#define CMD_ENTITY_ACTION_PHONECALL        0x1039
#define CMD_ENTITY_NAPRDELIVAUTE           0x103a
#define CMD_ENTITY_FOLLOWPLAYER            0x103b
#define CMD_ENTITY_AZ_PO_PANICE_HOVNO      0x103c
#define CMD_ENEMY_NEVYHAZUJ                0x103d
#define CMD_ENTITY_IGNORE_CORPSE           0x103e
#define CMD_ENTITY_BLASTFIRE               0x103f

// C_entity::script_flags, the state of the entity's script commands, set by the job a command gave and by its callbacks
// (the names are ours, by value, a guess or after the command that sets the bit); C_program::Process tests 0x200 and
// 0x2000
#define ESCRIPTF_ANIM 0x2                   // ENTITY_PLAYANIM's animation plays (the name is a guess)
#define ESCRIPTF_RUN 0x4                    // the script's move runs (HumanMoveTo's run; the name is a guess)
#define ESCRIPTF_JOB 0x8
// set by ENTITY_STOP, cleared by ENTITY_LOOKTO, ENTITY_LOOK and the commands that move the entity, tested by ENTITY_WAIT
#define ESCRIPTF_STOPPED 0x10
#define ESCRIPTF_TALKING 0x20               // ENTITY_TALK's speech runs on the channel it keeps in command_state
#define ESCRIPTF_ENTER_DOOR 0x80            // ENTITY_ENTER_DOOR's job runs
#define ESCRIPTF_RAILWAY 0x100              // ENTITY_USE_RAILWAY's ride runs
#define ESCRIPTF_JOB_DONE 0x200
#define ESCRIPTF_JOB_DONE2 0x400
#define ESCRIPTF_JOB_RUNNING 0x800
#define ESCRIPTF_JOB_STATE 0xe00
// ENTITY_ACTION_FOLLOW's, set where the command has FOLLOWF_NONEXT (the script doesn't go on), which ForceScript turns
// into the next one (the name is ours)
#define ESCRIPTF_NONEXT 0x1000
#define ESCRIPTF_NEXT 0x2000
// ENTITY_PODVADIM_JAK's: ai_sensors::Sniff gives the actor's own position and direction
#define ESCRIPTF_PODVADIM_JAK 0x4000
#define ESCRIPTF_NAPRDELIVAUTE 0x8000       // ENTITY_NAPRDELIVAUTE's
#define ESCRIPTF_FOLLOWPLAYER 0x10000       // ENTITY_FOLLOWPLAYER's
#define ESCRIPTF_KEEP_SCRIPT 0x1c000
// SedniNaPrdelASledujKino sets it when it takes the entity off the scene, VzbudSeUzSouTitulky clears it when it is back
#define ESCRIPTF_HIDDEN 0x20000
#define ESCRIPTF_AZ_PO_PANICE 0x40000       // ENTITY_AZ_PO_PANICE_HOVNO's
#define ESCRIPTF_NEVYHAZUJ 0x80000          // ENEMY_NEVYHAZUJ's
#define ESCRIPTF_IGNORE_CORPSE 0x100000     // ENTITY_IGNORE_CORPSE's, and ENTITY_LOCKSTATE's for the state 3
#define ESCRIPTF_BLASTFIRE 0x200000         // ENTITY_BLASTFIRE's
// The way finder's mode (a mask of the web nodes' WEBF_* flags: FindStartCheckpoint, GetNearNode and FindPath test
// mode & node->flags) of the jobs a script command gives (WEBF_PEDESTRIAN | WEBF_WALK_AREA | WEBF_PASSAGE) and the
// AI's own (the first two); the names are guesses
#define ENTITY_SCRIPT_WEBF 0x13
#define ENTITY_AI_WEBF 0x3
// How long ENTITY_LOCKSTATE keeps the substate 2 locked for (ms; the name is a guess)
#define ENTITY_LOCK_LONG 1100000.0f
// The moving objects a sight line to a target leaves out, FindDynamicCollsInLine's mask of DYNCOLLF_* (0x8000 has no
// name yet): ENTITY_WATCH's and ai_vis_logs::Tick's (jp_ai_checkpoints.cpp's CORNER_COLL_FLAGS is the same; the name is
// a guess)
#define WATCH_COLL_FLAGS 0x348d02
// The moving objects the strafes' sphere tests of their way leave out (actionTick's AIACTION_STRAFE, AIACTION_STRAFEHIM
// and AIACTION_STRAFEBEWARE; the name is ours)
#define STRAFE_COLL_FLAGS (DYNCOLLF_UPPER | DYNCOLLF_BOTTLE | DYNCOLLF_SEAGULL | DYNCOLLF_TRACK)
// The target's frames that ENTITY_WATCH sees the target by, and the share of the target each is worth
#define WATCH_PARTS 6

// ai_action::type, the types of the jobs (the names are ours, after the ai_action_manager::New* function that makes
// each; PS2's values): the hostile job ENEMY_GETHOSTILESTATE tests is NewNormalFight's, and the jobs
// ai_follow_manager::Update asks a following entity for are NewFollow's and NewFire's (without the first or with the
// second it leaves its group); C_entity::IsInDanger looks for the fire among others. Those without a New* function are
// named after what actionTick's case does, or by value.
#define AIACTION_MOVE 0x0
#define AIACTION_FOLLOW 0x1
#define AIACTION_UNKNOWN_2 0x2          // no New* function, nothing creates one; actionTick returns 0
#define AIACTION_POSETO 0x3             // the case sets the pose (PoseSetPoseAimed / PoseSetPoseNormal) toward the actor
#define AIACTION_UNKNOWN_4 0x4          // as AIACTION_UNKNOWN_2
#define AIACTION_TURNTO 0x5
#define AIACTION_FIRE 0x6
#define AIACTION_OPENDOOR 0x7
#define AIACTION_FOLLOWLINK 0x8
#define AIACTION_BLOCKEDWAY 0x9
#define AIACTION_RUNAWAYDIST 0xa
#define AIACTION_SIDELOOK 0xb
#define AIACTION_BACKLOOK 0xc
#define AIACTION_UNLINK 0xd
#define AIACTION_UNKNOWN_E 0xe          // nothing creates one; the case returns 1 for a zero int param, else 0
#define AIACTION_UNKNOWN_F 0xf          // as AIACTION_UNKNOWN_2
#define AIACTION_RUNCLOSERTO 0x10
#define AIACTION_LOOKAROUND 0x11
#define AIACTION_FREEZE 0x12
#define AIACTION_CLOSEDOOR 0x13
#define AIACTION_MOVETOCAR 0x14
#define AIACTION_STEPAWAY 0x15
#define AIACTION_STRAFE 0x16
#define AIACTION_JUMP 0x17
#define AIACTION_CORNERTAKEPOS 0x18
#define AIACTION_CORNERLOOK 0x19
#define AIACTION_CORNERCOVERFIRE 0x1a
#define AIACTION_CORNERFIRE 0x1b
#define AIACTION_CORNERFIGHT 0x1c
#define AIACTION_CROUCHFIGHT 0x1d
#define AIACTION_NORMALFIGHT 0x1e
#define AIACTION_BARRICADEFIGHT 0x1f
#define AIACTION_FOLLOWINRAIL 0x20
#define AIACTION_POLICEACTION 0x21
#define AIACTION_SEARCH 0x22
#define AIACTION_KICKDRIVER 0x23
#define AIACTION_HOSTILECOVERAGE 0x24
#define AIACTION_CARJUMP 0x25
#define AIACTION_CARSTOP 0x26
#define AIACTION_CARAIM 0x27
#define AIACTION_POLICECALL 0x28
#define AIACTION_STRAFEHIM 0x29
#define AIACTION_STRAFEBEWARE 0x2a
// The length of the names of the actors a saved job keeps (the PC saves them by name, or by number)
#define AIACTION_NAME_LEN 0x20
// actionTick's flags word (its fourth parameter) is C_entity::action_flags, ACTIONSF_*: the cases clear the first
// bit where the job takes the entity over
// ai_cornerfight_params::state, the corner fight's states (the names are ours, by value; 0 to 2 start
// NewCornerFire, NewCornerCoverFire and NewCornerLook)
#define CORNERFIGHT_STATE_FIRE 0x0
#define CORNERFIGHT_STATE_COVERFIRE 0x1
#define CORNERFIGHT_STATE_LOOK 0x2
#define CORNERFIGHT_STATE_CHOOSE 0x3
#define CORNERFIGHT_STATE_TAKEPOS 0x4
#define CORNERFIGHT_STATE_GOTO_COVER 0x5
#define CORNERFIGHT_STATE_SIDESTEP 0x6
#define CORNERFIGHT_STATE_FACE 0x7
#define CORNERFIGHT_STATE_CHECK 0x8
#define CORNERFIGHT_STATE_ESCAPE 0x9
#define CORNERFIGHT_STATE_JUMP 0xa
#define CORNERFIGHT_STATE_STRAFE 0xb
// ai_cornerfight_params::flags' low bits (the names are ours, by value); the rest is a time (<< 4)
#define CORNERFIGHTF_CROUCH 0x1
#define CORNERFIGHTF_STRAFE 0x2         // ESCAPE turns and strafes away with it (NewCornerFight always sets it)
#define CORNERFIGHTF_JUMP 0x4           // ESCAPE turns and jumps away with it (rnd(16))
#define CORNERFIGHTF_STANDUP 0x8        // adds JUMPF_STANDUP / STRAFEF_STANDUP to the escape (rnd(16))
// ai_crouchfight_params::last_move, which move it chose last (the names are ours, after the strafe each starts), and
// flags' bits (by value)
#define CROUCHFIGHT_MOVE_RIGHT 0x0
#define CROUCHFIGHT_MOVE_LEFT 0x1
#define CROUCHFIGHT_MOVE_FRONT 0x2
#define CROUCHFIGHT_MOVE_BACK 0x3
#define CROUCHFIGHT_MOVE_NONE 0x4
#define CROUCHFIGHTF_STANDUP 0x2        // Do_Crouched(false) where the fight ends (NewCrouchFight sets it at random)
#define CROUCHFIGHTF_GUARD 0x4          // every ENTITY_SUB_FIGHT_GUARD* substate passes it: the fight never ends
#define CROUCHFIGHTF_STAND 0x8          // ENTITY_SUB_FIGHT_GUARD_STAND passes it
#define CROUCHFIGHTF_NOHOSTILE 0x10     // ENTITY_SUB_FIGHT_GUARD_NOHOSTILE passes it
// ai_normal_fight_params::state (the names are ours, from what each state does); ENEMY_GETHOSTILESTATE tests the
// one by value (PS2 the same)
#define NORMALFIGHT_STATE_FINDWAY 0x0   // finds a way to the target
#define NORMALFIGHT_STATE_FIGHT 0x1     // follows the way, aims and shoots
#define NORMALFIGHT_STATE_LOST 0x2      // follows the way to where the target was sensed last
#define NORMALFIGHT_STATE_FINDWAY_LOST 0x3  // finds that way
#define NORMALFIGHT_STATE_HEARD 0x4     // listens for the target
#define NORMALFIGHT_STATE_FINDWAY_HEARD 0x5 // finds a way to where it was heard
#define NORMALFIGHT_STATE_TURN 0x6      // turns to where the noise came from
#define NORMALFIGHT_STATE_LOOK 0x7      // looks around for a moment
#define NORMALFIGHT_STATE_GIVE_UP 0x8   // ends the job
#define NORMALFIGHT_STATE_FINDWAY_CLOSE 0x9 // finds a way close to the target
#define NORMALFIGHT_STATE_WATCH 0xa         // waits for the cover to be taken
#define NORMALFIGHT_STATE_WAIT_WEAPON 0xb // waits for the weapon to be ready

// The jobs' parameters, which the New* functions allocate by the job's type (the names are ours, after those functions;
// the sizes the PC's allocations, the members dwords by their offsets until the code shows them). The types without a
// New* function have the size C_entity::LoadActionMan allocates for them (PS2's alike).
// Which way finder the move uses: AIACTION_MOVE's mode
#define MOVE_MODE_SHORTEST 0           // the shortest way (PS2 FindWaySHORTEST)
#define MOVE_MODE_CORNERNEAR 1         // to the nearest corner's cover (PS2 FindWayCORNERNEAR)
#define MOVE_MODE_RUNAWAY 2            // away from pos (PS2 FindWayRUNAWAY_V1)
// ai_move_params::flags' bits (the names are ours)
#define MOVEF_RUN 0x1                  // the path's Tick is told to run
#define MOVEF_STOP_NEAR 0x2            // the job is over once the entity is within dist of pos

struct ai_move_params                   // AIACTION_MOVE, 0x20 bytes
{
    S_vector pos;                       // 0x0, where to
    uint mode;                          // 0xc, MOVE_MODE_*
    uint way_mode;                      // 0x10, the way finder's mode (a mask of WEBF_*)
    uint flags;                         // 0x14, MOVEF_*
    float dist;                         // 0x18, how near is there (the MOVEF_STOP_NEAR's), the run away's distance
    ai_path *path;                      // 0x1c
};

// ai_follow_params::flags' bits (the names are ours, after what actionTick does with them)
#define FOLLOWF_CROUCH 0x1             // crouches as the target does (a player's or entity's, now and then)
#define FOLLOWF_LINK 0x2                // looks at the distance and the car the target is in
#define FOLLOWF_RETURN 0x4         // the follower is dismissed (DelFollower) once it is near, else the job only ends
#define FOLLOWF_RUN 0x8                // runs whatever the distance
#define FOLLOWF_SAME_CAR 0x10          // ends with the target's car being its own
// The flags of the follow job an entity gets to follow the player with (ESCRIPTF_FOLLOWPLAYER; the name is ours)
#define FOLLOWF_TO_PLAYER (FOLLOWF_LINK | FOLLOWF_RUN | FOLLOWF_SAME_CAR)
// ENTITY_ACTION_FOLLOW's own (the names are ours, after the scripts' words)
#define FOLLOWF_TARGET 0x40000000       // TARGET, with a number after it
#define FOLLOWF_NONEXT 0x80000000

struct ai_follow_params                 // AIACTION_FOLLOW, 0x14 bytes
{
    C_human *target;                    // 0x0, whom to follow (a human: actionTick asks for its car)
    float dist;                         // 0x4, how near to
    uint flags;                         // 0x8, FOLLOWF_*
    uint way_mode;                      // 0xc, the way finder's mode
    ai_path *path;                      // 0x10
};

// AIACTION_POSETO, 4 bytes (LoadActionMan's allocation; GetActionSize saves 0x20, the actor's name)
struct ai_poseto_params
{
    // 0x0, the actor whose feet (1.5 above) the entity aims at
    C_actor *actor;
};

struct ai_turnto_params                 // AIACTION_TURNTO, 4 bytes
{
    C_actor *target;                    // 0x0, which way to look (HumanLookTo's)
};

struct ai_fire_params                   // AIACTION_FIRE, 0xc bytes
{
    float dist;                         // 0x0, the range (with FIREF_DIST), else the weapon's
    uint flags;                         // 0x4, FIREF_*
    C_human *target;                    // 0x8, whom to shoot
};
// ai_fire_params::flags' bits (the names are ours)
#define FIREF_DIST 0x1                 // the range is dist's
#define FIREF_NO_SEAT_SWITCH 0x2       // does not climb over to the other seat of a car
#define FIREF_UNKNOWN_4 0x4            // ENTITY_ACTION_FIRE's jobs set it, nothing tests it

// AIACTION_OPENDOOR, 4 bytes (LoadActionMan's allocation; GetActionSize saves 0x20, the door's name)
struct ai_opendoor_params
{
    C_door *door;                       // 0x0, the door the entity opens
};

// ai_followlink_params::flags (the names are ours)
#define FOLLOWLINK_STARTED 0x1          // the path was given the way to the human's car
#define FOLLOWLINK_LOCKED 0x2           // rail holds the rail vehicle locked
#define FOLLOWLINK_CAR 0x4              // rail holds the car
#define FOLLOWLINK_NEAR 0x8             // ends once within dist_sq of the human
#define FOLLOWLINK_DONE 0x10            // ends at the next tick
#define FOLLOWLINK_RAIL 0x20            // the entity is at the rail vehicle's door: follows into it

struct ai_followlink_params             // AIACTION_FOLLOWLINK, 0x18 bytes (NewFollowLink's)
{
    C_human *human;                     // 0x0, whose car the entity follows into
    // 0x4, the car or rail vehicle the entity holds while it walks to it (0 at first)
    C_railway *rail;
    uint way_mode;                      // 0x8, the way finder's mode
    uint flags;                         // 0xc, FOLLOWLINK_*
    float dist_sq;                      // 0x10, the square of NewFollowLink's distance
    ai_path *path;                      // 0x14
};

struct ai_blockedway_params             // AIACTION_BLOCKEDWAY, 8 bytes
{
    uint until;                         // 0x0, the game's time the job ends at (the name is ours)
    int unknown_4;                      // 0x4, NewBlockedWay's second parameter, 0 at every call; saved, read by nothing
};

struct ai_runawaydist_params            // AIACTION_RUNAWAYDIST, 0x20 bytes (NewRunawayDist's)
{
    C_actor *actor;                     // 0x0, whom the entity runs from
    float dist;                         // 0x4, how far (NewRunawayDist's, 1 or more)
    uint way_mode;                      // 0x8, the way finder's mode
    // 0xc, what the entity did last to the actor: Do_ShockStart's 0-3 by the case (4 as 0), its bit 8 ends
    // the job
    uint last_shock;
    uint look_wait;                     // 0x10, the range of the look-around's random time
    int unknown_14;                     // 0x14, 0 from NewRunawayDist, saved, read by nothing
    uint timer;                      // 0x18, the time the job has run since the last look-around
    ai_path *path;                      // 0x1c
};

struct ai_sidelook_params               // AIACTION_SIDELOOK, 0x18 bytes (NewSideLook's)
{
    S_vector pos;                       // 0x0, the direction to look in, from the head (the name is ours)
    float unknown_c;                    // 0xc, NewSideLook's float, 1.0 at every call; saved, read by nothing
    uint duration;                      // 0x10, how long it looks that way (the name is ours)
    uint state;                         // 0x14, 0 turns, 1 turns back (the name is ours)
};

struct ai_backlook_params               // AIACTION_BACKLOOK, 0x20 bytes (NewBackLook's)
{
    S_vector pos;                       // 0x0, where it looks first, from the head (the name is ours)
    S_vector dir;                       // 0xc, the way it looks behind it (the name is ours)
    uint state;                         // 0x18, 0 to 3 (the name is ours)
    uint duration;                      // 0x1c, how long it looks behind it (the name is ours)
};

struct ai_unlink_params                 // AIACTION_UNLINK, 4 bytes
{
    uint unknown_0;                     // 0x0, NewUnLink's parameter, 0 at every call; read by nothing
};

// ai_runcloserto_params::flags' bits (the names are ours)
#define RUNCLOSERF_RUN 0x1             // the path's Tick is told to run
#define RUNCLOSERF_END_NEAR 0x2        // the job ends with 1 once the entity is near (else with 2)

struct ai_runcloserto_params            // AIACTION_RUNCLOSERTO, 0x24 bytes
{
    S_vector pos;                       // 0x0, where the target was when the way was found
    C_actor *actor;                     // 0xc, whom to run closer to (NewRunCloserTo's first parameter)
    float dist_sq;                      // 0x10, NewRunCloserTo's first distance squared, read by nothing (a guess)
    float end_dist_sq;                  // 0x14, its second one squared: the job ends once the entity is nearer
    uint way_mode;                      // 0x18, the way finder's mode (NewRunCloserTo's fourth parameter)
    uint flags;                         // 0x1c, RUNCLOSERF_*
    ai_path *path;                      // 0x20
};

// AIACTION_LOOKAROUND, 0x10 bytes (LoadActionMan's allocation; GetActionSize saves 0xc)
struct ai_lookaround_params
{
    int wait_max;                       // 0x0, how long (ms, at most) it waits before it looks around
    int unknown_4;                      // 0x4, saved and loaded only (no New* function)
    int unknown_8;                      // 0x8, as unknown_4
    ai_path *path;                      // 0xc
};

struct ai_freeze_params                 // AIACTION_FREEZE, 4 bytes
{
    uint stage;                         // 0x0, how far the human has sunk (Do_ShockDown's parameter, steps of 3)
};

// AIACTION_CLOSEDOOR, 4 bytes (LoadActionMan's allocation; GetActionSize saves 0x20, the door's name)
struct ai_closedoor_params
{
    C_door *door;                       // 0x0, the door it closes (the name is ours)
};

// ai_movetocar_params::flags' bits (the names are ours)
#define MOVETOCARF_RUN 0x1             // the path's Tick is told to run
#define MOVETOCARF_TIMED 0x2           // gives up and sets the third bit after 20 seconds
#define MOVETOCARF_GIVE_UP 0x4

struct ai_movetocar_params              // AIACTION_MOVETOCAR, 0x28 bytes
{
    S_vector pos;                       // 0x0, where the car's seat was when the way was found
    float dist_sq;                      // 0xc, NewMoveToCar's first distance squared; saved, read by nothing (a guess)
    float end_dist_sq;                  // 0x10, its second one squared: the job's last steps start within it
    int seat;                           // 0x14, the seat (GetPlacementFromTCK1's)
    uint way_mode;                      // 0x18, the way finder's mode
    // 0x1c, MOVETOCARF_* in the low word, the ms the entity has spent on the way (the name is ours) in the high one
    uint flags;
    C_car *car;                         // 0x20
    ai_path *path;                      // 0x24
};

struct ai_stepaway_params               // AIACTION_STEPAWAY, 0x14 bytes
{
    S_vector pos;                       // 0x0, where the entity stood when the job began
    // 0xc, 0 chooses a direction, 1 to 4 steps front, back, right and left (the names are ours)
    uint state;
    C_actor *actor;                     // 0x10, whom to step away from
};

// ai_strafe_params::flags (the names are ours, by the cases' use)
#define STRAFEF_DISTANCE 0x1              // ends where the human is farther than the radius from pos
#define STRAFEF_RUN 0x2                 // the moves' bool (Go_Left's, Go_Right's and Go_Front's)
#define STRAFEF_CROUCH 0x4
#define STRAFEF_LEFT 0x8
#define STRAFEF_RIGHT 0x10
#define STRAFEF_FRONT 0x20
#define STRAFEF_BACK 0x40
#define STRAFEF_TESTCOL 0x80           // tests the way a second long (the move's sphere) and ends at a hit
#define STRAFEF_STANDUP 0x100          // stands up where it ends

struct ai_strafe_params                 // AIACTION_STRAFE, 0x1c bytes
{
    S_vector pos;                       // 0x0, where the actor was (NewStrafe takes its frame's place)
    float radius_sq;                    // 0xc, NewStrafe's radius squared
    uint flags;                         // 0x10, STRAFEF_* (NewStrafe's flags)
    uint time;                          // 0x14, the game's time of the way's next test (NewStrafe starts it at the game's time)
    uint duration;                      // 0x18, how long it goes on (NewStrafe's duration)
};

// ai_jump_params::flags (the names are ours, by the case's use)
#define JUMPF_LEFT 0x1
#define JUMPF_RIGHT 0x2
#define JUMPF_FRONT 0x4
#define JUMPF_TESTCOL 0x8                 // tests the way with a sphere first, climbs where it is blocked
#define JUMPF_STANDUP 0x10
#define JUMPF_DONE 0x80                 // the jump is made

struct ai_jump_params                   // AIACTION_JUMP, 4 bytes
{
    uint flags;                         // 0x0, JUMPF_* (NewJump's flags)
};

// The cover a corner gives (PS2 ai_corner_hide_info), 0x24 bytes, which ai_wayfind::FindWayCORNERNEAR fills in and
// hasCornerVisHide fills the first parts of: the first part of NewCornerTakePos's and NewCornerFight's parameters, and
// what ai_fight_modes' corner mode holds (its Init allocates it, FindCORNERNEAR fills it; the names are ours)
struct ai_corner_hide_info
{
    S_vector pos;                       // 0x0, where the human takes cover
    S_vector dir;                       // 0xc
    ai_seg_corner *corner;            // 0x18, NULL where FindWayCORNERNEAR found the place
    // 0x1c, 0 to 2: which way the cover leans (CORNERTAKEPOS's states 3 and 4 switch on it)
    uint side;
    float distance;                     // 0x20, how far the corner is: the corner mode's priority falls with it
};

struct ai_cornertakepos_params          // AIACTION_CORNERTAKEPOS, 0x40 bytes
{
    ai_corner_hide_info info;           // 0x0
    S_vector target_pos;                // 0x24, where the target was when the human set off
    uint time;                          // 0x30, the game's time the way is dropped at if the target moved on
    uint state;                         // 0x34, 0 to 5 (NewCornerTakePos starts it at 0)
    ai_path *path;                      // 0x38
    C_actor *target;                    // 0x3c
};

// ai_corner_params::flags (the name is ours)
#define CORNERF_WATCH 0x1               // ends where the target is seen

// AIACTION_CORNERLOOK, AIACTION_CORNERCOVERFIRE and AIACTION_CORNERFIRE, 0x10 bytes each
struct ai_corner_params
{
    uint flags;                         // 0x0, CORNERF_* (NewCornerLook's flags)
    uint state;                         // 0x4, 0 to 2 (NewCornerLook's state)
    C_human::E_corner_view view;        // 0x8
    C_actor *target;                    // 0xc
};

struct ai_cornerfight_params            // AIACTION_CORNERFIGHT, 0x48 bytes
{
    // 0x0, the corner's cover (NewCornerFight copies it): where the entity stands, the way it looks round, the corner
    // (whose use_time and user hold the time and the entity using it) and the sides (hasCornerVisHide's)
    ai_corner_hide_info info;
    uint state;                         // 0x24, CORNERFIGHT_STATE_*
    // 0x28, which corner job the last fire state started (0 fire, 1 cover fire, 2 look)
    uint last_job_state;
    uint flags;                         // 0x2c, CORNERFIGHTF_* and a time << 4
    uint job_time;                      // 0x30, the time the last job started
    uint log_time;                      // 0x34, the later of the log's contact_time and seen_time (the name is a guess)
    uint state_time;                    // 0x38, the time the state last changed
    C_human::E_corner_view view;        // 0x3c
    C_human *target;                    // 0x40, the enemy
    ai_character_log *log;              // 0x44, the entity's log of the enemy
};

struct ai_crouchfight_params            // AIACTION_CROUCHFIGHT, 0x40 bytes
{
    S_vector pos;                       // 0x0, where the entity fights from
    S_vector last_pos;                  // 0xc, where it last heard or smelled the enemy
    float range_sq;                     // 0x18, the squared range of the moves' places
    float hit_stat;                     // 0x1c, the hit chance as it follows the fight mode's
    float hit_stat_change;              // 0x20, how much it just changed
    uint hit_stat_time;                 // 0x24, the time of that
    uint move_time;                     // 0x28, the time of the last move
    uint last_pos_time;                 // 0x2c, the time the enemy was last heard or smelled
    uint flags;                         // 0x30, CROUCHFIGHTF_*
    uint last_move;                     // 0x34, the last move: CROUCHFIGHT_MOVE_*
    C_actor *target;                    // 0x38, the enemy
    I3D_frame *aim_frame;               // 0x3c, the frame the entity aims at (the enemy's)
};

struct ai_normal_fight_params           // AIACTION_NORMALFIGHT, 0x58 bytes (the names are ours)
{
    S_vector pos;                       // 0x0, where the target was when the way was found
    S_vector last_pos;                  // 0xc, where the entity heard or smelled it (Sniff's, Hear's)
    S_vector last_dir;                  // 0x18, the way it went (Sniff's, Hear's)
    float path_range;                   // 0x24, how far the target may go from pos before the way is found again
    uint path_time;                     // 0x28, the game's time a way was found (+1500) or the state 0xa began
    uint last_pos_time;                 // 0x2c, the game's time of last_pos (Sniff's time, compared with ai_blob::time)
    uint sense_time;                    // 0x30, the game's time the entity last sensed the target without seeing it
    uint turn_time;                     // 0x34, the game's time the entity last straightened its pose
    // 0x38 (PS2 0x44), NORMALFIGHT_STATE_*: NewNormalFight sets 1 (the name is a guess, after ENEMY_GETHOSTILESTATE)
    int state;
    int way_mode;                       // 0x3c, the way finder's mode
    int path_mode;                      // 0x40, 2 or 3, which Init of the way's followers read (the name is a guess)
    int unknown_44;                     // 0x44, 0 from NewNormalFight, saved, read by nothing
    int unknown_48;                     // 0x48, as unknown_44
    C_actor *target;                    // 0x4c
    ai_path *path;                      // 0x50, NULL for none
    I3D_frame *aim_frame;               // 0x54, the frame the entity aims at
};

// ai_barricadefight_params::state (the names are ours): waiting until the target is within radius of pos, and firing
#define BARRICADEFIGHT_STATE_WAIT 0
#define BARRICADEFIGHT_STATE_FIGHT 1

struct ai_barricadefight_params         // AIACTION_BARRICADEFIGHT, 0x1c bytes
{
    S_vector pos;                       // 0x0, the barricade's place, where the fight starts when the target comes within radius
    float unknown_c;                    // 0xc, NewBarricadeFight's float, 5.0 at its one call; saved, read by nothing
    float radius;                       // 0x10
    int state;                          // 0x14, BARRICADEFIGHT_STATE_*
    C_human *target;                    // 0x18
};

// ai_followinrail_params::state, one bit at a time (the names are ours, by value)
#define FOLLOWINRAIL_STATE_WALK 0x1        // walk to pos
#define FOLLOWINRAIL_STATE_WALKED 0x2       // only passes on to 4 the next tick (the name is a guess)
#define FOLLOWINRAIL_STATE_WATCH 0x4        // look at the human until he is in the same vehicle
#define FOLLOWINRAIL_STATE_LOOK 0x8         // look at pos
#define FOLLOWINRAIL_STATE_WAIT_STOP 0x10   // wait until the vehicle is in a stop, then lock it
#define FOLLOWINRAIL_STATE_GET_OUT 0x20     // walk to pos and get out

struct ai_followinrail_params           // AIACTION_FOLLOWINRAIL, 0x14 bytes
{
    S_vector pos;                       // 0x0, where to get to in the rail vehicle
    int state;                          // 0xc, FOLLOWINRAIL_STATE_*
    C_human *human;                     // 0x10, whom the entity follows into the vehicle
};

// ai_policeaction_params::state (the names are ours, from what each state does)
#define POLICEACTION_STATE_FINDWAY 0    // finds the way to the target
#define POLICEACTION_STATE_CHASE 1      // follows it, warns, fines or arrests
#define POLICEACTION_STATE_GOTO_LAST 2  // goes to where it saw him last
#define POLICEACTION_STATE_FINDWAY_LAST 3          // a new way to where it smelled him
#define POLICEACTION_STATE_HEARD 4      // goes to where it heard him
#define POLICEACTION_STATE_FINDWAY_HEARD 5          // a new way to where it heard him
#define POLICEACTION_STATE_TURN 6       // turns to where the noise came from
#define POLICEACTION_STATE_LOOK 7       // looks around
#define POLICEACTION_STATE_WAIT 8
#define POLICEACTION_STATE_SEARCH 9     // looks around at random, until it gives up
#define POLICEACTION_STATE_ARREST_PLACE 10     // puts the officer and the target in place for the scene
#define POLICEACTION_STATE_ARREST 11    // plays the arrest's or the fine's animations
#define POLICEACTION_STATE_END 12       // ends the action
// ai_policeaction_params::mode: the officer arrests (0, PolicajtZatykajici) or fines (1, PolicajtPokutujici)
#define POLICEACTION_MODE_ARREST 0
#define POLICEACTION_MODE_FINE 1
// The sound table's sound of the police's call at a fleeing human (a guess: the whistle)
#define SOUND_POLICE_WHISTLE 0xa3

struct ai_policeaction_params           // AIACTION_POLICEACTION, 0x60 bytes
{
    S_vector target_pos;                // 0x0, where the way finding found the target
    S_vector last_pos;                  // 0xc, where it last saw, smelled or heard him
    S_vector last_dir;                  // 0x18, the direction of the noise heard
    // 0x24, NewPoliceAction's float (5.0), at ai_normal_fight_params::path_range's offset and parameter position; read
    // by nothing (the name is a guess)
    float path_range;
    // 0x28, now + 1000 when CHASE finds a way (now in GOTO_LAST): the way is dropped only after it
    uint path_time;
    uint last_pos_time;                 // 0x2c, Sniff's time (or the police action's), compared with ai_blob::time
    // 0x30, the game's time a state began or waits until (now, +800 in ARREST_PLACE, +3000, the animations' end)
    uint state_time;
    int state;                          // 0x34, POLICEACTION_STATE_*
    uint way_mode;                      // 0x38, FindWaySHORTEST's
    uint look_timer;                    // 0x3c, SEARCH adds the ticks; a look when it passes look_delay, then 0
    uint look_delay;                    // 0x40, rnd(10000) after each look (rnd(4000) at first)
    int mode;                           // 0x44, POLICEACTION_MODE_*
    // 0x48, CHASE shouts (Say 15) or whistles (SOUND_POLICE_WHISTLE) at the target once past it, then now + 4 to 7 s;
    // the other states put it 2 s off (the name is a guess)
    uint call_time;
    // 0x4c, the ticks spent chasing (CHASE, WAIT and SEARCH add them); FINE asks to arrest past 15000
    uint chase_timer;
    uint warn_time;                     // 0x50, the game's time of the last warning of a fined driver
    // 0x54, the warnings given: more than 3 make the colonel arrest (PlukovnikuRadsiHoZatknemNebudemSeSrat)
    uint warn_count;
    C_human *target;                    // 0x58
    ai_path *path;                      // 0x5c
};

// AIACTION_SEARCH's states (ai_search_params::state, the names are ours)
#define SEARCH_STATE_FINDWAY 0          // finds a way to pos
#define SEARCH_STATE_WALK 1             // follows it
#define SEARCH_STATE_WALK2 2            // follows the way to pos2
#define SEARCH_STATE_FINDWAY2 3         // finds it
#define SEARCH_STATE_LOOK 4             // waits and looks around
struct ai_search_params                 // AIACTION_SEARCH, 0x34 bytes
{
    S_vector pos;                       // 0x0, the place to search (the names are ours)
    S_vector pos2;                      // 0xc, the place the second way (state 3) goes to
    float max_center_dist_sq;           // 0x18, ai_check_search's max_center_dist_sq
    uint look_until;                    // 0x1c, the game's time state 4 waits till
    int state;                          // 0x20
    uint way_mode;                      // 0x24, the way finder's mode
    // 0x28, LOOK adds the ticks; a side look when rnd(10000) is below it, then 0 (the name is a guess)
    uint look_timer;
    // 0x2c, LOOK adds the ticks; a look back when rnd(16000) equals it (the original's test), then 0 (a guess)
    uint back_look_timer;
    ai_path *path;                      // 0x30
};

// AIACTION_KICKDRIVER's states (state, the names are ours): the entity goes to the car's door and kicks the driver
// out (PS2 NewKickDriver's arguments the human and the two floats), then waits and looks at him
#define KICKDRIVER_STATE_GOTO 0
#define KICKDRIVER_STATE_KICKED 1       // the driver is thrown out: takes the time
#define KICKDRIVER_STATE_WAIT 2         // looks at him for 5 seconds
struct ai_kickdriver_params             // AIACTION_KICKDRIVER, 0x28 bytes
{
    S_vector pos;                       // 0x0, where the door was when the way was found (the name is ours)
    float max_dist_sq;                  // 0xc, how far the driver may be (squared)
    float door_dist_sq;                 // 0x10, how near the door must be (squared)
    uint way_mode;                      // 0x14, the way finder's mode
    int state;                          // 0x18
    C_car *car;                         // 0x1c, the driver's car
    C_human *human;                     // 0x20, the driver
    ai_path *path;                      // 0x24
};

// AIACTION_HOSTILECOVERAGE's parameters, after ai_space_coverage

#define CARJUMPF_ASKED 0x1              // ai_carjump_params::flags' bit (the name is ours)
struct ai_carjump_params                // AIACTION_CARJUMP, 0x10 bytes
{
    uint flags;                         // 0x0, bit 0: the jump was asked for (the original sets it before the New call)
    uint check_time;                    // 0x4, the game's time of the last look for a car
    // 0x8 and 0xc, nothing sets or reads them (the job isn't saved); the original's new allocates the 0x10 bytes
    int unknown_8;
    int unknown_c;
};

// ai_car_params::state of AIACTION_CARSTOP (the names are ours): the entity walks to a place by the car, knocks on
// its door (BuseniNaDvere.I3D) and dodges the car coming at him
#define CARSTOP_STATE_FINDWAY 0         // asks the way finder for a way to pos
#define CARSTOP_STATE_WALK 1            // follows it
#define CARSTOP_STATE_KNOCK 2           // faces the car
#define CARSTOP_STATE_DODGE 3           // the car is near: jumps or steps aside
// and of AIACTION_CARAIM: the same walk, then he aims at the car
#define CARAIM_STATE_FINDWAY 0
#define CARAIM_STATE_WALK 1
#define CARAIM_STATE_AIM 2

// AIACTION_CARSTOP and AIACTION_CARAIM, 0x20 bytes each (the members' names are ours)
struct ai_car_params
{
    S_vector pos;                       // 0x0, where he goes (NewCarStop's and NewCarAim's S_vector &)
    int state;                          // 0xc, CARSTOP_STATE_* or CARAIM_STATE_*
    uint time;                          // 0x10, the game's time the way is asked for next (0 at first)
    uint way_mode;                      // 0x14, the New function's third parameter, FindWaySHORTEST's
    ai_path *path;                      // 0x18
    C_car *car;                         // 0x1c, the New function's second parameter
};

// ai_policecall_params::state (the names are ours): the entity goes to a telephone, faces it, dials, talks and tells
// the police (C_shvestky::NabonzovalJsemHo)
#define POLICECALL_STATE_WALK 0         // to pos, in front of the telephone
#define POLICECALL_STATE_FACE 1         // there: looks at the telephone
#define POLICECALL_STATE_COME 2         // to phone_pos, the telephone's place
#define POLICECALL_STATE_DIAL 3         // starts TelVytoceni.I3D
#define POLICECALL_STATE_TALK 4
#define POLICECALL_STATE_REPORT 5       // the police are told
#define POLICECALL_STATE_HANGUP 6

struct ai_policecall_params             // AIACTION_POLICECALL, 0x30 bytes (the members' names are ours)
{
    S_vector pos;                       // 0x0, where he stands to call: NewPoliceCall's, in front of the telephone
    S_vector phone_pos;                 // 0xc, the telephone's place
    uint deadline;                      // 0x18, the game's time the call ends at (NewPoliceCall's second parameter ahead)
    uint next_check;                    // 0x1c, when the telephone's place is checked again (every 5 s)
    uint phone;                         // 0x20, the telephone's number in C_game::telephones (NewPoliceCall's first), -1 for none
    int state;                          // 0x24, POLICECALL_STATE_*
    uint way_mode;                      // 0x28, NewPoliceCall's third parameter, FindWaySHORTEST's
    ai_path *path;                      // 0x2c
};

// ai_strafehim_params::flags and ai_strafebeware_params::flags (the names are ours): the direction of the step
// aside, Go_*'s, once one is chosen
#define STRAFEDIR_MASK 0xf
#define STRAFEDIR_CHOSEN 0x10
#define STRAFEDIR_FRONT 0
#define STRAFEDIR_FRONT_RIGHT 1
#define STRAFEDIR_RIGHT 2
#define STRAFEDIR_BACK_RIGHT 3
#define STRAFEDIR_BACK 4
#define STRAFEDIR_BACK_LEFT 5
#define STRAFEDIR_LEFT 6
#define STRAFEDIR_FRONT_LEFT 7

struct ai_strafehim_params              // AIACTION_STRAFEHIM, 0xc bytes (the members' names are ours)
{
    uint flags;                         // 0x0, STRAFEDIR_*, 0 at first (NewStrafeHim's second parameter)
    uint time;                          // 0x4, the game's time it ends at (the job's start and 0x320)
    C_human *human;                     // 0x8, who steps aside (NewStrafeHim's first parameter)
};

struct ai_strafebeware_params           // AIACTION_STRAFEBEWARE, 0x30 bytes (the members' names are ours)
{
    ai_fire_area area;                  // 0x0, the area to step out of (NewStrafeBeware's first parameter, copied)
    uint flags;                         // 0x28, STRAFEDIR_* (NewStrafeBeware's second parameter)
    uint time;                          // 0x2c, the game's time it ends at (the job's start and 0x320)
};

// ai_action::flags' bits that actionTick tests (the names are ours, by value): a job with the first set ends with the
// pose nulled (search, hostile coverage), one with the last set ends at once (car jump); the abort is a guess, after
// the arrest scene's SignalToChilds(0x80), which ends car jump, car stop and car aim
#define AIACTIONF_STOP 0x1
#define AIACTIONF_ABORT 0x80

// actionTick's third parameter, which list of the action manager the action is from (actionsTick's three calls; the
// names are ours)
#define ACTIONKIND_JOB 0
#define ACTIONKIND_IDLE 1
#define ACTIONKIND_MODIFIER 2
// What actionTick returns, ai_action::result's values (the names are ours, from actionsTick): the job is done
// (NextJob); it goes on and its modifiers and idles tick; it goes on and only its modifiers tick
#define ACTIONRES_DONE 1
#define ACTIONRES_IDLE 2
#define ACTIONRES_BUSY 3

// A job of an entity (PS2 ai_action), 0x24 bytes: the New* functions allocate it and its params
struct ai_action
{
    int type;                           // 0x0, AIACTION_*
    uint uid;                           // 0x4, the job's number (ai_action_manager::GenUID's)
    uint job_uid;                       // 0x8, the job a modifier or idle belongs to: the New* functions' last parameter
    // 0xc, the number of the job it was derived from (PS2's DeriveJob stores the current job's), 0 for a base job:
    // GetBaseJob takes the last job where it is 0 (the name is ours)
    uint parent_id;
    uint time;                          // 0x10, the game's time where a New* function was given a path, else 0
    uint params_size;                   // 0x14, the size of params (the name is ours)
    int flags;                          // 0x18, AIACTIONF_*
    int result;                         // 0x1c, what actionTick returned last: ACTIONRES_*
    // 0x20 (PS2 0x20), the job's parameters, one of the ai_*_params by its type (the name is ours)
    void *params;
};

// The entity's jobs (PS2 ai_action_manager), C_entity's 0x1164, 0x34 bytes: three vectors of jobs (the constructor's
// and Clear's) and the jobs' counter. The vectors' names are ours, after PS2's AddJob, AddIdle and AddModifier, which
// add to them (PS2's are at 0x0, 0xc and 0x18).
class ai_action_manager
{
private:
    std::vector<ai_action *> jobs;      // 0x0, which GetBaseJob walks from the last
    std::vector<ai_action *> idles;     // 0x10
    std::vector<ai_action *> modifiers; // 0x20
    uint uid;                           // 0x30, the last job's number (GenUID's; the name is ours)

public:
    // PS2 names
    // The jobs ended (PS2 name)
    // reset_uid: true also sets uid (GenUID's counter) back to 0 (the name is a guess)
    void Clear(bool reset_uid);
    uint GenUID();
    void DestroyAction(ai_action *action);
    void InvalidatePath(ai_action *action, C_actor *act);
    void Invalidate(C_actor *act);
    // The New* functions' last parameter is the job a modifier or idle belongs to (ai_action::job_uid)
    ai_action *NewMove(S_vector &pos, uint mode, uint way_mode, uint flags, float dist, ai_path *path, uint job_uid);
    ai_action *NewFollow(C_actor *act, float dist, uint way_mode, uint flags, ai_path *path, uint job_uid);
    ai_action *NewTurnTo(C_actor *act, uint job_uid);
    ai_action *NewFire(C_actor *act, float dist, uint flags, uint job_uid);
    ai_action *NewFollowLink(C_human *human, uint way_mode, uint flags, float dist, ai_path *path, uint job_uid);
    ai_action *NewBlockedWay(uint until, uint unknown2, uint job_uid);
    ai_action *NewRunawayDist(C_actor *act, float dist, uint last_shock, uint look_wait, uint way_mode, ai_path *path,
        uint job_uid);
    ai_action *NewSideLook(S_vector &pos, float unknown, uint duration, uint job_uid);
    ai_action *NewBackLook(S_vector &pos, uint duration, bool backwards, uint job_uid);
    ai_action *NewUnLink(uint unknown, uint job_uid);
    ai_action *NewRunCloserTo(C_actor *act, float dist, float end_dist, uint flags, uint way_mode, ai_path *path,
        uint job_uid);
    ai_action *NewFreeze(uint time, uint stage, uint job_uid);
    ai_action *NewMoveToCar(C_car *car, float dist, float end_dist, uint seat, uint flags, uint way_mode, ai_path *path,
        uint job_uid);
    ai_action *NewStepAway(C_actor *act, uint job_uid);
    ai_action *NewStrafe(C_actor *act, uint duration, uint flags, float radius, uint job_uid);
    ai_action *NewJump(uint flags, uint job_uid);
    ai_action *NewCornerLook(C_actor *act, uint flags, uint state, C_human::E_corner_view view, uint job_uid);
    ai_action *NewCornerCoverFire(C_actor *act, uint flags, uint state, C_human::E_corner_view view, uint job_uid);
    ai_action *NewCornerFire(C_actor *act, uint flags, uint state, C_human::E_corner_view view, uint job_uid);
    ai_action *NewCornerTakePos(C_actor *act, ai_seg_corner *corner, uint job_uid);
    ai_action *NewCornerFight(C_actor *act, ai_corner_hide_info *info, uint job_uid);
    ai_action *NewCrouchFight(C_actor *enemy, C_actor *entity, float range, uint flags, uint job_uid);
    ai_action *NewNormalFight(C_actor *enemy, C_actor *entity, float path_range, uint way_mode, uint job_uid);
    ai_action *NewBarricadeFight(C_actor *enemy, C_actor *entity, float value, float radius, uint job_uid);
    ai_action *NewFollowInRail(C_human *human, C_human *entity, uint job_uid);
    ai_action *NewPoliceAction(C_actor *act, uint mode, float value, uint way_mode, uint job_uid);
    ai_action *NewSearch(C_actor *act, float range, uint way_mode, uint job_uid);
    ai_action *NewKickDriver(C_human *human, float dist, float door_dist, uint way_mode, ai_path *path, uint job_uid);
    ai_action *NewHostileCoverage(C_actor *act, uint interval, std::vector<C_actor *> *actors, uint job_uid);
    ai_action *NewCarJump(uint flags, uint job_uid);
    ai_action *NewCarStop(C_actor *act, C_car *car, uint way_mode, S_vector &pos, uint job_uid);
    ai_action *NewCarAim(C_actor *act, C_car *car, uint way_mode, S_vector &pos, uint job_uid);
    ai_action *NewPoliceCall(uint phone, uint time, uint way_mode, ai_path *path, uint job_uid);
    ai_action *NewStrafeHim(C_human *human, uint flags, uint job_uid);
    ai_action *NewStrafeBeware(ai_fire_area *area, uint flags, uint job_uid);
    void AddJob(ai_action *action);
    void NewJob(ai_action *action);
    void AddModifier(ai_action *action);
    void NewModifier(ai_action *action);
    void AddIdle(ai_action *action);
    void NewIdle(ai_action *action);
    void AdoptModifiers(uint uid, uint parent);
    void AdoptIdles(uint uid, uint parent);
    void DeriveJob(ai_action *action);
    ai_action *GetJob();
    // The last job whose parent_id is 0, NULL for none (PS2 name)
    ai_action *GetBaseJob();
    void NextJob();
    void NextModifier();
    void NextIdle();
    bool hasIdle(ai_action *action);
    // Whether the entity has a job of the type, which the second parameter receives where it isn't NULL
    // (PS2 name)
    bool hasAction(uint type, ai_action **action, bool only_jobs);
    ai_action *GetJob(uint type);
    void SignalToChilds(uint signal, uint uid);

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    std::vector<ai_action *> &GetJobs()
    {
        return jobs;
    }
    std::vector<ai_action *> &GetIdles()
    {
        return idles;
    }
    std::vector<ai_action *> &GetModifiers()
    {
        return modifiers;
    }
};

// A value that changes at a rate for a time (PS2 ai_modifier), 0xc bytes: C_entity has three at 0xf1c, 0xf28 and
// 0xf34
struct ai_modifier
{
    float value;                        // 0x0 (the names are ours)
    float rate;                         // 0x4, a millisecond
    uint time;                          // 0x8, how long it still changes

    // ComputeAttitude's (the name is ours)
    float GetValue()
    {
        return value;
    }

    // Back to 1, unchanging (the name is ours)
    void Init()
    {
        value = 1.0f;
        rate = 0.0f;
        time = 0;
    }

    // Adds the rate for the time that passed, as much as is left (PS2 name; PS2 has it out of line, the PC's copy is
    // among this file's after actionTick)
    // FUNCTION: GAME 0x51afc0
    void Tick(uint dt)
    {
        if (time) {
            if (time <= dt) {
                value += time * rate;
                time = 0;
            } else {
                value += dt * rate;
                time -= dt;
            }
        }
    }
};

// A visual contact of the senses (PS2 ai_visual_contact, 0x18 bytes), the entity's sight of an actor: whoever sees
// fills in the time, the actor and the level (the members' names are ours)
struct ai_visual_contact
{
    uint first_time;                    // 0x0, the game's time the contact began (NewVisualCon copies time)
    uint time;                          // 0x4, the game's time of the last sighting
    int state;                          // 0x8, 0 for no contact, SENSE_CON_NEW or SENSE_CON_UPDATED
    C_actor *act;                       // 0xc, who is seen
    float level;                        // 0x10, how well, isVisible compares it with the entity's eyesight
    float level_change;                 // 0x14, the level's change smoothed over the sightings (3/4 old, 1/4 new)
};

// ai_visual_contact::state and ai_smell_contact::state (the names are ours)
#define SENSE_CON_NEW 1
#define SENSE_CON_UPDATED 2

// ai_sensors::UpdateVIS', UpdateSND's and UpdateSMELL's first parameter: what happened to a slot (the names are ours)
#define SENSE_UPDATE_NEW 0              // the slot index is a new contact
#define SENSE_UPDATE_CANCEL 1           // the slot index is cancelled
#define SENSE_UPDATE_CHANGED 2          // all the slots are looked at again

// ai_sound_contact::id's values, soundArena::SoundEmit's (the names are ours): C_human::Step's sound and the shots'
#define ARENA_SOUND_STEP 1
#define ARENA_SOUND_SHOT 2

// A sound an entity hears (PS2 ai_sound_contact), 0x20 bytes (soundArena::GetSounds' frame has them, and PS2's is too):
// GetSounds' of one of its sounds (the members' names are ours, after soundArena's)
struct ai_sound_contact
{
    S_vector pos;                       // 0x0
    uint time;                          // 0xc, the game's time the sound was emitted at
    uint id;                            // 0x10, its kind (ARENA_SOUND_*), 0 for no contact
    C_actor *act;                       // 0x14, who made it
    float level;                        // 0x18, how loud the entity hears it, up to 1
    float level_change;                 // 0x1c, the level's change smoothed over the sounds (NewSoundCon sets 0)
};

// A smell contact of the senses (PS2 ai_smell_contact), 0x1c bytes: AnalyzeBlob allocates one for a blob, NewSmellCon
// moves it into a slot with its blob, which the slot then deletes (Destroy, CancelSmellCon, UpdateSmellCon)
struct ai_smell_contact
{
    uint first_time;                    // 0x0, the game's time the contact began (NewSmellCon copies time)
    uint time;                          // 0x4, the game's time (AnalyzeBlob's)
    int state;                          // 0x8, 0 for no contact, SENSE_CON_NEW from AnalyzeBlob
    ai_blob *blob;                      // 0xc, where the actor was, which Sniff gives
    C_actor *act;                       // 0x10, the blob's actor
    float level;                        // 0x14, 1 from AnalyzeBlob
    float level_change;                 // 0x18, the change of the level, smoothed (NewSmellCon sets 0)
};

// ai_sensors' contacts of each sense
#define SENSE_NUM_CONTACTS 8

// How many contacts of each kind the senses keep, and the longest name in the saved game's record of an entity's parts
#define AISENSORS_CONTACTS 8
#define AIVISLOGS_ENTRIES 8
#define ENTITY_NAME_LEN 0x20

// The entity's senses (PS2 ai_sensors), C_entity's 0xbb4, 0x2d4 bytes: three arrays of eight contacts, one for each
// sense, and for each the lowest and the highest level among them with their slots, which the Update functions keep
// (the names are ours; the lowest is the slot that a new contact takes)
class ai_sensors
{
private:
    ai_visual_contact visual[SENSE_NUM_CONTACTS];   // 0x0
    ai_sound_contact sound[SENSE_NUM_CONTACTS];     // 0xc0
    ai_smell_contact smell[SENSE_NUM_CONTACTS];     // 0x1c0
    C_entity *owner;                    // 0x2a0, Init's
    float visual_min;                   // 0x2a4
    float sound_min;                    // 0x2a8
    float smell_min;                    // 0x2ac
    float visual_max;                   // 0x2b0
    float sound_max;                    // 0x2b4
    float smell_max;                    // 0x2b8
    uint visual_min_i;                  // 0x2bc, the slots of the six levels
    uint sound_min_i;                   // 0x2c0
    uint smell_min_i;                   // 0x2c4
    uint visual_max_i;                  // 0x2c8
    uint sound_max_i;                   // 0x2cc
    uint smell_max_i;                   // 0x2d0

public:
    // PS2 names. The has... functions return the contact's slot, -1 for none.
    int hasVisualCon(C_actor *act);
    int hasSoundCon(C_actor *act, uint id, bool any_id);
    int hasSmellCon(C_actor *act);
    void NewVisualCon(ai_visual_contact *con);
    void UpdateVisualCon(int i, ai_visual_contact *con);
    void CancelVisualCon(C_actor *act);
    void UpdateVIS(uint what, uint i);
    // A sound heard, and one of an actor's no longer heard, which soundArena::GetSounds gives
    void NewSoundCon(ai_sound_contact *con);
    void UpdateSoundCon(int i, ai_sound_contact *con);
    void CancelSoundCon(C_actor *act, uint id);
    void UpdateSND(uint what, uint i);
    void NewSmellCon(ai_smell_contact *con);
    void UpdateSmellCon(int i, ai_smell_contact *con);
    void CancelSmellCon(C_actor *act);
    void UpdateSMELL(uint what, uint i);
    void Init(void *owner);
    void Destroy();
    bool isVisible(C_actor *act);
    bool isHearable(C_actor *act, uint id, bool any_id);
    bool isSmellable(C_actor *act, uint time);
    // Where the actor is, and the way it went (pos and dir may be NULL), when the entity smells it (or always, for an
    // entity with ESCRIPTF_PODVADIM_JAK), and when the blob's time and flags
    bool Sniff(C_actor *act, S_vector *pos, S_vector *dir, uint *time, uint *flags);
    // Where the sound came from and its time
    bool Hear(C_actor *act, S_vector *pos, uint *time, uint id);
    ai_smell_contact *AnalyzeBlob(ai_blob *blob);

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    ai_visual_contact &GetVisual(int index)
    {
        return visual[index];
    }
    ai_sound_contact &GetSound(int index)
    {
        return sound[index];
    }
    ai_smell_contact &GetSmell(int index)
    {
        return smell[index];
    }
};

// What the entity has seen (PS2 ai_vis_logs), C_entity's 0xb04, 0xb0 bytes: Init clears its eight entries and keeps
// its owner last
// ai_vis_logs's slots with none (the name is ours): the distance of an empty entry, which GetLog's 666 equals
#define VISLOG_NONE 666
#define VISLOG_ENTRIES 8                // the characters it watches at once
#define VISLOG_BONES 6                  // the bones of VisBoneNames Tick looks at in turn

// One of the characters the entity watches (the names are ours), 0x14 bytes
struct ai_vis_entry
{
    uint next_time;                     // 0x0, the game's time Tick looks at the actor again at
    float distance;                     // 0x4, how far it is, VISLOG_NONE for an empty entry
    uint visible_bits;                  // 0x8, the bones of VisBoneNames the last looks saw (bit n for bone n)
    uint bone;                          // 0xc, the bone Tick looks at next, 5 from Init so that it starts with 0
    C_actor *actor;                     // 0x10, NULL for an empty entry
};

class ai_vis_logs
{
    friend class C_entity;
private:
    ai_vis_entry entries[VISLOG_ENTRIES];  // 0x0
    uint tick_time;                     // 0xa0, the game's time Tick looks at the actors again at (a second apart)
    uint corpse_time;                   // 0xa4, the same for the corpses it looks at (two seconds apart)
    // 0xa8, the index of the entry AddEntity added with its flag (the player's, as Tick passes it), which it keeps
    // others from taking, VISLOG_NONE for none
    int locked_entry;
    C_entity *owner;                    // 0xac

public:
    // PS2 names. The PC has no TickCorpses: PS2's separate function is the end of Tick here (they share the head
    // position and the time)
    void Init(void *owner);
    bool AddEntity(void *entity, float distance, bool lock);
    void DelEntity(void *entity, bool unlock);
    void Tick();

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    ai_vis_entry &GetEntry(int index)
    {
        return entries[index];
    }
};

// ai_character_log::relation, what the character is to the entity (the names are ours): Event takes it from the
// factions of both (C_entity::faction, the player's 0) for a new log, a hit makes a friend an enemy (or the third, when
// it angers the entity less) and the other two enemies
#define LOGREL_FRIEND 0                 // C_entity::Hit leaves out its hits
#define LOGREL_ENEMY 1                  // cbHitInfo tells the entity's hits of it (ENTITY_EVENT_HIT_ENEMY)
// the police's relation to everyone, the friends' to factions 5 and 6, a friend who angers a little (EventHit 1.125);
// exposure 0.5/0.75/1 (EXPOSURE_TABLE); turns enemy when it hits; CanSafeShoot spares it (the name is a guess)
#define LOGREL_SUSPECT 2
// Event's default for unknown factions, ai_vis_logs::Tick's for one it sees; exposure 0/0.25/0.5 (dangerous only
// aiming or shooting); turns enemy when it hits (the name is a guess)
#define LOGREL_NEUTRAL 3

// What ENTITY_EVENT_ATTACKED and ENTITY_EVENT_HIT_ENEMY pass (PS2 ai_event_hit): the PC's senders pass a float (the
// name is ours)
struct ai_event_hit
{
    float damage;                       // 0x0
};

// A log of another character (PS2 ai_character_log), 0x54 bytes (PS2's too), which ai_logs::Tick and Event keep: an
// encounter begins with an event (contact_time), each event or sense pushes its end on (contact_end), and Tick ends it
// then (the names are ours)
struct ai_character_log
{
    C_actor *character;                 // 0x0, whom the log is of
    // 0x4, how many encounters began, VISLOG_NONE (666) once the character is dead or gone, which the corpses' pass of
    // ai_vis_logs::Tick and GetMaxDeathCharacter take and the other GetMax*'s leave out
    uint encounters;
    // 0x8, LOGREL_*, which StateSwitcher switches on: BewareCrossFire takes LOGREL_ENEMY for the player's,
    // ai_vis_logs::Tick LOGREL_NEUTRAL for one it sees
    uint relation;
    float damage_dealt;                 // 0xc, the entity's hits of the character in the encounter (EventEnemyHit)
    float damage_taken;                 // 0x10, the character's hits of the entity in the encounter (EventHit)
    // 0x14, what angers the entity at the character besides the danger: its hits of the entity's friends
    // (EventFriendHit), a dog of it (500) or a stranger crowding the entity (5, ENTITY_EVENT_AVOID), a corpse of the
    // entity's kind it was close to (ai_vis_logs::Tick's 50; the name is a guess)
    float provocation;
    // 0x18, the game's time the encounter began, 0 for none; for a dead character the time the entity learned of
    // its death (ai_logs::Tick, ENTITY_EVENT_SEE_CORPSE)
    uint contact_time;
    uint contact_end;                   // 0x1c, the game's time it ends, 0 for none
    uint event_time;                    // 0x20, the game's time of the last event about the character
    uint seen_time;                     // 0x24, the game's time the entity last saw the character (isVisible)
    uint heard_time;                    // 0x28, the time it was last heard (PS2's)
    uint smelled_time;                  // 0x2c, the time it was last smelled (PS2's)
    uint armed_time;                    // 0x30, the time it was last seen armed (PS2's, GetAimingWeight's)
    // 0x34, the game's time the character last shot where the entity saw or heard it (GetShootingWeight's)
    uint shot_time;
    uint tick_time;                     // 0x38, the game's time of Tick's next look at the senses, 250 ms on
    // 0x3c, the encounter's hits taken less the hits dealt, a tenth for each second it lasts so far (Tick), the
    // average at its start
    float damage_rate;
    float damage_rate_avg;              // 0x40, the encounters' average, a quarter of the last one's added each time
    // 0x44, how much the character's weapons count, 1 and more by damage_rate and the entity's morale, clamped at 0
    // (ComputeAttitude's; the name is a guess)
    float hostility;
    // 0x48, how much the character endangers the entity (GetMaxOhrozeni's; the hostile coverage weighs the cover by
    // it); for a dead one how much the death weighs (ENTITY_EVENT_SEE_CORPSE's, GetMaxDeathCharacter's)
    float ohrozeni;
    float anger;                        // 0x4c, how angry the entity is with it (GetMaxAngryCharacter's)
    float fear;                         // 0x50, how much the entity fears it (GetMaxFearCharacter's)

    // PS2 names, the PC's in jp_ai_actor_history.cpp (the parameters' names are ours): a new log of the character,
    // and the events: the character hit the entity, the entity hit it, it hit a friend, the entity sees it or loses
    // it, and hears it
    void NewContact(C_actor *act, uint relation);
    void EventHit(ai_event_hit *hit);
    void EventEnemyHit(ai_event_hit *hit);
    void EventFriendHit(float *damage);
    void EventVisualCon(bool see);
    void EventSoundCon();
};

// What the entity remembers of the other characters (PS2 ai_logs, jp_ai_actor_history.cpp's), C_entity's 0xe88, 0x34
// bytes
class ai_logs
{
    friend class C_entity;
private:
    uchar unknown_0[0x20];              // 0x0, which Init clears and the saved game keeps; nothing reads them
    std::vector<ai_character_log> logs; // 0x20
    C_entity *owner;                    // 0x30, Init's

public:
    // PS2 names, the PC's in jp_ai_actor_history.cpp (the parameters' names are ours): its owner kept, the logs'
    // tick, what the entity remembers of the actor by the event it gets, how much the character's aiming and its
    // shots count (1.25 fading in 5 s and 20 s), the danger, the anger and the fear computed, whether it has a log of
    // the actor (its relation into relation), the log of the actor (NULL for none), the logs of the character the
    // entity is angriest with, fears most, and whose death it takes hardest (NULL for none), the most danger of one,
    // the actor forgotten, and the encounters with the characters far away ended
    void Init(void *owner);
    void Tick();
    void Event(C_actor *act, uint id, void *data);
    float GetAimingWeight(ai_character_log *log);
    float GetShootingWeight(ai_character_log *log);
    void ComputeAttitude(ai_character_log *log);
    bool hasLog(C_actor *act, uint *relation);
    ai_character_log *GetLog(C_actor *act);
    ai_character_log *GetMaxAngryCharacter();
    ai_character_log *GetMaxFearCharacter();
    ai_character_log *GetMaxDeathCharacter();
    float GetMaxOhrozeni();
    void Destroy(C_actor *act);
    void LooseDistant();

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours): PS2 clears
    // the vector itself
    // FUNCTION: GAME 0x47ba20
    void Clear()
    {
        logs.clear();
    }

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    std::vector<ai_character_log> &GetLogs()
    {
        return logs;
    }
};

// The entity's character (PS2 ai_character), C_entity's 0xebc, 0x28 bytes: Init sets its nine values and keeps its
// owner last
class ai_character
{
    friend class C_entity;
private:
    int unknown_0;                      // 0x0, Init's 0, saved and loaded, read by nothing
    float intelligence_bonus;           // 0x4, GetInteligence's
    float morale_bonus;                 // 0x8, GetMoralka's
    int unknown_c;                      // 0xc, as unknown_0
    float aggresivity_bonus;            // 0x10, GetAgresivita's
    float sight_bonus;                  // 0x14, GetZrak's
    float hearing_bonus;                // 0x18, GetSluch's
    int unknown_1c;                     // 0x1c, as unknown_0
    int unknown_20;                     // 0x20, as unknown_0
    C_human *owner;                     // 0x24

public:
    // PS2 names: Czech for morale, intelligence, aggressiveness, sight and hearing
    void Init(void *owner);
    float GetMoralka();
    float GetInteligence();
    float GetAgresivita();
    float GetZrak();
    float GetSluch();
};

// ai_fight_modes' modes (the names are ours), by value: Select starts the job of each, 3 and 4 have none
#define FIGHTMODE_NORMAL 0              // NewNormalFight's (PS2's Tick also takes it for an entity without a weapon)
#define FIGHTMODE_CROUCH 1              // NewCrouchFight's
#define FIGHTMODE_CORNER 2              // NewCornerFight's, from the cover ai_wayfind::FindCORNERNEAR finds
#define FIGHTMODE_UNKNOWN_3 3           // Tick gives it priority 0 and Select starts nothing: never chosen
#define FIGHTMODE_UNKNOWN_4 4           // as FIGHTMODE_UNKNOWN_3
#define FIGHTMODE_NONE 5                // nothing chosen: Select clears the jobs
#define FIGHTMODES 6

// One way of fighting (the name is ours), 0x34 bytes: ai_fight_modes has FIGHTMODES of them
struct ai_fight_mode
{
    // 0x0, what Tick weighs the four values it is given by, and the fifth (0x10) what Hit weighs the hits by (the
    // names are ours): five, as ENTITY_NAROHYSEVYSER clears them in a loop (PS2's)
    float weight[5];
    float score;                        // 0x14, Tick's
    float hit_stat;                     // 0x18, the hits taken in the mode (Hit; Tick takes it off the score)
    float priority;                     // 0x1c, which Tick sets by the mode's conditions and the times below
    uint last_time;                     // 0x20, the game's time the mode was left at
    float preffer;                      // 0x24, PrefferMode's amount
    uint preffer_time;                  // 0x28, the game's time PrefferMode was called at
    bool finish_requested;              // 0x2c, RequestFinishMode's, which ModeMustFinish clears
    ai_corner_hide_info *corner_info;   // 0x30, the corner mode's (NULL for the others)
};


// The entity's ways of fighting (PS2 ai_fight_modes), C_entity's 0xf64, 0x150 bytes
class ai_fight_modes
{
    friend class C_entity;
private:
    ai_fight_mode modes[FIGHTMODES];    // 0x0
    uint mode;                          // 0x138, FIGHTMODE_*: the one chosen (FIGHTMODE_NONE from Invalidate; the names are ours)
    uint prev_mode;                     // 0x13c, the one before
    uint cycle;                         // 0x140, the mode Tick looks at now: one each time, round the six
    uint next_time;                     // 0x144, the game's time of its next look, 500 ms after (0 for six at once)
    C_actor *enemy;                     // 0x148, SetEnemy's
    C_entity *owner;                    // 0x14c, Init's

public:
    // PS2 names
    void Init(void *owner);             // 0x52ea10
    void Destroy();
    void SetEnemy(C_actor *act);
    void Invalidate();
    void Tick(float *situation);
    void Hit(float amount, bool decrease);
    void Select();
    float GetHitStat(uint mode);
    void PrefferMode(uint mode, float amount);
    void FinishMode();
    void RequestFinishMode(uint mode);
    bool ModeMustFinish(uint mode);
    void ForceMode(uint mode, C_actor *act);

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    C_actor *GetEnemy() const
    {
        return enemy;
    }
};

// ai_talk_slot::flags (the names are ours, by value except the first two)
#define TALKF_ACTIVE 0x1                // Tick says its line when the time comes
#define TALKF_ONCE 0x2                  // then clears TALKF_ACTIVE
#define TALKF_SAID 0x8                  // Say asked for it this frame, which NewFrame clears
#define TALKF_AUTO_ONCE 0x20            // Tick sets it with TALKF_ONCE on a repeating slot Say didn't ask for this
                                        // frame (one last line), Say clears both (the name is a guess)

// Say's flags (the names are ours)
#define SAYF_ONCE 0x2                   // the slot's TALKF_ONCE
#define SAYF_RANDOM_DELAY 0x4           // the first line comes after delay + rnd(delay_range) + 2 * delay_range
#define SAYF_FORCE 0x10                 // takes a slot with the type, active or not
#define SAYF_FREE 0x40                  // takes a slot with the type that isn't active

// What one kind of speech picks from (the name is ours): the voice numbers first to first + count - 1, which
// ai_talkman::Tick gives NewScream
struct ai_talk_sounds
{
    uint type;                          // 0x0, the entry's number
    uint first;                         // 0x4
    uint count;                         // 0x8
};

// A line the entity says again and again (the name is ours), 0x24 bytes: ai_talkman has four
struct ai_talk_slot
{
    uint flags;                         // 0x0, TALKF_*
    uint type;                          // 0x4, Say's first parameter: the entry of the speech table
    uint last_sound;                    // 0x8, the voice Tick said last
    int delay;                          // 0xc, Say's second parameter: the time between two lines
    uint delay_range;                   // 0x10, Say's third: how much it varies (a half either way)
    uint last_time;                     // 0x14, the game's time of the last line
    uint next_time;                     // 0x18, the game's time of the next
    uint probability;                   // 0x1c, in per cent, that the line is said
    int priority;                       // 0x20, the voice's: a higher one takes a slot another line holds
};
#define AITALK_SLOTS 4
// What the entity says (PS2 ai_talkman), C_entity's 0x10cc, 0x98 bytes
class ai_talkman
{
    friend class C_entity;
private:
    bool enabled;                       // 0x0, Init's: false and Tick says nothing (the name is ours)
    ai_talk_slot slots[AITALK_SLOTS];   // 0x4
    C_human *owner;                     // 0x94, Init's

public:
    // PS2 names
    void Tick();
    void Say(uint type, uint delay, uint delay_range, uint first_delay, uint first_delay_range, uint probability,
        uint flags);
    void Init(void *owner);
    void NewFrame();

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    ai_talk_slot *GetSlots()
    {
        return slots;
    }
};

// The directions around a place and how well they are watched (PS2 ai_space_coverage), at least 0x5c bytes: a fight's
// parameters hold one (the names are ours)
class ai_space_coverage
{
    friend class C_entity;
private:
    S_vector pos;                       // 0x0, where Compute took it, which Tick follows (the names are ours)
    float coverage[8];                  // 0xc, how well each direction (Dir8TableN's) is watched
    float preffer[8];                   // 0x2c, Preffer's, which Tick adds to coverage
    uint next_time;                     // 0x4c, the game's time Tick looks again at
    uint space;                       // 0x50, TestSpace8RExt's bits: the directions that are space
    float threshold;                   // 0x54, what TestSpace8RExt gave besides
    uint dir;                           // 0x58, the direction Tick was given last (666 from Compute)

public:
    // PS2 names
    void Compute(S_vector &pos);
    void Tick(S_vector &pos, S_vector &dir);
    uint GetLook(S_vector &dir);
    void Preffer(S_vector &dir, float amount, bool add);
};

// AIACTION_HOSTILECOVERAGE's parameters, 0x84 bytes: watches the directions around the entity against the
// hostile actors (the states' names are ours)
#define HOSTILECOVERAGE_STATE_NEW 0     // a new direction: turns to it
#define HOSTILECOVERAGE_STATE_POSE 1    // aims a pose at it
#define HOSTILECOVERAGE_STATE_POSE_TURNED 2 // the same, after the turn
#define HOSTILECOVERAGE_STATE_LOOK 3    // looks at it
#define HOSTILECOVERAGE_STATE_WATCH 4   // waits for the next direction
struct ai_hostilecoverage_params
{
    ai_space_coverage coverage;         // 0x0
    S_vector look_dir;                  // 0x5c, the direction GetLook gave (the name is ours)
    uint next_time;                     // 0x68, the game's time the next look is chosen at
    uint interval;                      // 0x6c, the time between two choices (and its random part's size)
    uint look;                          // 0x70, the direction GetLook gave last
    int state;                          // 0x74
    float look_dot;                     // 0x78, the dot product of the entity's direction and look_dir
    C_actor *entity;                    // 0x7c, NewHostileCoverage's actor
    std::vector<C_actor *> *actors;     // 0x80, the hostile actors (NewHostileCoverage's vector)
};

// An actor that passes through the entity (PS2 ai_ghost_actor), 0x1c bytes (Init's and Reset's copies)
struct ai_ghost_actor
{
    S_vector pos;                       // 0x0, where the actor was when it was added
    uint time;                          // 0xc, the game's time it stays until (Add's)
    float radius_sq;                       // 0x10, the square of the distance it stays within (Add's; the names are ours)
    C_actor *act;                       // 0x14
    tDynamicCollObject *coll;           // 0x18
};

// The actors that pass through the entity (PS2 ai_ghost), C_entity's 0x1268, 0x14 bytes

class ai_ghost
{
    friend class C_entity;
private:
    std::vector<ai_ghost_actor> actors; // 0x0 (the names are ours)
    bool changed;                    // 0x10

public:
    // PS2 names
    void Add(C_actor *act, tDynamicCollObject *obj, uint time, float radius);
    void AddHuman(C_human *human, uint time, float radius);
    void Init();
    void Reset();
    void Invalidate(C_actor *act);

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    void SetChanged(bool b)
    {
        changed = b;
    }
};

// A lock of a substate (PS2 ai_substate_lock), 0xc bytes: C_entity's vector at 0x10b4 (LockSubstate's)
struct ai_substate_lock
{
    uint state;                         // 0x0, the entity state it holds (ForceAI's first parameter; the name is ours)
    uint substate;                      // 0x4, ForceAI's second parameter (the name is ours)
    float time;                         // 0x8, ForceAI's last parameter (the name is ours)
};


// C_entity::action_flags' bits (the names are guesses, after actionsTick): set before each actionTick and cleared by
// the cases that move the entity, actionsTick calls Do_Breath at the end only while it is still set; the caller forces
// the jobs even where the human isn't ready (and a tick later it is remembered in the fourth bit, which clears both)
#define ACTIONSF_BREATHE 0x1
#define ACTIONSF_UNKNOWN_2 0x2          // actionsTick clears it every tick; nothing sets it
#define ACTIONSF_FORCED 0x4
#define ACTIONSF_FORCED_BEFORE 0x8

// C_entity::ai_flags's bits (the names are ours): HUMAN_RETURNFROMPANIC sets the first with a zero parameter and clears
// it with a nonzero one (PS2's ForceScript tests it); PS2's StateSwitcher does nothing while the second
// is set, which GROUP_DISBAND sets for the members without a car and clears when they go free
#define ENTITYF_NORETURNFROMPANIC 0x1
#define ENTITYF_NOSTATESWITCH 0x2
// C_entity::ai_state_flags's (the name is a guess): Death and ENTITY_EVENT_DISMISS set it (PS2's too, and PS2's police
// action TakZnovuDoToho, "so, into it again", clears it for its members); a living entity of the police's faces whose
// human_type is 4 goes once it has it (C_shvestky::TickDoRiciActors)
#define AISTATEF_DISMISSED 0x8
// Set by ENTITY_EVENT_IN_FIRE_LINE (nothing reads it in this file; the name is ours, by value)
#define AISTATEF_IN_FIRE_LINE 0x20
// BewareCrossFire's (the names are ours, by value): the first is set while a shooter threatens the entity and the
// second is cleared with it, the second tells it was shot at lately (the name is a guess)
#define AISTATEF_IN_FIRE_AREA 0x10

// The version of the saved game's data C_entity::SaveGameSave writes after C_human's and C_program's, the only one
// SaveGameLoad takes (the name is ours)
#define ENTITY_SAVEGAME_VERSION 1

// What C_entity::ai_state adds to the state (the names are ours): GetAIState and GETENEMYAISTATE take them off. The
// stopped one VseckyUbozakyStopni adds and VseckyUbozakyRozejdi takes off (AI only breathes; PS2's NeserADejchej adds
// it too), the blocked one SedniNaPrdelASledujKino adds and VzbudSeUzSouTitulky takes off (AI returns at or above it)
#define ENTITY_STATE_STOPPED 10000
#define ENTITY_STATE_BLOCKED 666
// locked_state's value for no locked state (the name is ours; PS2's hasLockedState compares it with 666)
#define ENTITY_STATE_NONE 666

// C_entity::ai_state's values (the names are ours, after the scripts' words of ENTITY_SETSTATE and ENTITY_LOCKSTATE, or
// by value): 0 is the script's (ForceScript sets it, ForceAI leaves it), the others ForceAI's: StateSwitcher's 2 for
// the entity that sees a character die, 3 the fight, 4 the fear (ForceScript tests it against the flag
// HUMAN_RETURNFROMPANIC sets), 6 a police officer's (Event's police events test it, PS2's the same)
#define ENTITY_STATE_SCRIPT 0
#define ENTITY_STATE_1 1                // only ForceAI compares it; nothing sets the state 1
#define ENTITY_STATE_HOSTILE 2
#define ENTITY_STATE_FIGHT 3
#define ENTITY_STATE_PANIC 4
#define ENTITY_STATE_POLICE 6

// C_entity::faction's values, what GameInit takes from human_type (the names are guesses; 3 and 5 are by value; the
// player's own is 0 in the logs' relations too)
#define ENTITY_FACTION_FRIEND 0             // HUMAN_TYPE_FRIEND's
#define ENTITY_FACTION_DEFAULT 1            // every other human_type
#define ENTITY_FACTION_POLICE 2             // HUMAN_TYPE_POLICE's
#define ENTITY_FACTION_3 3                  // human_type 8 (the missions' data only): friend with the police and itself
#define ENTITY_FACTION_MAFIOSO 4            // HUMAN_TYPE_MAFIA's
#define ENTITY_FACTION_5 5                  // human_type 0x20 (the missions' data only): friend with itself
#define ENTITY_FACTION_ARMED_DRIVER 6       // HUMAN_TYPE_CIVILIAN_ARMED's, the armed driver thrown out of a car

// C_entity::Event's events (the names are ours, from what the PC's and PS2's Event do with them, and from their
// senders); Event does nothing with 1 to 6, 0xa, 0x14, 0x16, 0x19 and 0x1a.
// The entity attacked, by the actor (the data a float)
#define ENTITY_EVENT_ATTACKED 0x0
// The attacked entity's group hears of it (PS2's UnderAttack), with a float: ENTITY_NASERSE and
// ENTITY_GROUP_CHCIPNI_HAJZLE send it, ai_group::Event too (only the logs take it)
#define ENTITY_EVENT_UNDER_ATTACK 0x1
// The entity hit an enemy, the actor (cbHitInfo, with a float)
#define ENTITY_EVENT_HIT_ENEMY 0x2
// ai_sensors': the entity sees an actor, loses sight of it, hears a shot or a step of it
#define ENTITY_EVENT_SEE 0x3
#define ENTITY_EVENT_LOST_SIGHT 0x4
#define ENTITY_EVENT_HEAR_SHOT 0x5
#define ENTITY_EVENT_HEAR_STEP 0x6
// The entity steps away from the actor, as a modifier of its job whatever it does (ENTITY_EVENT_STEP_AWAY's is the
// same for a following one only)
#define ENTITY_EVENT_AVOID 0x7
// C_human::MovementIntern sends it to an entity the player's move runs into: PS2's Event makes the entity step away
// (ai_action_manager::NewStepAway)
#define ENTITY_EVENT_STEP_AWAY 0x8
// The entity strafes (NewStrafe's 1 s, 0.5 as the job's parameter), what C_human's hits would send
#define ENTITY_EVENT_STRAFE 0x9
#define ENTITY_EVENT_INIT 0xa           // GameInit sends it to the entity itself; Event does nothing with it
// The data is an ai_blob, which the senses take as a smell contact (PS2's NewSmellCon) and the entity deletes: the
// fights' Tick sends it with the target of the entity's fighting party (PS2's ai_group::GetSniff and the entity's
// Process too)
#define ENTITY_EVENT_SNIFF 0xb
// The police's: the entity leaves its action (with the officers' car stopped, if it was the first member), it shoots
// or arrests the actor (the action's target, with SpawnPolice's states), is set to the state 5 or 4, or is told to
// leave it where it has no car; ENTITY_EVENT_POLICE_CALL has the entity call (NewPoliceCall) the actor the data's first
// dword names; _PATROL keeps a patrol's actions waiting a second, _RELEASE tells the colonel the officer takes the
// actor off (PS2's PlukovnikuRadsiHoSejmemNebudemSeSrat)
#define ENTITY_EVENT_POLICE_LEAVE 0xc
#define ENTITY_EVENT_POLICE_KILL 0xd
#define ENTITY_EVENT_POLICE_ARREST 0xe
#define ENTITY_EVENT_POLICE_GET_OUT 0xf
#define ENTITY_EVENT_POLICE_TO_CAR 0x10
#define ENTITY_EVENT_POLICE_NOCAR 0x11
#define ENTITY_EVENT_POLICE_CALL 0x12
// Sets AISTATEF_DISMISSED: C_shvestky::Tick sends it to the entities of a road block that ends
#define ENTITY_EVENT_DISMISS 0x13
// SpawnPolice sends it to the entity itself with the human it spawns for (the name is a guess)
#define ENTITY_EVENT_SPAWN_POLICE 0x14
// C_human::Do_ThrowCocotFromCar sends it to an entity the player throws out of its car
#define ENTITY_EVENT_THROWN_FROM_CAR 0x15
// ai_vis_logs::Tick sends it to an entity that sees a corpse of another entity (the name is a guess)
#define ENTITY_EVENT_SEE_CORPSE 0x16
#define ENTITY_EVENT_POLICE_PATROL 0x17
#define ENTITY_EVENT_POLICE_RELEASE 0x18
// AISTATEF_IN_FIRE_LINE is set
#define ENTITY_EVENT_IN_FIRE_LINE 0x1b

// The parameters of the entity's script commands, which C_entity::DecodeParams allocates as S_instruction::params for
// C_entity::Process (the names are ours). A command whose parameters are all integers has an int[] of them.

// ENTITY_MOVE's: where to (the web node's id, or a register's) and whether to run
struct S_entity_move_params
{
    S_operand node;                     // 0x0
    bool run;                           // 0x8, RUN
};

// ENTITY_ACTION_RUNAWAY's and ENTITY_MOVE_TO_FRAME's flags (the names are ours)
#define RUNAWAYF_RETURN 0x8
#define MOVETOFRAMEF_RUN 0x1

// An integer, flags and a float: ENTITY_ACTION_RUNAWAY's
struct S_entity_flags_params
{
    int value;                          // 0x0
    uint flags;                         // 0x4
    float distance;                     // 0x8
};

// ENTITY_ACTION_STRAFE's flags (the names are ours, after the scripts' words)

// ENTITY_ACTION_STRAFE's
struct S_entity_strafe_params
{
    uint flags;                         // 0x0, STRAFEF_*
    float time;                         // 0x4
};

// ENTITY_ACTION_JUMP's flags

// ENTITY_CAR_HUNT's how (the names are ours, after the scripts' words)
#define CARHUNT_SLEDOVANI 0x100
#define CARHUNT_ROBERTEK 0x200
#define CARHUNT_BOKOVKA 0x400
#define CARHUNT_ZPET_NI_KROK 0x800

// ENTITY_CAR_HUNT's: the car's and the target's actor registers, how, for how long (15000 at first), the factor in
// percent (100 at first) and the float register for the outcome (666 for none)
struct S_entity_car_hunt_params
{
    int car_reg;                        // 0x0
    int target_reg;                     // 0x4
    uint how;                           // 0x8, CARHUNT_*
    uint time;                          // 0xc
    uint factor;                        // 0x10
    int result_reg;                     // 0x14
};

// ENTITY_CAR_ESCAPE's: the car's and the pursuer's actor registers, a frame register, STOP, the speed (30 at first),
// the distance (1000) and a factor (1)
struct S_entity_car_escape_params
{
    int car_reg;                        // 0x0
    int target_reg;                     // 0x4
    int frame_reg;                      // 0x8
    int stop;                           // 0xc, STOP
    float speed;                        // 0x10
    float dist;                         // 0x14
    float factor;                       // 0x18
};

// ENTITY_CAR_MOVETO's flags (the name is ours, after the script's word)
#define CARMOVETOF_NATVRDO 0x200000

// ENTITY_CAR_MOVETO's: the car's actor register, the frame register of the place, VZAD (backwards), STOP and the
// flags
struct S_entity_car_moveto_params
{
    int car_reg;                        // 0x0
    int frame_reg;                      // 0x4
    int back;                           // 0x8, VZAD
    int stop;                           // 0xc, STOP
    uint flags;                         // 0x10, CARMOVETOF_*
};

// ENTITY_SETSTATE's and ENTITY_LOCKSTATE's states and substates (the names are ours, after the scripts' words: PANIC_FREEZE,
// HOSTILE_SEARCH, FIGHT_GUARD, ...; SLEEP's state has no word)
#define ENTITY_SUB_SLEEP 2              // of ENTITY_STATE_SCRIPT
#define ENTITY_SUB_HOSTILE_SEARCH 0
#define ENTITY_SUB_HOSTILE_HOSTILE 2
#define ENTITY_SUB_PANIC_RUNAWAY 0
#define ENTITY_SUB_PANIC_FREEZE 1
#define ENTITY_SUB_FIGHT_DOGFIGHT 0
#define ENTITY_SUB_FIGHT_GUARD_NOHOSTILE 5
#define ENTITY_SUB_FIGHT_GUARD 6
#define ENTITY_SUB_FIGHT_GUARD_STAND 7
#define ENTITY_SUB_FIGHT_PARTY 8          // the party's car decides (the name is a guess)
#define ENTITY_SUB_SCRIPT 0             // of ENTITY_STATE_SCRIPT: the script runs (ScriptSwitch's first)

// ENTITY_STATE_POLICE's substates (the names are guesses, after what AI does in each)
#define ENTITY_SUB_POLICE_IDLE 0        // breathes
#define ENTITY_SUB_POLICE_BARRICADE 1        // runs its jobs
#define ENTITY_SUB_POLICE_FIGHT 2       // fights the action's suspect on foot
#define ENTITY_SUB_POLICE_FIRE 3        // fires at him
#define ENTITY_SUB_POLICE_TO_CAR 4      // goes to the action's car
#define ENTITY_SUB_POLICE_GET_OUT 5     // out of the car, on to the substate the action's state asks for
#define ENTITY_SUB_POLICE_IN_CAR 6      // waits in the car
#define ENTITY_SUB_POLICE_ACTION 7       // SpawnPolice's: runs its jobs until none is left
#define ENTITY_SUB_POLICE_RIDE 8        // rides along with the action's car
#define ENTITY_SUB_POLICE_CALL 9        // sends the kill or arrest event, or leaves, by what it last saw

// ENTITY_LOCKSTATE's lock, S_entity_state_params::lock (the names are ours, after the script's NOW and UNLOCK;
// ENTITY_SETSTATE's is always unlocked)
#define ENTITY_LOCK_NONE 0
#define ENTITY_LOCK_NOW 1
#define ENTITY_LOCK_UNLOCK 2

// ENTITY_ACTION_MOVE's way to the place, its second parameter (the names are ours, after the script's words)
#define FINDFX_SHORTEST 0
#define FINDFX_CORNERNEAR 1

// ENTITY_ENTER_DOOR's second parameter, CLOSE (the name is ours)
#define ENTERDOORF_CLOSE 1

// ENTITY_GROUP_ADD's third parameter: RECEIVE and CAST (the names are ours, after the script's words)
#define GROUPADD_RECEIVE 1
#define GROUPADD_CAST 2

// ENTITY_DEBUG_GRAPHS' first parameter (the names are ours, after the script's words)
#define DEBUGGRAPH_PREFFERS 1
#define DEBUGGRAPH_CORNERS 2
#define DEBUGGRAPH_CROUCH 3
#define DEBUGGRAPH_HITSTAT 4

// ENTITY_SETSTATE's and ENTITY_LOCKSTATE's: the state, its substate, the lock and a time
struct S_entity_state_params
{
    int state;                          // 0x0
    int substate;                       // 0x4
    int lock;                           // 0x8, ENTITY_LOCK_*
    float time;                         // 0xc
};

// The entity commands' parameters, which C_entity::DecodeParams allocates (the names are ours)
struct S_entity_talk_params             // ENTITY_TALK
{
    int reg;                            // 0x0, the actor register, -1 for the entity itself
    uint speech;                        // 0x4
    uint kind;                          // 0x8
};

struct S_entity_usecar_params           // ENTITY_USECAR
{
    int reg;                            // 0x0, the car's actor register, out of range to get out of the car
    int seat;                           // 0x4
};

struct S_entity_compareowner_params     // COMPAREOWNERWITH
{
    int reg;                            // 0x0
    int value_same;                     // 0x4
    int value_other;                    // 0x8
};

struct S_entity_move_to_car_params      // ENTITY_MOVE_TO_CAR
{
    int reg;                            // 0x0
    uint seat;                     // 0x4
    int run;                      // 0x8
};

struct S_entity_action_move_params      // ENTITY_ACTION_MOVE
{
    ushort node;                        // 0x0, the web node's id
    uint mode;                     // 0x4
};

struct S_entity_action_follow_params    // ENTITY_ACTION_FOLLOW
{
    int reg;                            // 0x0
    uint flags;                         // 0x4
    int frame_reg;                      // 0x8
    float dist;                    // 0xc
};

// The parameters of the entity's script commands (C_entity::DecodeParams's), named by the command after PS2 where
// they have more than a number: the registers' indices are unsigned (Process compares them with the registers' counts
// by jae)
struct S_runcloserto_params
{
    uint reg;                           // 0x0, the actor register
    float value1;                       // 0x4
    float value2;                       // 0x8
};
struct S_move_to_frame_params
{
    uint reg;                           // 0x0, the frame register
    uint flags;                         // 0x4, 1 with the word ahead of the float
    float value;                        // 0x8
};
struct S_jump_params
{
    uint flags;                         // 0x0
};
struct S_group_add_params
{
    uint group_reg;                     // 0x0
    uint actor_reg;                     // 0x4
    uint role;                          // 0x8
};
struct S_group_del_params
{
    uint group_reg;                     // 0x0
    uint actor_reg;                     // 0x4
};
struct S_group_addcar_params
{
    uint group_reg;                     // 0x0
    uint actor_reg;                     // 0x4
    uint factor;                        // 0x8, in hundredths
};

struct S_watch_params
{
    uint watcher_reg;                   // 0x0, the actor register of the one who looks
    uint target_reg;                    // 0x4, the actor register of the one it looks at
    uint result_reg;                    // 0x8, the float register for the result
    float threshold;                    // 0xc, from what visibility it counts as seen
    float range;                        // 0x10, how far the watcher sees
};

// The AI's humans (PS2 C_entity, jp_ai_entity.cpp), 0x128c bytes (PS2's 0x14a0): C_program is the second base (at
// 0xa9c, PS2's 0xbf0, whose this adjustors PS2 names @3056@), the entity's own script, as C_detector's
// VTABLE: GAME 0x625064 C_program
// VTABLE: GAME 0x625090 C_human
class C_entity : public C_human, public C_program
{
    friend class C_program;
    friend class ai_fight_modes;
    friend class ai_police_action;
    friend class ai_police_nastenka;
public:
    // Called by C_mission::CreateActor for ACTOR_ENTITY
    C_entity();
    virtual ~C_entity();
    virtual bool Init(I3D_frame *frm);
    virtual void DuplicateFrom(C_actor *act);
    virtual void GameInit();
    void Reset();
    // PS2 name, which C_mission::FrmActBuff_GetActor calls for a kept entity before it activates it
    void ResetState();
    // Crouches no more, straightens the pose and clears the blob log (PC only, no PS2 function: the name is a guess):
    // VzbudSeUzSouTitulky calls it once the entity is no longer blocked
    void ResetAfterBlock();
    virtual void GameDone();
    virtual bool SaveData(C_chunk *chunk);
    virtual bool LoadData(C_chunk *chunk);
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);
    // The entity's hit on the human told to it (PS2 name)
    void cbHitInfo(int type, float f, C_actor *act);
    virtual void AI(uint time);
    // One job's tick (PS2 name; PS2 splits it into actionTick and actionTick_2): a switch on its type
    uint actionTick(ai_action *action, uint time, uint kind, uint *flags);
    void actionsTick(uint time);
    virtual void Update(uint time);
    virtual void Death();
    virtual bool DecodeParams(char *params, S_instruction &ins);
    virtual int DecodeInstruction(char *line, int &len);
    virtual void DecompileCommand(int i, char *s);
    virtual void Process(uint time);
    void scriptTick(uint time);
    float GetVisibleRange();
    // How well the entity hears (PS2 name), which soundArena::GetSounds takes off the level a sound
    // needs
    float GetHearQuality();
    S_vector GetHeadDir();
    S_vector GetHeadPos();
    void ScriptSwitch();
    // Forces the state with its substate, AISTATEF_* flags and the task param (ai_state_param, the fights' tasks)
    void ForceAI(uint state, uint substate, uint flags, float param);
    bool isFakeScript();
    // Gives the entity its script back (PS2 name; PS2's takes two bools, the PC's one): keep_running true leaves an
    // entity already in its script as it is (StateSwitcher's calls), false forces it back and turns ESCRIPTF_NONEXT
    // into ESCRIPTF_NEXT (ENEMY_FORCESCRIPT's); the name is a guess
    bool ForceScript(bool keep_running);
    virtual void CallBack(E_cb_action action);
    void Event(C_actor *act, uint id, void *data);
    void WeaponChoose();
    // Takes the weapon of that id in its hand (PS2 name)
    bool WeaponChoose(uint id);
    float WeaponGetMaxRange();
    float WeaponGetBestRange();
    float WeaponGetRozptyl();
    float WeaponGetReady();
    bool WeaponIsArmed();
    // What the entity's AI takes of the weapon in its hand (PS2 name), which
    // C_human::ChangeWeaponModel calls
    void WeaponGetInfo();
    void Do_Shoot_Timed(bool shoot, S_vector *dir, C_actor *act);
    void WeaponTimingSetup(uint id);
    // Forgets an actor (PS2 name), which C_game::InvalidateActor calls
    void InvalidateActor(C_actor *act);
    // Forgets what the entity's AI keeps of its model (PS2 name), which C_human::_intern_ChangeModel
    // calls
    void InvalidateSelf();
    bool CanSafeShoot(C_actor *act, bool ignore_rel3, bool ignore_rel2);
    ai_blob *TraceHuman(C_human *human, ai_blob *unused);
    // Gives the game its action button object (PS2 name)
    void AddUsingObject();
    void StateSwitcher();
    // The police action's officer takes its place (ForceAI(ENTITY_STATE_POLICE, substate), the barricade's radius, the
    // action's mode (POLICEACTION_MODE_*) and number: police_action_id)
    void SpawnPolice(C_human *human, uint substate, uint action_mode, float radius, uint action_id);
    // PS2 names: the fights' Tick locks a substate with its member's state and passes the target's
    // ai_blob through the event ENTITY_EVENT_SNIFF, which the entity deletes
    void LockSubstate(uint state, uint substate, float time, uint param, bool lock_state);
    // Lets the substate go that LockSubstate locked (PS2 name; the number is the one the fights'
    // states give)
    void UnlockSubstate(uint state);
    bool hasLockedState();
    bool hasLockedSubstate(uint state, uint *substate, float *time);
    // Where the entity stands for the actor (PS2 name): ai_group::GetSniff asks each member for it
    bool GetGroupPosition(C_actor *act, S_vector *pos);
    // Copy count elements of size bytes between the record and memory, and move the record's pointer past them (PS2
    // names)
    void MemWrite(void **buf, const void *src, int count, int size);
    void MemRead(void **buf, void *dst, int count, int size);
    int GetVisLogsSize();
    bool SaveVisLogs(void **buf);
    bool LoadVisLogs(void **buf);
    int GetSensorsSize();
    bool SaveSensors(void **buf);
    bool LoadSensors(void **buf);
    int GetLogsSize();
    bool SaveLogs(void **buf);
    bool LoadLogs(void **buf);
    int GetCharacterSize();
    bool SaveCharacter(void **buf);
    bool LoadCharacter(void **buf);
    int GetStateSize();
    bool SaveState(void **buf);
    bool LoadState(void **buf);
    // Copy count elements of size bytes between the saved game's record and memory, and move the record's
    // pointer past them (PS2 names): the linker folded the PC's copies with C_railway's
    int GetActionSize(uint type);
    int GetActionManSize();
    bool SaveActionMan(void **buf);
    bool LoadActionMan(void **buf);
    // Copy count elements of size bytes between the saved game's record and memory, and move the record's pointer past
    // them (PS2 names): the linker folds the PC's copies with other classes'
    virtual int SaveGameGetSize();
    virtual bool SaveGameSave(void **buf);
    virtual bool SaveGameLoad(void **buf);
    bool isInEntityFireArea(C_entity *entity, C_actor *act, ai_fire_area *area);
    bool isInPlayerFireArea(C_player *player, ai_fire_area *area);
    void GetFireMetrics(ai_fire_area *area);
    void GetPlayerFireMetrics(C_player *player, ai_fire_area *area);
    C_actor *GetTarget();
    void BewareCrossFire(uint time);
    bool isHearedShooting(uint now, uint window);
    // Whether one of the game's entities has one of five jobs aimed at this one, AIACTION_NORMALFIGHT
    // among them (PS2 name), which ai_follow_manager::Update asks
    bool IsInDanger();
    void TickGhost(uint time);
    // PS2 names, Czech for "sit on your backside and watch the movie" and "wake up, the
    // credits are on": the entity blocked for a cutscene and woken after it (C_game::EntityBlock)
    void SedniNaPrdelASledujKino(bool hide);
    void VzbudSeUzSouTitulky();
    void AddBlockedCon(blocked_con *con);

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours, after PS2's
    // types)
    // FUNCTION: GAME 0x47ba50
    ai_vis_logs *GetVisLogs()
    {
        return &vis_logs;
    }
    // FUNCTION: GAME 0x47ba60
    ai_sensors *GetSensors()
    {
        return &sensors;
    }
    // FUNCTION: GAME 0x47ba70
    ai_logs *GetLogs()
    {
        return &logs;
    }
    // The state without what was added to it (after GETENEMYAISTATE, PS2 inlines the same): VC6 counts the loop's
    // subtractions by a division
    // FUNCTION: GAME 0x47ba80
    uint GetAIState() const
    {
        uint state = ai_state;
        if (state >= ENTITY_STATE_STOPPED)
            state -= ENTITY_STATE_STOPPED;
        while (state >= ENTITY_STATE_BLOCKED)
            state -= ENTITY_STATE_BLOCKED;
        return state;
    }
    // After HUMAN_RETURNFROMPANIC (PS2 inlines it the same way)
    // FUNCTION: GAME 0x47bac0
    void ReturnFromPanic(bool on)
    {
        if (on)
            ai_flags &= ~ENTITYF_NORETURNFROMPANIC;
        else
            ai_flags |= ENTITYF_NORETURNFROMPANIC;
    }
    // FUNCTION: GAME 0x47baf0
    void SetNoStateSwitch(bool on)
    {
        if (on)
            ai_flags |= ENTITYF_NOSTATESWITCH;
        else
            ai_flags &= ~ENTITYF_NOSTATESWITCH;
    }
    // Takes the entity's action button object from the game's (PS2 inlines the call)
    // FUNCTION: GAME 0x47bb20
    void DelUsingObject()
    {
        act_mission->GetGame()->using_object.DelObject(&using_object);
    }
    // The script's commands (PS2 name; PS2 has it out of line too, as the vtable's)
    // FUNCTION: GAME 0x51b020
    virtual std::vector<C_program::S_instruction> *GetProgram()
    {
        return &instructions;
    }
    // ComputeAttitude's (the name is ours)
    float GetAngerScale()
    {
        return anger_scale.value;
    }
    // The accessors whose copies follow GetProgram's (the names are ours)
    // FUNCTION: GAME 0x51b030
    int GetFaction()
    {
        return faction;
    }
    // FUNCTION: GAME 0x51b040
    ai_fight_modes *GetFightModes()
    {
        return &fight_modes;
    }

private:
    ai_vis_logs vis_logs;               // 0xb04 (PS2 0xc50)
    ai_sensors sensors;                 // 0xbb4 (PS2 0xd00)
    ai_logs logs;                       // 0xe88 (PS2 0x1060)
    ai_character character;             // 0xebc (PS2 0x1090)
    S_vector look_pos;                  // 0xee4, where ENTITY_LOOKTO and ENTITY_LOOK have the entity look
    // 0xef0, where a command's walk goes (ENTITY_USE_RAILWAY's: the outer entry, then the frame's position)
    S_vector walk_target;
    // 0xefc, ENTITY_EXIT_RAILWAY's: GetInnerEntry's dir out-parameter beside walk_target; saved, read by nothing (the
    // name is a guess)
    S_vector walk_dir;
    // 0xf08, ESCRIPTF_* (C_program::Process tests them at its this + 0x46c)
    uint script_flags;
    // 0xf0c, the state of the script's command, each command's own (the name is ours; PS2's Process uses its 0x10f4
    // alike): 0 when none runs (GameInit, ForceScript); the commands that start something and wait for it (a job, a
    // car's chase: ENTITY_MOVE, the ACTION_* and CAR_* ones, ...) 1 once started; ENTITY_ENTER_DOOR's steps 0 to 4,
    // ENTITY_USE_RAILWAY's 0 to 5 and ENTITY_EXIT_RAILWAY's 0 to 3; ENTITY_TALK's speech channel, which the
    // ENTITY_WAIT after it waits for and clears (ESCRIPTF_TALKING). SaveState saves it.
    int command_state;
    int script_walking;                 // 0xf10, 1 while a command's path walk runs (the name is a guess)
    uint walk_retry_time;               // 0xf14, the game's time a command's walk looks for its way again
    // 0xf18, the rail vehicle ENTITY_USE_RAILWAY uses (SaveState saves its name)
    C_railway *used_railway;
    // 0xf1c, what ai_logs::ComputeAttitude scales the anger at a character by, 1 from the start, which AI ticks: the
    // fight modes set 2 back to 1 in 10 s (the name is ours). A modifier like the next two: PS2's AI calls
    // ai_modifier::Tick three times in a row, and the PC's has the first one's body inlined.
    ai_modifier anger_scale;
    // 0xf28 and 0xf34, what it scales the fear and the danger by, 1 from the start, which AI ticks: ai_vis_logs::Tick
    // sets the danger's 2 back to 1 in 10 s for a corpse the entity has no log of (the names are ours)
    ai_modifier fear_scale;
    ai_modifier ohrozeni_scale;
    // AI's three ticks (the name is ours, and the helper is a guess): the original inlines the first and calls the
    // other two, which only calls nested in an inline function do at AI's start; written in AI itself, all three
    // inline whatever follows them. The three guard cases also affect the inlining of the second tick.
public:
    void TickScales(uint time)
    {
        anger_scale.Tick(time);
        fear_scale.Tick(time);
        ohrozeni_scale.Tick(time);
    }
private:
    __forceinline void TickGuard(uint time, float fallback, uint flags);

    // The two exits from the police leave event share this cleanup in the original.
    void DismissPoliceAction()
    {
        action_manager.Clear(false);
        ai_substate = ENTITY_SUB_POLICE_IDLE;
        ai_state_flags |= AISTATEF_DISMISSED;
    }

    uint ai_state;                      // 0xf40 (PS2 0x1128), ENTITY_STATE_* added
    int ai_substate;                    // 0xf44, ai_state's substate, AI's second switch (ForceAI's second parameter)
    // 0xf48 (PS2 0x1130), AISTATEF_*: ForceAI stores its third parameter there when it changes ai_state, and
    // ForceScript clears it with the state, PS2's and the PC's (the name is a guess)
    uint ai_state_flags;
    // 0xf4c (PS2 0x1134), ENTITY_FACTION_*: the side GameInit puts the entity on by its human_type, which the logs'
    // relations follow from (two factions) and which a fighting party's commander and an entity joining or leaving
    // it and ai_fight_followship::TakeCar compare
    uint faction;
    uint ai_flags;                      // 0xf50 (PS2 0x1138), ENTITYF_* (the name is ours)
    uint police_action_id;              // 0xf54, SpawnPolice's action number (ai_police_action::id), MamCisloDejAkci's
    float ai_state_priority;            // 0xf58, ForceAI's 1.0, ForceScript's 0: ScriptSwitch weighs ai_priority by it
    float ai_state_param;               // 0xf5c, ForceAI's last parameter (the fights' task, AI's switch on it)
    int beware_time;                    // 0xf60, BewareCrossFire's: the game's time it looks again, 500 ms on (a guess)
    ai_fight_modes fight_modes;         // 0xf64 (PS2 0x114c)
    std::vector<ai_substate_lock> substate_locks;  // 0x10b4 (the name is ours)
    // 0x10c4 and 0x10c8, the state LockSubstate locked (ENTITY_LOCKSTATE's), which hasLockedState compares with
    // ENTITY_STATE_NONE, and LockSubstate's parameter; ENTITY_BRAINWASH resets them to that and 0
    uint locked_state;
    int locked_substate;
    ai_talkman talkman;                 // 0x10cc
    ai_action_manager action_manager;   // 0x1164 (PS2 0x1348)
    std::vector<blocked_con> blocked_cons;  // 0x1198 (the name is ours)
    // 0x11a8 (PS2 0x137c), actionsTick's flags, ACTIONSF_*, which actionTick gets by its fourth parameter
    uint action_flags;
    // 0x11ac (PS2 0x1380), the number of the entity's group, ai_group::id (ai_groups::GetGroup's; the name is ours)
    uint group_id;
    // 0x11b0, the path of the commands' walks: GetOptimalPath's, deleted by ENTITY_FINDCORNER, ENTITY_ENTER_DOOR and
    // ENTITY_USE_RAILWAY
    ai_path *path;
    // 0x11b4 and 0x11c0, the head's direction and place, which AI sets first thing from neck (without it (0, 0, 1)
    // and the entity's own place; GetHeadDir's and GetHeadPos')
    S_vector head_dir;
    S_vector head_pos;
    I3D_frame *neck;                    // 0x11cc, the model's "neck" frame (GameInit's, InvalidateSelf's)
    // What WeaponGetInfo takes of the weapon in the hand (the getters' values)
    float weapon_min_range;             // 0x11d0, the item's min_range (the name is a guess); saved, read by nothing
    float weapon_max_range;             // 0x11d4, WeaponGetMaxRange's
    float weapon_best_range;            // 0x11d8, WeaponGetBestRange's
    float weapon_rozptyl;               // 0x11dc, WeaponGetRozptyl's
    float weapon_ready;                 // 0x11e0, WeaponGetReady's
    // 0x11e4: the low 28 bits a game time, the high four a flag nibble (WeaponChoose's; the names are guesses):
    // GameInit, Reset and WeaponChoose(id) clear both at once; the time is when WeaponChoose last looked at the
    // weapon, the flags are 0xf where Do_ChangeWeapon starts and 0 once the hand holds a firearm: the substate stays
    // locked while they are set
public:
    union {
        uint weapon_check;
        struct {
            uint weapon_check_time : 28;
            uint weapon_changing : 4;
        };
    };
private:
    // 0x11e8, WeaponChoose's: 1 wants melee or hands, 2 wants a firearm (nothing sets 1 or 2 on the PC), 3 holds melee
    // or hands, 4 a firearm, 6 wanted a firearm and has none (the name is a guess)
    int weapon_state;
    bool weapon_armed;                  // 0x11ec, WeaponIsArmed's
    // WeaponTimingSetup's and Do_Shoot_Timed's: the burst and the pause with the random part of each, when the burst
    // ends (the entity shoots until then) and the pause
    int burst_duration;                 // 0x11f0
    int pause_duration_range;           // 0x11f4
    int pause_duration;                 // 0x11f8
    int burst_duration_range;           // 0x11fc
    uint burst_end_time;                // 0x1200
    uint pause_end_time;                // 0x1204
    ai_fire_area fire_area;             // 0x1208 (PS2 0x13f0), what BewareCrossFire gives NewStrafeBeware
    // The entity's action button object, which the game's objects hold while it has one (PS2 0x1420; the name is ours)
    C_using_object::S_using_object using_object;  // 0x1230
    ai_ghost ghost;                     // 0x1268 (PS2 0x1460)
    // 0x127c and 0x1280, the character the entity fears most, whom it runs from (NewRunawayDist), and the one it is
    // angriest at, whom it fights (NewFire, NewCrouchFight, the fighting party's)
    C_actor *flee_from;
    C_actor *fight_target;
    // 0x1284 (PS2's 0x1468) and 0x1288, the actor whose fighting party the entity joined (fight_target's then), which
    // Update's party check keeps (the type is a guess), and the game's time after which it asks
    C_actor *party_target;
    uint party_time;

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    ai_character &GetCharacter()
    {
        return character;
    }
    uint GetScriptFlags() const
    {
        return script_flags;
    }
    ai_modifier &GetFearScale()
    {
        return fear_scale;
    }
    ai_modifier &GetOhrozeniScale()
    {
        return ohrozeni_scale;
    }
    const int &GetAiSubstate() const
    {
        return ai_substate;
    }
    uint GetAiStateFlags() const
    {
        return ai_state_flags;
    }
    ai_talkman &GetTalkman()
    {
        return talkman;
    }
    ai_action_manager &GetActionManager()
    {
        return action_manager;
    }
    uint GetGroupId() const
    {
        return group_id;
    }
    void SetGroupId(uint value)
    {
        group_id = value;
    }
    C_using_object::S_using_object &GetUsingObject()
    {
        return using_object;
    }
    ai_ghost &GetGhost()
    {
        return ghost;
    }
};

// SYNTHETIC: GAME 0x5072f0
// C_entity::`scalar deleting destructor'

// The templates the file's functions call out of line (the file's copies at its end): the blocked ways' operator[], which
// actionTick calls (AddBlockedCon inlines it), the smaller of two unsigned values through references, which actionTick's
// following of a path calls, and the copy of the character logs' erase body (ai_character's)
// ai_action_manager::AddJob, which Windows.h's macro makes AddJobA: the line marker in jp_ai_entity.cpp finds nothing
// TEMPLATE: GAME 0x526af0
// ?AddJobA@ai_action_manager@@QAEXPAUai_action@@@Z

// The path nodes' and the telephones' operator[], the former one actionTick's following of a path calls
// TEMPLATE: GAME 0x5302e0
// ??A?$vector@US_Telephone@C_game@@V?$allocator@US_Telephone@C_game@@@std@@@std@@QAEAAUS_Telephone@C_game@@I@Z

// TEMPLATE: GAME 0x5302f0
// ??A?$vector@Uai_path_node@@V?$allocator@Uai_path_node@@@std@@@std@@QAEAAUai_path_node@@I@Z

// TEMPLATE: GAME 0x530310
// ??A?$vector@Ublocked_con@@V?$allocator@Ublocked_con@@@std@@@std@@QAEAAUblocked_con@@I@Z

// TEMPLATE: GAME 0x530320
// ?Min@@YIABIABI0@Z

// TEMPLATE: GAME 0x530330
// ?copy@std@@YIPAUai_character_log@@PAU2@00@Z

// The adjustor thunks of the C_program vtable (this - 0xa9c), to the destructor and the save functions
// SYNTHETIC: GAME 0x530390
// ??_EC_entity@@WKJM@AEPAXI@Z

// SYNTHETIC: GAME 0x5303a0
// ?SaveGameGetSize@C_entity@@WKJM@AEHXZ

// SYNTHETIC: GAME 0x5303b0
// ?SaveGameSave@C_entity@@WKJM@AE_NPAPAX@Z

// SYNTHETIC: GAME 0x5303c0
// ?SaveGameLoad@C_entity@@WKJM@AE_NPAPAX@Z
