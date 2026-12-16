// The lightmaps' textures (PS2 lightmap.cpp), at 0x1005d010-0x10060390 in the original: the list of the textures with
// room left, then LightMap in PS2's order (m_ConvertRGB, the constructor and destructor, the free rectangles' lists,
// m_AddTexture, m_FillLineRGB, m_Resize and m_CreateLM), with the header's zero vector's $E (0x1005e380) in the middle,
// as in I3d_math.cpp, and the lists' out-of-line templates at the end. Names are the PS2 build's unless noted.
// LightMap packs a lit object level's lightmaps into a texture of 128 to 512 texels a side, shared with other levels'
// while it has room: each texture's free room is a list of free rectangles, sorted by area, which m_AddTexture takes
// the first fitting one of and splits.
//
// Not matching yet: the zero vector's $E comes after m_CreateLM in ours. An unused function of 25 to 55 statements
// before m_FillLineRGB puts it at the original's place (tools/autopch.py), so the original's source up to there was
// that much longer; PS2's FreeTexBlList is in it already.
#include "I3D/mesh/lightmap.h"
#include "I3D/I3D.h"
#include "IGraph/IGraph.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// IGraph.cpp's texture formats
extern D3DFORMAT m_TrueColorTexturePixelFormat;
extern D3DFORMAT m_Alpha1TexturePixelFormat;
extern uint m_MaxTextureWidth;
extern uint m_MaxTextureHeight;

// How a rectangle fits the first free rectangle m_AddTexture finds it room in (the names are guesses)
#define LM_FIT_AS_IS 1                  // only as it is
#define LM_FIT_EITHER 2                 // either way: the larger piece left decides
#define LM_FIT_ROTATED 3                // rotated: so it fits exactly, or only so

// A texture's free room (PS2 TEXBL_STRUCT, 0x28 bytes): its free rectangles, and the rectangles packed into it.
// Defined here: the copy of its constructor follows the destructor, its first user, where a precompiled header's
// inline function would come later (tools/autopch.py).
struct TEXBL_STRUCT {
    short sx, sy;                       // 0x00, the texture's size
    int free_area;                      // 0x04, the free rectangles' area
    int lost_area;                      // 0x08, of the rectangles too thin to use (less than 3 texels)
    RECT_STRUCT *first;                 // 0x0c, the free rectangles, the smallest first
    RECT_STRUCT *last;                  // 0x10
    C_list<OFFSET_STRUCT> offsets;      // 0x14, of the rectangles packed while m_CreateLM tries it
    ITexture *texture;                  // 0x24, NULL until created

    TEXBL_STRUCT() : offsets(10) {}
};

// The textures with room left, sorted by their free area, the smallest first (PS2's static)
// GLOBAL: LS3DF 0x101b5128
// GLOBAL: LS3DF11 0x101b2238
static C_list<TEXBL_STRUCT> GlobalRemainTexBlList(3);

// Frees the list, adding the memory it held to mem. PS2's, which calls it; on PC nothing does, and the linker drops it.
void FreeTexBlList(int *mem)
{
    for (int i = 0; i < GlobalRemainTexBlList.size(); i++) {
        *mem += GlobalRemainTexBlList[i].offsets.size() * sizeof(OFFSET_STRUCT) + sizeof(TEXBL_STRUCT);
        GlobalRemainTexBlList[i].offsets.clear();
        RECT_STRUCT *r = GlobalRemainTexBlList[i].first;
        while (r) {
            *mem += sizeof(RECT_STRUCT);
            RECT_STRUCT *next = r->next;
            delete r;
            r = next;
        }
    }
    GlobalRemainTexBlList.clear();
}

// Debug draws of 3.76's (target/LS3D.dll, __fastcall): fill a rectangle of a texture, and each of a texture's free
// rectangles with a random color. 1.2 keeps no caller of either, and the linker drops them.
void __fastcall FillRect(RECT *rc, ITexture *texture, DWORD color)
{
    texture->Fill(rc, color, 0);
}

void __fastcall DrawFreeAreas(TEXBL_STRUCT *tb, ITexture *texture)
{
    for (RECT_STRUCT *r = tb->first; r; r = r->next) {
        RECT rc = r->rc;
        rc.right += rc.left;
        rc.bottom += rc.top;
        FillRect(&rc, texture, rand() * rand());
    }
}

