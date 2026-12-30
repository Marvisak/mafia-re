// The collisions' sphere tests (PS2 g_c_sph.cpp, the fourth of PS2's collision files; the PC's file is the one at
// 0x5cafb0-0x5d58fc, docs/game-files.md), written whole, PS2's functions in PS2's order: the moving objects' test, an
// edge's, a face's, an axis-aligned box's, the volumes that aren't faces, a cell's volumes, the sphere moved through the
// grid's cells (_TestSphereB), then the sliding test (PC only), the racing's curves and the vehicles' tests. Every test
// fills a tCSphereParam and keeps the nearest hit in it. PS2's SphereInAACapsule tests a volume type the PC's level
// doesn't have (as LineInAACapsule), so it has no PC counterpart.
// No precompiled header (#pragma hdrstop before the includes): the vector helpers' out-of-line copies then follow
// their first caller, SphereInDynamics, so they are compiled before the other tests, which VC6 needs to give their
// temporaries the original's slots (SphereInEdge's frame is 0x4c only so) and to propagate SphereInAABox's face
// normals. SphereInAABox still differs in some temporary offsets and in the scheduling of products and copies.

#pragma hdrstop

#define GAME_S_VECTOR_FACE_LENGTH
#include "collision/g_c_glob.h"

#include <float.h>

#include "actors/C_scatter.h"
#include "vc6_inlining.h"

// SphereInNonface's oriented box, a rectangle at y = 0 in its own space (the names are ours): its edges, a bit each,
// the one at the lower z (its corners MIN_MIN to MAX_MIN), the higher x, the higher z and the lower x, which the move
// may leave the rectangle through, and its corners, which SphereInEdge reports when the nearest point of an edge lies
// past one of its ends (x first, then z)
#define OBB_EDGE_MIN_Z 1
#define OBB_EDGE_MAX_X 2
#define OBB_EDGE_MAX_Z 4
#define OBB_EDGE_MIN_X 8
#define OBB_EDGES (OBB_EDGE_MIN_Z | OBB_EDGE_MAX_X | OBB_EDGE_MAX_Z | OBB_EDGE_MIN_X)
#define OBB_CORNER_MIN_MIN 1
#define OBB_CORNER_MAX_MIN 2
#define OBB_CORNER_MAX_MAX 4
#define OBB_CORNER_MIN_MAX 8

// SphereInAABox's corners, which SphereInEdge reports when the nearest point of an edge lies past one of its ends (the
// names are ours): the digits are the corner's x, y and z, 0 for the box's min and 1 for its max
#define AABOX_CORNER_000 0x1
#define AABOX_CORNER_001 0x2
#define AABOX_CORNER_010 0x4
#define AABOX_CORNER_100 0x8
#define AABOX_CORNER_110 0x10
#define AABOX_CORNER_101 0x20
#define AABOX_CORNER_011 0x40
#define AABOX_CORNER_111 0x80
// Its mask has a nibble of edge marks for each face the move may enter through (the names are ours), the x faces' first
// and the y faces' and z faces' only where an edge they share was marked (the next four); an edge lies in two faces
// and has a mark in each (its two marks, named by its corners)
#define AABOX_FACE_MIN_X 0xf
#define AABOX_FACE_MAX_X 0xf0
#define AABOX_FACE_MAX_Y 0xf00
#define AABOX_FACE_MIN_Y 0xf000
#define AABOX_FACE_MIN_Z 0xf0000
#define AABOX_FACE_MAX_Z 0xf00000
#define AABOX_SHARED_MIN_Y 0x81
#define AABOX_SHARED_MAX_Y 0x24
#define AABOX_SHARED_MIN_Z 0x1818
#define AABOX_SHARED_MAX_Z 0x4242
#define AABOX_EDGE_000_001 0x8001
#define AABOX_EDGE_000_010 0x10008
#define AABOX_EDGE_000_100 0x81000
#define AABOX_EDGE_100_110 0x40010
#define AABOX_EDGE_100_101 0x2080
#define AABOX_EDGE_001_101 0x104000
#define AABOX_EDGE_001_011 0x800002
#define AABOX_EDGE_101_111 0x200040
#define AABOX_EDGE_010_110 0x20800
#define AABOX_EDGE_110_111 0x420
#define AABOX_EDGE_111_011 0x400200
#define AABOX_EDGE_011_010 0x104

// Where a line meets the plane: VE_BreakageGlass.cpp's (Insanity3D's Intersection with its IntersectionPosition
// written in), which _TestSphereSlide inlines for the plane each pass hit, the line from where the sphere would end up
// along the plane's normal
inline bool S_plane::Intersection(const S_vector &pos, const S_vector &dir, S_vector &ret) const
{
    float f = normal.Dot(dir);
    if (fabs(f) < MRG_ZERO)
        return false;
    f = -(normal.Dot(pos) + d) / f;
    ret = pos + dir * f;
    return true;
}

// GLOBAL: GAME 0x648240
float lastSphereDistance;

// The moving objects in the grid's cells under the move's bounds and a cell around them, but the next test's owners
// and those with one of the move's flags, whose bounding sphere the move passes within both radii and overlaps in x and
// z: a scattered object (0x47) goes to its owner's LineHit while push_scatter is set, the spheres (0x42, 0x44) by where
// the sphere touches them along dir_n (0x42 also from inside, pushed out horizontally), a box (0x41) by SphereInAABox,
// an oriented box (0x40, and 0x46 with the radius scaled) the same in its own space (the move's ends moved into it by
// the inverse matrix, the hit and the normal turned back by the matrix), an upright cylinder (0x43) around the sphere's
// position by the move's horizontal part. True where one was hit nearer than p's hit, which then goes into p.
// FUNCTION: GAME 0x5cafb0
bool g_collision::SphereInDynamics(tCSphereParam &p)
{
    bool hit = false;
    if (!dyn_grid)
        return false;
    int x0 = (int)((p.min_x - dyn_grid->min_x) / dyn_grid->cell_size_x - 1.0f);
    int x1 = (int)((p.max_x - dyn_grid->min_x) / dyn_grid->cell_size_x + 2.0f);
    int z0 = (int)((p.min_z - dyn_grid->min_z) / dyn_grid->cell_size_z - 1.0f);
    int z1 = (int)((p.max_z - dyn_grid->min_z) / dyn_grid->cell_size_z + 2.0f);
    if (x0 < 0)
        x0 = 0;
    if (z0 < 0)
        z0 = 0;
    if ((uint)x1 > dyn_grid->width)
        x1 = dyn_grid->width;
    if ((uint)z1 > dyn_grid->height)
        z1 = dyn_grid->height;
    for (int z = z0; z < z1; z++)
    {
        for (int x = x0; x < x1; x++)
        {
            tDynamicPolicko *cell = dyn_grid->cells[x + z * dyn_grid->width];
            if (!cell)
                continue;
            for (tDynamicCollObject **it = cell->objects.begin(); it < cell->objects.end(); it++)
            {
                bool owner = false;
                for (uint i = num_next_coll_owners; i--;)
                {
                    if (*it == next_coll_owners[i])
                    {
                        owner = true;
                        break;
                    }
                }
                if (owner)
                    continue;
                if ((*it)->flags & p.flags)
                    continue;
                if (DYNCOLL_BSPHERE(*it).pos.DistanceToLine(p.from, p.dir) >
                    p.radius + DYNCOLL_BSPHERE(*it).radius)
                    continue;
                if (DYNCOLL_BSPHERE(*it).pos.x + DYNCOLL_BSPHERE(*it).radius < p.min_x)
                    continue;
                if (DYNCOLL_BSPHERE(*it).pos.x - DYNCOLL_BSPHERE(*it).radius > p.max_x)
                    continue;
                if (DYNCOLL_BSPHERE(*it).pos.z + DYNCOLL_BSPHERE(*it).radius < p.min_z)
                    continue;
                if (DYNCOLL_BSPHERE(*it).pos.z - DYNCOLL_BSPHERE(*it).radius > p.max_z)
                    continue;
                switch ((*it)->type & DYNCOLL_TYPE)
                {
                case DYNCOLL_SCATTER:
                    if (push_scatter && (*it)->owner->GetType() == ACTOR_SCATTER)
                        ((C_scatter *)(*it)->owner)->LineHit(*it, (tCLineParam &)p); // reads only dir, at 0xc in both
                    break;
                case DYNCOLL_SPHERE:
                {
                    S_vector d = DYNCOLL_BSPHERE(*it).pos - p.from;
                    float sq = d.Magnitude2();
                    float r = p.radius + DYNCOLL_BSPHERE(*it).radius;
                    float b = d.Dot(p.dir_n);
                    if (b <= 0.0f)
                        break;
                    float r2 = r * r;
                    // Started inside: the hit is at the move's start, on the sphere's side toward from horizontally,
                    // the normal that horizontal direction, raised a little
                    if (sq < r2)
                    {
                        d.y = 0.0f;
                        float m = d.Magnitude();
                        if (!(m < MRG_ZERO)) // the original's x87 flag test
                        {
                            p.pos = DYNCOLL_BSPHERE(*it).pos - d * (r / m);
                            p.pos.y = p.from.y;
                            p.normal = d;
                            if (p.normal.y < 0.01f)
                                p.normal.y = 0.01f;
                            p.dist_sq = 0.0f;
                            p.hit = (g_collision_header *)*it;
                            hit = true;
                            break;
                        }
                    }
                    float disc = r2 - (sq - b * b);
                    if (disc < 0.0f)
                        break;
                    float t = b - sqrt(disc);
                    if (t < -p.radius)
                        break;
                    float t2 = t * t;
                    if (t2 >= p.dist_sq)
                        break;
                    p.pos = p.from + p.dir_n * t;
                    p.normal = DYNCOLL_BSPHERE(*it).pos - p.pos;
                    if (p.normal.y < 0.0f)
                        p.normal.y = 0.0f;
                    p.dist_sq = t2;
                    hit = true;
                    p.hit = (g_collision_header *)*it;
                    break;
                }
                case DYNCOLL_SPHERE_OUTSIDE:
                {
                    S_vector d = DYNCOLL_BSPHERE(*it).pos - p.from;
                    float b = d.Dot(p.dir_n);
                    if (b <= 0.0f)
                        break;
                    float r = p.radius + DYNCOLL_BSPHERE(*it).radius;
                    float disc = r * r - (d.Magnitude2() - b * b);
                    if (disc < 0.0f)
                        break;
                    float t = b - sqrt(disc);
                    if (t < -p.radius)
                        break;
                    float t2 = t * t;
                    if (t2 >= p.dist_sq)
                        break;
                    p.pos = p.from + p.dir_n * t;
                    p.normal = DYNCOLL_BSPHERE(*it).pos - p.pos;
                    p.dist_sq = t2;
                    hit = true;
                    p.hit = (g_collision_header *)*it;
                    break;
                }
                case DYNCOLL_AABB:
                    if (SphereInAABox((*it)->bbox.min, (*it)->bbox.max, p))
                    {
                        hit = true;
                        p.hit = (g_collision_header *)*it;
                    }
                    break;
                case DYNCOLL_OBB:
                {
                    tCSphereParam sp = p;
                    sp.from *= *(*it)->inv_matrix;
                    sp.to *= *(*it)->inv_matrix;
                    sp.dir = sp.to - sp.from;
                    sp.dir_n = sp.dir;
                    sp.dir_n.Normalize();
                    if (SphereInAABox((*it)->bbox.min, (*it)->bbox.max, sp))
                    {
                        p.pos = sp.pos;
                        p.pos *= *(*it)->matrix;
                        p.dist_sq = sp.dist_sq;
                        p.normal = sp.normal.RotateByMatrix(*(*it)->matrix);
                        hit = true;
                        p.hit = (g_collision_header *)*it;
                    }
                    break;
                }
                case DYNCOLL_OBB_SCALED:
                {
                    tCSphereParam sp = p;
                    sp.from *= *(*it)->inv_matrix;
                    sp.to *= *(*it)->inv_matrix;
                    sp.radius *= (*it)->inv_matrix->GetUScale();
                    sp.dir = sp.to - sp.from;
                    sp.dir_n = sp.dir;
                    sp.dir_n.Normalize();
                    if (SphereInAABox((*it)->bbox.min, (*it)->bbox.max, sp))
                    {
                        p.pos = sp.pos;
                        p.pos *= *(*it)->matrix;
                        p.dist_sq = sp.dist_sq;
                        p.normal = sp.normal.RotateByNormMatrix(*(*it)->matrix);
                        hit = true;
                        p.hit = (g_collision_header *)*it;
                    }
                    break;
                }
                case DYNCOLL_UPRIGHT_CYLINDER:
                {
                    // In x and z only, along the move's horizontal direction n, t then scaled back to the whole move
                    // by f. Its failures return false from the whole test, the hits found before lost
                    // (SphereInVehicle's cylinder the same)
                    S_vector c = DYNCOLL_BSPHERE(*it).pos;
                    c -= p.from;
                    c.y = 0.0f;
                    S_vector n = p.dir_n;
                    n.y = 0.0f;
                    float m = n.Magnitude();
                    if (fabs(m) < MRG_ZERO)
                        return false;
                    float f = 1.0f / m;
                    n *= f;
                    float b = c.Dot(n);
                    if (b <= 0.0f)
                        break;
                    float r = (*it)->cylinder_radius + p.radius;
                    float disc = r * r - (c.Magnitude2() - b * b);
                    if (disc <= 0.0f)
                        return false;
                    // Two statements: as one expression VC6 keeps disc on the FPU stack, where the original keeps f
                    float t = b - sqrt(disc);
                    t *= f;
                    if (t < -p.radius)
                        return false;
                    float t2 = t * t;
                    if (t2 >= p.dist_sq)
                        return false;
                    p.pos = p.from + p.dir_n * t;
                    p.normal = DYNCOLL_BSPHERE(*it).pos - p.pos;
                    p.normal.y = 0.0f;
                    p.dist_sq = t2;
                    hit = true;
                    p.hit = (g_collision_header *)*it;
                    break;
                }
                }
            }
        }
    }
    return hit;
}

