#pragma once

#include "I3D/I3d_common.h"
#include "I3D/anim/I3d_pose.h"
#include "I3D/mesh/I3d_mesh.h"

// An untransformed vertex with a color, as DrawLines and DrawTriangles pass them (PS2 LVERTEX, D3DFVF_XYZ |
// D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1 without the specular color)
struct LVERTEX {
    float x, y, z;
    uint color;
    float u, v;
};

// A transformed vertex (PS2 TLVERTEX)
struct TLVERTEX {
    float x, y, z, rhw;
    uint color, specular;
    float u, v;
};

// The same with a second pair of texture coordinates, as the objects' lods have them (the names are guesses)
struct LVERTEX2 {
    float x, y, z;
    uint color;
    float u, v;
    float u2, v2;
};

struct TLVERTEX2 {
    float x, y, z, rhw;
    uint color, specular;
    float u, v;
    float u2, v2;
};

// The bytes of a TLVERTEX or TLVERTEX2 the objects' fog pass swaps (SwapBytes): the diffuse color's alpha and
// the specular color's, which holds the vertex fog (FogProcess)
#define TLV_DIFFUSE_ALPHA 0x13
#define TLV_FOG 0x17

// The draws' lists' reserve, out of line where VC6 didn't inline it, after I3d_driver.cpp's functions
// TEMPLATE: LS3DF 0x1001a100
// TEMPLATE: LS3DF11 0x10019c20
// C_list<TLVERTEX>::reserve
// TEMPLATE: LS3DF 0x1001a170
// TEMPLATE: LS3DF11 0x10019c90
// C_list<LVERTEX>::reserve

// The pointer lists' push_back, one copy for every pointer type the linker folded; the original keeps it among
// I3D files written later (0x10041700; 1.1's after BuildAllVBuffers, 0x10062c10, and 1.1 has no list of vertex
// buffers)
// TEMPLATE: LS3DF 0x10041700
// ?push_back@?$C_list@PAVC_VBuffer@@@@QAEXABQAVC_VBuffer@@@Z

// TEMPLATE: LS3DF11 0x10062c10
// ?push_back@?$C_list@PAVI3D_area@@@@QAEXABQAVI3D_area@@@Z

// The frame's empty Tick, folded with the other empty functions of its shape (29 vtables' slots; our PDB names the
// copy after the scene's SetOn, from I3d_singlemesh.cpp to I3d_singlemorph.cpp after Tick itself, in I3d_shadow.cpp
// and render.cpp after the shadow visual's SetOn, in I3d_projector.cpp after vector<ITexture *>::_Destroy, in
// I3d_occluder.cpp and I3d_particle.cpp after Tick itself, in I3d_portal.cpp and from Load.cpp to lightmap.cpp after
// the shadow visual's SetOn); the original keeps the area file's copy
// FUNCTION: LS3DF 0x10005240
// ?Tick@I3D_frame@@UAGXH@Z

// FUNCTION: LS3DF11 0x10051fa0
// ?_Destroy@?$vector@PAVITexture@@V?$allocator@PAVITexture@@@std@@@std@@IAEXPAPAVITexture@@0@Z