// Converts a rectangle's texels to the lightmaps' texture format: copied as RGB for the 24 and 32-bit formats and L8
// (m_CreateLM converts them as it fills the texture), to 16 bits for the 1-5-5-5 ones, dithered with RS_LMDITHER
// (Floyd-Steinberg, each texel's error an S_vector, as PS2's; new[] skips S_vector's empty constructor). A 3x3
// rectangle keeps its single color.
// The 16-bit colors: green masked before the shift ((g & 0xf8) << 2) and the dithered blue masked after it give the
// original's byte loads and shifts (and sx in bx from the start), the blue texel read inside the expression (*s++)
// and the dithered loop's third s++ after the store its late increments. The memset's size starts with the sizeof, as
// PS2's ((sx + 2) * 16 first): VC6 then keeps the element count across new[] and multiplies again, where n * sizeof
// in any spelling keeps n * 12.
// FUNCTION: LS3DF 0x1005d090
// FUNCTION: LS3DF11 0x1005a300
bool LightMap::m_ConvertRGB(ushort sx, ushort sy, void *src, void **dst)
{
    if (sx == LM_SINGLE_COLOR_SIZE && sy == LM_SINGLE_COLOR_SIZE)
        return true;
    D3DFORMAT fmt;
    if (renderState[RS_LMTRUECOLOR] && m_TrueColorTexturePixelFormat)
        fmt = m_TrueColorTexturePixelFormat;
    else
        fmt = m_Alpha1TexturePixelFormat;
    S_vector *err = NULL;
    if ((fmt == D3DFMT_X1R5G5B5 || fmt == D3DFMT_A1R5G5B5) && renderState[RS_LMDITHER]) {
        err = new S_vector[(sx + 2) * (sy + 1)];
        memset(err, 0, sizeof(S_vector) * (sx + 2) * (sy + 1));
    }
    uchar *s = (uchar *)src;
    switch (fmt) {
    case D3DFMT_X1R5G5B5:
    case D3DFMT_A1R5G5B5:
        *dst = new ushort[sy * sx];
        if (renderState[RS_LMDITHER]) {
            for (int y = 0; y < sy; y++) {
                for (int x = 0; x < sx; x++) {
                    S_vector &e = err[y * (sx + 2) + x + 1];
                    float r = *s++ + e.x;
                    float g = *s++ + e.y;
                    float b = *s + e.z;
                    float er = (float)(fmod(r, 8.0) / 16);
                    float eg = (float)(fmod(g, 8.0) / 16);
                    float eb = (float)(fmod(b, 8.0) / 16);
                    S_vector &e1 = err[y * (sx + 2) + x + 2];
                    e1.x += er * 7.0f;
                    e1.y += eg * 7.0f;
                    e1.z += eb * 7.0f;
                    S_vector &e2 = err[(y + 1) * (sx + 2) + x];
                    e2.x += er * 3.0f;
                    e2.y += eg * 3.0f;
                    e2.z += eb * 3.0f;
                    S_vector &e3 = err[(y + 1) * (sx + 2) + x + 1];
                    e3.x += er * 5.0f;
                    e3.y += eg * 5.0f;
                    e3.z += eb * 5.0f;
                    S_vector &e4 = err[(y + 1) * (sx + 2) + x + 2];
                    e4.x += er;
                    e4.y += eg;
                    e4.z += eb;
                    if (r > 255.0f)
                        r = 255.0f;
                    if (g > 255.0f)
                        g = 255.0f;
                    if (b > 255.0f)
                        b = 255.0f;
                    int ir = FloatToInt(r);
                    int ig = FloatToInt(g);
                    int ib = FloatToInt(b);
                    ((ushort *)*dst)[y * sx + x] =
                        0x8000 | (ir >> 3) << 10 | (ig & 0xf8) << 2 | ((ib >> 3) & 0x1f);
                    s++;
                }
            }
        } else {
            for (int y = 0; y < sy; y++) {
                for (int x = 0; x < sx; x++) {
                    uchar r = *s++;
                    uchar g = *s++;
                    ((ushort *)*dst)[y * sx + x] = 0x8000 | (r >> 3) << 10 | (g & 0xf8) << 2 | (*s++ >> 3);
                }
            }
        }
        break;
    case D3DFMT_R8G8B8:
    case D3DFMT_A8R8G8B8:
    case D3DFMT_X8R8G8B8:
    case D3DFMT_L8:
        *dst = new uchar[sx * sy * 3];
        memcpy(*dst, src, sx * sy * 3);
        break;
    default:
        delete[] err;
        return false;
    }
    delete[] err;
    return true;
}

// FUNCTION: LS3DF 0x1005d520
// FUNCTION: LS3DF11 0x1005a790
LightMap::LightMap() : m_OffsetList(10), m_OrderList(64)
{
    m_pTexture = NULL;
    m_pRects = NULL;
}

// Releases the texture. Where other levels still use it, its rectangles become free room again, filled white; where
// not, the texture leaves the driver's list and its free room the file's list. The offsets are read without a
// reference: the calls are pending inline calls, which keep m_EraseRectList's clear() out of line and give the
// insertion's copies the budget to inline TEXBL_STRUCT's assignment.
// The freed room's fill is behind a debug switch that is off. The switch and its colour are ours, a guess: the
// original's source had that much more than its code shows (the inline decisions in push_back's grow need it), and
// neither PS2's nor Xbox's code shows what it was; H&D's LMFree logs its white fills behind such a switch.
#define LM_DEBUG_FREED 0

