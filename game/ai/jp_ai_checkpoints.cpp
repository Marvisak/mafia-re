// The AI's way finding (PS2 jp_ai_checkpoints.cpp; the PC's file is the one at 0x4f8490-0x5053fc, between
// jp_ai_actor_history.cpp and jp_ai_entity.cpp as the names sort, docs/game-files.md), written whole in PS2's order:
// the eight directions' tables, then what PS2 has at the end of its jp_ai_checkbuild.cpp (a frame's bounding points,
// the pathfinding's callbacks and ai_check_desc's unpacking), then ai_wayfind's searches and ai_path's walking, the
// vectors' helpers last (jp_ai_main.h).
//
// The searches read the mission's walking web and its nodes through accessors (C_mission::GetWebPath(),
// C_web_path::GetNode(), C_web_node::GetWidth() but in FindWayFORWARD_V2), most of them the game's time through
// C_game::GetGameTime(). GetSpecNodeA/B read the members directly.
//
// Open:
// - The three GetSpecNode searches still differ in their vector temporaries, register use and inlining.
//   For example, the original adds the lift vector's zero x and z from memory. VC6 folds some of those
//   additions here. GetSpecNodeB and C also have different frame sizes.
// - Tick's human and its temporaries in each other's registers.
// - The tables' .bss: the original's is in their definition order, ours in VC6's hash order.

// The engine's math first: under /YX the vector operators' copies then come due among the file's functions, as the
// original's do, and the functions behind them are compiled knowing them (FindEndCheckpoint). windows.h whole in
// front of it: lean, its AddJob macro is missing and ai_action_manager::AddJob gets another name than its
// definition's.
#if defined(_MSC_VER) && _MSC_VER == 1200
#define GAME_S_VECTOR_CTOR_OUTOFLINE
#endif
#define GAME_S_VECTOR_AI_DISTANCE
#define GAME_S_VECTOR_MAGNITUDE_STEPWISE
#define GAME_S_VECTOR_NORMALIZE_SAVED_XYZ
#define GAME_S_VECTOR_NORMALIZE_SEPARATE_FACTOR
#include <windows.h>
#include "I3D/I3d_math.h"
#include "ai/jp_ai_main.h"

#include "actors/C_dog.h"
#include "actors/C_door.h"
#include "actors/C_human.h"
#include "actors/C_movement.h"
#include "ai/jp_ai_entity.h"
#include "ai/jp_ai_segments.h"
#include "ai/pathweb.h"
#include "collision/g_colls.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "vehicles/C_car.h"
#include "vc6_inlining.h"

// The collisions hasCornerVisHide's line to the target takes into account (a mask; jp_ai_entity.h's WATCH_COLL_FLAGS
// for its watch is the same; the name is a guess)
#define CORNER_COLL_FLAGS 0x348d02

// How many nodes FindStartCheckpoint and FindEndCheckpoint try for a clear line to the place (the name is ours)
#define CHECKPOINT_TRIES 16

// The world's up (PS2 name, one of PS2's header statics: tools.cpp's comment lists them). The original's other two
// here, Dir8TableN and Dir8Table, are jp_ai_checkbuild.cpp's. Their .bss is in their definition order, which VC6's hash
// of these names doesn't give (open).
// GLOBAL: GAME 0x646c00
static S_vector UP(0.0f, 1.0f, 0.0f);

// The ground points of a frame's bounding box, appended to points (PS2 name; PS2's is jp_ai_checkbuild.cpp's): the four
// corners of its hierarchy's box at half its height, 0.7 out on each side, false for no frame
// FUNCTION: GAME 0x4f86e0
bool GetBoundPoints2D(std::vector<S_vector2> &points, I3D_frame *frm)
{
    if (!frm)
        return false;
    I3D_bvolume bvol;
    frm->GetHRBoundVolume(bvol);
    S_matrix m = frm->GetMatrix();
    float y = (bvol.bbox.max.y + bvol.bbox.min.y) * .5f;
    S_vector corners[4];
    corners[0] = S_vector(bvol.bbox.min.x - .7f, y, bvol.bbox.min.z - .7f);
    corners[1] = S_vector(bvol.bbox.max.x + .7f, y, bvol.bbox.min.z - .7f);
    corners[2] = S_vector(bvol.bbox.max.x + .7f, y, bvol.bbox.max.z + .7f);
    corners[3] = S_vector(bvol.bbox.min.x - .7f, y, bvol.bbox.max.z + .7f);
    S_vector2 p;
    for (int i = 0; i < 4; i++)
    {
        corners[i] = corners[i] * m;
        p = S_vector2(corners[i].x, corners[i].z);
        points.push_back(p);
    }
    return true;
}

// The pathfinding's callbacks (PS2 names; PS2's are jp_ai_checkbuild.cpp's), which read the search's state in
// AIManager.wayfind: the cost of a connection and the test of a node as the end
// FUNCTION: GAME 0x4f8a00
float fxForwardShortest(ushort from, ushort to, uchar conn)
{
    C_web_node *nodes = act_mission->GetWebPath()->GetNodes();
    C_web_node *a = &nodes[from];
    C_web_node *b = &nodes[to];
    S_vector d = b->GetPos() - AIManager.GetWayfind().GetTo();
    float mult = 1.0f;
    float dist = d.Magnitude2();
    if (dist > AIManager.GetWayfind().GetRunDistSq())
        mult += (dist - AIManager.GetWayfind().GetRunDistSq()) * .5f;
    AIManager.GetWayfind().SetRunDistSq(dist);
    float cost = a->GetConn(conn)->GetDistance();
    return mult * cost;
}

// FUNCTION: GAME 0x4f8af0
int fxRunawayEndFuncV1(ushort node)
{
    C_web_node *n = &act_mission->GetWebPath()->GetNode(node);
    S_vector d = n->GetPos() - AIManager.GetWayfind().GetFrom();
    if (d.Magnitude2() > AIManager.GetWayfind().GetRunDistSq())
    {
        AIManager.GetWayfind().SetFoundPos(n->GetPos());
        return 1;
    }
    return 0;
}

// FUNCTION: GAME 0x4f8ba0
float fxRunawayFuncV1(ushort from, ushort to, uchar conn)
{
    C_web_node *nodes = act_mission->GetWebPath()->GetNodes();
    C_web_node *a = &nodes[from];
    C_web_node *b = &nodes[to];
    float cost = a->GetConn(conn)->GetDistance();
    S_vector dir;
    dir = b->GetPos() - a->GetPos();
    dir /= cost;
    dir.Normalize();
    float t = 2.0f - dir.Dot(AIManager.wayfind.dir);
    return cost * t * t;
}

// FUNCTION: GAME 0x4f8da0
int fxForward2EndFuncV1(ushort node)
{
    switch (AIManager.GetWayfind().GetForwardState())
    {
    case 0:
        return 0;
    case 1:
        return 3;
    case 2:
        return 1;
    }
    return 0;
}

// The last connection rereads the destination and adds Y and Z first for its length (0x4f8e97).
// At 0x4f8faa the distance check adds X and Z first. Rounding can change the selected route.
// FUNCTION: GAME 0x4f8dc0
float fxForward2FuncV1(ushort from, ushort to, uchar conn)
{
    C_web_node *nodes = act_mission->GetWebPath()->nodes;
    C_web_node *const &a = &nodes[from];
    C_web_node *b = &nodes[to];
    int first = AIManager.wayfind.target_node;
    int last = AIManager.wayfind.target_node2;
    S_vector dest;
    float result;
    S_vector diff;
    const S_vector &point = b->GetPos();
    S_vector d = point - AIManager.wayfind.to;
    float sq = d.Magnitude2();
    if (to == last && first != last && from != first)
    {
        AIManager.wayfind.forward_state = 2;
        dest = b->GetPos();
        diff = dest - AIManager.wayfind.to;
        result = diff.MagnitudeGroupedYZX() + a->GetConn(conn)->distance - (float)sqrt(sq);
    }
    else if (to == first || to == last)
    {
        AIManager.wayfind.SetForwardState(2);
        diff = a->GetPos() - AIManager.wayfind.to;
        result = diff.Magnitude() - (float)sqrt(sq);
    }
    else
    {
        diff = a->GetPos() - AIManager.wayfind.to;
        AIManager.wayfind.forward_state = 0;
        if ((diff.x * diff.x + diff.z * diff.z + diff.y * diff.y) < sq)
        {
            AIManager.wayfind.found_pos = a->GetPos();
            AIManager.wayfind.forward_state = 1;
            return 666666.0f;
        }
        if (sq < AIManager.wayfind.min_dist)
        {
            AIManager.wayfind.forward_state = 2;
            return a->GetConn(conn)->distance;
        }
        diff = b->GetPos() - a->GetPos();
        diff /= a->GetConn(conn)->distance;
        float t = 2.0f - diff.Dot(AIManager.wayfind.dir);
        float distance = a->GetConn(conn)->distance;
        return distance * (t * t);
    }
    if (result < 0.0f)
        result = 0.0f;
    return result;
}

// FUNCTION: GAME 0x4f9250
void ai_check_desc::UNPACKDATA(uint data)
{
    unknown_0 = data >> 24;
    unknown_4 = data >> 20 & 0xf;
    unknown_8 = data >> 16 & 0xf;
    unknown_c = data >> 8 & 0xff;
    unknown_10 = data & 0xff;
}

// FUNCTION: GAME 0x4f9290
void ai_check_desc::UNPACKRANGES(uint data)
{
    width = (data & 0xffff) * .01f;
    unknown_18 = (data >> 16 & 0xff) * .25f;
    range_scale = (data >> 24) * .25f;
}

// The path's node at node, from the way point before and after it (the first or last node of a path has the node
// itself for the missing one): its direction, its edges left and right of the way point as wide as the node, and
// where it heads
// FUNCTION: GAME 0x4f9300
void ai_wayfind::GetPathNode(C_web_node *prev, C_web_node *node, C_web_node *next, ai_path_node *pnode)
{
    if (!prev)
        prev = node;
    // Binding the converted pointer lets VC6 keep the null check and the vector temporaries in a 0x24-byte frame.
    const C_web_node *const &after = static_cast<const C_web_node *>(next);
    if (!after)
        next = node;
    if (prev == node) {
        pnode->dir = next->GetPos() - node->GetPos();
        pnode->dir.Normalize();
        S_vector side;
        side = pnode->dir.Cross(S_vector(0.0f, 1.0f, 0.0f));
        side *= node->GetWidth() * 0.01f;
        pnode->pos = node->GetPos();
        S_vector sum;
        sum = pnode->pos + side;
        pnode->left = sum;
        S_vector dif;
        dif = pnode->pos - side;
        pnode->right = dif;
        pnode->type = AIPATHNODE_STRAIGHT;
        return;
    }
    if (next == node) {
        pnode->dir = node->GetPos() - prev->GetPos();
        pnode->dir.NormalizeSavedXYZ();
        S_vector side;
        side = pnode->dir.Cross(S_vector(0.0f, 1.0f, 0.0f));
        side *= node->GetWidth() * 0.01f;
        pnode->pos = node->GetPos();
        S_vector sum;
        sum = pnode->pos + side;
        pnode->left = sum;
        S_vector dif;
        dif = pnode->pos - side;
        pnode->right = dif;
        pnode->type = AIPATHNODE_STRAIGHT;
        return;
    }
    GetLR(&prev->GetPos(), &node->GetPos(), &next->GetPos(), pnode, prev->GetWidth() * 0.01f,
        node->GetWidth() * 0.01f, next->GetWidth() * 0.01f);
}

// The original's inlined Normalize here sums y^2+z^2 before adding x^2 (0x4f998a-0x4f99a0), unlike S_vector::Normalize's
// x^2+y^2+z^2; the donor's helper reproduces that order for this one call site.
static __forceinline void NormalizePathNodeDirection(S_vector &dir)
{
    float square = dir.y * dir.y + dir.z * dir.z;
    square += dir.x * dir.x;
    if (fabs(square - 1.0f) < MRG_ZERO)
        return;
    if (square < MRG_ZERO)
    {
        if (dir.x != 0.0f)
            dir.x = dir.x < 0.0f ? -1.0f : 1.0f;
        else if (dir.z != 0.0f)
            dir.z = dir.z < 0.0f ? -1.0f : 1.0f;
        else
            dir.y = dir.y < 0.0f ? -1.0f : 1.0f;
        return;
    }
    float scale = 1.0f / (float)sqrt(square);
    dir.x *= scale;
    dir.y *= scale;
    dir.z *= scale;
}

// The path's node at node, from the direction it heads in and the place it heads for
// FUNCTION: GAME 0x4f9950
void ai_wayfind::GetPathNode(C_web_node *node, const S_vector &a, const S_vector &b, ai_path_node *pnode)
{
    pnode->pos = a;
    pnode->dir = b;
    NormalizePathNodeDirection(pnode->dir);
    S_vector side;
    side = pnode->dir.Cross(S_vector(0.0f, 1.0f, 0.0f));
    side *= node->GetWidth() * 0.01f;
    pnode->left = node->GetPos() + side;
    pnode->right = node->GetPos() - side;
    pnode->type = AIPATHNODE_STRAIGHT;
}

#if defined(_MSC_VER) && _MSC_VER == 1200
// VC6 needs the three-float constructor here so GetPathNode keeps its original code and
// GetOptimalPath sees its definition when allocating the vector temporaries.
inline S_vector::S_vector(float x, float y, float z) : x(x), y(y), z(z) {}
#endif

