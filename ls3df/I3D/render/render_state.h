#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_object.h"
#include "I3D/I3d_driver.h"

// IGraph.cpp's render states, which the I3D code sets through the helpers below
extern IDirect3DDevice8 *m_pD3DDevice8;
extern D3DTEXTUREOP m_CurrColorOp;
extern D3DTEXTUREOP m_CurrAlphaOp;
extern uint m_CurrAlphaState;
extern uint m_CurrBlendState;
extern D3DCULL m_CurrCullState;
extern VERTEX_FORMAT m_CurrVertexFormat;
extern DWORD m_VertexVS;
extern DWORD m_LVertexVS;
extern DWORD m_LVertex2VS;
extern uint m_CurrClipState;
extern D3DTEXTUREOP m_CurrColorOp1;
extern uint m_CurrFogState;
// D3DRS_ZFUNC as IGraph set it last
extern uint m_CurrZCompare;
#define ZFUNC_ALWAYS 0                  // D3DCMP_ALWAYS
#define ZFUNC_LESSEQUAL 1               // D3DCMP_LESSEQUAL
extern uint m_CurrFogColor;
extern D3DCULL m_CullMode;
// The color op that modulates by the texture: D3DTOP_MODULATE2X, or D3DTOP_MODULATE without it
extern D3DTEXTUREOP m_Modulate2X;
// What IGraph::Init found the card lacks or gets wrong, by its caps and its make (the names are guesses)
extern uint m_ProblemFlags;
#define PROBLEM_CLIP_ALWAYS 0x2         // every visual is clipped (IGRAPH_CLIP_ALWAYS, single-texture cards, old Matrox
                                        // cards, the G550, ATI's)
#define PROBLEM_NO_MODULATE2X 0x4       // no D3DTOP_MODULATE2X: the vertex colors are doubled in software
#define PROBLEM_NO_DXT 0x8              // no DXT textures, whatever the card claims
#define PROBLEM_NO_BLENDFACTORALPHA 0x10 // no D3DTOP_BLENDFACTORALPHA: ENVBLEND_FACTOR isn't in one pass
#define PROBLEM_NO_BLENDCURRENTALPHA 0x20 // no D3DTOP_BLENDCURRENTALPHA: ENVBLEND_ALPHA isn't
#define PROBLEM_NO_ADD 0x40             // no D3DTOP_ADD: ENVBLEND_ADD isn't, and the lightmaps' second pass selects
#define PROBLEM_NO_FOG 0x80             // RS_FOG stays off (old Matrox cards)
#define PROBLEM_ZBIAS_SCALE 0x100       // the z biases are divided by 4, rounded up (ATI's cards)
// What the device can do (HWCAPS_*, ls3df.h)
extern uint m_HardwareCaps;

extern uint m_AlphaRefValue;
extern D3DVIEWPORT8 m_D3DViewPort8;

// Functions that set a render state where it changed (names guessed). PS2 inlines them all. On PC they are inline,
// these four here and the rest in I3D/render/render.h: VC6 inlines them where the inline budget allows it, and the
// copies the linker kept are in the billboard file's code, in this order (/YX: a header's functions come out in the
// order the headers define them).
// They return early when the state is set already, as IGraph::SetState's cases break, and each costs one unit of inline
// size more than its code: one unit less in each costs Render the post-render setNewAlphaOp and the lens flares'
// setNewClipState and erase, and the object's, lit object's and billboard's m_RenderFGroup their original calls.
// setNewFogState has none.
// - The five whose globals have 3.76's DirectX enum types (setNewColorOp, setNewAlphaOp, setNewColorOp1,
//   setNewCullState, SetVertexFormat) take uint, as the callers' conversions show, and store it through a uint
//   reference, which is the unit. A cast of the parameter ((D3DTEXTUREOP)op) costs the same, but VC6's inliner doesn't
//   substitute an argument for a parameter the body reads as another type: each inlined copy keeps its constant in a
//   variable, which takes an inliner slot and makes optimizer temporaries, and those numbers swap an address's two
//   registers in Render (the near sector's sort) and in DrawTriangles (the first reserve's copy).
// - The others have an assert that compiles to nothing (NDEBUG, ls3df/CMakeLists.txt). setNewBlendState's is
//   Insanity3D's (default: assert(0); in SetupBlendInternal's switch, the same cost there); setNewAlphaState's
//   counterpart there (SetupAlphaTest) asserts nothing, so the others' condition is a guess.

// FUNCTION: LS3DF 0x1000aa30
// FUNCTION: LS3DF11 0x1000a6c0
inline void setNewAlphaState(uint state)
{
    assert(m_pD3DDevice8);
    if (m_CurrAlphaState == state)
        return;
    m_CurrAlphaState = state;
    switch (state) {
    case ALPHASTATE_NONE:
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        break;
    case ALPHASTATE_BLEND:
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 1);
        break;
    case ALPHASTATE_TEST:
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, m_AlphaRefValue);
        break;
    case ALPHASTATE_BLEND_ALL:
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 0);
        break;
    }
}

