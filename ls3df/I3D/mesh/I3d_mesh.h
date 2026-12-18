#pragma once

#include "I3D/I3d_common.h"

// A mesh's levels of detail (I3D_mesh_object::levels, the objects' and lit objects' lods)
#define I3D_MAX_LODS 10

// The animated material (PS2 I3D_anim_material) holds its frames in std::vectors: I3D/mesh/I3d_anim_material.h
class I3D_anim_material;

// The meshes (PS2 I3d_mesh.cpp; I3d_mesh.cpp): an object's mesh has up to 10 levels of detail, each a vertex buffer and
// a chain of face groups, one per material, each an index buffer. The buffers are blocks of the vertex and index buffer
// managers' (VBManager.h, IBManager.h). Class and function names are PS2's unless noted.

class I3D_face_group;

// A mesh's vertex (PS2 name): D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1
struct I3D_vertex {
    S_vector pos;
    S_vector normal;
    I3D_text_coor tex;
};

#define I3D_VERTEX_FVF (D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1)

// What the meshes' GetStats fill in (PC only, names guessed)
struct I3D_stats_mesh {
    uint size;                          // of the mesh's object
    uint num_vertices;
    uint vertex_bytes;
    uint num_faces;
    uint face_bytes;
};

// A face group: a material's triangles of a mesh level (0x1c bytes on PC). Its destructor is I3d_mesh.cpp's.
// VTABLE: LS3DF 0x1009bfe0
// VTABLE: LS3DF11 0x10098fe0
class I3D_face_group {
    // The driver's CreateFaceGroup makes it, a level's Duplicate too
    friend class I3D_driver;
    friend class I3D_mesh_level;
    I3D_face_group();
    ~I3D_face_group();
public:

    virtual void __stdcall SetMaterial(I3D_material *const mat);
    // A copy of the faces, NULL to free them (PC only, the name is a guess)
    virtual void __stdcall SetFaces(I3D_triface *const faces, int num);
    // Returns the new faces, locked
    virtual I3D_triface *__stdcall CreateFaces(int num);
    // Locks the faces (PS2 GetFaces takes a lock flag)
    virtual I3D_triface *__stdcall GetFaces() const;
    // PC only, the name is a guess
    virtual void __stdcall UnlockFaces() const;
    virtual LS3D_RESULT __stdcall Duplicate(I3D_face_group *const fg);
    // Gives the face group a material of its own if the material is shared (PC only)
    virtual LS3D_RESULT __stdcall DetachMaterial();

    I3D_material *material;             // 0x04
    int num_faces;                      // 0x08
    I3D_face_group *next;               // 0x0c, the level's next one
    COMPLETE_IB_STRUCT ib;              // 0x10

#ifdef LS3DF_ENGINE // the members by reference (the names are guesses), the engine's defined at I3D.h's end
    I3D_material *const &GetMaterial() const;
    const int &GetNumFaces() const; I3D_face_group *const &GetNextFGroup() const;
#else
    I3D_material *const &GetMaterial() const
    {
        return material;
    }

    // The game's copy of GetMaterial is annotated in I3D.h. The game's view has the bodies in the class, on these
    // lines (their line records), where the engine's come behind every class: see I3D.h.
    const int &GetNumFaces() const
    {
        return num_faces;
    }



    I3D_face_group *const &GetNextFGroup() const
    {
        return next;
    }
#endif
};
// SYNTHETIC: LS3DF 0x10030960
// SYNTHETIC: LS3DF11 0x1002fb70
// I3D_face_group::`scalar deleting destructor'

// I3D_mesh_level::mesh_flags (names guessed; the bits come from the face groups' materials, see AddFGroup)
#define MESHF_ENVMAP_MODE 0x7           // a material's MATF_ENVMAP_MODE value: EnvProcess's mode
#define MESHF_ENVMAP 0x8                // a material has an environment map: the lods have a second pair of coordinates
#define MESHF_TEXTURE 0x10              // a material has a texture
#define MESHF_KEEP_DIFFUSE 0x20         // a material has MATF_KEEP_DIFFUSE

// MESHF_ENVMAP_MODE's values, EnvProcess' modes (the names are guesses; the 4ds format's community names call 1, 2 and
// 4 reflect along y, project along y and project along z)
#define ENVMODE_REFLECT_Z 0             // a sphere map of the reflected view, around z, v flipped
#define ENVMODE_REFLECT_Y 1             // around y
#define ENVMODE_PROJECT_Y 2             // the world position's x and z, scaled by RS_ENVMAP_SCALE
#define ENVMODE_PROJECT_X 3             // y and z
#define ENVMODE_PROJECT_Z 4             // x and y
#define ENVMODE_DUMMY 5                 // the position in a dummy's box (the billboard's env_dummy), clamped

// I3D_mesh_level::LockVertices' flags
#define I3DMESHLOCK_READONLY 0x1        // D3DLOCK_READONLY

