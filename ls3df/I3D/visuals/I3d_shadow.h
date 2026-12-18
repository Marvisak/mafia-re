#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// A part of a shadow's geometry (PC only, 0xc bytes; the names are guesses): the vertices and faces that the frame of
// its name, under the frame the shadow is set to, moves
struct SHADOWOBJDEF {
    char *name;                         // 0x00, the frame's name without the model's
    int num_verts;                      // 0x04
    int num_faces;                      // 0x08
};

// A shadow's geometry as its file (.6ds, Load.cpp) has it, shared by the copies of a shadow, reference counted (PC
// only; "!! RefCount  this:0x%x  ShadowDef" names the class). Each part's vertices are in its frame's space, its faces
// index them from the part's first vertex.
class ShadowDef {
    // The shadow shares and casts it; the loader (load4ds.cpp) fills it
    friend class I3D_shadow;
    friend LS3D_RESULT LoadShadowImage(ShadowDef *def, const char *file_name, const FILETIME *time);
    int ref;                            // 0x00
    C_list<S_vector> verts;             // 0x04
    C_list<ushort> faces;               // 0x14, three vertex indices each
    C_list<SHADOWOBJDEF> parts;        // 0x24

public:
    ShadowDef() : verts(10), faces(64), parts(10)
    {
        ref = 1;
        parts.reserve(20);
        verts.reserve(160);
        faces.reserve(240);
    }

    ~ShadowDef();

    void Release()
    {
        if (--ref < 0)
            dbgPrintf("!! RefCount  this:0x%x  ShadowDef", this);
        else if (!ref)
            delete this;
    }
};

// A frame of a shadow's hierarchy that a part of its geometry follows, and the part's vertices (PC only, the names are
// guesses)
struct S_shadow_frame {
    I3D_frame *frame;                   // NULL once the frame is destroyed (DeleteFromAnyShadow)
    int num_verts;
};

// What a shadow keeps from frame to frame (SetShadowLock's type, PS2's name; the values' names are guesses)
enum I3D_LOCK {
    I3DLOCK_NONE,                       // everything is computed again each frame
    I3DLOCK_VERTICES,                   // the vertices once transformed
    I3DLOCK_LIGHT,                      // and the light's direction and the texture once rendered
    I3DLOCK_RECEIVERS,                  // and the faces it falls on, in the buffer managers' buffers
};

// I3D_shadow::shd_flags (PC only, the names are guesses). Prepare clears the changes first, then the steps set them.
#define SHDF_TEXTURE_CHANGED 0x1        // UpdateShadowTexture rendered the texture again
#define SHDF_DIR_CHANGED 0x2            // the light's direction changed (light_matrix)
#define SHDF_VERTS_CHANGED 0x4          // UpdateShadowMesh transformed the vertices again
#define SHDF_OPACITY_CHANGED 0x8
#define SHDF_RECEIVERS_CHANGED 0x10     // ProcessShadow found other receivers
#define SHDF_TEXTURE_VALID 0x400
#define SHDF_LIGHT_VALID 0x800          // the light and its direction are up to date
#define SHDF_VERTS_VALID 0x1000
#define SHDF_RECEIVERS_VALID 0x2000     // the receivers' faces are clipped (ProcessShadow)
#define SHDF_NONE 0x8000                // no light casts it, or it has no geometry

class ShadowVisual;

