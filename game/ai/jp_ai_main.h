#pragma once

#include "Main.h"
#include "ai/jp_ai_groups.h"
#include "ai/jp_ai_prislusnici.h"
#include "ai/jp_ai_segments.h"

#include <vector>

struct ai_corner_hide_info;

// What the AI sees (PS2 ai_sight_manager, jp_ai_main.cpp's), AIManager's last member, 0x20 bytes: PS2's has two vectors
// too. Nothing written uses it yet.
class ai_sight_manager
{
public:
    std::vector<uint> unknown_0;        // 0x0
    std::vector<uint> unknown_10;       // 0x10
};

// What FindWaySEARCH searches for (PS2 ai_check_search), 0x34 bytes, which the search job allocates and frees (the
// names are ours)
struct ai_check_search
{
    S_vector pos;                       // 0x0, where the searcher stands
    S_vector center;                    // 0xc, the place searched
    S_vector dir;                       // 0x18, the way the searcher looks
    float unknown_24;                   // 0x24, 2 from the job
    float unknown_28;                   // 0x28, the job's own float
    float unknown_2c;                   // 0x2c, -66666 from the job
    int unknown_30;                     // 0x30, -1 from the job
};

// A blocked way (PS2 blocked_con), 0x10 bytes: C_entity's vector at 0x1198 (AddBlockedCon's), and a path's last one
struct blocked_con
{
    uint unknown_0;                     // 0x0
    uint unknown_4;                     // 0x4
    uint unknown_8;                     // 0x8, 666 for one kind (AddBlockedCon)
    uint unknown_c;                     // 0xc
};

// The elements of ai_path's three vectors (PS2 names, after PS2's gif::vector<ai_path_node, 4>,
// gif::vector<ai_path_specnode, 2> and gif::vector<ai_actor_evading, 1>; the sizes are the PC's)
// A way point of a path, 0x3c bytes (vector<ai_path_node>::operator[]'s copy is at 0x5302f0)
struct ai_path_node
{
    uchar unknown_0[0x34];              // 0x0
    uint unknown_34;                    // 0x34
    uchar unknown_38[4];                // 0x38
};
// A spot of the path an actor was met at, 0x18 bytes
struct ai_path_specnode
{
    uchar unknown_0[0x10];              // 0x0
    C_actor *unknown_10;                // 0x10, the actor Invalidate takes the node out for
    int unknown_14;                     // 0x14
};
// An actor the path goes around, 0x10 bytes
struct ai_actor_evading
{
    uchar unknown_0[0xc];               // 0x0
    C_actor *unknown_c;                 // 0xc
};

// ai_path::state, what the path walks and whether it is over (the names are ours: Tick and Update take 1 for the normal
// way points, 2 for the special ones, 3 and 4 end it)
#define AIPATH_END 0
#define AIPATH_NORMAL 1
#define AIPATH_SPECIAL 2
#define AIPATH_UNKNOWN_3 3
#define AIPATH_UNKNOWN_4 4

// A way the AI found (PS2 ai_path, PS2's jp_ai_checkpoints.cpp, most likely the PC's file at 0x4f8490-0x5053fc), which
// GetOptimalPath gives the last search's and the jobs delete once they are done with it (the destructor is the implicit
// one, which the original inlines as the three vectors' where it can: its copy is at 0x439240, the scalar deleting
// destructor's at 0x51afa0). Only what the humans' file uses; the size isn't known.
class ai_path
{
public:
    // Whether pos is in the connection from a to b, the widths around them those given (PS2 name; static: the PC's
    // takes a and b in ecx and edx; the parameters' names are ours)
    static bool isInConnection(const S_vector &a, const S_vector &b, const S_vector &pos, float width_a, float width_b);
    // PS2 names (the parameters' names are ours): the path emptied, the next normal way point from pos on, whether the
    // last one is the current one, the normal way point from pos, the next special one, how a special one goes (the
    // switch in C_entity::scriptTick), the walker's step and the path's update, where it ends (false for none), and a
    // delay's test
    void Destroy();                     // 0x4fd630
    void GetNextNormalWaypoint(const S_vector &pos, bool unknown);  // 0x5019d0
    bool isLastNormalWaypoint();        // 0x501f90
    void GetNormalWaypoint(const S_vector &pos);  // 0x501c60
    void GetNextSpecWaypoint(const S_vector &pos);  // 0x501ef0
    int UpdateSpec(S_vector pos, bool unknown, C_actor *act);  // 0x5010a0
    void Tick(uint time, C_human *human, bool run, bool unknown);  // 0x5026c0
    void Update(C_actor *act);          // 0x5029f0
    bool GetDestination(S_vector &pos); // 0x503010
    void DelayTest();                   // 0x503060