// The sphere moving along p.dir_n against the edge v0-v1 (PS2's): t, the distance along the move at which the center
// comes within the radius of the edge's line (from the edge's cross products with the move and with v0 - from), and s,
// the place on the edge of the point it touches (0 at v0, 1 at v1). A point before v0 or past v1 puts that end's code
// (vertex0, vertex1) into vertex and fails, so that the caller tests the end as a point (SphereInFace). A hit ahead of
// from nearer than p's puts t's square, the center's place and the normal (from it to the point on the edge) into p;
// one the sphere already overlaps at from (t below 0, the edge within its reach and the move heading into it) the same
// with -1.0 for the square. p.hit is the caller's. The two inner cross products are temporaries (PS2's frame has them
// among its temporaries, its named vectors first).
// FUNCTION: GAME 0x5cbed0
bool g_collision::SphereInEdge(const S_vector &v0, const S_vector &v1, tCSphereParam &p, uint &vertex, uint vertex0,
    uint vertex1)
{
    S_vector from = p.from;
    S_vector dir = p.dir_n;
    float radius = p.radius;
    S_vector a = v0 - from;
    S_vector edge = v1 - v0;
    S_vector n = edge.Cross(dir);
    float n_sq = n.Dot(n);
    if (fabs(n_sq) > MRG_ZERO) {
        float dot1 = dir.Cross(a).Dot(edge);
        float edge_sq = edge.Dot(edge);
        float disc = (n_sq * radius * radius - dot1 * dot1) * edge_sq;
        if (disc >= 0.0f) {
            float dot2 = edge.Cross(a).Dot(n);
            float sq = (float)sqrt(disc);
            if (dot2 < -sq)
                return false;
            float t = (dot2 - sq) / n_sq;
            if (t < -radius)
                return false;
            float ea = edge.Dot(a);
            float ed = edge.Dot(dir);
            float s = (t * ed - ea) / edge_sq;
            if (s < 0.0f) {
                vertex = vertex0;
                return false;
            }
            if (s > 1.0f) {
                vertex = vertex1;
                return false;
            }
            if (t < 0.0f) {
                if (ea > 0.0f) {
                    vertex = vertex0;
                    return false;
                }
                if (edge.Dot(v1 - from) < 0.0f) {
                    vertex = vertex1;
                    return false;
                }
                S_vector pe = edge * s + v0;
                S_vector pos = p.from + p.dir_n * t;
                S_vector normal = pe - pos;
                if (t < -normal.Dot(dir))
                    return false;
                p.normal = normal;
                p.dist_sq = -1.0f;
                p.pos = pos;
                return true;
            }
            float t_sq = t * t;
            if (t_sq >= p.dist_sq)
                return false;
            S_vector pe = edge * s + v0;
            p.dist_sq = t_sq;
            p.pos = p.from + p.dir_n * t;
            p.normal = pe - p.pos;
            return true;
        }
    }
    return false;
}

// SphereInFace accumulates its products in several orders. At a shared edge the last rounding can decide
// whether to test the edge or accept a contact on the face.
static inline float TriangleWeight(const S_vector &a, const S_vector &b)
{
    float w = a.z * b.z;
    w += a.y * b.y;
    w += a.x * b.x;
    return w;
}

static inline float ContactOffset(const S_vector &a, const S_vector &b)
{
    float dot = a.x * b.x;
    dot += a.z * b.z;
    dot += a.y * b.y;
    return dot;
}

static inline float FaceDistanceSquared(const S_vector &v)
{
    float sq = v.x * v.x;
    sq += v.y * v.y;
    sq += v.z * v.z;
    return sq;
}

static inline float FacePlane(const S_vector &a, const S_vector &b)
{
    float d = a.y * b.y;
    d += a.z * b.z;
    d += a.x * b.x;
    return d;
}

// The sphere moving along p.dir against a face (PS2's, which builds the face's plane from its vertices, the PC's level
// has it stored): none where the move doesn't head into the face (dir_n against its normal, which points into the
// solid) or the center is in front of its plane. A sphere already touching the plane at from (the center within the
// radius behind it) whose center lies inside the face's edges (the three edge tests at or below zero, or for a
// VOLF_REVERSED face at or above it) is a hit at distance 0, its place from pushed back until the sphere only touches.
// Otherwise t, where the center reaches the plane moved back by the radius: inside the edges (each edge's side of that
// line, a FACE_EDGE_* bit of side each, which starts with all of them for a reversed face) a hit ahead of from nearer
// than p's; outside them the edges it lies beyond go to SphereInEdge, and an end one of them names (vertex, by the bit
// of the edge opposite it) is tested as a point the sphere hits (where the line along dir_n passes within the radius).
// A hit puts the distance's square, the center's place and the normal into p and the face into p.hit. unused is never
// read or written (PS2 neither; SphereInTreeLevel passes a local). fabsf (math.h's inline one) for t's test, which is
// the inline call the original's budget has there (with fabs, two later cases inline more).
// Nine products load their factors in reverse order. The winding test runs earlier in the x87 calculation.
// FUNCTION: GAME 0x5cc470
bool g_collision::SphereInFace(g_volume_triface *vol, tCSphereParam &p, int &unused)
{
    uint side = 0;
    if (vol->flags & VOLF_REVERSED)
        side = FACE_EDGES;
    if (vol->normal.Dot(p.dir_n) < 0.0f)
        return false;
    S_vector rn = vol->normal * p.radius;
    S_vector q = *vol->vertices[0] - rn;
    const float &d = -q.Dot(vol->normal);
    float dist = FacePlane(vol->normal, p.from) + vol->d;
    if (dist > 0.0f)
        return false;
    if (dist > -p.radius) {
        S_vector c = vol->normal.Cross(p.from);
        float w0 = TriangleWeight(vol->normal, vol->vertices[0]->Cross(*vol->vertices[1]));
        float e0 = ContactOffset(*vol->vertices[0] - *vol->vertices[1], c);
        float s0 = w0 + e0;
        const S_vector &v1 = *vol->vertices[1];
        float w1 = TriangleWeight(vol->normal, v1.Cross(*vol->vertices[2]));
        float e1 = ContactOffset(v1 - *vol->vertices[2], c);
        float s1 = w1 + e1;
        float w2 = TriangleWeight(vol->normal, vol->vertices[2]->Cross(*vol->vertices[0]));
        float s2 = w2 + ContactOffset(*vol->vertices[2] - *vol->vertices[0], c);
        if (side == 0 && s0 <= 0.0f && s1 <= 0.0f && s2 <= 0.0f ||
            side == FACE_EDGES && s0 >= 0.0f && s1 >= 0.0f && s2 >= 0.0f) {
            p.dist_sq = 0.0f;
            p.pos = p.from + vol->normal * (-dist - p.radius);
            p.normal = vol->normal;
            p.hit = (g_collision_header *)vol;
            return true;
        }
    }
    // Keep the moving contact and the cross product together in the PC's 0x84-byte frame.
    struct Contact
    {
        S_vector position;
        S_vector cross;
    } contact;
    contact.cross = p.dir.Cross(p.from + vol->normal * p.radius);
    S_vector cross01;
    cross01 = vol->vertices[0]->Cross(*vol->vertices[1]);
    float plane0 = cross01.Dot(p.dir);
    float offset0 = contact.cross.Dot(*vol->vertices[0] - *vol->vertices[1]);
    if (plane0 + offset0 > 0.0f)
        side ^= FACE_EDGE_01;
    const S_vector &vertex1 = *vol->vertices[1];
    float plane1 = vertex1.Cross(*vol->vertices[2]).Dot(p.dir);
    float offset1 = contact.cross.Dot(vertex1 - *vol->vertices[2]);
    if (plane1 + offset1 > 0.0f)
        side ^= FACE_EDGE_12;
    float plane2 = vol->vertices[2]->Cross(*vol->vertices[0]).Dot(p.dir);
    float offset2 = contact.cross.Dot(*vol->vertices[2] - *vol->vertices[0]);
    if (plane2 + offset2 > 0.0f)
        side ^= FACE_EDGE_20;
    float t = vol->normal.Dot(p.dir);
    // The original compares t in double (fcompl against the widened 1e-8f at 0x5ccab9); the file's other tests use
    // the float compare.
    if (fabsf(t) < (double)MRG_ZERO)
        return false;
    t = -(vol->normal.Dot(p.from) + d) / t;
    contact.position = p.from + p.dir * t;
    if (!side) {
        if (t < 0.0f)
            return false;
        S_vector v = contact.position - p.from;
        float dist_sq = FaceDistanceSquared(v);
        if (dist_sq >= p.dist_sq)
            return false;
        p.dist_sq = dist_sq;
        p.pos = contact.position;
        p.normal = vol->normal;
        p.hit = (g_collision_header *)vol;
        return true;
    }
    uint vertex = 0;
    if (side & FACE_EDGE_20 &&
        SphereInEdge(*vol->vertices[2], *vol->vertices[0], p, vertex, FACE_EDGE_01, FACE_EDGE_12)) {
        p.hit = (g_collision_header *)vol;
        return true;
    }
    if (side & FACE_EDGE_12 &&
        SphereInEdge(*vol->vertices[1], *vol->vertices[2], p, vertex, FACE_EDGE_20, FACE_EDGE_01)) {
        p.hit = (g_collision_header *)vol;
        return true;
    }
    if (side & FACE_EDGE_01 &&
        SphereInEdge(*vol->vertices[0], *vol->vertices[1], p, vertex, FACE_EDGE_12, FACE_EDGE_20)) {
        p.hit = (g_collision_header *)vol;
        return true;
    }
    switch (vertex)
    {
    case FACE_EDGE_01:
    {
        S_vector a = *vol->vertices[2] - p.from;
        float dot = a.Dot(p.dir_n);
        float disc = p.radius * p.radius - (a.Dot(a) - dot * dot);
        if (disc < 0.0f)
            return false;
        float t = dot;
        t -= (float)sqrt(disc);
        if (t * t >= p.dist_sq)
            return false;
        p.pos = p.from + p.dir_n * t;
        p.normal = *vol->vertices[2] - p.pos;
        p.dist_sq = t * t;
        p.hit = (g_collision_header *)vol;
        return true;
    }
    case FACE_EDGE_12:
    {
        S_vector a = *vol->vertices[0] - p.from;
        float dot = a.Dot(p.dir_n);
        float disc = p.radius * p.radius - (a.Dot(a) - dot * dot);
        if (disc < 0.0f)
            return false;
        float t = dot;
        t -= (float)sqrt(disc);
        if (t * t >= p.dist_sq)
            return false;
        p.pos = p.from + p.dir_n * t;
        p.normal = *vol->vertices[0] - p.pos;
        p.dist_sq = t * t;
        p.hit = (g_collision_header *)vol;
        return true;
    }
    case FACE_EDGE_20:
    {
        S_vector a = *vol->vertices[1] - p.from;
        float dot = a.Dot(p.dir_n);
        float disc = p.radius * p.radius - (a.Dot(a) - dot * dot);
        if (disc < 0.0f)
            return false;
        float t = dot;
        t -= (float)sqrt(disc);
        if (t * t >= p.dist_sq)
            return false;
        p.pos = p.from + p.dir_n * t;
        p.normal = *vol->vertices[1] - p.pos;
        p.dist_sq = t * t;
        p.hit = (g_collision_header *)vol;
        return true;
    }
    }
    return false;
}

