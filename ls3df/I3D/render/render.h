#ifndef I3D_RENDER_H
#define I3D_RENDER_H

// Render state helpers of the rendering code (the file's name is a guess), included by every file that draws, the
// driver's draws too: as calls they give those the original's inline decisions (I3d_driver.cpp's comment), and where
// the budget doesn't inline them the calls go to the copies the linker kept (in the billboard file's code).
// They are inline functions because the original's I3D_object::m_RenderFGroup inlines SetBlendState and
// SetVertexFormat in its first calls and calls them in later ones. Written out instead, our build inlined the
// multipass helpers the original calls.
#include "I3D/I3D.h"

// Its assert is Insanity3D's, the default of SetupBlendInternal's switch (I3D.h has the helpers' asserts)
// FUNCTION: LS3DF 0x1000ab40
// FUNCTION: LS3DF11 0x1000a7d0
inline void SetBlendState(uint state)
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

// FUNCTION: LS3DF 0x1000ae50
// FUNCTION: LS3DF11 0x1000aae0
inline void SetVertexFormat(uint format)
{
    assert(m_pD3DDevice8);
    if (m_CurrVertexFormat == format)
        return;
    m_CurrVertexFormat = format;
    switch (format) {
    case VF_LVERTEX:
        m_pD3DDevice8->SetVertexShader(m_LVertexVS);
        break;
    case VF_LVERTEX2:
        m_pD3DDevice8->SetVertexShader(m_LVertex2VS);
        break;
    case 2:
        m_pD3DDevice8->SetVertexShader(D3DFVF_DIFFUSE);
        break;
    case 3:
        m_pD3DDevice8->SetVertexShader(D3DFVF_DIFFUSE | D3DFVF_TEX1);
        break;
    case VF_TLVERTEX:
        m_pD3DDevice8->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
        break;
    case VF_TLVERTEX2:
        m_pD3DDevice8->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX2);
        break;
    case VF_VERTEX:
        m_pD3DDevice8->SetVertexShader(m_VertexVS);
        break;
    }
}

// The second texture stage's color op (the name is a guess). The rendering calls it out of line; the copy the linker
// keeps is I3d_lit_object.cpp's.
// FUNCTION: LS3DF 0x10029f30
// FUNCTION: LS3DF11 0x100295c0
inline void SetColorOp1(uint op)
{
    assert(m_pD3DDevice8);
    if (m_CurrColorOp1 == op)
        return;
    m_CurrColorOp1 = op;
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLOROP, op);
}

// D3DRS_CULLMODE, D3DCULL_CCW being the driver's m_CullMode (the billboards' rendering; the name is a guess). The
// weather renderer calls it out of line; the linker keeps I3d_lit_object.cpp's copy (I3D_driver::DrawTriangles, which
// comes before it, inlines it, as in the original).
// FUNCTION: LS3DF 0x10029ef0
// FUNCTION: LS3DF11 0x10029580
inline void SetCullState(uint cull)
{
    assert(m_pD3DDevice8);
    if (m_CurrCullState == cull)
        return;
    m_CurrCullState = cull;
    if (cull == D3DCULL_CCW)
        m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, m_CullMode);
    else
        m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, cull);
}

// D3DRS_CLIPPING (Insanity3D has the same helper, commented out, under this name). Two calls, as IGraph::SetState's
// DXS_CLIPPING: the copy the linker kept is the mirrors' file's.
// FUNCTION: LS3DF 0x100333d0
// FUNCTION: LS3DF11 0x100323a0
inline void SetClipping(uint clip)
{
    assert(m_pD3DDevice8);
    if (m_CurrClipState == clip)
        return;
    m_CurrClipState = clip;
    if (clip == TRUE)
        m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, TRUE);
    else
        m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, FALSE);
}

// IGraph.cpp's D3DRS_ZBIAS as it set it last
extern uint m_CurrZBias;

// D3DRS_ZBIAS (the name is a guess): the shadows' and projectors' bias, and the rendering's for the visuals with
// 0x100. As a helper, its call spends the inline budget that keeps the projectors' m_RenderFGroup from inlining its
// SetVertexFormat, as the original's doesn't; written out, it does. The copy the linker keeps is render.cpp's, after
// its functions.
// FUNCTION: LS3DF 0x100659f0
// FUNCTION: LS3DF11 0x10062cd0
inline void SetZBias(int bias)
{
    assert(m_pD3DDevice8);
    if (m_CurrZBias == (uint)bias)
        return;
    m_CurrZBias = bias;
    m_pD3DDevice8->SetRenderState(D3DRS_ZBIAS, bias);
}

// IGraph.cpp's fog render states, which SetFog keeps
extern int m_CurrFogType;
extern float m_CurrFogStart;
extern float m_CurrFogEnd;

// SetFog's types, m_CurrFogType (the names are guesses): D3DFOG_LINEAR, D3DFOG_EXP and D3DFOG_EXP2, whose own values
// differ
#define FOGTYPE_LINEAR 0                // from start to end
#define FOGTYPE_EXP 1                   // start is the density
#define FOGTYPE_EXP2 2

// The fog render states, set where they differ from IGraph's (PC only, the name is a guess): linear from start to end
// (FOGTYPE_LINEAR), or exponential or squared with start as the density
// FUNCTION: LS3DF 0x1004e390
// FUNCTION: LS3DF11 0x1004c220
inline void SetFog(uint state, uint type, float start, float end, uint color)
{
    if (m_CurrFogState != state) {
        m_CurrFogState = state;
        if (state == TRUE)
            m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, TRUE);
        else {
            m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
            return;
        }
    } else if (!state)
        return;
    if (m_CurrFogType != type) {
        m_CurrFogType = type;
        switch (type) {
        case FOGTYPE_LINEAR:
            m_pD3DDevice8->SetRenderState(m_HardwareCaps & HWCAPS_TABLEFOG ? D3DRS_FOGTABLEMODE : D3DRS_FOGVERTEXMODE,
                D3DFOG_LINEAR);
            break;
        case FOGTYPE_EXP:
            m_pD3DDevice8->SetRenderState(m_HardwareCaps & HWCAPS_TABLEFOG ? D3DRS_FOGTABLEMODE : D3DRS_FOGVERTEXMODE,
                D3DFOG_EXP);
            break;
        case FOGTYPE_EXP2:
            m_pD3DDevice8->SetRenderState(m_HardwareCaps & HWCAPS_TABLEFOG ? D3DRS_FOGTABLEMODE : D3DRS_FOGVERTEXMODE,
                D3DFOG_EXP2);
            break;
        }
    }
    switch (m_CurrFogType) {
    case FOGTYPE_LINEAR:
        if (!IsAbsMrgZero(m_CurrFogEnd - end)) {
            m_CurrFogEnd = end;
            m_pD3DDevice8->SetRenderState(D3DRS_FOGEND, I3DFloatAsInt(end));
        }
        if (!IsAbsMrgZero(m_CurrFogStart - start)) {
            m_CurrFogStart = start;
            m_pD3DDevice8->SetRenderState(D3DRS_FOGSTART, I3DFloatAsInt(start));
        }
        break;
    case FOGTYPE_EXP:
    case FOGTYPE_EXP2:
        if (!IsAbsMrgZero(m_CurrFogStart - start)) {
            m_CurrFogStart = start;
            m_pD3DDevice8->SetRenderState(D3DRS_FOGDENSITY, I3DFloatAsInt(start));
        }
        break;
    }
    if (m_CurrFogColor != color) {
        m_CurrFogColor = color;
        m_pD3DDevice8->SetRenderState(D3DRS_FOGCOLOR, color);
    }
}

#endif
