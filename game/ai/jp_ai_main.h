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
private:
    std::vector<uint> unknown_0;        // 0x0
    std::vector<uint> unknown_10;       // 0x10
};

class C_web_node;
class C_door;
struct g_collision_header;
struct tDynamicCollObject;

// What FindWaySEARCH searches for (PS2 ai_check_search), 0x34 bytes, which the search job allocates and frees (the
// names are ours)
struct ai_check_search
{
    S_vector pos;                       // 0x0, where the searcher stands
    S_vector center;                    // 0xc, the place searched
    S_vector dir;                       // 0x18, the way the searcher looks
    // 0x24, the square of the range around the start node the weights take nodes from (2 from the job; FindWaySEARCH
    // scales it by the start node's range)
    float max_dist_sq;
    float max_center_dist_sq;           // 0x28, the square of the range around center (the job's own float)
    float best_weight;                  // 0x2c, the best node's weight so far, -66666 from the job
    int best_node;                      // 0x30, the best node so far, -1 for none
};

// A check segment's description packed into dwords (PS2 ai_check_desc, PS2's jp_ai_checkbuild.cpp; the PC's
// methods are in jp_ai_checkpoints.cpp), a local of WeightCheckpoints. The members' names are ours.
struct ai_check_desc
{
    uint unknown_0;                     // 0x0, UNPACKDATA's top 8 bits; nothing reads them
    uint unknown_4;                     // 0x4, bits 20 to 23: WeightCheckpoints' first weight by its value (0 to 9)
    uint unknown_8;                     // 0x8, bits 16 to 19: the second weight's selector
    uint unknown_c;                     // 0xc, bits 8 to 15; nothing reads them
    uint unknown_10;                    // 0x10, the low 8 bits; nothing reads them
    float range_scale;                  // 0x14, UNPACKRANGES' top 8 bits, a quarter each
    float unknown_18;                   // 0x18, bits 16 to 23, a quarter each; nothing reads them
    float width;                        // 0x1c, the low 16 bits, a hundredth each

    // PS2 names
    void UNPACKDATA(uint data);
    void UNPACKRANGES(uint data);
};

// blocked_con::conn of a blocked node, which the searches leave out whole (the name is ours)
#define BLOCKED_CON_NODE 666

// A blocked way (PS2 blocked_con), 0x10 bytes: C_entity's vector at 0x1198 (AddBlockedCon's), and a path's last one.
// The names are ours.
struct blocked_con
{
    uint node;                          // 0x0, the web's node whose connection is blocked
    uint blocked_node;                  // 0x4, the web's node FindStartCheckpoint leaves out
    uint conn;                          // 0x8, the connection's number at node, BLOCKED_CON_NODE for the whole node
    uint time;                          // 0xc, the game's time the block ends at
};

// The elements of ai_path's three vectors (PS2 names, after PS2's gif::vector<ai_path_node, 4>,
// gif::vector<ai_path_specnode, 2> and gif::vector<ai_actor_evading, 1>; the sizes are the PC's)
// A way point of a path, 0x3c bytes (vector<ai_path_node>::operator[]'s copy is at 0x5302f0)
struct ai_path_node
{
    // 0x0 and 0xc, the way's edges at the way point: GetPathNode puts them at the way point minus and plus the side,
    // the direction times up, which points left on the engine's axes (the names are a guess)
    S_vector right;
    S_vector left;
    S_vector dir;                       // 0x18, the way's direction there, unit
    S_vector pos;                       // 0x24, where the walker heads (GetDestination's for the last node)
    float width;                        // 0x30, the way's width there (isInNextConn's), 0.5 at GetOptimalPath's ends
    int web_node;                       // 0x34, the web's node, -1 for none
    int type;                           // 0x38, 0, 1 or 2 (GetLR's; GetNextNormalWaypoint's switch)
};
// A spot of the path an actor was met at, 0x18 bytes
struct ai_path_specnode
{
    S_vector pos;                       // 0x0, the way point (GetNextSpecWaypoint's)
    int unknown_c;                      // 0xc, 1 from every GetSpecNode*, read by nothing
    C_actor *actor;                     // 0x10, the actor gone round, which Invalidate takes the node out for
    tDynamicCollObject *coll;           // 0x14, its collision, which Tick gives the ghost
};
// An actor the path goes around, 0x10 bytes
struct ai_actor_evading
{
    uint time;                          // 0x0, the game's time the actor was met at
    uint depth;                         // 0x4, the search's depth then
    int side;                           // 0x8, 1 or 2, the side it is passed on: 2 after ForceRight
    C_actor *actor;                     // 0xc
};

