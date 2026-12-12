#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_shadow.h"
#include "I3D/visuals/I3d_visual.h"
#include "I3D/render/render_lists.h"

// What SetMode takes (PS2 type; the values' names are guesses). The low two bits choose the blending, 0 adding the
// texture (D3DBLEND_ONE, ONE) and the others blending it by its alpha; the next ones how the projection fades with the
// depth in the projector's volume: not at all (0), from the projector out (4) or from the middle out (8). Fading, an
// added projection darkens its color, a blended one its alpha. 2, 3, 6 and 7 blend without a fade.
enum PROJECTOR_MODE {
    PROJECTOR_MODE_ADD,
    PROJECTOR_MODE_BLEND,
    PROJECTOR_MODE_ADD_FADE = 4,
    PROJECTOR_MODE_BLEND_FADE,
    PROJECTOR_MODE_ADD_FADE_MID = 8,
    PROJECTOR_MODE_BLEND_FADE_MID,
};

// MakeProjection's flags (the names are guesses)
#define PROJF_OMNI_SECTOR 0x2           // without a frame, the scene's omni sector too
#define PROJF_NO_MODELS 0x4             // not into models
#define PROJF_OWN_SECTOR 0x8            // without a frame, only the projector's sector and its own children
#define PROJF_NO_CHILDREN 0x10          // only the frame itself

// I3D_projector::proj_flags (the name is a guess)
#define PROJF_RECEIVERS_VALID 0x1       // the receivers' faces are kept (a lock, MakeProjection)

// A projector (PS2 I3D_projector, 0x264 bytes on PC; I3d_projector.cpp): a visual that projects its texture, or its
// material's, onto the visuals around it that take projectors (SHADOW_MODE 1 or 2 by SetProjectorMode), its receivers,
// within its volume, the unit box (orthogonal) or the frustum along its z axis. Their faces are clipped to the volume
// (clipper.h) and rendered with the texture, as a shadow's visual does (that code is a copy of this). Its virtual
// functions are PS2's in PS2's order. Names are PS2's where it has the member (orthogonal, texture, material, alpha,
// color, mode, the lock, the reverse factor), the others are guesses.
// VTABLE: LS3DF 0x1009c818 I3D_frame
// VTABLE: LS3DF11 0x10099818 I3D_frame
// VTABLE: LS3DF 0x1009c808 I3D_void_interface
// VTABLE: LS3DF11 0x10099808 I3D_void_interface
class I3D_projector : public I3D_visual {
    // The driver's CreateVisual makes it, the render's ProcessProjectors projects it
    friend class I3D_driver;
    friend void ProcessProjectors();
    I3D_projector();
    ~I3D_projector();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
private:
    virtual void LoadImage();
public:
    virtual void m_AddFGroups();
    virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *help);
    // PS2 names
    virtual void __stdcall SetTexture(ITexture *const tex);
    virtual void __stdcall SetMaterial(I3D_material *const mat);
    virtual void __stdcall SetOrthogonal(bool b);
    virtual void __stdcall SetAlpha(float a);
    virtual void __stdcall SetReverseFactor(float f);
    virtual void __stdcall SetColor(const S_vector &c);
    virtual void __stdcall SetMode(PROJECTOR_MODE m);
    virtual void __stdcall SetProjectorLock(I3D_LOCK lock);
    // Collects the receivers under frame (or in the projector's sector or scene, PROJF_*) and clips their faces once,
    // for good: it locks the projector (I3DLOCK_RECEIVERS). PS2's is empty, defined in the class.
    virtual void __stdcall MakeProjection(uint flags, I3D_frame *frame);

    // The name is a guess: Duplicate copies the range through it (fld, fstp), as the value goes through a parameter
    void SetVisibleRange(float r)
    {
        visible_range = r;
    }

private:
    // PC only, the 3.76 engine's names (target/LS3D.dll), ProcessRecList's also its messages'. ProcessShadow is the
    // shadows' visual's name for its copy of ProcessProjector's code.
    void AddToRenderList();
    void ProcessRecList();
    void ProcessProjector();
public:
    static void CollectReceivers(I3D_frame *frm);

private:
    bool orthogonal;                    // 0x1e0
    float visible_range;                // 0x1e4, scaled by FOVDistCorrection: farther from the camera it isn't
                                        // rendered (100 by default)
    float alpha;                        // 0x1e8, 1.0 opaque
    S_vector color;                     // 0x1ec, white by default
    I3D_LOCK projector_lock;            // 0x1f8, any but I3DLOCK_NONE keeps the receivers' faces in the buffers
    ITexture *texture;                  // 0x1fc, else the material's
    I3D_material *material;             // 0x200
    PROJECTOR_MODE mode;                // 0x204
    S_shadow_vertex *verts;             // 0x208, in system memory, without a lock
    int verts_alloc;                    // 0x20c
    int num_verts;                      // 0x210
    ushort *faces;                      // 0x214, three indices each, in system memory
    COMPLETE_VB_STRUCT vb;              // 0x218, the vertices with a lock
    COMPLETE_IB_STRUCT ib;              // 0x224, the faces
    int faces_alloc;                    // 0x230
public:
    int num_faces;                      // 0x234, the opaque materials'
    int num_faces_t;                    // 0x238, the transparent ones', after them
private:
    RENDER_FG_HELP_STRUCT *rfg;         // 0x23c, two, what m_AddFGroups queues for the opaque and the transparent faces
    S_vector center_t;                  // 0x240, of the transparent faces, in world space
    int receivers_update;               // 0x24c, the update count the receivers were collected at, -1
    int num_receivers;                  // 0x250
    int receivers_count;                // 0x254, the sum of the receivers' update counts and current lods
    I3D_sector *sector;                 // 0x258, the one it is in, until it moves
    uint proj_flags;                    // 0x25c, PROJF_RECEIVERS_VALID
    float reverse_factor;               // 0x260
};

// SYNTHETIC: LS3DF 0x10045fe0
// SYNTHETIC: LS3DF11 0x10044060
// I3D_projector::`scalar deleting destructor'

// The destructor the projector file's thunk registers for ProjectorsToRender, by name (see the scene's)
// SYNTHETIC: LS3DF 0x10046760
// SYNTHETIC: LS3DF11 0x100447f0
// $E14