// FUNCTION: LS3DF 0x1005d550
// FUNCTION: LS3DF11 0x1005a7c0
LightMap::~LightMap()
{
    if (m_pTexture) {
        if (m_pTexture->Release() <= 0) {
            pI3DDriver->textures.fast_pop(m_pTexture);
            pI3DDriver->m_RecomputeUsedVRAM();
            for (int i = 0; i < GlobalRemainTexBlList.size(); i++) {
                if (GlobalRemainTexBlList[i].texture == m_pTexture) {
                    m_EraseRectList(&GlobalRemainTexBlList[i]);
                    GlobalRemainTexBlList.remove_index(i);
                    break;
                }
            }
        } else {
            int i = GlobalRemainTexBlList.size();
            while (i--) {
                if (GlobalRemainTexBlList[i].texture == m_pTexture)
                    break;
            }
            if (i > -1) {
                TEXBL_STRUCT tb;
                memcpy(&tb, &GlobalRemainTexBlList[i], sizeof(tb));
                GlobalRemainTexBlList.remove_index(i);
                for (int j = 0; j < m_OrderList.size(); j++) {
                    RECT rc;
                    if (m_OffsetList[j].rotated)
                        SetRect(&rc, m_OffsetList[j].x, m_OffsetList[j].y, m_pRects[m_OrderList[j]].tex_sy,
                            m_pRects[m_OrderList[j]].tex_sx);
                    else
                        SetRect(&rc, m_OffsetList[j].x, m_OffsetList[j].y, m_pRects[m_OrderList[j]].tex_sx,
                            m_pRects[m_OrderList[j]].tex_sy);
                    m_AddRectToRectList(&tb, &rc);
                    rc.right += rc.left;
                    rc.bottom += rc.top;
                    if (LM_DEBUG_FREED)
                        m_pTexture->Fill(&rc, 0xffff0000, 0);
                    else
                        m_pTexture->Fill(&rc, 0xffffffff, 0);
                }
                bool inserted = false;
                for (i = 0; i < GlobalRemainTexBlList.size(); i++) {
                    if (GlobalRemainTexBlList[i].free_area >= tb.free_area) {
                        GlobalRemainTexBlList.insert_index(i, tb);
                        inserted = true;
                        break;
                    }
                }
                if (!inserted)
                    GlobalRemainTexBlList.push_back(tb);
            }
        }
    }
}

// Adds a free rectangle (its size in right and bottom), sorted by its area; one less than 3 texels wide or high is lost
// FUNCTION: LS3DF 0x1005da90
// FUNCTION: LS3DF11 0x1005ad00
bool LightMap::m_AddRectToRectList(TEXBL_STRUCT *tb, RECT *rc)
{
    if (rc->right < LM_SINGLE_COLOR_SIZE || rc->bottom < LM_SINGLE_COLOR_SIZE) {
        tb->lost_area += rc->right * rc->bottom;
        return true;
    }
    int area = rc->right * rc->bottom;
    tb->free_area += area;
    if (!tb->first) {
        tb->first = new RECT_STRUCT;
        if (!tb->first)
            return false;
        tb->last = tb->first;
        tb->first->prev = NULL;
        tb->last->next = NULL;
        CopyRect(&tb->last->rc, rc);
        tb->last->area = area;
        return true;
    }
    RECT_STRUCT *r = new RECT_STRUCT;
    if (!r)
        return false;
    CopyRect(&r->rc, rc);
    r->area = area;
    for (RECT_STRUCT *p = tb->first; p; p = p->next) {
        if (p->area >= area) {
            r->prev = p->prev;
            r->next = p;
            if (!p->prev) {
                tb->first = r;
                p->prev = r;
                return true;
            }
            p->prev->next = r;
            p->prev = r;
            return true;
        }
    }
    r->prev = tb->last;
    r->next = NULL;
    tb->last->next = r;
    tb->last = r;
    return true;
}

// Sorts a free rectangle again after it shrank, or drops it
// FUNCTION: LS3DF 0x1005dbb0
// FUNCTION: LS3DF11 0x1005ae20
bool LightMap::m_ReplaceRectFromRectList(TEXBL_STRUCT *tb, RECT_STRUCT *r)
{
    if (r->prev)
        r->prev->next = r->next;
    else
        tb->first = r->next;
    if (r->next)
        r->next->prev = r->prev;
    else
        tb->last = r->prev;
    if (r->rc.right < LM_SINGLE_COLOR_SIZE || r->rc.bottom < LM_SINGLE_COLOR_SIZE) {
        tb->lost_area += r->area;
        delete r;
        return true;
    }
    int area = r->area;
    tb->free_area += area;
    for (RECT_STRUCT *p = tb->first; p; p = p->next) {
        if (p->area >= area) {
            r->prev = p->prev;
            r->next = p;
            if (!p->prev) {
                tb->first = r;
                p->prev = r;
                return true;
            }
            p->prev->next = r;
            p->prev = r;
            return true;
        }
    }
    if (!tb->first) {
        tb->first = r;
        tb->last = r;
        r->prev = NULL;
        tb->last->next = NULL;
    } else {
        r->prev = tb->last;
        r->next = NULL;
        tb->last->next = r;
        tb->last = r;
    }
    return true;
}

// Takes a free rectangle out, all of it used (inlined everywhere on PC)
void LightMap::m_RemoveRectFromRectList(TEXBL_STRUCT *tb, RECT_STRUCT *r)
{
    tb->free_area -= r->area;
    if (r->prev)
        r->prev->next = r->next;
    else
        tb->first = r->next;
    if (r->next)
        r->next->prev = r->prev;
    else
        tb->last = r->prev;
    delete r;
}