// ai_path_node::type (the names are ours, 1 and 2 by the sharp turn's side): GetLR gives a way point in a sharp turn
// the type of the turn's side (its edges' lines meet at the corner), a straight one 0; left and right are guesses
#define AIPATHNODE_STRAIGHT 0
#define AIPATHNODE_CORNER_LEFT 1
#define AIPATHNODE_CORNER_RIGHT 2

// ai_actor_evading::side (the names are ours: ForceRight sets 2)
#define AIEVADE_LEFT 1
#define AIEVADE_RIGHT 2

// ai_path::state, what the path walks and whether it is over (the names are ours: Tick and Update take 1 for the normal
// way points, 2 for the special ones; GetSpecNode* end it blocked (a locked door, both sides taken), Update failed
// where the walker is left behind; the names of the last two are a guess)
#define AIPATH_END 0
#define AIPATH_NORMAL 1
#define AIPATH_SPECIAL 2
#define AIPATH_BLOCKED 3
#define AIPATH_FAILED 4

// What ai_path::UpdateSpec returns (the names are ours): the delay since the last search isn't over; no special nodes,
// the walker goes on with the normal way point; special nodes found; the path ends (state AIPATH_BLOCKED)
#define UPDATESPEC_WAIT 0
#define UPDATESPEC_NORMAL 1
#define UPDATESPEC_SPECIAL 2
#define UPDATESPEC_END 3

// A way the AI found (PS2 ai_path, PS2's jp_ai_checkpoints.cpp, the PC's file at 0x4f8490-0x5053fc), 0x9c bytes,
// which GetOptimalPath allocates and the jobs delete once they are done with it. Its constructor and destructor are the
// implicit ones: GetOptimalPath's new calls the three vectors' constructors out of line, the destructor inlines as the
// three vectors' where it can (its copy is at 0x439240, the scalar deleting destructor's at 0x51afa0).
class ai_path
{
    friend class C_dog;
    friend class C_entity;
    friend class ai_action_manager;
    friend class ai_wayfind;
public:
    // PS2 names in PS2's order, which the PC's file keeps (the parameters' names are ours; PS2's take the vectors by
    // reference, the PC's GetSpecNode* by value: their ret counts them). The path emptied; the special nodes around
    // the actors and objects in the way, three ways; the special part's update; the next normal way point from pos
    // on, the normal way point from pos, the next special one, whether the last normal one is the current one;
    // whether pos is in the connection from a to b, the widths around them those given, and in a checkpoint; the
    // walker's step and the path's update, where it ends (false for none), a delay's test, whether an actor is to be
    // evaded, the segments' specials along the path
    void Destroy();                     // 0x4fd630
    void GetSpecNodeA(S_vector from, S_vector to, S_plane &plane, C_actor *act,
        std::vector<g_collision_header *> &colls, uint depth, C_actor *act2);  // 0x4fd6c0
    void GetSpecNodeB(S_vector from, S_vector to, S_plane &plane, C_actor *act, uint depth, C_actor *act2);  // 0x4feb80
    void GetSpecNodeC(S_vector from, S_vector to, C_actor *act, uint depth, C_actor *act2);  // 0x4ffdd0
    int UpdateSpec(S_vector pos, bool force, C_actor *act);  // 0x5010a0
    void GetNextNormalWaypoint(const S_vector &pos, bool find);  // 0x5019d0
    void GetNormalWaypoint(const S_vector &pos);  // 0x501c60
    void GetNextSpecWaypoint(const S_vector &pos);  // 0x501ef0
    bool isLastNormalWaypoint();        // 0x501f90
    // Static: the PC's takes a and b in ecx and edx
    static bool isInConnection(const S_vector &a, const S_vector &b, const S_vector &pos, float width_a, float width_b);
    bool isInConnection(const S_vector &a, const S_vector &b, const S_vector2 &pos, float width_a, float width_b);  // 0x502310
    bool isInCheckpoint(const S_vector &pos, const S_vector2 &dir, float radius);  // 0x502680
    void Tick(uint time, C_human *human, bool run, bool turning);  // 0x5026c0
    void Update(C_actor *act);          // 0x5029f0
    bool GetDestination(S_vector &pos); // 0x503010
    void DelayTest();                   // 0x503060
    bool mustEvade(C_actor *act, S_vector2 &a, S_vector2 &b);  // 0x503080
    void GetSegments(uint index, bool find);  // 0x503090
    // Static: the PC's takes a and b in ecx and edx
    static bool areOverlaped(S_vector &a, S_vector &b, S_vector &c, float width1, float width2, float dist1,
        float dist2);                // 0x503880
    void ForceRight();                  // 0x504770
    bool isInNextConn(const S_vector &pos);  // 0x5047a0
    void TestDetailLines(S_vector *pos, S_vector *width, S_vector *dir, tDynamicCollObject **obj);  // 0x504900
    bool isTurningNormalNode(S_vector &pos);  // 0x504ba0

