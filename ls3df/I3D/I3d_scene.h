#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"
#include "I3D/frames/I3d_sector.h"
#include "I3D/frames/I3d_portal.h"
#include "I3D/anim/I3d_interpolator.h"

// What a scene's callback is told (PS2 type; the names are guesses): the rendering's stages, each sent if its bit is in
// the scene's cb_flags
enum SCN_CALLBACK_MESSAGE {
    SCN_CALLBACK_PRE_RENDER,            // the scene began, before anything is drawn
    SCN_CALLBACK_POST_SCENE,            // the scene is drawn, before the near sector and the lens flares
    SCN_CALLBACK_POST_RENDER,           // everything is drawn, before the scene ends
};

typedef uint __stdcall SCN_CALLBACK(SCN_CALLBACK_MESSAGE message, uint param1, uint param2);

// GetLightness' flags (the name is a guess): only what reaches the point unoccluded
#define I3D_LIGHTNESS_TESTCOL 0x1

// EnumFrames' and FindFrame's flags: the scene's other sectors to take besides the primary one (names guessed)
#define ENUMF_BACKDROP 0x40000
#define ENUMF_OMNI 0x80000
#define ENUMF_NEAR 0x100000

// The weather system's parameters (PS2 type; the names are guesses after their roles): its switches, the particles'
// colors, the density, size and speed, the area around the camera they fill, their count and the wind
enum WS_PARAM {
    WS_PARAM_ON,                        // the weather system works
    WS_PARAM_SECTOR_TEST,               // WSF_SECTOR_TEST
    WS_PARAM_DUMMY_TEST,                // WSF_DUMMY_TEST
    WS_PARAM_COLOR,                     // ARGB
    WS_PARAM_COLOR_2,
    WS_PARAM_DENSITY,                   // per 1000
    WS_PARAM_SIZE,
    WS_PARAM_SPEED,                     // half of it is stored
    WS_PARAM_RANGE_X,
    WS_PARAM_RANGE_Y,
    WS_PARAM_COUNT,                     // of the particles
    WS_PARAM_WIND_X,
    WS_PARAM_WIND_Y,
    WS_PARAM_WIND_Z,
    WS_PARAM_SNOW,                      // snow instead of rain
    WS_PARAM_MODE,                      // 1 or 2
    WS_PARAM_LAST,
};

// The scene's weather flags (names guessed)
#define WSF_ON 0x1
#define WSF_SECTOR_TEST 0x2             // the particles outside the primary sector are hidden (m_UpdateWeatherSystem)
#define WSF_DUMMY_TEST 0x4              // and those inside the weather dummies' boxes
#define WSF_SNOW 0x40
#define WSF_MODE_1 0x200
#define WSF_MODE_2 0x400

// A weather region the scene keeps for a dummy (PS2 DUMMY_STRUCT, 0x54 bytes on PC): the dummy's box in world space,
// three of its faces as planes, its center and radius (names guessed)
struct DUMMY_STRUCT {
    I3D_dummy *dummy;
    uint update_count;                  // 0x04, the dummy's, when this was made
    S_plane planes[3];                  // 0x08
    S_vector center;                    // 0x38
    float radius_2;                     // 0x44, squared
    float size[3];                      // 0x48, the box's edges' lengths
};

// A weather particle (PS2 WE_STRUCT, 0x48 bytes on PC; names guessed)
struct WE_STRUCT {
    S_vector v[4];                      // 0x00, the shape's corners around the position
    S_vector pos;                       // 0x30
    float min_y;                        // 0x3c, it comes back when it falls below
    float angle;                        // 0x40, of the shape around z
    uint phase;                         // 0x44, of a snow flake's sway, random
};

class I3D_shadow;
class I3D_mirror;
class I3D_face_group;
class I3D_visual;

// What a collision test's callback answers about a hit (PS2 type; the names are guesses)
enum COLL_ENUMRET {
    COLL_ACCEPT,                        // the hit counts
    COLL_ACCEPT_STOP,                   // the hit counts, and the test stops
    COLL_IGNORE,                        // the hit doesn't count
    COLL_IGNORE_CHILDREN,               // nor do the visual's children
};

// A collision test's callback, asked about each hit: the point (or the zero vector), its distance, the frame and the
// test's context (PS2's parameters)
typedef COLL_ENUMRET __stdcall I3D_COLLISION_CALLBACK(const S_vector &pos, float dist, I3D_frame *frm, void *context);

