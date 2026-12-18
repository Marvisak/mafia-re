#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// The weights of a visual's levels and regions (PS2 I3D_void_interface; the parameters' names are the morph's
// messages'). The visuals derive from it, the morphs implement it. Its functions are I3d_visual.cpp's; NumLevels' and
// NumRegions' (return 0) are folded with a DirectShow base class function (0x10087520; 1.1 keeps their copy, below).
// VTABLE: LS3DF 0x1009d108
// VTABLE: LS3DF11 0x1009a108
class I3D_void_interface {
public:
    virtual int __stdcall NumLevels() const;
    virtual int __stdcall NumRegions() const;
    virtual LS3D_RESULT __stdcall SetWeight(int region, int level, float weight);
    virtual float __stdcall GetWeight(int region, int level) const;
};

// What SetShadowMode and SetProjectorMode take (PS2 type; the values' names aren't known). The shadows and projectors
// fall on the visuals with mode 1 or 2; nothing in LS3DF tells 2 from 1.
enum SHADOW_MODE {
    SHADOW_MODE_0,
    SHADOW_MODE_1,                      // the visuals' default
    SHADOW_MODE_2,
};

// I3D_visual::vis_flags (names guessed; BOUND_VALID and INV_MAT_VALID after Insanity3D's VISF_BOUNDS_VALID and
// FRMFLAGS_INV_MAT_VALID)
#define VISF_COLOR_CHANGED 0x4          // a particle's color or transparency changed: m_AddFGroups writes them into
                                        // its lod's vertices
#define VISF_TEXTURE_LOD 0x10           // the level of detail follows the textures loaded and picks only the texture
                                        // (its level's first face group's): the vertices are the first level's, and
                                        // the lighting takes the first lod's cache, not the current one's
#define VISF_NO_MIRROR 0x20             // the mirrors don't reflect it (I3D_mirror::CollectVisuals, its only test; the
                                        // name is a guess)
#define VISF_WORLD_SPACE 0x40          // the vertices are in world space (SetSpace): a move invalidates nothing
#define VISF_AVERAGE_LIGHT 0x80         // the lighting gives every vertex their average color
#define VISF_ZBIAS 0x100                // drawn with a z-bias of 2 (m_DrawAllSortedFG; the 4ds files' depth bias)
#define VISF_SHADOW 0x200               // SHADOW_MODE 1 or 2: shadows fall on it
#define VISF_SHADOW_2 0x400             // SHADOW_MODE 2
#define VISF_OBJECT 0x800               // an I3D_object or derived (a mesh, lods, a transparency): set by its constructor,
                                        // SetMesh and Duplicate, and the mirrors and the rendering cast to I3D_object on it
#define VISF_COL_OPTIONAL 0x1000        // the collision tests leave it out with COLF_SKIP_OPTIONAL (from the file;
                                        // what it marks isn't known)
#define VISF_PROJECTOR 0x2000           // projector mode 1 or 2: projectors fall on it
#define VISF_PROJECTOR_2 0x4000         // projector mode 2
#define VISF_NO_FOG 0x8000              // never fogged (m_DrawAllSortedFG; the 4ds files' "forbid fog")
#define VISF_PROXY 0x10000              // renders the face groups of the visual in m_UserData (the name is a guess)
#define VISF_BOUND_VALID 0x20000        // vis_bound is up to date (UpdateBoundProc)
#define VISF_WBOUND_VALID 0x40000       // vis_bound_w is up to date (UpdateWBoundProc)
#define VISF_DEST_LIGHT_VALID 0x80000   // cleared when the frame moves, tested nowhere, 3.76 too (H&D's name; a guess)
#define VISF_INV_MAT_VALID 0x100000     // inv_matrix is up to date
#define VISF_LOD_CHANGED 0x2000000      // GetObjectLOD changed a VISF_TEXTURE_LOD visual's level
// The flags the visuals' Duplicate copies: all but VISF_COLOR_CHANGED's nibble, VISF_NO_MIRROR, VISF_PROXY and the
// validity bits from VISF_WBOUND_VALID up (VISF_BOUND_VALID stays: vis_bound is copied with it)
#define VISF_DUPLICATE_MASK 0x2ffd0

struct RENDER_FG_HELP_STRUCT;