// Each edge is parallel to an axis. The side tests use two dot products, one with the
// edge and one with its cross product. Keep the original sum order for both, including the
// Y-X-Z product at 0x5cd922. Parentheses around the second term of each side test keep
// VC6 from combining these accumulations.
static inline float BoxDotZYX(const S_vector &a, const S_vector &b)
{
    float dot = a.z * b.z;
    dot += a.y * b.y;
    return dot + a.x * b.x;
}

static inline float BoxDotYXZ(const S_vector &a, const S_vector &b)
{
    float dot = a.y * b.y;
    dot += a.x * b.x;
    return dot + a.z * b.z;
}

static inline float BoxDotXZY(const S_vector &a, const S_vector &b)
{
    float dot = a.x * b.x;
    dot += a.z * b.z;
    return dot + a.y * b.y;
}

static inline float BoxDotXYZ(const S_vector &a, const S_vector &b)
{
    float dot = a.x * b.x;
    dot += a.y * b.y;
    return dot + a.z * b.z;
}

// The corner check has its own point after the face and edge tests. In the VC6 build it
// shares the displacement slot. All six coordinate combinations use the vector constructor.
static __forceinline bool TestBoxCorner(const S_vector &min, const S_vector &max, tCSphereParam &p, uint vertex)
{
    S_vector corner;
    switch (vertex) {
    case AABOX_CORNER_000:
        corner = min;
        break;
    case AABOX_CORNER_001:
        corner = S_vector(min.x, min.y, max.z);
        break;
    case AABOX_CORNER_010:
        corner = S_vector(min.x, max.y, min.z);
        break;
    case AABOX_CORNER_100:
        corner = S_vector(max.x, min.y, min.z);
        break;
    case AABOX_CORNER_110:
        corner = S_vector(max.x, max.y, min.z);
        break;
    case AABOX_CORNER_101:
        corner = S_vector(max.x, min.y, max.z);
        break;
    case AABOX_CORNER_011:
        corner = S_vector(min.x, max.y, max.z);
        break;
    case AABOX_CORNER_111:
        corner = max;
        break;
    }
    S_vector e = corner - p.from;
    float a = e.Dot(p.dir_n);
    if (a < 0.0f)
        return false;
    float disc = p.radius * p.radius - (e.Dot(e) - a * a);
    if (disc < 0.0f)
        return false;
    // Compare the x87 product at 0x5d147a, even though the copy stored at 0x5d1473 is rounded.
    float t = a;
    t -= (float)sqrt(disc);
    float sq = t * t;
    if (sq >= p.dist_sq)
        return false;
    p.pos = p.from + p.dir_n * t;
    p.normal = corner - p.pos;
    p.dist_sq = sq;
    return true;
}

static inline void FaceAxis(S_vector &axis, float x, float y, float z)
{
    axis.x = x;
    axis.y = y;
    axis.z = z;
}