// Frees a texture's free rectangles and the offsets of what was packed (inlined everywhere on PC)
void LightMap::m_EraseRectList(TEXBL_STRUCT *tb)
{
    tb->offsets.clear();
    RECT_STRUCT *r = tb->first;
    while (r) {
        RECT_STRUCT *next = r->next;
        tb->free_area -= r->area;
        delete r;
        r = next;
    }
}

// Appends copies of src's free rectangles to dst's
// FUNCTION: LS3DF 0x1005dca0
// FUNCTION: LS3DF11 0x1005af10
bool LightMap::m_DuplicateRectList(TEXBL_STRUCT *src, TEXBL_STRUCT *dst)
{
    for (RECT_STRUCT *r = src->first; r; r = r->next) {
        if (!dst->first) {
            dst->first = new RECT_STRUCT;
            if (!dst->first)
                return false;
            dst->last = dst->first;
            dst->first->prev = NULL;
            dst->last->next = NULL;
        } else {
            dst->last->next = new RECT_STRUCT;
            if (!dst->last->next)
                return false;
            dst->last->next->prev = dst->last;
            dst->last->next->next = NULL;
            dst->last = dst->last->next;
        }
        CopyRect(&dst->last->rc, &r->rc);
        dst->last->area = r->area;
    }
    return true;
}

// Packs a rectangle into the first free rectangle it fits, rotated where that fits better, records where it went in the
// texture's offsets and splits the rest of the free rectangle in two, keeping the larger piece whole. A texture without
// free rectangles yet gets all of itself as one.
// The offsets are initialized in each block ({x, y, rotated}, as PS2's from a template), which gives the second
// push_back's registers; each split subtracts from the new rectangle's bottom in both branches (PS2's order), which VC6
// hoists but which keeps its adds in memory (add dword ptr [nr.top], sx): written once before the if, it loads them.
// FUNCTION: LS3DF 0x1005dd40
// FUNCTION: LS3DF11 0x1005afb0
ADDTEX_RESULT LightMap::m_AddTexture(TEXBL_STRUCT *tb, RECTANGLE_INFO *ri)
{
    int sx = ri->tex_sx;
    int sy = ri->tex_sy;
    if (!tb->first) {
        RECT rc = {0, 0, tb->sx, tb->sy};
        m_AddRectToRectList(tb, &rc);
    }
    int mode = 0;
    RECT_STRUCT *r;
    for (r = tb->first; r; r = r->next) {
        if (r->rc.right >= sx && r->rc.bottom >= sy) {
            if (r->rc.bottom >= sx && r->rc.right == sy)
                mode = LM_FIT_ROTATED;
            else if (r->rc.bottom == sx && r->rc.right >= sy)
                mode = LM_FIT_ROTATED;
            else if (r->rc.bottom >= sx && r->rc.right >= sy)
                mode = LM_FIT_EITHER;
            else
                mode = LM_FIT_AS_IS;
            break;
        }
        if (r->rc.bottom >= sx && r->rc.right >= sy) {
            mode = LM_FIT_ROTATED;
            break;
        }
    }
    if (!mode)
        return LM_ADD_NO_ROOM;
    if (mode != LM_FIT_AS_IS && mode != LM_FIT_EITHER) {
        OFFSET_STRUCT o = {r->rc.left, r->rc.top, true};
        tb->offsets.push_back(o);
        if (r->rc.right == sy && r->rc.bottom == sx) {
            m_RemoveRectFromRectList(tb, r);
            return LM_ADD_OK;
        }
        tb->free_area -= r->area;
        if (r->rc.right == sy) {
            r->rc.top += sx;
            r->rc.bottom -= sx;
            r->area = r->rc.right * r->rc.bottom;
            m_ReplaceRectFromRectList(tb, r);
            return LM_ADD_OK;
        }
        if (r->rc.bottom == sx) {
            r->rc.left += sy;
            r->rc.right -= sy;
            r->area = r->rc.right * r->rc.bottom;
            m_ReplaceRectFromRectList(tb, r);
            return LM_ADD_OK;
        }
        int b1 = (r->rc.bottom - sx) * r->rc.right;
        int b2 = (r->rc.right - sy) * r->rc.bottom;
        int m = max(b1, b2);
        RECT nr = r->rc;
        nr.top += sx;
        r->rc.left += sy;
        if (m == b1) {
            nr.right = sy;
            nr.bottom -= sx;
            r->rc.right -= sy;
        } else {
            nr.bottom -= sx;
            r->rc.bottom = sx;
            r->rc.right -= sy;
        }
        r->area = r->rc.bottom * r->rc.right;
        m_ReplaceRectFromRectList(tb, r);
        m_AddRectToRectList(tb, &nr);
        return LM_ADD_OK;
    } else {
        OFFSET_STRUCT o = {r->rc.left, r->rc.top, false};
        tb->offsets.push_back(o);
        if (r->rc.right == sx && r->rc.bottom == sy) {
            m_RemoveRectFromRectList(tb, r);
            return LM_ADD_OK;
        }
        tb->free_area -= r->area;
        if (r->rc.right == sx) {
            r->rc.top += sy;
            r->rc.bottom -= sy;
            r->area = r->rc.right * r->rc.bottom;
            m_ReplaceRectFromRectList(tb, r);
            return LM_ADD_OK;
        }
        if (r->rc.bottom == sy) {
            r->rc.left += sx;
            r->rc.right -= sx;
            r->area = r->rc.right * r->rc.bottom;
            m_ReplaceRectFromRectList(tb, r);
            return LM_ADD_OK;
        }
        int a1 = (r->rc.right - sx) * r->rc.bottom;
        int a2 = (r->rc.bottom - sy) * r->rc.right;
        int a3 = (r->rc.bottom - sx) * r->rc.right;
        int a4 = (r->rc.right - sy) * r->rc.bottom;
        int m = max(a1, max(a2, max(a3, a4)));
        RECT nr;
        if (mode == LM_FIT_AS_IS || m == a1 || m == a2) {
            nr = r->rc;
            nr.top += sy;
            r->rc.left += sx;
            if (m == a1) {
                nr.right = sx;
                nr.bottom -= sy;
                r->rc.right -= sx;
            } else {
                nr.bottom -= sy;
                r->rc.bottom = sy;
                r->rc.right -= sx;
            }
        } else {
            nr = r->rc;
            nr.top += sx;
            r->rc.left += sy;
            if (m == a3) {
                nr.right = sy;
                nr.bottom -= sx;
                r->rc.right -= sy;
            } else {
                nr.bottom -= sx;
                r->rc.bottom = sx;
                r->rc.right -= sy;
            }
            tb->offsets.pop_back();
            o.rotated = true;
            tb->offsets.push_back(o);
        }
        r->area = r->rc.bottom * r->rc.right;
        m_ReplaceRectFromRectList(tb, r);
        m_AddRectToRectList(tb, &nr);
        return LM_ADD_OK;
    }
}