// The texel callback of a ray's test (COLF_COLORKEY), asked about each face hit: the point, its distance, the frame,
// the test's context and the texel (an S_texel_info). It answers 0 for an opaque texel, 2 for a transparent one, which
// the ray passes, 1 else (PS2's parameters; T&l.cpp's TexelCallback)
typedef int __stdcall I3D_TEXEL_CALLBACK(const S_vector &pos, float dist, I3D_frame *frm, void *context, void *texel);
// What a texel callback answers (the names are guesses)
#define TEXEL_OPAQUE 0                  // the hit counts at once
#define TEXEL_PARTIAL 1                 // the hit counts as one without a texel test (TexelCallback filters the color)
#define TEXEL_TRANSPARENT 2             // the ray passes the face

// What a face's texel callback is given about the texel hit (the name is a guess)
struct S_texel_info {
    float u, v;                         // the texel's coordinates
    I3D_material *mat;                  // sampled
};

// TestColHierarchy's result (PS2 I3D_COLLISION, 0x1c bytes on PC; the member names are guesses)
struct I3D_COLLISION {
    float dist;
    S_vector normal;                    // 0x04, in world space
    ushort v[3];                        // 0x10, the face's vertices
    I3D_face_group *fgroup;             // 0x18, the face's group
};

// The collision tests' flags (the names are guesses but COLF_COLORKEY's, after Insanity3D's I3DCOL_COLORKEY)
#define COLF_BOX 0x1                    // a ray: a visual's box is its hit, not its faces
#define COLF_ACCEPT_ANY 0x10000         // a ray: a hit counts though a nearer one was found, and an opaque one clears
                                        // the context's color (the lights' shadow rays)
#define COLF_COLORKEY 0x20000           // a ray: the faces' texels are tested (the texel callback)
#define COLF_INFINITE 0x40000           // a ray: from goes on beyond from + dir
#define COLF_TWO_SIDED 0x100000         // a ray: every face is two-sided
#define COLF_FIRST_HIT 0x1000000        // a ray: the first hit ends the test
#define COLF_FRAME_LOD 0x2000000        // the frame given is tested at the level of detail given, the others at 0
#define COLF_SKIP_OPTIONAL 0x4000000  // the visuals with VISF_COL_OPTIONAL aren't tested
#define COLF_HIDDEN 0x8000000           // the frames switched off are tested too
#define COLF_EXCLUDE_SUBTREE 0x10000000 // the frame given and its children aren't tested
#define COLF_OMNI_SECTOR 0x20000000     // the scene's omni sector is tested too
#define COLF_NEAR_SECTOR 0x40000000     // and its near sector
#define COLF_FIRST_FACE 0x80000000      // a visual's first face hit is its hit

// The scene (PS2 I3D_scene, 0x33c bytes on PC; I3d_scene.cpp). Its virtual functions are in PS2's order; the PC lacks
// PS2's UpdatePortals, the watched frames, two of four GetSector overloads and one of two SetFrameSectorPos, and its
// Render takes nothing. Besides the primary sector it has three of its own (backdrop, omni, near; LS3DF names all four),
// and a weather system of rain or snow particles around the camera.
// VTABLE: LS3DF 0x1009c8f8
// VTABLE: LS3DF11 0x100998f8
class I3D_scene : public I3D_frame {
    // CreateFrame makes it, Render updates its sound and weather (the statics' names hash so)
    friend class I3D_driver;
    I3D_scene();
    ~I3D_scene();

public:
    virtual void __stdcall SetDir(const S_vector &dir, float roll) {}
    virtual void __stdcall Tick(int time);
    virtual void __stdcall Update() {}
    virtual void __stdcall SetCallback(I3D_CALLBACK *cb, uint flags) {}
    virtual void __stdcall SetOn(bool on) {}
    virtual LS3D_RESULT __stdcall SetName(const char *new_name) { return I3D_OK; }
private:
    // Duplicate before LinkTo, as 3.76 has their copies (the order shows only in which folded copy the linker keeps)
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame) { return I3D_OK; }
    virtual LS3D_RESULT __stdcall LinkTo(I3D_frame *frame, uint flags) { return I3DERR_UNSUPPORTED; }