// The sphere moved along dir against an axis-aligned box (min, max): nothing where the move's bounds, widened by the
// radius, miss the box. Then the faces the sphere moves into, one per axis (x, y, z; min's moving up the axis, max's
// down), each with its axis as the normal (the way the sphere moves, as LineInAABox's): a sphere already in the face's
// plane within its edges is pushed back out of it (dist_sq 0); otherwise the leading point of the sphere is moved to
// the face's plane, and a hit inside the face's edges nearer than p's goes into p. An edge the move passes outside of
// is marked in a mask (four bits per face), and a later axis's face is tested only where an edge it shares was
// marked. Then each marked edge by SphereInEdge, and where an edge's nearest point lies past one of its ends, that
// corner as a point. True where a hit nearer than p's went into p (pos, normal and dist_sq; the caller sets hit). The
// min faces of x and y take t from the face's coordinate, the others through the normal (PS2's the same).
// FUNCTION: GAME 0x5cd040
bool g_collision::SphereInAABox(const S_vector &min, const S_vector &max, tCSphereParam &p)
{
    // Reuse the upper bound for the normal and the endpoints for the face calculations.
    // On the Z faces, to holds the hit position at 0x5d06c7 and 0x5d0e96.
    S_vector normal;
    S_vector to = p.dir + p.from;
    S_vector from = p.from;
    {
        S_vector lo;
        lo = min - S_vector(p.radius, p.radius, p.radius);
        normal = max + S_vector(p.radius, p.radius, p.radius);
        if (to.x > from.x) {
            if (to.x < lo.x || from.x > normal.x)
                return false;
        } else {
            if (from.x < lo.x || to.x > normal.x)
                return false;
        }
        if (to.z > from.z) {
            if (to.z < lo.z || from.z > normal.z)
                return false;
        } else {
            if (from.z < lo.z || to.z > normal.z)
                return false;
        }
        if (to.y > from.y) {
            if (to.y < lo.y || from.y > normal.y)
                return false;
        } else {
            if (from.y < lo.y || to.y > normal.y)
                return false;
        }
    }

    // The last inline subtraction starts at 0x5d04f4. VC6 leaves Dot at 0x5d0540 and
    // the default constructors for the upper Z face and the corner out of line.
    VC6_INLINE_BUDGET(3, S_vector());
    uint mask = 0;
    S_vector pos;
    float facing;
    float fraction;
    if (p.dir_n.x >= 0.0f) {
        FaceAxis(to, 1.0f, 0.0f, 0.0f);
        normal = to;
        S_vector nf;
        float d = (p.from - min).Dot(normal);
        if (d <= 0.0f && d > -p.radius) {
            nf = normal.Cross(p.from);
            float n0 = normal.Dot(min.Cross(S_vector(min.x, min.y, max.z)));
            float s0 = n0 + (BoxDotZYX(min - S_vector(min.x, min.y, max.z), nf));
            float n1 = normal.Dot(S_vector(min.x, min.y, max.z).Cross(S_vector(min.x, max.y, max.z)));
            float s1 = n1 + (BoxDotZYX(S_vector(min.x, min.y, max.z) - S_vector(min.x, max.y, max.z), nf));
            float n2 = normal.Dot(S_vector(min.x, max.y, max.z).Cross(S_vector(min.x, max.y, min.z)));
            float s2 = n2 + (BoxDotZYX(S_vector(min.x, max.y, max.z) - S_vector(min.x, max.y, min.z), nf));
            float n3 = normal.Dot(S_vector(min.x, max.y, min.z).Cross(min));
            float s3 = n3 + (BoxDotZYX(S_vector(min.x, max.y, min.z) - min, nf));
            if (s0 <= 0.0f && s1 <= 0.0f && s2 <= 0.0f && s3 <= 0.0f) {
                p.dist_sq = 0.0f;
                p.pos = p.from + normal * (-d - p.radius);
                p.normal = normal;
                return true;
            }
        }
        nf = p.dir.Cross(p.from + normal * p.radius);
        float k0 = BoxDotZYX(min.Cross(S_vector(min.x, min.y, max.z)), p.dir);
        float m0 = BoxDotZYX(min - S_vector(min.x, min.y, max.z), nf);
        if (k0 + m0 > 0.0f)
            mask |= 0x1;
        float k1 = BoxDotZYX(S_vector(min.x, min.y, max.z).Cross(S_vector(min.x, max.y, max.z)), p.dir);
        float m1 = BoxDotYXZ(S_vector(min.x, min.y, max.z) - S_vector(min.x, max.y, max.z), nf);
        if (k1 + m1 > 0.0f)
            mask |= 0x2;
        float k2 = BoxDotZYX(S_vector(min.x, max.y, max.z).Cross(S_vector(min.x, max.y, min.z)), p.dir);
        float m2 = BoxDotXZY(S_vector(min.x, max.y, max.z) - S_vector(min.x, max.y, min.z), nf);
        if (k2 + m2 > 0.0f)
            mask |= 0x4;
        float k3 = BoxDotZYX(S_vector(min.x, max.y, min.z).Cross(min), p.dir);
        float m3 = BoxDotXZY(S_vector(min.x, max.y, min.z) - min, nf);
        if (k3 + m3 > 0.0f)
            mask |= 0x8;
        if (!(mask & AABOX_FACE_MIN_X)) {
            if (p.dir.x >= MRG_ZERO) {
                fraction = (p.from.x + (p.radius - min.x)) * (-1.0f / p.dir.x);
                if (fraction >= 0.0f) {
                    pos = p.from + p.dir * fraction;
                    from = pos - p.from;
                    float sq = from.FaceDistanceSq();
                    if (sq < p.dist_sq) {
                        p.dist_sq = sq;
                        p.pos = pos;
                        p.normal = normal;
                        return true;
                    }
                }
            }
        }
    } else {
        FaceAxis(to, -1.0f, 0.0f, 0.0f);
        normal = to;
        S_vector nf;
        float d = (p.from - max).Dot(normal);
        if (d <= 0.0f && d > -p.radius) {
            nf = normal.Cross(p.from);
            float n0 = normal.Dot(S_vector(max.x, min.y, min.z).Cross(S_vector(max.x, max.y, min.z)));
            float s0 = n0 + (BoxDotXZY(S_vector(max.x, min.y, min.z) - S_vector(max.x, max.y, min.z), nf));
            float n1 = normal.Dot(S_vector(max.x, max.y, min.z).Cross(S_vector(max.x, max.y, max.z)));
            float s1 = n1 + (BoxDotXZY(S_vector(max.x, max.y, min.z) - S_vector(max.x, max.y, max.z), nf));
            float n2 = normal.Dot(S_vector(max.x, max.y, max.z).Cross(S_vector(max.x, min.y, max.z)));
            float s2 = n2 + (BoxDotXZY(S_vector(max.x, max.y, max.z) - S_vector(max.x, min.y, max.z), nf));
            float n3 = normal.Dot(S_vector(max.x, min.y, max.z).Cross(S_vector(max.x, min.y, min.z)));
            float s3 = n3 + (BoxDotXZY(S_vector(max.x, min.y, max.z) - S_vector(max.x, min.y, min.z), nf));
            if (s0 <= 0.0f && s1 <= 0.0f && s2 <= 0.0f && s3 <= 0.0f) {
                p.dist_sq = 0.0f;
                p.pos = p.from + normal * (-d - p.radius);
                p.normal = normal;
                return true;
            }
        }
        nf = p.dir.Cross(p.from + normal * p.radius);
        float k0 = BoxDotZYX(S_vector(max.x, min.y, min.z).Cross(S_vector(max.x, max.y, min.z)), p.dir);
        float m0 = BoxDotZYX(S_vector(max.x, min.y, min.z) - S_vector(max.x, max.y, min.z), nf);
        if (k0 + m0 > 0.0f)
            mask |= 0x10;
        float k1 = BoxDotZYX(S_vector(max.x, max.y, min.z).Cross(S_vector(max.x, max.y, max.z)), p.dir);
        float m1 = BoxDotZYX(S_vector(max.x, max.y, min.z) - S_vector(max.x, max.y, max.z), nf);
        if (k1 + m1 > 0.0f)
            mask |= 0x20;
        float k2 = BoxDotZYX(S_vector(max.x, max.y, max.z).Cross(S_vector(max.x, min.y, max.z)), p.dir);
        float m2 = BoxDotZYX(S_vector(max.x, max.y, max.z) - S_vector(max.x, min.y, max.z), nf);
        if (k2 + m2 > 0.0f)
            mask |= 0x40;
        float k3 = BoxDotZYX(S_vector(max.x, min.y, max.z).Cross(S_vector(max.x, min.y, min.z)), p.dir);
        float m3 = BoxDotXZY(S_vector(max.x, min.y, max.z) - S_vector(max.x, min.y, min.z), nf);
        if (k3 + m3 > 0.0f)
            mask |= 0x80;
        if (!(mask & AABOX_FACE_MAX_X)) {
            facing = normal.Dot(p.dir);
            if (fabs(facing) >= MRG_ZERO) {
                float pd = -normal.Dot(max - normal * p.radius);
                fraction = (pd + normal.Dot(p.from)) * (-1.0f / facing);
                pos = p.from + p.dir * fraction;
                if (fraction >= 0.0f) {
                    from = pos - p.from;
                    float sq = from.FaceDistanceSq();
                    if (sq < p.dist_sq) {
                        p.dist_sq = sq;
                        p.pos = pos;
                        p.normal = normal;
                        return true;
                    }
                }
            }
        }
    }
    if (p.dir_n.y >= 0.0f) {
        if (mask & AABOX_SHARED_MIN_Y) {
            FaceAxis(to, 0.0f, 1.0f, 0.0f);
            normal = to;
            S_vector nf;
            float d = (p.from - min).Dot(normal);
            if (d <= 0.0f && d > -p.radius) {
                nf = normal.Cross(p.from);
                float n0 = normal.Dot(S_vector(min.x, min.y, min.z).Cross(S_vector(max.x, min.y, min.z)));
                float s0 = n0 + (BoxDotXZY(S_vector(min.x, min.y, min.z) - S_vector(max.x, min.y, min.z), nf));
                float n1 = normal.Dot(S_vector(max.x, min.y, min.z).Cross(S_vector(max.x, min.y, max.z)));
                float s1 = n1 + (BoxDotXZY(S_vector(max.x, min.y, min.z) - S_vector(max.x, min.y, max.z), nf));
                float n2 = normal.Dot(S_vector(max.x, min.y, max.z).Cross(S_vector(min.x, min.y, max.z)));
                float s2 = n2 + (BoxDotXZY(S_vector(max.x, min.y, max.z) - S_vector(min.x, min.y, max.z), nf));
                float n3 = normal.Dot(S_vector(min.x, min.y, max.z).Cross(S_vector(min.x, min.y, min.z)));
                float s3 = n3 + (BoxDotXZY(S_vector(min.x, min.y, max.z) - S_vector(min.x, min.y, min.z), nf));
                if (s0 <= 0.0f && s1 <= 0.0f && s2 <= 0.0f && s3 <= 0.0f) {
                    p.dist_sq = 0.0f;
                    p.pos = p.from + normal * (-d - p.radius);
                    p.normal = normal;
                    return true;
                }
            }
            nf = p.dir.Cross(p.from + normal * p.radius);
            float k0 = BoxDotZYX(S_vector(min.x, min.y, min.z).Cross(S_vector(max.x, min.y, min.z)), p.dir);
            float m0 = BoxDotXZY(S_vector(min.x, min.y, min.z) - S_vector(max.x, min.y, min.z), nf);
            if (k0 + m0 > 0.0f)
                mask |= 0x1000;
            float k1 = BoxDotZYX(S_vector(max.x, min.y, min.z).Cross(S_vector(max.x, min.y, max.z)), p.dir);
            float m1 = BoxDotXZY(S_vector(max.x, min.y, min.z) - S_vector(max.x, min.y, max.z), nf);
            if (k1 + m1 > 0.0f)
                mask |= 0x2000;
            float k2 = BoxDotZYX(S_vector(max.x, min.y, max.z).Cross(S_vector(min.x, min.y, max.z)), p.dir);
            float m2 = BoxDotXZY(S_vector(max.x, min.y, max.z) - S_vector(min.x, min.y, max.z), nf);
            if (k2 + m2 > 0.0f)
                mask |= 0x4000;
            float k3 = BoxDotZYX(S_vector(min.x, min.y, max.z).Cross(S_vector(min.x, min.y, min.z)), p.dir);
            float m3 = BoxDotXYZ(S_vector(min.x, min.y, max.z) - S_vector(min.x, min.y, min.z), nf);
            if (k3 + m3 > 0.0f)
                mask |= 0x8000;
            if (!(mask & AABOX_FACE_MIN_Y)) {
                if (p.dir.y >= MRG_ZERO) {
                    fraction = (p.from.y + (p.radius - min.y)) * (-1.0f / p.dir.y);
                    if (fraction >= 0.0f) {
                        pos = p.from + p.dir * fraction;
                        from = pos - p.from;
                        float sq = from.FaceDistanceSq();
                        if (sq < p.dist_sq) {
                            p.dist_sq = sq;
                            p.pos = pos;
                            p.normal = normal;
                            return true;
                        }
                    }
                }
            }
        }
    } else {
        if (mask & AABOX_SHARED_MAX_Y) {
            FaceAxis(to, 0.0f, -1.0f, 0.0f);
            normal = to;
            S_vector nf;
            float d = (p.from - max).Dot(normal);
            if (d <= 0.0f && d > -p.radius) {
                nf = normal.Cross(p.from);
                float n0 = normal.Dot(S_vector(min.x, max.y, min.z).Cross(S_vector(min.x, max.y, max.z)));
                float s0 = n0 + (BoxDotXZY(S_vector(min.x, max.y, min.z) - S_vector(min.x, max.y, max.z), nf));
                float n1 = normal.Dot(S_vector(min.x, max.y, max.z).Cross(S_vector(max.x, max.y, max.z)));
                float s1 = n1 + (BoxDotXYZ(S_vector(min.x, max.y, max.z) - S_vector(max.x, max.y, max.z), nf));
                float n2 = normal.Dot(S_vector(max.x, max.y, max.z).Cross(S_vector(max.x, max.y, min.z)));
                float s2 = n2 + (BoxDotXYZ(S_vector(max.x, max.y, max.z) - S_vector(max.x, max.y, min.z), nf));
                float n3 = normal.Dot(S_vector(max.x, max.y, min.z).Cross(S_vector(min.x, max.y, min.z)));
                float s3 = n3 + (BoxDotXYZ(S_vector(max.x, max.y, min.z) - S_vector(min.x, max.y, min.z), nf));
                if (s0 <= 0.0f && s1 <= 0.0f && s2 <= 0.0f && s3 <= 0.0f) {
                    p.dist_sq = 0.0f;
                    p.pos = p.from + normal * (-d - p.radius);
                    p.normal = normal;
                    return true;
                }
            }
            nf = p.dir.Cross(p.from + normal * p.radius);
            float k0 = BoxDotZYX(S_vector(min.x, max.y, min.z).Cross(S_vector(min.x, max.y, max.z)), p.dir);
            float m0 = BoxDotXYZ(S_vector(min.x, max.y, min.z) - S_vector(min.x, max.y, max.z), nf);
            if (k0 + m0 > 0.0f)
                mask |= 0x100;
            float k1 = BoxDotZYX(S_vector(min.x, max.y, max.z).Cross(S_vector(max.x, max.y, max.z)), p.dir);
            float m1 = BoxDotXYZ(S_vector(min.x, max.y, max.z) - S_vector(max.x, max.y, max.z), nf);
            if (k1 + m1 > 0.0f)
                mask |= 0x200;
            float k2 = BoxDotZYX(S_vector(max.x, max.y, max.z).Cross(S_vector(max.x, max.y, min.z)), p.dir);
            float m2 = BoxDotXYZ(S_vector(max.x, max.y, max.z) - S_vector(max.x, max.y, min.z), nf);
            if (k2 + m2 > 0.0f)
                mask |= 0x400;
            float k3 = BoxDotZYX(S_vector(max.x, max.y, min.z).Cross(S_vector(min.x, max.y, min.z)), p.dir);
            float m3 = BoxDotXYZ(S_vector(max.x, max.y, min.z) - S_vector(min.x, max.y, min.z), nf);
            if (k3 + m3 > 0.0f)
                mask |= 0x800;
            if (!(mask & AABOX_FACE_MAX_Y)) {
                facing = normal.Dot(p.dir);
                if (fabs(facing) >= MRG_ZERO) {
                    float pd = -normal.Dot(max - normal * p.radius);
                    fraction = (pd + normal.Dot(p.from)) * (-1.0f / facing);
                    pos = p.from + p.dir * fraction;
                    if (fraction >= 0.0f) {
                        from = pos - p.from;
                        float sq = from.FaceDistanceSq();
                        if (sq < p.dist_sq) {
                            p.dist_sq = sq;
                            p.pos = pos;
                            p.normal = normal;
                            return true;
                        }
                    }
                }
            }
        }
    }
    float side;
    if (p.dir_n.z >= 0.0f) {
        if (mask & AABOX_SHARED_MIN_Z) {
            FaceAxis(to, 0.0f, 0.0f, 1.0f);
            normal = to;
            S_vector nf;
            float d = (p.from - min).Dot(normal);
            if (d <= 0.0f && d > -p.radius) {
                nf = normal.Cross(p.from);
                float n0 = normal.Dot(S_vector(min.x, min.y, min.z).Cross(S_vector(min.x, max.y, min.z)));
                float s0 = n0 + (BoxDotXZY(S_vector(min.x, min.y, min.z) - S_vector(min.x, max.y, min.z), nf));
                float n1 = normal.Dot(S_vector(min.x, max.y, min.z).Cross(S_vector(max.x, max.y, min.z)));
                float s1 = n1 + (BoxDotXYZ(S_vector(min.x, max.y, min.z) - S_vector(max.x, max.y, min.z), nf));
                float n2 = normal.Dot(S_vector(max.x, max.y, min.z).Cross(S_vector(max.x, min.y, min.z)));
                float s2 = n2 + (BoxDotXYZ(S_vector(max.x, max.y, min.z) - S_vector(max.x, min.y, min.z), nf));
                float n3 = normal.Dot(S_vector(max.x, min.y, min.z).Cross(S_vector(min.x, min.y, min.z)));
                float s3 = n3 + (BoxDotXYZ(S_vector(max.x, min.y, min.z) - S_vector(min.x, min.y, min.z), nf));
                if (s0 <= 0.0f && s1 <= 0.0f && s2 <= 0.0f && s3 <= 0.0f) {
                    p.dist_sq = 0.0f;
                    p.pos = p.from + normal * (-d - p.radius);
                    p.normal = normal;
                    return true;
                }
            }
            to = p.dir.Cross(p.from + normal * p.radius);
            float k0 = BoxDotZYX(S_vector(min.x, min.y, min.z).Cross(S_vector(min.x, max.y, min.z)), p.dir);
            float m0 = BoxDotXZY(S_vector(min.x, min.y, min.z) - S_vector(min.x, max.y, min.z), to);
            if (k0 + m0 > 0.0f)
                mask |= 0x10000;
            float k1 = BoxDotZYX(S_vector(min.x, max.y, min.z).Cross(S_vector(max.x, max.y, min.z)), p.dir);
            float m1 = BoxDotXZY(S_vector(min.x, max.y, min.z) - S_vector(max.x, max.y, min.z), to);
            if (k1 + m1 > 0.0f)
                mask |= 0x20000;
            float k2 = p.dir.Dot(S_vector(max.x, max.y, min.z).Cross(S_vector(max.x, min.y, min.z)));
            float m2 = (S_vector(max.x, max.y, min.z) - S_vector(max.x, min.y, min.z)).Dot(to);
            if (k2 + m2 > 0.0f)
                mask |= 0x40000;
            side = p.dir.Dot(S_vector(max.x, min.y, min.z).Cross(S_vector(min.x, min.y, min.z)));
            float m3 = (S_vector(max.x, min.y, min.z) - S_vector(min.x, min.y, min.z)).Dot(to);
            if (side + m3 > 0.0f)
                mask |= 0x80000;
            if (!(mask & AABOX_FACE_MIN_Z)) {
                facing = normal.Dot(p.dir);
                if (fabs(facing) >= MRG_ZERO) {
                    float pd = -normal.Dot(min - normal * p.radius);
                    fraction = (pd + normal.Dot(p.from)) * (-1.0f / facing);
                    to = p.from + p.dir * fraction;
                    if (fraction >= 0.0f) {
                        from = to - p.from;
                        float sq = from.Dot(from);
                        if (sq < p.dist_sq) {
                            p.dist_sq = sq;
                            p.pos = to;
                            p.normal = normal;
                            return true;
                        }
                    }
                }
            }
        }
    } else {
        if (mask & AABOX_SHARED_MAX_Z) {
            normal = S_vector(0.0f, 0.0f, -1.0f);
            S_vector nf;
            float d = (p.from - max).Dot(normal);
            if (d <= 0.0f && d > -p.radius) {
                nf = normal.Cross(p.from);
                side = normal.Dot(S_vector(min.x, min.y, max.z).Cross(S_vector(max.x, min.y, max.z)));
                float s0 = side + ((S_vector(min.x, min.y, max.z) - S_vector(max.x, min.y, max.z)).Dot(nf));
                side = normal.Dot(S_vector(max.x, min.y, max.z).Cross(S_vector(max.x, max.y, max.z)));
                float s1 = side + ((S_vector(max.x, min.y, max.z) - S_vector(max.x, max.y, max.z)).Dot(nf));
                side = normal.Dot(S_vector(max.x, max.y, max.z).Cross(S_vector(min.x, max.y, max.z)));
                float s2 = side + ((S_vector(max.x, max.y, max.z) - S_vector(min.x, max.y, max.z)).Dot(nf));
                side = normal.Dot(S_vector(min.x, max.y, max.z).Cross(S_vector(min.x, min.y, max.z)));
                float s3 = side + ((S_vector(min.x, max.y, max.z) - S_vector(min.x, min.y, max.z)).Dot(nf));
                if (s0 <= 0.0f && s1 <= 0.0f && s2 <= 0.0f && s3 <= 0.0f) {
                    p.dist_sq = 0.0f;
                    p.pos = p.from + normal * (-d - p.radius);
                    p.normal = normal;
                    return true;
                }
            }
            nf = p.dir.Cross(p.from + normal * p.radius);
            side = p.dir.Dot(S_vector(min.x, min.y, max.z).Cross(S_vector(max.x, min.y, max.z)));
            float m0 = (S_vector(min.x, min.y, max.z) - S_vector(max.x, min.y, max.z)).Dot(nf);
            if (side + m0 > 0.0f)
                mask |= 0x100000;
            side = p.dir.Dot(S_vector(max.x, min.y, max.z).Cross(S_vector(max.x, max.y, max.z)));
            float m1 = (S_vector(max.x, min.y, max.z) - S_vector(max.x, max.y, max.z)).Dot(nf);
            if (side + m1 > 0.0f)
                mask |= 0x200000;
            side = p.dir.Dot(S_vector(max.x, max.y, max.z).Cross(S_vector(min.x, max.y, max.z)));
            float m2 = (S_vector(max.x, max.y, max.z) - S_vector(min.x, max.y, max.z)).Dot(nf);
            if (side + m2 > 0.0f)
                mask |= 0x400000;
            side = p.dir.Dot(S_vector(min.x, max.y, max.z).Cross(S_vector(min.x, min.y, max.z)));
            float m3 = (S_vector(min.x, max.y, max.z) - S_vector(min.x, min.y, max.z)).Dot(nf);
            if (side + m3 > 0.0f)
                mask |= 0x800000;
            if (!(mask & AABOX_FACE_MAX_Z)) {
                facing = normal.Dot(p.dir);
                if (fabs(facing) >= MRG_ZERO) {
                    float pd = -normal.Dot(max - normal * p.radius);
                    fraction = (pd + normal.Dot(p.from)) * (-1.0f / facing);
                    to = p.from + p.dir * fraction;
                    if (fraction >= 0.0f) {
                        from = to - p.from;
                        float sq = from.Dot(from);
                        if (sq < p.dist_sq) {
                            p.dist_sq = sq;
                            p.pos = to;
                            p.normal = normal;
                            return true;
                        }
                    }
                }
            }
        }
    }
    uint vertex = 0;
    if ((mask & AABOX_EDGE_000_001) &&
        SphereInEdge(min, S_vector(min.x, min.y, max.z), p, vertex, AABOX_CORNER_000, AABOX_CORNER_001))
        return true;
    if ((mask & AABOX_EDGE_000_010) &&
        SphereInEdge(min, S_vector(min.x, max.y, min.z), p, vertex, AABOX_CORNER_000, AABOX_CORNER_010))
        return true;
    if ((mask & AABOX_EDGE_000_100) &&
        SphereInEdge(min, S_vector(max.x, min.y, min.z), p, vertex, AABOX_CORNER_000, AABOX_CORNER_100))
        return true;
    if ((mask & AABOX_EDGE_100_110) && SphereInEdge(S_vector(max.x, min.y, min.z), S_vector(max.x, max.y, min.z), p,
        vertex, AABOX_CORNER_100, AABOX_CORNER_110))
        return true;
    if ((mask & AABOX_EDGE_100_101) && SphereInEdge(S_vector(max.x, min.y, min.z), S_vector(max.x, min.y, max.z), p,
        vertex, AABOX_CORNER_100, AABOX_CORNER_101))
        return true;
    if ((mask & AABOX_EDGE_001_101) && SphereInEdge(S_vector(min.x, min.y, max.z), S_vector(max.x, min.y, max.z), p,
        vertex, AABOX_CORNER_001, AABOX_CORNER_101))
        return true;
    if ((mask & AABOX_EDGE_001_011) && SphereInEdge(S_vector(min.x, min.y, max.z), S_vector(min.x, max.y, max.z), p,
        vertex, AABOX_CORNER_001, AABOX_CORNER_011))
        return true;
    if ((mask & AABOX_EDGE_101_111) && SphereInEdge(S_vector(max.x, min.y, max.z), S_vector(max.x, max.y, max.z), p,
        vertex, AABOX_CORNER_101, AABOX_CORNER_111))
        return true;
    if ((mask & AABOX_EDGE_010_110) && SphereInEdge(S_vector(min.x, max.y, min.z), S_vector(max.x, max.y, min.z), p,
        vertex, AABOX_CORNER_010, AABOX_CORNER_110))
        return true;
    if ((mask & AABOX_EDGE_110_111) && SphereInEdge(S_vector(max.x, max.y, min.z), S_vector(max.x, max.y, max.z), p,
        vertex, AABOX_CORNER_110, AABOX_CORNER_111))
        return true;
    if ((mask & AABOX_EDGE_111_011) && SphereInEdge(S_vector(max.x, max.y, max.z), S_vector(min.x, max.y, max.z), p,
        vertex, AABOX_CORNER_111, AABOX_CORNER_011))
        return true;
    if ((mask & AABOX_EDGE_011_010) && SphereInEdge(S_vector(min.x, max.y, max.z), S_vector(min.x, max.y, min.z), p,
        vertex, AABOX_CORNER_011, AABOX_CORNER_010))
        return true;
    if (!vertex)
        return false;
    return TestBoxCorner(min, max, p, vertex);
}

