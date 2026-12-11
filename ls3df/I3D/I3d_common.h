#pragma once

#include "ls3df.h"
#include "I3D/I3d_math.h"
#include "I3D/render/RadixSort.h"

#include <assert.h>
#include <d3d8.h>

// The 3D engine (PS2 I3d_*.cpp).

// windows.h's DrawText macro would rename the driver's DrawText
#undef DrawText
#undef LoadImage

class I3D_driver;
class I3D_scene;
class I3D_dummy;
class I3D_material;
class ITexture;
class ISND_3Dlistener;
class ISND_3Dsound;
class ISND_source;
class I3D_frame;
class I3D_visual;
class I3D_lensflare;
class I3D_camera;
class I3D_sector;
class I3D_light;
class I3D_sound;
class I3D_area;
class I3D_animation_set;
class I3D_mesh_object;
class I3D_mesh_level;
struct S_vector4;
class C_IBuffer;
class C_VBuffer;

// A block of one of the index buffers, as the engine uses it (PS2 name; IBManager.h has the buffers)
struct COMPLETE_IB_STRUCT {
    C_IBuffer *buffer;                  // NULL if none
    IDirect3DIndexBuffer8 *ib;
    int base;                           // the block's first index
};

// The bytes a vertex or index buffer holds at least (Insanity3D's name for the same constant of its buffer manager,
// which computes the size the same way)
#define RB_MANAGER_MEM_SIZE 0x20000

// A block of one of the vertex buffers, as the engine uses it (PS2 name; VBManager.h has the buffers)
struct COMPLETE_VB_STRUCT {
    C_VBuffer *buffer;                  // NULL if none
    IDirect3DVertexBuffer8 *vb;
    int base;                           // the block's first vertex
};

// The flags the engine's locks of its vertex and index buffers pass where they need none: 1.1's callers pass
// D3DLOCK_NOSYSLOCK (its out-of-line C_VBuffer::Lock takes the flags from them), 1.2's nothing
#if ENGINE_VERSION >= 395
#define BUFFER_LOCK_FLAGS 0
#else
#define BUFFER_LOCK_FLAGS D3DLOCK_NOSYSLOCK
#endif

// The frame types (the names are FrameType2String's)
enum I3D_FRAME_TYPE {
    FRAME_NULL,
    FRAME_VISUAL,
    FRAME_LIGHT,
    FRAME_CAMERA,
    FRAME_SOUND,
    FRAME_SECTOR,
    FRAME_DUMMY,
    FRAME_TARGET,
    FRAME_USER,
    FRAME_MODEL,
    FRAME_JOINT,
    FRAME_VOLUME,
    FRAME_OCCLUDER,
    FRAME_SCENE,
    FRAME_AREA,
    FRAME_SHADOW,
    FRAME_LANDSCAPE,                    // PC only
    FRAME_EMITOR,
    FRAME_LAST,                         // the number of frame types: the 4ds loader refuses a type from here on
};

// The visual types, four-character codes (the names are VisualType2String's, LNDP has none). PS2's are 0 to 9.
enum I3D_VISUAL_TYPE {
    I3D_VISUAL_OBJECT = 0x5f4a424f,     // OBJ_
    I3D_VISUAL_LIT_OBJECT = 0x50414d4c, // LMAP
    I3D_VISUAL_BILLBOARD = 0x44524242,  // BBRD
    I3D_VISUAL_SINGLEMESH = 0x4d474e53, // SNGM
    I3D_VISUAL_LENSF = 0x534e454c,      // LENS
    I3D_VISUAL_MORPH = 0x4850524d,      // MRPH
    I3D_VISUAL_SINGLEMORPH = 0x524d4d53, // SMMR
    I3D_VISUAL_PROJECTOR = 0x4a4f5250,  // PROJ
    I3D_VISUAL_PART_BASE = 0x42545250,  // PRTB
    I3D_VISUAL_PART_ELEMENT = 0x45545250, // PRTE
    I3D_VISUAL_LANDPATCH = 0x50444e4c,  // LNDP, a landscape's patch (PC only, the name is a guess)
    I3D_VISUAL_MIRROR = 0x5252494d,     // MIRR
    I3D_VISUAL_SHADOW = 0x00444853,     // SHD
};

