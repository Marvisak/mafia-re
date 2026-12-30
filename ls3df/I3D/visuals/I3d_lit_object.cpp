// The lit objects (PS2 I3d_lit_object.cpp), at 0x10021570-0x1002ade0 in the original: I3D_lit_object, the PC's
// functions first (constructor, destructor, SetActiveLevel, UpdateVertices and the rectangles' accessors), Construct
// with the header's zero vector's $E (0x10026900) after it, then the rest in PS2's order, and litLod's functions. Names
// are the PS2 build's unless noted.
// A lit object has six lightings of its mesh; the active one is rendered. Each has a litLod per level of the mesh:
// colors per vertex, or lightmaps, rectangles of texels packed into a texture (lightmap.cpp) that the lit vertices map
// into. Construct computes them from the scene's lights, Load reads them from a scene file.
//
// The includes: the buffer managers' headers first (I3D_frame::GetName's copy then comes after Load, as in the
// original), the frame's, the driver's and the render headers, IGraph.h and rw_data.h, then <vector> and <algorithm>
// (H&D Deluxe's engine files include both first, through their all.h) and I3D.h for the rest. The material's accessor
// (in its class, I3D.h having its header near the end) and the face group's and visual's (at I3D.h's end, behind
// every class) then lie beyond all the file's own code, as the original's (0x1002acc0-0x1002ad00, in that order).
// After Construct come I3DFloatAsInt (defined in front of the math header, I3d_common.h), S_vector2's Dot, the $E and
// the timeGetTime wrapper (I3d_common.h's, behind the math header), all called out of line at Construct's end.
// Not matching yet, beyond the functions' own notes: S_vector2::Magnitude's copy comes after the $E in ours, where the
// original has it before Dot's (see I3d_math.h). C_list<VERTEX_STRUCT>'s push_back and operator[] (0x1002ad50,
// 0x1002add0) follow the accessors.
// Patch 1.1's file (0x100210a0-0x1002a0d0) has 1.2's code; only the buffers' inline functions differ (VBManager.h,
// IBManager.h: the locks, Unlock, m_Free). Its copy of the material's alpha accessor (0x10029b00) comes right after
// litLod::Create, where 1.2's is with the face group's at the end, and its linker kept this file's copy of the grow
// size 2 list constructor (0x1002a020, IGraph.h).
#include "I3D/render/VBManager.h"
#include "I3D/render/IBManager.h"
#include "I3D/frames/I3d_frame.h"
#include "I3D/I3d_driver.h"
#include "I3D/render/render_state.h"
#include "I3D/render/render.h"
#include "I3D/mesh/lightmap.h"
#include "IGraph/IGraph.h"
#include "rw_data.h"
#include <vector>
#include <algorithm>
#include "I3D/I3D.h"

#include <string.h>
#include <mmsystem.h>

// IGraph.cpp's
extern D3DFORMAT m_TrueColorTexturePixelFormat;
extern bool m_DisableSleeping;

// FUNCTION: LS3DF 0x10021570
// FUNCTION: LS3DF11 0x100210a0
I3D_lit_object::I3D_lit_object()
{
    visual_type = I3D_VISUAL_LIT_OBJECT;
    active_level = 0;
    for (int i = 0; i < I3D_MAX_LIT_LEVELS; i++) {
        levels[i].constructed = false;
        levels[i].mode = LITMODE_LIGHTMAP;
        levels[i].resolution = 5.0f;
        levels[i].angle = 45.0f;
        memset(levels[i].lods, 0, sizeof(levels[i].lods));
    }
}

// FUNCTION: LS3DF 0x10021600
// FUNCTION: LS3DF11 0x10021130
I3D_lit_object::~I3D_lit_object()
{
    for (int i = 0; i < I3D_MAX_LIT_LEVELS; i++) {
        for (int j = 0; j < I3D_MAX_LODS; j++) {
            delete levels[i].lods[j];
            levels[i].lods[j] = NULL;
        }
    }
}

// Frees the vertex buffers of the active lighting's lods, which renders them again, and makes another one active
// FUNCTION: LS3DF 0x100216a0
// FUNCTION: LS3DF11 0x100211d0
void I3D_lit_object::SetActiveLevel(int index)
{
    S_lit_level &level = levels[active_level];
    for (int i = 0; i < I3D_MAX_LODS; i++) {
        if (level.lods[i]) {
            cVBMan.m_Free(level.lods[i]->vb);
            memset(&level.lods[i]->vb, 0, sizeof(level.lods[i]->vb));
            if (level.lods[i]->m_MemSize > 0) {
                cVBMan.m_Free(level.lods[i]->m_PosVB);
                memset(&level.lods[i]->m_PosVB, 0, sizeof(level.lods[i]->m_PosVB));
            }
            level.lods[i]->dirty = true;
            level.lods[i]->lights_changed = (uint)-1;
            level.lods[i]->light_key = (uint)-1;
        }
    }
    active_level = index;
}

// FUNCTION: LS3DF 0x10021740
// FUNCTION: LS3DF11 0x10021270
void I3D_lit_object::UpdateVertices()
{
    for (int i = 0; i < I3D_MAX_LIT_LEVELS; i++) {
        for (int j = 0; j < I3D_MAX_LODS; j++) {
            if (levels[i].lods[j]) {
                levels[i].lods[j]->dirty = true;
                levels[i].lods[j]->lights_changed = (uint)-1;
                levels[i].lods[j]->light_key = (uint)-1;
            }
        }
    }
}

// FUNCTION: LS3DF 0x10021790
// FUNCTION: LS3DF11 0x100212c0
void I3D_lit_object::UpdateVertices(int index)
{
    for (int i = 0; i < I3D_MAX_LIT_LEVELS; i++) {
        if (levels[i].lods[index]) {
            levels[i].lods[index]->dirty = true;
            levels[i].lods[index]->lights_changed = (uint)-1;
            levels[i].lods[index]->light_key = (uint)-1;
        }
    }
}

// FUNCTION: LS3DF 0x100217d0
// FUNCTION: LS3DF11 0x10021300
int I3D_lit_object::GetNumRectInfos(int lod_index, int index)
{
    S_lit_level &level = levels[index];
    if (!level.lods[lod_index])
        return 0;
    return level.lods[lod_index]->m_numRectangles;
}

// FUNCTION: LS3DF 0x10021800
// FUNCTION: LS3DF11 0x10021330
void *I3D_lit_object::GetRectInfos(int lod_index, int index)
{
    S_lit_level &level = levels[index];
    if (!level.lods[lod_index])
        return NULL;
    return level.lods[lod_index]->m_pRectangles;
}

// Copies the rectangles' texels into the lightmap's texture, after the caller changed them (GetRectInfos), resized
// where the texture has them smaller; true color lightmaps only
// FUNCTION: LS3DF 0x10021830
// FUNCTION: LS3DF11 0x10021360
void I3D_lit_object::UpdateLMFromRectInfos(int lod_index, int index)
{
    if (!renderState[RS_LMTRUECOLOR] || !m_TrueColorTexturePixelFormat) {
        dbgPrintf("I3D_lit_object::UpdateLMFromRectInfos() - WARNING!! 16bit realtime LM update isn't implemented "
            "yet ! Use TRUECOLOR LMaps.");
        return;
    }
    S_lit_level &level = levels[index];
    if (!level.lods[lod_index])
        return;
    LightMap *lm = level.lods[lod_index]->m_pLM;
    uint pitch;
    uchar *dst = (uchar *)lm->m_pTexture->Lock(NULL, pitch, 0);
    if (!dst)
        return;
    RECTANGLE_INFO *ri = level.lods[lod_index]->m_pRectangles;
    int num = level.lods[lod_index]->m_numRectangles;
    while (num--) {
        OFFSET_STRUCT off;
        uchar *p, *src, *resized;
        if (ri->u < LM_ROTATED_U) {
            off.rotated = false;
            float w = lm->m_pTexture->m_Width;
            off.x = (int)(w * ri->u);
        } else {
            off.rotated = true;
            float w = lm->m_pTexture->m_Width;
            off.x = (int)(w * (ri->u - LM_ROTATED_U));
        }
        off.y = (int)(lm->m_pTexture->m_Height * ri->v);
        p = dst;
        p += off.y * pitch;
        p += off.x * 4;
        if (ri->tex_sx == LM_SINGLE_COLOR_SIZE && ri->tex_sy == LM_SINGLE_COLOR_SIZE) {
            uint skip = pitch - ri->tex_sx * 4;
            uint c = (uint)ri->data;
            uchar r = (uchar)(c >> 16);
            uchar g = (uchar)(c >> 8);
            uchar b = (uchar)c;
            for (int j = LM_SINGLE_COLOR_SIZE; j--; ) {
                for (int k = LM_SINGLE_COLOR_SIZE; k--; ) {
                    *p = b;
                    p++;
                    *p = g;
                    p++;
                    *p = r;
                    p += 2;
                }
                p += skip;
            }
        } else {
            resized = NULL;
            if (ri->sx != ri->tex_sx || ri->sy != ri->tex_sy) {
                lm->m_Resize(ri, ri->tex_sx, ri->tex_sy, &resized);
                src = resized;
            } else
                src = ri->data;
            if (off.rotated) {
                for (int j = 0; j < ri->tex_sy; j++) {
                    uchar *q = p;
                    lm->m_FillLineRGB(&src, &q, ri->tex_sx, pitch);
                    p += 4;
                }
            } else {
                uint skip = pitch - ri->tex_sx * 4;
                for (int j = 0; j < ri->tex_sy; j++) {
                    lm->m_FillLineRGB(&src, &p, ri->tex_sx, 4);
                    p += skip;
                }
            }
            delete[] resized;
        }
        ri++;
    }
    lm->m_pTexture->Unlock();
    lm->m_pTexture->AddDirtyRect(NULL);
}

// Locks the lod's index buffer (PC; PS2's locks the lightmap's texture)
// FUNCTION: LS3DF 0x10021ad0
// FUNCTION: LS3DF11 0x10021600
uint I3D_lit_object::GetRectInfoFlags(int lod_index, int index, int flags)
{
    litLod *l = levels[index].lods[lod_index];
    if (!l)
        return -1;
    l->m_IB.buffer->Lock(l->m_IB.base, BUFFER_LOCK_FLAGS);
    return 0;
}

// T&l.cpp: a texel's or a vertex's lighting
void VertexLightingProcess(S_vector &out, S_vector pos, S_vector normal, I3D_material *mat, I3D_scene *scene,
    uint flags, bool *inside, I3D_frame *frm, int x);


// A level's vertex for the lighting, in world space (PS2 VERTEX_STRUCT, 0x2c bytes on PC; the member names are
// guesses)
struct VERTEX_STRUCT {
    S_vector pos;                       // 0x00
    S_vector2 uv;                       // 0x0c, in the texels of the rectangle being lit
    S_vector2 lit_uv;                   // 0x14, in its rectangle, from 0 to 1
    bool done;                          // 0x1c, lit_uv set and its lit vertex not added yet; colored (per vertex)
    ushort index;                       // 0x1e, the level's
    S_vector normal;                    // 0x20
};

// A level's face (PS2 FACE_STRUCT, 0x1c bytes on PC; the member names are guesses)
struct FACE_STRUCT {
    I3D_face_group *fg;                 // 0x00
    ushort fg_index;                    // 0x04
    ushort face_index;                  // 0x06, in the face group
    I3D_triface face;                   // 0x08
    bool free;                          // 0x0e, in no rectangle yet
    S_vector normal;                    // 0x10, in world space

    // Not f.free = true: see Construct
    void SetFree()
    {
        free = true;
    }
};

// A face in a rectangle (PS2 NEW_FACE_STRUCT; the member names are guesses)
struct NEW_FACE_STRUCT {
    ushort face;                        // in the face group
    ushort rect;
};

// A lit vertex: a vertex in a rectangle and its coordinates there (the names are guesses)
struct NEW_VERTEX_STRUCT {
    ushort vertex;                      // 0x00
    ushort rect;                        // 0x02
    float u, v;                         // 0x04
};

// How far a texel's point outside the faces is moved into the nearest one, from the nearest edge (Insanity3D's and
// H&D's, as the next three: their EDGE_OUT_DISTANCE is 3.1f, their MIN_PROGRESS_DELAY 300 and 100)
#define INSIDE_PUSH_RATIO .0075f
// How far outside a face's edge, in texels, a texel still takes its lighting from the face
#define EDGE_OUT_DISTANCE 2.1f
// The texels a rectangle is expanded by on each side
#define EXPAND_LUMEL_SIZE .5f
// How often the progress is reported, in ms
#define MIN_PROGRESS_DELAY 250

// PS2's T_swap<ushort> and T_swap<const S_vector2 *>
template<class T>
inline void T_swap(T &a, T &b)
{
    T t = a;
    a = b;
    b = t;
}

// The unit normal of the triangle u1, v1, w1, its edges scaled up for small faces. Construct's only: PS2 calls
// Normalize out of line just there, a call nested in an inline function, where it inlines Construct's other five.
// z = z is a stand-in: the original's optimizer met the normal's z before its y (it numbers a split vector's
// members where it first meets them, and the numbers order Normalize's sum of squares: y, z, x), which these
// stores alone give the other way round. It leaves no code. What the source had there isn't known.
inline void S_vector::GetUnitNormal(const S_vector &u1, const S_vector &v1, const S_vector &w1)
{
    S_vector u = (w1 - v1) * 10000.0f;
    S_vector v = (u1 - v1) * 10000.0f;
    z = z;
    x = u.y * v.z - u.z * v.y;
    y = u.z * v.x - u.x * v.z;
    z = u.x * v.y - u.y * v.x;
    Normalize();
}