public:
    virtual LS3D_RESULT __stdcall EnumFrames(I3D_ENUMPROC *proc, uint user, uint flags, const char *mask) const;

public:
    // PS2 names
    virtual SCN_CALLBACK *__stdcall SetCallback(SCN_CALLBACK *const cb, uint flags);
    virtual LS3D_RESULT __stdcall Render();
    virtual I3D_frame *__stdcall FindFrame(const char *name, uint flags) const;
    virtual void __stdcall AddFrame(I3D_frame *const frame);
    virtual LS3D_RESULT __stdcall DeleteFrame(I3D_frame *const frame);
    // Every light of the primary sector's SetDiffuse
    virtual void __stdcall SetGlobalColor(const S_vector &color);
    // The lights' brightness at the point, 0 to 1
    virtual float __stdcall GetLightness(const S_vector &pos, I3D_sector *sector, uint flags, I3D_frame *const frame);
    virtual void __stdcall SetActiveCamera(I3D_camera *cam);
    virtual LS3D_RESULT __stdcall UnmapScreenPoint(int x, int y, S_vector &pos, S_vector &dir) const;
    virtual LS3D_RESULT __stdcall TransformPoints(const S_vector *in, S_vector4 *out, uint num) const;
    virtual bool __stdcall TestVisibility(I3D_frame *frame, I3D_camera *cam);
    virtual LS3D_RESULT __stdcall SetAnimation(I3D_animation_set *set, uint index, float blend, I3D_ANIMOPTIONS options);
    virtual I3D_animation_set *__stdcall GetAnimationSet(uint index) const;
    virtual void __stdcall StopAnimation(uint index);
    virtual LS3D_RESULT __stdcall SetAnimBlend(uint index, float blend);
    virtual float __stdcall GetAnimBlend(uint index) const;
    virtual LS3D_RESULT __stdcall SetAnimTime(uint index, int time);
    virtual int __stdcall GetAnimTime(uint index) const;
    virtual bool __stdcall AnimIsOn(uint index) const;
    virtual int __stdcall NumInterpolators() const;
    virtual I3D_interpolator *const *__stdcall GetInterpolators() const;
    virtual void __stdcall AddTickFrame(I3D_frame *const frame);
    virtual LS3D_RESULT __stdcall DeleteTickFrame(I3D_frame *const frame);
    virtual I3D_sector *__stdcall CreateSector();
    // The sector at pos, looked for from hint first (the camera's)
    virtual I3D_sector *__stdcall GetSector(const S_vector &pos, I3D_sector *hint) const;
    // The last of the sectors that holds pos
    virtual I3D_sector *__stdcall GetSector(const S_vector &pos, I3D_sector **list, int num) const;
    virtual void __stdcall SetBackdropRange(float near1, float far1);
    virtual LS3D_RESULT __stdcall SetFrameSectorPos(I3D_frame *frame, const S_vector &pos) const;
    virtual LS3D_RESULT __stdcall Open(const char *file_name, uint flags, I3D_LOAD_CB_PROC *cb, void *context);
    virtual void __stdcall Close();
    // i3d_collision.cpp (PS2's names and parameters). A ray from from along dir, as long as dir, against the visuals'
    // faces in the primary sector (and the near and omni ones, COLF_NEAR_SECTOR, COLF_OMNI_SECTOR): the nearest
    // frame hit, the hit's distance or point and its normal. cb is asked about each hit, texel_cb about its texel
    // (COLF_COLORKEY, DefaultTexelCallback without one), both with cb_context. frm is a frame or subtree to leave
    // out or the one to test (the flags say which), lod the mesh level to test.
    virtual I3D_frame *__stdcall TestColGeo1(const S_vector &from, const S_vector &dir, uint flags, S_vector *pos,
        S_vector *normal, I3D_COLLISION_CALLBACK *cb, void *cb_context, I3D_TEXEL_CALLBACK *texel_cb, int lod) const;
    virtual I3D_frame *__stdcall TestColGeo(const S_vector &from, const S_vector &dir, uint flags, float *dist,
        S_vector *normal, I3D_COLLISION_CALLBACK *cb, void *cb_context, I3D_TEXEL_CALLBACK *texel_cb, I3D_frame *frm,
        int lod) const;
    // The ray against the hierarchy of root only, its face in col
    virtual I3D_frame *__stdcall TestColHierarchy(const S_vector &from, const S_vector &dir, I3D_frame *root,
        I3D_COLLISION &col, uint flags, I3D_frame *frm, int lod, I3D_COLLISION_CALLBACK *cb) const;
    // A sphere of radius moved from from along dir: the nearest frame hit and the point
    virtual I3D_frame *__stdcall TestColSphere(const S_vector &from, const S_vector &dir, float radius, uint flags,
        S_vector *pos, I3D_frame *frm, I3D_COLLISION_CALLBACK *cb) const;
    virtual I3D_frame *__stdcall TestColSphereHierarchy(const S_vector &from, const S_vector &dir, float radius,
        I3D_frame *root, uint flags, S_vector *pos, I3D_frame *frm, I3D_COLLISION_CALLBACK *cb) const;
    virtual I3D_frame *__stdcall TestColSphereVisual(const S_vector &from, const S_vector &dir, float radius,
        I3D_visual *vis, uint flags, S_vector *pos) const;
    // Two spheres moving from from1 to to1 and from from2 to to2: the fraction of the move at which they touch, -1 if
    // they don't, 0 if their relative move is shorter than the sum of the radii
    virtual float __stdcall SphereToSphereD(float radius1, const S_vector &from1, const S_vector &to1, float radius2,
        const S_vector &from2, const S_vector &to2) const;
    // Every object's and lightmapped object's SetSpace
    virtual void __stdcall SetSpace(bool world);
    virtual void __stdcall SetWeatherSystemParam(WS_PARAM param, uint value);
    virtual uint __stdcall GetWeatherSystemParam(WS_PARAM param);
    virtual void __stdcall WeatherSystemReset();
    virtual void __stdcall WeatherSystemAddDummy(I3D_dummy *dummy);
    virtual void __stdcall WeatherSystemDelDummy(I3D_dummy *dummy);
    virtual uint __stdcall WeatherSystemGetDummyCnt();
    virtual DUMMY_STRUCT *__stdcall WeatherSystemGetDumies();
    virtual LS3D_RESULT __stdcall SetViewport(uint x, uint y, uint sx, uint sy);
    // PC only, empty; nothing calls it (the name is a guess, after SetViewport)
    virtual void __stdcall SetViewportOrigin(uint x, uint y) {}

    // PS2 names
    void MakeReadySectors();
    void SetViewProjMatrix(const S_matrix &m);
    void SetWorldMatrix(const S_matrix *world);
    void TransformVertsNonClipped(const S_vector *src, uint src_stride, uint num, S_vector4 *dst, uint dst_stride) const;