// The driver's render states (PS2 type, 63 on PC; PS2's SetState takes 69, the same numbers up to 62). Every one is an
// enumerator, as in the original most likely: with all 63, 1.1's UpdateLodVertices and the lit object's m_AddFGroups
// compile to the original's code, where the 34 named ones alone don't (VC6's symbol numbering decides some of the
// allocator's ties). The names of most aren't known: the RS_UNKNOWN_ ones are placeholders, the others guesses, after
// Insanity3D's where the meaning agrees.
enum I3D_RENDERSTATE {
    RS_LINEARFILTER = 0,                // the textures' minification and magnification filter
    RS_UNKNOWN_1 = 1,                   // 1 by default; nothing reads it
    RS_MIPMAP = 2,                      // the mip filter, a D3DTEXF: 0 none, 1 point, 2 linear
    RS_USEZB = 3,                       // the z-buffer
    RS_WBUFFER = 4,                     // a w-buffer where there is a z-buffer (ZBufferEnable)
    RS_CLEAR = 5,                       // the rendering clears the screen first
    RS_CLEAR_ZBUFFER = 6,               // and the z-buffer (and stencil, where there is one)
    RS_DITHER = 7,
    RS_MIPMAP_BIAS = 8,                 // the textures' mipmap LOD bias
    RS_WIREFRAME = 9,
    RS_UNKNOWN_10 = 10,
    RS_UNKNOWN_11 = 11,
    RS_UNKNOWN_12 = 12,
    RS_LOADMIPMAP = 13,                 // the textures get mipmaps when they are created: those of MATF_MIPMAP materials
                                        // and the environment maps (Insanity3D's name, its number is 11)
    RS_UNKNOWN_14 = 14,
    RS_UNKNOWN_15 = 15,
    RS_TEXTUREDITHER = 16,              // the textures are dithered when converted to 16 bits (ITC_DITHER; Insanity3D's
                                        // name, its number is 17)
    RS_TEXTURETRUECOLOR = 17,           // the textures in a true color format (ITC_TRUECOLOR, as MATF_TRUECOLOR; the
                                        // name is a guess, after RS_LMTRUECOLOR)
    RS_DRAWVISUALS = 18,                // the rendering draws the sectors' visuals (Insanity3D's name, the same number);
                                        // setting it sets RecomputeAllGeometry
    RS_FOG = 19,                        // fog (Insanity3D's name, the same number); refused where the hardware
                                        // lacks it (PROBLEM_NO_FOG)
    RS_LOD_QUALITY = 20,                // a float, 1.0 by default: the levels of detail's distance scale (Insanity3D's
                                        // name, the same number)
    RS_TEXTURELOWDETAIL = 21,           // the textures at half their size but for MATF_FULL_SIZE materials (ITC_HALF),
                                        // and GetObjectLOD takes the next coarser level for VISF_TEXTURE_LOD visuals
                                        // (Insanity3D's name, its number is 22)
    RS_UNKNOWN_22 = 22,
    RS_UNKNOWN_23 = 23,
    RS_UNKNOWN_24 = 24,
    RS_TEXTURECOMPRESS = 25,            // the textures compressed but for MATF_NO_DXT materials (ITC_DXT; Insanity3D's
                                        // name, its number is 27)
    RS_UNKNOWN_26 = 26,                 // 1 by default; nothing reads it
    RS_UNKNOWN_27 = 27,
    RS_UNKNOWN_28 = 28,
    RS_UNKNOWN_29 = 29,
    RS_UNKNOWN_30 = 30,
    RS_UNKNOWN_31 = 31,
    RS_UNKNOWN_32 = 32,                 // 1 by default; nothing reads it
    RS_UNKNOWN_33 = 33,
    RS_LMTRUECOLOR = 34,                // the lightmaps' textures in the true color format, where there is one
                                        // (Insanity3D's name, its number is 35)
    RS_LMDITHER = 35,                   // the 16-bit lightmaps dithered (Insanity3D's name, its number is 36)
    RS_UNKNOWN_36 = 36,
    RS_UNKNOWN_37 = 37,
    RS_LOD_INDEX = 38,                  // -1 by default; the rendering copies it to ForceLodIndex, which nothing reads
                                        // (Insanity3D's name for its forced level of detail, -1 its default too)
    RS_USE_OCCLUSION = 39,              // the occluders hide what is behind them (Insanity3D's name for its own
                                        // state 47)
    RS_LM_AA_RATIO = 40,                // the lightmaps' samples per texel and axis (Construct; the name is a guess)
    RS_UNKNOWN_41 = 41,
    RS_UNKNOWN_42 = 42,
    RS_USESHADOWS = 43,                // the shadows are rendered (Insanity3D's name for its own state 13)
    RS_UNKNOWN_44 = 44,                 // the game turns it off; nothing reads it
    RS_UNKNOWN_45 = 45,                 // 1 by default, the game turns it off; nothing reads it
    RS_UNKNOWN_46 = 46,                 // the game turns it off; nothing reads it
    RS_UNKNOWN_47 = 47,                 // the game turns it off; nothing reads it
    RS_SHADOW_SW = 48,                  // shadow textures are filtered in software
    RS_FAST_FIND = 49,                  // named frames go into the driver's fast find tree (the name is a guess)
    RS_LOD_SCALE = 50,                  // in percent
    RS_USEPROJECTORS = 51,              // the projectors are rendered (the name is a guess, after RS_USESHADOWS)
    RS_UNKNOWN_52 = 52,
    RS_NONORTHO_TESSELLATION = 53,      // RsNonOrthoTessellation, inverted
    RS_ZBIAS_PROJECTOR = 54,            // RsZBiasProjector
    RS_ZBIAS_SHADOW = 55,               // RsZBiasShadow
    RS_UNKNOWN_56 = 56,
    RS_UNKNOWN_57 = 57,
    RS_UNKNOWN_58 = 58,
    RS_DRAWMIRRORS = 59,                // the mirrors render what they reflect (Insanity3D's name for its own
                                        // state 12); 1 by default
    RS_LIFT_PROJECTOR = 60,             // a float, 0.001 by default: how far the projections' clipped faces are lifted
                                        // and spread (SetClipParams; the name is a guess, after RS_ZBIAS_PROJECTOR)
    RS_LIFT_SHADOW = 61,                // a float, 0.001 by default: the same for the shadows (the name is a guess)
    RS_ENVMAP_SCALE = 62,               // a float, 1.0 by default: the planar environment maps' scale (EnvProcess);
                                        // RS_ENVMAP_SCALE_FREE_VBUFFERS frees the vertex buffers in video memory instead
    RS_LAST = 63,
};