// H&D Deluxe's
inline S_matrix S_matrix::operator~() const
{
    S_matrix rtn = *this;
    rtn.Invert();
    return rtn;
}

// Computes the active lighting: the lights of the object's sector and the scene's color on the faces, in lightmaps
// of resolution texels per unit, or per vertex (the lighting's mode). cb gets CBM_PROGRESS, its second parameter
// LOAD_PROGRESS_BEGIN, LOAD_PROGRESS_STEP with the progress, or one of Construct's own LOAD_PROGRESS_LM_*.
// For the lightmaps, each level's faces are grouped into rectangles: from a free face, every free face that shares an
// edge with one in the group and whose normal is within the lighting's angle of the first one's. The rectangle is the
// smallest one around the group's vertices projected onto the plane of their mean normal. Its texels are lit at the
// faces (or at the nearest one's nearest edge), the texels outside the faces filled from their neighbours, and the
// rectangle is blurred (I3D_LIGHT_BLUR) or becomes a single color.
// Its inlining is the original's: VC6 stops inlining once a function's own size plus what it has inlined passes
// 35000 (tools/inltrace.py), and both pass that between the last list destructor of the "!! GENERIC" return and
// the first one at the lightmaps' branch's end, so both call those destructors (the lists' members stay in memory
// all through) and every helper of the colors' branch but the forced FloatToInt. Size and C2's symbol numbers
// (tools/c2tuples.py: they order commutative operands) need about thirty-five locals more than the code shows.
// The original had isx, dx and dy (its code and frame show them); what the others were isn't known. unused1 to
// unused26 stand for them, each where its number has to be. They hold no values: a value in a named local costs
// the optimizer temporaries (one for an int, ten for a vector), and the count of those shows in the first
// reserve's copy (the offset's number against the array's), where such locals were 75 too many. unused26 is a
// test's bool for the expression temporaries a test holds. The named ones left (dsq, dist, out_edge, ok, hole,
// differs, no_face, rect_no, lit_count, first, num_rects) are guesses the same counts keep.
// FACE_STRUCT::SetFree and group_verts.used_size = 0 are for C2's symbols too: a member set through an inline
// function is a field the optimizer numbers, one the source names is the front end's, and the vertex list's two
// reloads after its reserve come in those numbers' order.
// The declarations nothing refers to (unreferenced1 to unreferenced18) stand for names the original declared
// before the function's first two messages. The front end numbers every name it declares; C2 frees the
// constants it won't keep in a register in the order of those numbers' low six bits (the messages' among them),
// the parameters' live ranges take the freed ids, and the level loop's last two instructions (the index's copy
// before the constant 4) follow from them. Behind <vector> and <algorithm> the first message's number has to be
// 12 to 16 higher than without them and the second's 7 to 10 more, in both engines; what was declared isn't known
// (the engine's member functions that the linker drops, declared since, took 20 of the 38 there were).
// FUNCTION: LS3DF 0x10021bb0
// FUNCTION: LS3DF11 0x10021650
LS3D_RESULT I3D_lit_object::Construct(I3D_scene *scene, S_vector &color, float resolution, uint flags,
    I3D_LOAD_CB_PROC *cb, void *context)
{
    int unreferenced1, unreferenced2, unreferenced3, unreferenced4, unreferenced5, unreferenced6, unreferenced7;
    int unreferenced8;
    Destruct(0);
    if (!mesh) {
        dbgPrintf("!! no mesh   I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
        return I3DERR_INVALIDPARAMS;
    }
    int unreferenced9, unreferenced10, unreferenced11, unreferenced12, unreferenced13, unreferenced14, unreferenced15;
    int unreferenced16, unreferenced17, unreferenced18;
    m_DisableSleeping = true;
    if (cb)
        cb(CBM_PROGRESS, I3DFloatAsInt(0.0f), LOAD_PROGRESS_BEGIN, context);
    S_lit_level &level = levels[active_level];
    level.resolution = resolution;
    I3D_frame *frm = m_pParent;
    while (frm->m_Type != FRAME_SECTOR)
        frm = frm->m_pParent;
    LightingSetSector((I3D_sector *)frm);
    int last_time = GetMSCount();
    float faces_done = 0.0f;
    float total = 0.0f;
    for (uint i = 0; i < GetMesh()->NumLODs(); i++)
        total += (uint)GetMesh()->levels[i]->NumFaces();
    float progress = 0.0f;
    uint count = (int)total;
    for (int lod_index = 0; lod_index < GetMesh()->NumLODs(); lod_index++) {
        I3D_mesh_level *ml = GetMesh()->levels[lod_index];
        litLod *l = level.lods[lod_index];
        if (!l) {
            l = new litLod;
            if (!l) {
                dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                return I3DERR_OUTOFMEM;
            }
        }
        if (level.mode & LITMODE_LIGHTMAP) {
            C_list<RECTANGLE_INFO> rects;
            C_list<NEW_FACE_STRUCT> lists[100];         // each face group's faces with their rectangles
            C_list<FACE_STRUCT> faces;
            C_list<VERTEX_STRUCT> verts;
            C_list<ushort> group_verts;
            C_list<NEW_VERTEX_STRUCT> lit_verts;
            S_matrix m = GetGeoMatrix();
            verts.reserve(ml->num_vertices);
            I3D_vertex *vtx = ml->LockVertices(I3DMESHLOCK_READONLY);
            for (uint i = 0; i < ml->num_vertices; i++) {
                VERTEX_STRUCT v;
                v.pos = vtx[i].pos * m;
                v.uv = S_vector2(0.0f, 0.0f);
                v.done = false;
                v.index = i;
                v.normal = vtx[i].normal.RotateByMatrix(m);
                v.normal.Normalize();
                verts.push_back(v);
            }
            ml->UnlockVertices();
            int unused1 = 0;
            faces.reserve(ml->NumFaces());
            I3D_face_group *fg = ml->fgroups;
            for (uint fg_index = 0; fg_index < ml->num_fgroups; fg_index++, fg = fg->GetNextFGroup()) {
                if (fg->GetMaterial() && fg->GetMaterial()->GetFlags() & MATF_TWO_SIDED)
                    dbgPrintf("I3D_lit_object::Construct() - WARNING!! Obj:%s has TWO_SIDED material. LightMap can not "
                        "be correct !!", GetName());
                for (uint j = 0; j < fg->GetNumFaces(); j++) {
                    FACE_STRUCT f;
                    f.SetFree();
                    f.face_index = j;
                    f.fg = fg;
                    f.fg_index = fg_index;
                    f.face = fg->GetFaces()[j];
                    S_vector p0 = verts[f.face[0]].pos;
                    S_vector p1 = verts[f.face[1]].pos;
                    S_vector p2 = verts[f.face[2]].pos;
                    f.normal.GetUnitNormal(p0, p1, p2);
                    if (f.normal.Magnitude2() < 1e-16f) {
                        dbgPrintf("I3D_lit_object::Construct() - Obj:%s => ZERO normal detected !", GetName());
                        f.normal = S_vector(0.0f, 0.0f, 1.0f);
                    }
                    faces.push_back(f);
                }
            }
            C_list<ushort> group;
            group.reserve(faces.size());
            for (;;) {
                S_vector normal;
                if (flags & I3D_LIGHT_ONE_RECT) {
                    // all the faces in one rectangle, lit along color
                    group.reset();
                    if (count > 0) {
                        normal = color;
                        for (int i = 0; i < faces.size(); i++) {
                            group.push_back(i);
                            faces[i].free = false;
                            if (cb) {
                                count--;
                                cb(CBM_PROGRESS, MAKELONG(count, 1), LOAD_PROGRESS_LM_GROUP, context);
                            }
                        }
                    }
                } else {
                    group.reset();
                    for (int i = 0; i < faces.size(); i++) {
                        if (faces[i].free) {
                            if (!group.size()) {
                                group.push_back(i);
                                normal = faces[i].normal;
                                faces[i].free = false;
                                if (cb) {
                                    count--;
                                    cb(CBM_PROGRESS, MAKELONG(count, 1), LOAD_PROGRESS_LM_GROUP, context);
                                }
                            } else {
                                for (int j = 0; j < group.size(); j++) {
                                    FACE_STRUCT f = faces[group[j]];
                                    uchar shared = 0;
                                    for (int a = 0; a < 3; a++) {
                                        for (int b = 0; b < 3; b++) {
                                            float dsq =
                                                (verts[f.face[a]].pos - verts[faces[i].face[b]].pos).Magnitude2();
                                            if (dsq <= 1e-6)
                                                shared++;
                                        }
                                    }
                                    if (shared > 1 && faces[group[0]].normal.AngleTo(faces[i].normal) <=
                                            level.angle * PI / 180.0) {
                                        group.push_back(i);
                                        normal += faces[i].normal;
                                        if (cb) {
                                            count--;
                                            cb(CBM_PROGRESS, MAKELONG(count, group.size()), LOAD_PROGRESS_LM_GROUP,
                                                context);
                                        }
                                        faces[i].free = false;
                                        i = 0;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                if (group.size()) {
                    normal.Normalize();
                    // the group's vertices
                    group_verts.used_size = 0;
                    int unused2 = 0;
                    group_verts.reserve(group.size() * 3);
                    for (int j = group.size(); j--; ) {
                        I3D_triface &fc = faces[group[j]].face;
                        for (int k = 0; k < 3; k++) {
                            if (!group_verts.exist(fc[k]))
                                group_verts.push_back(fc[k]);
                        }
                    }
                    // the smallest rectangle: each edge between two of the vertices projected onto the plane is tried
                    // as its side
                    S_plane plane;
                    plane.normal = normal;
                    float dist = normal.Dot(verts[group_verts[0]].pos);
                    plane.d = -dist;
                    float best = 1e16f;
                    S_matrix mat;
                    mat.Identity();
                    mat(2) = -normal;
                    I3D_bbox best_bb;
                    S_matrix best_mat;
                    for (int k = group_verts.size(); k--; ) {
                        if (cb) {
                            int done = group_verts.size() - k;
                            cb(CBM_PROGRESS, MAKELONG(group_verts.size(), done),
                                LOAD_PROGRESS_LM_RECTANGLE, context);
                        }
                        const S_vector &v0 = verts[group_verts[k]].pos;
                        S_vector p0 = v0 - normal * v0.DistanceToPlane(plane);
                        for (int n = k; n--; ) {
                            const S_vector &v1 = verts[group_verts[n]].pos;
                            int unused3 = 0;
                            S_vector dir = v1 - normal * (v1.Dot(normal) + plane.d) - p0;
                            int unused4 = 0;
                            if (IsMrgZeroLess(dir.Magnitude2()))
                                continue;
                            mat(0) = dir;
                            mat(0).Normalize();
                            mat(1) = mat(0).Cross(mat(2));
                            S_matrix inv = ~mat;
                            I3D_bbox bb;
                            int vn = group_verts.size() - 1;
                            bb.min = bb.max = verts[group_verts[vn]].pos * inv;
                            while (vn--) {
                                const S_vector &pv = verts[group_verts[vn]].pos;
                                S_vector v = pv * inv;
                                bb.Absorb(v);
                            }
                            float area = (bb.max.x - bb.min.x) * (bb.max.y - bb.min.y);
                            if (best > area) {
                                best = area;
                                best_bb = bb;
                                best_mat = mat;
                            }
                        }
                    }
                    // its texels, a border of half a texel around the vertices; lower levels have fewer of them
                    S_vector size = best_bb.max - best_bb.min;
                    S_matrix rm = best_mat;
                    float nx = max(LM_MIN_COMPUTE_SIZE, min(LM_MAX_COMPUTE_SIZE,
                        (int)((size.x * level.resolution + 1.0f) / (lod_index + 1))));
                    float ny = max(LM_MIN_COMPUTE_SIZE, min(LM_MAX_COMPUTE_SIZE,
                        (int)((size.y * level.resolution + 1.0f) / (lod_index + 1))));
                    float dx = (EXPAND_LUMEL_SIZE * (lod_index + 1)) / level.resolution;
                    dx *= 1.0f + ((size.x * level.resolution + 1.0f) / (lod_index + 1)) / nx;
                    float dy = (EXPAND_LUMEL_SIZE * (lod_index + 1)) / level.resolution;
                    dy *= 1.0f + ((size.y * level.resolution + 1.0f) / (lod_index + 1)) / ny;
                    best_bb.min.x -= dx;
                    best_bb.min.y -= dy;
                    best_bb.max.x += dx;
                    best_bb.max.y += dy;
                    S_vector corner = best_bb.min.RotateByMatrix(rm);
                    size = best_bb.max - best_bb.min;
                    S_matrix sm;
                    sm.Identity();
                    sm(0, 0) = size.x;
                    sm(1, 1) = size.y;
                    rm = sm.RotateByMatrix(rm);
                    rm(3) = corner;
                    rm.Invert();
                    RECTANGLE_INFO rect;
                    memset(&rect, 0, sizeof(rect));
                    int isx = (int)((size.x * level.resolution + 1.0f) / (lod_index + 1));
                    rect.tex_sx = max(LM_MIN_COMPUTE_SIZE, min(LM_MAX_COMPUTE_SIZE, isx));
                    int isy = (int)((size.y * level.resolution + 1.0f) / (lod_index + 1));
                    rect.tex_sy = max(LM_MIN_COMPUTE_SIZE, min(LM_MAX_COMPUTE_SIZE, isy));
                    // the faces' vertices in the rectangle
                    for (int j2 = 0; j2 < group.size(); j2++) {
                        for (int k = 3; k--; ) {
                            I3D_triface &fc = faces[group[j2]].face;
                            if (!verts[fc[k]].done) {
                                S_vector p = verts[fc[k]].pos * rm;
                                verts[fc[k]].lit_uv.x = p.x;
                                verts[fc[k]].lit_uv.y = p.y;
                                verts[fc[k]].done = true;
                            }
                        }
                    }
                    for (int vn = 0; vn < verts.size(); vn++) {
                        S_vector p = verts[vn].pos * rm;
                        int unused5 = 0;
                        verts[vn].uv.x = p.x * (rect.tex_sx - 1);
                        int unused6 = 0;
                        verts[vn].uv.y = p.y * (rect.tex_sy - 1);
                    }
                    rect.sx = rect.tex_sx;
                    rect.sy = rect.tex_sy;
                    int sy = rect.tex_sy;
                    int sx = rect.tex_sx;
                    int area = rect.tex_sx * rect.tex_sy;
                    uchar *data = new uchar[area * 3];
                    rect.data = data;
                    memset(data, 0xff, area * 3);
                    float aa = (float)renderState[RS_LM_AA_RATIO];
                    float offset = .5 / aa - .5;
                    float step = 1.0 / aa;
                    if (cb)
                        cb(CBM_PROGRESS, I3DFloatAsInt(progress), LOAD_PROGRESS_STEP, context);
                    float pct = 100.0f / total;
                    float share = group.size() * pct;
                    if (flags & I3D_LIGHT_TEST_PATTERN) {
                        // a test pattern: borders and a checkerboard
                        int odd = 0;
                        for (int y = 0; y < sy; y++) {
                            for (int x = 0; x < sx; x++) {
                                uchar r, g, b;
                                if (!x || x == sx - 1 || !y || y == sy - 1) {
                                    r = 0xff;
                                    g = 0;
                                    b = 0;
                                } else if (x == 1 || x == sx - 2 || y == 1 || y == sy - 2) {
                                    r = 0;
                                    g = 0xff;
                                    b = 0;
                                } else if (x == 2 || x == sx - 3 || y == 2 || y == sy - 3) {
                                    r = 0;
                                    g = 0;
                                    b = 0xff;
                                } else
                                    r = g = b = (x + odd) % 2 ? 0 : 0xff;
                                data[(y * sx + x) * 3] = r;
                                data[(y * sx + x) * 3 + 1] = g;
                                data[(y * sx + x) * 3 + 2] = b;
                            }
                            odd = !odd;
                        }
                        data[0] = 0xff;
                        data[1] = 0;
                        data[2] = 0xff;
                        data[3] = 0xff;
                        data[4] = 0;
                        data[5] = 0xff;
                        data[6] = 0xff;
                        data[7] = 0;
                        data[8] = 0xff;
                    } else {
                        S_vector2 pt(0.0f, 0.0f);
                        int y;
                        for (y = 0; y < sy; y++) {
                            for (int x = 0; x < sx; x++) {
                                S_vector col(0.0f, 0.0f, 0.0f);
                                int num = 0;
                                for (int ay = 0; ay < aa; ay++) {
                                    for (int ax = 0; ax < aa; ax++) {
                                        pt.x = x + offset + ax * step;
                                        pt.y = y + offset + ay * step;
                                        // the face the sample is in, else the one with the nearest edge
                                        int found = -1;
                                        int nearest = -1;
                                        int nearest_edge = 0;
                                        float nearest_dist = 1e16f;
                                        for (int j = group.size(); j--; ) {
                                            const I3D_triface &fc = faces[group[j]].face;
                                            const S_vector2 *t[3];
                                            t[0] = &verts[fc[0]].uv;
                                            t[1] = &verts[fc[1]].uv;
                                            t[2] = &verts[fc[2]].uv;
                                            bool inside = true;
                                            int edge = -1;
                                            float min_dist = 1e16f;
                                            float dist = 0.0f;
                                            int vi0 = 0;
                                            for (int e = 3; e--; ) {
                                                int vi1 = vi0;
                                                vi0 = e;
                                                const S_vector2 &p = *t[vi0];
                                                S_vector2 dir = *t[vi1] - p;
                                                float dd = pt.DistanceToLine(p, dir);
                                                bool out_edge = dd < .001f;
                                                if (out_edge) {
                                                    inside = false;
                                                    if (dd > -EDGE_OUT_DISTANCE) {
                                                        dd = -dd;
                                                        if (min_dist > dd) {
                                                            min_dist = dd;
                                                            edge = e;
                                                            dist += dd;
                                                        }
                                                    } else {
                                                        edge = -1;
                                                        break;
                                                    }
                                                }
                                            }
                                            if (inside) {
                                                found = j;
                                                break;
                                            }
                                            if (edge != -1 && nearest_dist > dist) {
                                                nearest_dist = dist;
                                                nearest_edge = edge;
                                                nearest = j;
                                            }
                                        }
                                        int face = found == -1 ? nearest : found;
                                        if (face == -1)
                                            continue;
                                        // the point in the face: through the line from a vertex through it
                                        I3D_triface tri = faces[group[face]].face;
                                        I3D_material *mat = faces[group[face]].fg->GetMaterial();
                                        const S_vector2 *t[3] = {
                                            &verts[tri[0]].uv, &verts[tri[1]].uv, &verts[tri[2]].uv,
                                        };
                                        S_vector2 edge_dir = *t[2] - *t[1];
                                        S_vector2 p_dir = pt - *t[0];
                                        float u, v;
                                        if (!LineLineIntersect(S_vector(t[0]->x, t[0]->y, 0.0f),
                                                S_vector(p_dir.x, p_dir.y, 0.0f), S_vector(t[1]->x, t[1]->y, 0.0f),
                                                S_vector(edge_dir.x, edge_dir.y, 0.0f), u, v) || fabs(u) < MRG_ZERO) {
                                            // another vertex first
                                            T_swap(t[0], t[1]);
                                            T_swap(t[0], t[2]);
                                            T_swap(tri[0], tri[1]);
                                            T_swap(tri[0], tri[2]);
                                            edge_dir = *t[2] - *t[1];
                                            p_dir = pt - *t[0];
                                            if (!LineLineIntersect(S_vector(t[0]->x, t[0]->y, 0.0f),
                                                    S_vector(p_dir.x, p_dir.y, 0.0f),
                                                    S_vector(t[1]->x, t[1]->y, 0.0f),
                                                    S_vector(edge_dir.x, edge_dir.y, 0.0f), u, v) ||
                                                    fabs(u) < MRG_ZERO) {
                                                T_swap(t[0], t[1]);
                                                T_swap(t[0], t[2]);
                                                T_swap(tri[0], tri[1]);
                                                T_swap(tri[0], tri[2]);
                                                edge_dir = *t[2] - *t[1];
                                                p_dir = pt - *t[0];
                                                if (!LineLineIntersect(S_vector(t[0]->x, t[0]->y, 0.0f),
                                                        S_vector(p_dir.x, p_dir.y, 0.0f),
                                                        S_vector(t[1]->x, t[1]->y, 0.0f),
                                                        S_vector(edge_dir.x, edge_dir.y, 0.0f), u, v) ||
                                                        IsAbsMrgZero(u))
                                                    continue;
                                            }
                                        }
                                        S_vector a = vtx[tri[0]].pos;
                                        S_vector b = vtx[tri[1]].pos;
                                        S_vector c = vtx[tri[2]].pos;
                                        int unused7 = 0;
                                        int unused8 = 0;
                                        int unused9 = 0;
                                        S_vector p = a + (b + (c - b) * v - a) / u;
                                        p *= m;
                                        S_vector na = vtx[tri[0]].normal;
                                        S_vector nb = vtx[tri[1]].normal;
                                        S_vector nc = vtx[tri[2]].normal;
                                        S_vector nq = nb * (1.0f - v) + nc * v;
                                        u = 1.0f / u;
                                        S_vector n = na * (1.0f - u) + nq * u;
                                        n = n.RotateByMatrix(m);
                                        n.Normalize();
                                        S_vector pos;
                                        if (found == -1) {
                                            // the nearest point of the edge, moved a little into the face
                                            I3D_triface tn = faces[group[nearest]].face;
                                            ushort ia = tn[nearest_edge];
                                            ushort ib = tn[(nearest_edge + 1) % 3];
                                            S_vector pa = vtx[ia].pos;
                                            S_vector pb = vtx[ib].pos;
                                            S_vector2 ta = verts[ia].uv;
                                            S_vector2 tb = verts[ib].uv;
                                            S_vector2 de = tb - ta;
                                            float sq = de.Dot(de);
                                            if (sq > MRG_ZERO) {
                                                float tt = de.Dot(pt - ta) / sq;
                                                tt = Max(INSIDE_PUSH_RATIO * 2.0f,
                                                    Min(1.0f - INSIDE_PUSH_RATIO * 2.0f, tt));
                                                int unused10 = 0;
                                                pos = pa + (pb - pa) * tt;
                                                pos *= m;
                                                S_vector fn;
                                                const I3D_vertex &v0 = vtx[tn[0]];
                                                const I3D_vertex &v1 = vtx[tn[1]];
                                                const I3D_vertex &v2 = vtx[tn[2]];
                                                fn.GetNormal(v0.pos, v1.pos, v2.pos);
                                                S_vector in;
                                                in.GetNormal(pa, pb, pa - fn);
                                                in = in.RotateByMatrix(m);
                                                float len = in.Magnitude();
                                                bool ok = len > MRG_ZERO;
                                                if (ok)
                                                    pos += in * INSIDE_PUSH_RATIO / len;
                                            } else
                                                pos = p;
                                        } else
                                            pos = p;
                                        S_vector out;
                                        bool outside = false;
                                        VertexLightingProcess(out, pos, n, mat, scene, flags, &outside, this,
                                            lod_index);
                                        if (!outside) {
                                            col += out;
                                            num++;
                                        }
                                    }
                                }
                                uchar r, g, b;
                                if (!num) {
                                    // no face here
                                    r = 0xff;
                                    g = 0;
                                    b = 0xff;
                                } else {
                                    // the samples' mean, the lighting's 0 to 2 as a byte
                                    r = FloatToInt(col.x * 127.5 / (float)num);
                                    g = FloatToInt(col.y * 127.5 / (float)num);
                                    b = FloatToInt(col.z * 127.5 / (float)num);
                                }
                                data[(y * sx + x) * 3] = r;
                                data[(y * sx + x) * 3 + 1] = g;
                                data[(y * sx + x) * 3 + 2] = b;
                                if (cb) {
                                    int time = GetMSCount();
                                    if (time - last_time >= MIN_PROGRESS_DELAY) {
                                        progress = (pct * faces_done + (float)(y * sx) / area * share) / 100.0;
                                        int unused11 = 0;
                                        cb(CBM_PROGRESS, I3DFloatAsInt(progress), LOAD_PROGRESS_STEP, context);
                                        last_time = time;
                                    }
                                }
                            }
                        }
                        // the texels outside the faces (magenta) get their neighbours' mean, again and again
                        ushort w = rect.tex_sx + 2;
                        ushort h = rect.tex_sy + 2;
                        int unused12 = 0;
                        uchar *tmp = new uchar[w * h * 3];
                        if (!tmp) {
                            delete l;
                            delete[] tmp;
                            dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                            ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                            return I3DERR_OUTOFMEM;
                        }
                        if (cb)
                            cb(CBM_PROGRESS, 0, LOAD_PROGRESS_LM_FILL, context);
                        uint filled;
                        do {
                            filled = 0;
                            int y;
                            for (y = 0; y < h; y++) {
                                for (int x = 0; x < w; x++) {
                                    uchar r, g, b;
                                    if (!x || x == sx + 1 || !y || y == sy + 1) {
                                        r = 0xff;
                                        g = 0;
                                        b = 0xff;
                                    } else {
                                        r = data[((y - 1) * sx + x - 1) * 3];
                                        g = data[((y - 1) * sx + x - 1) * 3 + 1];
                                        b = data[((y - 1) * sx + x - 1) * 3 + 2];
                                    }
                                    tmp[(y * w + x) * 3] = r;
                                    tmp[(y * w + x) * 3 + 1] = g;
                                    tmp[(y * w + x) * 3 + 2] = b;
                                }
                            }
                            for (y = 1; y < h - 1; y++) {
                                for (int x = 1; x < w - 1; x++) {
                                    uchar *t = &tmp[(y * w + x) * 3];
                                    bool hole = t[0] == 0xff && !t[1] && t[2] == 0xff;
                                    if (hole) {
                                        filled++;
                                        S_vector col(0.0f, 0.0f, 0.0f);
                                        float num = 0.0f;
                                        for (int dy = -1; dy < 2; dy++) {
                                            for (int dx = -1; dx < 2; dx++) {
                                                if (dy || dx) {
                                                    uchar *s = &tmp[((y + dy) * w + x + dx) * 3];
                                                    uchar r = s[0];
                                                    uchar g = s[1];
                                                    uchar b = s[2];
                                                    int unused13 = 0;
                                                    if (r != 0xff || g || b != 0xff) {
                                                        col.x += r;
                                                        col.y += g;
                                                        col.z += b;
                                                        num += 1.0f;
                                                    }
                                                }
                                            }
                                        }
                                        int unused14 = 0;
                                        if (num != 0.0f) {
                                            col /= num;
                                            data[((y - 1) * sx + x - 1) * 3] = (uchar)col.x;
                                            data[((y - 1) * sx + x - 1) * 3 + 1] = (uchar)col.y;
                                            data[((y - 1) * sx + x - 1) * 3 + 2] = (uchar)col.z;
                                        }
                                    }
                                }
                            }
                        } while (filled > 0 && filled != area);
                        // a rectangle of one color becomes that color
                        bool single = true;
                        uchar r0 = data[0];
                        uchar g0 = data[1];
                        uchar b0 = data[2];
                        uchar *p = data;
                        for (y = 0; y < sy; y++) {
                            for (int x = 0; x < sx; x++) {
                                bool differs = r0 != p[0] || g0 != p[1] || b0 != p[2];
                                if (differs) {
                                    single = false;
                                    y = sy;
                                    break;
                                }
                                p += 3;
                            }
                        }
                        if (single) {
                            rect.tex_sx = LM_SINGLE_COLOR_SIZE;
                            rect.sx = LM_SINGLE_COLOR_SIZE;
                            rect.tex_sy = LM_SINGLE_COLOR_SIZE;
                            rect.sy = LM_SINGLE_COLOR_SIZE;
                            rect.area = LM_SINGLE_COLOR_SIZE * LM_SINGLE_COLOR_SIZE;
                            delete[] data;
                            delete[] tmp;
                            // the color itself, opaque; black where no face reached a texel (all magenta)
                            bool no_face = r0 == 0xff && !g0 && b0 == 0xff;
                            if (no_face)
                                rect.data = (uchar *)0xff000000;
                            else
                                rect.data = (uchar *)(0xff000000 | r0 << 16 | g0 << 8 | b0);
                        } else {
                            if (flags & I3D_LIGHT_BLUR) {
                                // blurred, outside the faces too
                                static const float blur_mat[3][3] = {
                                    1.0f, 2.0f, 1.0f,
                                    2.0f, 4.0f, 2.0f,
                                    1.0f, 2.0f, 1.0f,
                                };
                                if (cb)
                                    cb(CBM_PROGRESS, 0, LOAD_PROGRESS_LM_BLUR, context);
                                for (y = 0; y < h; y++) {
                                    for (int x = 0; x < w; x++) {
                                        uchar r, g, b;
                                        if (!x || x == sx + 1 || !y || y == sy + 1) {
                                            r = 0xff;
                                            g = 0;
                                            b = 0xff;
                                        } else {
                                            r = data[((y - 1) * sx + x - 1) * 3];
                                            g = data[((y - 1) * sx + x - 1) * 3 + 1];
                                            b = data[((y - 1) * sx + x - 1) * 3 + 2];
                                        }
                                        tmp[(y * w + x) * 3] = r;
                                        tmp[(y * w + x) * 3 + 1] = g;
                                        tmp[(y * w + x) * 3 + 2] = b;
                                    }
                                }
                                for (y = 0; y < sy; y++) {
                                    for (int x = 0; x < sx; x++) {
                                        S_vector col(0.0f, 0.0f, 0.0f);
                                        ushort weight = 0;
                                        for (int dy = -1; dy < 2; dy++) {
                                            for (int dx = -1; dx < 2; dx++) {
                                                int unused15 = 0;
                                                uchar *s = &tmp[((y + 1 + dy) * w + x + 1 + dx) * 3];
                                                uchar r = *s++;
                                                uchar g = *s++;
                                                uchar b = *s;
                                                int unused16 = 0;
                                                if (r != 0xff || g || b != 0xff) {
                                                    float k = blur_mat[dy + 1][dx + 1];
                                                    col.x += r * k;
                                                    col.y += g * k;
                                                    col.z += b * k;
                                                    weight += k;
                                                }
                                            }
                                        }
                                        col /= weight;
                                        data[(y * sx + x) * 3] = min(0xff, (uchar)col.x);
                                        data[(y * sx + x) * 3 + 1] = min(0xff, (uchar)col.y);
                                        data[(y * sx + x) * 3 + 2] = min(0xff, (uchar)col.z);
                                    }
                                }
                            }
                            delete[] tmp;
                        }
                    }
                    rects.push_back(rect);
                    // the faces' rectangle, and their vertices' lit vertices in it
                    for (int jj = 0; jj < group.size(); jj++) {
                        NEW_FACE_STRUCT nf;
                        int unused17 = 0;
                        nf.face = faces[group[jj]].face_index;
                        int rect_no = rects.size() - 1;
                        nf.rect = rect_no;
                        int unused18 = 0;
                        lists[faces[group[jj]].fg_index].push_back(nf);
                        for (int k = 0; k < 3; k++) {
                            int unused19 = 0;
                            if (verts[faces[group[jj]].face[k]].done) {
                                NEW_VERTEX_STRUCT lv;
                                int unused20 = 0;
                                lv.vertex = verts[faces[group[jj]].face[k]].index;
                                lv.u = verts[faces[group[jj]].face[k]].lit_uv.x;
                                lv.v = verts[faces[group[jj]].face[k]].lit_uv.y;
                                lv.rect = rects.size() - 1;
                                lit_verts.push_back(lv);
                                verts[faces[group[jj]].face[k]].done = false;
                            }
                        }
                    }
                    faces_done += group.size();
                    continue;
                }
                // the lit vertices, each in the slot of its vertex where it is the first one's
                int unused21 = 0;
                l->m_pLitUV = new I3D_text_coor[lit_verts.size()];
                if (!l->m_pLitUV) {
                    delete l;
                    dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                    m_DisableSleeping = false;
                    ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                    return I3DERR_OUTOFMEM;
                }
                int lit_count = lit_verts.size();
                l->m_numLVertices = lit_count;
                int unused22 = 0;
                l->m_pVI = new VERTEX_INFO[lit_verts.size()];
                if (!l->m_pVI) {
                    delete l;
                    dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                    ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                    return I3DERR_OUTOFMEM;
                }
                int n;
                for (n = 0; n < l->m_numLVertices; n++)
                    l->m_pLitUV[n].u = -1.0f;
                int last = l->m_numLVertices - 1;
                for (n = 0; n < l->m_numLVertices; n++) {
                    ushort vi = lit_verts[n].vertex;
                    bool first = l->m_pLitUV[vi].u == -1.0;
                    if (first) {
                        l->m_pLitUV[vi].u = lit_verts[n].u;
                        l->m_pLitUV[vi].v = lit_verts[n].v;
                        l->m_pVI[vi].vertex = vi;
                        l->m_pVI[vi].rect = lit_verts[n].rect;
                    } else {
                        while (l->m_pLitUV[last].u != -1.0 && last >= 0)
                            last--;
                        l->m_pLitUV[last].u = lit_verts[n].u;
                        l->m_pLitUV[last].v = lit_verts[n].v;
                        l->m_pVI[last].vertex = vi;
                        l->m_pVI[last].rect = lit_verts[n].rect;
                        last--;
                    }
                }
                RECTANGLE_INFO *ri = new RECTANGLE_INFO[rects.size()];
                if (!ri) {
                    dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                    delete l;
                    m_DisableSleeping = false;
                    ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                    return I3DERR_OUTOFMEM;
                }
                int unused23 = 0;
                memset(ri, 0, rects.size() * sizeof(RECTANGLE_INFO));
                l->m_pRectangles = ri;
                int num_rects = rects.size();
                l->m_numRectangles = num_rects;
                for (n = 0; n < rects.size(); n++) {
                    int unused24 = 0;
                    ri->data = rects[n].data;
                    ri->sx = rects[n].sx;
                    ri->sy = rects[n].sy;
                    ri->tex_sx = rects[n].tex_sx;
                    ri->tex_sy = rects[n].tex_sy;
                    int unused25 = 0;
                    ri->area = ri->tex_sx * ri->tex_sy;
                    ri++;
                }
                if (!l->SetNumFGI(ml->num_fgroups)) {
                    dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                    delete l;
                    m_DisableSleeping = false;
                    ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                    return I3DERR_OUTOFMEM;
                }
                fg = ml->fgroups;
                for (int k = 0; k < ml->num_fgroups; k++, fg = fg->GetNextFGroup()) {
                    ushort *fg_rects = new ushort[fg->GetNumFaces()];
                    if (!fg_rects) {
                        dbgPrintf("!! out of memory   I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                        delete l;
                        m_DisableSleeping = false;
                        ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                        return I3DERR_OUTOFMEM;
                    }
                    for (uint j = 0; j < fg->GetNumFaces(); j++)
                        fg_rects[lists[k][j].face] = lists[k][j].rect;
                    l->AddFGindex(fg_rects, k);
                }
                bool unused26 = !flags;
                if (!l->postProcess(mesh->levels[lod_index], false)) {
                    delete l;
                    dbgPrintf("!! GENERIC  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                    m_DisableSleeping = false;
                    return I3DERR_GENERIC;
                }
                break;
            }
        } else {
            // colors per vertex
            l->m_numLVertices = ml->num_vertices;
            l->m_pColors = new uint[l->m_numLVertices];
            if (!l->m_pColors) {
                dbgPrintf("!! out of memory   I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                delete l;
                m_DisableSleeping = false;
                ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                return I3DERR_OUTOFMEM;
            }
            C_list<VERTEX_STRUCT> verts;
            S_matrix m = GetGeoMatrix();
            I3D_vertex *vtx = ml->LockVertices(I3DMESHLOCK_READONLY);
            for (uint i = 0; i < ml->num_vertices; i++) {
                VERTEX_STRUCT v;
                v.pos = vtx[i].pos * m;
                v.done = false;
                v.index = i;
                v.normal = vtx[i].normal.RotateByMatrix(m);
                v.normal.Normalize();
                verts.push_back(v);
            }
            ml->UnlockVertices();
            int num = 0;
            I3D_face_group *fg = ml->fgroups;
            for (uint fg_index = 0; fg_index < ml->num_fgroups; fg_index++) {
                uint alpha = 0xff000000;
                if (fg->GetMaterial())
                    alpha = FloatToInt(fg->GetMaterial()->GetAlpha() * 255.0f) << 24;
                for (uint j = 0; j < fg->GetNumFaces(); j++) {
                    num++;
                    for (int k = 3; k--; ) {
                        ushort &vi = fg->GetFaces()[j].vi[k];
                        if (!verts[vi].done) {
                            S_vector col;
                            VertexLightingProcess(col, verts[vi].pos, verts[vi].normal, fg->GetMaterial(), scene,
                                flags, NULL, this, lod_index);
                            l->m_pColors[vi] = FloatToInt(col.x * 127.5) << 16 | FloatToInt(col.y * 127.5) << 8 |
                                alpha | FloatToInt(col.z * 127.5);
                            verts[vi].done = true;
                        }
                        if (cb) {
                            int time = GetMSCount();
                            if (time - last_time >= MIN_PROGRESS_DELAY) {
                                progress = 100.0f / total * num / 100.0f;
                                cb(CBM_PROGRESS, I3DFloatAsInt(progress), LOAD_PROGRESS_STEP, context);
                                last_time = time;
                            }
                        }
                    }
                }
                fg = fg->GetNextFGroup();
            }
        }
        level.lods[lod_index] = l;
    }
    level.constructed = true;
    m_DisableSleeping = false;
    return I3D_OK;
}

// FUNCTION: LS3DF 0x10026930
// FUNCTION: LS3DF11 0x100263d0
LS3D_RESULT I3D_lit_object::Destruct(uint flags)
{
    levels[active_level].constructed = false;
    S_lit_level &level = levels[active_level];
    for (int i = 0; i < I3D_MAX_LODS; i++) {
        delete level.lods[i];
        level.lods[i] = NULL;
    }
    return I3D_OK;
}

// The header of a lighting in the file, and of a lightmapped lod's data (H&D's names; its LM_SAVE_VERSION is 17, its
// S_lobj_data_header has an unused float for the resolution, angle and level)
#define LM_SAVE_VERSION 0x21
#pragma pack(push, 1)
struct S_lobj_data_header {
    uchar version;                      // LM_SAVE_VERSION
    uchar mode;                         // S_lit_level's
    int num_lods;                       // the mesh's
    float resolution;
    float angle;
    uchar level;                        // the lighting, from 1
};

struct S_lmap_header {
    ushort num_LM_rectangles, num_face_groups;
};
#pragma pack(pop)

// The lightings saved in the scene file: a byte with a bit set for each, then each's header and lods
// The texels' and the face groups' read results are locals, and the rectangles' loop steps ri first: compared in the
// call's expression, VC6 keeps sx * sy in a register across the call, where the original computes it again after it.
// The bits are tested in an int copy of num_levels, named before bit and assigned after it (its initializer is dead).
// FUNCTION: LS3DF 0x10026980
// FUNCTION: LS3DF11 0x10026420
LS3D_RESULT I3D_lit_object::Load(int handle)
{
    Destruct(0);
    if (!mesh) {
        dbgPrintf("!! no mesh   I3D_lit_object::Load()  this:0x%x %s", this, GetName());
        return I3DERR_INVALIDPARAMS;
    }
    uchar num_levels;
    dtaRead(handle, &num_levels, sizeof(num_levels));
    if (num_levels) {
        int mask = 0;
        uchar n = 0;
        int bit = 1;
        mask = num_levels;
        for (int i = 0; i < 8; i++, bit <<= 1) {
            if (mask & bit)
                n++;
        }
        num_levels = n;
        for (int k = 0; k < num_levels; k++) {
            S_lobj_data_header hdr;
            if (dtaRead(handle, &hdr, sizeof(hdr)) != sizeof(hdr)) {
                dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                    GetName(), handle);
                return I3DERR_FILECORRUPTED;
            }
            if (hdr.level > I3D_MAX_LIT_LEVELS)
                hdr.level = 1;
            S_lit_level &lev = levels[hdr.level - 1];
            lev.mode = hdr.mode;
            lev.resolution = hdr.resolution;
            lev.angle = hdr.angle;
            if (hdr.version != LM_SAVE_VERSION) {
                dbgPrintf("!! bad lightmap version:%d   I3D_lit_object::Load()  this:0x%x %s", hdr.version, this,
                    GetName());
                return I3DERR_INVALIDPARAMS;
            }
            if (hdr.num_lods != mesh->num_lods) {
                dbgPrintf("!! bad numLODs  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                return I3DERR_INVALIDPARAMS;
            }
            for (int j = 0; j < hdr.num_lods; j++) {
                I3D_mesh_level *level = mesh->levels[j];
                ushort lod_flags;
                if (dtaRead(handle, &lod_flags, sizeof(lod_flags)) != sizeof(lod_flags)) {
                    dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                        GetName(), handle);
                    return I3DERR_FILECORRUPTED;
                }
                litLod *l = lev.lods[j];
                if (!l) {
                    l = new litLod;
                    if (!l) {
                        dbgPrintf("!! out of memory  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                        ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                        return I3DERR_OUTOFMEM;
                    }
                }
                if (hdr.mode & LITMODE_LIGHTMAP) {
                    S_lmap_header counts;
                    if (dtaRead(handle, &counts, sizeof(counts)) != sizeof(counts)) {
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                            GetName(), handle);
                        delete l;
                        return I3DERR_FILECORRUPTED;
                    }
                    if (counts.num_face_groups != level->NumFGroups()) {
                        dbgPrintf("!! bad num_face_groups:%d  mesh num_face_groups:%d  I3D_lit_object::Load()  "
                            "this:0x%x %s", counts.num_face_groups, level->NumFGroups(), this, GetName());
                        delete l;
                        return I3DERR_INVALIDPARAMS;
                    }
                    RECTANGLE_INFO *ri = (RECTANGLE_INFO *)new uchar[counts.num_LM_rectangles * sizeof(RECTANGLE_INFO)];
                    if (!ri) {
                        dbgPrintf("!! out of memory  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                        delete l;
                        ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                        return I3DERR_OUTOFMEM;
                    }
                    memset(ri, 0, counts.num_LM_rectangles * sizeof(RECTANGLE_INFO));
                    l->m_pRectangles = ri;
                    l->m_numRectangles = counts.num_LM_rectangles;
                    for (int r = 0; r < counts.num_LM_rectangles; ri++, r++) {
                        uchar single;
                        if (dtaRead(handle, &single, 1) != 1) {
                            dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x",
                                this, GetName(), handle);
                            delete l;
                            return I3DERR_FILECORRUPTED;
                        }
                        if (single) {
                            ri->tex_sx = LM_SINGLE_COLOR_SIZE;
                            ri->sx = LM_SINGLE_COLOR_SIZE;
                            ri->tex_sy = LM_SINGLE_COLOR_SIZE;
                            ri->sy = LM_SINGLE_COLOR_SIZE;
                            ri->area = LM_SINGLE_COLOR_SIZE * LM_SINGLE_COLOR_SIZE;
                            if (dtaRead(handle, &ri->data, sizeof(ri->data)) != sizeof(ri->data)) {
                                dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  "
                                    "handle:0x%x", this, GetName(), handle);
                                delete l;
                                return I3DERR_FILECORRUPTED;
                            }
                        }
                        uint num_lods;              // the rectangle's, of which only the first is kept
                        if (dtaRead(handle, &num_lods, sizeof(num_lods)) != sizeof(num_lods)) {
                            dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x",
                                this, GetName(), handle);
                            delete l;
                            return I3DERR_FILECORRUPTED;
                        }
                        for (uint m = 0; m < num_lods; m++) {
                            int sx, sy;
                            if (dtaRead(handle, &sx, sizeof(sx)) != sizeof(sx)) {
                                dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  "
                                    "handle:0x%x", this, GetName(), handle);
                                delete l;
                                return I3DERR_FILECORRUPTED;
                            }
                            if (dtaRead(handle, &sy, sizeof(sy)) != sizeof(sy)) {
                                dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  "
                                    "handle:0x%x", this, GetName(), handle);
                                delete l;
                                return I3DERR_FILECORRUPTED;
                            }
                            if (!single) {
                                uchar *data = new uchar[sx * sy * 3];
                                if (!data) {
                                    delete l;
                                    return I3DERR_OUTOFMEM;
                                }
                                uint read = dtaRead(handle, data, sx * sy * 3);
                                if (read != (uint)(sx * sy * 3)) {
                                    delete[] data;
                                    dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  "
                                        "handle:0x%x", this, GetName(), handle);
                                    delete l;
                                    return I3DERR_FILECORRUPTED;
                                }
                                if (!m) {
                                    if (sx == LM_SINGLE_COLOR_SIZE && sy == LM_SINGLE_COLOR_SIZE) {
                                        dbgPrintf("!! LM size 1x1   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x",
                                            this, GetName(), handle);
                                        delete l;
                                        return I3DERR_FILECORRUPTED;
                                    }
                                    ri->data = data;
                                    ri->tex_sx = sx;
                                    ri->sx = sx;
                                    ri->tex_sy = sy;
                                    ri->sy = sy;
                                    ri->area = sx * sy;
                                } else
                                    delete[] data;
                            }
                        }
                    }
                    int num_lverts;
                    if (!dtaRead(handle, &num_lverts, sizeof(num_lverts))) {
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                            GetName(), handle);
                        delete l;
                        return I3DERR_FILECORRUPTED;
                    }
                    l->m_numLVertices = num_lverts;
                    l->m_pLitUV = new I3D_text_coor[num_lverts];
                    if (!l->m_pLitUV) {
                        delete l;
                        return I3DERR_OUTOFMEM;
                    }
                    if (!dtaRead(handle, l->m_pLitUV, l->m_numLVertices * sizeof(I3D_text_coor))) {
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                            GetName(), handle);
                        delete l;
                        return I3DERR_FILECORRUPTED;
                    }
                    l->m_pVI = new VERTEX_INFO[num_lverts];
                    if (!l->m_pVI) {
                        delete l;
                        return I3DERR_OUTOFMEM;
                    }
                    if (!dtaRead(handle, l->m_pVI, l->m_numLVertices * sizeof(VERTEX_INFO))) {
                        dbgPrintf("!! error reading data   I3D_lit_object::load()  this:0x%x %s  handle:0x%x", this,
                            GetName(), handle);
                        delete l;
                        return I3DERR_FILECORRUPTED;
                    }
                    int num_indices;
                    if (!dtaRead(handle, &num_indices, sizeof(num_indices))) {
                        dbgPrintf("!! Error reading data   I3D_lit_object::load()  this:0x%x %s  handle:0x%x", this,
                            GetName(), handle);
                        delete l;
                        return I3DERR_FILECORRUPTED;
                    }
                    if (level->NumFaces() * 3 != num_indices) {
                        dbgPrintf("!! Error detected [ ( pLevel->FaceCount * 3 ) != FaceNum ]   "
                            "I3D_lit_object::load()  this:0x%x %s  handle:0x%x", this, GetName(), handle);
                        delete l;
                        return I3DERR_FILECORRUPTED;
                    }
                    if (!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, num_indices, l->m_IB)) {
                        dbgPrintf("!! Out of memory  I3D_litobject::Load()");
                        delete l;
                        ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                        return I3DERR_OUTOFMEM;
                    }
                    ushort *indx = (ushort *)l->m_IB.buffer->Lock(l->m_IB.base, BUFFER_LOCK_FLAGS);
                    if (!dtaRead(handle, indx, num_indices * sizeof(ushort))) {
                        dbgPrintf("!! Error reading data   I3D_lit_object::read()  this:0x%x %s  handle:0x%x", this,
                            GetName(), handle);
                        delete l;
                        return I3DERR_FILECORRUPTED;
                    }
                    if (!l->SetNumFGI(counts.num_face_groups)) {
                        dbgPrintf("!! Out of memory  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                        delete l;
                        ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                        return I3DERR_OUTOFMEM;
                    }
                    I3D_face_group *fg = level->fgroups;
                    for (int f = 0; f < counts.num_face_groups; f++) {
                        int num_faces;
                        if (dtaRead(handle, &num_faces, sizeof(num_faces)) != sizeof(num_faces)) {
                            dbgPrintf("!! Error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x",
                                this, GetName(), handle);
                            delete l;
                            return I3DERR_FILECORRUPTED;
                        }
                        if (num_faces != fg->GetNumFaces()) {
                            dbgPrintf("!! Different  num_faces:%d   mesh num_faces:%d   I3D_lit_object::Load() %s",
                                num_faces, fg->GetNumFaces(), GetName());
                            delete l;
                            return I3DERR_FILECORRUPTED;
                        }
                        ushort *rects = new ushort[num_faces];
                        if (!rects) {
                            dbgPrintf("!! out of memory   I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                            delete l;
                            ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                            return I3DERR_OUTOFMEM;
                        }
                        uint read = dtaRead(handle, rects, num_faces * sizeof(ushort));
                        if (read != num_faces * sizeof(ushort)) {
                            dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x",
                                this, GetName(), handle);
                            delete l;
                            ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                            return I3DERR_FILECORRUPTED;
                        }
                        l->AddFGindex(rects, f);
                        fg = fg->GetNextFGroup();
                    }
                    if (!l->postProcess(mesh->levels[j], true)) {
                        dbgPrintf("!! lightmap can't be loaded  %s", GetName());
                        delete l;
                        return I3DERR_GENERIC;
                    }
                } else {
                    if (lev.mode & LITMODE_NUM_VERTS) {
                        dtaRead(handle, &l->m_numLVertices, sizeof(l->m_numLVertices));
                        if (l->m_numLVertices != level->num_vertices) {
                            dbgPrintf("!! Different  num_verts:%d   mesh num_verts:%d   I3D_lit_object::Load()  %s",
                                l->m_numLVertices, level->num_vertices, GetName());
                            delete l;
                            return I3DERR_FILECORRUPTED;
                        }
                    } else
                        l->m_numLVertices = level->num_vertices;
                    l->m_pColors = new uint[l->m_numLVertices];
                    if (!l->m_pColors) {
                        dbgPrintf("!! Out of memory   I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                        delete l;
                        ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
                        return I3DERR_OUTOFMEM;
                    }
                    if (dtaRead(handle, l->m_pColors, l->m_numLVertices * sizeof(uint)) !=
                            l->m_numLVertices * sizeof(uint)) {
                        dbgPrintf("!! Error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                            GetName(), handle);
                        delete l;
                        return I3DERR_FILECORRUPTED;
                    }
                }
                lev.lods[j] = l;
            }
            lev.constructed = true;
        }
    }
    return I3D_OK;
}

// Compiled out in the final build (LS3D_FINAL, as the message says)
// FUNCTION: LS3DF 0x10027580
// FUNCTION: LS3DF11 0x10026f60
LS3D_RESULT I3D_lit_object::Save(int handle)
{
    dbgPrintf("NEMUZETE UKLADAT LM, KDYZ JE #define LS3D_FINAL !!!!!!!");
    return I3DERR_GENERIC;
}

// FUNCTION: LS3DF 0x100275a0
// FUNCTION: LS3DF11 0x10026f80
LS3D_RESULT I3D_lit_object::SetMode(uint mode)
{
    Destruct(0);
    levels[active_level].mode = mode;
    return I3D_OK;
}

// The levels copied through references, which step their pointers in the original's order (indexed, VC6 advances the
// source's first)
// FUNCTION: LS3DF 0x100275d0
// FUNCTION: LS3DF11 0x10026fb0
LS3D_RESULT I3D_lit_object::Duplicate(I3D_frame *const frame)
{
    if (!frame || frame == this)
        return I3DERR_INVALIDPARAMS;
    Destruct(0);
    I3D_frame::Duplicate(frame);
    if (frame->GetType() != FRAME_VISUAL) {
        if (frame->GetType() == FRAME_EMITOR)
            SetMesh(((I3D_emitor *)frame)->mesh, true);
        return I3D_OK;
    }
    I3D_lit_object *obj = (I3D_lit_object *)frame;
    switch (obj->visual_type) {
    case I3D_VISUAL_LIT_OBJECT: {
        for (int i = 0; i < I3D_MAX_LIT_LEVELS; i++) {
            S_lit_level &d = levels[i], &s = obj->levels[i];
            d.mode = s.mode;
            d.resolution = s.resolution;
            d.angle = s.angle;
        }
    }
    case I3D_VISUAL_OBJECT:
    case I3D_VISUAL_BILLBOARD:
    case I3D_VISUAL_SINGLEMESH:
    case I3D_VISUAL_LENSF:
    case I3D_VISUAL_MORPH:
    case I3D_VISUAL_SINGLEMORPH:
        break;
    default:
        return I3DERR_GENERIC;
    }
    SetMesh(obj->mesh, true);
    lightness = obj->lightness;
    transparency = obj->transparency;
    vis_flags = obj->vis_flags & VISF_DUPLICATE_MASK;
    vis_bound = obj->vis_bound;
    if (obj->vis_flags & VISF_WORLD_SPACE)
        vis_bound_w = obj->GetWBoundVolume();
    else
        vis_flags &= ~VISF_WBOUND_VALID;
    return I3D_OK;
}

// keep_lods keeps the lightings
// FUNCTION: LS3DF 0x10027760
// FUNCTION: LS3DF11 0x10027140
void I3D_lit_object::SetMesh(I3D_mesh_object *const m, bool keep_lods)
{
    if (m == mesh) {
        if (!m)
            return;
    } else {
        if (!keep_lods)
            Destruct(0);
        if (mesh)
            mesh->Release();
        mesh = m;
        if (!m) {
            vis_bound.bbox.Invalidate();
            vis_bound.bsphere.pos = S_vector(0.0f, 0.0f, 0.0f);
            vis_bound.bsphere.radius = 0.0f;
            return;
        }
        m->AddRef();
    }
    if (!(vis_flags & VISF_WORLD_SPACE))
        vis_bound = m->bvol;
}

// The lightmaps' memory, of all the lightings
// FUNCTION: LS3DF 0x10027830
// FUNCTION: LS3DF11 0x10027210
uint I3D_lit_object::GetTotalLMMemory()
{
    uint total = 0;
    if (mesh) {
        for (int i = 0; i < I3D_MAX_LIT_LEVELS; i++) {
            for (uint j = 0; j < mesh->NumLODs(); j++) {
                if (levels[i].lods[j])
                    total += levels[i].lods[j]->m_MemSize;
            }
        }
    }
    return total;
}

// Queues the face groups of the level of detail the distance picks, after bringing the active lighting's lod up to
// date (PS2's renderLitObject() in the messages)
// The static colors' decorated name carries the number of the blocks before it, which chooses its .bss bucket: 98 puts
// it before the zero vector and its guard after, as both originals have them. The unlit and per-vertex branches lock
// without testing lv (still NULL there; VC6 drops the test either way), which gives that number; that it is these two
// tests is a guess.
// FUNCTION: LS3DF 0x10027880
// FUNCTION: LS3DF11 0x10027260
void I3D_lit_object::m_AddFGroups()
{
    if (!mesh)
        return;
    if (vis_flags & VISF_PROXY) {
        I3D_visual *vis = (I3D_visual *)m_UserData;
        I3D_frame *frm = vis->GetParent();
        while (true) {
            if (!frm) {
                AddFGHlpStruct.sector = pCurrentScene->GetPrimarySector();
                break;
            }
            if (frm->GetType() == FRAME_SECTOR) {
                AddFGHlpStruct.sector = (I3D_sector *)frm;
                break;
            }
            frm = frm->GetParent();
        }
        int first = AddFGHlpStruct.fgroups.size();
        vis->m_AddFGroups();
        for (int i = first; i < AddFGHlpStruct.fgroups.size(); i++)
            AddFGHlpStruct.fgroups[i].vis = this;
        return;
    }
    const I3D_bvolume &bvol = GetWBoundVolume();
    float dist_2 = (bvol.bsphere.pos - AddFGHlpStruct.cam_pos).Magnitude2();
    int lod_index = GetObjectLOD(this, dist_2);
    I3D_mesh_level *level = mesh->levels[lod_index];
    if (!level || !level->fgroups)
        return;
    int num_verts = level->num_vertices;
    if (!num_verts)
        return;
    S_lit_level &lit = levels[active_level];
    litLod *l = lit.lods[lod_index];
    if (!l) {
        l = new litLod;
        if (!l) {
            dbgPrintf("!! Out of memory    renderLitObject()");
            ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
            return;
        }
        lit.lods[lod_index] = l;
    }
    if (l->dirty || !l->vb.vb) {
        if (!l->Create(level, mesh, lit.mode)) {
            dbgPrintf("!! Out of memory    renderLitObject()");
            ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
            return;
        }
        l->lights_changed = (uint)-1;
        l->light_key = (uint)-1;
    }
    bool moved;
    if (l->update_count != m_UpdateCount) {
        moved = true;
        l->update_count = m_UpdateCount;
    } else
        moved = false;
    uchar *lv = NULL;
    I3D_vertex *verts = (I3D_vertex *)level->vb.buffer->m_Lock(level->vb.base, BUFFER_LOCK_FLAGS);
    int base = l->vb.base;
    IDirect3DVertexBuffer8 *dest = l->vb.vb;
    RENDER_FG_HELP_STRUCT h;
    h.clip = m_FrmFlags & FRMFLAGS_CLIP;
    h.sector = AddFGHlpStruct.sector;
    h.vis = this;

    if (!lit.constructed) {
        // Not lit yet: the level's vertices with two pairs of texture coordinates, which m_RenderFGroup renders in
        // the texture factor's color
        if (!IsAbsMrgZero(mesh->u_ofs - l->u_ofs) || !IsAbsMrgZero(mesh->v_ofs - l->v_ofs))
            l->UpdateUV(LODC_TEX2, level->num_vertices, &verts->tex, sizeof(I3D_vertex), mesh->u_ofs, mesh->v_ofs);
        if ((renderCameraChanged || m_RenderNumber != RenderNumberMinus1 || moved) &&
                !(m_HardwareCaps & HWCAPS_HWTL)) {
            if (m_FrmFlags & FRMFLAGS_CLIP) {
                m_pD3DDevice8->SetStreamSource(0, level->vb.vb, level->vb.buffer->stride);
                m_pD3DDevice8->SetTransform(D3DTS_WORLD, &GetGeoMatrix());
                level->vb.buffer->m_Unlock();
                SetVertexFormat(VF_VERTEX);
                setNewClipState(TRUE);
                m_pD3DDevice8->ProcessVertices(level->vb.base, base, num_verts, dest, D3DPV_DONOTCOPYDATA);
            } else {
                m_pD3DDevice8->SetStreamSource(0, level->vb.vb, level->vb.buffer->stride);
                m_pD3DDevice8->SetTransform(D3DTS_WORLD, &GetGeoMatrix());
                level->vb.buffer->m_Unlock();
                SetVertexFormat(VF_VERTEX);
                setNewClipState(FALSE);
                m_pD3DDevice8->ProcessVertices(level->vb.base, base, num_verts, dest, D3DPV_DONOTCOPYDATA);
            }
            if (!(m_HardwareCaps & HWCAPS_TABLEFOG)) {
                lv = l->vb.buffer->m_Lock(base, BUFFER_LOCK_FLAGS);
                FogProcess((uchar *)&((TLVERTEX2 *)lv)->specular + 3, &((TLVERTEX2 *)lv)->z, sizeof(TLVERTEX2),
                    num_verts, AddFGHlpStruct.sector->fog_light, FOGPROC_FACTOR);
            }
        }
        for (I3D_face_group *fg = level->fgroups; fg; fg = fg->GetNextFGroup()) {
            I3D_material *mat = fg->GetMaterial();
            h.fg = fg;
            if (!mat) {
                h.texture = NULL;
                h.sort_value = 0;
                AddFGHlpStruct.num_opaque++;
            } else if (!(mat->flags & MATF_TEXTURE)) {
                h.texture = NULL;
                h.sort_value = 0;
                AddFGHlpStruct.num_opaque++;
            } else {
                h.texture = mat->GetTexture();
                if (mat->flags & (MATF_TXT_ALPHA | MATF_ADD_MODE)) {
                    h.sort_value = (FloatToInt(sort_dist) & PRIM_SORT_DIST_MASK) | PRIM_SORT_ALPHA;
                    AddFGHlpStruct.num_transparent++;
                } else {
                    if (mat->flags & MATF_CKEY_ALPHA)
                        h.sort_value = ((h.texture ? h.texture->m_UID : 0) & PRIM_SORT_MAT_MASK) | PRIM_SORT_CKEY_ALPHA;
                    else
                        h.sort_value = (h.texture ? h.texture->m_UID : 0) & PRIM_SORT_MAT_MASK;
                    AddFGHlpStruct.num_opaque++;
                }
            }
            AddFGHlpStruct.fgroups.push_back(h);
        }
        return;
    }

    num_verts = l->m_numLVertices;
    ushort lm_uid;
    if (lit.mode & LITMODE_VERTEX) {
        // Colors per vertex, which Create copied into the vertices
        h.env_texture = NULL;
        if (!IsAbsMrgZero(mesh->u_ofs - l->u_ofs) || !IsAbsMrgZero(mesh->v_ofs - l->v_ofs))
            l->UpdateUV(LODC_TEX1, level->num_vertices, &verts->tex, sizeof(I3D_vertex), mesh->u_ofs, mesh->v_ofs);
        if ((renderCameraChanged || m_RenderNumber != RenderNumberMinus1 || moved) &&
                !(m_HardwareCaps & HWCAPS_HWTL)) {
            if (m_FrmFlags & FRMFLAGS_CLIP) {
                m_pD3DDevice8->SetStreamSource(0, level->vb.vb, level->vb.buffer->stride);
                m_pD3DDevice8->SetTransform(D3DTS_WORLD, &GetGeoMatrix());
                level->vb.buffer->m_Unlock();
                SetVertexFormat(VF_VERTEX);
                setNewClipState(TRUE);
                m_pD3DDevice8->ProcessVertices(level->vb.base, base, num_verts, dest, D3DPV_DONOTCOPYDATA);
            } else {
                m_pD3DDevice8->SetStreamSource(0, level->vb.vb, level->vb.buffer->stride);
                m_pD3DDevice8->SetTransform(D3DTS_WORLD, &GetGeoMatrix());
                level->vb.buffer->m_Unlock();
                SetVertexFormat(VF_VERTEX);
                setNewClipState(FALSE);
                m_pD3DDevice8->ProcessVertices(level->vb.base, base, num_verts, dest, D3DPV_DONOTCOPYDATA);
            }
            if (!(m_HardwareCaps & HWCAPS_TABLEFOG)) {
                lv = l->vb.buffer->m_Lock(base, BUFFER_LOCK_FLAGS);
                FogProcess((uchar *)&((TLVERTEX *)lv)->specular + 3, &((TLVERTEX *)lv)->z, sizeof(TLVERTEX),
                    num_verts, AddFGHlpStruct.sector->fog_light, FOGPROC_FACTOR);
            }
        }
        lm_uid = 0;
    } else {
        // Lightmaps: the lit vertices, lit by the dynamic lights (LightingProcess' colors of the level's vertices),
        // transformed from their positions' buffer without hardware T&L
        if (!IsAbsMrgZero(mesh->u_ofs - l->u_ofs) || !IsAbsMrgZero(mesh->v_ofs - l->v_ofs))
            l->UpdateUV(LODC_TEX2, num_verts, l->m_pUV, sizeof(I3D_text_coor), mesh->u_ofs, mesh->v_ofs);
        int fog = 0;
        if (moved || l->lights_changed != AddFGHlpStruct.sector->lights_changed) {
            l->lights_changed = AddFGHlpStruct.sector->lights_changed;
            LightingSetSector(AddFGHlpStruct.sector);
            if (!(m_HardwareCaps & (HWCAPS_HWTL | HWCAPS_SINGLEPASS)))
                fog = 1;
            if (!lv)
                lv = l->vb.buffer->m_Lock(base, BUFFER_LOCK_FLAGS);
            static C_list<uint> colors;
            colors.reserve(level->num_vertices);
            lods[cur_lod] = lit.lods[cur_lod];
            if (LightingProcess((uchar *)&colors[0], sizeof(uint), level, (const uchar *)verts, sizeof(I3D_vertex),
                    this, GetInvMatrix(), I3DLIGHTMODE_DYNAMIC_LM, moved, NULL)) {
                if (m_HardwareCaps & HWCAPS_HWTL) {
                    LVERTEX2 *v = (LVERTEX2 *)lv;
                    for (int i = 0; i < num_verts; i++) {
                        v->color = colors[l->m_pVI[i].vertex];
                        v++;
                    }
                } else {
                    TLVERTEX2 *v = (TLVERTEX2 *)lv;
                    for (int i = 0; i < num_verts; i++) {
                        v->color = colors[l->m_pVI[i].vertex];
                        v++;
                    }
                }
            }
            lods[cur_lod] = NULL;
        }
        if ((renderCameraChanged || m_RenderNumber != RenderNumberMinus1 || moved) &&
                !(m_HardwareCaps & HWCAPS_HWTL)) {
            fog = 1;
            if (m_FrmFlags & FRMFLAGS_CLIP) {
                m_pD3DDevice8->SetStreamSource(0, l->m_PosVB.vb, l->m_PosVB.buffer->stride);
                m_pD3DDevice8->SetTransform(D3DTS_WORLD, &GetGeoMatrix());
                l->m_PosVB.buffer->m_Unlock();
                SetVertexFormat(VF_VERTEX);
                setNewClipState(TRUE);
                m_pD3DDevice8->ProcessVertices(l->m_PosVB.base, base, num_verts, dest, D3DPV_DONOTCOPYDATA);
            } else {
                m_pD3DDevice8->SetStreamSource(0, l->m_PosVB.vb, l->m_PosVB.buffer->stride);
                m_pD3DDevice8->SetTransform(D3DTS_WORLD, &GetGeoMatrix());
                l->m_PosVB.buffer->m_Unlock();
                SetVertexFormat(VF_VERTEX);
                setNewClipState(FALSE);
                m_pD3DDevice8->ProcessVertices(l->m_PosVB.base, base, num_verts, dest, D3DPV_DONOTCOPYDATA);
            }
        }
        if (fog && !(m_HardwareCaps & HWCAPS_TABLEFOG)) {
            if (!lv)
                lv = l->vb.buffer->m_Lock(base, BUFFER_LOCK_FLAGS);
            if (m_HardwareCaps & HWCAPS_SINGLEPASS)
                FogProcess((uchar *)&((TLVERTEX2 *)lv)->specular + 3, &((TLVERTEX2 *)lv)->z, sizeof(TLVERTEX2),
                    num_verts, AddFGHlpStruct.sector->fog_light, FOGPROC_FACTOR);
            else
                FogProcess((uchar *)&((TLVERTEX2 *)lv)->color + 3, &((TLVERTEX2 *)lv)->z, sizeof(TLVERTEX2),
                    num_verts, AddFGHlpStruct.sector->fog_light, FOGPROC_ALPHA);
        }
        h.env_texture = l->m_pLM->m_pTexture;
        lm_uid = h.env_texture->m_UID;
    }
    // The opaque face groups sort by the lightmap's texture, then by their own
    int first = 0;
    for (I3D_face_group *fg = level->fgroups; fg; fg = fg->GetNextFGroup()) {
        I3D_material *mat = fg->GetMaterial();
        h.fg = fg;
        h.first = first;
        if (!mat) {
            h.texture = NULL;
            h.sort_value = 0;
            AddFGHlpStruct.num_opaque++;
        } else if (!(mat->flags & MATF_TEXTURE)) {
            h.texture = NULL;
            h.sort_value = 0;
            AddFGHlpStruct.num_opaque++;
        } else {
            h.texture = mat->GetTexture();
            if (mat->flags & (MATF_TXT_ALPHA | MATF_ADD_MODE)) {
                h.sort_value = (FloatToInt(sort_dist) & PRIM_SORT_DIST_MASK) | PRIM_SORT_ALPHA;
                AddFGHlpStruct.num_transparent++;
            } else {
                if (mat->flags & MATF_CKEY_ALPHA)
                    h.sort_value = (lm_uid & PRIM_SORT_MAT_MASK) << 15 | PRIM_SORT_CKEY_ALPHA |
                        (h.texture ? h.texture->m_UID : 0) & PRIM_SORT_MAT_MASK;
                else
                    h.sort_value = (lm_uid & PRIM_SORT_MAT_MASK) << 15 |
                        (h.texture ? h.texture->m_UID : 0) & PRIM_SORT_MAT_MASK;
                AddFGHlpStruct.num_opaque++;
            }
        }
        AddFGHlpStruct.fgroups.push_back(h);
        first += fg->GetNumFaces() * 3;
    }
}

// The stage states m_RenderFGroup sets back after the draw (the names are guesses)
#define RESET_TEXCOORDINDEX 0x1         // D3DTSS_TEXCOORDINDEX
#define RESET_ADDRESSU 0x2              // D3DTSS_ADDRESSU, stage 1's for the lightmaps
#define RESET_ADDRESSV 0x4              // D3DTSS_ADDRESSV, likewise
#define RESET_COLORARG2 0x8             // D3DTSS_COLORARG2
#define RESET_COLORARG1 0x10            // D3DTSS_COLORARG1

// Renders a face group m_AddFGroups queued: not lit yet in the texture factor's color, with its colors per vertex, or
// with its lightmap (in one pass, the lightmap in the first stage and the texture in the second, or without
// HWCAPS_SINGLEPASS in two, and a fog pass)
// The single pass's setNewColorOp1(m_Modulate2X) is out of line in the original, as the render-state helpers' asserts
// (render_state.h) leave the budget.
// FUNCTION: LS3DF 0x10028d40
// FUNCTION: LS3DF11 0x100283d0
void I3D_lit_object::m_RenderFGroup(RENDER_FG_HELP_STRUCT *help)
{
    S_lit_level *lit;
    int lod_index;
    if (vis_flags & VISF_PROXY) {
        I3D_lit_object *obj = (I3D_lit_object *)m_UserData;
        lit = &obj->levels[obj->active_level];
        lod_index = obj->cur_lod;
    } else {
        lod_index = cur_lod;
        lit = &levels[active_level];
    }
    litLod *l = lit->lods[lod_index];
    int num_verts = mesh->levels[lod_index]->num_vertices;
    I3D_face_group *fg = help->fg;
    I3D_material *mat = fg->GetMaterial();
    IDirect3DVertexBuffer8 *vb = l->vb.vb;
    uint reset = 0;                     // RESET_*
    setNewAlphaOp(D3DTOP_SELECTARG1);
    if (!lit->constructed) {
        m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, 0xff00ffff);   // opaque cyan
        setNewColorOp1(D3DTOP_DISABLE);
        setNewColorOp(D3DTOP_MODULATE);
        if (!mat) {
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
            setNewColorOp(D3DTOP_SELECTARG1);
            setNewAlphaState(ALPHASTATE_NONE);
            m_pD3DDevice8->SetTexture(0, NULL);
            reset |= RESET_COLORARG1;
        } else {
            if (mat->flags & MATF_ADDRESS_U_CLAMP) {
                m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
                reset |= RESET_ADDRESSU;
            }
            if (mat->flags & MATF_ADDRESS_V_CLAMP) {
                m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
                reset |= RESET_ADDRESSV;
            }
            if (mat->flags & MATF_ADD_MODE) {
                setNewAlphaState(ALPHASTATE_BLEND);
                setNewBlendState(BLENDSTATE_ADD_ALPHA);
            } else if (mat->flags & MATF_TXT_ALPHA) {
                setNewAlphaState(ALPHASTATE_BLEND);
                if (*(int *)&mat->emissive.x || *(int *)&mat->emissive.y || *(int *)&mat->emissive.z)
                    setNewBlendState(BLENDSTATE_ADD_ALPHA);
                else
                    setNewBlendState(BLENDSTATE_ALPHA);
            } else if (mat->flags & MATF_CKEY_ALPHA) {
                setNewAlphaState(ALPHASTATE_TEST);
                setNewBlendState(BLENDSTATE_ALPHA);
            } else
                setNewAlphaState(ALPHASTATE_NONE);
            setNewCullState(mat->flags & MATF_TWO_SIDED ? D3DCULL_NONE : D3DCULL_CCW);
            if (help->texture) {
                m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
                m_pD3DDevice8->SetTexture(0, help->texture->m_pD3DTexture8);
                reset |= RESET_COLORARG2;
            } else {
                m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
                setNewColorOp(D3DTOP_SELECTARG1);
                setNewAlphaState(ALPHASTATE_NONE);
                m_pD3DDevice8->SetTexture(0, NULL);
                reset |= RESET_COLORARG1;
            }
        }
        if (m_HardwareCaps & HWCAPS_HWTL)
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, &GetGeoMatrix());
        SetVertexFormat(l->vb.buffer->vertex_format);
        m_pD3DDevice8->SetStreamSource(0, vb, l->vb.buffer->stride);
        m_pD3DDevice8->SetIndices(fg->ib.ib, l->vb.base);
        m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fg->ib.base, fg->num_faces);
        if (reset & RESET_COLORARG2)
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        if (reset & RESET_COLORARG1)
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        if (reset & RESET_ADDRESSU)
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
        if (reset & RESET_ADDRESSV)
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
    } else if (lit->mode & LITMODE_VERTEX) {
        setNewColorOp1(D3DTOP_DISABLE);
        setNewColorOp(m_Modulate2X);
        num_verts = l->m_numLVertices;
        if (!mat) {
            setNewAlphaState(ALPHASTATE_NONE);
            m_pD3DDevice8->SetTexture(0, NULL);
        } else {
            if (mat->flags & MATF_ADDRESS_U_CLAMP) {
                m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
                reset |= RESET_ADDRESSU;
            }
            if (mat->flags & MATF_ADDRESS_V_CLAMP) {
                m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
                reset |= RESET_ADDRESSV;
            }
            if (mat->flags & MATF_ADD_MODE) {
                setNewAlphaState(ALPHASTATE_BLEND);
                setNewBlendState(BLENDSTATE_ADD_ALPHA);
            } else if (mat->flags & MATF_TXT_ALPHA) {
                setNewAlphaState(ALPHASTATE_BLEND);
                if (*(int *)&mat->emissive.x || *(int *)&mat->emissive.y || *(int *)&mat->emissive.z)
                    setNewBlendState(BLENDSTATE_ADD_ALPHA);
                else
                    setNewBlendState(BLENDSTATE_ALPHA);
            } else if (mat->flags & MATF_CKEY_ALPHA) {
                setNewAlphaState(ALPHASTATE_TEST);
                setNewBlendState(BLENDSTATE_ALPHA);
            } else
                setNewAlphaState(ALPHASTATE_NONE);
            setNewCullState(mat->flags & MATF_TWO_SIDED ? D3DCULL_NONE : D3DCULL_CCW);
            if (help->texture)
                m_pD3DDevice8->SetTexture(0, help->texture->m_pD3DTexture8);
            else
                m_pD3DDevice8->SetTexture(0, NULL);
        }
        if (m_HardwareCaps & HWCAPS_HWTL)
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, &GetGeoMatrix());
        SetVertexFormat(l->vb.buffer->vertex_format);
        m_pD3DDevice8->SetStreamSource(0, vb, l->vb.buffer->stride);
        m_pD3DDevice8->SetIndices(fg->ib.ib, l->vb.base);
        m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fg->ib.base, fg->num_faces);
        if (reset & RESET_ADDRESSU)
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
        if (reset & RESET_ADDRESSV)
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
    } else {
        num_verts = l->m_numLVertices;
        if (m_HardwareCaps & HWCAPS_SINGLEPASS) {
            // The lightmap in the first stage, added to the vertices' colors, the texture in the second
            setNewColorOp(D3DTOP_ADD);
            m_pD3DDevice8->SetTexture(0, help->env_texture->m_pD3DTexture8);
            if (!mat) {
                setNewColorOp1(D3DTOP_DISABLE);
                setNewAlphaState(ALPHASTATE_NONE);
            } else {
                if (mat->flags & MATF_ADDRESS_U_CLAMP) {
                    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
                    reset |= RESET_ADDRESSU;
                }
                if (mat->flags & MATF_ADDRESS_V_CLAMP) {
                    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
                    reset |= RESET_ADDRESSV;
                }
                if (mat->flags & MATF_ADD_MODE) {
                    setNewAlphaState(ALPHASTATE_BLEND);
                    setNewBlendState(BLENDSTATE_ADD_ALPHA);
                } else if (mat->flags & MATF_TXT_ALPHA) {
                    setNewAlphaState(ALPHASTATE_BLEND);
                    if (*(int *)&mat->emissive.x || *(int *)&mat->emissive.y || *(int *)&mat->emissive.z)
                        setNewBlendState(BLENDSTATE_ADD_ALPHA);
                    else
                        setNewBlendState(BLENDSTATE_ALPHA);
                } else if (mat->flags & MATF_CKEY_ALPHA) {
                    setNewAlphaState(ALPHASTATE_TEST);
                    setNewBlendState(BLENDSTATE_ALPHA);
                } else
                    setNewAlphaState(ALPHASTATE_NONE);
                setNewCullState(mat->flags & MATF_TWO_SIDED ? D3DCULL_NONE : D3DCULL_CCW);
                if (help->texture) {
                    setNewColorOp1(m_Modulate2X);
                    m_pD3DDevice8->SetTexture(1, help->texture->m_pD3DTexture8);
                } else
                    setNewColorOp1(D3DTOP_DISABLE);
            }
            if (m_HardwareCaps & HWCAPS_HWTL)
                m_pD3DDevice8->SetTransform(D3DTS_WORLD, &GetGeoMatrix());
            SetVertexFormat(l->vb.buffer->vertex_format);
            m_pD3DDevice8->SetStreamSource(0, vb, l->vb.buffer->stride);
            m_pD3DDevice8->SetIndices(l->m_IB.ib, l->vb.base);
            m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, l->m_IB.base + help->first,
                fg->num_faces);
            if (reset & RESET_TEXCOORDINDEX)
                m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
        } else {
            // The texture first, with the second pair of coordinates, then the lightmap over it
            setNewColorOp1(D3DTOP_DISABLE);
            if (m_CurrFogState == TRUE)
                m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
            if (!mat) {
                m_pD3DDevice8->SetTexture(0, NULL);
                setNewAlphaState(ALPHASTATE_NONE);
            } else {
                if (mat->flags & MATF_ADDRESS_U_CLAMP) {
                    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
                    reset |= RESET_ADDRESSU;
                }
                if (mat->flags & MATF_ADDRESS_V_CLAMP) {
                    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
                    reset |= RESET_ADDRESSV;
                }
                if (mat->flags & MATF_ADD_MODE) {
                    setNewAlphaState(ALPHASTATE_BLEND);
                    setNewBlendState(BLENDSTATE_ADD_ALPHA);
                } else if (mat->flags & MATF_TXT_ALPHA) {
                    setNewAlphaState(ALPHASTATE_BLEND);
                    if (*(int *)&mat->emissive.x || *(int *)&mat->emissive.y || *(int *)&mat->emissive.z)
                        setNewBlendState(BLENDSTATE_ADD_ALPHA);
                    else
                        setNewBlendState(BLENDSTATE_ALPHA);
                } else if (mat->flags & MATF_CKEY_ALPHA) {
                    setNewAlphaState(ALPHASTATE_TEST);
                    setNewBlendState(BLENDSTATE_ALPHA);
                } else
                    setNewAlphaState(ALPHASTATE_NONE);
                setNewCullState(mat->flags & MATF_TWO_SIDED ? D3DCULL_NONE : D3DCULL_CCW);
                if (help->texture) {
                    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 1);
                    m_pD3DDevice8->SetTexture(0, help->texture->m_pD3DTexture8);
                    setNewColorOp(D3DTOP_SELECTARG1);
                    reset |= RESET_TEXCOORDINDEX;
                } else {
                    setNewColorOp(D3DTOP_SELECTARG1);
                    m_pD3DDevice8->SetTexture(0, NULL);
                }
            }
            SetVertexFormat(l->vb.buffer->vertex_format);
            m_pD3DDevice8->SetStreamSource(0, vb, l->vb.buffer->stride);
            m_pD3DDevice8->SetIndices(l->m_IB.ib, l->vb.base);
            m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, l->m_IB.base + help->first,
                fg->num_faces);
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            if (m_ProblemFlags & PROBLEM_NO_ADD)
                setNewColorOp(D3DTOP_SELECTARG1);
            else
                setNewColorOp(D3DTOP_ADD);
            if (reset & RESET_TEXCOORDINDEX) {
                setNewAlphaState(ALPHASTATE_BLEND);
                setNewBlendState(BLENDSTATE_MODULATE2X);
                setNewAlphaOp(D3DTOP_SELECTARG1);
                m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
            } else
                setNewAlphaState(ALPHASTATE_NONE);
            m_pD3DDevice8->SetTexture(0, help->env_texture->m_pD3DTexture8);
            m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, l->m_IB.base + help->first,
                fg->num_faces);
            m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
            if (m_CurrFogState == TRUE) {
                // The fog pass, the fog color blended by the vertices' alpha
                m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
                setNewAlphaOp(D3DTOP_SELECTARG2);
                setNewColorOp(D3DTOP_SELECTARG2);
                m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, m_CurrFogColor);
                m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
                setNewAlphaState(ALPHASTATE_BLEND);
                setNewBlendState(BLENDSTATE_ALPHA);
                m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, l->m_IB.base + help->first,
                    fg->num_faces);
                m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, TRUE);
                m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
            }
        }
        if (reset & RESET_ADDRESSU)
            m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
        if (reset & RESET_ADDRESSV)
            m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
    }
}