    // The accessors actionTick calls out of line (the names are ours)
    // FUNCTION: GAME 0x51aec0
    bool IsState3() const
    {
        return state == AIPATH_UNKNOWN_3 ? true : false;
    }
    // FUNCTION: GAME 0x51aed0
    bool IsState4() const
    {
        return state == AIPATH_UNKNOWN_4 ? true : false;
    }
    // FUNCTION: GAME 0x51aee0
    bool HasUnknown54() const
    {
        return blocked.unknown_c > 0 ? true : false;
    }
    // FUNCTION: GAME 0x51aef0
    int GetState() const
    {
        return state;
    }
    // scriptTick's (the names are ours): the vector one by value, which gives HumanMoveTo its copied argument
    S_vector GetUnknown74()
    {
        return unknown_74;
    }
    float GetUnknown90()
    {
        return unknown_90;
    }

    uchar unknown_0[0x18];              // 0x0
    std::vector<ai_path_node> nodes;    // 0x18 (PS2 0x40)
    std::vector<ai_path_specnode> specnodes;  // 0x28 (PS2 0x4c)
    std::vector<ai_actor_evading> evading;  // 0x38 (PS2 0x58)
    // 0x48, the last blocked way, which AddBlockedCon takes; GetDestination's first three dwords
    blocked_con blocked;
    float unknown_58;                   // 0x58, -1 after Destroy
    int unknown_5c;                     // 0x5c, -1 after Destroy, and where the actor's nodes are taken out
    uchar unknown_60[4];                // 0x60
    uint unknown_64;                    // 0x64, Tick's count (a job freezes where it passes 10)
    C_actor *unknown_68;                // 0x68, the actor the path follows
    uchar unknown_6c[8];                // 0x6c
    S_vector unknown_74;                // 0x74
    S_vector unknown_80;                // 0x80
    // 0x8c (PS2 0x90), AIPATH_*: Tick and Update take 1 for the normal way points, 2 for the special ones, 3 and 4 end
    // it (the name is ours)
    int state;
    float unknown_90;                   // 0x90
    uchar unknown_94[4];                // 0x94
    // 0x98, the special point the path reaches next (the name is ours): an actor of its name is looked up once there
    check_seg_special_1 *special;
};

// The AI's way finding (PS2 ai_wayfind, PS2's jp_ai_checkpoints.cpp, most likely the PC's file at 0x4f8490-0x5053fc,
// whose methods take AIManager's as their object), AIManager's member at 0xc (PS2's at 0x10), 0x84 bytes. Only what
// its absolute addresses in that file and C_dog's show, and what the AI's humans call. AIManager's constructor
// (0x538760) calls the police's first vector's constructor out of line only with about six S_vector constructors in
// this class before it (pending inline calls): the last three are a guess at the tail, which nothing addresses
// directly.
class ai_wayfind
{
public:
    S_vector unknown_0;                 // 0x0
    S_vector unknown_c;                 // 0xc
    S_vector unknown_18;                // 0x18
    S_vector unknown_24;                // 0x24
    int unknown_30;                     // 0x30
    int unknown_34;                     // 0x34
    float unknown_38;                   // 0x38
    int unknown_3c;                     // 0x3c, a mode (2 set by the file at 0x4f8490)
    int unknown_40;                     // 0x40
    int unknown_44;                     // 0x44
    bool unknown_48;                    // 0x48
    std::vector<uint> unknown_4c;       // 0x4c (PS2 0x80, which PS2's ai_manager::Init reserves 100 of)
    // 0x5c (the name is ours), the blocked ways the searches leave out (C_entity's, C_dog's), set before a search and cleared after it
    std::vector<blocked_con> *blocked_cons;
    S_vector unknown_60;                // 0x60
    S_vector unknown_6c;                // 0x6c
    S_vector unknown_78;                // 0x78