// The value of RS_ENVMAP_SCALE that frees the vertex buffers in video memory and stores nothing (the name is a guess)
#define RS_ENVMAP_SCALE_FREE_VBUFFERS 666

// GetStats' index (PS2 type; the names are Insanity3D's, only the volume statistics exist)
enum I3DSTATSINDEX {
    I3DSTATS_VOLUME,
    I3DSTATS_RENDER,
    I3DSTATS_SCENE,
    I3DSTATS_VIDEO,
    I3DSTATS_MEMORY,
    I3DSTATS_SOUND,
    I3DSTATS_BSP,
};

// What an enumeration callback returns (PS2 type, Insanity3D's names)
enum I3DENUMRET {
    I3DENUMRET_OK,
    I3DENUMRET_SKIPCHILDREN,
    I3DENUMRET_CANCEL,
};

// EnumFrames' flags: the frame types to take, and how to match the names (Insanity3D's names; TARGET, AREA and SHADOW
// are guesses)
#define ENUMF_VISUAL 0x1
#define ENUMF_LIGHT 0x2
#define ENUMF_CAMERA 0x4
#define ENUMF_SOUND 0x8
#define ENUMF_SECTOR 0x10
#define ENUMF_DUMMY 0x20
#define ENUMF_TARGET 0x40
#define ENUMF_MODEL 0x80
#define ENUMF_USER 0x100
#define ENUMF_VOLUME 0x200
#define ENUMF_JOINT 0x400
#define ENUMF_OCCLUDER 0x800
#define ENUMF_AREA 0x1000
#define ENUMF_SHADOW 0x2000
#define ENUMF_ALL 0xffff
#define ENUMF_WILDMASK 0x10000 // '*' ends the name, '?' is any character
#define ENUMF_CASESENS 0x20000