litLod::litLod()
{
    m_numLVertices = 0;
    m_pUV = NULL;
    m_pLitUV = NULL;
    unknown_3c = NULL;
    update_count = 0;
    m_pLM = NULL;
    m_numPIndex = 0;
    m_pPIndex = NULL;
    m_pRectangles = NULL;
    m_numRectangles = 0;
    memset(&m_IB, 0, sizeof(m_IB));
    m_pVI = NULL;
    memset(&m_PosVB, 0, sizeof(m_PosVB));
    m_MemSize = 0;
    dirty = true;
}

// FUNCTION: LS3DF 0x10029f80
// FUNCTION: LS3DF11 0x10029610
litLod::~litLod()
{
    delete[] m_pUV;
    delete[] m_pLitUV;
    delete[] (uchar *)unknown_3c;
    delete m_pLM;
    if (m_pPIndex) {
        for (int i = 0; i < m_numPIndex; i++)
            delete[] m_pPIndex[i];
        delete[] m_pPIndex;
    }
    m_pPIndex = NULL;
    RECTANGLE_INFO *ri = m_pRectangles;
    while (m_numRectangles--) {
        if (ri->tex_sx > LM_SINGLE_COLOR_SIZE) {
            if (ri->data)
                delete[] ri->data;
            if (ri->tex_data)
                delete[] (uchar *)ri->tex_data;
        }
        ri++;
    }
    delete[] (uchar *)m_pRectangles;
    cIBMan.m_Free(m_IB);
    delete[] m_pVI;
    if (m_MemSize > 0)
        cVBMan.m_Free(m_PosVB);
    else
        delete[] m_pColors;
    m_MemSize = 0;
}