// A mesh level: a level of detail's vertices and face groups (0x44 bytes on PC), reference counted. Its destructor is
// I3d_mesh.cpp's.
// VTABLE: LS3DF 0x1009bffc
// VTABLE: LS3DF11 0x10098ffc
class I3D_mesh_level {
    // The driver's CreateMeshLevel makes it
    friend class I3D_driver;
    I3D_mesh_level();
public:
    ~I3D_mesh_level();

    // Moves the vertices and the bound box (nothing calls it)
    void Shift(const S_vector &offset);

    virtual int __stdcall Release();
    // I3DMESHLOCK_*
    virtual I3D_vertex *__stdcall LockVertices(uint flags);
    virtual void __stdcall UnlockVertices();
    virtual LS3D_RESULT __stdcall Duplicate(I3D_mesh_level *const level);
    virtual uint __stdcall NumFaces() const;
    virtual I3D_face_group *__stdcall GetFGroup(int index);
    // PC only, the name is a guess
    virtual LS3D_RESULT __stdcall GetStats(I3D_stats_mesh &stats) const;
    // At the chain's end if last, or if the material is transparent, else at its start
    virtual void __stdcall AddFGroup(I3D_face_group *const fg, bool last);
    virtual LS3D_RESULT __stdcall SetVertexMesh(I3D_vertex *const verts, int num);
    // Returns the new vertices, locked
    virtual I3D_vertex *__stdcall CreateVertexMesh(int num);
    virtual void __stdcall UpdateBBox();

    int ref;                            // 0x04
    int num_vertices;                   // 0x08
    COMPLETE_VB_STRUCT vb;              // 0x0c
    uint num_fgroups;                   // 0x18
    I3D_face_group *fgroups;            // 0x1c
    I3D_bbox bbox;                      // 0x20
    float lod_dist;                     // 0x38, the squared distance up to which the level is rendered (GetObjectLOD)
    uint mesh_flags;                    // 0x3c, MESHF_*
    float env_scale;                    // 0x40, the environment map's (EnvProcess), 2 * sqrt(2) by default

    // The flags (the name is a guess; the visuals' m_AddFGroups read them through it, which their inlining shows)
    // Returns a reference: by value, VC6 loads the flags at the start of the inlined lod::Create call in the visuals'
    // m_AddFGroups; by reference it reads them where the argument is pushed (mov dl, byte ptr [eax + 0x3c]; mov ecx,
    // [eax + 8]; test dl, 8), and the first Lock's push_back stays out of line, as in the original (the object's,
    // morph's, particles', single mesh's and billboard's m_AddFGroups).
    const uint &GetFlags() const
    {
        return mesh_flags;
    }

    // The name is ours; defined behind the class, where the game's copy is
    const uint &NumFGroups() const;
};

// FUNCTION: GAME 0x47ad50
inline const uint &I3D_mesh_level::NumFGroups() const
{
    return num_fgroups;
}

// A mesh: up to 10 levels of detail and their bound volume (0x6c bytes on PC), reference counted. Its destructor is
// I3d_mesh.cpp's.
// VTABLE: LS3DF 0x1009c030
// VTABLE: LS3DF11 0x10099030
class I3D_mesh_object {
    // The driver's CreateMesh makes it
    friend class I3D_driver;
    I3D_mesh_object();
public:
    ~I3D_mesh_object();

    virtual int __stdcall Release();
    virtual I3D_mesh_level *__stdcall GetLOD(int index) const;
    virtual LS3D_RESULT __stdcall SetLOD(I3D_mesh_level *const level, int index);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_mesh_object *const mesh);
    // PC only, the name is a guess
    virtual LS3D_RESULT __stdcall GetStats(I3D_stats_mesh &stats) const;
    virtual void __stdcall UpdateBoundVolume();
    // Every face group's DetachMaterial (PC only, the name is a guess)
    virtual LS3D_RESULT __stdcall DetachAllMaterials();
    // Whether the meshes have as many levels with as many vertices (PC only, the name is a guess)
    virtual bool __stdcall IsCompatible(I3D_mesh_object *const mesh) const;

    void AddRef()
    {
        ref++;
    }

    // Moves the levels and the bound volume (nothing calls it)
    void Shift(const S_vector &offset);

    // The name is ours; defined behind the class, where the game's copy is
    const uint &NumLODs() const;

    int ref;                            // 0x04
    uint num_lods;                      // 0x08
    I3D_mesh_level *levels[I3D_MAX_LODS]; // 0x0c
    I3D_bvolume bvol;                   // 0x34
    float u_ofs, v_ofs;                 // 0x5c, added to the texture coordinates (lod::Create)
    float env_u_ofs, env_v_ofs;         // 0x64, to the environment map's (EnvProcess)
};

// FUNCTION: GAME 0x47ad60
inline const uint &I3D_mesh_object::NumLODs() const
{
    return num_lods;
}