typedef void __stdcall I3D_ENUMVISUALPROC(I3D_VISUAL_TYPE type, const char *name);
typedef I3DENUMRET __stdcall I3D_ENUMPROC(I3D_frame *frame, uint context);

// A bounding sphere (PS2 I3D_bsphere)
struct I3D_bsphere {
    S_vector pos;
    float radius;
};

// A vertex's texture coordinates (PS2 I3D_text_coor)
struct I3D_text_coor {
    float u, v;
};

// A float's bits as an int, for the render states that hold floats (Insanity3D's I3DFloatAsInt). The local is an
// int the float is stored into: a store through another type is no definition for C2's stack layout, which decides
// the local's slot wherever this is inlined. By reference: the lit object's Construct calls the copy with ecx.
// FUNCTION: LS3DF 0x100268b0
// FUNCTION: LS3DF11 0x10026350
inline int I3DFloatAsInt(const float &f)
{
    int t; *(float *)&t = f;
    return t;
}

// The other way (Insanity3D's I3DIntAsFloat), for the parameters that pass floats as their bits
inline float I3DIntAsFloat(int i)
{
    return *(float *)&i;
}

// I3D_frame::m_FrmFlags (names mostly guessed)
#define FRMFLAGS_ON 0x1                 // visible (SetOn)
#define FRMFLAGS_ROT_VALID 0x4          // m_Rot holds the local matrix's rotation
#define FRMFLAGS_QUAT_VALID 0x8         // m_Rot holds the rotation the local matrix was made from
#define FRMFLAGS_MAT_VALID 0x10         // the local matrix is up to date
#define FRMFLAGS_WMAT_VALID 0x20        // the world matrix is up to date
#define FRMFLAGS_HR_BOUND_VALID 0x40    // m_HRBoundVol (the hierarchy's bound volume) is up to date
#define FRMFLAGS_LOCKED 0x80            // the position doesn't change (SetPos)
#define FRMFLAGS_HR_BOUND_W_VALID 0x100 // m_HRBoundVolW is up to date
#define FRMFLAGS_CALLBACK_MASK 0x1e00   // the messages the callback gets
#define FRMFLAGS_CHANGED 0x2000         // moved since the last Update
#define FRMFLAGS_TARGET 0x4000          // a target's frame (I3D_target::DeleteFromAnyTarget)
#define FRMFLAGS_SHADOW 0x8000          // a shadow's frame (I3D_shadow::DeleteFromAnyShadow)
#define FRMFLAGS_IN_VIEW 0x10000        // the portal walk's first pass found it in the view's depth range: a frame seen
                                        // through a portal, which CTP_EnumProc then tests against the portal's planes,
                                        // or an occluder in front of the camera; an occluder hides nothing without it
                                        // (I3D_occluder::UpdateShadow; the name is a guess)
// The hierarchy has areas, sectors, occluders: each of these frames has its own from its constructor on, and LinkTo
// keeps it in a parent of the type
#define FRMFLAGS_HR_AREAS 0x40000
#define FRMFLAGS_HR_SECTORS 0x80000
#define FRMFLAGS_HR_OCCLUDERS 0x100000
#define FRMFLAGS_CLIP 0x200000          // has to be clipped (the name is a guess)
#define FRMFLAGS_TICK 0x400000          // in its scene's tick list
#define FRMFLAGS_NO_CULL 0x8000000      // the portal walk's culling skips it and its children: set by the cameras',
                                        // occluders' and sectors' constructors and the camera's Duplicate (the name is a
                                        // guess)