    // The accessors actionTick calls out of line (the names are ours)
    // FUNCTION: GAME 0x51aec0
    bool IsBlocked() const
    {
        return state == AIPATH_BLOCKED ? true : false;
    }
    // FUNCTION: GAME 0x51aed0
    bool IsFailed() const
    {
        return state == AIPATH_FAILED ? true : false;
    }
    // FUNCTION: GAME 0x51aee0
    bool HasBlockedCon() const
    {
        return blocked.time > 0 ? true : false;
    }
    // FUNCTION: GAME 0x51aef0
    int GetState() const
    {
        return state;
    }
    // scriptTick's (the names are ours): the vector one by value, which gives HumanMoveTo its copied argument
    S_vector GetTarget()
    {
        return target;
    }
    float GetReachSq()
    {
        return reach_sq;
    }

private:
    // 0x0, where the walker was when Update last saw it near (GetOptimalPath clears it): one who moved away from it
    // fails the path
    S_vector last_pos;
    S_vector obstacle_pos;              // 0xc, the world position of the actor the path goes around
    std::vector<ai_path_node> nodes;    // 0x18 (PS2 0x40)
    std::vector<ai_path_specnode> specnodes;  // 0x28 (PS2 0x4c)
    std::vector<ai_actor_evading> evading;  // 0x38 (PS2 0x58)
    // 0x48, the last blocked way, which AddBlockedCon takes; GetDestination's first three dwords
    blocked_con blocked;
    int node_index;                     // 0x58, the current normal way point in nodes, -1 for none
    int spec_index;                     // 0x5c, the current special node in specnodes, -1 for none
    uint search_time;                   // 0x60, the game's time UpdateSpec searches again at (DelayTest's)
    // 0x64, how long the walker has been stuck: Update counts it up and down, and ForceRight, a climb, a strafe or a
    // failed path follow at its thresholds (a job freezes where it passes 10); Tick gives it to HumanMoveTo
    uint stuck_count;
    C_actor *obstacle;                  // 0x68, the actor the path goes around (UpdateSpec opens it if it is a door)
    int obstacle_corner;                // 0x6c, the corner of its bounding points the path goes round
    bool spec_found;                    // 0x70, GetSpecNode* found a way round (the name is a guess)
    bool walk_only;                     // 0x71, set by Update: Tick walks, doesn't run
    S_vector target;                    // 0x74, where the walker heads (Tick's HumanMoveTo)
    S_vector node_pos;                  // 0x80, the current normal way point's centre
    // 0x8c (PS2 0x90), AIPATH_*: Tick and Update take 1 for the normal way points, 2 for the special ones, 3 and 4 end
    // it (the name is ours)
    int state;
    float reach_sq;                     // 0x90, the square of the radius the way point counts as reached within
    uchar unknown_94[4];                // 0x94, nothing touches them; GetOptimalPath's new allocates the 0x9c bytes
    // 0x98, the special point the path reaches next (the name is ours): an actor of its name is looked up once there
    check_seg_special_1 *special;

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    S_vector &GetLastPos()
    {
        return last_pos;
    }
    std::vector<ai_path_node> &GetNodes()
    {
        return nodes;
    }
    std::vector<ai_path_specnode> &GetSpecnodes()
    {
        return specnodes;
    }
    std::vector<ai_actor_evading> &GetEvading()
    {
        return evading;
    }
    blocked_con &GetBlocked()
    {
        return blocked;
    }
    int GetNodeIndex() const
    {
        return node_index;
    }
    void SetSpecIndex(int value)
    {
        spec_index = value;
    }
    void SetSearchTime(uint value)
    {
        search_time = value;
    }
    void SetStuckCount(uint value)
    {
        stuck_count = value;
    }
    C_actor *GetObstacle() const
    {
        return obstacle;
    }
    void SetObstacle(C_actor *value)
    {
        obstacle = value;
    }
    void SetWalkOnly(bool b)
    {
        walk_only = b;
    }
    const S_vector &GetNodePos() const
    {
        return node_pos;
    }
    check_seg_special_1 *GetSpecial() const
    {
        return special;
    }
    void SetSpecial(check_seg_special_1 *value)
    {
        special = value;
    }
};

