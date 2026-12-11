#pragma once

#include "Main.h"

#include <vector>

#include "I3D/I3d_math.h"

class C_chunk;

// The walking paths' web (PS2 C_web_path, C_web_node and C_web_connection, pathweb.cpp). The classes are packed, as
// PS2's are (its C_web_path is 0x31 bytes, with its vtable at 0x2d): the PC's node is 0x1e bytes, its connection 8 and
// its path 0x1d, the sizes its new[] and new take. PS2's path also has a help memory the pathfinding allocates from
// (AllocHelpMem, FreeHelpMem, GetNextHlpMemBlock), which the PC's hasn't.

#pragma pack(push, 1)

// The magic of the nodes' file (the name is ours)
#define WEB_NODES_MAGIC 0x1abcedf

// No node or connection: FindConnIdx's result, the pathfinding's node before the first (the name is ours)
#define WEB_NONE 0xffff

// The flags of the nodes and their connections (C_web_node::flags, C_web_connection::flags)
// The connection is selected in the editor: ReleaseSelect clears it, FindSelectedLine looks for it (the name is ours)
#define WEBF_SELECTED 0x40
// The connection is the closed way of a one-way pair: FlipOneWay moves it to the connection back, the paths don't
// take it (the name is ours)
#define WEBF_ONEWAY 0x80
// A rail's node whose track has been searched for semaphores: C_railway::GameInit's first vehicle on a track sets it on
// each node it walks and a later one whose node has it skips the search; DeRiciConns clears it, as WEBF_BLOCKED (the
// name is ours). The webs some missions ship were saved after such a run: every node of their tracks with a vehicle
// has it (0x1004, 0x1008, 0x1804).
#define WEBF_SEMA_SEARCHED 0x1000
// Closed: the script's BLOCK_CHECKPOINT sets it on a node and the connections to it; the paths don't take such a
// connection, GetNearNode skips such a node (the name is ours)
#define WEBF_BLOCKED 0x4000
// A stop (the name is ours, after PS2's C_railway::IsStopPoint, which tests it): a node type of LegalConnect's group
// with WEBF_RAIL, on nodes only, never on a connection. The rail vehicles stop there (C_railway's and C_wagon's
// IsStopPoint, MustStop, AI), and C_rail_generator::GameInit builds a track from each stop it finds (a track without
// one isn't built). The game's data has it only on nodes between two of WEBF_RAIL: the city's tram stops (up to
// 79 in a mission, a node for each direction), and in mise06-autodrom the race's camera points, which
// C_circuit::LoadGatesFromScene takes by it. C_seagull::GameInit starts its ring at the stop nearest the frame, but no
// mission's scene has seagulls.
#define WEBF_STOP 0x8
// The nodes' flags LegalConnect tests: the nets (8 and 4 make a connection's flags 4; the names are ours)
// The narrow sidewalk net, ~7300 nodes of 1.5 m a mission: the generators' pedestrians walk only these (the name is a
// guess)
#define WEBF_PEDESTRIAN 0x1
// The wide net of the open areas, ~7600 nodes of 5.4 m: dogs, pumpers and free pedestrians walk it, the generators'
// pedestrians never (the name is a guess)
#define WEBF_WALK_AREA 0x2
// The rail net: the tram lines, ~1450 nodes two connections each, which WEBF_STOP nodes lie beside
#define WEBF_RAIL 0x4
// The passages linking the two walking nets, 20 to 43 nodes of 0.5 m a mission at y -4 to -7, reached only by a mode
// 0x13 search; no code names it but LegalConnect (the name is a guess)
#define WEBF_PASSAGE 0x10
// A rail's node a semaphore's crossing lies by (C_railway::GameInit's and C_rail_generator::GameInit's), which
// IsSemaPoint, MustStop and AI test (the name is ours). The saved webs (WEBF_SEMA_SEARCHED) have it on 21 nodes, each
// within 6 m of a road node of a crossing with a semaphore, GameInit's test.
#define WEBF_SEMAPHORE 0x800
// The node flag of a crossing, where a pedestrian turns or goes back (C_traffic_element's AI; a guess)
#define WEBF_CROSSING 0x200
// GetNearNode's flags for a node of any kind (the name is ours)
#define WEB_NODES_ANY 0xffff

// A node's connection to another (PS2 name), 8 bytes, the size the node's Resize allocates them by. Its destructor is
// declared and empty: the node's delete[] destroys them through the empty function 0x404990.
class C_web_connection
{
public:
    // The names are ours
    ushort node;                        // 0x0, the other node
    ushort flags;                       // 0x2, WEBF_*
    float distance;                     // 0x4, AddConn's