private:
    void m_freeOwnedFrames();
    void m_UpdateSoundProperties(I3D_sector *sector, I3D_sector *prev_sector, float blend);
    void m_UpdateWeatherSystem();
    void m_RenderWeatherSystem();
    // The weather's ranges along x and y, by value (the names are guesses)
    float GetWSRangeX() const;
    float GetWSRangeY() const;

public:
    // PC only: the shadows and mirrors in the scene (the names are guesses after DeleteShadow's and DeleteMirror's
    // messages)
    void AddShadow(I3D_shadow *const shadow);
    LS3D_RESULT DeleteShadow(I3D_shadow *const shadow);
    void AddMirror(I3D_mirror *const mirror);
    LS3D_RESULT DeleteMirror(I3D_mirror *const mirror);

    // The active camera and the primary sector (Insanity3D's names; defined behind the class, where the game's
    // copies are), and the game's: the frame's sector set from its world position
    I3D_camera *const &GetActiveCamera() const;
    I3D_sector *const &GetPrimarySector() const;
    LS3D_RESULT SetFrameSector(I3D_frame *frame) const;

    SCN_CALLBACK *callback;             // 0x140
    uint cb_flags;                      // 0x144, the messages the rendering sends: bit n for message n
    C_list<I3D_frame *> tick_frames;    // 0x148, the frames the scene ticks (FRMFLAGS_TICK)
    C_list<I3D_shadow *> shadows;       // 0x158
    C_list<I3D_mirror *> mirrors;       // 0x168
    I3D_IPolSet *ipol_set;              // 0x178, made by the first SetAnimation
    I3D_camera *current_camera;         // 0x17c, SetActiveCamera's (Insanity3D's name)
    float viewport_center[2];           // 0x180, Insanity3D's names
    S_matrix m_view_proj_screen;        // 0x188, the camera's view and projection scaled to the viewport
    S_matrix m_world_view_proj_screen;  // 0x1c8, SetWorldMatrix's
    float viewport_size_half[2];        // 0x208, its height's negative
    I3D_sector *primary_sector;         // 0x210, the sector outside all others (Insanity3D's name; LS3DF names it
                                        // "Primary sector" too)
    I3D_sector *backdrop_sector;        // 0x214 (Insanity3D's name)
    I3D_sector *omni_sector;            // 0x218
    I3D_sector *near_sector;            // 0x21c
    S_vector bg_color;                  // 0x220, the rendering clears the screen to it (the name is a guess)
    C_list<I3D_frame *> owned_frames;   // 0x22c, the frames AddFrame took
    RECT viewport;                      // 0x23c, x, y and the size (Insanity3D's name)
    float backdrop_ncp, backdrop_fcp;   // 0x24c, SetBackdropRange's (the names are guesses)
    int num_portals;                    // 0x254, the ring of portals
    I3D_portal *portals;                // 0x258
    int portal_version;                 // 0x25c, portalVersion when the portals were connected (ProcessPortals)
    int num_sectors;                    // 0x260, the ring of sectors
    I3D_sector *sectors;                // 0x264
    int sector_version;                 // 0x268, sectorVersion when the sectors were made ready
    int num_occluders;                  // 0x26c, the ring of occluders
    I3D_occluder *occluders;            // 0x270
    bool occluder_added;                // 0x274, set when an occluder joins the ring; nothing reads it (the name is
                                        // a guess)
    bool occluders_changed;             // 0x275, the sectors' lists of occluders are to be made again
                                        // (OCCL_UpdateOcclLists)
    int num_areas;                      // 0x278, the ring of areas
    I3D_area *areas;                    // 0x27c
    bool areas_changed;                 // 0x280, set when an area joins or leaves the ring
    ISND_3Dlistener *listener;          // 0x284
    C_list<I3D_lensflare *> lensflares; // 0x288, the lens flares the rendering has met, until they fade out (they
                                        // hold a reference; Close releases them)
    uint ws_flags;                      // 0x298, WSF_*
    C_list<WE_STRUCT> ws_elements;      // 0x29c, the particles
    float ws_density;                   // 0x2ac
    float ws_size;                      // 0x2b0
    float ws_speed;                     // 0x2b4
    float ws_range_x;                   // 0x2b8
    float ws_range_y;                   // 0x2bc
    int ws_count;                       // 0x2c0
    uint ws_unknown_2c4;                // 0x2c4, 3000 from WeatherSystemReset; nothing reads it (PS2's neither)
    S_vector ws_wind;                   // 0x2c8
    S_vector ws_dir;                    // 0x2d4, the wind when it was reset
    S_matrix ws_matrix;                 // 0x2e0, along ws_dir
    uint ws_color;                      // 0x320
    uint ws_color_2;                    // 0x324
    float ws_range;                     // 0x328, of ws_range_x and ws_range_y
    C_list<DUMMY_STRUCT> ws_dummies;    // 0x32c
};