// The downward sweep uses dir.Cross(point). Saving Y and Z orders the two products
// with point.x as in VC6 at 0x5d2915 and 0x5d2930.
static inline S_vector SweepCross(const S_vector &dir, const S_vector &point)
{
    float dy = dir.y;
    float dz = dir.z;
    return S_vector(dir.y * point.z - dir.z * point.y, dz * point.x - dir.x * point.z,
        dir.x * point.y - dy * point.x);
}

// A volume that isn't a face, by its type (the cell's entries' type byte, as LineInNonface tells them apart), and where
// the sphere moving along p's move hits it nearer than p's hit, the square of the distance along the move, the place,
// the normal and the volume into p:
// - an upright cylinder (no ends, its axis at x, z) by the move's horizontal part, the normal from the hit to the axis
//   (the line test's arithmetic, with the radii added);
// - an oriented box, a rectangle at y = 0 in its own space, the move moved into it by the inverse matrix and the hit
//   turned back out by the matrix. Nothing where the move's bounds, widened by the radius, miss its bounds (the test
//   SphereInAABox begins with). A move upward meets the rectangle's underside, a move downward its top: where the
//   sphere already overlaps the plane over the rectangle, it is pushed back out (dist_sq 0); otherwise the edges the
//   move passes outside of are marked (upward from where the sphere's top meets the plane, downward from the move's
//   sides against each edge, PS2's the same), and with none marked the sphere's hit on the plane is taken. A
//   horizontal move within the radius of the plane marks edges by its direction alone (the bits there look turned by
//   a quarter against the edges they name; PS2's the same). Then the marked edges by SphereInEdge, and a corner one of
//   them names as a point;
// - a sphere, the normal from the hit to its center;
// - an axis-aligned box by SphereInAABox;
// - the box with an oriented box in it, that box by SphereInAABox in its own space.
// The normals point into the volume (the cylinder's, the sphere's and a corner's not normalized). Where the sphere
// starts inside a cylinder or a sphere, the hit lies behind from (t down to -radius), dist_sq still t's square.
// As the original: the corners are fresh temporaries at each use (PS2 constructs them anew too), the face tests' sums
// keep their two dot products apart (parenthesized), the downward move's contact point, its sides' product and its hit
// are declared and then assigned (the original's frame has their slots among the out-of-line constructors'
// temporaries), and the corner test is a block of its own (its vector shares the spilled temporaries' slot).
// VC6 calls the vector constructor for the last three corners, starting at 0x5d32b1. Resume inlining for the
// extended box's direction.
// FUNCTION: GAME 0x5d15a0
bool g_collision::SphereInNonface(g_volume_triface *vol, tCSphereParam &p)
{
    switch (vol->flags & VOLF_TYPE)
    {
    case VOLTYPE_CYLINDER:
    {
        g_volume_cylinder *cyl = (g_volume_cylinder *)vol;
        S_vector c(cyl->x, 0.0f, cyl->z);
        S_vector a(c.x - p.from.x, 0.0f, c.z - p.from.z);
        S_vector d = p.dir_n;
        d.y = 0.0f;
        float len = d.Magnitude();
        if (fabs(len) < MRG_ZERO)
            return false;
        float inv = 1.0f / len;
        d *= inv;
        float projection = a.Dot(d);
        if (projection <= 0.0f)
            return false;
        float r = cyl->radius + p.radius;
        float disc = r * r - (a.Dot(a) - projection * projection);
        if (disc <= 0.0f)
            return false;
        float t = projection - sqrt(disc);
        t *= inv;
        if (t < -p.radius)
            return false;
        if (t >= 0.0f && t * t >= p.dist_sq)
            return false;
        p.pos = p.from + p.dir_n * t;
        p.normal = S_vector(cyl->x, 0.0f, cyl->z) - p.pos;
        p.normal.y = 0.0f;
        p.dist_sq = t * t;
        p.hit = (g_collision_header *)vol;
        return true;
    }
    case VOLTYPE_OBB:
    {
        g_volume_obb *obb = (g_volume_obb *)vol;
        tCSphereParam sp = p;
        sp.from *= obb->inv_matrix;
        sp.to *= obb->inv_matrix;
        sp.dir = sp.to - sp.from;
        S_vector bmin = obb->extents.min;
        S_vector bmax = obb->extents.max;
        // Match the point where VC6 starts calling the vector constructor out of line.
        VC6_INLINE_BUDGET(24, S_vector());
        S_vector to = sp.from + sp.dir;
        S_vector from = sp.from;
        // Keep the two radius vectors separate for the lower and upper bounds in VC6.
        S_vector lower_margin(p.radius, p.radius, p.radius);
        S_vector lo = bmin - lower_margin;
        S_vector upper_margin(p.radius, p.radius, p.radius);
        S_vector hi = bmax + upper_margin;
        if (to.x > from.x) {
            if (to.x < lo.x || from.x > hi.x)
                return false;
        } else {
            if (from.x < lo.x || to.x > hi.x)
                return false;
        }
        if (to.z > from.z) {
            if (to.z < lo.z || from.z > hi.z)
                return false;
        } else {
            if (from.z < lo.z || to.z > hi.z)
                return false;
        }
        if (to.y > from.y) {
            if (to.y < lo.y || from.y > hi.y)
                return false;
        } else {
            if (from.y < lo.y || to.y > hi.y)
                return false;
        }
        uint vertex = 0;
        uint flags = 0;
        sp.dir_n = sp.dir;
        sp.dir_n.Normalize();
        if (fabs(sp.dir.y) < MRG_ZERO) {
            if (fabs(sp.from.y) < sp.radius) {
                if (sp.dir.x > 0.0f)
                    flags |= OBB_EDGE_MIN_Z;
                if (sp.dir.z < 0.0f)
                    flags |= OBB_EDGE_MAX_X;
                if (sp.dir.x < 0.0f)
                    flags |= OBB_EDGE_MAX_Z;
                if (sp.dir.z > 0.0f)
                    flags |= OBB_EDGE_MIN_X;
            }
        } else if (sp.dir_n.y >= 0.0f) {
            S_vector n(0.0f, 1.0f, 0.0f);
            float dist = (sp.from - S_vector(bmin.x, 0.0f, bmin.z)).Dot(n);
            if (dist <= 0.0f && dist > -sp.radius) {
                S_vector nxp = n.Cross(sp.from);
                float d0 = (n.Dot(S_vector(bmin.x, 0.0f, bmin.z).Cross(
                    S_vector(bmax.x, 0.0f, bmin.z)))) +
                    ((S_vector(bmin.x, 0.0f, bmin.z) - S_vector(bmax.x, 0.0f, bmin.z)).Dot(nxp));
                float d1 = (n.Dot(S_vector(bmax.x, 0.0f, bmin.z).Cross(
                    S_vector(bmax.x, 0.0f, bmax.z)))) +
                    ((S_vector(bmax.x, 0.0f, bmin.z) - S_vector(bmax.x, 0.0f, bmax.z)).Dot(nxp));
                float d2 = (n.Dot(S_vector(bmax.x, 0.0f, bmax.z).Cross(
                    S_vector(bmin.x, 0.0f, bmax.z)))) +
                    ((S_vector(bmax.x, 0.0f, bmax.z) - S_vector(bmin.x, 0.0f, bmax.z)).Dot(nxp));
                float d3 = (n.Dot(S_vector(bmin.x, 0.0f, bmax.z).Cross(
                    S_vector(bmin.x, 0.0f, bmin.z)))) +
                    ((S_vector(bmin.x, 0.0f, bmax.z) - S_vector(bmin.x, 0.0f, bmin.z)).Dot(nxp));
                if (d0 <= 0.0f && d1 <= 0.0f && d2 <= 0.0f && d3 <= 0.0f) {
                    p.dist_sq = 0.0f;
                    p.pos = sp.from + n * (-dist - sp.radius);
                    p.pos *= obb->matrix;
                    p.normal = n.RotateByMatrix(obb->matrix);
                    p.hit = (g_collision_header *)vol;
                    return true;
                }
            }
            S_vector q = sp.from + n * sp.radius;
            // At 0x5d21c7 and 0x5d21d8 the reciprocal is multiplied by the height before either direction.
            const float &height = q.y;
            // Reuse the local start point for the projection onto the rectangle.
            from.x = q.x - sp.dir_n.x * height / sp.dir_n.y;
            from.z = q.z - sp.dir_n.z * height / sp.dir_n.y;
            if (from.x < bmin.x)
                flags |= OBB_EDGE_MIN_X;
            if (from.x > bmax.x)
                flags |= OBB_EDGE_MAX_X;
            if (from.z < bmin.z)
                flags |= OBB_EDGE_MIN_Z;
            if (from.z > bmax.z)
                flags |= OBB_EDGE_MAX_Z;
            if (!(flags & OBB_EDGES)) {
                float t = (sp.from.y + sp.radius) * (-1.0f / sp.dir.y);
                if (t >= 0.0f) {
                    S_vector hit = sp.from + sp.dir * t;
                    float sq = (hit - sp.from).Magnitude2();
                    if (sq < sp.dist_sq) {
                        p.dist_sq = sq;
                        p.pos = hit;
                        p.pos *= obb->matrix;
                        p.normal = n.RotateByMatrix(obb->matrix);
                        p.hit = (g_collision_header *)vol;
                        return true;
                    }
                }
            }
        } else {
            S_vector n(0.0f, -1.0f, 0.0f);
            float dist = (sp.from - S_vector(bmin.x, 0.0f, bmin.z)).Dot(n);
            if (dist <= 0.0f && dist > -sp.radius) {
                S_vector nxp = n.Cross(sp.from);
                S_vector face = S_vector(bmin.x, 0.0f, bmin.z).Cross(
                    S_vector(bmin.x, 0.0f, bmax.z));
                float d0 = (n.x * face.x + n.y * face.y + n.z * face.z) +
                    ((S_vector(bmin.x, 0.0f, bmin.z) - S_vector(bmin.x, 0.0f, bmax.z)).Dot(nxp));
                float d1 = (n.Dot(S_vector(bmin.x, 0.0f, bmax.z).Cross(
                    S_vector(bmax.x, 0.0f, bmax.z)))) +
                    ((S_vector(bmin.x, 0.0f, bmax.z) - S_vector(bmax.x, 0.0f, bmax.z)).Dot(nxp));
                float d2 = (n.Dot(S_vector(bmax.x, 0.0f, bmax.z).Cross(
                    S_vector(bmax.x, 0.0f, bmin.z)))) +
                    ((S_vector(bmax.x, 0.0f, bmax.z) - S_vector(bmax.x, 0.0f, bmin.z)).Dot(nxp));
                float d3 = (n.Dot(S_vector(bmax.x, 0.0f, bmin.z).Cross(
                    S_vector(bmin.x, 0.0f, bmin.z)))) +
                    ((S_vector(bmax.x, 0.0f, bmin.z) - S_vector(bmin.x, 0.0f, bmin.z)).Dot(nxp));
                if (d0 <= 0.0f && d1 <= 0.0f && d2 <= 0.0f && d3 <= 0.0f) {
                    p.dist_sq = 0.0f;
                    p.pos = sp.from + n * (-dist - sp.radius);
                    p.pos *= obb->matrix;
                    p.normal = n.RotateByMatrix(obb->matrix);
                    p.hit = (g_collision_header *)vol;
                    return true;
                }
            }
            S_vector q, m, hit;
            q = sp.from + n * sp.radius;
            m = SweepCross(sp.dir, q);
            // All four edge weights accumulate in z, y, x order. The offsets accumulate in x, z, y order.
            if ((TriangleWeight(sp.dir, S_vector(bmin.x, 0.0f, bmin.z).Cross(
                    S_vector(bmin.x, 0.0f, bmax.z)))) +
                (ContactOffset(S_vector(bmin.x, 0.0f, bmin.z) - S_vector(bmin.x, 0.0f, bmax.z), m)) > 0.0f)
                flags |= OBB_EDGE_MIN_X;
            if ((TriangleWeight(sp.dir, S_vector(bmin.x, 0.0f, bmax.z).Cross(
                    S_vector(bmax.x, 0.0f, bmax.z)))) +
                (ContactOffset(S_vector(bmin.x, 0.0f, bmax.z) - S_vector(bmax.x, 0.0f, bmax.z), m)) > 0.0f)
                flags |= OBB_EDGE_MAX_Z;
            if ((TriangleWeight(sp.dir, S_vector(bmax.x, 0.0f, bmax.z).Cross(
                    S_vector(bmax.x, 0.0f, bmin.z)))) +
                (ContactOffset(S_vector(bmax.x, 0.0f, bmax.z) - S_vector(bmax.x, 0.0f, bmin.z), m)) > 0.0f)
                flags |= OBB_EDGE_MAX_X;
            if ((TriangleWeight(sp.dir, S_vector(bmax.x, 0.0f, bmin.z).Cross(
                    S_vector(bmin.x, 0.0f, bmin.z)))) +
                (m.Dot(S_vector(bmax.x, 0.0f, bmin.z) - S_vector(bmin.x, 0.0f, bmin.z))) > 0.0f)
                flags |= OBB_EDGE_MIN_Z;
            if (!(flags & OBB_EDGES)) {
                float t = sp.dir.Dot(n);
                if (fabs(t) >= MRG_ZERO) {
                    float d = -n.Dot(S_vector(bmax.x, 0.0f, bmax.z) - n * sp.radius);
                    t = -(n.Dot(sp.from) + d) / t;
                    hit = sp.from + sp.dir * t;
                    if (t >= 0.0f) {
                        float sq = (hit - sp.from).Magnitude2();
                        if (sq < sp.dist_sq) {
                            p.dist_sq = sq;
                            p.pos = hit;
                            p.pos *= obb->matrix;
                            p.normal = n.RotateByMatrix(obb->matrix);
                            p.hit = (g_collision_header *)vol;
                            return true;
                        }
                    }
                }
            }
        }
        if (flags & OBB_EDGE_MIN_Z && SphereInEdge(S_vector(bmin.x, 0.0f, bmin.z),
            S_vector(bmax.x, 0.0f, bmin.z), sp, vertex, OBB_CORNER_MIN_MIN, OBB_CORNER_MAX_MIN)) {
            p.pos = sp.pos;
            p.dist_sq = sp.dist_sq;
            p.pos *= obb->matrix;
            p.normal = sp.normal.RotateByMatrix(obb->matrix);
            p.hit = (g_collision_header *)vol;
            return true;
        }
        if (flags & OBB_EDGE_MAX_X && SphereInEdge(S_vector(bmax.x, 0.0f, bmin.z),
            S_vector(bmax.x, 0.0f, bmax.z), sp, vertex, OBB_CORNER_MAX_MIN, OBB_CORNER_MAX_MAX)) {
            p.pos = sp.pos;
            p.dist_sq = sp.dist_sq;
            p.pos *= obb->matrix;
            p.normal = sp.normal.RotateByMatrix(obb->matrix);
            p.hit = (g_collision_header *)vol;
            return true;
        }
        if (flags & OBB_EDGE_MAX_Z && SphereInEdge(S_vector(bmax.x, 0.0f, bmax.z),
            S_vector(bmin.x, 0.0f, bmax.z), sp, vertex, OBB_CORNER_MAX_MAX, OBB_CORNER_MIN_MAX)) {
            p.pos = sp.pos;
            p.dist_sq = sp.dist_sq;
            p.pos *= obb->matrix;
            p.normal = sp.normal.RotateByMatrix(obb->matrix);
            p.hit = (g_collision_header *)vol;
            return true;
        }
        if (flags & OBB_EDGE_MIN_X && SphereInEdge(S_vector(bmin.x, 0.0f, bmax.z),
            S_vector(bmin.x, 0.0f, bmin.z), sp, vertex, OBB_CORNER_MIN_MAX, OBB_CORNER_MIN_MIN)) {
            p.pos = sp.pos;
            p.dist_sq = sp.dist_sq;
            p.pos *= obb->matrix;
            p.normal = sp.normal.RotateByMatrix(obb->matrix);
            p.hit = (g_collision_header *)vol;
            return true;
        }
        if (vertex) {
            S_vector corner;
            switch (vertex)
            {
            case OBB_CORNER_MIN_MIN:
                corner = S_vector(bmin.x, 0.0f, bmin.z);
                break;
#pragma inline_depth(0)
            case OBB_CORNER_MAX_MIN:
                corner = S_vector(bmax.x, 0.0f, bmin.z);
                break;
            case OBB_CORNER_MAX_MAX:
                corner = S_vector(bmax.x, 0.0f, bmax.z);
                break;
            case OBB_CORNER_MIN_MAX:
                corner = S_vector(bmin.x, 0.0f, bmax.z);
                break;
            }
            S_vector d = corner - sp.from;
            float dot = d.Dot(sp.dir_n);
            if (dot <= 0.0f)
                return false;
            float disc = sp.radius * sp.radius - (d.Dot(d) - dot * dot);
            if (disc < 0.0f)
                return false;
            float t = dot - sqrt(disc);
            if (t * t >= sp.dist_sq)
                return false;
            p.pos = sp.from + sp.dir_n * t;
            p.dist_sq = t * t;
            p.normal = (corner - p.pos).RotateByMatrix(obb->matrix);
            p.pos *= obb->matrix;
            p.hit = (g_collision_header *)vol;
            return true;
        }
        return false;
    }
    case VOLTYPE_SPHERE:
    {
        g_volume_sphere *sph = (g_volume_sphere *)vol;
        S_vector a = sph->pos - p.from;
        float dot = a.Dot(p.dir_n);
        if (dot <= 0.0f)
            return false;
        float r = sph->radius + p.radius;
        float disc = r * r - (a.Dot(a) - dot * dot);
        if (disc < 0.0f)
            return false;
        float t = dot - sqrt(disc);
        if (t < -p.radius)
            return false;
        if (t >= 0.0f && t * t >= p.dist_sq)
            return false;
        p.pos = p.from + p.dir_n * t;
        p.normal = sph->pos - p.pos;
        p.dist_sq = t * t;
        p.hit = (g_collision_header *)vol;
        return true;
    }
    case VOLTYPE_AABB:
    {
        g_volume_aabb *box = (g_volume_aabb *)vol;
        if (SphereInAABox(box->bbox.min, box->bbox.max, p)) {
            p.hit = (g_collision_header *)vol;
            return true;
        }
        return false;
    }
    case VOLTYPE_XTOBB:
    {
        g_volume_xtobb *box = (g_volume_xtobb *)vol;
        tCSphereParam sp = p;
        sp.from *= box->inv_matrix;
        sp.to *= box->inv_matrix;
        sp.dir = sp.to - sp.from;
#pragma inline_depth()
        sp.dir_n = sp.dir;
        sp.dir_n.Normalize();
        if (SphereInAABox(box->extents.min, box->extents.max, sp)) {
            p.pos = sp.pos;
            p.pos *= box->matrix;
            p.dist_sq = sp.dist_sq;
            p.normal = sp.normal.RotateByMatrix(box->matrix);
            p.hit = (g_collision_header *)vol;
            return true;
        }
        return false;
    }
    }
    return false;
}