// Copies 16-bit texels, pitch texels apart (inlined everywhere on PC)
void LightMap::m_FillLineWord(ushort **src, ushort **dst, int num, uint pitch)
{
    for (int i = 0; i < num; i++) {
        **dst = **src;
        *dst += pitch;
        *src += 1;
    }
}

// Copies RGB texels to BGR ones, pitch bytes apart
// FUNCTION: LS3DF 0x1005e330
// FUNCTION: LS3DF11 0x1005b5a0
void LightMap::m_FillLineRGB(uchar **src, uchar **dst, int num, uint pitch)
{
    for (int i = 0; i < num; i++) {
        uchar r = (*src)[0];
        uchar g = (*src)[1];
        uchar b = (*src)[2];
        (*dst)[0] = b;
        (*dst)[1] = g;
        (*dst)[2] = r;
        *dst += pitch;
        *src += 3;
    }
}

// Copies RGB texels into three planes, pitch bytes apart (inlined everywhere on PC)
void LightMap::m_FillLineRGB(uchar **src, uchar **r, uchar **g, uchar **b, int num, uint pitch)
{
    for (int i = 0; i < num; i++) {
        uchar cr = (*src)[0];
        uchar cg = (*src)[1];
        uchar cb = (*src)[2];
        **r = cr;
        **g = cg;
        **b = cb;
        *r += pitch;
        *g += pitch;
        *b += pitch;
        *src += 3;
    }
}

// Scales a rectangle's texels to sx by sy into dst
// FUNCTION: LS3DF 0x1005e3a0
// FUNCTION: LS3DF11 0x1005b610
bool LightMap::m_Resize(RECTANGLE_INFO *ri, int sx, int sy, uchar **dst)
{
    pGlobalIGraph->ResizeImage(ri->sx, ri->sy, ri->sx * 3, ri->data, sx, sy, sx * 3, dst, 3, 1);
    return true;
}

