#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_object.h"

// I3D_billboard::rot_axis: the axis modes 0 and 1 turn about, or no depth writes
#define BBAXIS_X 0
#define BBAXIS_Y 1
#define BBAXIS_Z 2
#define BBAXIS_NOZWRITE 4               // no axis: rendered without depth writes (with BBMODE_SCREEN or
                                        // BBMODE_SCREEN_LOCAL; the other modes leave the matrix as it was)
// I3D_billboard::axis_mode, how ProductBillMatrix turns it to the camera
#define BBMODE_FACE 0                   // its local axes to the camera's direction, about rot_axis and tilted to it
#define BBMODE_AXIS 1                   // about rot_axis only (H&D's BBRDF_AXIS_MODE)
#define BBMODE_SCREEN 2                 // the camera's axes, scaled by its own
#define BBMODE_SCREEN_LOCAL 3           // its local matrix times the camera's

// A visual that turns to the camera (PS2 I3D_billboard, 0x268 bytes on PC; I3d_billboard.cpp): its mesh is rendered
// with g_matrix, which ProductBillMatrix computes for the camera. Names are Insanity3D's (rot_axis, g_matrix) or guesses.
// VTABLE: LS3DF 0x1009b520 I3D_frame
// VTABLE: LS3DF11 0x10098520 I3D_frame
// VTABLE: LS3DF 0x1009b510 I3D_void_interface
// VTABLE: LS3DF11 0x10098510 I3D_void_interface
class I3D_billboard : public I3D_object {
    // The driver's CreateVisual makes it; the particles are billboards drawn through one matrix (the emitter sets a new
    // element's axis through its friendship with I3D_part_element: protected); the collision tests (i3d_collision.cpp)
    // skip a billboard that turns
    friend class I3D_driver;
    friend class I3D_part_element_base;
    friend void testVisual(I3D_visual *vis);
    friend void sphTestVisual(I3D_visual *vis);
    I3D_billboard();
    ~I3D_billboard();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void LoadImage();
    // The vertices stay in local space
    virtual void __stdcall SetSpace(bool world);
private:
    virtual void __stdcall UpdateBoundProc();
public:
    virtual void m_AddFGroups();
    virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *help);
    virtual void __stdcall SetMesh(I3D_mesh_object *const m, bool keep_lods);

    // The matrix the billboard is rendered with, turned to the camera at cam_pos (PS2 name)
    void ProductBillMatrix(S_vector &cam_pos, S_matrix *m);

protected:
    uint rot_axis;                      // 0x21c, BBAXIS_*
    int axis_mode;                      // 0x220, BBMODE_*
private:
    S_matrix g_matrix;                  // 0x224, the matrix rendered with
    I3D_frame *env_dummy;               // 0x264, the parent's first dummy child, EnvProcess' mode 5 maps into its box
};

// SYNTHETIC: LS3DF 0x10005df0
// SYNTHETIC: LS3DF11 0x10005de0
// I3D_billboard::`scalar deleting destructor'

// SetSpace is folded with the morphs' and the single meshes', the same empty function. The original keeps the
// billboard file's copy, our linker the single meshes' from I3d_singlemesh.cpp and in render.cpp, the morphs' in
// I3d_projector.cpp, from I3d_occluder.cpp to I3d_particle.cpp and since I3d_lit_object.cpp, the billboard's from
// Load.cpp to lightmap.cpp, so the marker is by the name our PDB keeps (tools/foldfix.py updates it).
// FUNCTION: LS3DF 0x10005e30
// ?SetSpace@I3D_singlemesh@@UAGX_N@Z

// FUNCTION: LS3DF11 0x10009360
// ?SetSpace@I3D_singlemesh@@UAGX_N@Z

// A glow of a lens flare (PS2 GLOW_STRUCT; the PC's is 8 bytes)
struct GLOW_STRUCT {
    float pos;                          // where on the line from the light through the screen's center
    I3D_material *mat;
};

// I3D_lensflare::lf_flags (the name is a guess)
#define LFF_MET 0x1                     // a visual met it this frame (VisualProc): Render tests what hides it, else fades it

// A light's flare on the screen (PS2 I3D_lensflare, 0x27c bytes on PC; I3d_billboard.cpp): its glows, drawn by Draw
// (PS2 name), which the scene calls for each lens flare after the rendering
// VTABLE: LS3DF 0x1009b5c8 I3D_frame
// VTABLE: LS3DF11 0x100985c8 I3D_frame
// VTABLE: LS3DF 0x1009b5b8 I3D_void_interface
// VTABLE: LS3DF11 0x100985b8 I3D_void_interface
class I3D_lensflare : public I3D_object {
    // The driver draws the flares it collected; the render's frame walk (render.cpp) collects them
    friend class I3D_driver;
    friend void VisualProc(I3D_visual *vis);
    I3D_lensflare();
    ~I3D_lensflare();

public:
    virtual void __stdcall SetSpace(bool world);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
private:
    virtual void LoadImage();
public:
    virtual void __stdcall Draw(bool test);

private:
    // Names guessed from Draw's use
    float intensity;                    // 0x21c, scales the glows' alpha
    float size;                         // 0x220, scales the glows' textures' size in pixels
    uint lf_flags;                      // 0x224, LFF_*
    uint test_interval;                 // 0x228, ms between the occlusion tests, 150
    uint last_check_col_time;           // 0x22c, timeGetTime() of the last one (Insanity3D's name)
    uint last_update;                   // 0x230, of the last fade step
    float visibility;                   // 0x234, fades to target_visibility
    float target_visibility;            // 0x238, 0 if occluded
    S_vector color;                     // 0x23c, fades to target_color
    S_vector target_color;              // 0x248, what the occlusion test saw (TexelCallback)
public:
    float fade_in, fade_out;            // 0x254, per second, 15 and 8
private:
    C_list<GLOW_STRUCT> glows;          // 0x25c
    float near_dist;                    // 0x26c, within it a single glow grows (by near_scale)
    float far_dist;                     // 0x270, beyond it a single glow shrinks to nothing at range
    float range;                        // 0x274, 300
    float near_scale;                   // 0x278

public:
    // The game's (the names are guesses): C_mission::OpenBin passes the values through the FPU into the members, as an
    // inline setter's parameter does, and each fade stores the other one again, so one setter takes both
    void SetSize(float f)
    {
        size = f;
    }

    void SetIntensity(float f)
    {
        intensity = f;
    }

    void SetTestInterval(uint t)
    {
        test_interval = t;
    }

    void SetFade(float in, float out)
    {
        fade_in = in;
        fade_out = out;
    }

    void SetRange(float r)
    {
        range = r;
    }
};

// SYNTHETIC: LS3DF 0x10009610
// SYNTHETIC: LS3DF11 0x10009290
// I3D_lensflare::`scalar deleting destructor'

// TEMPLATE: LS3DF 0x1000af20
// TEMPLATE: LS3DF11 0x1000abb0
// C_list<GLOW_STRUCT>::reserve