    // The node's Resize constructs them through the copy at the file's end
    // FUNCTION: GAME 0x54d2b0
    C_web_connection()
    {
        node = 0;
        flags = 0;
    }
    ~C_web_connection() {}

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    ushort GetNode() const
    {
        return node;
    }
    void SetNode(ushort value)
    {
        node = value;
    }
    const ushort &GetFlags() const
    {
        return flags;
    }
    void SetFlags(ushort value)
    {
        flags = value;
    }
    const float &GetDistance() const
    {
        return distance;
    }
    void SetDistance(float value)
    {
        distance = value;
    }
};

class C_web_node
{
public:
    S_vector pos;                       // 0x0 (PS2 GetPos's), the radar's edges are drawn through it
    // The names are ours
    ushort flags;                       // 0xc, WEBF_*, PS2 C_web_path::AddNode's
    ushort id;                          // 0xe (PS2 0xe), what FindNodeID finds, C_wagon::GetLastNode's
    // 0x10, the width around the node in centimetres in the low 16 bits (ai_loc::Update tests the connections with it;
    // the name is a guess): a dword, which the constructor sets and the path's Resize copies whole, read by both builds
    // as its low 16 bits, converted as unsigned
    uint width;
    // 0x14, the check segment's description packed in one dword, which FindWaySEARCH unpacks with
    // ai_check_desc::UNPACKDATA; check.bin has real values, the constructor sets 0
    uint packed_desc;
    C_web_connection *conns;            // 0x18
    uchar max_conns;                    // 0x1c
    uchar num_conns;                    // 0x1d

    // The path's Resize constructs them through the copy at the file's end
    // FUNCTION: GAME 0x54d2c0
    C_web_node()
    {
        pos.x = 0.0f;
        pos.y = 0.0f;
        pos.z = 0.0f;
        flags = 0;
        id = 0;
        width = 50;
        packed_desc = 0;
        conns = NULL;
        max_conns = 0;
        num_conns = 0;
    }
    ~C_web_node();

    // PS2 names. PS2's Resize also takes the path, whose help memory it allocates from.
    void Resize(ushort num);
    void AddConn(ushort node, S_vector from, S_vector to, ushort flags);
    void DeleteConn(ushort i);
    ushort FindConnIdx(ushort node);

    // PS2 name (PS2's is out of line, returning the vector by value)
    // FUNCTION: GAME 0x438ee0
    S_vector GetPos() const
    {
        return S_vector(pos.x, pos.y, pos.z);
    }
    // The connection, NULL past the last (the name is ours; PS2's ai_loc::Update has the same test inline). The
    // first out-of-line copy is jp_ai_checkpoints.cpp's (fxForward2FuncV1's calls).
    // FUNCTION: GAME 0x504d30
    C_web_connection *GetConn(ushort i) const
    {
        return i < num_conns ? &conns[i] : NULL;
    }
    // The width in centimetres, the dword's low 16 bits (the name is ours): the way points' and the searches'
    // out-of-line calls in jp_ai_checkpoints.cpp fit it
    uint GetWidth() const
    {
        return width & 0xffff;
    }

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    ushort GetFlags() const
    {
        return flags;
    }
    void SetFlags(ushort value)
    {
        flags = value;
    }
    ushort GetId() const
    {
        return id;
    }
    void SetId(ushort value)
    {
        id = value;
    }
    void SetWidth(uint value)
    {
        width = value;
    }
    uint GetPackedDesc() const
    {
        return packed_desc;
    }
    void SetPackedDesc(uint value)
    {
        packed_desc = value;
    }
    C_web_connection *const &GetConns() const
    {
        return conns;
    }
    void SetConns(C_web_connection *value)
    {
        conns = value;
    }
    void SetMaxConns(uchar value)
    {
        max_conns = value;
    }
    uchar NumConns() const
    {
        return num_conns;
    }
    void SetNumConns(uchar value)
    {
        num_conns = value;
    }
};

// The pathfinding's callbacks (the names are ours): the cost of the connection from one node to another, and the
// test of a node as the path's end
typedef float (*t_web_cost_func)(ushort from, ushort to, uchar conn);
typedef int (*t_web_end_func)(ushort node);

// VTABLE: GAME 0x6251f8
class C_web_path
{
public:
    // PS2's FindPath's work array, one for each node (PS2 name; 8 bytes on PS2): the node the path came from and its
    // distance (the names are ours)
    struct S_pathfind
    {
        ushort from;                    // 0x0
        float distance;                 // 0x2