// FUNCTION: GAME 0x47adf0
inline LS3D_RESULT I3D_scene::SetFrameSector(I3D_frame *frame) const
{
    return SetFrameSectorPos(frame, frame->GetWorldPos());
}

// FUNCTION: GAME 0x47ade0
inline I3D_sector *const &I3D_scene::GetPrimarySector() const
{
    return primary_sector;
}

// FUNCTION: GAME 0x47add0
inline I3D_camera *const &I3D_scene::GetActiveCamera() const
{
    return current_camera;
}

// SYNTHETIC: LS3DF 0x10048eb0
// SYNTHETIC: LS3DF11 0x10046e00
// I3D_scene::`scalar deleting destructor'

// The collision file's $Es: the empty initializers of normala, lineBase and lineDir, the destructor TestColHierarchy
// registers for its static retNormal (it has nothing to destroy), and the empty initializers of sphBox, lineDest,
// colPointSph and kolBod. An empty initializer uses no global, so reccmp can pair it only by name (how the names pair
// is at the scene's, below). The second $E27 is the driver's last initializer thunk, annotated for that pairing.
// SYNTHETIC: LS3DF 0x1000de70
// SYNTHETIC: LS3DF11 0x1000da10
// $E14

// SYNTHETIC: LS3DF 0x1000de80
// SYNTHETIC: LS3DF11 0x1000da20
// $E17