// A cell's volumes (PS2 name), as LineInTreeLevel: the nonfaces by SphereInNonface, the faces whose bounds overlap the
// move's by SphereInFace; the faces lie in x order (their first vertex's), so the walk ends at the first beyond the
// move. True where one was hit nearer than p's hit, which then goes into p.
// FUNCTION: GAME 0x5d3870
bool g_collision::SphereInTreeLevel(tCollTreeLevel *cell, tCSphereParam &p)
{
    bool hit = false;
    int i = cell->num_volumes;
    g_volume_triface **vols = cell->volumes;
    for (; i > 0; i--)
    {
        g_volume_triface *f = *vols++;
        if (f->flags & p.flags2)
            continue;
        if (f->flags & (VOLF_NONFACE | VOLF_DISABLED))
        {
            hit |= SphereInNonface(f, p);
            continue;
        }
        if (f->vertices[2]->x < p.min_x)
            continue;
        if (f->vertices[0]->x > p.max_x)
            break;
        float min_z = f->vertices[0]->z, max_z = min_z;
        float z = f->vertices[2]->z;
        if (z < min_z)
            min_z = z;
        else if (z > max_z)
            max_z = z;
        z = f->vertices[1]->z;
        if (z < min_z)
            min_z = z;
        else if (z > max_z)
            max_z = z;
        // The negated compares are the original's (x87 flag tests)
        if (!(min_z <= p.max_z))
            continue;
        if (!(max_z >= p.min_z))
            continue;
        int unused;
        hit |= SphereInFace(f, p, unused);
    }
    return hit;
}