// A frame with something to render (PS2 I3D_visual, 0x1e0 bytes on PC; I3d_visual.cpp), the base of the visuals the
// driver creates. Its own bound volume is in vis_bound, which the derived classes' UpdateBoundProc computes; the
// frame's bound volume takes its box from there (I3D_frame::UpdateHRBoundVol). PS2's virtual GetVisualType and
// SetBoundBox aren't in LS3DF, and SetBoundVolume isn't virtual on PC.
// VTABLE: LS3DF 0x1009d098 I3D_frame
// VTABLE: LS3DF11 0x1009a098 I3D_frame
// VTABLE: LS3DF 0x1009d088 I3D_void_interface
// VTABLE: LS3DF11 0x1009a088 I3D_void_interface
class I3D_visual : public I3D_frame, public I3D_void_interface {
    // A frame's and the mirror's bound volume updates make its own (UpdateBoundProc); the shadow updates its visual
    friend class I3D_frame;
    friend class I3D_mirror;
    friend class I3D_shadow;
protected:
    I3D_visual();
    ~I3D_visual();

private:
    virtual void UpdateV();
public:
    // Only the derived classes that can move their vertices support a change of space; the others print an error
    virtual void __stdcall SetSpace(bool world);
    virtual void __stdcall SetShadowMode(SHADOW_MODE mode);
    virtual SHADOW_MODE __stdcall GetShadowMode() const;
    virtual void __stdcall SetProjectorMode(SHADOW_MODE mode);
    virtual SHADOW_MODE __stdcall GetProjectorMode() const;
private:
    // Computes vis_bound (PS2 name); the base only marks it valid
    virtual void __stdcall UpdateBoundProc();
public:
    // Empty (PS2 inlines both; the linker folded the copies with other files' empty functions). The original's slots
    // point at a copy among the base classes' functions (0x10088970) and at the scene file's Update (0x1004e970).
    virtual void m_AddFGroups() {}
    virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *help) {}

private:
    // Exported (the decorated name says private)
    __declspec(dllexport) void __stdcall UpdateWBoundProc();

public:
    void SetBoundVolume(const I3D_bvolume &bvol);

    // Insanity3D's name (its GetVisualType1); the game's by reference (see I3D_frame::SetRot)
#ifdef LS3DF_ENGINE
    I3D_VISUAL_TYPE GetVisualType() const
    {
        return visual_type;
    }
#else
    // FUNCTION: GAME 0x47ad70
    const I3D_VISUAL_TYPE &GetVisualType() const
    {
        return visual_type;
    }
#endif

    // The visual's bound volume in world space, updated first if it isn't (the name is a guess; the lighting and the
    // visuals' rendering inline it)
    const I3D_bvolume &GetWBoundVolume()
    {
        if (!(vis_flags & VISF_WBOUND_VALID))
            UpdateWBoundProc();
        return vis_bound_w;
    }

    // The visual's own bound volume, updated first if it isn't (the name is a guess, after GetWBoundVolume; the mirrors
    // inline it)
    const I3D_bvolume &GetBoundVolume()
    {
        if (!(vis_flags & VISF_BOUND_VALID))
            UpdateBoundProc();
        return vis_bound;
    }

#ifdef LS3DF_ENGINE
    // The engine's two, which read the identity matrix: in the game's view of the class (whose code calls neither),
    // their bodies would give every game file a copy of it, where Game.exe has five (I3D/I3d_math.h)
    // The inverse of the world matrix, identity in world space (Insanity3D's name; other files inline it)
    const S_matrix &GetInvMatrix()
    {
        if (vis_flags & VISF_WORLD_SPACE)
            return IdentityMatrix;
        if (!(vis_flags & VISF_INV_MAT_VALID)) {
            vis_flags |= VISF_INV_MAT_VALID;
            inv_matrix.Inverse(GetMatrix());
        }
        return inv_matrix;
    }

    // The matrix the vertices are rendered with: the world matrix, identity in world space (the name is a guess).
    // Defined at I3D.h's end, behind every class, with the face group's accessors: the lit object file's copies of
    // the five come after all of that file's own code, which their offsets in its precompiled header reach only
    // there (tools/autopch.py); the material's alpha accessor comes before them, in its class.
    const S_matrix &GetGeoMatrix();
    // (These lines keep the game's line records below where they were.)




#endif

    S_matrix inv_matrix;                // 0x144, the inverse of the world matrix (identity in world space)
    I3D_bvolume vis_bound_w;            // 0x184, the visual's own, in world space
    I3D_bvolume vis_bound;              // 0x1ac, in local space
    I3D_VISUAL_TYPE visual_type;        // 0x1d4, set by the derived classes
    uint vis_flags;                     // 0x1d8, VISF_*
    float sort_dist;                    // 0x1dc, orders the transparent face groups (CTP_EnumProcFirst sets it for
                                        // every visual; the objects' and the particles' rendering use it)
};

// FUNCTION: LS3DF 0x1005a4f0
// ?UpdateBoundProc@I3D_visual@@EAGXXZ

// FUNCTION: LS3DF11 0x100344f0
// ?UpdateBoundProc@I3D_morph@@EAGXXZ

// FUNCTION: LS3DF11 0x10057e00
// ?NumRegions@I3D_void_interface@@UBGHXZ

// SYNTHETIC: LS3DF 0x1005a350
// SYNTHETIC: LS3DF11 0x10057a10
// I3D_visual::`scalar deleting destructor'