// FUNCTION: LS3DF 0x1002a0e0
// FUNCTION: LS3DF11 0x10029770
bool litLod::Create(I3D_mesh_level *level, I3D_mesh_object *mesh, uint flags)
{
    if (flags & LITMODE_LIGHTMAP && !dirty && m_PosVB.vb) {
        cVBMan.m_Free(m_PosVB);
        memset(&m_PosVB, 0, sizeof(m_PosVB));
    }
    I3D_vertex *verts = (I3D_vertex *)level->vb.buffer->m_Lock(level->vb.base, BUFFER_LOCK_FLAGS);
    if (!m_numLVertices) {
        lod::Create(LODC_TEX2 | LODC_POSITIONS | LODC_STATIC, level->num_vertices, &verts->pos, sizeof(I3D_vertex),
            &verts->tex, sizeof(I3D_vertex), NULL, 0, mesh->u_ofs, mesh->v_ofs);
    } else if (flags & LITMODE_VERTEX) {
        if (!lod::Create(LODC_TEX1 | LODC_POSITIONS | LODC_STATIC, level->num_vertices, &verts->pos,
                sizeof(I3D_vertex), &verts->tex, sizeof(I3D_vertex), NULL, 0, mesh->u_ofs, mesh->v_ofs))
            return false;
        if (m_HardwareCaps & HWCAPS_HWTL) {
            LVERTEX *v = (LVERTEX *)vb.buffer->m_Lock(vb.base, BUFFER_LOCK_FLAGS);
            uint *c = m_pColors;
            for (int i = m_numLVertices; i; i--) {
                v->color = *c;
                c++;
                v++;
            }
        } else {
            TLVERTEX *v = (TLVERTEX *)vb.buffer->m_Lock(vb.base, BUFFER_LOCK_FLAGS);
            uint *c = m_pColors;
            if (m_ProblemFlags & PROBLEM_NO_MODULATE2X) {
                // the colors doubled here, saturated
                for (int i = m_numLVertices; i; i--) {
                    uint col = *c;
                    uint a = col & 0xff000000;
                    uint r = (col >> 16 & 0xff) << 1;
                    if (r > 0xff)
                        r = 0xff;
                    uint g = (col >> 8 & 0xff) << 1;
                    if (g > 0xff)
                        g = 0xff;
                    uint b = (col & 0xff) << 1;
                    if (b > 0xff)
                        b = 0xff;
                    v->color = r << 16 | g << 8 | b | a;
                    c++;
                    v++;
                }
            } else {
                for (int j = m_numLVertices; j; j--) {
                    v->color = *c;
                    c++;
                    v++;
                }
            }
        }
    } else if (m_HardwareCaps & HWCAPS_HWTL) {
        if (!lod::Create(LODC_TEX2_HWTL | LODC_STATIC, m_numLVertices, NULL, 0, m_pLitUV, sizeof(I3D_text_coor),
                m_pUV, sizeof(I3D_text_coor), mesh->u_ofs, mesh->v_ofs))
            return false;
        LVERTEX2 *v = (LVERTEX2 *)vb.buffer->m_Lock(vb.base, BUFFER_LOCK_FLAGS);
        for (int i = 0; i < m_numLVertices; i++) {
            *(S_vector *)&v->x = verts[m_pVI[i].vertex].pos;
            v++;
        }
    } else {
        if (!dirty || !m_PosVB.buffer) {
            if (!cVBMan.m_Alloc(D3DFVF_XYZ, D3DUSAGE_SOFTWAREPROCESSING, sizeof(S_vector), m_numLVertices, m_PosVB,
                    VF_VERTEX, false)) {
                dbgPrintf("litLod::Create() - Error create VertexBuffer for LM !!");
                return false;
            }
        }
        S_vector *pos = (S_vector *)m_PosVB.buffer->m_Lock(m_PosVB.base, BUFFER_LOCK_FLAGS);
        for (int i = m_numLVertices; i--; )
            pos[i] = verts[m_pVI[i].vertex].pos;
        lod::Create(LODC_TEX2 | LODC_POSITIONS | LODC_STATIC, m_numLVertices, pos, sizeof(S_vector), m_pLitUV,
            sizeof(I3D_text_coor), m_pUV, sizeof(I3D_text_coor), mesh->u_ofs, mesh->v_ofs);
    }
    return true;
}

