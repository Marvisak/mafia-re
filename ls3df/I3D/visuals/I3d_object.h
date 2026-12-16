#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_visual.h"
#include "I3D/mesh/I3d_mesh.h"

// lod::Create's flags (PC only, the names are guesses). The low bits are the vertices' layout, which SetUV takes too.
#define LODC_FORMAT 0x7
#define LODC_TEX1 0x1                   // one pair of texture coordinates (LVERTEX, TLVERTEX)
#define LODC_TEX2 0x2                   // two (LVERTEX2, TLVERTEX2): the environment map's or the lightmap's
#define LODC_TEX2_HWTL 0x4              // two, with hardware T&L only (the lit objects' lightmaps)
#define LODC_POSITIONS 0x100            // the positions copied in (with hardware T&L; else ProcessVertices writes them)
#define LODC_SOFTWARE 0x200             // D3DUSAGE_SOFTWAREPROCESSING, with hardware T&L
#define LODC_STATIC 0x400               // without D3DUSAGE_DYNAMIC

// An object's lighting state for one of its mesh's levels (PC only; the object file's "lod::Create()" names the
// class): its own vertex buffer, which the object renders from
// VTABLE: LS3DF 0x1009c3d8
// VTABLE: LS3DF11 0x100993d8
class lod {
public:
    lod();
    virtual ~lod();

    // Copies the texture coordinates at uv (stride bytes apart, offset by u_ofs and v_ofs) into the vertices of format
    // LODC_TEX1 or LODC_TEX2 (one or two coordinate pairs), as HWCAPS_HWTL lays them out (the name is a guess)
    void UpdateUV(uint format, int num, const I3D_text_coor *uv, uint stride, float u_ofs, float v_ofs);

    // Gives the lod a vertex buffer of the format (LODC_FORMAT) if it has none, and fills in the positions
    // (LODC_POSITIONS) and texture coordinates given; false if out of memory
    bool Create(uint flags, uint num, const S_vector *pos, uint pos_stride, const I3D_text_coor *uv, uint uv_stride,
        const I3D_text_coor *uv2, uint uv2_stride, float u_ofs, float v_ofs);

    uint lights_changed;                // 0x04, the sector's lights_changed when it was lit, -1
    uint update_count;                  // 0x08, the object's update_count then, -1
    uint light_key;                     // 0x0c, LightingProcess' key of the lights it was lit by, -1
    COMPLETE_VB_STRUCT vb;              // 0x10
    float u_ofs, v_ofs;                 // 0x1c, SetUV's
    float env_u_ofs, env_v_ofs;         // 0x24, the mesh's when its environment map was computed
    bool dirty;                         // 0x2c, to update (I3D_object::UpdateVertices)
    bool alpha_dirty;                   // 0x2d, the alpha changed (SetTransparency; the name is a guess)
    uchar alpha;                        // 0x2e, of the colors LightingProcess wrote, 0xff
};

// SYNTHETIC: LS3DF 0x10036cb0
// SYNTHETIC: LS3DF11 0x10035a10
// lod::`scalar deleting destructor'

// A visual made of a mesh (PS2 I3D_object, 0x21c bytes on PC; I3d_object.cpp): a level of the mesh is rendered from a
// lod of the object's own. Its billboards, lens flares, single meshes, morphs, particles and lit objects derive from it.
// VTABLE: LS3DF 0x1009c348 I3D_frame
// VTABLE: LS3DF11 0x10099348 I3D_frame
// VTABLE: LS3DF 0x1009c338 I3D_void_interface
// VTABLE: LS3DF11 0x10099338 I3D_void_interface
class I3D_object : public I3D_visual {
    // The driver's CreateVisual makes it
    friend class I3D_driver;
protected:
    I3D_object();
    ~I3D_object();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
protected:
    virtual void LoadImage();
public:
    virtual void __stdcall SetSpace(bool world);
private:
    virtual void m_AddFGroups();
    virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *help);
public:
    // keep_lods keeps the lods if the meshes are compatible
    virtual void __stdcall SetMesh(I3D_mesh_object *const m, bool keep_lods);
    // Gives the object a copy of its mesh if the mesh is shared
    virtual LS3D_RESULT __stdcall DetachMesh();
    // Marks the lods to update (PS2 names; VC6 puts the second at the first's slot)
    virtual void __stdcall UpdateVertices();
    virtual void __stdcall UpdateVertices(int index);
    virtual void __stdcall SetLightness(float l);
    virtual void __stdcall SetTransparency(float t);
    // Has the lods lit again (PC only; Insanity3D's name for the same, which returns early without a mesh too)
    virtual void __stdcall ResetLightInfo();
    // A lod's vertices, locked (PC only, the name is a guess; the flags aren't used)
    virtual uchar *__stdcall LockVertices(int index, uint flags);

protected:
    // Like SetTransparency, for fade (PC only, the name is a guess)
    void m_SetLastLodDistTransparency(float f);

public:
    // Insanity3D's name; the game's by reference (see I3D_frame::SetRot)
#ifdef LS3DF_ENGINE
    I3D_mesh_object *GetMesh() const
    {
        return mesh;
    }
#else
    // FUNCTION: GAME 0x47ad80
    I3D_mesh_object *const &GetMesh() const
    {
        return mesh;
    }
#endif

    // The level the visual's mesh is rendered at, the first with VISF_TEXTURE_LOD (the name is a guess). The shadows'
    // receivers read it through this: written out, VC6 reads the flags once for two uses where the original reads
    // them again.
    int GetMeshLOD() const
    {
        return vis_flags & VISF_TEXTURE_LOD ? 0 : cur_lod;
    }

    I3D_mesh_object *mesh;              // 0x1e0
    lod *lods[I3D_MAX_LODS];            // 0x1e4, one per level of the mesh
    uint cur_lod;                       // 0x20c
    float lightness;                    // 0x210, scales the lights (PS2 SetLightness)
    float transparency;                 // 0x214, 1.0 opaque
    float fade;                         // 0x218, scales the transparency (the name is a guess)
};

// SYNTHETIC: LS3DF 0x10036820
// SYNTHETIC: LS3DF11 0x10035580
// I3D_object::`scalar deleting destructor'
