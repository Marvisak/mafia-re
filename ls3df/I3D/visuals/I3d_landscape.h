#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"
#include "I3D/visuals/I3d_visual.h"

// The landscape (PC only; I3d_landscape.cpp) is Bryan Turner's ROAM demo ("ROAM Simplistic Implementation", January
// 2000, from his Gamasutra article on ROAM) in the engine's classes: a height map of bytes, MAP_SIZE on a side, in
// NUM_PATCHES_PER_SIDE patches a side, each a pair of binary triangle trees that a frame splits from a pool of nodes.
// The demo's names are kept where the roles agree; the PC's additions have guessed names.
#define MAP_SIZE 1024
#define NUM_PATCHES_PER_SIDE 16
#define PATCH_SIZE (MAP_SIZE / NUM_PATCHES_PER_SIDE)
// The nodes for all patches' trees (the demo has 25000)
#define POOL_SIZE 50000
// The depth of a patch's variance trees
#define VARIANCE_DEPTH 9

// A triangle of a patch's trees: its children once split, and the triangles across its three edges (the demo's)
struct TRI_TREE_NODE {
    TRI_TREE_NODE *LeftChild;
    TRI_TREE_NODE *RightChild;
    TRI_TREE_NODE *BaseNeighbor;
    TRI_TREE_NODE *LeftNeighbor;
    TRI_TREE_NODE *RightNeighbor;
};

// A square of the landscape (the demo's Patch, 0x620 bytes; I3D_VISUAL_LANDPATCH): a visual whose leaves the
// landscape's Render draws. The virtual functions after the visual's are the demo's, in its order. The PC's has no
// visibility flag (the landscape tests m_RenderNumber) and no SetVisibility.
// VTABLE: LS3DF 0x1009bb48 I3D_frame
// VTABLE: LS3DF11 0x10098b48 I3D_frame
// VTABLE: LS3DF 0x1009bb38 I3D_void_interface
// VTABLE: LS3DF11 0x10098b38 I3D_void_interface
class I3D_land_patch : public I3D_visual {
    // The driver's CreateVisual and the landscape make it
    friend class I3D_driver;
    friend class I3D_landscape;
protected:
    I3D_land_patch();
    ~I3D_land_patch();

public:
    // Draws nothing. Not in the class: LINK folds an identical function only with others of its kind, in-class or
    // out of line, and the original's slot points at the copy of the out-of-line ones (0x10087ec0, with
    // I3D_driver::m_RecomputeUsedVRAM), not at the visual's (0x1004e970). The original keeps the base classes' copy of
    // the group; which one our linker keeps changes with the link (see the markers of folded base class functions).
    virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *help);

    TRI_TREE_NODE *GetBaseLeft()
    {
        return &m_BaseLeft;
    }

    TRI_TREE_NODE *GetBaseRight()
    {
        return &m_BaseRight;
    }

    char isDirty()
    {
        return m_VarianceDirty;
    }

    virtual void m_Init(int heightX, int heightY, int worldX, int worldY, uchar *hMap);
    virtual void m_Reset();
    virtual void m_Tessellate();
    virtual void m_Render();
    virtual void m_ComputeVariance();

    virtual void m_Split(TRI_TREE_NODE *tri);
    virtual void m_RecursTessellate(TRI_TREE_NODE *tri, int leftX, int leftY, int rightX, int rightY, int apexX, int apexY,
        int node);
    virtual void m_RecursRender(TRI_TREE_NODE *tri, int leftX, int leftY, int rightX, int rightY, int apexX, int apexY);
    virtual uchar m_RecursComputeVariance(int leftX, int leftY, uchar leftZ, int rightX, int rightY, uchar rightZ,
        int apexX, int apexY, uchar apexZ, int node);

private:
    uchar *m_HeightMap;                 // 0x1e0, at the patch's corner in the landscape's map
    int m_WorldX, m_WorldY;             // 0x1e4, the patch's place in the map
    uchar m_VarianceLeft[1 << VARIANCE_DEPTH]; // 0x1ec, by node, one more than the variance
    uchar m_VarianceRight[1 << VARIANCE_DEPTH]; // 0x3ec
    uchar *m_CurrentVariance;           // 0x5ec, the tree's whose triangle is being worked on
    uchar m_VarianceDirty;              // 0x5f0, the variance trees are to be computed
    TRI_TREE_NODE m_BaseLeft;             // 0x5f4, the trees' roots
    TRI_TREE_NODE m_BaseRight;            // 0x608
    ITexture *texture;                  // 0x61c, rendered with; nothing in LS3DF sets it
};

// SYNTHETIC: LS3DF 0x1001efa0
// SYNTHETIC: LS3DF11 0x1001eac0
// I3D_land_patch::`scalar deleting destructor'

// A landscape (the demo's Landscape, 0x62144 bytes; FRAME_LANDSCAPE): its patches are its children. The driver keeps
// the landscapes in a list, and its Render resets, tessellates and renders each in turn.
// VTABLE: LS3DF 0x1009bbe8
// VTABLE: LS3DF11 0x10098be8
class I3D_landscape : public I3D_frame {
    // The driver's CreateFrame makes it
    friend class I3D_driver;
    I3D_landscape();
    ~I3D_landscape();

public:
    // Takes the height map, loads the textures, makes the patches and the vertex buffer. With size 0, name is the map,
    // which the landscape keeps; otherwise the map's file, MAP_SIZE + 1 bytes on a side, read whole (size isn't used
    // otherwise; the names are guesses).
    virtual void __stdcall Open(const char *name, uint size);

    // The height at a place of the map (the name is a guess). Out of line for the vtable, after the file's $E for the
    // zero vector.
    // FUNCTION: LS3DF 0x100201d0
    // FUNCTION: LS3DF11 0x1001fd00
    virtual uchar __stdcall GetHeight(int x, int y)
    {
        return m_HeightMap[y * MAP_SIZE + x];
    }

    // A node from the pool, NULL when it is used up. The pool and its count are the file's globals, not the demo's
    // static members: VC6 gives each static data member declared in a header one of the $E numbers of every file
    // that includes it, which would rename the other files' $Es.
    static TRI_TREE_NODE *m_AllocateTri();

    // Not virtual, unlike the demo's
    void m_Reset();
    void m_Tessellate();
    void m_Render();

private:
    I3D_land_patch m_Patches[NUM_PATCHES_PER_SIDE][NUM_PATCHES_PER_SIDE]; // 0x140
    uchar *m_HeightMap;                 // 0x62140, Init's
};

// SYNTHETIC: LS3DF 0x1001fca0
// SYNTHETIC: LS3DF11 0x1001f7d0
// I3D_landscape::`scalar deleting destructor'

// The initializer of I3d_landscape.cpp's gViewPos, empty (S_vector's constructor is): the third $E5 in link order,
// after I3d_frame.cpp's
// SYNTHETIC: LS3DF 0x1001ef60
// SYNTHETIC: LS3DF11 0x1001ea80
// $E5

// 1.1's linker kept I3d_landscape.cpp's copy of the empty `ret 4` group (I3D_land_patch::m_RenderFGroup, folded with
// CBaseRenderer::OnRenderEnd, I3D_driver::m_RecomputeUsedVRAM and others), where 1.2's kept the base classes'
// (0x10087ec0): by the name our PDB keeps, which crtannotate then leaves out of library_strmbase_1_1.h
// FUNCTION: LS3DF11 0x1001f6d0
// ?m_RenderFGroup@I3D_land_patch@@UAEXPAURENDER_FG_HELP_STRUCT@@@Z