// A sphere of that radius moved from from along dir against the level and the moving objects (PS2 name), as _TestLineV
// with the line: p filled in, the moving objects tested first (a hit there shortens the move to it), then the grid's
// cells under the move's bounds whose volumes reach above its lowest point. The collision hit, NULL for none; where
// it hit into pos, the surface's normal into normal, the square of the distance moved into lastSphereDistance.
// FUNCTION: GAME 0x5d39a0
int g_collision::_TestSphereB(const S_vector &from, const S_vector &dir, float radius, S_vector *pos,
    S_vector *normal, uint flags, uint flags2)
{
    if (!level)
        return 0;
    tCSphereParam p;
    p.hit = NULL;
    p.dir = dir;
    p.dir_n = dir;
    p.dir_n.Normalize();
    p.unknown_84 = false;
    p.from = from;
    p.to = from + dir;
    p.radius = radius;
    p.flags = flags;
    p.flags2 = flags2 | VOLF_DISABLED;
    p.min_x = Min(from.x, p.to.x) - radius;
    p.min_z = Min(from.z, p.to.z) - radius;
    p.max_x = radius + Max(from.x, p.to.x);
    p.max_z = radius + Max(from.z, p.to.z);
    bool hit = false;
    p.dist_sq = dir.Magnitude2();
    if (flags != COLF_ALL && dyn_grid)
    {
        if (SphereInDynamics(p))
        {
            // The move ends where it hit; the bounds are computed twice (PS2 does too). Through a reference: read
            // directly, the pos - from below squares its terms for the Normalize in another order.
            const S_vector &end = p.pos;
            p.min_x = Min(from.x, end.x) - radius;
            p.min_z = Min(from.z, end.z) - radius;
            p.max_x = radius + Max(from.x, end.x);
            p.max_z = radius + Max(from.z, end.z);
            p.dir = end - p.from;
            p.dir_n = p.dir;
            p.dir_n.Normalize();
            p.to = end;
            p.min_x = Min(from.x, p.to.x) - radius;
            p.min_z = Min(from.z, p.to.z) - radius;
            p.max_x = radius + Max(from.x, p.to.x);
            p.max_z = radius + Max(from.z, p.to.z);
            hit = true;
            p.dist_sq = p.dir.Magnitude2();
        }
    }
    if (flags2 != COLF_ALL)
    {
        float min_y = Min(from.y, p.to.y) - radius;
        p.side = S_vector(0.0f, 1.0f, 0.0f).Cross(p.dir_n);
        if (p.side.Magnitude2() < .001)
            p.side = S_vector(1.0f, 0.0f, 0.0f);
        p.side.Normalize();
        // The planes along the move through the sphere's two sides. The product twice, as PS2 computes it: VC6
        // shares it, its copies' homes are the products' `fst` slots, and the four vectors' temporaries share two
        // areas of the frame (a side_r local gets a frame larger by a vector and other x87 code).
        float d0 = -p.side.Dot(from + p.side * radius);
        float d1 = -p.side.Dot(from - p.side * radius);
        if (d0 > d1)
        {
            p.side_d_min = d1;
            p.side_d_max = d0;
        }
        else
        {
            p.side_d_min = d0;
            p.side_d_max = d1;
        }
        float f = 1.0f / level->cell_size_x;
        int x0 = (int)((p.min_x - level->min_x) * f);
        int x1 = (int)((p.max_x - level->min_x) * f + 1.0f);
        f = 1.0f / level->cell_size_z;
        int z0 = (int)((p.min_z - level->min_z) * f);
        int z1 = (int)((p.max_z - level->min_z) * f + 1.0f);
        if (x0 < 0)
            x0 = 0;
        if (z0 < 0)
            z0 = 0;
        if (x1 > level->width)
            x1 = level->width;
        if (z1 > level->height)
            z1 = level->height;
        for (int z = z0; z < z1; z++)
        {
            for (int x = x0; x < x1; x++)
            {
                tCollTreeLevel *cell = level->cells[x + z * level->width];
                if (cell->max_y >= min_y)
                    hit |= SphereInTreeLevel(cell, p);
                last_x = x;
                last_cell = cell;
                last_z = z;
            }
        }
    }
    if (!hit)
        return 0;
    lastSphereDistance = p.dist_sq;
    // Open: the original keeps the normal's x on the FPU stack through Normalize's reciprocal (fld st(0); fmulp st(2))
    p.normal.Normalize();
    if (pos)
        *pos = p.pos;
    if (!normal)
        return (int)p.hit;
    *normal = -p.normal;
    return (int)p.hit;
}