// SYNTHETIC: LS3DF 0x1000de90
// SYNTHETIC: LS3DF11 0x1000da30
// $E20

// SYNTHETIC: LS3DF 0x10011d10
// SYNTHETIC: LS3DF11 0x10011830
// $E23

// SYNTHETIC: LS3DF 0x10011d20
// SYNTHETIC: LS3DF11 0x10011840
// $E25

// SYNTHETIC: LS3DF 0x10011d30
// SYNTHETIC: LS3DF11 0x10011850
// $E28

// SYNTHETIC: LS3DF 0x10011d40
// SYNTHETIC: LS3DF11 0x10011860
// $E31

// SYNTHETIC: LS3DF 0x100188a0
// SYNTHETIC: LS3DF11 0x100183c0
// $E30

// SYNTHETIC: LS3DF 0x10011d50
// SYNTHETIC: LS3DF11 0x10011870
// $E34

// The collision file's functions whose markers would be out of address order there: its static helpers are defined
// before their callers, as PS2 has them (the zero vector's $E comes due before TestColGeo only so), and VC6 emits each
// after its first caller. The static ones have no public symbol, so their names are the PDB's procedure names.
// FUNCTION: LS3DF 0x1000dec0
// FUNCTION: LS3DF11 0x1000da60
// ?TestColGeo@I3D_scene@@UBGPAVI3D_frame@@ABUS_vector@@0IPAMPAU3@P6G?AW4COLL_ENUMRET@@0MPAV2@PAX@Z4P6GH0M344@Z3H@Z

// FUNCTION: LS3DF 0x1000e780
// FUNCTION: LS3DF11 0x1000e320
// testVisual

// FUNCTION: LS3DF 0x10011d60
// FUNCTION: LS3DF11 0x10011880
// ?TestColSphere@I3D_scene@@UBGPAVI3D_frame@@ABUS_vector@@0MIPAU3@PAV2@P6G?AW4COLL_ENUMRET@@0M2PAX@Z@Z

// FUNCTION: LS3DF 0x10012520
// FUNCTION: LS3DF11 0x10012040
// sphTestVisual

// FUNCTION: LS3DF 0x100152a0
// FUNCTION: LS3DF11 0x10014dc0
// SphereIntersect

// The destructors the scene file's thunks register for WSNearSectorList and WSNearDummyList, and the one
// m_UpdateWeatherSystem's CamOldPos registers (it has nothing to destroy). VC6 numbers them per file, and other files
// have these names too. reccmp pairs the annotations of one name with our functions of that name in address order, so
// every file's up to the last one that needs it is annotated; tools/enames.py re-points them when a header moves the
// numbers.
// SYNTHETIC: LS3DF 0x10048a30
// SYNTHETIC: LS3DF11 0x10046980
// $E14

// SYNTHETIC: LS3DF 0x10048a80
// SYNTHETIC: LS3DF11 0x100469d0
// $E19

// The scene's empty initializer
// SYNTHETIC: LS3DF 0x10048aa0
// SYNTHETIC: LS3DF11 0x100469f0
// $E24

// The destructor the constructor's static bigBox registers (it has nothing to destroy)
// SYNTHETIC: LS3DF 0x10048ea0
// SYNTHETIC: LS3DF11 0x10046df0
// $E27

// SYNTHETIC: LS3DF 0x1004ddc0
// SYNTHETIC: LS3DF11 0x1004bc50
// $E30

// The destructors render.cpp's thunks register for CurrentActiveAreaList, SoundsForDeactivation, AddFGHlpStruct and
// AddPrtEHlpStruct
// SYNTHETIC: LS3DF 0x10061d00
// SYNTHETIC: LS3DF11 0x1005ef70
// $E14

// SYNTHETIC: LS3DF 0x10061d50
// SYNTHETIC: LS3DF11 0x1005efc0
// $E19

// SYNTHETIC: LS3DF 0x10061d90
// SYNTHETIC: LS3DF11 0x1005f000
// $E24

// SYNTHETIC: LS3DF 0x10061df0
// SYNTHETIC: LS3DF11 0x1005f060
// $E29

