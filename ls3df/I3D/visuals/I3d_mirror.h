#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_visual.h"

// I3D_mirror::mirror_flags (names guessed)
#define MIRF_VIEW_BOX 0x1               // view_box is set
#define MIRF_PREPARED 0x4               // bsphere, inv_view_box and mirror_matrix are up to date (until it moves)
#define MIRF_VISIBLE 0x100              // the camera sees its front (TestVisibility)
#define MIRF_REFLECT 0x200              // near enough to render what it reflects

// A mirror (PS2 I3D_mirror, 0x2ec bytes on PC; I3d_mirror.cpp): its faces, which the rendering draws in its color, or,
// near the camera, as a window into the scene reflected in the mirror's plane. It reflects the visuals in its view box,
// a box in its local space: for each it keeps a copy, a visual of the same type with VISF_PROXY whose m_UserData is the
// visual, placed by mirror_matrix. PS2's has only the box, the color and the faces (in an index buffer, with a GetFaces
// the PC lacks), and of these functions LoadImage and, not virtual, SetColor and SetViewBox. Member names are guesses.
// VTABLE: LS3DF 0x1009c0a0 I3D_frame
// VTABLE: LS3DF11 0x100990a0 I3D_frame
// VTABLE: LS3DF 0x1009c090 I3D_void_interface
// VTABLE: LS3DF11 0x10099090 I3D_void_interface
class I3D_mirror : public I3D_visual {
    // The driver's Render tests its flags; the scene sets and clears its owner; the line test (i3d_collision.cpp)
    // walks its faces
    friend class I3D_driver;
    friend class I3D_scene;
    friend void testVisual(I3D_visual *vis);
    I3D_mirror();
    ~I3D_mirror();

public:
    virtual void __stdcall Tick(int time);
    virtual LS3D_RESULT __stdcall LinkTo(I3D_frame *frame, uint flags);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
private:
    virtual void LoadImage();
public:
    // PS2 names. SetViewBox scales m's axes by half the box's size and moves it to the box's center, so that the view
    // box is the cube (-1, -1, -1)-(1, 1, 1) in view_box's space.
    virtual void __stdcall SetViewBox(const I3D_bbox &bbox, const S_matrix &m);
    virtual void __stdcall SetColor(const S_vector &c);

    // The rendering's (PC only, the names are guesses): whether the camera sees the mirror and whether it reflects, the
    // copies of the visuals it reflects (their number), and the faces in a color, flags as I3D_driver::DrawTriangles'
    void TestVisibility();
private:
    int ProcessMirror();
public:
    void DrawFaces(const S_vector &c, uint flags);

    // Adds the visuals in the branch from frm that are in pCurrentMirror's view box to MirroredVisualList
    static void CollectVisuals(I3D_frame *frm);

private:
    I3D_scene *scene;                   // 0x1e0, the scene's AddMirror
    C_list<I3D_visual *> copies;        // 0x1e4, of the visuals it reflects
    I3D_bsphere bsphere;                // 0x1f4, the view box's, in world space
    float radius_2;                     // 0x204, bsphere.radius squared
    S_matrix inv_view_box;              // 0x208, world space to the view box's
    S_matrix mirror_matrix;             // 0x248, a world matrix to its reflection in the mirror's plane
    uint mirror_flags;                  // 0x288, MIRF_*
    S_matrix view_box;                  // 0x28c, in local space; LoadImage reads the members from here to num_faces
    S_vector color;                     // 0x2cc
    float range;                        // 0x2d8, 100: the reflection is rendered nearer than this (FOVDistCorrection
                                        // scales it)
    int num_verts;                      // 0x2dc
    int num_faces;                      // 0x2e0
    S_vector *verts;                    // 0x2e4, in local space
    I3D_triface *faces;                 // 0x2e8
};

// SYNTHETIC: LS3DF 0x100318f0
// SYNTHETIC: LS3DF11 0x100308c0
// I3D_mirror::`scalar deleting destructor'

// The destructor the mirror file's thunk registers for MirroredVisualList
// SYNTHETIC: LS3DF 0x100324e0
// SYNTHETIC: LS3DF11 0x100314b0
// $E6