// The 3D driver (PS2 I3d_driver.cpp), 0x5c bytes, created by Globals.cpp's BreBre. Its virtual functions are in
// PS2's order; the PC lacks PS2's DeleteReleasedObjects, SetLightness, SetTransparency, GetHRBbox and GetHRBboxEx,
// and its Render takes the scene only.
// VTABLE: LS3DF 0x1009b830
// VTABLE: LS3DF11 0x10098830
class I3D_driver {
    // The engine's static object (Globals.cpp) makes it; each keeps itself (the light maps their textures) in the
    // driver's lists, and an emitter takes its number
    friend class BreBre;
    friend class I3D_scene;
    friend class I3D_sound;
    friend class I3D_landscape;
    friend class I3D_emitor;
    friend class LightMap;
    I3D_driver();
    ~I3D_driver();

public:
    virtual LS3D_RESULT __stdcall Init(uint flags);
    virtual LS3D_RESULT __stdcall Close();
    virtual void __stdcall Tick(int time);
    virtual int __stdcall GetTickTime() const;
    virtual LS3D_RESULT __stdcall GetStats(I3DSTATSINDEX index, void *data);
    virtual LS3D_RESULT __stdcall SetState(I3D_RENDERSTATE state, int value);
    virtual int __stdcall GetState(I3D_RENDERSTATE state) const;
    virtual LS3D_RESULT __stdcall Render(I3D_scene *const scene);
    // The debugging draws: the alphas are transparencies (0 opaque), DrawBox's has the lines' in its high byte
    virtual void __stdcall DrawPoint(const S_vector &pos, const S_vector &color, uint alpha);
    virtual void __stdcall DrawPoint2D(int x, int y, const S_vector &color, uint alpha);
    virtual void __stdcall DrawLine(const S_vector &from, const S_vector &to, const S_vector &color, uint alpha);
    virtual void __stdcall DrawLines(const S_vector *verts, uint num_verts, const ushort *indx, uint num_indx,
        const S_vector &color, uint vstride, uint alpha);
    virtual LS3D_RESULT __stdcall DrawTriangles(const void *verts, uint num_verts, const ushort *indx, uint num_indx,
        const S_vector &color, uint vstride, uint flags, const I3D_text_coor *tx);
    virtual void __stdcall DrawCircle2D(const S_vector2 &pos, float radius, const S_vector &color, int num_segments,
        uint alpha);
    virtual void __stdcall DrawText(const S_vector &pos, const char *text, uchar alpha, float size);
    virtual void __stdcall DrawText2D(int x, int y, const char *text, uchar alpha, float size);
    virtual void __stdcall DrawSprite(const S_vector &pos, I3D_material *const mat, uchar alpha, float size);
    virtual void __stdcall DrawBox(const I3D_bbox &bbox, const S_vector *line_color, const S_vector *fill_color,
        ushort alpha);
    virtual void __stdcall DrawSphere(const S_matrix &m, const I3D_bsphere &bsphere, const S_vector &color,
        ushort alpha);
    virtual I3D_visual *__stdcall CreateVisual(I3D_VISUAL_TYPE type);
    virtual I3D_frame *__stdcall CreateFrame(I3D_FRAME_TYPE type);
    virtual I3D_material *__stdcall CreateMaterial();
    virtual I3D_anim_material *__stdcall CreateAnimMaterial();
    virtual I3D_triface *__stdcall CreateTrifaceArray(int num);
    virtual I3D_face_group *__stdcall CreateFaceGroup();
    virtual I3D_mesh_level *__stdcall CreateMeshLevel();
    virtual I3D_mesh_object *__stdcall CreateMesh();
    virtual I3D_animation_set *__stdcall CreateAnimationSet();
    virtual I3D_pose *__stdcall CreatePose();
    virtual I3D_pose_set *__stdcall CreatePoseSet();
    virtual const char *__stdcall FrameType2String(I3D_FRAME_TYPE type) const;
    virtual const char *__stdcall VisualType2String(I3D_VISUAL_TYPE type) const;
    virtual LS3D_RESULT __stdcall EnumVisualTypes(I3D_ENUMVISUALPROC *const proc, bool all) const;
    virtual I3D_frame *__stdcall FindFrameFast(I3D_scene *const scene, const char *name) const;
    virtual void __stdcall OptimalizeFastFindData();
    virtual LS3D_RESULT __stdcall EnumFFTree(I3D_ENUMPROC *proc, uint context) const;
    virtual void __stdcall DeleteFromSceneTickList(I3D_frame *frame);
    virtual void __stdcall DeleteFromAllShadows(I3D_frame *frame);
    virtual void __stdcall DeleteFromAllTargets(I3D_frame *frame);
    virtual void __stdcall BuildAllVBuffers(I3D_scene *scene);
    // PS2 name. Empty on PS2 and PC: the original's copy is folded with an empty function of the DirectShow base
    // classes (0x10087ec0). The buffer managers call it whenever they create or release a buffer.
    virtual void __stdcall m_RecomputeUsedVRAM();

private:
    // PC only: a material whose texture is one of LS3DF's bitmaps (Insanity3D's GetIcon), and the shadow textures'
    // rasterizer (names guessed), which fills a texture with the shadow's triangles, projected onto the box (x, y, -,
    // x2, y2)
    I3D_material *m_GetSysIconFromRes(uint res_id);
    void m_DrawFilledTrianglesSW(const int *verts, const ushort *indx, uint num_faces, void *dst, int pitch);
    void m_DrawFilledTrianglesSW_BYTE(const int *verts, const ushort *indx, uint num_faces);
public:
    LS3D_RESULT m_CreateShadowTexture(const float *verts, uint num_verts, const ushort *indx, uint num_faces,
        ITexture *const texture, const float *box);