// A sphere slid along what it hits (PC only, the name is ours; TestSphereSlide's, for C_dyn_object::AI): from a
// hundredth above from, the move two hundredths lower, up to ten passes of _TestSphereB. Each hit moves the sphere to
// where it touched and turns the rest of the move along the plane it hit (to the move's end taken along the normal onto
// the plane, the end itself for a null normal), then shortens it to nineteen twentieths of the way to each earlier
// contact's plane it would cross; the plane, the touch point and the collision (where its flags have
// COLLHF_DYNAMIC, else NULL) go into contacts. The last collision hit, 0 for none; where the sphere ended up into
// pos, the last normal (up at first) into normal. The starting sums with constant vectors (VC6 folds the zeros away)
// and the plane's constructor use up the inline budget as in the original: the later constructors and the final sum
// stay out of line. hp.Dot(cp.normal) gives the loop's dot products the original's term order.
// FUNCTION: GAME 0x5d4570
int g_collision::_TestSphereSlide(const S_vector &from, const S_vector &dir, float radius, S_vector *pos,
    S_vector *normal, uint flags, uint flags2)
{
    S_vector n, hp, dst, f, d;
    int i = 10;   // i and ret are set before the vectors: the start's schedule and its one zero register
    int ret = 0;
    n = S_vector(0.0f, 1.0f, 0.0f);
    f = from + S_vector(0.0f, .01f, 0.0f);
    d = dir - S_vector(0.0f, .02f, 0.0f);
    num_contacts = 0;
    do
    {
        i--;
        int hit = _TestSphereB(f, d, radius, &hp, &n, flags, flags2);
        if (!hit)
            break;
        ret = hit;
        float dist = -n.Dot(hp);
        S_plane pl(n, dist);
        if (!pl.Intersection(f + d, n, dst))
            dst = f + d;
        f = hp;
        d = dst - hp;
        for (uint j = 0; j < num_contacts; j++)
        {
            const S_plane &cp = (const S_plane &)contacts[j].plane;
            float dd = cp.normal.Dot(d);
            if (fabs(dd) < MRG_ZERO)
                continue;
            float t = -(hp.Dot(cp.normal) + cp.d) / dd;
            if (t > 0.0f && t < 1.0f)
                d = d * t * .95f;
        }
        S_slide_contact *c = &contacts[num_contacts++];
        if (((g_collision_header *)hit)->flags & COLLHF_DYNAMIC)
            c->coll = (g_collision_header *)hit;
        else
            c->coll = NULL;
        (S_vector &)c->pos = hp;
        ((S_plane &)c->plane).d = dist;
        ((S_plane &)c->plane).normal = n;
    } while (i);
    *pos = f + d;
    if (normal)
        *normal = n;
    return ret;
}

// Where two curves of spheres come nearest in time: their segments walked together in time order, the earlier end
// first, each pair of segments moved as spheres of radius r0 and r1 by TestSphereSphere at the segments' speeds; the
// earliest time within both segments, FLT_MAX for none (or where either curve has fewer than two points). The walk
// stops at the first time that comes no earlier than the best one.
// FUNCTION: GAME 0x5d4a00
float g_collision::TestCurveCurve(const std::vector<gcol_CurveSphereStruct> *c0, float r0,
    const std::vector<gcol_CurveSphereStruct> *c1, float r1)
{
    float best = FLT_MAX;
    if (c0->size() < 2)
        return best;
    if (c1->size() < 2)
        return best;
    const gcol_CurveSphereStruct *a1 = c0->begin();
    const gcol_CurveSphereStruct *a = a1++;
    const gcol_CurveSphereStruct *b1 = c1->begin();
    const gcol_CurveSphereStruct *b = b1++;
    while (a1 < c0->end() && b1 < c1->end())
    {
        float f0 = 1.0f / (a1->t - a->t);
        float f1 = 1.0f / (b1->t - b->t);
        // Constructed and then scaled in place: as (a1->pos - a->pos) * f0, the differences take temporaries of their
        // own
        S_vector d0 = a1->pos - a->pos;
        d0 *= f0;
        S_vector d1 = b1->pos - b->pos;
        d1 *= f1;
        S_vector p0 = a->pos - d0 * a->t;
        S_vector p1 = b->pos - d1 * b->t;
        float t = TestSphereSphere(p0, d0, r0, p1, d1, r1);
        if (t >= a->t && t >= b->t)
        {
            if (t <= a1->t && t <= b1->t)
            {
                if (t < best)
                    best = t;
                else
                    break;
            }
            else if (t > best)
                break;
        }
        if (a1->t < b1->t)
            a = a1++;
        else
            b = b1++;
    }
    return best;
}

// The moved sphere against a vehicle's collisions, but those with one of the sphere's flags and the next test's
// owners: the spheres (0x42, 0x44) by where the sphere first touches them, a box (0x41) by SphereInAABox, an oriented
// box (0x40) the same in its own space (the move's ends moved into it by the inverse matrix, the hit turned back by the
// matrix), an upright cylinder (0x84) by its circle in x and z. True where one was hit nearer than p's hit, which then
// goes into p; a cylinder ends the test, true where it was hit nearer, false where it wasn't.
// FUNCTION: GAME 0x5d4c30
bool g_collision::SphereInVehicle(std::vector<tDynamicCollObject *> *colls, tCSphereParam &p)
{
    bool hit = false;
    for (uint i = 0; i < colls->size(); i++)
    {
        tDynamicCollObject *obj = (*colls)[i];
        if (obj->flags & p.flags)
            continue;
        bool owner = false;
        for (uint j = num_next_coll_owners; j--;)
        {
            if (obj == next_coll_owners[j])
            {
                owner = true;
                break;
            }
        }
        if (owner)
            continue;
        switch (obj->type & DYNCOLL_TYPE)
        {
        case DYNCOLL_SPHERE:
        {
            const I3D_bsphere &bs = DYNCOLL_BSPHERE(obj);
            S_vector d = bs.pos - p.from;
            float t = d.Dot(p.dir_n);
            float r = bs.radius + p.radius;
            float disc = r * r - (d.Magnitude2() - t * t);
            if (disc < 0.0f)
                continue;
            t -= sqrt(disc);
            if (t < -p.radius)
                continue;
            if (t * t >= p.dist_sq)
                continue;
            p.pos = p.from + p.dir_n * t;
            p.normal = bs.pos - p.pos;
            if (p.normal.y < 0.0f)
                p.normal.y = 0.0f;
            p.hit = (g_collision_header *)obj;
            p.dist_sq = t * t;
            hit = true;
            break;
        }
        case DYNCOLL_SPHERE_OUTSIDE:
        {
            const I3D_bsphere &bs = DYNCOLL_BSPHERE(obj);
            S_vector d = bs.pos - p.from;
            float t = d.Dot(p.dir_n);
            float r = bs.radius + p.radius;
            float disc = r * r - (d.Magnitude2() - t * t);
            if (disc < 0.0f)
                continue;
            t -= sqrt(disc);
            if (t < -p.radius)
                continue;
            if (t * t >= p.dist_sq)
                continue;
            hit = true;
            p.pos = p.from + p.dir_n * t;
            p.normal = bs.pos - p.pos;
            p.hit = (g_collision_header *)obj;
            p.dist_sq = t * t;
            break;
        }
        case DYNCOLL_AABB:
            if (SphereInAABox(obj->bbox.min, obj->bbox.max, p))
            {
                p.hit = (g_collision_header *)obj;
                hit = true;
            }
            break;
        case DYNCOLL_OBB:
        {
            tCSphereParam sp = p;
            sp.from *= *obj->inv_matrix;
            sp.to *= *obj->inv_matrix;
            sp.dir = sp.to - sp.from;
            sp.dir_n = sp.dir;
            sp.dir_n.Normalize();
            if (SphereInAABox(obj->bbox.min, obj->bbox.max, sp))
            {
                p.pos = sp.pos;
                p.pos *= *obj->matrix;
                p.dist_sq = sp.dist_sq;
                p.normal = sp.normal.RotateByMatrix(*obj->matrix);
                hit = true;
                p.hit = (g_collision_header *)obj;
            }
            break;
        }
        case DYNCOLL_CYLINDER:
        {
            // The cylinder's axis from the sphere's start and the move's direction in x and z. The difference through
            // operator-= (its y left dead): written member by member, VC6 sums the dot product and d's square z first
            // and takes n.z off the FPU stack in the dot, where the original sums them x first.
            S_vector d = DYNCOLL_BSPHERE(obj).pos;
            d -= p.from;
            d.y = 0.0f;
            S_vector n = p.dir_n;
            n.y = 0.0f;
            float len = n.Magnitude();
            if (fabs(len) < MRG_ZERO)
                return false;
            float inv = 1.0f / len;
            n *= inv;
            float b = d.Dot(n);
            float r = obj->cylinder_radius + p.radius;
            float disc = r * r - (d.Magnitude2() - b * b);
            if (disc <= 0.0f)
                return false;
            // Two statements: as (b - sqrt(disc)) * inv, VC6 keeps disc on the FPU stack instead of inv
            float t = b - sqrt(disc);
            t *= inv;
            if (t < -p.radius)
                return false;
            if (t * t >= p.dist_sq)
                return false;
            p.pos = p.from + p.dir_n * t;
            p.normal = DYNCOLL_BSPHERE(obj).pos - p.pos;
            p.hit = (g_collision_header *)obj;
            p.dist_sq = t * t;
            p.normal.y = 0.0f;
            return true;
        }
        }
    }
    return hit;
}

// A sphere of that radius moved from from along dir against the collisions of a vehicle a human is in, but those
// with one of flags (SphereInVehicle): the collision hit, NULL for none. On a hit lastSphereDistance gets the square of
// its distance along the move, the next test's callback is asked where the hit is a moving object, and its place goes
// into vehicle_hit_pos and pos and its normal, normalized and negated, into normal where they aren't NULL. PS2's adds a
// flag of its own to flags2.
// FUNCTION: GAME 0x5d5490
int g_collision::TestSphereInVehicle(std::vector<tDynamicCollObject *> *colls, const S_vector &from,
    const S_vector &dir, float radius, S_vector *pos, S_vector *normal, uint flags, uint flags2)
{
    tCSphereParam p;
    p.hit = NULL;
    p.dir = dir;
    p.dir_n = dir;
    p.dir_n.Normalize();
    p.from = from;
    p.to = from + dir;
    p.radius = radius;
    p.flags = flags;
    p.flags2 = flags2;
    p.dist_sq = dir.Magnitude2();
    if (!SphereInVehicle(colls, p))
        return 0;
    lastSphereDistance = p.dist_sq;
    p.normal.Normalize();
    if (next_coll_callback && p.hit && ((tDynamicCollObject *)p.hit)->type & DYNCOLL_DYNAMIC)
        next_coll_callback((tDynamicCollObject *)p.hit, &p);
    (S_vector &)vehicle_hit_pos = p.pos;
    if (pos)
        *pos = p.pos;
    if (normal)
        *normal = -p.normal;
    return (int)p.hit;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x5d58d0
// $E25

// SYNTHETIC: GAME 0x5d58f0
// $E24