// FUNCTION: LS3DF 0x1000ab40
// FUNCTION: LS3DF11 0x1000a7d0
inline void setNewBlendState(uint state)
{
    if (m_CurrBlendState == state)
        return;
    m_CurrBlendState = state;
    switch (state) {
    case BLENDSTATE_ALPHA:
        m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        break;
    case BLENDSTATE_ADD_ALPHA:
        m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        break;
    case BLENDSTATE_ADD:
        m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
        m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        break;
    case BLENDSTATE_MODULATE:
        m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
        m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
        break;
    case BLENDSTATE_MODULATE2X:
        m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
        m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
        break;
    default:
        assert(0);
    }
}

// FUNCTION: LS3DF 0x1000ac30
// FUNCTION: LS3DF11 0x1000a8c0
inline void setNewColorOp(uint op)
{
    if (m_CurrColorOp == op)
        return;
    (uint &)m_CurrColorOp = op;
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLOROP, op);
}

// FUNCTION: LS3DF 0x1000ac60
// FUNCTION: LS3DF11 0x1000a8f0
inline void setNewAlphaOp(uint op)
{
    if (m_CurrAlphaOp == op)
        return;
    (uint &)m_CurrAlphaOp = op;
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ALPHAOP, op);
}

// I3d_driver.cpp's globals (PS2 names): the values the driver set last, by I3D_RENDERSTATE
extern int renderState[RS_LAST];
#ifdef LS3DF_ENGINE
extern C_list<TLVERTEX> TLVertList; // the draws' vertices (the mirrors' file declares LVertList itself)
#else
extern C_list<LVERTEX> LVertList;   // the draws' vertices (the mirrors' too)
#endif

// I3D_driver::DrawTriangles' flags, which the mirrors' Draw takes too: the transparency is the low byte (Insanity3D's
// name for its mask, spelling included; the other names are guesses)
#define I3DDRAW_TRANPARENCY_MASK 0xff
#define I3DDRAW_TRANSFORMED 0x100       // the vertices are transformed (TLVERTEX)
#define I3DDRAW_NOCULL 0x200
#define I3DDRAW_CULL_CW 0x400

// Whether the driver is initialised (set by its Init, cleared by its Close)
extern bool I3DIsInit;

// The driver's volume statistics, which its GetStats copies out and IGraph::Init clears
extern uint volumeStats[8];

// The z-buffer type of RS_USEZB, D3DZB_TRUE or with RS_WBUFFER D3DZB_USEW
extern uint ZBufferEnable;

// T&l.cpp: the lights' scale of the vertex colors, 128 or 255 without MODULATE2X (Insanity3D's driver member for the
// same, 0.5 or 1.0 there)
extern float Float128;
void LightingSetSector(I3D_sector *sector);
bool PrepareLights(uchar *dst, uint dst_stride, I3D_mesh_level *level, const uchar *src, uint src_stride,
    I3D_object *obj, const S_matrix &m, uint mode, bool force, lod *rec);
void TransparencyProcess(uchar *dst, uint dst_stride, I3D_mesh_level *level, I3D_object *obj, lod *rec);
struct POS_NORM;
void EnvProcess(void *dst, uint dst_stride, void *src, uint src_stride, uint count, S_vector &cam_pos,
    const S_matrix &m, float scale, float u_ofs, float v_ofs, int mode, I3D_frame *frm);
void TransformProcess(POS_NORM *dst, I3D_vertex *src, int count, const S_matrix &m, const S_matrix &mn);
void TransformProcessW(POS_NORM *dst, I3D_vertex *src, int count, const S_matrix &m1, const S_matrix &mn1,
    float *weights, const S_matrix &m2, const S_matrix &mn2);
// FogProcess' modes (the names are guesses)
#define FOGPROC_FACTOR 0                // 255 near to 0 far: Direct3D's vertex fog, into the specular alpha
#define FOGPROC_ALPHA 1                 // 0 near to 255 far: the fog pass's alpha
void FogProcess(uchar *dst, float *src, uint stride, uint count, I3D_light *light, int mode);
void SwapBytes(uchar *a, uchar *b, uint stride, ushort *faces, uint num_faces, int restore);
int __stdcall TexelCallback(const S_vector &pos, float f, I3D_frame *frm, void *color, void *context);

// T&l.cpp's $E5, TempLightList's constructor loop: its only reference points inside the array, so reccmp can pair it only
// by name. The eighth $E5 in link order, after clipper.cpp's and the frame, landscape, model, portal, target and lightmap
// files'.
// SYNTHETIC: LS3DF 0x10065a10
// SYNTHETIC: LS3DF11 0x10062cf0
// $E5

// And the destructor PrepareLights registers for its static color (S_color's, empty)
// SYNTHETIC: LS3DF 0x10066b40
// SYNTHETIC: LS3DF11 0x10063e20
// $E11

// render.cpp's camera, which the 3D texts and sprites face and the fog is scaled by
extern I3D_camera *pCurrentCamera;
// render.cpp's: the camera's view and projection
extern S_matrix *pViewProjMatrix;