ushort litLod::m_GetLVertex(ushort &vertex, ushort &rect)
{
    VERTEX_INFO *vi = m_pVI;
    for (int i = 0; i < m_numLVertices; i++, vi++) {
        if (vi->vertex == vertex && vi->rect == rect)
            return i;
    }
    dbgPrintf("!! vertex not found GetLVertex() vertex:%d rectangle:%d", vertex, rect);
    return 0;
}

// FUNCTION: LS3DF 0x1002a790
// FUNCTION: LS3DF11 0x10029b10
bool litLod::postProcess(I3D_mesh_level *level, bool loaded)
{
    m_pLM = new LightMap;
    if (!m_pLM) {
        dbgPrintf("!! out of memory  litLod::postLoadProcess()  this:0x%x", this);
        ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
        return false;
    }
    ushort *indices = new ushort[m_numRectangles];
    for (int i = 0; i < m_numRectangles; i++)
        indices[i] = i;
    m_MemSize = 0;
    if (!m_pLM->m_CreateLM(indices, m_pRectangles, m_numRectangles, &m_MemSize)) {
        dbgPrintf("!! can't create LM  litLod::postLoadProcess()  this:0x%x", this);
        delete[] indices;
        return false;
    }
    delete[] indices;
    m_pUV = new I3D_text_coor[m_numLVertices];
    if (!loaded) {
        if (!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, level->NumFaces() * 3, m_IB)) {
            dbgPrintf("!! Out of memory  litLod::postLoadProcess");
            ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
            return false;
        }
    }
    if (!m_pUV || !m_pLitUV) {
        dbgPrintf("!! neklaply kontroly m_pUV:0x%x  m_pLitUV:0x%x  litLod::postLoadProcess()", m_pUV, m_pLitUV);
        return false;
    }
    I3D_text_coor *uv = m_pUV;
    float *lit_uv = (float *)m_pLitUV;
    float su = 1.0f / m_pLM->m_pTexture->m_Width;
    VERTEX_INFO *vi = m_pVI;
    float sv = 1.0f / m_pLM->m_pTexture->m_Height;
    int n = m_numLVertices;
    while (n--) {
        I3D_vertex &vt = level->LockVertices(0)[vi->vertex];
        *uv = vt.tex;
        if (m_numRectangles <= vi->rect) {
            dbgPrintf("!! corrupted lightmap  litLod::postProcess()  m_numRectangles:%d < pVI->rect:%d",
                m_numRectangles, vi->rect);
            return false;
        }
        RECTANGLE_INFO *ri = &m_pRectangles[vi->rect];
        float u = lit_uv[0];
        float v = lit_uv[1];
        if (ri->u < LM_ROTATED_U) {
            *lit_uv++ = (ri->tex_sx - 1) * u * su + ri->u + su * .5;
            *lit_uv = (ri->tex_sy - 1) * v * sv + ri->v + sv * .5;
        } else {
            *lit_uv++ = (ri->tex_sy - 1) * v * su + ri->u - LM_ROTATED_U + su * .5;
            *lit_uv = (ri->tex_sx - 1) * u * sv + ri->v + sv * .5;
        }
        lit_uv++;
        vi++;
        uv++;
    }
    if (!loaded) {
        ushort *indx = (ushort *)m_IB.buffer->Lock(m_IB.base, BUFFER_LOCK_FLAGS);
        int fg_index = 0;
        for (I3D_face_group *fg = level->fgroups; fg; fg_index++, fg = fg->GetNextFGroup()) {
            ushort *rects = m_pPIndex[fg_index];
            int num = fg->GetNumFaces();
            I3D_triface *faces = fg->GetFaces();
            while (num--) {
                ushort rect = *rects;
                *indx++ = m_GetLVertex(faces->vi[0], rect);
                *indx++ = m_GetLVertex(faces->vi[1], rect);
                *indx++ = m_GetLVertex(faces->vi[2], rect);
                faces++;
                rects++;
            }
        }
    }
    return true;
}

// m_AddFGroups colors initialization guard; original accesses at 0x100285e9 and 0x100285fc.
// GLOBAL: LS3DF 0x101b4314
// S13