// The path's vectors' helpers the original kept at jp_ai_checkpoints.cpp's end: the nodes' insert(P, x) (with
// insert(P, 1, x) inlined in it), their erase, the special nodes' and the evaded actors' erase (folded with other
// vectors' of their element sizes), the nodes' insert(P, n, x), _Ucopy and _Construct
// TEMPLATE: GAME 0x504d60
// ?insert@?$vector@Uai_path_node@@V?$allocator@Uai_path_node@@@std@@@std@@QAEPAUai_path_node@@PAU3@ABU3@@Z

// TEMPLATE: GAME 0x504f80
// ?erase@?$vector@Uai_path_node@@V?$allocator@Uai_path_node@@@std@@@std@@QAEPAUai_path_node@@PAU3@0@Z

// TEMPLATE: GAME 0x504fd0
// ?erase@?$vector@Uai_path_specnode@@V?$allocator@Uai_path_specnode@@@std@@@std@@QAEPAUai_path_specnode@@PAU3@0@Z

// TEMPLATE: GAME 0x505070
// ?insert@?$vector@Uai_path_node@@V?$allocator@Uai_path_node@@@std@@@std@@QAEXPAUai_path_node@@IABU3@@Z

// TEMPLATE: GAME 0x505370
// ?_Ucopy@?$vector@US_COLBODY_EMITOR@@V?$allocator@US_COLBODY_EMITOR@@@std@@@std@@IAEPAUS_COLBODY_EMITOR@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x4d29e0
// ?_Ufill@?$vector@US_COLBODY_EMITOR@@V?$allocator@US_COLBODY_EMITOR@@@std@@@std@@IAEXPAUS_COLBODY_EMITOR@@IABU3@@Z

// TEMPLATE: GAME 0x5053b0
// ?_Construct@std@@YIXPAUai_path_node@@ABU2@@Z

// ai_path's implicit destructor and its scalar deleting destructor (the class's comment says where they are used)
// SYNTHETIC: GAME 0x439240
// ??1ai_path@@QAE@XZ

// SYNTHETIC: GAME 0x51afa0
// ??_Gai_path@@QAEPAXI@Z

// ai_wayfind::place_flags (the names are ours): the place is within no web node's width, so the path gets a node of
// its own there; FindStartCheckpoint sets the first, FindEndCheckpoint the second (FindWayFORWARD_V3 sets it where
// its place is within the last node's width)
#define WAYFIND_START_OFF_WEB 1
#define WAYFIND_END_OFF_WEB 2