// The way the last search found, as an ai_path: the web's nodes of the way (path_nodes) become the path's nodes, with
// the places the search started at and ended in added at the ends where they aren't on the way's first and last
// connection. A search with no way gives NULL
// FUNCTION: GAME 0x4f9be0
ai_path *ai_wayfind::GetOptimalPath()
{
    C_web_node *prev;
    S_vector d;
    bool begin_ok = false;
    bool end_miss = false;
    bool end_ok = false;
    bool has_nearest = false;
    S_vector nearest;
    // The branches share one 60-byte waypoint, as in the original 0xb8-byte stack frame.
    ai_path_node pn;
    ai_path *path = new ai_path;
    path->GetBlocked().time = 0;
    path->nodes.clear();
    path->GetSpecnodes().clear();
    path->GetEvading().clear();
    path->SetSearchTime(0);
    path->SetSpecIndex(-1);
    path->SetObstacle(NULL);
    path->SetSpecial(NULL);
    path->GetLastPos().x = 0.0f;
    path->GetLastPos().y = 0.0f;
    path->GetLastPos().z = 0.0f;
    path->SetStuckCount(0);
    path->SetWalkOnly(false);
    uint count = path_nodes.size();
    if (count > 1)
    {
        if (place_flags & WAYFIND_START_OFF_WEB)
        {
            C_web_node *n0 = &act_mission->GetWebPath()->GetNode(path_nodes[0]);
            C_web_node *n1 = &act_mission->GetWebPath()->GetNode(path_nodes[1]);
            if (ai_path::isInConnection(n0->GetPos(), n1->GetPos(), start_pos, n0->GetWidth() * 0.01f,
                    n1->GetWidth() * 0.01f))
                begin_ok = true;
            else
            {
                uint i;
                bool found = false;
                for (i = 0; i < n0->num_conns; i++)
                {
                    n1 = &act_mission->GetWebPath()->GetNode(n0->GetConn(i)->node);
                    if (ai_path::isInConnection(n1->GetPos(), n0->GetPos(), start_pos,
                            n1->GetWidth() * 0.01f, n0->GetWidth() * 0.01f))
                    {
                        found = true;
                        break;
                    }
                }
                if (found)
                {
                    C_web_node *n2 = &act_mission->GetWebPath()->GetNode(path_nodes[1]);
                    S_vector p0, p1, pm;
                    p1 = n2->GetPos();
                    p0 = n0->GetPos();
                    pm = n1->GetPos();
                    float l1 = (p0 - p1).Magnitude();
                    float l2 = (pm - p0).Magnitude();
                    if (ai_path::areOverlaped(p1, p0, pm, n2->GetWidth() * 0.01f,
                            n1->GetWidth() * 0.01f, l1, l2))
                        begin_ok = true;
                    else
                    {
                        uint t = n0->GetConn(i)->node;
                        path_nodes.insert(path_nodes.begin(), t);
                        count++;
                        begin_ok = true;
                    }
                }
                else
                {
                    S_vector d1, d2;
                    d1 = n1->GetPos() - n0->GetPos();
                    d2 = start_pos - n0->GetPos();
                    d1.Normalize();
                    d2.Normalize();
                    if (d1.Dot(d2) > 0.0f)
                    {
                        ComputeNearestPoint(&nearest, &n0->GetPos(), &n1->GetPos(), &start_pos,
                            n0->GetWidth() * 0.01f, n1->GetWidth() * 0.01f);
                        has_nearest = true;
                    }
                }
            }
        }
        else
            begin_ok = true;
        if (place_flags & WAYFIND_END_OFF_WEB)
        {
            C_web_node *n1 = &act_mission->GetWebPath()->GetNode(path_nodes[count - 2]);
            C_web_node *n0 = &act_mission->GetWebPath()->GetNode(path_nodes[count - 1]);
            if (!ai_path::isInConnection(n1->GetPos(), n0->GetPos(), end_pos, n1->GetWidth() * 0.01f,
                    n0->GetWidth() * 0.01f))
            {
                uint i;
                bool found = false;
                for (i = 0; i < n0->num_conns; i++)
                {
                    n1 = &act_mission->GetWebPath()->GetNode(n0->GetConn(i)->node);
                    if (ai_path::isInConnection(n0->GetPos(), n1->GetPos(), end_pos,
                            n0->GetWidth() * 0.01f, n1->GetWidth() * 0.01f))
                    {
                        found = true;
                        break;
                    }
                }
                if (found)
                {
                    path_nodes.push_back(n0->GetConn(i)->node);
                    end_ok = true;
                }
                else
                    end_miss = true;
            }
            else
                end_ok = true;
        }
        else
            end_ok = true;
        for (uint i = 0; i < path_nodes.size(); i++)
        {
            C_mission *mission = act_mission;
            prev = i == 0 ? NULL : &act_mission->GetWebPath()->GetNode(path_nodes[i - 1]);
            C_web_node *cur = &mission->GetWebPath()->GetNode(path_nodes[i]);
            C_web_node *next = i == path_nodes.size() - 1 ? NULL : &mission->GetWebPath()->GetNode(path_nodes[i + 1]);
            GetPathNode(prev, cur, next, &pn);
            pn.web_node = path_nodes[i];
            path->GetNodes().push_back(pn);
        }
        if (end_miss)
        {
            d = end_pos - path->GetNodes()[path->nodes.size() - 1].pos;
            d.Normalize();
            pn.web_node = -1;
            pn.type = AIPATHNODE_STRAIGHT;
            pn.width = 0.5f;
            pn.left = end_pos;
            pn.right = end_pos;
            pn.pos = end_pos;
            pn.dir = d;
            path->nodes.push_back(pn);
        }
        if (begin_ok)
            path->node_index = 0;
        else
            path->node_index = -1;
        if (end_ok)
            path->nodes[path->nodes.size() - 1].pos = end_pos;
        if (has_nearest)
            path->nodes[0].pos = nearest;
        return path;
    }
    if (count == 1)
    {
        if (place_flags & WAYFIND_START_OFF_WEB)
        {
            C_web_node *n =&act_mission->GetWebPath()->GetNode(path_nodes[0]);
            for (uint i = 0; i < n->num_conns; i++)
            {
                C_web_node *m = &act_mission->GetWebPath()->GetNode(n->GetConn(i)->node);
                if (ai_path::isInConnection(m->GetPos(), n->GetPos(), start_pos, m->GetWidth() * 0.01f,
                        n->GetWidth() * 0.01f))
                {
                    path_nodes.insert(path_nodes.begin(), n->GetConn(i)->node);
                    begin_ok = true;
                    break;
                }
            }
        }
        if (place_flags & WAYFIND_END_OFF_WEB)
        {
            uint idx;
            if (path_nodes.size() > 1)
                idx = 1;
            else
                idx = 0;
            C_web_node *n = &act_mission->GetWebPath()->GetNode(path_nodes[idx]);
            uint i;
            bool found = false;
            for (i = 0; i < n->num_conns; i++)
            {
                C_web_node *m = &act_mission->GetWebPath()->GetNode(n->GetConn(i)->GetNode());
                if (ai_path::isInConnection(n->GetPos(), m->GetPos(), end_pos, n->GetWidth() * 0.01f,
                        m->GetWidth() * 0.01f))
                {
                    found = true;
                    break;
                }
            }
            if (!found)
                end_miss = true;
            else
            {
                // The original checks the connection again before appending it (0x4face0).
                if (path_nodes[0] != n->GetConn(i)->GetNode())
                    path_nodes.push_back(n->GetConn(i)->node);
                end_ok = true;
            }
        }
        else
            end_ok = true;
        if (path_nodes.size() > 1)
        {
            for (uint i = 0; i < path_nodes.size(); i++)
            {
                prev = i == 0 ? NULL : &act_mission->GetWebPath()->GetNode(path_nodes[i - 1]);
                C_web_node *cur = &act_mission->GetWebPath()->GetNode(path_nodes[i]);
                C_web_node *next = i == path_nodes.size() - 1 ? NULL : &act_mission->GetWebPath()->GetNode(path_nodes[i + 1]);
                GetPathNode(prev, cur, next, &pn);
                pn.web_node = path_nodes[i];
                path->GetNodes().push_back(pn);
            }
        }
        else if (end_ok)
        {
            GetPathNode(&act_mission->GetWebPath()->GetNode(path_nodes[0]),
                act_mission->GetWebPath()->GetNode(path_nodes[0]).GetPos(), S_vector(1.0f, 0.0f, 0.0f), &pn);
            pn.web_node = path_nodes[0];
            path->GetNodes().push_back(pn);
        }
        if (end_miss)
        {
            if (path->nodes.size())
            {
                d = end_pos - path->nodes[path->nodes.size() - 1].pos;
                d.Normalize();
                pn.left = end_pos;
                pn.right = end_pos;
                pn.pos = end_pos;
                pn.dir = d;
                pn.width = 0.5f;
                pn.type = AIPATHNODE_STRAIGHT;
                pn.web_node = -1;
                path->nodes.push_back(pn);
            }
            else
            {
                d = S_vector(1.0f, 0.0f, 0.0f);
                pn.left = end_pos;
                pn.right = end_pos;
                pn.pos = end_pos;
                pn.dir = d;
                pn.web_node = -1;
                pn.type = AIPATHNODE_STRAIGHT;
                pn.width = 0.5f;
                path->nodes.push_back(pn);
            }
        }
        if (begin_ok)
            path->node_index = 0;
        else
            path->node_index = -1;
        if (end_ok)
            path->nodes[path->nodes.size() - 1].pos = end_pos;
        return path;
    }
    delete path;
    return NULL;
}

// The web's node nearest pos that the way to it is clear for (a line from half a metre above pos to the node): the
// nodes a try finds blocked are marked (WEBF_BLOCKED) so that the next try looks past them (16 tries), unmarked
// after. start_node is the node, -1 for none; place_flags's bit 1 is set where pos is outside the node's width and
// inside none of its neighbours' (the position is on a way between nodes). With use_blocked the entities' blocked ways
// (blocked_cons) are dropped where expired, the others' nodes marked too. PS2's shape: the tries loop on a flag, the
// node's test after it.
// FUNCTION: GAME 0x4fb220
void ai_wayfind::FindStartCheckpoint(S_vector &pos, uint mode, bool use_blocked)
{
    std::vector<uint> marked;
    start_pos = pos;
    start_node = -1;
    uint tries = 0;
    bool blocked = true;
    marked.clear();
    if (use_blocked) {
        for (int i = blocked_cons->size() - 1; i >= 0; i--) {
            if ((*blocked_cons)[i].time < act_mission->GetGame()->GetGameTime())
                blocked_cons->erase(blocked_cons->begin() + i);
            else {
                act_mission->GetWebPath()->GetNode((*blocked_cons)[i].blocked_node).flags |= WEBF_BLOCKED;
                marked.push_back((*blocked_cons)[i].blocked_node);
            }
        }
    }
    S_vector p;
    p = pos;
    p.y += 0.5f;
    S_vector to;
    while (blocked && tries < CHECKPOINT_TRIES) {
        start_node = act_mission->GetWebPath()->GetNearNode(pos, -1.0f, mode);
        if (start_node == -1)
            return;
        S_vector a;
        S_vector d;
        a = act_mission->GetWebPath()->GetNode(start_node).GetPos();
        d = a - p;
        to = d;
        to.y += 0.2f;
        if (!gifCollision.TestLineV(p, to, NULL, NULL, COLF_ALL, 0))
            blocked = false;
        else {
            act_mission->GetWebPath()->GetNode(start_node).flags |= WEBF_BLOCKED;
            marked.push_back(start_node);
            tries++;
        }
    }
    uint k;
    if (blocked) {
        for (k = 0; k < marked.size(); k++)
            act_mission->GetWebPath()->GetNode(marked[k]).flags &= ~WEBF_BLOCKED;
        marked.clear();
        start_node = -1;
        return;
    }
    C_web_node *node = &act_mission->GetWebPath()->GetNode(start_node);
    // VC6 keeps the Y and Z differences on the x87 stack for the width test at 0x4fb564.
    S_vector e = pos - node->GetPos();
    if (e.Magnitude2() > (float)node->GetWidth() * (float)node->GetWidth() * 0.0001f) {
        bool matched = false;
        for (int j = 0; j < node->NumConns(); j++) {
            uint cn = node->GetConn(j)->GetNode();
            C_web_node *other = &act_mission->GetWebPath()->GetNode(cn);
            if (mode & other->flags) {
                S_vector f;
                f = pos - other->GetPos();
                if (f.Magnitude2() < (float)other->GetWidth() * (float)other->GetWidth() * 0.0001f) {
                    start_node = cn;
                    matched = true;
                    break;
                }
            }
        }
        if (!matched)
            place_flags |= WAYFIND_START_OFF_WEB;
    }
    for (k = 0; k < marked.size(); k++)
        act_mission->GetWebPath()->GetNode(marked[k]).flags &= ~WEBF_BLOCKED;
    marked.clear();
}

// FindStartCheckpoint's counterpart for the way's end (end_node, bit 2 of place_flags), which doesn't test the blocked
// ways and unmarks before it tests the connections.
// FUNCTION: GAME 0x4fb6e0
void ai_wayfind::FindEndCheckpoint(S_vector &pos, uint mode, bool use_blocked)
{
    std::vector<uint> marked;
    end_pos = pos;
    uint tries = 0;
    bool blocked = true;
    end_node = -1;
    marked.clear();
    S_vector p;
    p = pos;
    p.y += 0.5f;
    S_vector to;
    while (blocked && tries < CHECKPOINT_TRIES) {
        end_node = act_mission->GetWebPath()->GetNearNode(pos, -1.0f, mode);
        if (end_node == -1)
            return;
        S_vector a;
        a = act_mission->GetWebPath()->GetNode(end_node).GetPos();
        to = a - pos;
        to.y += 0.2f;
        if (!gifCollision.TestLineV(p, to, NULL, NULL, COLF_ALL, 0))
            blocked = false;
        else {
            act_mission->GetWebPath()->GetNode(end_node).flags |= WEBF_BLOCKED;
            marked.push_back(end_node);
            tries++;
        }
    }
    for (uint k = 0; k < marked.size(); k++)
        act_mission->GetWebPath()->GetNode(marked[k]).flags &= ~WEBF_BLOCKED;
    marked.clear();
    if (blocked) {
        end_node = -1;
        return;
    }
    C_web_node *node = &act_mission->GetWebPath()->GetNode(end_node);
    // The end test reads all three components from the stored vector at 0x4fb98e.
    S_vector e;
    e = pos - node->GetPos();
    if (e.Magnitude2ZXY() > (float)node->GetWidth() * (float)node->GetWidth() * 0.0001f) {
        for (uint j = 0; j < node->NumConns(); j++) {
            uint cn = node->GetConn(j)->node;
            C_web_node *other = &act_mission->GetWebPath()->GetNode(cn);
            if (mode & other->flags) {
                S_vector f;
                f = pos - other->GetPos();
                if (f.Magnitude2() < (float)other->GetWidth() * (float)other->GetWidth() * 0.0001f) {
                    end_node = cn;
                    goto done;
                }
            }
        }
        place_flags |= WAYFIND_END_OFF_WEB;
    }
done:;
}

// FUNCTION: GAME 0x4fbae0
void ai_wayfind::GetPosition(S_vector &pos, uint *node, uint *found, uint mode)
{
    place_flags = 0;
    FindStartCheckpoint(pos, mode, false);
    *node = start_node;
    *found = place_flags;
}

// The shortest way from one place to another into path_nodes (the web's nodes), false for none. With use_blocked the
// blocked ways' connections (blocked_con, not the node blocks) are marked for FindPath meanwhile. Open: the unmarking
// loop indexes the blocked ways as the FORWARD searches do, which gives the original's calls, but its addressing is
// the marking loop's reference's
// FUNCTION: GAME 0x4fbb20
bool ai_wayfind::FindWaySHORTEST(S_vector &from, S_vector &to, uint mode, bool use_blocked)
{
    path_nodes.clear();
    place_flags = 0;
    FindStartCheckpoint(from, mode, use_blocked);
    FindEndCheckpoint(to, mode, use_blocked);
    if (start_node == -1 || end_node == -1)
        return false;
    if (use_blocked) {
        for (int i = blocked_cons->size() - 1; i >= 0; i--) {
            blocked_con &bc = (*blocked_cons)[i];
            if (bc.time < act_mission->GetGame()->GetGameTime())
                blocked_cons->erase(blocked_cons->begin() + i);
            else if (bc.conn != BLOCKED_CON_NODE) {
                C_web_node *node = &act_mission->GetWebPath()->GetNode(bc.node);
                node->GetConn(bc.conn)->flags |= WEBF_BLOCKED;
            }
        }
    }
    bool found = act_mission->GetWebPath()->FindPath(start_node, end_node, &path_nodes, mode);
    if (!found)
        path_nodes.clear();
    if (use_blocked) {
        for (int i = blocked_cons->size() - 1; i >= 0; i--) {
            if ((*blocked_cons)[i].conn != BLOCKED_CON_NODE) {
                C_web_node &node = act_mission->GetWebPath()->GetNode((*blocked_cons)[i].node);
                node.GetConn((*blocked_cons)[i].conn)->flags &= ~WEBF_BLOCKED;
            }
        }
    }
    return found;
}