// Packs a lit object level's rectangles into a texture: sorts them by area, the largest first (each marked with u =
// 666 once taken), converts their texels, then takes the first texture with room left that takes all of them, else the
// tightest new texture of 128 to 512 texels a side. Where none does, every rectangle of 4 texels or more is halved and
// it starts again. Then it creates the texture where it is new, counts its memory in mem, copies the texels into it by
// its format, sets each rectangle's u and v, keeps the offsets and puts the texture's free room back into the list,
// sorted. The rectangles' texels are freed but a 3x3 one's color. PS2's textures are 256 texels a side at most, and
// it takes the lit object too (the PC's returns with ret 0x10).
// From the original's code and PS2's: the copy loop reads each rectangle's offset into a local first (the original
// copies x, y and rotated to the stack before the switch), the texture is created in the if block, the candidate's
// members are set in PS2's order (which gives the original's stores), m_AddTexture's results are a switch (PS2 tests
// LM_ADD_NO_ROOM first, the original 0x80000001: VC6 compares by value; 0x80000001, I3DERR_NOFILE's value, is a result
// m_AddTexture returns on neither PC nor PS2), each copy case has one stride for both of its branches, computed
// first in each, from tex_sx, as PS2 does, a failed fit ends its loop through used_size, which VC6 reads as a word
// (size() reads a dword), and the rooms, candidates, offsets and delete loops and the shrink message read used_size
// too (size()'s by-value result takes a register range where the original has a scratch load, and compares from a
// register where it compares with memory). The halving loop keeps a rectangle's index, tests its size through
// ri[index] and takes the reference inside the test: so the original adds the product to ri, where a reference taken
// first adds ri to the product, and indexed at every use the function is too large for insert_index's assignment to
// stay out of line.
// The copy loop reads the texture's format through GetFormat(), the L8 case its size through the getters and the
// end its Direct3D texture through GetDirecXTexture(), and C_list's destructor is clear() (ls3df.h): with
// all of these the out-of-line calls are the original's, the candidates' vector deleting destructor at all six failing
// returns in their scope and their push_back's grow inlined.
// The largest texture's sides are clamped by ifs, not min(): the two clamps' blocks put the zero's register range
// for the function's first half ahead of the copy loop's texture pointer, which gives the 32-bit copy's pitch its
// register. With them the function is a few units too large for insert_index's assignment to stay out of line,
// so single statements in the candidates' loops, the texture's creation and the last two loops have no braces: a
// guess at where the original was shorter.
// FUNCTION: LS3DF 0x1005e3f0
// FUNCTION: LS3DF11 0x1005b660
bool LightMap::m_CreateLM(ushort *indices, RECTANGLE_INFO *ri, int num, uint *mem)
{
    m_OrderList.reset();
    m_Area = 0;
    m_pRects = ri;
    for (;;) {
        int max_area = 0;
        ushort best_index = 0;
        for (ushort i = 0; i < num; i++) {
            ushort index = indices[i];
            int a = ri[index].area;
            if (ri[index].u == 0.0f && a >= max_area) {
                max_area = a;
                best_index = index;
            }
        }
        if (max_area <= 0)
            break;
        ri[best_index].u = 666.0f;
        m_OrderList.push_back(best_index);
    }
    ushort i;
    for (i = 0; i < m_OrderList.size(); i++)
        m_Area += ri[m_OrderList[i]].area;
    for (i = 0; i < m_OrderList.size(); i++) {
        ushort index = m_OrderList[i];
        m_ConvertRGB(ri[index].tex_sx, ri[index].tex_sy, ri[index].data, &ri[index].tex_data);
    }

    // A texture with room left
    TEXBL_STRUCT tb;
    TEXBL_STRUCT *best = NULL;
    for (int j = 0; j < GlobalRemainTexBlList.size(); j++) {
        TEXBL_STRUCT &g = GlobalRemainTexBlList[j];
        if (m_Area > g.free_area)
            continue;
        memcpy(&tb, &g, sizeof(tb));
        tb.first = NULL;
        tb.last = NULL;
        if (!m_DuplicateRectList(&g, &tb))
            return false;
        bool failed = false;
        for (ushort k = 0; k < m_OrderList.used_size; k++) {
            ushort index = m_OrderList[k];
            if (tb.free_area < ri[index].area) {
                m_EraseRectList(&tb);
                failed = true;
                break;
            }
            switch (m_AddTexture(&tb, &ri[index])) {
            case LM_ADD_NO_ROOM:
                m_EraseRectList(&tb);
                k = m_OrderList.used_size;
                failed = true;
                break;
            case 0x80000001:
                m_EraseRectList(&tb);
                return false;
            }
        }
        if (failed)
            continue;
        m_EraseRectList(&GlobalRemainTexBlList[j]);
        GlobalRemainTexBlList.remove_index(j);
        best = &tb;
        break;
    }

    // Else a new one, the tightest that takes them all
    C_list<TEXBL_STRUCT> cands(3);
    int max_sy = m_MaxTextureHeight;
    if (m_MaxTextureHeight >= LM_TEXTURE_SIZE_MAX)
        max_sy = LM_TEXTURE_SIZE_MAX;
    int max_sx = m_MaxTextureWidth;
    if (m_MaxTextureWidth >= LM_TEXTURE_SIZE_MAX)
        max_sx = LM_TEXTURE_SIZE_MAX;
    while (!best) {
        for (int sy = LM_TEXTURE_SIZE_MIN; sy <= max_sy; sy <<= 1)
            for (int sx = LM_TEXTURE_SIZE_MIN; sx <= max_sx; sx <<= 1) {
                if (m_Area > sx * sy)
                    continue;
                TEXBL_STRUCT t;
                t.first = NULL;
                t.last = NULL;
                t.sx = sx;
                t.sy = sy;
                t.free_area = 0;
                t.lost_area = 0;
                t.texture = NULL;
                bool failed = false;
                for (ushort k = 0; k < m_OrderList.used_size; k++) {
                    switch (m_AddTexture(&t, &ri[m_OrderList[k]])) {
                    case LM_ADD_NO_ROOM:
                        m_EraseRectList(&t);
                        k = m_OrderList.used_size;
                        failed = true;
                        break;
                    case 0x80000001:
                        return false;
                    }
                }
                if (!failed)
                    cands.push_back(t);
            }
        for (i = 0; i < cands.size(); i++)
            if (best && cands[i].free_area >= best->free_area)
                m_EraseRectList(&cands[i]);
            else {
                if (best)
                    m_EraseRectList(best);
                best = &cands[i];
            }
        if (!best) {
            dbgPrintf("m_CreateLM() - !! NEVESLO !! => zmensuji %i LM na ctvrtinu.", m_OrderList.used_size);
            int old_area = m_Area;
            for (int k = 0; k < m_OrderList.size(); k++) {
                ushort index = m_OrderList[k];
                uchar *data;
                if (ri[index].tex_sx >= LM_MIN_COMPUTE_SIZE && ri[index].tex_sy >= LM_MIN_COMPUTE_SIZE) {
                    RECTANGLE_INFO &r = ri[index];
                    m_Area -= r.area;
                    ushort sx = max(LM_MIN_COMPUTE_SIZE, r.tex_sx >> 1);
                    ushort sy = max(LM_MIN_COMPUTE_SIZE, r.tex_sy >> 1);
                    data = NULL;
                    m_Resize(&r, sx, sy, &data);
                    r.tex_sx = sx;
                    r.tex_sy = sy;
                    r.area = sx * sy;
                    m_Area += r.area;
                    delete[] (uchar *)r.tex_data;
                    r.tex_data = NULL;
                    m_ConvertRGB(r.tex_sx, r.tex_sy, data, &r.tex_data);
                    delete[] data;
                }
            }
            if (m_Area == old_area) {
                dbgPrintf("LightMap::m_CreateLM() - ERROR!! There are no LMs for RESIZE !!");
                return false;
            }
        }
    }

    // The texture
    if (!best->texture) {
        m_pTexture = pGlobalIGraph->CreateITexture();
        if (!m_pTexture) {
            m_EraseRectList(best);
            return false;
        }
        if (renderState[RS_LMTRUECOLOR] && m_TrueColorTexturePixelFormat) {
            if (m_pTexture->Create(NULL, NULL, ITC_MANAGED_DXT | ITC_EMPTY | ITC_TRUECOLOR,
                    best->sx, best->sy, 0) < 0) {
                m_EraseRectList(best);
                return false;
            }
        } else if (m_pTexture->Create(NULL, NULL, ITC_MANAGED_DXT | ITC_EMPTY | ITC_COLORKEY,
                best->sx, best->sy, 0) < 0) {
            m_EraseRectList(best);
            return false;
        }
    } else {
        m_pTexture = best->texture;
        m_pTexture->m_RefCount++;
    }
    switch (m_pTexture->GetFormat()) {
    case D3DFMT_A8R8G8B8:
    case D3DFMT_X8R8G8B8:
        *mem += m_Area * 4;
        break;
    case D3DFMT_R8G8B8:
    case D3DFMT_L8:
        *mem += m_Area * 3;
        break;
    case D3DFMT_R5G6B5:
    case D3DFMT_X1R5G5B5:
    case D3DFMT_A1R5G5B5:
        *mem += m_Area * 2;
        break;
    }
    if (!best->texture)
        m_pTexture->Fill(NULL, 0xffffffff, 0);
    uint pitch;
    uchar *bits = (uchar *)m_pTexture->Lock(NULL, pitch, 0);
    if (!bits) {
        m_EraseRectList(best);
        return false;
    }
    for (i = 0; i < m_OrderList.size(); i++) {
        RECTANGLE_INFO &r = ri[m_OrderList[i]];
        OFFSET_STRUCT off = best->offsets[i];
        switch (m_pTexture->GetFormat()) {
        case D3DFMT_R5G6B5:
        case D3DFMT_X1R5G5B5:
        case D3DFMT_A1R5G5B5: {
            ushort *src = (ushort *)r.tex_data;
            ushort *d = (ushort *)bits + off.y * (pitch / 2) + off.x;
            int stride;
            if (r.tex_sx == LM_SINGLE_COLOR_SIZE && r.tex_sy == LM_SINGLE_COLOR_SIZE) {
                stride = pitch / 2 - r.tex_sx;
                r.u = (float)off.x / best->sx;
                r.v = (float)off.y / best->sy;
                uint c = (uint)r.data;
                uchar cr = c >> 16;
                uchar cg = c >> 8;
                uchar cb = c;
                ushort col;
                if (m_pTexture->GetFormat() == D3DFMT_R5G6B5)
                    col = (cb >> 3) | (cr >> 3) << 11 | (cg >> 2) << 5;
                else
                    col = (cb >> 3) | (cr >> 3) << 10 | 0x8000 | (cg >> 3) << 5;
                for (int y = 0; y < LM_SINGLE_COLOR_SIZE; y++) {
                    for (int x = 0; x < LM_SINGLE_COLOR_SIZE; x++)
                        *d++ = col;
                    d += stride;
                }
            } else if (off.rotated) {
                r.u = (float)off.x / best->sx + LM_ROTATED_U;
                r.v = (float)off.y / best->sy;
                for (int y = 0; y < r.tex_sy; y++) {
                    ushort *dd = d;
                    m_FillLineWord(&src, &dd, r.tex_sx, pitch / 2);
                    d++;
                }
            } else {
                stride = pitch / 2 - r.tex_sx;
                r.u = (float)off.x / best->sx;
                r.v = (float)off.y / best->sy;
                for (int y = 0; y < r.tex_sy; y++) {
                    m_FillLineWord(&src, &d, r.tex_sx, 1);
                    d += stride;
                }
            }
            break;
        }
        case D3DFMT_A8R8G8B8:
        case D3DFMT_X8R8G8B8: {
            uchar *src = (uchar *)r.tex_data;
            uchar *d = bits + off.y * pitch + off.x * 4;
            int stride;
            if (r.tex_sx == LM_SINGLE_COLOR_SIZE && r.tex_sy == LM_SINGLE_COLOR_SIZE) {
                stride = pitch - r.tex_sx * 4;
                r.u = (float)off.x / best->sx;
                r.v = (float)off.y / best->sy;
                uint c = (uint)r.data;
                uchar cr = c >> 16;
                uchar cg = c >> 8;
                for (int y = 0; y < LM_SINGLE_COLOR_SIZE; y++) {
                    for (int x = 0; x < LM_SINGLE_COLOR_SIZE; x++) {
                        *d++ = (uchar)c;
                        *d++ = cg;
                        *d = cr;
                        d += 2;
                    }
                    d += stride;
                }
            } else if (off.rotated) {
                r.u = (float)off.x / best->sx + LM_ROTATED_U;
                r.v = (float)off.y / best->sy;
                for (int y = 0; y < r.tex_sy; y++) {
                    uchar *dd = d;
                    m_FillLineRGB(&src, &dd, r.tex_sx, pitch);
                    d += 4;
                }
            } else {
                stride = pitch - r.tex_sx * 4;
                r.u = (float)off.x / best->sx;
                r.v = (float)off.y / best->sy;
                for (int y = 0; y < r.tex_sy; y++) {
                    m_FillLineRGB(&src, &d, r.tex_sx, 4);
                    d += stride;
                }
            }
            break;
        }
        case D3DFMT_L8: {
            uchar *src = (uchar *)r.tex_data;
            uchar *d0 = bits + off.y * m_pTexture->GetWidth() + off.x;
            uchar *d1 = d0 + m_pTexture->GetWidth() * m_pTexture->GetHeight();
            uchar *d2 = d0 + m_pTexture->GetWidth() * m_pTexture->GetHeight() * 2;
            int stride;
            if (r.tex_sx == LM_SINGLE_COLOR_SIZE && r.tex_sy == LM_SINGLE_COLOR_SIZE) {
                stride = best->sx - r.tex_sx;
                r.u = (float)off.x / best->sx;
                r.v = (float)off.y / best->sy;
                uint c = (uint)r.data;
                uchar cr = c >> 16;
                uchar cg = c >> 8;
                for (int y = 0; y < LM_SINGLE_COLOR_SIZE; y++) {
                    for (int x = 0; x < LM_SINGLE_COLOR_SIZE; x++) {
                        *d0++ = cr;
                        *d1++ = cg;
                        *d2++ = (uchar)c;
                    }
                    d0 += stride;
                    d1 += stride;
                    d2 += stride;
                }
            } else if (off.rotated) {
                r.u = (float)off.x / best->sx + LM_ROTATED_U;
                r.v = (float)off.y / best->sy;
                for (int y = 0; y < r.tex_sy; y++) {
                    uchar *dd0 = d0;
                    uchar *dd1 = d1;
                    uchar *dd2 = d2;
                    m_FillLineRGB(&src, &dd0, &dd1, &dd2, r.tex_sx, m_pTexture->GetWidth());
                    d0++;
                    d1++;
                    d2++;
                }
            } else {
                r.u = (float)off.x / best->sx;
                r.v = (float)off.y / best->sy;
                stride = best->sx - r.tex_sx;
                for (int y = 0; y < r.tex_sy; y++) {
                    m_FillLineRGB(&src, &d0, &d1, &d2, r.tex_sx, 1);
                    d0 += stride;
                    d1 += stride;
                    d2 += stride;
                }
            }
            break;
        }
        }
    }
    m_pTexture->Unlock();
    if (!best->texture) {
        pI3DDriver->textures.push_back(m_pTexture);
        pI3DDriver->m_RecomputeUsedVRAM();
        best->texture = m_pTexture;
    }
    for (i = 0; i < best->offsets.used_size; i++)
        m_OffsetList.push_back(best->offsets[i]);
    best->offsets.clear();

    // The texture's room left goes back into the list
    bool inserted = false;
    for (i = 0; i < GlobalRemainTexBlList.size(); i++)
        if (GlobalRemainTexBlList[i].free_area >= best->free_area) {
            GlobalRemainTexBlList.insert_index(i, *best);
            inserted = true;
            break;
        }
    if (!inserted)
        GlobalRemainTexBlList.push_back(*best);
    // Larger than a single color's 3x3, so its data and tex_data were allocated
    for (i = 0; i < m_OrderList.used_size; i++)
        if (ri[m_OrderList[i]].area > LM_SINGLE_COLOR_SIZE * LM_SINGLE_COLOR_SIZE) {
            delete[] ri[m_OrderList[i]].data;
            ri[m_OrderList[i]].data = NULL;
            delete[] (uchar *)ri[m_OrderList[i]].tex_data;
            ri[m_OrderList[i]].tex_data = NULL;
        }
    m_pTexture->GetDirecXTexture()->AddDirtyRect(NULL);
    return true;
}