// The AI's way finding (PS2 ai_wayfind, PS2's jp_ai_checkpoints.cpp, the PC's file at 0x4f8490-0x5053fc, whose
// methods take AIManager's as their object), AIManager's member at 0xc (PS2's at 0x10), 0x84 bytes. The members up to
// 0x48 are the searches' state, which the pathfinding's callbacks (fx*, free functions) read: the PC's methods write
// and read them through AIManager.wayfind too, by their absolute addresses, never through this. AIManager's
// constructor (0x538760) calls the police's first vector's constructor out of line only with about six S_vector
// constructors in this class before it (pending inline calls), and six there are.
class ai_wayfind
{
public:
    // The searches' state, which the callbacks read (the names are ours): the place the search starts from (the
    // danger's for RUNAWAY), the place it heads for, the unit direction between them, the end the callbacks found
    S_vector from;                      // 0x0
    S_vector to;                        // 0xc
    S_vector dir;                       // 0x18
    S_vector found_pos;                 // 0x24
    float min_dist;                     // 0x30, FORWARD's: the square of the distance the end has to keep
    int unknown_34;                     // 0x34, nothing touches it
    float run_dist_sq;                  // 0x38, RUNAWAY's: the square of the distance to run, at most 400
    // 0x3c, fxForward2FuncV1 leaves 0, 1 (a node farther from the target found, 666666) or 2 (within reach),
    // fxForward2EndFuncV1's switch turns it into its verdict (the name is a guess)
    int forward_state;
    int target_node;                    // 0x40, FORWARD_V3's: the target's node, -1 for none
    int target_node2;                   // 0x44, and the other node of its connection, the same where it stands on one
    bool unknown_48;                    // 0x48, FindWayFORWARD_V2 and V3 set it false, nothing reads it
    // 0x4c (PS2 0x80, which PS2's ai_manager::Init reserves 100 of), the web's nodes of the way a search found
    std::vector<uint> path_nodes;
    // 0x5c (the name is ours), the blocked ways the searches leave out (C_entity's, C_dog's), set before a search and cleared after it
    std::vector<blocked_con> *blocked_cons;
    S_vector start_pos;                 // 0x60, FindStartCheckpoint's place
    S_vector end_pos;                   // 0x6c, FindEndCheckpoint's place
    uint place_flags;                   // 0x78, WAYFIND_*, GetPosition's found
    uint start_node;                    // 0x7c, the web's node at start_pos, -1 for none (GetPosition's node)
    uint end_node;                      // 0x80, passed to vector<uint>::insert by address at 0x4fb84d, -1 for none