    // The fast find tree's search for a frame, which remembers the parent it came from in pFFLastUp_ (PS2 name, with
    // its underscore). The frames' code calls it.
    I3D_frame *FindFrameFast_(const char *name, I3D_frame *frame);

private:
    // render.cpp (PS2 names)
    LS3D_RESULT initRender();
    void closeRender();
    void m_DrawAllSortedFG();

    // The fast find tree's rebuild (PS2 name)
    void OFFD_RebuildBranchOfFFTree_(I3D_frame **branch, int first, int num);

public:
    // For the code outside the class and its friends: the game's emitters take their number as the engine's do
    // (the names are guesses)
    const C_list<I3D_sound *> &GetSounds() const { return sounds; }
    const C_list<I3D_scene *> &GetScenes() const { return scenes; }
    const ushort &GetNextEmitorId() const { return next_emitor_id; }
    void SetNextEmitorId(ushort v) { next_emitor_id = v; }

private:
    uint init_flags;                    // 0x04, Init's
    C_list<ITexture *> textures;        // 0x08, the loader's
    C_list<I3D_landscape *> landscapes; // 0x18, the landscapes' constructor and destructor keep it
    C_list<I3D_sector *> sectors;       // 0x28
    C_list<I3D_sound *> sounds;         // 0x38, CreateFrame's
    C_list<I3D_scene *> scenes;         // 0x48, CreateFrame's
    ushort next_emitor_id;              // 0x58, each emitter takes the next for its id, the game's particle emitters
                                        // too (the name is ours)
};

// A base class function whose folded copy our map lists under an engine object is left out of library_strmbase.h by
// crtannotate and gets a marker here. Which object our map lists a folded copy under changes with the link
// (CBaseRenderer::OnStopStreaming's (0x10088960), folded with CBaseFilter::GetSetupData, was IShow.cpp's until
// I3d_interpolator.cpp, again from I3d_area.cpp to I3d_animation.cpp, from I3d_material.cpp to I3d_sound.cpp, from
// I3d_morph.cpp to I3d_singlemorph.cpp and from i3d_collision.cpp to I3d_shadow.cpp; CBaseRenderer::OnRenderEnd's
// (0x10087ec0), folded with I3D_driver::m_RecomputeUsedVRAM, the driver's until I3d_model.cpp, from I3d_target.cpp to
// I3d_area.cpp, from I3d_material.cpp to I3d_mirror.cpp, from I3d_singlemorph.cpp to i3d_collision.cpp and in
// I3d_shadow.cpp, and with I3D_land_patch::m_RenderFGroup I3d_landscape.cpp's in that file, from I3d_morph.cpp to
// I3d_singlemesh.cpp and from I3d_projector.cpp to render.cpp; CBasePin::EndOfStream's I3d_visual.cpp's until then;
// CBasePin::CompleteConnect's (0x10087520), folded with I3D_void_interface::NumLevels and NumRegions, I3d_visual.cpp's
// from I3d_sector.cpp to I3d_area.cpp, again from clipping.cpp's CheckClipFaces, a function the linker drops, to
// I3d_pose.cpp, from I3d_morph.cpp to I3d_shadow.cpp and since I3d_particle.cpp; OnRenderEnd's again from
// I3d_portal.cpp to I3d_particle.cpp, OnStopStreaming's in I3d_portal.cpp only, and both again from lightmap.cpp to
// Load5ds.cpp, where CompleteConnect's went back to the base classes; with I3d_lit_object.cpp all three are the base
// classes' again), so after a new file or function rerun crtannotate and move such markers here or back. With the
// material's setters all three are engine objects' again, and so is 1.1's copy of CBasePin::Run's group
// (0x10087c60); the names are the ones our PDB keeps (tools/foldfix.py).
// LIBRARY: LS3DF 0x10087520
// ?NumLevels@I3D_void_interface@@UBGHXZ

