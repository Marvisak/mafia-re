#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_object.h"

// The morphs (PS2 I3d_morph.cpp; I3d_morph.cpp): a mesh whose vertices are a weighted sum of its levels. A morph's
// vertices are split into regions, each with a weight for every level; m_pMorphDef holds the levels' positions and
// normals for each region of each lod of the mesh, and the morph sums them into the lod's vertices when the weights
// change (UpdateMorphLod). Class names are PS2's, member names the messages' (m_numLevels, m_numRegions, m_pMorphDef)
// or guesses, the classes' in the messages' style.

// A region's vertices in one lod (PS2 morph_region, 0xc bytes)
struct morph_region {
    morph_region();
    ~morph_region();

    int num_verts;
    ushort *indices;                    // 0x04, the mesh vertex each one moves
    S_vector *verts;                    // 0x08, for each vertex a position and a normal per level, 16-byte aligned
};

// The levels of a morph, shared by its copies (PS2 MorphDef, 0x38 bytes on PC), reference counted
class MorphDef {
    // The morphs share it: morphBase reads the regions, the visuals the bound volume
    friend class morphBase;
    friend class I3D_morph;
    friend class I3D_singlemorph;
public:
    MorphDef(int lods, int regs);
    ~MorphDef();
    int Release();
    void SetBBox(const I3D_bbox &bbox);
    int NumLods() const;                // the three inline in I3d_morph.cpp, which alone reads them
    int NumRegions() const;
    morph_region *GetRegions() const;

private:
    int m_numLods;                      // 0x00
    int m_numRegions;                   // 0x04
    morph_region *m_pRegions;           // 0x08, m_numRegions for each lod
    int m_RefCount;                     // 0x0c
    I3D_bvolume m_BVolume;              // 0x10, the morph's (LoadImageB reads it)
};

// What morphBase::unknown_18 points to (PC only): nothing in LS3DF creates one, the morphs only release it. Its
// objects' types aren't known; Release is their first virtual function, as the mesh levels'.
struct morph_buildinfo {
    I3D_mesh_level *unknown_00[8];
    I3D_mesh_level *unknown_20[16];

    morph_buildinfo();
    ~morph_buildinfo();
};

// morphBase::m_Flags (names guessed; PS2's are other bits, a dirty bit for each lod, 0x10000 and 0x20000)
#define MORPHF_DIRTY 0x1                // the weights changed: UpdateMorphLod moves the vertices
#define MORPHF_LOADED 0x2               // m_pMorphDef holds the levels (LoadImageB, or Duplicate's copy)
#define MORPHF_NO_IMAGE 0x4             // set by the constructor, cleared by LoadImage and Duplicate; nothing tests it

// What a morph is besides its visual (PS2 morphBase, 0x1c bytes on PC): the weights and the levels. The PS2's is
// polymorphic, the PC's isn't. Its destructor is the PS2's BogusDestructor.
class morphBase {
    // The single morph's Duplicate reads a morph's flags
    friend class I3D_singlemorph;
protected:
    morphBase();
public:
    ~morphBase()
    {
        Clear();
    }

    // Frees the weights and the levels
    void Clear();
protected:
    LS3D_RESULT SetWeightB(int region, int level, float weight);
    float GetWeightB(int region, int level) const;
public:
    // m_pNormWeights from m_pWeights: each region's scaled to a sum of 1, or all on the first level if they are all
    // zero
    void NormalizeWeights();
    // Sums the levels of the lod's regions into its vertices, if the weights changed (the second one also into the
    // positions at pos, stride bytes apart: a lod's vertices)
    void UpdateMorphLod(int lod, I3D_mesh_object *mesh);
    void UpdateMorphLod(void *pos, uint stride, int lod, I3D_mesh_object *const mesh);
    // Shares mb's levels and copies its weights
    LS3D_RESULT DuplicateMorphDef(morphBase *const mb);
    void LoadImageB();

protected:
    uint m_Flags;                       // 0x00, MORPHF_*
    int m_numLevels;                    // 0x04
    int m_numRegions;                   // 0x08
    float *m_pWeights;                  // 0x0c, m_numLevels for each region; m_pNormWeights is in the same block
    float *m_pNormWeights;              // 0x10
    MorphDef *m_pMorphDef;              // 0x14
    morph_buildinfo *unknown_18;        // 0x18
};

// A morph (PS2 I3D_morph, 0x238 bytes on PC): an object whose mesh is its own copy of the original's, which the
// weights move
// VTABLE: LS3DF 0x1009c268 I3D_frame
// VTABLE: LS3DF11 0x10099268 I3D_frame
// VTABLE: LS3DF 0x1009c258 I3D_void_interface
// VTABLE: LS3DF11 0x10099258 I3D_void_interface
class I3D_morph : public I3D_object, public morphBase {
    // The driver's CreateVisual makes it
    friend class I3D_driver;
    I3D_morph();
    ~I3D_morph();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
protected:
    virtual void LoadImage();
public:
    // Empty: the vertices stay in local space. The linker folded it with the billboard's (0x10005e30).
    virtual void __stdcall SetSpace(bool world);
private:
    virtual void __stdcall UpdateBoundProc();
public:
    virtual void m_AddFGroups();
    void UpdateLod(void *pos, uint stride, int lod);
    virtual void __stdcall SetMesh(I3D_mesh_object *const m, bool keep_lods);
    virtual int __stdcall NumLevels() const;
    virtual int __stdcall NumRegions() const;
    virtual LS3D_RESULT __stdcall SetWeight(int region, int level, float weight);
    virtual float __stdcall GetWeight(int region, int level) const;
};

// SYNTHETIC: LS3DF 0x10034e90
// SYNTHETIC: LS3DF11 0x10033e90
// I3D_morph::`scalar deleting destructor'