    // PS2 names in PS2's order, which the PC's file keeps (the parameters' names are ours). The path's nodes from the
    // web's nodes, from three or from one and two places; the path the last search found; the web's nodes the search
    // starts from and ends at; the ways a search finds, true where it found one, which GetOptimalPath then gives: the
    // shortest from one place to another, to the nearest corner's cover (into info), away from the first place by
    // dist, forward to a place or to a human, and the search's (mode 7 for the three kinds of way points); whether a
    // corner hides a human who looks round it along dir from pos
    void GetPathNode(C_web_node *prev, C_web_node *node, C_web_node *next, ai_path_node *pnode);  // 0x4f9300
    void GetPathNode(C_web_node *node, const S_vector &a, const S_vector &b, ai_path_node *pnode);  // 0x4f9950
    ai_path *GetOptimalPath();          // 0x4f9be0
    void FindStartCheckpoint(S_vector &pos, uint mode, bool use_blocked);  // 0x4fb220
    void FindEndCheckpoint(S_vector &pos, uint mode, bool use_blocked);  // 0x4fb6e0
    // The web's node at pos: found's bit 1 set if there is one
    void GetPosition(S_vector &pos, uint *node, uint *found, uint mode);  // 0x4fbae0
    bool FindWaySHORTEST(S_vector &from, S_vector &to, uint mode, bool use_blocked);  // 0x4fbb20
    bool FindWayCORNERNEAR(S_vector &pos, S_vector &target, uint mode, ai_corner_hide_info *info,
        bool avoid_blocked);  // 0x4fbd50
    bool FindWayRUNAWAY_V1(S_vector &danger, S_vector &pos, float dist, uint mode, bool blocked);  // 0x4fc260
    bool FindWayFORWARD_V2(S_vector &pos, S_vector &to, float min_dist, uint mode, bool blocked);  // 0x4fc640
    bool FindWayFORWARD_V3(S_vector &pos, S_vector &to, C_human *human, C_human *target, float min_dist, uint mode,
        bool blocked);                  // 0x4fcaf0
    bool FindWaySEARCH(ai_check_search *search, uint mode, uint flags, bool blocked);  // 0x4fcfd0
    bool hasCornerVisHide(ai_seg_corner *corner, S_vector &target, S_vector &pos, S_vector &dir, uint *sides,
        bool crouched, float range);    // 0x4fd330
    // The corner nearest the way between two places that hides one from the other; the search's weights of the
    // segments; where two lines cross on the ground; the left and right edges of a path's node; the nearest point
    bool FindCORNERNEAR(S_vector &pos, S_vector &target, ai_corner_hide_info *info);  // 0x503230
    void WeightCheckpoints(ai_check_search *search, std::vector<uint> *segs, uint node, uint prev, uint mode,
        uint flags);  // 0x503450
    bool Compute2DIntersection(S_vector2 *out, S_vector2 *p1, S_vector2 *p2, S_vector2 *d1, S_vector2 *d2);  // 0x503960
    void GetLR(S_vector *a, S_vector *b, S_vector *c, ai_path_node *pnode, float width1, float width2,
        float width3);                // 0x5039e0
    void ComputeNearestPoint(S_vector *out, S_vector *from, S_vector *to, S_vector *pos, float width1, float width2);  // 0x5045a0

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

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    const S_vector &GetFrom() const
    {
        return from;
    }
    const S_vector &GetTo() const
    {
        return to;
    }
    void SetFoundPos(const S_vector &value)
    {
        found_pos = value;
    }
    const float &GetRunDistSq() const
    {
        return run_dist_sq;
    }
    void SetRunDistSq(float value)
    {
        run_dist_sq = value;
    }
    int GetForwardState() const
    {
        return forward_state;
    }
    void SetForwardState(int value)
    {
        forward_state = value;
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
    int unknown_0;                      // 0x0, nothing touches it
    check_seg_clusters segments;        // 0x4
    ai_wayfind wayfind;                 // 0xc (PS2 0x10)
    ai_police_nastenka police;          // 0x90 (PS2 0xb0)
    ai_groups groups;                   // 0xc4 (PS2 0xdc)
    ai_follow_manager follow;           // 0xec (PS2 0xfc)
    ai_fight_manager fight;             // 0x100 (PS2 0x10c)
    ai_sight_manager sight;             // 0x110 (PS2 0x118)

    // PS2's ai_check_builder's methods, whose object the PC's takes at AIManager's start (PS2 names; the parameters'
    // names are ours): the directions of Dir8TableN around pos with room within range (a bit each; the threshold of
    // room into the third parameter), v turned about the y axis by the angle, and the direction's number
    uint TestSpace8RExt(S_vector &pos, float range, float *threshold);  // 0x4f8030
    void RotateVect(S_vector &v, float angle);  // 0x4f8330
    uint GetOrientation(S_vector &dir); // 0x4f8390

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    check_seg_clusters &GetSegments()
    {
        return segments;
    }
    ai_wayfind &GetWayfind()
    {
        return wayfind;
    }
    ai_police_nastenka &GetPolice()
    {
        return police;
    }
    ai_groups &GetGroups()
    {
        return groups;
    }
    ai_follow_manager &GetFollow()
    {
        return follow;
    }
    ai_fight_manager &GetFight()
    {
        return fight;
    }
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