// The in-class functions' copies: Update, SetDir, SetName and LinkTo. The original has them at the end of the scene's
// file, ours come earlier (the headers have less inline code before them than the original's, see autopch.py). All but
// LinkTo are folded with other empty functions of their shape, so the markers are by name, the names our PDB keeps for
// the copies, which change with the link (tools/foldfix.py): Update's is its own, another class's or a base class's
// (CBaseRenderer::OnReceiveFirstSample's from I3d_light.cpp to I3d_area.cpp, from I3d_material.cpp, whose
// I3D_material::UpdateTexture and UpdateEnvTexture are in the group too, to I3d_sound.cpp and from I3d_singlemesh.cpp
// to I3d_singlemorph.cpp and again in I3d_portal.cpp, I3D_visual::m_RenderFGroup's in I3d_projector.cpp, in
// I3d_occluder.cpp and since I3d_particle.cpp, UpdateTexture's in render.cpp), and SetDir's and SetName's are scene
// functions of their shape or the shadow visual's (its SetCallback and Duplicate).
// FUNCTION: LS3DF 0x1004e970
// ?Update@I3D_scene@@UAGXXZ

// FUNCTION: LS3DF11 0x100726d0
// ?OnReceiveFirstSample@CBaseRenderer@@UAEXPAUIMediaSample@@@Z

// FUNCTION: LS3DF 0x1004e980
// ?SetCallback@I3D_scene@@UAGXP6GIPAVI3D_frame@@W4LS3D_CALLBACK_MESSAGE@@II@ZI@Z

// FUNCTION: LS3DF11 0x10051f90
// ?SetCallback@ShadowVisual@@EAGXP6GIPAVI3D_frame@@W4LS3D_CALLBACK_MESSAGE@@II@ZI@Z

// FUNCTION: LS3DF 0x1004e990
// ?Duplicate@I3D_scene@@EAG?AW4LS3D_RESULT@@QAVI3D_frame@@@Z

// FUNCTION: LS3DF11 0x10051fb0
// ?Duplicate@ShadowVisual@@EAG?AW4LS3D_RESULT@@QAVI3D_frame@@@Z

// FUNCTION: LS3DF 0x1004e9a0
// FUNCTION: LS3DF11 0x1004c800
// ?LinkTo@I3D_scene@@EAG?AW4LS3D_RESULT@@PAVI3D_frame@@I@Z

// The weather system's lists, out of line after the scene's functions
// TEMPLATE: LS3DF 0x1004e6e0
// TEMPLATE: LS3DF11 0x1004c570
// C_list<WE_STRUCT>::reserve

// TEMPLATE: LS3DF 0x1004e7a0
// TEMPLATE: LS3DF11 0x1004c630
// C_list<WE_STRUCT>::push_back

// TEMPLATE: LS3DF 0x1004e880
// TEMPLATE: LS3DF11 0x1004c710
// C_list<DUMMY_STRUCT>::push_back

// The helper these lists' new[] construct their elements' vector arrays with; the original's copy is in the first I3D
// file, ours in the scene's
// SYNTHETIC: LS3DF 0x10001340
// SYNTHETIC: LS3DF11 0x10001340
// `vector constructor iterator'

// The scene's function-local statics (VC6 writes them into the PDB under their plain names, but not
// m_UpdateSoundProperties' last_time at 0x101b4e70, which is in a block). PS2's names but last_time's; their .bss
// order follows from the functions' access (I3d_scene.cpp's header comment).
// GLOBAL: LS3DF 0x101b4ee0
// GLOBAL: LS3DF11 0x101b2000
// bigBox

// GLOBAL: LS3DF 0x101b4e48
// GLOBAL: LS3DF11 0x101b1f68
// LastUpdateTime

// GLOBAL: LS3DF 0x101b4e30
// GLOBAL: LS3DF11 0x101b1f50
// CamOldPos

// The guard of I3D_scene's constructor's static bigBox (I3d_scene.cpp), the only $S26 among our function statics
// (the buffer headers' <list> takes a number in the file)
// GLOBAL: LS3DF 0x101b4e5e
// GLOBAL: LS3DF11 0x101b1f7e
// $S26

// The guard of I3D_scene::m_UpdateWeatherSystem's static LastUpdateTime (I3d_scene.cpp), as our PDB names it
// GLOBAL: LS3DF 0x101b4e5d
// GLOBAL: LS3DF11 0x101b1f7d
// $S29