        S_pathfind()
        {
            from = WEB_NONE;
            distance = 1e10f;
        }
    };

    // The names are ours
    C_web_node *nodes;                  // 0x4
    uint max_nodes;                     // 0x8 (PS2 0x4), the array's size, which Resize grows
    uint num_nodes;                     // 0xc, the nodes' count, by PS2's ClearNode (PS2 0x8)
    uint grow_size;                     // 0x10 (PS2 0xc), what Resize grows the array by (50 for the mission's)
    S_pathfind *pathfind;               // 0x14 (PS2 0x24), num_pathfind of them
    uint num_pathfind;                  // 0x18 (PS2 0x28)
    bool finding_by_roads;              // 0x1c (PS2 0x2c), set by FindPath while its FindPath_FastByRoads runs

    // Inline: C_mission::Init has it inlined. VC6 stores the vtable after the initializers and before the body, and the
    // original's comes after the last four members (PS2's, which stores its vtable first, has the same split).
    C_web_path(uint grow) :
        grow_size(grow),
        pathfind(NULL),
        num_pathfind(0),
        finding_by_roads(false)
    {
        nodes = NULL;
        max_nodes = 0;
        num_nodes = 0;
    }
    // Not virtual: UnInit calls it directly
    ~C_web_path();

    // PS2 name. Inline: C_mission::Close has it inlined. PS2's also clears each node's connections and frees the nodes
    // unless its help memory holds them; the PC's keeps the nodes and frees only the array PS2 frees with them.
    void ClearNode()
    {
        num_nodes = 0;
        delete[] pathfind;
        pathfind = NULL;
        num_pathfind = 0;
        finding_by_roads = false;
    }
    // A node by its index (the name is ours): the AI's searches (jp_ai_checkpoints.cpp) read the nodes through it, as
    // their inline budget shows
    C_web_node &GetNode(uint i)
    {
        return nodes[i];
    }

    // PS2 names, in the PC's order
    void Resize(uint num);
    bool LegalConnect(uint node1, uint node2, ushort &conn);
    // Reads the nodes of the mission's check.bin, which C_mission::Open calls directly, as PS2's
    void LoadNodes(C_chunk *chunk);
    // The index of the node with the id, -1 for none
    int FindNodeID(ushort id);
    bool FindPath_FastByRoads(uint from, uint to, std::vector<uint> *path, ushort flags);
    bool FindPath(uint from, uint to, std::vector<uint> *path, ushort flags);
    bool FindPathCompFunc(uint from, uint to, std::vector<uint> *path, t_web_cost_func cost, ushort flags);
    bool FindPathCompFunc(uint from, t_web_end_func end, std::vector<uint> *path, t_web_cost_func cost,
        ushort flags);
    // The node nearest pos with one of the flags (and without WEBF_BLOCKED), -1 for none; where radius is above
    // 0, nodes closer than it are skipped (a minimum, not a reach). A binary search: the nodes are sorted by x
    // (SortNodesByX). The parameters' names are ours.
    int GetNearNode(const S_vector &pos, float radius, ushort flags);
    bool IsSorted();
    // PS2 name, which C_game::Init calls
    void DeRiciConns();
    bool FindPathCompFuncJIPO(uint from, t_web_end_func end, std::vector<uint> *path, t_web_cost_func cost,
        ushort flags);

    // PS2's virtual functions in PS2's order, but for SaveNodes, which the PC hasn't (its vtable has 14 entries, PS2's
    // 15; the parameters each one's ret takes)
    virtual void AddNode(float x, float y, float z, ushort flags);
    virtual void DeleteNode(uint node);
    virtual void IncludeNode(uint node1, uint node2);
    virtual void DrawConnections();
    virtual void DebugFindPath(ushort, ushort);
    virtual void CreateConnect(uint node1, uint node2);
    virtual void ControlNodeConn(uint node);
    virtual int SelectLine(int, int);
    virtual void ReleaseSelect();
    virtual void FindSelectedLine(uint &node1, uint &node2);
    virtual void SortNodesByX();
    virtual void MergeNodes(C_chunk *chunk);
    virtual void RecompileDistance(uint node);
    virtual void FlipOneWay(uint node1, uint node2, bool both);

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    C_web_node *GetNodes() const
    {
        return nodes;
    }
    const uint &NumNodes() const
    {
        return num_nodes;
    }
};

#pragma pack(pop)

// PS2 name: a free function of the pathfinding (__fastcall under /Gr), which FindPathCompFuncJIPO calls
void _STDVECTCOPY(std::vector<uint> *dst, std::vector<uint> *src);