// A shadow (PS2 I3D_shadow, 0x214 bytes on PC; I3d_shadow.cpp). PS2's is a stub; the PC's casts the geometry of its
// ShadowDef, moved by the frames of the frame it is set to, from the strongest light of its sector, renders it into a
// texture and projects that onto the visuals around it (the receivers) through its visual. Its virtual functions are
// PS2's in PS2's order. Names are PS2's where it has the member (orthogonal, range, max_texture_distance, color,
// reverse_factor, shadow_lock, the texture size), the others are guesses.
// VTABLE: LS3DF 0x1009cb40
// VTABLE: LS3DF11 0x10099b40
class I3D_shadow : public I3D_frame {
    // The driver's CreateFrame makes it; its visual draws by its settings; the scene sets and clears its owner
    friend class I3D_driver;
    friend class ShadowVisual;
    friend class I3D_scene;
    I3D_shadow();
    ~I3D_shadow();

public:
    virtual LS3D_RESULT __stdcall LinkTo(I3D_frame *frame, uint flags);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
    // PS2 names
    virtual LS3D_RESULT __stdcall Open(const char *name, uint flags, I3D_LOAD_CB_PROC *cb, void *context);
    virtual void __stdcall Close();
    virtual LS3D_RESULT __stdcall SetTextureSize(int x, int y);
    virtual void __stdcall SetRange(float r);
    virtual LS3D_RESULT __stdcall SetMaxTextureDistance(float d);
    virtual void __stdcall SetShadowLock(I3D_LOCK lock);
    virtual void __stdcall SetReverseFactor(float f);
    virtual void __stdcall SetColor(const S_vector &c);
    virtual void __stdcall SetOrthogonal(bool b);

    // The name is a guess: Duplicate copies the range through it (fld, fstp), as the value goes through a parameter
    void SetVisibleRange(float r)
    {
        visible_range = r;
    }

    // PS2 names
    void SetTo(I3D_frame *const frame);
    void ClearFollowList();
    static void DeleteFromAnyShadow(I3D_frame *frame);

    // What the rendering calls for each shadow of the scene before it queues the visuals (render.cpp), and its steps
    // (PC only, the names are guesses)
    void Prepare();
    bool UpdateShadowMesh();
    bool UpdateShadowBox();
    bool UpdateShadowTexture();

private:
    bool orthogonal;                    // 0x140, PS2's
    ShadowDef *def;                     // 0x144
    S_vector *verts;                    // 0x148, the parts' vertices, in their frames' spaces
    S_vector *verts_w;                  // 0x14c, the same in world space, in the same block
    float *points;                      // 0x150, in the light's space: x, y pairs
    int num_verts;                      // 0x154
    ushort *faces;                      // 0x158, three indices into the vertices each
    int num_faces;                      // 0x15c
    ITexture *texture;                  // 0x160
    I3D_bbox bbox;                      // 0x164, of the points, in the light's space
    S_vector color;                     // 0x17c, PS2's
    I3D_scene *scene;                   // 0x188, the scene's AddShadow
    I3D_sector *sector;                 // 0x18c, the one it is in
    S_shadow_frame *frames;             // 0x190
    int num_frames;                     // 0x194
    ShadowVisual *visual;          // 0x198
    int size_x, size_y;                 // 0x19c, the texture's, PS2's
    float range;                        // 0x1a4, PS2's: how far it reaches beyond the box
    S_vector light_dir;                 // 0x1a8, from the light to the shadow
    S_matrix light_matrix;              // 0x1b4, from world space into the light's
    I3D_LOCK shadow_lock;               // 0x1f4, PS2's
    float opacity;                      // 0x1f8, by the lights' strength, 0 without a light
    float max_texture_distance;         // 0x1fc, PS2's: how far the box reaches towards the light
    float visible_range;                // 0x200, scaled by FOVDistCorrection: farther from the camera it isn't
                                        // rendered (100 by default; only Duplicate sets it)
    int verts_count;                    // 0x204, the frames' update counts when the vertices were transformed
    uint shd_flags;                     // 0x208, SHDF_*
    int lights_count;                   // 0x20c, the sector's lights_changed and the shadow's update count then
    float reverse_factor;               // 0x210, PS2's
};

// SYNTHETIC: LS3DF 0x10050b70
// SYNTHETIC: LS3DF11 0x1004e9f0
// I3D_shadow::`scalar deleting destructor'

// The destructors the shadow file's thunks register for globalShadowList, SetTo's FoundFrames and ShadowVisualQueue
// (by name: see the scene's)
// SYNTHETIC: LS3DF 0x10050930
// SYNTHETIC: LS3DF11 0x1004e7b0
// $E14

// SYNTHETIC: LS3DF 0x10050d60
// SYNTHETIC: LS3DF11 0x1004ebe0
// $E19

// SYNTHETIC: LS3DF 0x10052f60
// SYNTHETIC: LS3DF11 0x10050de0
// $E25