// The corner nearest to the way between two places that hides one from the other: its cover goes into info, and the way
// to it is the one the search found (PS2 name)
// FUNCTION: GAME 0x4fbd50
bool ai_wayfind::FindWayCORNERNEAR(S_vector &pos, S_vector &target, uint mode, ai_corner_hide_info *info,
    bool avoid_blocked)
{
    uint type;
    void *data;
    uint side;
    S_vector to_pos = pos - target;
    float dist = to_pos.Magnitude();
    S_vector dir = to_pos * (1.0f / dist);
    S_vector hide_pos, hide_dir;
    for (uint i = 0; i < AIManager.GetSegments().NumSegments(); i++)
    {
        check_seg *seg = AIManager.GetSegments().GetSegment(i);
        for (uint j = 0; j < seg->NumSpecials(); j++)
        {
            seg->GetSpecial(j, &type, &data);
            if (type == CHECK_SPECIAL_CORNER)
            {
                ai_seg_corner *corner = (ai_seg_corner *)data;
                if (fabs(corner->pos.y - target.y) < 1.5)
                {
                    S_vector to_corner = corner->pos - target;
                    float corner_dist = to_corner.Magnitude();
                    if (corner_dist <= dist)
                    {
                        S_vector corner_dir = to_corner / corner_dist;
                        if (dir.Dot(corner_dir) > 0.0f)
                        {
                            if (hasCornerVisHide(corner, target, hide_pos, hide_dir, &side, false, dist))
                            {
                                place_flags = 0;
                                FindStartCheckpoint(pos, mode, avoid_blocked);
                                FindEndCheckpoint(hide_pos, mode, avoid_blocked);
                                if (start_node != -1 && end_node != -1)
                                {
                                    AIManager.GetWayfind().run_dist_sq = 0.0f;
                                    AIManager.GetWayfind().to = target;
                                    int k;
                                    if (avoid_blocked)
                                    {
                                        for (k = blocked_cons->size() - 1; k >= 0; k--)
                                        {
                                            blocked_con &con = (*blocked_cons)[k];
                                            if (con.time < act_mission->GetGame()->GetGameTime())
                                                blocked_cons->erase(blocked_cons->begin() + k);
                                            else if (con.conn != BLOCKED_CON_NODE)
                                            {
                                                C_web_node &node = act_mission->GetWebPath()->GetNode(con.node);
                                                node.GetConn(con.conn)->flags |= WEBF_BLOCKED;
                                            }
                                        }
                                    }
                                    bool found = act_mission->GetWebPath()->FindPathCompFunc(start_node, end_node, &path_nodes, fxForwardShortest, mode);
                                    if (!found)
                                        path_nodes.clear();
                                    if (avoid_blocked)
                                    {
                                        for (k = blocked_cons->size() - 1; k >= 0; k--)
                                        {
                                            blocked_con &con = (*blocked_cons)[k];
                                            if (con.conn != BLOCKED_CON_NODE)
                                            {
                                                C_web_node &node = act_mission->GetWebPath()->GetNode(con.node);
                                                node.GetConn(con.conn)->flags &= ~WEBF_BLOCKED;
                                            }
                                        }
                                    }
                                    if (info && found)
                                    {
                                        info->corner = corner;
                                        info->pos = hide_pos;
                                        info->dir = hide_dir;
                                        info->side = side;
                                    }
                                    return found;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

// The dead budget unit used by FindWayRUNAWAY_V1's head (mixed 89837a24 jp_ai_checkpoints.cpp:860-864): the inliner
// expands the guarded call before the constant fold removes it; the three head calls spend the original's budget.
static inline void SpendWayfindBoundBudget(int n)
{
    if (n)
        S_vector(0.0f, 0.0f, 0.0f).Magnitude2();
}

// The way away from danger for the one at pos: the web's nodes of it into path_nodes, which ends dist (squared, at most
// 20 m) from danger; blocked says the entity's blocked ways are left out
// FUNCTION: GAME 0x4fc260
bool ai_wayfind::FindWayRUNAWAY_V1(S_vector &danger, S_vector &pos, float dist, uint mode, bool blocked)
{
    SpendWayfindBoundBudget(0);
    SpendWayfindBoundBudget(0);
    SpendWayfindBoundBudget(0);
    path_nodes.clear();
    place_flags = 0;
    FindStartCheckpoint(pos, mode, blocked);
    if (start_node == -1)
        return false;
    end_node = 0;
    if (blocked) {
        for (int i = blocked_cons->size() - 1; i >= 0; i--) {
            if ((*blocked_cons)[i].time < act_mission->GetGame()->GetGameTime())
                blocked_cons->erase(&(*blocked_cons)[i]);
            else if ((*blocked_cons)[i].conn != BLOCKED_CON_NODE) {
                C_web_node &node = act_mission->GetWebPath()->GetNode((*blocked_cons)[i].node);
                node.GetConn((*blocked_cons)[i].conn)->flags |= WEBF_BLOCKED;
            }
        }
    }
    AIManager.GetWayfind().from = danger;
    AIManager.GetWayfind().dir = pos - danger;
    AIManager.wayfind.dir.Normalize();
    AIManager.GetWayfind().run_dist_sq = dist * dist;
    if (AIManager.wayfind.run_dist_sq > 400.0f)
        AIManager.wayfind.run_dist_sq = 400.0f;
    bool found = act_mission->GetWebPath()->FindPathCompFunc(start_node, fxRunawayEndFuncV1, &path_nodes,
        fxRunawayFuncV1, mode);
    if (!found)
        path_nodes.clear();
    if (blocked) {
        for (int i = blocked_cons->size() - 1; i >= 0; i--) {
            if ((*blocked_cons)[i].conn != BLOCKED_CON_NODE) {
                C_web_node &node = act_mission->GetWebPath()->GetNode((*blocked_cons)[i].node);
                node.GetConn((*blocked_cons)[i].conn)->flags &= ~WEBF_BLOCKED;
            }
        }
    }
    end_pos = AIManager.wayfind.found_pos;
    return found;
}

// The way forward from pos to the place to: the web's nodes of it into path_nodes, and where the way ends, to if
// that is within the last node's width (a hundredth of its square), else the node's place; min_dist is the distance
// (squared) the callbacks go by
// FUNCTION: GAME 0x4fc640
bool ai_wayfind::FindWayFORWARD_V2(S_vector &pos, S_vector &to, float min_dist, uint mode, bool blocked)
{
    path_nodes.clear();
    place_flags = 0;
    FindStartCheckpoint(pos, mode, blocked);
    if (start_node == -1)
        return false;
    end_node = 0;
    if (blocked) {
        for (int i = blocked_cons->size() - 1; i >= 0; i--) {
            if ((*blocked_cons)[i].time < act_mission->GetGame()->GetGameTime())
                blocked_cons->erase(&(*blocked_cons)[i]);
            else if ((*blocked_cons)[i].conn != BLOCKED_CON_NODE) {
                C_web_node &node = act_mission->GetWebPath()->GetNode((*blocked_cons)[i].node);
                node.GetConn((*blocked_cons)[i].conn)->flags |= WEBF_BLOCKED;
            }
        }
    }
    AIManager.GetWayfind().from = pos;
    AIManager.wayfind.to = to;
    AIManager.wayfind.dir = to - pos;
    AIManager.wayfind.dir.Normalize();
    AIManager.wayfind.target_node = -1;
    AIManager.wayfind.target_node2 = -1;
    AIManager.wayfind.min_dist = min_dist;
    AIManager.wayfind.unknown_48 = false;
    bool found = act_mission->GetWebPath()->FindPathCompFunc(start_node, fxForward2EndFuncV1, &path_nodes,
        fxForward2FuncV1, mode);
    if (!found)
        path_nodes.clear();
    if (blocked) {
        for (int i = blocked_cons->size() - 1; i >= 0; i--) {
            if ((*blocked_cons)[i].conn != BLOCKED_CON_NODE) {
                C_web_node &node = act_mission->GetWebPath()->GetNode((*blocked_cons)[i].node);
                node.GetConn((*blocked_cons)[i].conn)->flags &= ~WEBF_BLOCKED;
            }
        }
    }
    uint count = path_nodes.size();
    if (count != 0) {
        C_web_node *node = &act_mission->GetWebPath()->GetNode(path_nodes[count - 1]);
        S_vector d = node->GetPos() - to;
        // The member read directly: GetWidth() here keeps the blocked loop's std::copy out of line
        float w = (float)(node->width & 0xffff);
        if (d.Magnitude2() < w * w * .0001f)
            end_pos = to;
        else
            end_pos = node->GetPos();
    }
    return found;
}

// The way forward from pos to the node where the human target is (or one of the connection's two): the web's nodes
// of it into path_nodes, flagged in place_flags's bit 2 where to is within the last node's width (a hundredth of its
// square); min_dist is the least distance (squared) the callbacks go by. human is not read (the name is a guess)
// FUNCTION: GAME 0x4fcaf0
bool ai_wayfind::FindWayFORWARD_V3(S_vector &pos, S_vector &to, C_human *human, C_human *target, float min_dist,
    uint mode, bool blocked)
{
    bool found;
    path_nodes.clear();
    place_flags = 0;
    FindStartCheckpoint(pos, mode, blocked);
    if (start_node == -1)
        return false;
    end_node = 0;
    if (blocked) {
        for (int i = blocked_cons->size() - 1; i >= 0; i--) {
            if ((*blocked_cons)[i].time < act_mission->GetGame()->GetGameTime())
                blocked_cons->erase(&(*blocked_cons)[i]);
            else if ((*blocked_cons)[i].conn != BLOCKED_CON_NODE) {
                C_web_node &node = act_mission->GetWebPath()->GetNode((*blocked_cons)[i].node);
                node.GetConn((*blocked_cons)[i].conn)->flags |= WEBF_BLOCKED;
            }
        }
    }
    float d2 = (act_mission->GetWebPath()->GetNode(target->GetLoc().GetNode()).GetPos() - to).Magnitude2();
    if (d2 < min_dist)
        d2 = min_dist;
    AIManager.GetWayfind().from = pos;
    AIManager.GetWayfind().to = to;
    AIManager.GetWayfind().dir = to - pos;
    AIManager.wayfind.dir.Normalize();
    AIManager.GetWayfind().min_dist = d2;
    AIManager.GetWayfind().unknown_48 = false;
    AIManager.wayfind.target_node = target->loc.node;
    AIManager.wayfind.target_node2 = target->loc.GetConnNode();
    if (start_node != AIManager.wayfind.target_node && start_node != AIManager.wayfind.target_node2) {
        found = act_mission->GetWebPath()->FindPathCompFuncJIPO(start_node, fxForward2EndFuncV1, &path_nodes,
            fxForward2FuncV1, mode);
        if (!found)
            path_nodes.clear();
        if (blocked) {
            for (int i = blocked_cons->size() - 1; i >= 0; i--) {
                if ((*blocked_cons)[i].conn != BLOCKED_CON_NODE) {
                    C_web_node &node = act_mission->GetWebPath()->GetNode((*blocked_cons)[i].node);
                    node.GetConn((*blocked_cons)[i].conn)->flags &= ~WEBF_BLOCKED;
                }
            }
        }
    } else
        path_nodes.push_back(start_node);
    uint count = path_nodes.size();
    if (count != 0) {
        C_web_node *node = &act_mission->GetWebPath()->GetNode(path_nodes[count - 1]);
        S_vector d = node->GetPos() - to;
        float w = (float)node->GetWidth();
        if (d.Magnitude2() < w * w * .0001f)
            place_flags |= WAYFIND_END_OFF_WEB;
    }
    end_pos = to;
    return found;
}

// The search for a place by the checkpoints' weights (PS2 name; the PC's parameters are the web's mode and the
// weights' flags): where it ends is end_node and end_pos, false for none
// FUNCTION: GAME 0x4fcfd0
bool ai_wayfind::FindWaySEARCH(ai_check_search *search, uint mode, uint flags, bool blocked)
{
    std::vector<uint> segs;
    path_nodes.clear();
    place_flags = 0;
    FindStartCheckpoint(search->pos, mode, blocked);
    if (start_node == -1)
        return false;
    segs.clear();
    ai_check_desc desc;
    desc.UNPACKRANGES(act_mission->GetWebPath()->GetNode(start_node).width);
    search->max_dist_sq *= desc.range_scale;
    search->max_dist_sq *= search->max_dist_sq;
    WeightCheckpoints(search, &segs, start_node, start_node, mode, flags);
    segs.clear();
    end_node = search->best_node;
    if (end_node == -1)
        return false;
    end_pos = act_mission->GetWebPath()->GetNode(end_node).GetPos();
    if (blocked)
    {
        for (int i = blocked_cons->size() - 1; i >= 0; i--)
        {
            if ((*blocked_cons)[i].time < act_mission->GetGame()->GetGameTime())
                blocked_cons->erase(&(*blocked_cons)[i]);
            else if ((*blocked_cons)[i].conn != BLOCKED_CON_NODE) {
                C_web_node &node = act_mission->GetWebPath()->GetNode((*blocked_cons)[i].node);
                node.GetConn((*blocked_cons)[i].conn)->flags |= WEBF_BLOCKED;
            }
        }
    }
    bool found = act_mission->GetWebPath()->FindPath(start_node, end_node, &path_nodes, mode);
    if (!found)
        path_nodes.clear();
    if (blocked)
    {
        for (int i = blocked_cons->size() - 1; i >= 0; i--)
        {
            if ((*blocked_cons)[i].conn != BLOCKED_CON_NODE) {
                C_web_node &node = act_mission->GetWebPath()->GetNode((*blocked_cons)[i].node);
                node.GetConn((*blocked_cons)[i].conn)->flags &= ~WEBF_BLOCKED;
            }
        }
    }
    return found;
}

// Whether the corner hides a human who looks round it along dir from pos (PS2 name): target is within range of the
// corner, and the direction to it within the corner's angle of one of its two edges; pos, dir and sides get the place
// and the way to look and which edge
// FUNCTION: GAME 0x4fd330
bool ai_wayfind::hasCornerVisHide(ai_seg_corner *corner, S_vector &target, S_vector &pos, S_vector &dir, uint *sides,
    bool crouched, float range)
{
    S_vector d;
    d = target - corner->pos;
    float dist2 = d.Magnitude2();
    if (dist2 > range * range)
        return false;
    if (dist2 < 9.0f)
        return false;
    S_vector2 to_target;
    to_target.x = d.x;
    to_target.y = d.z;
    to_target.Normalize();
    range = corner->angle * 1.25f;
    S_vector2 a, b;
    float angle = AngleTo2(corner->edges[0], to_target);
    if (angle < 0.0f)
        angle = -angle;
    if (angle < range)
    {
        angle = AngleTo2(corner->across, to_target);
        if (angle < 0.0f)
            angle = -angle;
        if (angle < range)
        {
            a = corner->edges[1];
            b = corner->edges[0];
            *sides = 0;
        }
        else
            return false;
    }
    else
    {
        angle = AngleTo2(corner->edges[1], to_target);
        if (angle < 0.0f)
            angle = -angle;
        if (angle < range)
        {
            S_vector2 n(-corner->across.x, -corner->across.y);
            angle = AngleTo2(n, to_target);
            if (angle < 0.0f)
                angle = -angle;
            if (angle < range)
            {
                a = corner->edges[0];
                b = corner->edges[1];
                *sides = 1;
            }
            else
                return false;
        }
        else
            return false;
    }
    if (gifCollision.TestLineH(corner->pos, d, NULL, NULL, CORNER_COLL_FLAGS, 0))
        return false;
    float k = 1.0f - (b.y * to_target.y + b.x * to_target.x);
    float c = crouched ? 0.4f : 0.6f;
    pos.x = corner->pos.x + a.x * (k + c);
    pos.y = corner->pos.y;
    pos.z = corner->pos.z + a.y * (k + c);
    if (k < 0.1f)
        k = 0.1f;
    pos.x -= to_target.x * k;
    pos.z -= to_target.y * k;
    dir.x = -to_target.x;
    dir.z = -to_target.y;
    dir.y = 0.0f;
    S_vector tmp = dir;
    pos += tmp * 0.1f;
    return true;
}

// FUNCTION: GAME 0x4fd630
void ai_path::Destroy()
{
    nodes.clear();
    specnodes.clear();
    evading.clear();
    spec_index = -1;
    node_index = -1;
}

// The three shoulder checks divide the same width by the segment length.
// 0x4fd817, 0x4fece0 and 0x4fff30 use 0x3e75c290, one float above 0.24f.
#define SPEC_NODE_SHOULDER_WIDTH 0.24000001f

// The special nodes around an actor or object in the way (version A, the one with the collision list), PS2's name;
// the obstacle's bounding points are taken in each of its three cases (the nearer hit, the farther, the only one), as
// PS2 and GetSpecNodeC have them
// FUNCTION: GAME 0x4fd6c0
void ai_path::GetSpecNodeA(S_vector from, S_vector to, S_plane &plane, C_actor *act,
    std::vector<g_collision_header *> &colls, uint depth, C_actor *act2)
{
    S_vector2 dmin;
    S_vector2 dmax;
    S_vector2 q;
    S_vector2 dn;
    VC6_LIMIT_INLINING(2);
    std::vector<S_vector2> pts;
    C_door *door;
    I3D_frame *frm;
    S_vector d;
    uint i;
    ai_actor_evading ev;
    if (depth > 8)
        return;
    switch (act->GetType()) {
    case ACTOR_ENTITY:
        gifCollision.DynSetNextCollOwnerMult(((C_entity *)act)->GetColls(), ((C_entity *)act)->NumColls(), NULL);
        break;
    case ACTOR_DOG:
        gifCollision.DynSetNextCollOwnerMult(((C_dog *)act)->GetColls(), 2, NULL);
        break;
    }
    S_vector side;
    side = to.Cross(UP);
    float len = side.Magnitude();
    if (len < .001f)
        return;
    side *= SPEC_NODE_SHOULDER_WIDTH / len;
    tDynamicCollObject *obj;
    tDynamicCollObject *obj2;
    S_vector hit1;
    S_vector hit2;
    if (stuck_count > 20) {
        obj = NULL;
        TestDetailLines(&from, &side, &to, &obj);
        obj2 = obj;
    } else {
        // Keep both horizontal adds in VC6. Adding positive zero changes a negative zero ray origin.
        S_vector lift;
        memset(&lift.x, 0, sizeof(float));
        memset(&lift.z, 0, sizeof(float));
        lift.y = 0.75f;
        obj = gifCollision.TestLineHDynamic(side + from + lift, to, &hit1, NULL, DYNCOLLF_UPPER);
        if (obj && obj->owner && obj->owner == act2)
            obj = NULL;
        obj2 = gifCollision.TestLineHDynamic(from - side + lift, to, &hit2, NULL, DYNCOLLF_UPPER);
        if (obj2 && obj2->owner && obj2->owner == act2)
            obj2 = NULL;
        bool upper_path_clear = !obj && !obj2;
        if (upper_path_clear) {
            lift.y = 0.25f;
            obj = gifCollision.TestLineHDynamic(side + from + lift, to, &hit1, NULL,
                DYNCOLLF_UPPER);
            if (obj && obj->owner && obj->owner == act2)
                obj = NULL;
            obj2 = gifCollision.TestLineHDynamic(from - side + lift, to, &hit2, NULL,
                DYNCOLLF_UPPER);
            if (obj2 && obj2->owner && obj2->owner == act2)
                obj2 = NULL;
        }
    }
    gifCollision.DynSetNextCollOwner(NULL, NULL);
    if (obj && obj->owner && obj->owner->GetType() == ACTOR_DOOR) {
        door = (C_door *)obj->owner;
        if (door->GetState() != C_door::STATE_OPEN)
            obj = NULL;
        if (door->GetState() == C_door::STATE_CLOSED) {
            if (act->GetType() == ACTOR_DOG) {
                const uint &index = node_index;
                state = AIPATH_BLOCKED;
                blocked.time = 0;
                blocked.node = nodes[index].web_node;
                blocked.blocked_node = nodes[index].web_node;
                blocked.conn = BLOCKED_CON_NODE;
                blocked.time = act_mission->GetGame()->GetGameTime() + 30000;
                return;
            }
            frm = door->GetFrame();
            d = from - frm->GetWorldPos();
            if (d.x * d.x + d.z * d.z < 9.0f) {
                obstacle = door;
                if (!door->IsLocked())
                    return;
                goto blocked_door;
            }
        }
    }
    if (obj2 && obj2->owner && obj2->owner->GetType() == ACTOR_DOOR) {
        door = (C_door *)obj2->owner;
        if (door->GetState() != C_door::STATE_OPEN)
            obj2 = NULL;
        if (door->GetState() == C_door::STATE_CLOSED) {
            if (act->GetType() == ACTOR_DOG)
                goto blocked_door;
            frm = door->GetFrame();
            d = from - frm->GetWorldPos();
            if (d.x * d.x + d.z * d.z < 9.0f) {
                obstacle = door;
                if (!door->IsLocked())
                    return;
            blocked_door:
                const uint &index = node_index;
                state = AIPATH_BLOCKED;
                blocked.time = 0;
                blocked.node = nodes[index].web_node;
                blocked.blocked_node = nodes[index].web_node;
                blocked.conn = BLOCKED_CON_NODE;
                blocked.time = act_mission->GetGame()->GetGameTime() + 30000;
                return;
            }
        }
    }
    if (!obj) {
        if (!obj2)
            return;
        obj = obj2;
    }
    float obstacle_y;
    C_actor *oa;
    bool ok;
    if (obj2 && obj != obj2) {
        if (obstacle) {
            for (i = 0; i < evading.size(); i++) {
                if (evading[i].actor == obstacle) {
                    if (evading[i].side == AIEVADE_LEFT) {
                        if (obj->owner)
                            obj->owner->GetBoundPoints2D(pts, obj->frame);
                        else
                            GetBoundPoints2D(pts, obj->frame);
                        obstacle_y = obj->frame->GetWorldPos().y;
                    } else {
                        if (obj2->owner)
                            obj2->owner->GetBoundPoints2D(pts, obj2->frame);
                        else
                            GetBoundPoints2D(pts, obj2->frame);
                        obstacle_y = obj2->frame->GetWorldPos().y;
                    }
                }
            }
        }
        hit1 -= from;
        hit2 -= from;
        if (hit1.Magnitude2() < hit2.Magnitude2()) {
            oa = obj->owner;
            ok = oa ? oa->GetBoundPoints2D(pts, obj->frame) : GetBoundPoints2D(pts, obj->frame);
            obstacle_y = obj->frame->GetWorldPos().y;
        } else {
            oa = obj2->owner;
            ok = oa ? oa->GetBoundPoints2D(pts, obj2->frame) : GetBoundPoints2D(pts, obj2->frame);
            obstacle_y = obj2->frame->GetWorldPos().y;
        }
    } else {
        oa = obj->owner;
        ok = oa ? oa->GetBoundPoints2D(pts, obj->frame) : GetBoundPoints2D(pts, obj->frame);
        obstacle_y = obj->frame->GetWorldPos().y;
    }
    if (!ok)
        return;
    bool found = false;
    S_vector2 pos(from.x, from.z);
    S_vector2 dir(to.x, to.z);
    S_vector2 ndir = dir;
    ndir.Normalize();
    float min_ang = 666.0f;
    float max_ang = -666.0f;
    int min_i;
    int max_i;
    if (!mustEvade(oa, pos, dir))
        return;
    for (i = 0; i < pts.size(); i++) {
        dn = pts[i] - pos;
        // At 0x4fe078 the x87 tests the full magnitude. The division at 0x4fe099 uses the stored float.
        // Keep the positive test so unordered distances cannot reach AngleTo2.
        volatile float distance = dn.Magnitude();
        if (distance > 0.3f) {
            // Reload both components at their stored precision before scaling.
            const volatile float &dx = dn.x;
            const volatile float &dy = dn.y;
            float inv = 1.0f / distance;
            dn = S_vector2(dx, dy) * inv;
            float ang = AngleTo2(ndir, dn);
            if (ang <= min_ang) {
                min_ang = ang;
                min_i = i;
                found = true;
            }
            if (ang >= max_ang) {
                max_ang = ang;
                max_i = i;
                found = true;
            }
        }
    }
    if (!found)
        return;
    bool blk_max = false;
    bool blk_min = false;
    C_web_node *prev = &act_mission->GetWebPath()->nodes[nodes[node_index - 1].web_node];
    C_web_node *cur = &act_mission->GetWebPath()->nodes[nodes[node_index].web_node];
    // Aim both visibility rays half a unit above the selected object's frame (0x4fe257 and 0x4fe356).
    if (!isInConnection(S_vector(prev->pos), S_vector(cur->pos), pts[max_i], (float)prev->GetWidth() * .01f,
            (float)cur->GetWidth() * .01f)) {
        S_vector dv;
        dv = S_vector(pts[max_i].x, obstacle_y + .5f, pts[max_i].y);
        dv -= from;
        if (gifCollision.TestLineHStatic(from, dv, NULL, NULL, 0))
            blk_max = true;
    }
    if (!isInConnection(S_vector(prev->pos), S_vector(cur->pos), pts[min_i], (float)prev->GetWidth() * .01f,
            (float)cur->GetWidth() * .01f)) {
        S_vector dv;
        dv = S_vector(pts[min_i].x, obstacle_y + .5f, pts[min_i].y);
        dv -= from;
        if (gifCollision.TestLineHStatic(from, dv, NULL, NULL, 0))
            blk_min = true;
    }
    int sel;
    if (blk_max) {
        if (blk_min) {
            uint delay = 10000;
            if (oa && oa->GetType() == ACTOR_ENTITY) {
                ((C_entity *)oa)->Event(act, ENTITY_EVENT_STEP_AWAY, NULL);
                delay = 1000;
            }
            state = AIPATH_BLOCKED;
            blocked.time = 0;
            blocked.node = nodes[node_index - 1].web_node;
            blocked.blocked_node = nodes[node_index].web_node;
            C_web_node *wn = &act_mission->GetWebPath()->nodes[blocked.node];
            for (uint j = 0; j < wn->NumConns(); j++) {
                if (wn->GetConn(j)->GetNode() == blocked.blocked_node) {
                    blocked.conn = j;
                    blocked.time = act_mission->GetGame()->GetGameTime() + delay;
                    return;
                }
            }
            return;
        }
        sel = min_i;
    } else if (blk_min) {
        sel = max_i;
    } else {
        for (i = 0; i < evading.size(); i++) {
            if (oa == evading[i].actor) {
                if (evading[i].time == act_mission->GetGame()->GetGameTime() && evading[i].depth < depth)
                    evading[i].side = evading[i].side == AIEVADE_LEFT ? AIEVADE_RIGHT : AIEVADE_LEFT;
                sel = evading[i].side == AIEVADE_LEFT ? max_i : min_i;
                goto have_sel;
            }
        }
        if (oa && oa->GetType() == ACTOR_CAR) {
            for (uint j = 0; j < evading.size(); j++) {
                C_actor *other = evading[j].actor;
                if (other->GetType() != ACTOR_CAR)
                    continue;
                S_vector a = oa->GetFrame()->GetWorldPos();
                S_vector b = other->GetFrame()->GetWorldPos();
                float dist = (b - a).Magnitude() - ((I3D_bsphere &)((C_car *)oa)->GetDynColl().bsphere).radius -
                    ((I3D_bsphere &)((C_car *)other)->GetDynColl().bsphere).radius;
                if (dist < 0.0f) {
                    ev.time = act_mission->GetGame()->GetGameTime();
                    ev.depth = depth;
                    ev.actor = oa;
                    if (evading[j].side == AIEVADE_LEFT) {
                        sel = max_i;
                        ev.side = AIEVADE_LEFT;
                    } else {
                        sel = min_i;
                        ev.side = AIEVADE_RIGHT;
                    }
                    goto push_ev;
                }
            }
        }
        q = pos + dir;
        dmax = q - pts[max_i];
        dmin = q - pts[min_i];
        sel = min_i;
        if (depth == 0) {
            if (dmax.Magnitude() - dmin.Magnitude() < 0.0f)
                sel = max_i;
        }
    }
    if (oa) {
        for (i = 0; i < (evading.begin() == NULL ? 0U : evading.end() - evading.begin()); i++) {
            if (evading[i].actor == oa)
                goto have_sel;
        }
        ev.actor = oa;
        ev.time = act_mission->GetGame()->GetGameTime();
        ev.depth = depth;
        ev.side = (sel != max_i) + 1;
    push_ev:
        evading.push_back(ev);
    }
have_sel:
    S_vector w;
    w = S_vector(pts[sel].x, 0.0f, pts[sel].y);
    w.y = -((w.x * plane.normal.x + w.z * plane.normal.z + plane.d) / plane.normal.y);
    S_vector dv = w - from;
    obstacle = oa;
    obstacle_corner = sel;
    if (oa && oa->frame)
        obstacle_pos = oa->GetFrame()->GetWorldPos();
    GetSpecNodeA(from, dv, plane, act, colls, depth + 1, oa);
    if (spec_found)
        return;
    ai_path_specnode node;
    node.pos = w;
    node.unknown_c = 1;
    node.actor = oa;
    node.coll = obj;
    specnodes.push_back(node);
    spec_found = true;
}

// The special nodes around the actors and objects in the way, the second way (PS2 GetSpecNodeB; the sketch of the
// search is GetSpecNodeC's): from the place from along to, two lines a shoulder's width (0.24) to either side are
// tested against the moving objects (at two heights; TestDetailLines once the path is past its 20th tick). A shut
// door ends the way (state 3, the way's first connection blocked where the door is locked); else the object's
// bounding points give the corners with the smallest and the largest angle off the way, ground tests (TestLineHStatic)
// tell which is open (both shut: state 3 and the entity told to step away), and the search goes on from the corner
// chosen (by value, depth up to 8), whose height is the ground plane's. The actors being gone round are kept in
// evading (their side 1 or 2, the time and the depth), the corner and the actor in specnodes.
// FUNCTION: GAME 0x4feb80
void ai_path::GetSpecNodeB(S_vector from, S_vector to, S_plane &plane, C_actor *act, uint depth, C_actor *act2)
{
    C_actor *const &target_actor = act;
    ai_actor_evading e;
    std::vector<S_vector2> points;
    S_vector right;
    S_vector hit;
    S_vector hit2;
    float len;
    if (depth > 8)
        goto end;
    switch (target_actor->GetType()) {
    case ACTOR_DOG:
        gifCollision.DynSetNextCollOwnerMult(((C_dog *)act)->GetColls(), 2, 0);
        break;
    case ACTOR_ENTITY:
        gifCollision.DynSetNextCollOwnerMult(((C_human *)act)->GetColls(), ((C_human *)act)->NumColls(), 0);
        break;
    }

    right = to.Cross(UP);
    len = right.MagnitudeZYX();
    if (len < 0.001f)
        return;
    right *= SPEC_NODE_SHOULDER_WIDTH / len;

    tDynamicCollObject *obj;
    tDynamicCollObject *obj2;
    if (stuck_count > 20) {
        obj = NULL;
        TestDetailLines(&from, &right, &to, &obj);
        obj2 = obj;
    } else {
        // Keep both horizontal adds in VC6. Adding positive zero changes a negative zero ray origin.
        S_vector lift;
        memset(&lift.x, 0, sizeof(float));
        memset(&lift.z, 0, sizeof(float));
        lift.y = 0.75f;
        obj = gifCollision.TestLineHDynamic((right + from) + lift, to, &hit, NULL,
            DYNCOLLF_UPPER);
        if (obj && obj->owner && obj->owner == act2)
            obj = NULL;
        obj2 = gifCollision.TestLineHDynamic((from - right) + lift, to, &hit2, NULL,
            DYNCOLLF_UPPER);
        if (obj2 && obj2->owner && obj2->owner == act2)
            obj2 = NULL;
        if (!obj && !obj2) {
            lift.y = 0.25f;
            obj = gifCollision.TestLineHDynamic((right + from) + lift, to, &hit, NULL,
                DYNCOLLF_UPPER);
            if (obj && obj->owner && obj->owner == act2)
                obj = NULL;
            obj2 = gifCollision.TestLineHDynamic((from - right) + lift, to, &hit2, NULL,
                DYNCOLLF_UPPER);
            if (obj2 && obj2->owner && obj2->owner == act2)
                obj2 = NULL;
        }
    }
    gifCollision.DynSetNextCollOwner(0, 0);

    C_door *door;
    const S_vector *wp;
    float dx, dz;
    if (obj && obj->owner && obj->owner->GetType() == ACTOR_DOOR) {
        door = (C_door *)obj->owner;
        if (door->GetState() != C_door::STATE_OPEN)
            obj = NULL;
        if (door->GetState() == C_door::STATE_CLOSED) {
            if (target_actor->GetType() == ACTOR_DOG) {
                blocked.time = 0;
                goto block_way;
            }
            wp = &door->GetFrame()->GetWorldPos();
            dx = from.x - wp->x;
            dz = from.z - wp->z;
            if (dx * dx + dz * dz < 9.0f)
                goto door_found;
        }
    }
    if (obj2 && obj2->owner && obj2->owner->GetType() == ACTOR_DOOR) {
        door = (C_door *)obj2->owner;
        if (door->GetState() != C_door::STATE_OPEN)
            obj2 = NULL;
        if (door->GetState() == C_door::STATE_CLOSED) {
            if (target_actor->GetType() == ACTOR_DOG) {
                blocked.time = 0;
                goto block_way;
            }
            wp = &door->GetFrame()->GetWorldPos();
            dx = from.x - wp->x;
            dz = from.z - wp->z;
            if (dx * dx + dz * dz < 2.25f) {
            door_found:
                obstacle = door;
                if (!door->IsLocked())
                    goto end;
                blocked.time = 0;
            block_way:
                state = AIPATH_BLOCKED;
                blocked.node = nodes[node_index].web_node;
                blocked.blocked_node = nodes[node_index].web_node;
                blocked.conn = BLOCKED_CON_NODE;
                blocked.time = act_mission->GetGame()->GetGameTime() + 30000;
                goto end;
            }
        }
    }

    if (!obj) {
        if (!obj2)
            return;
        obj = obj2;
    }

    C_actor *hit_actor;
    bool ok;
    float hit_y;
    uint i;
    bool near1;
    near1 = true;
    if (obj2 && obj != obj2) {
        if (obstacle) {
            for (i = 0; i < evading.size(); i++) {
                if (evading[i].actor == obstacle) {
                    if (evading[i].side == AIEVADE_LEFT) {
                        if (obj->owner)
                            obj->owner->GetBoundPoints2D(points, obj->frame);
                        else
                            GetBoundPoints2D(points, obj->frame);
                        hit_y = obj->frame->GetWorldPos().y;
                    } else {
                        if (obj2->owner)
                            obj2->owner->GetBoundPoints2D(points, obj2->frame);
                        else
                            GetBoundPoints2D(points, obj2->frame);
                        hit_y = obj2->frame->GetWorldPos().y;
                    }
                }
            }
        }
        hit -= from;
        hit2 -= from;
        // Compare XZ first. At 0x4ff287 and 0x4ff2a3 the vertical terms are added last.
        near1 = (hit.z * hit.z + hit.x * hit.x) + hit.y * hit.y <
            (hit2.z * hit2.z + hit2.x * hit2.x) + hit2.y * hit2.y;
    }
    if (near1) {
        hit_actor = obj->owner;
        if (hit_actor)
            ok = hit_actor->GetBoundPoints2D(points, obj->frame);
        else
            ok = GetBoundPoints2D(points, obj->frame);
        hit_y = obj->frame->GetWorldPos().y;
    } else {
        hit_actor = obj2->owner;
        if (hit_actor)
            ok = hit_actor->GetBoundPoints2D(points, obj2->frame);
        else
            ok = GetBoundPoints2D(points, obj2->frame);
        hit_y = obj2->frame->GetWorldPos().y;
    }
    if (ok) {
        S_vector2 from2d = S_vector2(from.x, from.z);
        S_vector2 to2d = S_vector2(to.x, to.z);
        S_vector2 dir2d = to2d;
        bool found = false;
        float min_angle = 666.0f;
        float max_angle = -666.0f;
        uint imin, imax;
        float l2 = dir2d.Magnitude();
        if (l2 > MRG_ZERO) {
            float r = 1.0f / l2;
            dir2d.x *= r;
            dir2d.y *= r;
        }
        if (mustEvade(hit_actor, from2d, to2d)) {
            S_vector2 d;
            for (i = 0; i < points.size(); i++) {
                d = points[i] - from2d;
                // As in GetSpecNodeA, the division at 0x4ff4b5 reads a rounded float.
                volatile float dl = d.Magnitude();
                if (dl > 0.3f) {
                    d = d / dl;
                    float angle = AngleTo2(dir2d, d);
                    if (angle <= min_angle) {
                        min_angle = angle;
                        imin = i;
                        found = true;
                    }
                    if (angle >= max_angle) {
                        max_angle = angle;
                        imax = i;
                        found = true;
                    }
                }
            }
            if (!found)
                return;

            float ey = hit_y + 0.5f;
            bool blocked_a = false;
            bool blocked_b = false;
            if (gifCollision.TestLineHStatic(from, S_vector(points[imax].x, ey, points[imax].y) - from, NULL, NULL, 0))
                blocked_a = true;
            if (gifCollision.TestLineHStatic(from, S_vector(points[imin].x, ey, points[imin].y) - from, NULL, NULL, 0))
                blocked_b = true;
            uint idx = imax;
            if (blocked_a) {
                idx = imin;
                if (blocked_b) {
                    uint time = 10000;
                    if (hit_actor && hit_actor->GetType() == ACTOR_ENTITY) {
                        ((C_entity *)hit_actor)->Event(act, ENTITY_EVENT_STEP_AWAY, 0);
                        time = 1000;
                    }
                    state = AIPATH_BLOCKED;
                    blocked.time = 0;
                    if (node_index == 0) {
                        blocked.node = nodes[0].web_node;
                        blocked.blocked_node = nodes[0].web_node;
                        blocked.conn = BLOCKED_CON_NODE;
                        blocked.time = act_mission->game->game_time + time;
                    }
                }
            } else if (!blocked_b) {
                for (i = 0; i < evading.size(); i++) {
                    if (hit_actor == evading[i].actor) {
                        if (evading[i].time == act_mission->game->game_time && evading[i].depth < depth)
                            evading[i].side = evading[i].side == AIEVADE_LEFT ? AIEVADE_RIGHT : AIEVADE_LEFT;
                        idx = evading[i].side == AIEVADE_LEFT ? imax : imin;
                        goto have_idx;
                    }
                }
                if (hit_actor && hit_actor->type == ACTOR_CAR) {
                    for (i = 0; i < evading.size(); i++) {
                        C_actor *other = evading[i].actor;
                        if (other->type == ACTOR_CAR) {
                            // At 0x4ff795 the first position is copied before the other frame updates.
                            S_vector positions[2];
                            positions[1] = hit_actor->GetFrame()->GetWorldPos();
                            positions[0] = other->GetFrame()->GetWorldPos();
                            S_vector delta = positions[0] - positions[1];
                            float dist = delta.Magnitude();
                            if (dist - ((I3D_bsphere &)((C_car *)hit_actor)->GetDynColl().bsphere).radius -
                                ((I3D_bsphere &)((C_car *)other)->GetDynColl().bsphere).radius < 0.0f)
                            {
                                e.time = act_mission->game->game_time;
                                e.depth = depth;
                                e.actor = hit_actor;
                                if (evading[i].side == AIEVADE_LEFT) {
                                    idx = imax;
                                    e.side = AIEVADE_LEFT;
                                    evading.push_back(e);
                                } else {
                                    idx = imin;
                                    e.side = AIEVADE_RIGHT;
                                    evading.push_back(e);
                                }
                                goto have_idx;
                            }
                        }
                    }
                }
                idx = imin;
                if (depth == 0) {
                    S_vector2 end = to2d + from2d;
                    S_vector2 d1 = end - points[imax];
                    S_vector2 d2 = end - points[imin];
                    if (d1.Magnitude() - d2.Magnitude() < 0.0f)
                        idx = imax;
                }
            }
            if (hit_actor) {
                std::vector<ai_actor_evading> &entries = evading;
                for (i = 0; i < entries.size(); i++) {
                    if (hit_actor == entries[i].actor)
                        goto have_idx;
                }
                e.time = act_mission->game->game_time;
                e.depth = depth;
                e.side = (idx != imax) + 1;
                e.actor = hit_actor;
                entries.push_back(e);
            }
        have_idx:

            S_vector corner = S_vector(points[idx].x, 0.0f, points[idx].y);
            corner.y = -((corner.z * plane.normal.z + corner.x * plane.normal.x + plane.d) / plane.normal.y);
            obstacle = hit_actor;
            obstacle_corner = idx;
            S_vector dir = corner - from;
            if (hit_actor && hit_actor->frame)
                obstacle_pos = hit_actor->GetFrame()->GetWorldPos();
            GetSpecNodeB(from, dir, plane, act, depth + 1, hit_actor);
            if (spec_found)
                return;
            ai_path_specnode sn;
            sn.pos = corner;
            sn.unknown_c = 1;
            sn.actor = hit_actor;
            // VC6 leaves the vector copy helper out of line here.
            VC6_LIMIT_INLINING(2);
            specnodes.push_back(sn);
            sn.coll = obj;
            spec_found = true;
        }
    }
end:;
}

// The special nodes around the actors and objects in the way, the third way (PS2 GetSpecNodeC): from the place from
// along to, two lines a shoulder's width (0.24) to either side of it are tested against the moving objects; the
// object hit is walked round on the side its bounding points leave open, and the search goes on from there (by
// value, the recursion's depth counts up to 8). The way is blocked (state 3) where a door is shut or both sides are.
// FUNCTION: GAME 0x4ffdd0
void ai_path::GetSpecNodeC(S_vector from, S_vector to, C_actor *act, uint depth, C_actor *act2)
{
    std::vector<S_vector2> points;
    if (depth > 8)
        return;
    // Retain the same x and z additions as in GetSpecNodeA and GetSpecNodeB.
    S_vector lift;
    memset(&lift, 0, sizeof(lift));
    lift.y = 0.75f;
    switch (act->GetType()) {
    case ACTOR_ENTITY:
        gifCollision.DynSetNextCollOwnerMult(((C_human *)act)->GetColls(), ((C_human *)act)->NumColls(), 0);
        break;
    case ACTOR_DOG:
        gifCollision.DynSetNextCollOwnerMult(((C_dog *)act)->GetColls(), 2, 0);
        break;
    }

    S_vector right;
    right = to.Cross(UP);
    float len = right.Magnitude();
    if (len < 0.001f)
        return;
    right *= SPEC_NODE_SHOULDER_WIDTH / len;

    tDynamicCollObject *obj;
    tDynamicCollObject *obj2;
    S_vector hit;
    S_vector hit2;
    if (stuck_count > 20) {
        obj = NULL;
        TestDetailLines(&from, &right, &to, &obj);
        obj2 = obj;
    } else {
        obj = gifCollision.TestLineHDynamic((right + from) + lift, to, &hit, NULL, DYNCOLLF_UPPER);
        if (obj && obj->owner && obj->owner == act2)
            obj = NULL;
        obj2 = gifCollision.TestLineHDynamic((from - right) + lift, to, &hit2, NULL, DYNCOLLF_UPPER);
        if (obj2 && obj2->owner && obj2->owner == act2)
            obj2 = NULL;
        const bool &clear = !obj && !obj2;
        if (clear) {
            lift.y = 0.25f;
            obj = gifCollision.TestLineHDynamic((right + from) + lift, to, &hit, NULL, DYNCOLLF_UPPER);
            if (obj && obj->owner && obj->owner == act2)
                obj = NULL;
            obj2 = gifCollision.TestLineHDynamic((from - right) + lift, to, &hit2, NULL, DYNCOLLF_UPPER);
            if (obj2 && obj2->owner && obj2->owner == act2)
                obj2 = NULL;
        }
    }
    gifCollision.DynSetNextCollOwner(0, 0);

    // A door in the way: a shut one ends the way (state 3) for a dog, or where it is near enough and locked
    // Keep the dog and locked-door exits separate here. VC6 merges their common stores after allocation.
    if (obj && obj->owner && obj->owner->GetType() == ACTOR_DOOR) {
        C_door *door = (C_door *)obj->owner;
        float dx, dz;
        if (door->GetState() != C_door::STATE_OPEN)
            obj = NULL;
        if (door->GetState() == C_door::STATE_CLOSED) {
            if (act->GetType() == ACTOR_DOG) {
                blocked.time = 0;
                state = AIPATH_BLOCKED;
                blocked.node = nodes[node_index].web_node;
                blocked.blocked_node = nodes[node_index].web_node;
                blocked.conn = BLOCKED_CON_NODE;
                blocked.time = act_mission->GetGame()->game_time + 30000;
                return;
            }
            I3D_frame *frame = door->GetFrame();
            const S_vector &pos = frame->GetWorldPos();
            dx = from.x - pos.x;
            dz = from.z - pos.z;
            if (dx * dx + dz * dz < 2.25f) {
                obstacle = door;
                if (door->IsLocked()) {
                    blocked.time = 0;
                    state = AIPATH_BLOCKED;
                    blocked.node = nodes[node_index].web_node;
                    blocked.blocked_node = nodes[node_index].web_node;
                    blocked.conn = BLOCKED_CON_NODE;
                    blocked.time = act_mission->GetGame()->game_time + 30000;
                }
                return;
            }
        }
    }
    if (obj2 && obj2->owner && obj2->owner->GetType() == ACTOR_DOOR) {
        C_door *door = (C_door *)obj2->owner;
        float dx, dz;
        if (door->GetState() != C_door::STATE_OPEN)
            obj2 = NULL;
        if (door->GetState() == C_door::STATE_CLOSED) {
            if (act->GetType() == ACTOR_DOG) {
                blocked.time = 0;
                state = AIPATH_BLOCKED;
                blocked.node = nodes[node_index].web_node;
                blocked.blocked_node = nodes[node_index].web_node;
                blocked.conn = BLOCKED_CON_NODE;
                blocked.time = act_mission->GetGame()->game_time + 30000;
                return;
            }
            I3D_frame *frame = door->GetFrame();
            const S_vector &pos = frame->GetWorldPos();
            dx = from.x - pos.x;
            dz = from.z - pos.z;
            if (dx * dx + dz * dz < 2.25f) {
                obstacle = door;
                if (door->IsLocked()) {
                    blocked.time = 0;
                    state = AIPATH_BLOCKED;
                    blocked.node = nodes[node_index].web_node;
                    blocked.blocked_node = nodes[node_index].web_node;
                    blocked.conn = BLOCKED_CON_NODE;
                    blocked.time = act_mission->GetGame()->game_time + 30000;
                }
                return;
            }
        }
    }

    if (!obj) {
        if (!obj2)
            return;
        obj = obj2;
    }

    // The obstacle to go round: the nearer of the two lines' hits, and its bounding points
    C_actor *owner;
    float obj_y;
    bool ok;
    if (obj2 && obj != obj2) {
        if (obstacle) {
            for (uint i = 0; i < evading.size(); i++) {
                if (evading[i].actor == obstacle) {
                    if (evading[i].side == AIEVADE_LEFT) {
                        if (obj->owner)
                            obj->owner->GetBoundPoints2D(points, obj->frame);
                        else
                            GetBoundPoints2D(points, obj->frame);
                        obj_y = obj->frame->GetWorldPos().y;
                    } else {
                        if (obj2->owner)
                            obj2->owner->GetBoundPoints2D(points, obj2->frame);
                        else
                            GetBoundPoints2D(points, obj2->frame);
                        obj_y = obj2->frame->GetWorldPos().y;
                    }
                }
            }
        }
        hit -= from;
        hit2 -= from;
        if (hit.Magnitude2() < hit2.Magnitude2()) {
            owner = obj->owner;
            if (owner)
                ok = owner->GetBoundPoints2D(points, obj->frame);
            else
                ok = GetBoundPoints2D(points, obj->frame);
            obj_y = obj->frame->GetWorldPos().y;
        } else {
            owner = obj2->owner;
            if (owner)
                ok = owner->GetBoundPoints2D(points, obj2->frame);
            else
                ok = GetBoundPoints2D(points, obj2->frame);
            obj_y = obj2->frame->GetWorldPos().y;
        }
    } else {
        owner = obj->owner;
        if (owner)
            ok = owner->GetBoundPoints2D(points, obj->frame);
        else
            ok = GetBoundPoints2D(points, obj->frame);
        obj_y = obj->frame->GetWorldPos().y;
    }
    if (!ok)
        return;

    // Which of the points are the leftmost and the rightmost seen from from along to
    S_vector2 from2(from.x, from.z);
    S_vector2 to2;
    to2.x = to.x;
    to2.y = to.z;
    S_vector2 dir2 = to2;
    float l = dir2.Magnitude();
    if (l > MRG_ZERO) {
        l = 1.0f / l;
        dir2.x *= l;
        dir2.y *= l;
    }
    if (!mustEvade(owner, from2, to2))
        return;
    float min_angle = 666.0f;
    float max_angle = -666.0f;
    uint min_idx;
    uint max_idx;
    bool found = false;
    S_vector2 v;
    for (uint i = 0; i < points.size(); i++) {
        v = points[i] - from2;
        // As in GetSpecNodeA, the division at 0x500700 reads a rounded float.
        volatile float vl = v.Magnitude();
        if (vl > 0.3f) {
            v = v / vl;
            float angle = AngleTo2(dir2, v);
            if (angle <= min_angle) {
                min_angle = angle;
                min_idx = i;
                found = true;
            }
            if (angle >= max_angle) {
                max_angle = angle;
                max_idx = i;
                found = true;
            }
        }
    }
    if (!found)
        return;

    // Test visibility past each corner. Both rays round the height to float before subtracting from.y.
    bool max_blocked = false;
    bool min_blocked = false;
    C_web_node *wnode = &act_mission->GetWebPath()->GetNode(nodes[0].web_node);
    uint idx;
    if (!isInCheckpoint(wnode->GetPos(), points[max_idx], wnode->GetWidth() * 0.01f)) {
        const float &height = obj_y + 0.5f;
        S_vector pt(points[max_idx].x, height, points[max_idx].y);
        if (gifCollision.TestLineHStatic(from, pt - from, NULL, NULL, 0))
            max_blocked = true;
    }
    if (!isInCheckpoint(wnode->GetPos(), points[min_idx], wnode->GetWidth() * 0.01f)) {
        const float &height = obj_y + 0.5f;
        S_vector pt(points[min_idx].x, height, points[min_idx].y);
        if (gifCollision.TestLineHStatic(from, pt - from, NULL, NULL, 0))
            min_blocked = true;
    }
    if (max_blocked) {
        if (!min_blocked) {
            idx = min_idx;
        } else {
            int delay = 15000;
            if (owner && owner->GetType() == ACTOR_ENTITY) {
                ((C_entity *)owner)->Event(act, ENTITY_EVENT_STEP_AWAY, 0);
                delay = 1000;
            }
            state = AIPATH_BLOCKED;
            blocked.time = 0;
            blocked.node = nodes[0].web_node;
            blocked.blocked_node = nodes[0].web_node;
            blocked.conn = BLOCKED_CON_NODE;
            blocked.time = act_mission->GetGame()->game_time + delay;
            return;
        }
    } else if (min_blocked) {
        idx = max_idx;
    } else {
        uint i;
        for (i = 0; i < evading.size(); i++) {
            ai_actor_evading &e = evading[i];
            if (owner == e.actor) {
                if (e.time == act_mission->GetGame()->game_time && e.depth < depth)
                    e.side = e.side == AIEVADE_LEFT ? AIEVADE_RIGHT : AIEVADE_LEFT;
                idx = evading[i].side == AIEVADE_LEFT ? max_idx : min_idx;
                goto chosen;
            }
        }
        {
            idx = min_idx;
            if (owner && owner->GetType() == ACTOR_CAR) {
                for (uint j = 0; j < evading.size(); j++) {
                    C_actor *other = evading[j].actor;
                    if (other->GetType() == ACTOR_CAR) {
                        S_vector pa = owner->GetFrame()->GetWorldPos();
                        S_vector pb = other->GetFrame()->GetWorldPos();
                        S_vector d = pb - pa;
                        if (d.Magnitude() - ((I3D_bsphere &)((C_car *)owner)->GetDynColl().bsphere).radius -
                            ((I3D_bsphere &)((C_car *)other)->GetDynColl().bsphere).radius < 0.0f)
                        {
                            ai_actor_evading e;
                            e.time = act_mission->game->game_time;
                            e.depth = depth;
                            if (evading[j].side == AIEVADE_LEFT) {
                                e.side = AIEVADE_LEFT;
                                e.actor = owner;
                                evading.insert(evading.end(), e);
                                idx = max_idx;
                            } else {
                                e.side = AIEVADE_RIGHT;
                                e.actor = owner;
                                evading.insert(evading.end(), e);
                                idx = min_idx;
                            }
                            goto chosen;
                        }
                    }
                }
            }
            {
                S_vector2 t = from2 + to2;
                S_vector2 dmax = t - points[max_idx];
                S_vector2 dmin = t - points[min_idx];
                if (depth == 0) {
                    if (dmax.Magnitude() - dmin.Magnitude() < 0.0f)
                        idx = max_idx;
                }
            }
        }
    }
    if (owner) {
        for (uint k = 0; k < evading.size(); k++) {
            if (evading[k].actor == owner)
                goto chosen;
        }
        {
            ai_actor_evading e;
            e.time = act_mission->game->game_time;
            e.depth = depth;
            e.side = idx != max_idx ? AIEVADE_RIGHT : AIEVADE_LEFT;
            e.actor = owner;
            evading.push_back(e);
        }
    }
chosen:
    S_vector np(points[idx].x, from.y, points[idx].y);
    S_vector dir = np - from;
    obstacle = owner;
    obstacle_corner = idx;
    {
        S_vector spos = np;
        spos.y -= 0.3f;
        if (owner && owner->frame)
            obstacle_pos = owner->GetFrame()->GetWorldPos();
        GetSpecNodeC(from, dir, act, depth + 1, owner);
        if (spec_found)
            return;
        ai_path_specnode sn;
        sn.pos = spos;
        sn.unknown_c = 1;
        sn.actor = owner;
        sn.coll = obj;
        specnodes.insert(specnodes.end(), sn);
    }
    spec_found = true;
}
// GetSpecNodeC's body ends at its `ret 0x24` 0x501094; the row's window ran on through the aligner's nine `nop`s at
// 0x501097-0x50109f before UpdateSpec at 0x5010a0. The marker bounds the row at the body's end
// (donor cycle-775 carried boundary; no code change).
// GLOBAL: GAME 0x501097
// jp_ai_checkpoints_unknown_501097

// The special part of the path's update: finds the special nodes around what is in the way from pos to the normal way
// point the walker heads for (GetSpecNodeA, B or C, by the way point), unless the delay since the last search isn't over
// and force is false; UPDATESPEC_*, which Tick and Update act on. In PS2's order: the first way point's search (B)
// before the others' (A), and the wait last. The A block reads the previous and current web nodes' positions and
// widths and uses none of them, as PS2's does.
// FUNCTION: GAME 0x5010a0
int ai_path::UpdateSpec(S_vector pos, bool force, C_actor *act)
{
    // The two searches pass the same plane slot. VC6 leaves the specnodes cleanup out of line.
    VC6_LIMIT_INLINING(4);
    S_vector dir, side, normal;
    S_plane plane;
    std::vector<g_collision_header *> colls;
    if (!nodes.size() || node_index < 0)
    {
        node_index = -1;
        spec_index = -1;
        specnodes.clear();
        return UPDATESPEC_NORMAL;
    }
    if (force || search_time <= act_mission->GetGame()->GetGameTime())
    {
        specnodes.clear();
        spec_index = -1;
        if (nodes.size() == 1)
        {
            spec_found = false;
            dir = nodes[0].pos - pos;
            GetSpecNodeC(pos, dir, act, 0, NULL);
            search_time = act_mission->GetGame()->GetGameTime() + 1000;
            if (obstacle && obstacle->GetType() == ACTOR_DOOR && act->GetType() == ACTOR_ENTITY)
            {
                search_time = act_mission->GetGame()->GetGameTime() + 200;
                if (((C_door *)obstacle)->state == C_door::STATE_CLOSED)
                    ((C_door *)obstacle)->SetState(C_door::STATE_OPENING, act, true, true);
                obstacle = NULL;
            }
            if (state == AIPATH_BLOCKED)
                return UPDATESPEC_END;
            if (specnodes.size())
                return UPDATESPEC_SPECIAL;
            return UPDATESPEC_NORMAL;
        }
        if (!node_index || nodes[node_index].web_node == -1)
        {
            spec_found = false;
            dir = nodes[node_index].pos - pos;
            side = dir.Cross(S_vector(0.0f, 1.0f, 0.0f));
            normal = dir.Cross(side);
            normal.Normalize();
            plane.normal = normal;
            plane.d = -normal.Dot(pos);
            GetSpecNodeB(pos, dir, plane, act, 0, NULL);
            search_time = act_mission->GetGame()->GetGameTime() + 1000;
            if (obstacle && obstacle->GetType() == ACTOR_DOOR && act->GetType() == ACTOR_ENTITY)
            {
                search_time = act_mission->GetGame()->GetGameTime() + 200;
                if (((C_door *)obstacle)->state == C_door::STATE_CLOSED)
                    ((C_door *)obstacle)->SetState(C_door::STATE_OPENING, act, true, true);
                obstacle = NULL;
            }
            if (state == AIPATH_BLOCKED)
                return UPDATESPEC_END;
            if (specnodes.size())
                return UPDATESPEC_SPECIAL;
            return UPDATESPEC_NORMAL;
        }
        C_web_node *prev = &act_mission->web_path->nodes[nodes[node_index - 1].web_node];
        S_vector prev_pos = prev->pos;
        float prev_width = (float)prev->GetWidth() * .01f;
        C_web_node *cur = &act_mission->web_path->nodes[nodes[node_index].web_node];
        S_vector cur_pos = cur->pos;
        float cur_width = (float)cur->GetWidth() * .01f;
        gifCollision.DynSetNextCollOwner(NULL, NULL);
        dir = nodes[node_index].pos - pos;
        side = dir.Cross(S_vector(0.0f, 1.0f, 0.0f));
        normal = dir.Cross(side);
        normal.Normalize();
        plane.normal = normal;
        plane.d = -normal.Dot(pos);
        spec_found = false;
        GetSpecNodeA(pos, dir, plane, act, colls, 0, NULL);
        search_time = act_mission->GetGame()->GetGameTime() + 1000;
        if (obstacle && obstacle->GetType() == ACTOR_DOOR && act->GetType() == ACTOR_ENTITY)
        {
            search_time = act_mission->GetGame()->GetGameTime() + 200;
            if (((C_door *)obstacle)->state == C_door::STATE_CLOSED)
                ((C_door *)obstacle)->SetState(C_door::STATE_OPENING, act, true, true);
            obstacle = NULL;
        }
        if (state == AIPATH_BLOCKED)
            return UPDATESPEC_END;
        gifCollision.DynSetNextCollOwner(NULL, NULL);
        search_time = act_mission->GetGame()->GetGameTime() + 1000;
        if (specnodes.size())
            return UPDATESPEC_SPECIAL;
        obstacle = NULL;
        return UPDATESPEC_NORMAL;
    }
    return UPDATESPEC_WAIT;
}

// The way point indexed at each use (PS2 reads it again after every store); the corners' reach is stored and squared
// in place, as PS2 stores it twice
// FUNCTION: GAME 0x5019d0
void ai_path::GetNextNormalWaypoint(const S_vector &pos, bool find)
{
    int n = nodes.size();
    if (n)
    {
        if (node_index < n - 1)
        {
            node_index++;
            if (isInNextConn(pos))
                node_index++;
            GetSegments(nodes[node_index].web_node, find);
            switch (nodes[node_index].type)
            {
            case AIPATHNODE_STRAIGHT:
            {
                S_vector half;
                half = (nodes[node_index].right - nodes[node_index].left) * 0.5f;
                node_pos = nodes[node_index].left + half;
                target = nodes[node_index].pos;
                reach_sq = half.Magnitude2();
                state = AIPATH_NORMAL;
                break;
            }
            // The two corner cases have a body each: merged they lower the function
            case AIPATHNODE_CORNER_LEFT:
            {
                C_web_node &wn = act_mission->GetWebPath()->GetNode(nodes[node_index].web_node);
                node_pos = wn.GetPos();
                target = nodes[node_index].pos;
                reach_sq = wn.GetWidth() * 0.01f;
                reach_sq *= reach_sq;
                state = AIPATH_NORMAL;
                break;
            }
            case AIPATHNODE_CORNER_RIGHT:
            {
                C_web_node &wn = act_mission->GetWebPath()->GetNode(nodes[node_index].web_node);
                node_pos = wn.GetPos();
                target = nodes[node_index].pos;
                reach_sq = wn.GetWidth() * 0.01f;
                reach_sq *= reach_sq;
                state = AIPATH_NORMAL;
                break;
            }
            }

            return;
        }
        nodes.clear();
        node_index = -1;
        special = NULL;
    }
    state = AIPATH_END;
}

// The way point indexed at each use, as GetNextNormalWaypoint (PS2 reads it again after every store)
// FUNCTION: GAME 0x501c60
void ai_path::GetNormalWaypoint(const S_vector &pos)
{
    int n = nodes.size();
    if (n)
    {
        if (node_index < n)
        {
            if (isInNextConn(pos))
                node_index++;
            switch (nodes[node_index].type)
            {
            case AIPATHNODE_STRAIGHT:
            {
                S_vector half;
                half = (nodes[node_index].right - nodes[node_index].left) * 0.5f;
                node_pos = nodes[node_index].left + half;
                target = nodes[node_index].pos;
                reach_sq = half.Magnitude2();
                state = AIPATH_NORMAL;
                break;
            }
            case AIPATHNODE_CORNER_LEFT:
            {
                C_web_node &wn = act_mission->GetWebPath()->GetNode(nodes[node_index].web_node);
                node_pos = wn.GetPos();
                target = nodes[node_index].pos;
                reach_sq = wn.GetWidth() * 0.01f;
                reach_sq *= reach_sq;
                state = AIPATH_NORMAL;
                break;
            }
            case AIPATHNODE_CORNER_RIGHT:
            {
                C_web_node &wn = act_mission->GetWebPath()->GetNode(nodes[node_index].web_node);
                node_pos = wn.GetPos();
                target = nodes[node_index].pos;
                reach_sq = wn.GetWidth() * 0.01f;
                reach_sq *= reach_sq;
                state = AIPATH_NORMAL;
                break;
            }
            }

            return;
        }
        nodes.clear();
        node_index = -1;
    }
    state = AIPATH_END;
}

// FUNCTION: GAME 0x501ef0
void ai_path::GetNextSpecWaypoint(const S_vector &pos)
{
    int n = specnodes.size();
    if (n)
    {
        if (spec_index < n - 1)
        {
            spec_index++;
            target = specnodes[spec_index].pos;
            state = AIPATH_SPECIAL;
            return;
        }
        specnodes.clear();
        spec_index = -1;
    }
    state = AIPATH_END;
}

// FUNCTION: GAME 0x501f90
bool ai_path::isLastNormalWaypoint()
{
    uint n = nodes.size();
    if (n && node_index >= 0 && node_index + 1 == nodes.size())
        return true;
    return false;
}

// FUNCTION: GAME 0x501ff0
bool ai_path::isInConnection(const S_vector &a, const S_vector &b, const S_vector &pos, float width_a, float width_b)
{
    S_vector n;
    n = (b - a).Cross(UP);
    n.NormalizeWithFactor();
    S_vector oa = n * width_a;
    S_vector a1 = a + oa;
    S_vector a2 = a - oa;
    S_vector ob = n * width_b;
    S_vector b1 = b + ob;
    S_vector b2 = b - ob;
    if ((pos.x - a2.x) * (a1.z - a2.z) - (a1.x - a2.x) * (pos.z - a2.z) >= 0.0f)
    {
        if ((pos.x - a1.x) * (b1.z - a1.z) - (b1.x - a1.x) * (pos.z - a1.z) < 0.0f)
            return false;
        if ((pos.x - b1.x) * (b2.z - b1.z) - (b2.x - b1.x) * (pos.z - b1.z) < 0.0f)
            return false;
        if ((pos.x - b2.x) * (a2.z - b2.z) - (a2.x - b2.x) * (pos.z - b2.z) < 0.0f)
            return false;
        return true;
    }
    if ((pos.x - a1.x) * (b1.z - a1.z) - (b1.x - a1.x) * (pos.z - a1.z) > 0.0f)
        return false;
    if ((pos.x - b1.x) * (b2.z - b1.z) - (b2.x - b1.x) * (pos.z - b1.z) > 0.0f)
        return false;
    if ((pos.x - b2.x) * (a2.z - b2.z) - (a2.x - b2.x) * (pos.z - b2.z) > 0.0f)
        return false;
    return true;
}

// FUNCTION: GAME 0x502310
bool ai_path::isInConnection(const S_vector &a, const S_vector &b, const S_vector2 &pos, float width_a, float width_b)
{
    if (isInCheckpoint(a, pos, width_a))
        return true;
    if (isInCheckpoint(b, pos, width_b))
        return true;
    S_vector n;
    n = (b - a).Cross(UP);
    n.Normalize();
    S_vector oa = n * width_a;
    S_vector a1 = a + oa;
    S_vector a2 = a - oa;
    S_vector ob = n * width_b;
    S_vector b1 = b + ob;
    S_vector b2 = b - ob;
    if ((pos.x - a2.x) * (a1.z - a2.z) - (a1.x - a2.x) * (pos.y - a2.z) >= 0)
    {
        if ((pos.x - a1.x) * (b1.z - a1.z) - (b1.x - a1.x) * (pos.y - a1.z) < 0)
            return false;
        if ((pos.x - b1.x) * (b2.z - b1.z) - (b2.x - b1.x) * (pos.y - b1.z) < 0)
            return false;
        if ((pos.x - b2.x) * (a2.z - b2.z) - (a2.x - b2.x) * (pos.y - b2.z) < 0)
            return false;
        return true;
    }
    if ((pos.x - a1.x) * (b1.z - a1.z) - (b1.x - a1.x) * (pos.y - a1.z) > 0)
        return false;
    if ((pos.x - b1.x) * (b2.z - b1.z) - (b2.x - b1.x) * (pos.y - b1.z) > 0)
        return false;
    if ((pos.x - b2.x) * (a2.z - b2.z) - (a2.x - b2.x) * (pos.y - b2.z) > 0)
        return false;
    return true;
}

// FUNCTION: GAME 0x502680
bool ai_path::isInCheckpoint(const S_vector &pos, const S_vector2 &dir, float radius)
{
    float dx = dir.x - pos.x;
    float dz = dir.y - pos.z;
    if (dx * dx + dz * dz < radius * radius)
        return true;
    return false;
}

// FUNCTION: GAME 0x5026c0
void ai_path::Tick(volatile uint time, C_human *volatile actor, bool run, bool turning)
{
    // The PC loads the walker once into edi at 0x5026c7, before fetching its frame.
    C_human *human = actor;
    S_vector pos = human->GetFrame()->GetWorldPos();
    S_vector dir = human->GetFrame()->GetWorldDir();  // unread; PS2 computes it too
    if (walk_only)
        run = false;
    switch (state)
    {
    case AIPATH_NORMAL:
    {
        bool reached = false;
        bool last = isLastNormalWaypoint();
        if (!last)
        {
            S_vector d = pos - node_pos;
            // The squares are written out in both cases: Square() lowers Tick
            if (reach_sq > d.x * d.x + d.y * d.y + d.z * d.z)
                reached = true;
        }
        if (!turning && !last && isTurningNormalNode(pos))
            turning = true;
        if (!reached && HumanMoveTo(human, target, time, run, stuck_count, last, turning))
            return;
        break;
    }
    case AIPATH_SPECIAL:
    {
        bool reached = false;
        if (!isLastNormalWaypoint())
        {
            S_vector d = pos - node_pos;
            if (reach_sq > d.x * d.x + d.y * d.y + d.z * d.z)
                reached = true;
        }
        if (!reached)
        {
            if (spec_index >= 0)
            {
                uint now = act_mission->GetGame()->GetGameTime();
                ai_path_specnode *node = &specnodes[spec_index];
                C_actor *act = node->actor;
                if (act)
                {
                    switch (act->GetType())
                    {
                    case ACTOR_CAR:
                        ((C_entity *)human)->GetGhost().Add(act, node->coll, now + 500, 0.09f);
                        break;
                    case ACTOR_DOOR:
                        ((C_entity *)human)->GetGhost().Add(act, node->coll, now + 800, 0.25f);
                        break;
                    case ACTOR_ENTITY:
                        ((C_entity *)human)->GetGhost().AddHuman((C_human *)act, now + 2000, 1.0f);
                        break;
                    }
                }
            }
            // Keep the frame time in its argument slot until the ghost has been added (0x502846).
            uint count = stuck_count;
            uint delta = time;
            if (HumanMoveTo(human, target, delta, run, count, false, true))
                return;
            if (!isInNextConn(pos))
            {
                GetNextSpecWaypoint(pos);
                switch (state)
                {
                case AIPATH_END:
                    switch (UpdateSpec(pos, true, human))
                    {
                    case UPDATESPEC_NORMAL:
                        GetNormalWaypoint(pos);
                        break;
                    case UPDATESPEC_SPECIAL:
                        GetNextSpecWaypoint(pos);
                        break;
                    }
                }
                return;
            }
        }
        break;
    }
    default:
        return;
    }
    GetNextNormalWaypoint(pos, false);
    switch (state)
    {
    case AIPATH_NORMAL:
        switch (UpdateSpec(pos, true, human))
        {
        case UPDATESPEC_SPECIAL:
            GetNextSpecWaypoint(pos);
        }
    }
}

// FUNCTION: GAME 0x5029f0
void ai_path::Update(C_actor *act)
{
    if (state == AIPATH_BLOCKED || state == AIPATH_FAILED)
        return;
    S_vector pos = act->GetFrame()->GetWorldPos();
    if (walk_only && stuck_count == 0)
        walk_only = false;
    C_entity *entity = (C_entity *)act;
    if (act->GetType() == ACTOR_ENTITY)
    {
        float ratio = entity->GetMoveRatio();
        if (ratio > 0.5f)
        {
            if (ratio > 0.9f)
                stuck_count = 0;
            if (stuck_count > 0)
                stuck_count--;
        }
        else if (ratio < 0.1f)
            stuck_count += 3;
        else
            stuck_count++;
        if (stuck_count >= 5 && entity->GetMoveColl())
        {
            S_vector dir, from;
            dir = act->GetFrame()->GetWorldDir();
            from = pos - 0.2f * dir;
            gifCollision.DynSetNextCollOwnerMult(entity->GetColls(), entity->NumColls(), 0);
            entity->SetMoveColl((g_collision_header *)gifCollision.TestSphereB(from, dir, 0.2f, NULL, NULL,
                DYNCOLLF_UPPER, 0));
            gifCollision.DynSetNextCollOwner(NULL, 0);
        }
        if (entity->GetMoveColl())
        {
            if (entity->GetMoveColl()->flags & COLLHF_DYNAMIC)
            {
                walk_only = true;
                g_collision_header *coll = entity->GetMoveColl();
                C_actor *owner = coll->owner;
                if (owner)
                {
                    if (stuck_count > 10)
                        ForceRight();
                    switch (owner->GetType())
                    {
                    case ACTOR_ENTITY:
                        if (stuck_count > 25)
                        {
                            ((C_entity *)owner)->Event(act, ENTITY_EVENT_STEP_AWAY, NULL);
                            stuck_count = 0;
                        }
                        if (stuck_count > 100)
                        {
                            entity->Event(owner, ENTITY_EVENT_AVOID, NULL);
                            stuck_count = 0;
                            entity->GetGhost().AddHuman((C_human *)owner, act_mission->GetGame()->GetGameTime() + 1000,
                                1.0f);
                            return;
                        }
                        break;
                    case ACTOR_PLAYER:
                    case ACTOR_DOG:
                        if (stuck_count > 100)
                        {
                            entity->Event(owner, ENTITY_EVENT_AVOID, NULL);
                            stuck_count = 0;
                            return;
                        }
                        break;
                    case ACTOR_DOOR:
                        if (stuck_count > 0)
                        {
                            switch (((C_door *)owner)->GetState())
                            {
                            case C_door::STATE_CLOSED:
                                entity->Use_Actor(owner, HUMAN_USE_OUT, 0, 0);
                            }
                            stuck_count = 0;
                            return;
                        }
                        break;
                    case ACTOR_CAR:
                        if (stuck_count > 50)
                        {
                            stuck_count = 0;
                            entity->GetGhost().Add(owner, (tDynamicCollObject *)coll,
                                act_mission->GetGame()->GetGameTime() + 1000, 0.09f);
                        }
                        break;
                    default:
                        if (stuck_count > 5 && entity->Do_Climb())
                        {
                            stuck_count = 0;
                            break;
                        }
                        if (stuck_count > 50)
                            state = AIPATH_FAILED;
                        break;
                    }
                }
            }
            else if (stuck_count > 15)
            {
                walk_only = true;
                if (entity->GetMoveColl())
                {
                    if (entity->Do_Climb())
                        return;
                    entity->GetActionManager().AddJob(entity->GetActionManager().NewStrafeHim(entity, 0, 0));
                    return;
                }
                stuck_count = 0;
            }
        }
        S_vector d = pos - last_pos;
        if (d.Magnitude2() > 4.0f && !last_pos.IsNull())
        {
            state = AIPATH_FAILED;
            return;
        }
        last_pos = act->GetFrame()->GetWorldPos();
    }
    S_vector dir = act->GetFrame()->GetWorldDir();  // unread; PS2 computes it too
    switch (UpdateSpec(pos, false, act))
    {
    case UPDATESPEC_NORMAL:
        GetNormalWaypoint(pos);
        break;
    case UPDATESPEC_SPECIAL:
        GetNextSpecWaypoint(pos);
        break;
    }
}

// FUNCTION: GAME 0x503010
bool ai_path::GetDestination(S_vector &pos)
{
    int n = nodes.size();
    if (n)
    {
        pos = nodes[n - 1].pos;
        return true;
    }
    return false;
}

// FUNCTION: GAME 0x503060
void ai_path::DelayTest()
{
    search_time = act_mission->GetGame()->GetGameTime() + 1000;
}

// FUNCTION: GAME 0x503080
bool ai_path::mustEvade(C_actor *act, S_vector2 &a, S_vector2 &b)
{
    return true;
}

// FUNCTION: GAME 0x503090
void ai_path::GetSegments(uint index, bool find)
{
    special = NULL;
    for (uint i = 0; i < AIManager.GetSegments().NumSegments(); i++)
    {
        check_seg *seg = AIManager.GetSegments().GetSegment(i);
        uint n = seg->NumIndexes();
        if (n && seg->existIndex(index, 0, n - 1))
        {
            for (uint j = 0; j < seg->NumSpecials(); j++)
            {
                uint type;
                void *data;
                seg->GetSpecial(j, &type, &data);
                switch (type)
                {
                case CHECK_SPECIAL_ACTOR:
                {
                    special = (check_seg_special_1 *)data;
                    if (find)
                    {
                        C_actor *act = special->actor;
                        if (!act)
                        {
                            special->actor = act_mission->FindActorByName(special->name);
                            act = special->actor;
                            if (!act)
                            {
                                special = NULL;
                                continue;
                            }
                        }
                        S_vector d = act_mission->GetWebPath()->GetNode(index).GetPos() - act->GetFrame()->GetWorldPos();
                        if (d.Magnitude2() < special->radius * special->radius)
                            return;
                        special = NULL;
                    }
                    break;
                }
                }

            }
        }
    }
}

// The corner nearest to a place that hides it from another one, as the corner mode of the fight takes it (PS2 name): the
// cover goes into info, true if there is one
// FUNCTION: GAME 0x503230
bool ai_wayfind::FindCORNERNEAR(S_vector &pos, S_vector &target, ai_corner_hide_info *info)
{
    info->corner = NULL;
    float best = 10.0f;
    S_vector to_pos = pos - target;
    to_pos.Normalize();
    for (uint i = 0; i < AIManager.GetSegments().NumSegments(); i++)
    {
        check_seg *seg = AIManager.GetSegments().GetSegment(i);
        for (uint j = 0; j < seg->NumSpecials(); j++)
        {
            uint type;
            void *data;
            seg->GetSpecial(j, &type, &data);
            if (type == CHECK_SPECIAL_CORNER)
            {
                ai_seg_corner *corner = (ai_seg_corner *)data;
                if (fabs(corner->pos.y - target.y) < 1.5)
                {
                    S_vector to_corner = corner->pos - pos;
                    float dist = to_corner.Magnitude();
                    if (dist < best)
                    {
                        S_vector hide_pos, hide_dir;
                        uint side;
                        if (hasCornerVisHide(corner, target, hide_pos, hide_dir, &side, false, 1000.0f))
                        {
                            best = dist;
                            info->corner = corner;
                            info->pos = hide_pos;
                            info->dir = hide_dir;
                            info->side = side;
                            info->distance = dist;
                        }
                    }
                }
            }
        }
    }
    return info->corner ? true : false;
}

// The search's weights of the checkpoints (PS2 name): every web node reachable from node (by prev) that mode and
// flags let through is weighed, and the best one's id is left in search->best_node and its weight in best_weight
// FUNCTION: GAME 0x503450
void ai_wayfind::WeightCheckpoints(ai_check_search *search, std::vector<uint> *segs, uint node, uint prev, uint mode,
    uint flags)
{
    for (uint i = 0; i < segs->size(); i++)
    {
        if ((*segs)[i] == node)
            return;
    }
    segs->push_back(node);
    C_web_node *n = &act_mission->GetWebPath()->GetNode(node);
    if (!(mode & n->GetFlags()))
        return;
    float dist_2 = (n->GetPos() - search->pos).Magnitude2();
    if ((flags & 1) && dist_2 > search->max_dist_sq)
        return;
    if ((flags & 2) && (n->GetPos() - search->center).Magnitude2() > search->max_center_dist_sq)
        return;
    S_vector dir;
    dir = n->GetPos() - search->pos;
    dir.Normalize();
    if ((flags & 4) && search->best_node != -1 && dir.Dot(search->dir) < 0.0f)
        return;
    if (node != prev)
    {
        ai_check_desc desc;
        float a, b;
        desc.UNPACKDATA(n->GetPackedDesc());
        switch (desc.unknown_4)
        {
        case 2:
        case 3:
        case 6:
        case 8:
            a = 4.0f;
            break;
        case 1:
            a = 3.0f;
            break;
        case 0:
        case 4:
        case 5:
            a = 1.5f;
            break;
        case 7:
            a = 1.0f;
            break;
        case 9:
            a = 0.25f;
            break;
        }
        switch (desc.unknown_8)
        {
        case 1:
        case 2:
        case 3:
        case 8:
            b = 4.0f;
            break;
        case 6:
            b = 3.0f;
            break;
        case 0:
        case 9:
            b = 1.0f;
            break;
        case 4:
        case 5:
        case 7:
            b = 0.25f;
            break;
        }
        float weight = a * b;
        if (dist_2 < 100.0f)
            weight *= 0.25f;
        if (weight > search->best_weight)
        {
            search->best_weight = weight * (1.0f + (rnd() - 0.6f));
            search->best_node = node;
        }
    }
    for (uint c = 0; c < n->NumConns(); c++)
    {
        C_web_connection *conn = n->GetConn(c);
        if (conn->node != prev)
            WeightCheckpoints(search, segs, conn->node, node, mode, flags);
    }
}

// Whether the way from a through b to c turns by no more than the angles the two widths allow at their distances
// (the parameters' names are ours)
// FUNCTION: GAME 0x503880
bool ai_path::areOverlaped(S_vector &a, S_vector &b, S_vector &c, float width1, float width2, float dist1,
    float dist2)
{
    float x1 = b.x - a.x, z1 = b.z - a.z;
    float l1 = (float)sqrt(x1 * x1 + z1 * z1);
    if (l1 > MRG_ZERO) {
        float r = 1.0f / l1;
        x1 *= r;
        z1 *= r;
    }
    float x2 = c.x - b.x, z2 = c.z - b.z;
    float l2 = (float)sqrt(x2 * x2 + z2 * z2);
    if (l2 > MRG_ZERO) {
        float r = 1.0f / l2;
        x2 *= r;
        z2 *= r;
    }
    float dot = x1 * x2 + z1 * z2;
    if (!(dot >= 0.0f)) {
        float sum = (float)atan(width1 / dist1) + (float)atan(width2 / dist2);
        if (sum - (PI - (float)acos(dot)) >= -0.088f)
            return true;
    }
    return false;
}

// Where the line through p1 along d1 meets the line through p2 along d2 (the parameters' names are ours)
// FUNCTION: GAME 0x503960
bool ai_wayfind::Compute2DIntersection(S_vector2 *out, S_vector2 *p1, S_vector2 *p2, S_vector2 *d1, S_vector2 *d2)
{
    float cross = d1->x * d2->y - d1->y * d2->x;
    if (IsAbsMrgZero(cross))
        return false;
    float t = ((p1->y - p2->y) * d2->x - (p1->x - p2->x) * d2->y) / cross;
    out->x = p1->x + d1->x * t;
    out->y = p1->y + d1->y * t;
    return true;
}

// At 0x503b41 VC6 keeps the reciprocal on the x87 stack for both components.
static inline void NormalizePathEdge(S_vector2 &dir)
{
    float len = (float)sqrt(dir.x * dir.x + dir.y * dir.y);
    if (len > MRG_ZERO) {
        const double r = 1.0f / len;
        dir.x *= (float)r;
        dir.y *= (float)r;
    }
}

// The left and right edges of the way point at b between a and c, (width1 wide at a, width2 at b, width3 at c) and where
// the walker heads (the parameters' names are ours): in a sharp turn the edges' lines meet at the corner
// FUNCTION: GAME 0x5039e0
void ai_wayfind::GetLR(S_vector *a, S_vector *b, S_vector *c, ai_path_node *pnode, float width1, float width2,
    float width3)
{
    S_vector2 d1(b->x - a->x, b->z - a->z);
    S_vector2 d2(c->x - b->x, c->z - b->z);
    float len = (float)sqrt(d1.x * d1.x + d1.y * d1.y);
    if (len > MRG_ZERO) {
        float r = 1.0f / len;
        d1.x *= r;
        d1.y *= r;
    }
    len = (float)sqrt(d2.x * d2.x + d2.y * d2.y);
    if (len > MRG_ZERO) {
        float r = 1.0f / len;
        d2.x *= r;
        d2.y *= r;
    }
    S_vector d;
    float dot = d2.Dot(d1);
    if (!(dot > 0.707f)) {
        // At 0x503fce the second edge still has its Y component on the x87 stack.
        // Normalize the first edge before constructing the second in either turn.
        S_vector2 p1, p2, dir1, dir2;
        if (AngleTo2(d1, d2) < 0.0f) {
            p1.x = d1.y * width1 + a->x;
            p1.y = a->z - d1.x * width1;
            const S_vector2 end1(d1.y * width2 + b->x, b->z - d1.x * width2);
            dir1.x = end1.x - p1.x;
            dir1.y = end1.y - p1.y;
            NormalizePathEdge(dir1);
            p2.x = d2.y * width2 + b->x;
            p2.y = b->z - d2.x * width2;
            const S_vector2 end2(d2.y * width3 + c->x, c->z - d2.x * width3);
            dir2.x = end2.x - p2.x;
            dir2.y = end2.y - p2.y;
            NormalizePathEdge(dir2);
            S_vector2 cross;
            if (Compute2DIntersection(&cross, &p1, &p2, &dir1, &dir2)) {
                pnode->type = AIPATHNODE_CORNER_LEFT;
                pnode->dir.x = d2.x + d1.x;
                pnode->dir.y = 0.0f;
                pnode->dir.z = d2.y + d1.y;
                pnode->dir.Normalize();
                pnode->right.x = b->x - d1.y * width2;
                pnode->right.z = b->z + d1.x * width2;
                pnode->right.y = b->y;
                pnode->left.x = cross.x;
                pnode->left.y = b->y;
                pnode->left.z = cross.y;
                d = pnode->left - pnode->right;
                d.Normalize();
                pnode->pos = pnode->left - 0.5f * d;
                return;
            }
        } else {
            p1.x = a->x - d1.y * width1;
            p1.y = d1.x * width1 + a->z;
            const S_vector2 end1(b->x - d1.y * width2, d1.x * width2 + b->z);
            dir1.x = end1.x - p1.x;
            dir1.y = end1.y - p1.y;
            NormalizePathEdge(dir1);
            p2.x = b->x - d2.y * width2;
            p2.y = d2.x * width2 + b->z;
            const S_vector2 end2(c->x - d2.y * width3, d2.x * width3 + c->z);
            dir2.x = end2.x - p2.x;
            dir2.y = end2.y - p2.y;
            NormalizePathEdge(dir2);
            S_vector2 cross;
            if (Compute2DIntersection(&cross, &p1, &p2, &dir1, &dir2)) {
                pnode->type = AIPATHNODE_CORNER_RIGHT;
                pnode->dir.x = d2.x + d1.x;
                pnode->dir.y = 0.0f;
                pnode->dir.z = d2.y + d1.y;
                pnode->dir.Normalize();
                pnode->left.x = d1.y * width2 + b->x;
                pnode->left.z = b->z - d1.x * width2;
                pnode->left.y = b->y;
                pnode->right.x = cross.x;
                pnode->right.y = b->y;
                pnode->right.z = cross.y;
                d = pnode->right - pnode->left;
                d.Normalize();
                pnode->pos = pnode->right - 0.5f * d;
                return;
            }
        }
    }
    pnode->type = AIPATHNODE_STRAIGHT;
    pnode->dir.x = d2.x + d1.x;
    pnode->dir.y = 0.0f;
    pnode->dir.z = d2.y + d1.y;
    pnode->dir.Normalize();
    d = pnode->dir.Cross(S_vector(0.0f, 1.0f, 0.0f));
    d *= width2;
    pnode->left = *b + d;
    pnode->right = *b - d;
    pnode->pos = *b + (1.2f - dot) * d;
}

// The point beside the line from from to to (width1 wide at from, width2 at to) nearest to pos: the line's nearest
// point moved sideways to pos's side (the parameters' names are ours)
// FUNCTION: GAME 0x5045a0
void ai_wayfind::ComputeNearestPoint(S_vector *out, S_vector *from, S_vector *to, S_vector *pos, float width1,
    float width2)
{
    float px = from->x, pz = from->z;
    S_vector2 d, n, b;
    S_vector2 end(to->x, to->z);
    d.x = end.x - px;
    d.y = end.y - pz;
    b.x = pos->x;
    b.y = pos->z;
    float len = (float)sqrt(d.x * d.x + d.y * d.y);
    float r = 1.0f / len;
    d *= r;
    float t = (b.x - px) * d.x + (b.y - pz) * d.y;
    float width = width1 + (width2 - width1) * (t * r);
    n.x = px + t * d.x;
    n.y = pz + t * d.y;
    float ex = b.x - n.x;
    float x, z;
    if (ex != 0.0f && d.x != 0.0f) {
        if ((ex > 0.0f && d.y > 0.0f) || (ex < 0.0f && d.y < 0.0f)) {
            x = n.x + width * d.y;
            z = n.y - width * d.x;
        } else {
            x = n.x - width * d.y;
            z = n.y + width * d.x;
        }
    } else {
        float ez = b.y - n.y;
        if ((ez > 0.0f && d.x > 0.0f) || (ez < 0.0f && d.x < 0.0f)) {
            x = n.x - width * d.y;
            z = n.y + width * d.x;
        } else {
            x = n.x + width * d.y;
            z = n.y - width * d.x;
        }
    }
    out->x = x;
    out->y = 0.0f;
    out->z = z;
}

// The actors the path goes around are passed on the right (PS2 name)
// FUNCTION: GAME 0x504770
void ai_path::ForceRight()
{
    for (uint i = 0; i < evading.size(); i++)
        evading[i].side = AIEVADE_RIGHT;
}

// FUNCTION: GAME 0x5047a0
bool ai_path::isInNextConn(const S_vector &pos)
{
    if (nodes.size() - node_index < 2)
        return false;
    bool found = false;
    S_vector a, b;
    float width_a, width_b;
    if (nodes[node_index].web_node == -1) {
        found = true;
        a = nodes[node_index].pos;
        width_a = nodes[node_index].width;
        b = nodes[node_index + 1].pos;
        width_b = nodes[node_index + 1].width;
    }
    if (!found) {
        if (nodes[node_index + 1].web_node == -1) {
            found = true;
            a = nodes[node_index].pos;
            width_a = nodes[node_index].width;
            b = nodes[node_index + 1].pos;
            width_b = nodes[node_index + 1].width;
        }
    }
    if (found)
        return isInConnection(a, b, pos, width_a, width_b) ? true : false;
    C_web_node &na = act_mission->GetWebPath()->GetNode(nodes[node_index].web_node);
    C_web_node &nb = act_mission->GetWebPath()->GetNode(nodes[node_index + 1].web_node);
    return isInConnection(na.GetPos(), nb.GetPos(), pos, na.GetWidth() * 0.01f, nb.GetWidth() * 0.01f) ? true : false;
}

// Four horizontal sweeps of the line pair across the heights 0.5..1.5, 0.4..0.2 down, 1.5..1.8 up, each line from
// pos +- width along dir * 0.4 (PS2 name): the first moving object hit into obj, NULL for none
// FUNCTION: GAME 0x504900
void ai_path::TestDetailLines(S_vector *pos, S_vector *width, S_vector *dir, tDynamicCollObject **obj)
{
    tDynamicCollObject *hit;
    S_vector p;
    p.x = pos->x;
    p.z = pos->z;
    S_vector d;
    d = *dir * 0.4f;
    float h;

    for (h = 0.5f; h < 1.5f; h += 0.3f)
    {
        p.y = h + pos->y;
        hit = gifCollision.TestLineHDynamic(p - *width, d, NULL, NULL, DYNCOLLF_UPPER);
        if (hit)
            goto found;
        hit = gifCollision.TestLineHDynamic(p + *width, d, NULL, NULL, DYNCOLLF_UPPER);
        if (hit)
            goto found;
    }
    h = 0.4f;
    do
    {
        p.y = h + pos->y;
        hit = gifCollision.TestLineHDynamic(p - *width, d, NULL, NULL, DYNCOLLF_UPPER);
        if (hit)
            goto found;
        hit = gifCollision.TestLineHDynamic(p + *width, d, NULL, NULL, DYNCOLLF_UPPER);
        if (hit)
            goto found;
        h -= 0.3f;
    } while (h > 0.2f);
    h = 1.5f;
    do
    {
        p.y = h + pos->y;
        hit = gifCollision.TestLineHDynamic(p - *width, d, NULL, NULL, DYNCOLLF_UPPER);
        if (hit)
            goto found;
        hit = gifCollision.TestLineHDynamic(p + *width, d, NULL, NULL, DYNCOLLF_UPPER);
        if (hit)
            goto found;
        h += 0.3f;
    } while (h < 1.8f);
    *obj = NULL;
    return;
found:
    *obj = hit;
}

// FUNCTION: GAME 0x504ba0
bool ai_path::isTurningNormalNode(S_vector &pos)
{
    uint n = nodes.size();
    if (n == 0 || node_index >= n - 2)
        return false;
    const S_vector &a = nodes[node_index].pos;
    const S_vector &b = nodes[node_index + 1].pos;
    const S_vector &c = nodes[node_index + 2].pos;
    S_vector2 v1, v2, v3;
    v1.x = c.x - b.x;
    v1.y = c.z - b.z;
    v2.x = b.x - a.x;
    v2.y = b.z - a.z;
    v3.x = a.x - pos.x;
    v3.y = a.z - pos.z;
    v1.Normalize();
    v2.Normalize();
    v3.Normalize();
    float first = AngleTo2(v3, v2);
    float second = AngleTo2(v2, v1);
    if (second * first < 0.0f)
        return true;
    return false;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x004bd7f0
// $E45

// SYNTHETIC: GAME 0x00596430
// $E45

// SYNTHETIC: GAME 0x005d87e0
// $E45

// SYNTHETIC: GAME 0x005dd660
// $E45

// SYNTHETIC: GAME 0x005dfdb0
// $E45

// SYNTHETIC: GAME 0x005e8d20
// $E45

// SYNTHETIC: GAME 0x5053d0
// $E53

// SYNTHETIC: GAME 0x5053f0
// $E52
