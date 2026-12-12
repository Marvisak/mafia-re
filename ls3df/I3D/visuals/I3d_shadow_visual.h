#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_visual.h"
#include "I3D/render/render_lists.h"

// What a shadow renders (PC only, 0x26c bytes; visual type SHD, the class name is a guess): the faces of the visuals
// the shadow falls on (its receivers), clipped to its volume, which it is placed and scaled to, with the shadow's
// texture. The game never sees it; it overrides the frame functions that would change it with empty ones.
// VTABLE: LS3DF 0x1009cbd8 I3D_frame
// VTABLE: LS3DF11 0x10099bd8 I3D_frame
// VTABLE: LS3DF 0x1009cbc4 I3D_void_interface
// VTABLE: LS3DF11 0x10099bc4 I3D_void_interface
class ShadowVisual : public I3D_visual {
    // The shadow sets itself as its owner
    friend class I3D_shadow;
public:
    ShadowVisual();
    ~ShadowVisual();

private:
    virtual void __stdcall SetCallback(I3D_CALLBACK *cb, uint flags) {}
    virtual void __stdcall SetOn(bool on) {}
    virtual LS3D_RESULT __stdcall SetName(const char *new_name)
    {
        return I3D_OK;
    }
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame)
    {
        return I3D_OK;
    }
public:
    virtual void m_AddFGroups();
    virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *help);

    // PC only, the names are guesses but ProcessShadow's, which its messages name
    void AddToRenderList();
    void ProcessShadow();

private:
    I3D_shadow *shadow;                 // 0x1e0
    S_shadow_vertex *verts;             // 0x1e4, in system memory, without I3DLOCK_RECEIVERS
    int verts_alloc;                    // 0x1e8
    int num_verts;                      // 0x1ec
    ushort *faces;                      // 0x1f0, three indices each, in system memory
    int faces_alloc;                    // 0x1f4
    int num_faces;                      // 0x1f8, the opaque materials'
    int num_faces_t;                    // 0x1fc, the transparent ones', after them
    COMPLETE_VB_STRUCT vb;              // 0x200, the vertices with I3DLOCK_RECEIVERS
    COMPLETE_IB_STRUCT ib;              // 0x20c, the faces
    RENDER_FG_HELP_STRUCT rfg;          // 0x218, what m_AddFGroups queues for the opaque faces
    RENDER_FG_HELP_STRUCT rfg_t;        // 0x238, for the transparent ones
    S_vector center_t;                  // 0x258, of the transparent faces, in world space
    int num_receivers;                  // 0x264
    int receivers_count;                // 0x268, the sum of the receivers' update counts and current lods
};

// SYNTHETIC: LS3DF 0x10052e70
// SYNTHETIC: LS3DF11 0x10050cf0
// ShadowVisual::`scalar deleting destructor'