    // PS2 names (the parameters' names are ours): the ways a search finds, true where it found one, which
    // GetOptimalPath then gives: the shortest from one place to another, to the nearest corner's cover (into info),
    // away from the first place by dist, forward to a place or to a human, and the search's (mode 7 for the three
    // kinds of way points); the corner nearest the way between two places that hides one from the other, whether a
    // corner hides a human who looks round it along dir from pos,
    ai_path *GetOptimalPath();          // 0x4f9be0
    bool FindWaySHORTEST(S_vector &from, S_vector &to, uint mode, bool unknown);  // 0x4fbb20
    bool FindWayCORNERNEAR(S_vector &from, S_vector &to, uint mode, ai_corner_hide_info *info, bool unknown);  // 0x4fbd50
    bool FindWayRUNAWAY_V1(S_vector &from, S_vector &to, float dist, uint mode, bool unknown);  // 0x4fc260
    bool FindWayFORWARD_V2(S_vector &from, S_vector &to, float unknown, uint mode, bool unknown2);  // 0x4fc640
    bool FindWayFORWARD_V3(S_vector &from, S_vector &to, C_human *human, C_human *target, float unknown, uint mode,
        bool unknown2);                 // 0x4fcaf0
    bool FindWaySEARCH(ai_check_search *search, uint unknown, uint mode, bool unknown2);  // 0x4fcfd0
    bool hasCornerVisHide(ai_seg_corner *corner, S_vector &target, S_vector &pos, S_vector &dir, uint *sides,
        bool crouched, float range);    // 0x4fd330
    bool FindCORNERNEAR(S_vector &from, S_vector &to, ai_corner_hide_info *info);  // 0x503230

    // The web's node at pos (PS2 name; the parameters' names are ours): found's bit 1 set if there is one
    void GetPosition(S_vector &pos, uint *node, uint *found, uint mode);

    // The AI's jobs give the searches the entity's blocked ways and take them back after (the names are ours)
    // FUNCTION: GAME 0x51af00
    void SetBlockedCons(std::vector<blocked_con> *cons)
    {
        blocked_cons = cons;
    }
    // FUNCTION: GAME 0x51af10
    void ClearBlockedCons()
    {
        blocked_cons = NULL;
    }
};

// The AI (PS2 ai_manager, AIManager; PS2's jp_ai_main.cpp, the PC's file at 0x538580-0x538c7c, whose initializer
// constructs it), 0x130 bytes (PS2's 0x250). PS2's Init and Destroy also start and end the sight, panic and other
// managers; the PC's game calls its members itself. Its constructor (0x538760) and destructor (0x5385c0) are implicit:
// the file has nothing else but the copies of the implicit functions they and its unwinding call. The members' names
// are ours.
class ai_manager
{
public:
    int unknown_0;                      // 0x0
    check_seg_clusters segments;        // 0x4
    ai_wayfind wayfind;                 // 0xc (PS2 0x10)
    ai_police_nastenka police;          // 0x90 (PS2 0xb0)
    ai_groups groups;                   // 0xc4 (PS2 0xdc)
    ai_follow_manager follow;           // 0xec (PS2 0xfc)
    ai_fight_manager fight;             // 0x100 (PS2 0x10c)
    ai_sight_manager sight;             // 0x110 (PS2 0x118)

    // PS2's ai_check_builder's methods, whose object the PC's takes at AIManager's start (PS2 names; the parameters'
    // names are ours): the directions of Dir8TableN around pos that are blocked within range (a bit each; the third
    // parameter receives a float), v turned by the angle, and the direction's number
    uint TestSpace8RExt(S_vector &pos, float range, float *unknown);  // 0x4f8030
    void RotateVect(S_vector &v, float angle);  // 0x4f8330
    uint GetOrientation(S_vector &dir); // 0x4f8390
};

extern ai_manager AIManager;

// AIManager's implicit constructor and destructor and what they and the constructor's unwinding call out of line, the
// rest of the file at 0x538580 (after its initializer)
// SYNTHETIC: GAME 0x5385c0
// ??1ai_manager@@QAE@XZ

// SYNTHETIC: GAME 0x538760
// ??0ai_manager@@QAE@XZ

// SYNTHETIC: GAME 0x538880
// ??1ai_wayfind@@QAE@XZ

// SYNTHETIC: GAME 0x5388a0
// ??1ai_police_nastenka@@QAE@XZ

// SYNTHETIC: GAME 0x538970
// ??1ai_groups@@QAE@XZ

// SYNTHETIC: GAME 0x538a80
// ??1ai_follow_manager@@QAE@XZ

// SYNTHETIC: GAME 0x538af0
// ??1ai_fight_manager@@QAE@XZ

// TEMPLATE: GAME 0x538b80
// ??1?$vector@Uai_group@@V?$allocator@Uai_group@@@std@@@std@@QAE@XZ

// TEMPLATE: GAME 0x538bc0
// ?_Destroy@?$vector@Uai_police_action@@V?$allocator@Uai_police_action@@@std@@@std@@IAEXPAUai_police_action@@0@Z

// SYNTHETIC: GAME 0x538bf0
// ??_Gai_follow_group@@QAEPAXI@Z

// SYNTHETIC: GAME 0x538c10
// ??_Gai_fight_followship@@QAEPAXI@Z