// LIBRARY: LS3DF 0x10087ec0
// ?m_RenderFGroup@I3D_land_patch@@UAEXPAURENDER_FG_HELP_STRUCT@@@Z

// LIBRARY: LS3DF 0x10088960
// ?GetSetupData@CBaseFilter@@UAEPAU_AMOVIESETUP_FILTER@@XZ

// LIBRARY: LS3DF11 0x10087c60
// ?Run@CBasePin@@UAEJ_J@Z

// The function-local statics of I3d_driver.cpp: VC6 puts a function's static into the PDB as a module-level symbol
// with its plain name, where reccmp doesn't look for one, so by-name markers match them. FrameType2StringFunc's
// buffer comes first, VisualType2String's second.

// m_CreateShadowTexture's list of the points in texture coordinates, its guard and the destructor its first call
// registers with atexit. VC6 numbers the last two per file (after the zero vector's three numbers and one for
// <vector>'s template static, through I3D/mesh/I3d_anim_material.h), so the names hold only while no other file has
// them. Open: both hash by the function's decorated name (tools/bsshash.py), and the 3.76 engine's name
// (target/LS3D.dll) with these parameters puts the list in bucket 7, where the original has it between TLVertList
// (550) and OFFD_ListSize (616), as the name RenderShadowTexture did; 3.76's own parameters give 23, protected 290,
// private 848. So 1.2's function had another name or signature. The guard's place in the original's .bss, between
// IconMaterialList (748) and driverTickTime (853), is $S23, $S26, $S32 or $S36 under this name; ours, $S24, is 249.
// GLOBAL: LS3DF 0x100bfc88
// GLOBAL: LS3DF11 0x100bcda8
// points

// GLOBAL: LS3DF 0x100bffc0
// GLOBAL: LS3DF11 0x100bd0e0
// $S24

// SYNTHETIC: LS3DF 0x100165e0
// SYNTHETIC: LS3DF11 0x10016100
// $E25

// The destructor the driver's thunk registers for IconMaterialList (by name: see the scene's)
// SYNTHETIC: LS3DF 0x10015560
// SYNTHETIC: LS3DF11 0x10015080
// $E10

// And those for TLVertList and LVertList
// SYNTHETIC: LS3DF 0x100155b0
// SYNTHETIC: LS3DF11 0x100150d0
// $E15

// SYNTHETIC: LS3DF 0x10015600
// SYNTHETIC: LS3DF11 0x10015120
// $E20

// DrawSphere's matrix
// GLOBAL: LS3DF 0x100afc28
// GLOBAL: LS3DF11 0x100acd48
// m

// GLOBAL: LS3DF 0x100af8e8
// GLOBAL: LS3DF11 0x100aca08
// str

// GLOBAL: LS3DF 0x100bffa8
// GLOBAL: LS3DF11 0x100bd0c8
// si

// GLOBAL: LS3DF 0x100bffc8
// GLOBAL: LS3DF11 0x100bd0e8
// str