#define FRMFLAGS_INTERPOLATOR 0x10000000 // has an interpolator (I3D_IPolSet::GetFrameInterpolator)
#define FRMFLAGS_FFTREE 0x20000000      // in the driver's fast find tree
#define FRMFLAGS_UPDATE 0x40000000      // to update
#define FRMFLAGS_WEATHER 0x80000000     // a dummy in a scene's weather system (I3D_scene::WeatherSystemAddDummy)
// The flags Duplicate doesn't copy: the world matrix's and bound volumes' validity, the lists the frame is in, the
// interpolator, the sector and occluder hierarchy bits and FRMFLAGS_UPDATE
#define FRMFLAGS_NO_DUPLICATE (FRMFLAGS_WMAT_VALID | FRMFLAGS_HR_BOUND_VALID | FRMFLAGS_HR_BOUND_W_VALID | \
    FRMFLAGS_TARGET | FRMFLAGS_SHADOW | FRMFLAGS_HR_SECTORS | FRMFLAGS_HR_OCCLUDERS | FRMFLAGS_TICK | \
    FRMFLAGS_INTERPOLATOR | FRMFLAGS_FFTREE | FRMFLAGS_UPDATE | FRMFLAGS_WEATHER)

// What a frame's callback is told (PS2 type; the names are guesses). SetCallback's flags are the messages to send.
enum LS3D_CALLBACK_MESSAGE {
    LS3D_CALLBACK_MESSAGE_0,
    CBM_PROGRESS = 8,                   // a loader's progress (I3D_LOAD_CB_PROC; Insanity3D's name, its value is 0)
    CBM_ERROR = 0x10,                   // Insanity3D's next two, its 1 and 2: the game's scene loader ignores both, and
    CBM_LOG = 0x20,                     // no loader of LS3DF's sends them
    LS3D_CALLBACK_NOTE = 0x200,         // an animation passed a note key: the note, its time in ms
                                        // (I3D_interpolator::Update)
    LS3D_CALLBACK_LOD = 0x400,          // a visual's level of detail changed: the old one, the new one (GetObjectLOD)
    LS3D_CALLBACK_ANIM_END = 0x800,     // an animation reached an end: its index (I3D_IPolSet::Tick)
    LS3D_CALLBACK_NOTE_STRING = 0x1000, // an animation passed a string note key: the string, its time in ms
};

// LinkTo's flags: the first is Insanity3D's I3DLINK_UPDMATRIX, the same value and role
#define I3DLINK_UPDMATRIX 0x1           // keep the world matrix: the local one is made again against the new parent
#define I3DLINK_DISCARD_BOUND 0x2       // the old parent's and the frame's hierarchy bound volumes are discarded (the
                                        // name is a guess)
#define I3DLINK_UPDATE 0x4              // the frame is updated at once, instead of I3DLINK_DISCARD_BOUND's discard (the
                                        // name is a guess)

// A frame's callback (PS2's parameters; the calling convention isn't confirmed)
typedef uint __stdcall I3D_CALLBACK(I3D_frame *frame, LS3D_CALLBACK_MESSAGE message, uint param1, uint param2);

// The callback the Open functions' loaders report to (Insanity3D's name, PS2's parameters; Load.cpp): CBM_PROGRESS with
// the progress from 0 to 1 as a float's bits and 0 at the start, 1 on the way and 2 at the end, then the caller's
// context. The flags of the Open functions say what to report (Insanity3D's names and values).
typedef void __stdcall I3D_LOAD_CB_PROC(LS3D_CALLBACK_MESSAGE msg, uint prm1, uint prm2, void *context);
#define I3DLOAD_LOG 0x1                 // kept without a callback
#define I3DLOAD_PROGRESS 0x2
#define I3DLOAD_ERRORS 0x4              // C_mission::Open passes it; no loader of LS3DF's tests it
// CBM_PROGRESS' second parameter (Insanity3D's comment has the same values, without names)
#define LOAD_PROGRESS_BEGIN 0
#define LOAD_PROGRESS_STEP 1
#define LOAD_PROGRESS_END 2
// I3D_lit_object::Construct's own (the names are guesses)
#define LOAD_PROGRESS_LM_FILL 3         // the texels outside the faces are being filled
#define LOAD_PROGRESS_LM_BLUR 4         // the rectangle is being blurred
#define LOAD_PROGRESS_LM_GROUP 5        // a face joined a group: MAKELONG(the faces left, the group's size)
#define LOAD_PROGRESS_LM_RECTANGLE 6    // the group's rectangle is being searched: MAKELONG(its vertices, those done)

// A bounding box and the sphere around it (PS2 I3D_bvolume)
struct I3D_bvolume {
    I3D_bbox bbox;
    I3D_bsphere bsphere;
};
