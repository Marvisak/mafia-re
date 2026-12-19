// Textures (PS2 ITexture.cpp), at 0x10075c10-0x1007b053 in the original (1.1: 0x10072aa0-0x10077eaa). Create loads
// a TGA or BMP image (and an optional alpha image), converts it to the texture's format level by level, compressing
// it to DXT through S3's S3TC library where asked, and saves the result next to the image to load it faster the next
// time. PC only: the texture manager at the end of the file, which loads ITC_MANAGED textures from those saved files
// on a thread of its own into a few pools of default pool textures. The header's zero vector has its $E after Create
// (0x10078170, 1.1 0x10074fe0), as in IGraph.cpp (see tools/autopch.py).
// 1.1 locks every surface with D3DLOCK_NOSYSLOCK too, and its Create has no ITC_ANYSIZE.
#include "IGraph/IGraph.h"
#include "S3TC/s3_intrf.h"
#include "rw_data.h"
#include "I3D/I3d_driver.h"
#include "I3D/frames/I3d_camera.h"

#include <stdio.h>
#include <stdlib.h>

// windows.h's macro for LoadImageA/W
#undef LoadImage

extern I3D_camera *pCurrentCamera;

// IGraph.cpp
extern CRITICAL_SECTION m_TextureManagerCriticalSection;
extern D3DFORMAT m_TrueColorTexturePixelFormat;
extern D3DFORMAT m_DXTTexturePixelFormat;
extern C_list<ITexture *> m_UncachedTextureList;
extern C_list<ITexture *> m_CachedTextureList;
extern D3DFORMAT m_Alpha1TexturePixelFormat;
extern D3DFORMAT m_AlphaTexturePixelFormat;
extern VERTEX_FORMAT m_CurrVertexFormat;
extern uint m_MaxTextureHeight;
extern D3DFORMAT m_TexturePixelFormat;
extern uint m_HardwareCaps;
extern D3DFORMAT m_DXTAlphaTexturePixelFormat;
extern uint m_MaxTextureWidth;
extern IDirect3DDevice8 *m_pD3DDevice8;
extern bool m_SceneBegun;
extern bool m_TextureManagerThreadCanRun;
extern int m_FrameCounter;

// What Preload draws: one point, which makes the driver upload the texture
// GLOBAL: LS3DF 0x100aad38
// GLOBAL: LS3DF11 0x100a7e58
static LS3D_TLVERTEX preload_vertex = {0.0f, 0.0f, 0.0f, 1.0f, 0, 0, 0.0f, 0.0f};

// Draw(int, int)'s quad, a triangle strip; Draw fills in the positions
// GLOBAL: LS3DF 0x100aad58
// GLOBAL: LS3DF11 0x100a7e78
static LS3D_TLVERTEX draw_quad[4] = {
    {0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 1.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 0.0f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 1.0f, 1.0f},
};

// Draw(RECT, ...)'s, whose colors are the arguments
// GLOBAL: LS3DF 0x100aadd8
// GLOBAL: LS3DF11 0x100a7ef8
static LS3D_TLVERTEX draw_quad_colored[4] = {
    {0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 1.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 0.0f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 1.0f, 1.0f},
};

// The texture manager's pools (the name is a guess); a managed texture's file name ends in its pool's number
#define NUM_TEXTURE_POOLS 3

// How much video memory RestoreManagedTextures gives each pool's textures (the thread adds one when all are in use),
// and the size of its textures
// GLOBAL: LS3DF 0x100aae58
// GLOBAL: LS3DF11 0x100a7f78
int m_MaxAllocatedVRAM[NUM_TEXTURE_POOLS] = {0x100000, 0x100000, 0x100000};

// GLOBAL: LS3DF 0x100aae64
// GLOBAL: LS3DF11 0x100a7f84
int m_TextureLevelSize[NUM_TEXTURE_POOLS] = {256, 128, 64};

// The versions of the presaved files (PS2 name for the DXT one)
// GLOBAL: LS3DF 0x1009d8d0
// GLOBAL: LS3DF11 0x1009a8d0
static const short DXTCurrentVersion = 9;

// GLOBAL: LS3DF 0x1009d8d2
// GLOBAL: LS3DF11 0x1009a8d2
static const short TEXCurrentVersion = 1;

// The DXT types of Create and CompressTexture, also the presaved files' extension digit, .DX1 to .DX3 (names guessed)
#define PRESAVED_DXT1 1                 // DXT1
#define PRESAVED_DXT1_ALPHA 2           // DXT1 with 1-bit alpha: the color key
#define PRESAVED_DXT3 3                 // DXT3: the alpha image or the image's own alpha

// The flags of every surface lock: 1.1 locks with D3DLOCK_NOSYSLOCK too
#if ENGINE_VERSION >= 3950
#define LOCK_FLAGS 0
#else
#define LOCK_FLAGS D3DLOCK_NOSYSLOCK
#endif

bool LoadImage(const char *name, uint sx, uint sy, uint flags, void **bits, void **palette, BITMAPINFOHEADER *bmi,
    bool from_memory, FILETIME *time, int handle);
bool CompressTexture(const char *name, int type, IDirect3DSurface8 *src, IDirect3DSurface8 *dst);
bool AddTextureToTextureManager(ITexture *texture, const char *name, uint flags);
bool DeleteTextureFromTextureManager(ITexture *texture);

// The texture size Create makes of an image: half of it with ITC_HALF, scaled down to fit the card's limits, then
// rounded up to powers of two, at least 4 where the card needs that for DXT (HWCAPS_DXT). The minimum is tested once
// per side: one test for both, a ?: or a local compile otherwise.
#define TEXTURE_SIZE(sx, sy)                                                                                         \
    {                                                                                                                \
        float scale_x = 1.0f;                                                                                        \
        if (sx > m_MaxTextureWidth)                                                                                  \
            scale_x = (float)m_MaxTextureWidth / sx;                                                                 \
        float scale_y = 1.0f;                                                                                        \
        if (sy > m_MaxTextureHeight)                                                                                 \
            scale_y = (float)m_MaxTextureHeight / sy;                                                                \
        float scale = min(scale_x, scale_y);                                                                         \
        sx = (ushort)(sx * scale);                                                                                   \
        sy = (ushort)(sy * scale);                                                                                   \
        ushort x, y;                                                                                                 \
        if (m_HardwareCaps & HWCAPS_DXT)                                                                             \
            x = 4;                                                                                                   \
        else                                                                                                         \
            x = 1;                                                                                                   \
        if (m_HardwareCaps & HWCAPS_DXT)                                                                             \
            y = 4;                                                                                                   \
        else                                                                                                         \
            y = 1;                                                                                                   \
        while (sx > x)                                                                                               \
            x <<= 1;                                                                                                 \
        while (sy > y)                                                                                               \
            y <<= 1;                                                                                                 \
        m_Width = x;                                                                                                 \
        m_Height = y;                                                                                                \
    }

// FUNCTION: LS3DF 0x10075c10
// FUNCTION: LS3DF11 0x10072aa0
ITexture::ITexture()
{
    m_UID = 0;
    m_Init = false;
    m_pD3DTexture8 = NULL;
    m_pLockSurface = NULL;
    m_RefCount = 1;
    m_pPixels = NULL;
    m_MemSize = 0;
    m_Flags = 0;
    m_CreateFlags = 0;
    m_pManaged = NULL;
}

// FUNCTION: LS3DF 0x10075c50
// FUNCTION: LS3DF11 0x10072ae0
ITexture::~ITexture()
{
    Close();
}

// FUNCTION: LS3DF 0x10075cd0
// FUNCTION: LS3DF11 0x10072b60
int ITexture::Release()
{
    if (--m_RefCount < 0) {
        dbgPrintf("!! m_RefCount  ITexture this:0x%x", this);
        return 0;
    }
    if (!m_RefCount) {
        delete this;
        return 0;
    }
    return m_RefCount;
}

// Makes this a copy of another texture, with a texture of its own
// FUNCTION: LS3DF 0x10075d10
// FUNCTION: LS3DF11 0x10072ba0
LS3D_RESULT ITexture::Duplicate(ITexture *src)
{
    IDirect3DSurface8 *src_surface, *dst_surface;
    Close();
    if (src && src->m_Init) {
        m_Flags = src->m_Flags;
        m_CreateFlags = src->m_CreateFlags;
        m_FileName = src->m_FileName;
        m_pName = src->m_pName;
        m_AlphaFileName = src->m_AlphaFileName;
        m_pAlphaName = src->m_pAlphaName;
        m_Width = src->m_Width;
        m_Height = src->m_Height;
        m_ColorKey = src->m_ColorKey;
        if (src->m_pPixels) {
            m_pPixels = new uchar[m_Width * m_Height * 4];
            if (!m_pPixels)
                return I3DERR_OUTOFMEM;
            memcpy(m_pPixels, src->m_pPixels, m_Width * m_Height * 4);
        }
        m_Levels = src->m_Levels;
        m_MemSize = src->m_MemSize;
        D3DSURFACE_DESC desc;
        src->m_pD3DTexture8->GetLevelDesc(0, &desc);
        m_pD3DDevice8->CreateTexture(m_Width, m_Height, m_Levels, 0, desc.Format, D3DPOOL_MANAGED, &m_pD3DTexture8);
        for (int i = m_Levels; i--; ) {
            src->m_pD3DTexture8->GetSurfaceLevel(i, &src_surface);
            m_pD3DTexture8->GetSurfaceLevel(i, &dst_surface);
            m_pD3DDevice8->CopyRects(src_surface, NULL, 0, dst_surface, NULL);
            src_surface->Release();
            dst_surface->Release();
        }
        m_UncachedTextureList.push_back(this);
        m_Init = true;
        Preload();
    }
    return I3D_OK;
}

// FUNCTION: LS3DF 0x10075f30
// FUNCTION: LS3DF11 0x10072dc0
LS3D_RESULT ITexture::Reload()
{
    dbgPrintf("ITexture::Reload() - WAS NOT IMPLEMENTED !");
    return I3DERR_UNSUPPORTED;
}

// The 16-bit formats, which have presaved files of their own (m_TryPresaved_555_565)
static inline bool Is16Bit(D3DFORMAT f)
{
    return f == D3DFMT_R5G6B5 || f == D3DFMT_X1R5G5B5 || f == D3DFMT_A1R5G5B5;
}

// Creates the texture from an image file (or one in memory, ITC_FROM_MEMORY), with the alpha from another image if
// given, or an empty one (ITC_EMPTY). sx and sy override the image's size, levels the number of mipmap levels.
// SrcBMPPitchAdder is unsigned, and the 16-bit case halves it after taking its source pointer: the original stores it
// back there (dead).
// The formats are tested before they are assigned, the TrueColor one in an if/else: an assignment in a condition
// stores format in each branch, where the original keeps it in esi and the zero of dxt and dxt_format in ecx (cmp esi,
// ecx).
// Is16Bit at both tests, the color key's palette entry through e, the header through bmih and the final size read
// through the getters (CreateTexture and the resize) are one set of several equal ones that give the mipmap
// filter's strength-reduced pointers the original's temporary numbers, and so its base and index orders (a
// guess among them).
// The 8-bit alpha loop reads its pixel into c and indexes the palette with it, as the 8-bit conversion does: C2
// folds c's load into its use and frees its live range, and the reloads at the mipmap filter's y loop end come
// in the order of the ids the allocator hands out after that. They also need the y loop's counter numbered
// behind level: the conversion cases' row counters declared in their fors (as the alpha loops' are), the pitch
// from level_sx and the first level buffer's size from the members give that in both engines, one set of
// several equal ones (a guess among them).
// FUNCTION: LS3DF 0x10075f50
// FUNCTION: LS3DF11 0x10072de0
LS3D_RESULT ITexture::Create(const char *name, const char *alpha_name, uint flags, ushort sx, ushort sy,
    ushort levels)
{
    // PS2 names: the PS2 build has these as globals
    void *pSrcBMPPtr = NULL;
    uchar *pSrcBMPPal = NULL;
    uint SrcBMPPitchAdder = 0;
    void *pSrcOptBMPPtr = NULL;
    uchar *pSrcOptBMPPal = NULL;
    int SrcOptBMPPitchAdder = 0;
    FILETIME SrcOptBMPLastWriteTime;
    SrcOptBMPLastWriteTime.dwHighDateTime = 0;
    SrcOptBMPLastWriteTime.dwLowDateTime = 0;
    uchar *pOptBMPPtr = NULL;
    uchar TempBPP = 0;
    BITMAPINFOHEADER SrcBMPInfo, SrcOptBMPInfo;
    FILETIME SrcBMPLastWriteTime;

    Close();
    m_Flags = flags;
    m_CreateFlags = flags;
    if (flags & ITC_MANAGED) {
        m_FileName = name;
        // The name after the last backslash. Without one cp is left at the end, an empty name (CreateITexture's names
        // always have a directory; PS2 takes the whole name). A NULL start with cp + 1 stored compiles otherwise.
        int len = m_FileName.Size();
        const char *cp = &m_FileName[0], *slash = (const char *)-1;
        for (; len; len--, cp++) {
            if (*cp == '\\')
                slash = cp;
        }
        m_pName = slash + 1 ? slash + 1 : cp;
        if (AddTextureToTextureManager(this, name, m_Flags)) {
            m_Init = true;
#if ENGINE_VERSION >= 3950
            m_CachedTextureList.push_back(this);
#else
            m_UncachedTextureList.push_back(this);
#endif
            return I3D_OK;
        }
        return I3DERR_GENERIC;
    }

    if (flags & ITC_FROM_MEMORY) {
        m_Flags = flags | ITC_UNCACHED;
        if (!name)
            return I3DERR_INVALIDPARAMS;
        BITMAPINFOHEADER *bmih = (BITMAPINFOHEADER *)name;
        if (sx > 0)
            m_Width = sx;
        else
            m_Width = (ushort)bmih->biWidth;
        if (sy > 0)
            m_Height = sy;
        else
            m_Height = (ushort)bmih->biHeight;
        ushort w = m_Width, h = m_Height;
        if (m_Flags & ITC_HALF) {
            w >>= 1;
            h >>= 1;
        }
        TEXTURE_SIZE(w, h);
        if (!LoadImage(name, 0, 0, m_Flags, &pSrcBMPPtr, (void **)&pSrcBMPPal, &SrcBMPInfo, true, NULL,
                DTA_INVALID_HANDLE))
            return I3DERR_FILECORRUPTED;
        SrcBMPPitchAdder = SrcBMPInfo.biBitCount / 8 * SrcBMPInfo.biWidth + SrcBMPInfo.biXPelsPerMeter;
    } else if (name) {
        m_Flags = flags & ~ITC_EMPTY;
        m_FileName = name;
        int handle = DTA_INVALID_HANDLE;
        LS3D_RESULT result = pGlobalIGraph->GetImageInfo(name, m_Width, m_Height, TempBPP, 0, &handle);
        if (result < 0)
            return result;
        int len = m_FileName.Size();
        const char *cp = &m_FileName[0], *slash = (const char *)-1;
        for (; len; len--, cp++) {
            if (*cp == '\\')
                slash = cp;
        }
        m_pName = slash + 1 ? slash + 1 : cp;
        if (m_Flags & ITC_ALPHA) {
            if (TempBPP == 8 || TempBPP == 24)
                m_Flags &= ~ITC_ALPHA;
            if (TempBPP == 16)
                m_Flags |= ITC_COLORKEY;
        }
        if (sx > 0)
            m_Width = sx;
        if (sy > 0)
            m_Height = sy;
#if ENGINE_VERSION >= 3950
        if (!(m_Flags & ITC_ANYSIZE)) {
#else
        {
#endif
            ushort w = m_Width, h = m_Height;
            if (m_Flags & ITC_HALF) {
                w >>= 1;
                h >>= 1;
            }
            TEXTURE_SIZE(w, h);
        }
        if (!LoadImage(name, 0, 0, m_Flags, &pSrcBMPPtr, (void **)&pSrcBMPPal, &SrcBMPInfo, false,
                &SrcBMPLastWriteTime, handle))
            return I3DERR_FILECORRUPTED;
        SrcBMPPitchAdder = SrcBMPInfo.biBitCount / 8 * SrcBMPInfo.biWidth + SrcBMPInfo.biXPelsPerMeter;
    } else {
        if (!(flags & ITC_EMPTY)) {
            dbgPrintf("ITexture::Create() - Warning! Neither Texture nor Alpha was specified, but ITC_EMPTY wasn't "
                "used!");
            m_Flags |= ITC_EMPTY;
        }
        m_Width = sx;
        m_Height = sy;
        ushort w = sx, h = sy;
        if (m_Flags & ITC_HALF) {
            w >>= 1;
            h >>= 1;
        }
#if ENGINE_VERSION >= 3950
        if (!(m_Flags & ITC_ANYSIZE))
#endif
            TEXTURE_SIZE(w, h);
    }

    if (alpha_name && *alpha_name && !(m_Flags & ITC_USE_ALPHA)) {
        dbgPrintf("ITexture::Create() - Warning! AlphaName was specified, but ITC_USE_ALPHA wasn't! (%s, %s)", name,
            alpha_name);
        m_Flags |= ITC_USE_ALPHA;
    }
    if (m_Flags & ITC_USE_ALPHA) {
        if (alpha_name) {
            m_AlphaFileName = alpha_name;
            if (!LoadImage(alpha_name, SrcBMPInfo.biWidth, SrcBMPInfo.biHeight, m_Flags, &pSrcOptBMPPtr,
                    (void **)&pSrcOptBMPPal, &SrcOptBMPInfo, false, &SrcOptBMPLastWriteTime,
                    DTA_INVALID_HANDLE)) {
                delete[] pSrcBMPPal;
                delete[] pSrcBMPPtr;
                return I3DERR_NOFILE1;
            }
            int len = m_AlphaFileName.Size();
            const char *cp = &m_AlphaFileName[0], *slash = (const char *)-1;
            for (; len; len--, cp++) {
                if (*cp == '\\')
                    slash = cp;
            }
            m_pAlphaName = slash + 1 ? slash + 1 : cp;
            pOptBMPPtr = new uchar[SrcOptBMPInfo.biXPelsPerMeter * SrcOptBMPInfo.biHeight];
            if (!pOptBMPPtr) {
                delete[] pSrcBMPPtr;
                delete[] pSrcOptBMPPtr;
                delete[] pSrcBMPPal;
                delete[] pSrcOptBMPPal;
                return I3DERR_OUTOFMEM;
            }
            // The alpha is the image's brightness
            switch (SrcOptBMPInfo.biBitCount / 8) {
            case 3: {
                uchar *src = (uchar *)pSrcOptBMPPtr, *dst = pOptBMPPtr;
                for (int i = SrcOptBMPInfo.biHeight - 1; i >= 0; i--) {
                    for (int j = 0; j < SrcOptBMPInfo.biWidth; j++) {
                        *dst++ = (src[2] * 77 + src[1] * 154 + src[0] * 25) >> 8;
                        src += 3;
                    }
                }
                break;
            }
            case 1: {
                uchar *src = (uchar *)pSrcOptBMPPtr, *dst = pOptBMPPtr;
                for (int i = SrcOptBMPInfo.biHeight - 1; i >= 0; i--) {
                    for (int j = 0; j < SrcOptBMPInfo.biWidth; j++) {
                        uchar c = *src;
                        *dst++ = (pSrcOptBMPPal[c * 4 + 2] * 77 + pSrcOptBMPPal[c * 4 + 1] * 154 +
                            pSrcOptBMPPal[c * 4] * 25) >> 8;
                        src++;
                    }
                }
                break;
            }
            default:
                dbgPrintf("IImage::Create() - Unsuppoted ALPHA source file %i bit [ %i(%i), %i ] format. Only 8,24 bit "
                    "are supported ! : %s", SrcBMPInfo.biBitCount, SrcBMPInfo.biWidth,
                    SrcBMPInfo.biWidth * SrcBMPInfo.biBitCount / 8, SrcBMPInfo.biHeight, alpha_name);
                delete[] pSrcBMPPtr;
                delete[] pSrcOptBMPPtr;
                delete[] pSrcBMPPal;
                delete[] pSrcOptBMPPal;
                return I3DERR_BADTEXTUREFORMAT;
            }
            SrcOptBMPInfo.biXPelsPerMeter = SrcOptBMPInfo.biWidth;
            SrcOptBMPInfo.biBitCount = 8;
            SrcOptBMPPitchAdder = SrcOptBMPInfo.biWidth * 2;
            delete[] pSrcOptBMPPtr;
            pSrcOptBMPPtr = NULL;
            delete[] pSrcOptBMPPal;
            pSrcOptBMPPal = NULL;
        } else if (!(m_Flags & ITC_EMPTY)) {
            m_Flags &= ~ITC_USE_ALPHA;
            dbgPrintf("ITexture::Create() - Warning! ITC_USE_ALPHA specified, but ( AlphaName == NULL ) !!  %s", name);
        }
    }

    // The format, and the uncompressed one a DXT texture is converted to first
    D3DFORMAT format;
    D3DFORMAT dxt_format = D3DFMT_UNKNOWN;
    ushort dxt = 0;
    if ((m_Flags & ITC_TRUECOLOR) && m_TrueColorTexturePixelFormat != D3DFMT_UNKNOWN)
        format = m_TrueColorTexturePixelFormat;
    else {
        m_Flags &= ~ITC_TRUECOLOR;
        if ((m_Flags & (ITC_ALPHA | ITC_USE_ALPHA)) && !(m_Flags & ITC_COLORKEY)) {
            if (m_Flags & ITC_DXT && m_DXTAlphaTexturePixelFormat) {
                format = m_DXTAlphaTexturePixelFormat;
                dxt = PRESAVED_DXT3;
                dxt_format = m_AlphaTexturePixelFormat;
            } else
                format = m_AlphaTexturePixelFormat;
        } else if (m_Flags & ITC_COLORKEY) {
            if (!(m_Flags & ITC_MIPMAP)) {
                if (m_Flags & ITC_DXT && m_DXTTexturePixelFormat) {
                    format = m_DXTTexturePixelFormat;
                    dxt = PRESAVED_DXT1_ALPHA;
                    dxt_format = m_Alpha1TexturePixelFormat;
                } else
                    format = m_Alpha1TexturePixelFormat;
            } else {
                if (m_Flags & ITC_DXT && m_DXTAlphaTexturePixelFormat) {
                    format = m_DXTAlphaTexturePixelFormat;
                    dxt = PRESAVED_DXT3;
                    dxt_format = m_AlphaTexturePixelFormat;
                } else
                    format = m_AlphaTexturePixelFormat;
            }
        } else {
            if (m_Flags & ITC_DXT && m_DXTTexturePixelFormat) {
                format = m_DXTTexturePixelFormat;
                dxt = PRESAVED_DXT1;
                dxt_format = m_Alpha1TexturePixelFormat;
            } else
                format = m_TexturePixelFormat;
        }
    }
    m_Format = format;
    ushort num_levels = !(m_Flags & ITC_MIPMAP) ? 1 : levels;
    m_pD3DDevice8->CreateTexture(GetWidth(), GetHeight(), num_levels, 0, format, D3DPOOL_MANAGED, &m_pD3DTexture8);
    m_Levels = (ushort)m_pD3DTexture8->GetLevelCount();

    if (!(m_Flags & (ITC_EMPTY | ITC_KEEP_PIXELS | ITC_FROM_MEMORY))) {
        bool presaved = false;
        if (dxt == PRESAVED_DXT1)
            presaved = m_TryPresavedDXT(name, NULL, PRESAVED_DXT1, &SrcBMPLastWriteTime, NULL);
        else if (dxt > PRESAVED_DXT1)
            presaved = m_TryPresavedDXT(name, m_pAlphaName, dxt, &SrcBMPLastWriteTime, &SrcOptBMPLastWriteTime);
        else if (Is16Bit(m_Format))
            presaved = m_TryPresaved_555_565(name, &SrcBMPLastWriteTime);
        if (presaved) {
            m_Init = true;
            if (!(m_Flags & ITC_UNCACHED))
                m_CachedTextureList.push_back(this);
            else
                m_UncachedTextureList.push_back(this);
            delete[] pSrcBMPPtr;
            delete[] pSrcBMPPal;
            Preload();
            return I3D_OK;
        }
    }

    if (!(m_Flags & ITC_EMPTY)) {
        m_pPixels = new uchar[SrcBMPInfo.biWidth * SrcBMPInfo.biHeight * 4];
        if (!m_pPixels) {
            delete[] pSrcBMPPtr;
            delete[] pSrcBMPPal;
            return I3DERR_OUTOFMEM;
        }
        // To ARGB bytes, the rows from the top: the image's start bottom-up
        m_ColorKey = 0;
        switch (SrcBMPInfo.biBitCount) {
        case 8: {
            // The color key is palette entry 0's color in the texture's format
            const uchar *e = pSrcBMPPal;
            switch (format) {
            case D3DFMT_R5G6B5:
                m_ColorKey = e[0] >> 3 | e[2] >> 3 << 11 | e[1] >> 2 << 5;
                break;
            case D3DFMT_A8R8G8B8:
                m_ColorKey = e[0] | e[2] << 16 | e[1] << 8;
                break;
            case D3DFMT_A4R4G4B4:
            case D3DFMT_DXT3:
                m_ColorKey = e[0] >> 4 | e[2] >> 4 << 8 | e[1] >> 4 << 4;
                break;
            case D3DFMT_X1R5G5B5:
            case D3DFMT_A1R5G5B5:
            case D3DFMT_DXT1:
                m_ColorKey = e[0] >> 3 | e[2] >> 3 << 10 | e[1] >> 3 << 5;
                break;
            }
            uchar *opt = NULL;
            if (pOptBMPPtr)
                opt = pOptBMPPtr + (SrcOptBMPInfo.biHeight - 1) * SrcOptBMPInfo.biWidth;
            uchar *src = (uchar *)pSrcBMPPtr + (SrcBMPInfo.biHeight - 1) * SrcBMPInfo.biXPelsPerMeter;
            uchar *dst = m_pPixels;
            for (int i = SrcBMPInfo.biHeight - 1; i >= 0; i--) {
                for (int j = 0; j < SrcBMPInfo.biWidth; j++) {
                    uchar c = *src;
                    if (opt)
                        *dst = *opt++;
                    else if (m_Flags & ITC_COLORKEY) {
                        uint color;
                        switch (format) {
                        case D3DFMT_R5G6B5:
                            color = pSrcBMPPal[c * 4] >> 3 | pSrcBMPPal[c * 4 + 2] >> 3 << 11 |
                                pSrcBMPPal[c * 4 + 1] >> 2 << 5;
                            break;
                        case D3DFMT_A8R8G8B8:
                            color = pSrcBMPPal[c * 4] | pSrcBMPPal[c * 4 + 2] << 16 | pSrcBMPPal[c * 4 + 1] << 8;
                            break;
                        case D3DFMT_A4R4G4B4:
                        case D3DFMT_DXT3:
                            color = pSrcBMPPal[c * 4] >> 4 | pSrcBMPPal[c * 4 + 2] >> 4 << 8 |
                                pSrcBMPPal[c * 4 + 1] >> 4 << 4;
                            break;
                        case D3DFMT_X1R5G5B5:
                        case D3DFMT_A1R5G5B5:
                        case D3DFMT_DXT1:
                            color = pSrcBMPPal[c * 4] >> 3 | pSrcBMPPal[c * 4 + 2] >> 3 << 10 |
                                pSrcBMPPal[c * 4 + 1] >> 3 << 5;
                            break;
                        }
                        *dst = color == m_ColorKey ? 0 : 0xff;
                    } else
                        *dst = 0xff;
                    dst++;
                    *dst++ = pSrcBMPPal[c * 4 + 2];
                    *dst++ = pSrcBMPPal[c * 4 + 1];
                    *dst++ = pSrcBMPPal[c * 4];
                    src++;
                }
                src -= SrcBMPPitchAdder;
                opt -= SrcOptBMPPitchAdder;
            }
            break;
        }
        case 16: {
            // X1R5G5B5
            uchar *opt = NULL;
            if (pOptBMPPtr)
                opt = pOptBMPPtr + (SrcOptBMPInfo.biHeight - 1) * SrcOptBMPInfo.biXPelsPerMeter;
            ushort *src = (ushort *)((uchar *)pSrcBMPPtr + (SrcBMPInfo.biHeight - 1) * SrcBMPInfo.biXPelsPerMeter);
            SrcBMPPitchAdder >>= 1;
            uchar *dst = m_pPixels;
            for (int i = SrcBMPInfo.biHeight - 1; i >= 0; i--) {
                for (int j = 0; j < SrcBMPInfo.biWidth; j++) {
                    ushort c = *src;
                    uchar r = (c & 0x7c00) >> 7, g = (c & 0x3e0) >> 2, b = *src << 3;
                    if (m_Flags & ITC_ALPHA)
                        *dst = c & 0x8000 ? 0xff : 0;
                    else if (opt)
                        *dst = *opt++;
                    else if ((m_Flags & ITC_COLORKEY) && c == m_ColorKey)
                        *dst = 0;
                    else
                        *dst = 0xff;
                    dst++;
                    *dst++ = r;
                    *dst++ = g;
                    *dst++ = b;
                    src++;
                }
                src -= SrcBMPPitchAdder;
                opt -= SrcOptBMPPitchAdder;
            }
            break;
        }
        case 24: {
            uchar *opt = NULL;
            if (pOptBMPPtr)
                opt = pOptBMPPtr + (SrcOptBMPInfo.biHeight - 1) * SrcOptBMPInfo.biXPelsPerMeter;
            uchar *src = (uchar *)pSrcBMPPtr + (SrcBMPInfo.biHeight - 1) * SrcBMPInfo.biXPelsPerMeter;
            uchar *dst = m_pPixels;
            for (int i = SrcBMPInfo.biHeight - 1; i >= 0; i--) {
                for (int j = 0; j < SrcBMPInfo.biWidth; j++) {
                    uchar r = src[2], g = src[1], b = src[0];
                    if (opt)
                        *dst = *opt++;
                    else if ((m_Flags & ITC_COLORKEY) && b == m_ColorKey)
                        *dst = 0;
                    else
                        *dst = 0xff;
                    dst++;
                    *dst++ = r;
                    *dst++ = g;
                    *dst++ = b;
                    src += 3;
                }
                src -= SrcBMPPitchAdder;
                opt -= SrcOptBMPPitchAdder;
            }
            break;
        }
        case 32: {
            uchar *opt = NULL;
            if (pOptBMPPtr)
                opt = pOptBMPPtr + (SrcOptBMPInfo.biHeight - 1) * SrcOptBMPInfo.biXPelsPerMeter;
            uchar *src = (uchar *)pSrcBMPPtr + (SrcBMPInfo.biHeight - 1) * SrcBMPInfo.biXPelsPerMeter;
            uchar *dst = m_pPixels;
            for (int i = SrcBMPInfo.biHeight - 1; i >= 0; i--) {
                for (int j = 0; j < SrcBMPInfo.biWidth; j++) {
                    uchar r = src[2], g = src[1], b = src[0];
                    if (m_Flags & ITC_ALPHA)
                        *dst = src[3];
                    else if (opt)
                        *dst = *opt++;
                    else if ((m_Flags & ITC_COLORKEY) && b == m_ColorKey)
                        *dst = 0;
                    else
                        *dst = 0xff;
                    dst++;
                    *dst++ = r;
                    *dst++ = g;
                    *dst++ = b;
                    src += 4;
                }
                src -= SrcBMPPitchAdder;
                opt -= SrcOptBMPPitchAdder;
            }
            break;
        }
        default:
            dbgPrintf("IImage::Create() - Unsuppoted source file %i bit [ %i(%i), %i ] format. Only 8,16,24,32 bit are "
                "supported ! : %s", SrcBMPInfo.biBitCount, SrcBMPInfo.biWidth,
                SrcBMPInfo.biWidth * SrcBMPInfo.biBitCount / 8, SrcBMPInfo.biHeight, name);
            delete[] pSrcBMPPtr;
            delete[] pSrcBMPPal;
            delete[] pOptBMPPtr;
            return I3DERR_BADTEXTUREFORMAT;
        }
        delete[] pSrcBMPPtr;
        delete[] pSrcBMPPal;
        delete[] pOptBMPPtr;
    }

    if (!(m_Flags & ITC_EMPTY)) {
        if (GetWidth() != SrcBMPInfo.biWidth || GetHeight() != SrcBMPInfo.biHeight) {
            uchar *resized = NULL;
            pGlobalIGraph->ResizeImage(SrcBMPInfo.biWidth, SrcBMPInfo.biHeight, SrcBMPInfo.biWidth * 4, m_pPixels,
                GetWidth(), GetHeight(), GetWidth() * 4, &resized, 4, 1);
            delete[] m_pPixels;
            m_pPixels = resized;
        }
    }

    if (!(m_Flags & ITC_FROM_MEMORY) && dxt >= PRESAVED_DXT1) {
        if (m_TryPresavedDXT(name, m_pAlphaName, dxt, &SrcBMPLastWriteTime, &SrcOptBMPLastWriteTime)) {
            m_Init = true;
            if (!(m_Flags & ITC_UNCACHED))
                m_CachedTextureList.push_back(this);
            else
                m_UncachedTextureList.push_back(this);
            Preload();
            return I3D_OK;
        }
    }

    // The levels: the first from the image, each further one a quarter of the one before, filtered from it
    uint level_sy = m_Height, level_sx = m_Width;
    uint pitch = level_sx * 4;
    uchar *level_src = NULL, *level_dst = NULL;
    if (!(m_Flags & ITC_EMPTY) && m_Levels > 1) {
        level_src = new uchar[m_Width * m_Height * 4];
        if (!level_src)
            return I3DERR_GENERIC;
        memcpy(level_src, m_pPixels, m_Width * m_Height * 4);
        level_dst = new uchar[m_Width * m_Height * 2];
        if (!level_dst) {
            delete[] level_src;
            return I3DERR_OUTOFMEM;
        }
    }
    IDirect3DTexture8 *dxt_texture = NULL;
    if (!(m_Flags & ITC_EMPTY) && dxt_format != D3DFMT_UNKNOWN) {
        if (FAILED(m_pD3DDevice8->CreateTexture(m_Width, m_Height, num_levels, 0, dxt_format, D3DPOOL_MANAGED,
                &dxt_texture))) {
            delete[] level_src;
            delete[] level_dst;
            return I3DERR_GENERIC;
        }
    }
    for (int level = 0; level < m_Levels; level++) {
        IDirect3DSurface8 *surface;
        if (FAILED(m_pD3DTexture8->GetSurfaceLevel(level, &surface))) {
            if (dxt_texture)
                dxt_texture->Release();
            delete[] level_src;
            delete[] level_dst;
            return I3DERR_GENERIC;
        }
        D3DSURFACE_DESC desc;
        if (FAILED(surface->GetDesc(&desc))) {
            surface->Release();
            if (dxt_texture)
                dxt_texture->Release();
            delete[] level_src;
            delete[] level_dst;
            return I3DERR_GENERIC;
        }
        m_MemSize += desc.Size;
        if (!(m_Flags & ITC_EMPTY)) {
            bool ok;
            if (!level) {
                if (dxt_texture) {
                    IDirect3DSurface8 *dxt_surface;
                    if (FAILED(dxt_texture->GetSurfaceLevel(level, &dxt_surface))) {
                        surface->Release();
                        dxt_texture->Release();
                        delete[] level_src;
                        delete[] level_dst;
                        return I3DERR_GENERIC;
                    }
                    ok = m_Convert(m_pPixels, dxt_surface, m_Width, m_Height, 0);
                    CompressTexture(m_FileName, dxt, dxt_surface, surface);
                    dxt_surface->Release();
                } else
                    ok = m_Convert(m_pPixels, surface, m_Width, m_Height, dxt);
            } else {
                // Each pixel of the smaller level from four: 3/8 of the two on one diagonal, 1/8 of the others
                // (dx and dy count the smaller level's pixels and rows)
                uint half_pitch = pitch >> 1;
                int dx = 0, dy = 0;
                for (int y = 0; y < (int)level_sy - 1; y += 2) {
                    for (int x = 0; x < (int)level_sx - 1; x += 2) {
                        // All sixteen bytes are read before the stores, as 16-bit values, down the left column and then
                        // the right; one index serves each pixel in turn and then the destination
                        int i = y * pitch + x * 4;
                        ushort c00_0 = level_src[i], c00_1 = level_src[i + 1], c00_2 = level_src[i + 2],
                            c00_3 = level_src[i + 3];
                        i = (y + 1) * pitch + x * 4;
                        ushort c10_0 = level_src[i], c10_1 = level_src[i + 1], c10_2 = level_src[i + 2],
                            c10_3 = level_src[i + 3];
                        i = y * pitch + (x + 1) * 4;
                        ushort c01_0 = level_src[i], c01_1 = level_src[i + 1], c01_2 = level_src[i + 2],
                            c01_3 = level_src[i + 3];
                        i = (y + 1) * pitch + (x + 1) * 4;
                        ushort c11_0 = level_src[i], c11_1 = level_src[i + 1], c11_2 = level_src[i + 2],
                            c11_3 = level_src[i + 3];
                        i = dy * half_pitch + dx * 4;
                        level_dst[i] = (c11_0 >> 3) + (c00_0 >> 3) + (c10_0 * 3 >> 3) + (c01_0 * 3 >> 3);
                        level_dst[i + 1] = (c11_1 >> 3) + (c00_1 >> 3) + (c10_1 * 3 >> 3) + (c01_1 * 3 >> 3);
                        level_dst[i + 2] = (c11_2 >> 3) + (c00_2 >> 3) + (c10_2 * 3 >> 3) + (c01_2 * 3 >> 3);
                        level_dst[i + 3] = (c11_3 >> 3) + (c00_3 >> 3) + (c10_3 * 3 >> 3) + (c01_3 * 3 >> 3);
                        dx++;
                    }
                    dy++;
                    dx = 0;
                }
                level_sx >>= 1;
                level_sy >>= 1;
                if (!level_sx)
                    level_sx = 1;
                if (!level_sy)
                    level_sy = 1;
                pitch >>= 1;
                if (dxt_texture) {
                    IDirect3DSurface8 *dxt_surface;
                    if (FAILED(dxt_texture->GetSurfaceLevel(level, &dxt_surface))) {
                        surface->Release();
                        dxt_texture->Release();
                        delete[] level_src;
                        delete[] level_dst;
                        return I3DERR_GENERIC;
                    }
                    ok = m_Convert(level_dst, dxt_surface, level_sx, level_sy, 0);
                    CompressTexture(m_FileName, dxt, dxt_surface, surface);
                    dxt_surface->Release();
                } else
                    ok = m_Convert(level_dst, surface, level_sx, level_sy, dxt);
                uchar *swap = level_dst;
                level_dst = level_src;
                level_src = swap;
            }
            if (!ok) {
                if (dxt_texture)
                    dxt_texture->Release();
                delete[] level_src;
                delete[] level_dst;
                return I3DERR_GENERIC;
            }
        }
        surface->Release();
    }

    if (m_Flags & ITC_EMPTY) {
        if (m_Flags & ITC_FILL)
            Fill(NULL, 0, 0);
        m_UncachedTextureList.push_back(this);
        m_Init = true;
        return I3D_OK;
    }
    if (!(m_Flags & ITC_KEEP_PIXELS)) {
        delete[] m_pPixels;
        m_pPixels = NULL;
    }
    if (dxt_texture)
        dxt_texture->Release();
    delete[] level_src;
    delete[] level_dst;
    if (!(m_Flags & ITC_UNCACHED))
        m_CachedTextureList.push_back(this);
    else
        m_UncachedTextureList.push_back(this);
    m_Init = true;
    Preload();

    // Saves the levels for m_TryPresavedDXT and m_TryPresaved_555_565 (PS2 saves only the DXT ones)
    if (!(m_Flags & ITC_FROM_MEMORY) && dxt > 0) {
        char file[256];
        memset(file, 0, 255);
        int len = strlen(name) - 4;
        strncpy(file, name, len);
        if (m_pAlphaName && dxt == PRESAVED_DXT3) {
            strcat(file, "_");
            int alpha_len = strlen(m_pAlphaName) - 4;
            len += alpha_len + 1;
            strncat(file, m_pAlphaName, alpha_len);
        }
        char num[20];
        itoa(m_Levels, num, 10);
        file[len] = '_';
        strcat(file, num);
        if (m_Flags & ITC_HALF)
            strcat(file, "L");
        strcat(file, ".");
        len = strlen(file);
        file[len] = 'D';
        file[len + 1] = 'X';
        file[len + 2] = '0' + dxt;
        file[len + 3] = 0;
        int handle = dtaOpenWrite(file, DTA_CREATE_FILE);
        if (handle == DTA_INVALID_HANDLE) {
            dbgPrintf("ITexture::Create() - Can't create %s !!!", file);
            return I3D_OK;
        }
        // The header: "DXT" and its 0, the version, the size, the image's time and for DXT3 the alpha image's. The
        // literal spells the 0, as PS2's 5-byte one does (8 bytes in the original's .data with the padding)
        // STRING: LS3DF 0x100aaef4
        // STRING: LS3DF11 0x100a8014
        dtaWrite(handle, "DXT\0", 4);
        dtaWrite(handle, &DXTCurrentVersion, sizeof(DXTCurrentVersion));
        struct {
            int sx, sy;
        } size;
        size.sx = m_Width;
        size.sy = m_Height;
        dtaWrite(handle, &size, sizeof(size));
        dtaWrite(handle, &SrcBMPLastWriteTime, sizeof(SrcBMPLastWriteTime));
        if (format == D3DFMT_DXT3)
            dtaWrite(handle, &SrcOptBMPLastWriteTime, sizeof(SrcOptBMPLastWriteTime));
        for (int i = 0; i < m_Levels; i++) {
            IDirect3DSurface8 *surface;
            if (FAILED(m_pD3DTexture8->GetSurfaceLevel(i, &surface))) {
                dtaClose(handle);
                dbgPrintf("ITexture::Create() - Can't create %s !!!", file);
                return I3D_OK;
            }
            D3DSURFACE_DESC desc;
            if (FAILED(surface->GetDesc(&desc))) {
                dtaClose(handle);
                dbgPrintf("ITexture::Create() - Can't create %s !!!", file);
                return I3D_OK;
            }
            D3DLOCKED_RECT lr;
            if (FAILED(surface->LockRect(&lr, NULL, LOCK_FLAGS))) {
                dtaClose(handle);
                dbgPrintf("ITexture::Create() - Can't create %s !!!", file);
                return I3D_OK;
            }
            dtaWrite(handle, lr.pBits, desc.Size);
            surface->UnlockRect();
            surface->Release();
        }
        dtaClose(handle);
    }
    if (!(m_Flags & ITC_FROM_MEMORY) && Is16Bit(m_Format)) {
        char file[256];
        memset(file, 0, 255);
        int len = strlen(name) - 4;
        strncpy(file, name, len);
        char num[20];
        itoa(m_Levels, num, 10);
        file[len] = '_';
        strcat(file, num);
        if (m_Flags & ITC_HALF)
            strcat(file, "L");
        strcat(file, ".");
        len = strlen(file);
        file[len] = '5';
        if (m_Format == D3DFMT_R5G6B5)
            file[len + 1] = '6';
        else
            file[len + 1] = '5';
        file[len + 2] = '5';
        file[len + 3] = 0;
        int handle = dtaOpenWrite(file, DTA_CREATE_FILE);
        if (handle == DTA_INVALID_HANDLE) {
            dbgPrintf("ITexture::Create() - Can't create %s !!!", file);
            return I3D_OK;
        }
        // The header: "TEX" and its 0, the version, the size and the image's time
        // STRING: LS3DF 0x100aaec0
        // STRING: LS3DF11 0x100a7fe0
        dtaWrite(handle, "TEX\0", 4);
        dtaWrite(handle, &TEXCurrentVersion, sizeof(TEXCurrentVersion));
        struct {
            int sx, sy;
        } size;
        size.sx = m_Width;
        size.sy = m_Height;
        dtaWrite(handle, &size, sizeof(size));
        dtaWrite(handle, &SrcBMPLastWriteTime, sizeof(SrcBMPLastWriteTime));
        for (int i = 0; i < m_Levels; i++) {
            IDirect3DSurface8 *surface;
            if (FAILED(m_pD3DTexture8->GetSurfaceLevel(i, &surface))) {
                dtaClose(handle);
                dbgPrintf("ITexture::Create() - Can't create %s !!!", file);
                return I3D_OK;
            }
            D3DSURFACE_DESC desc;
            if (FAILED(surface->GetDesc(&desc))) {
                dtaClose(handle);
                dbgPrintf("ITexture::Create() - Can't create %s !!!", file);
                return I3D_OK;
            }
            D3DLOCKED_RECT lr;
            if (FAILED(surface->LockRect(&lr, NULL, LOCK_FLAGS))) {
                dtaClose(handle);
                dbgPrintf("ITexture::Create() - Can't create %s !!!", file);
                return I3D_OK;
            }
            dtaWrite(handle, lr.pBits, desc.Size);
            surface->UnlockRect();
            surface->Release();
        }
        dtaClose(handle);
    }
    return I3D_OK;
}

// Loads the levels Create saved (<name>[_<alpha name>]_<levels>[L].DX<type>), if the file is there and fits. The alpha
// time is read in a block of its own and the level loop has its locked rect: the original's frame overlaps the two.
// The times are read but never compared with the images' (time and alpha_time go unused), here and for 555/565.
// FUNCTION: LS3DF 0x10078190
// FUNCTION: LS3DF11 0x10075000
bool ITexture::m_TryPresavedDXT(const char *name, const char *alpha_name, int dxt, FILETIME *time,
    FILETIME *alpha_time)
{
    char file[256];
    memset(file, 0, 255);
    int len = strlen(name) - 4;
    strncpy(file, name, len);
    if (alpha_name && dxt == PRESAVED_DXT3) {
        strcat(file, "_");
        int alpha_len = strlen(alpha_name) - 4;
        len += alpha_len + 1;
        strncat(file, alpha_name, alpha_len);
    }
    char num[20];
    itoa(m_Levels, num, 10);
    file[len] = '_';
    strcat(file, num);
    if (m_Flags & ITC_HALF)
        strcat(file, "L");
    strcat(file, ".");
    len = strlen(file);
    file[len] = 'D';
    file[len + 1] = 'X';
    file[len + 2] = '0' + dxt;
    file[len + 3] = 0;
    int handle = dtaOpen(file, false);
    if (handle == DTA_INVALID_HANDLE)
        return false;
    char header[5];
    header[4] = 0;
    dtaRead(handle, header, 4);
    if (header[0] == 'D' && header[1] == 'X' && header[2] == 'T') {
        ushort version = 0xffff;
        dtaRead(handle, &version, sizeof(version));
        if (version == DXTCurrentVersion) {
            struct {
                int sx, sy;
            } size;
            size.sx = 0;
            size.sy = 0;
            dtaRead(handle, &size, sizeof(size));
            if (size.sx == m_Width && size.sy == m_Height) {
                FILETIME file_time;
                dtaRead(handle, &file_time, sizeof(file_time));
                if (dxt == PRESAVED_DXT3) {
                    FILETIME file_alpha_time;
                    dtaRead(handle, &file_alpha_time, sizeof(file_alpha_time));
                }
                m_MemSize = 0;
                for (int i = 0; i < m_Levels; i++) {
                    IDirect3DSurface8 *surface;
                    m_pD3DTexture8->GetSurfaceLevel(i, &surface);
                    D3DSURFACE_DESC desc;
                    surface->GetDesc(&desc);
                    m_MemSize += desc.Size;
                    D3DLOCKED_RECT lr;
                    surface->LockRect(&lr, NULL, LOCK_FLAGS);
                    dtaRead(handle, lr.pBits, desc.Size);
                    surface->UnlockRect();
                    surface->Release();
                }
                dtaClose(handle);
                return true;
            }
        }
    }
    dtaClose(handle);
    return false;
}

// The same for the 16-bit formats (<name>_<levels>[L].555 or .565)
// FUNCTION: LS3DF 0x10078430
// FUNCTION: LS3DF11 0x100752a0
bool ITexture::m_TryPresaved_555_565(const char *name, FILETIME *time)
{
    char file[256];
    memset(file, 0, 255);
    int len = strlen(name) - 4;
    strncpy(file, name, len);
    char num[20];
    itoa(m_Levels, num, 10);
    file[len] = '_';
    strcat(file, num);
    if (m_Flags & ITC_HALF)
        strcat(file, "L");
    strcat(file, ".");
    len = strlen(file);
    file[len] = '5';
    if (m_Format == D3DFMT_R5G6B5)
        file[len + 1] = '6';
    else
        file[len + 1] = '5';
    file[len + 2] = '5';
    file[len + 3] = 0;
    int handle = dtaOpen(file, false);
    if (handle == DTA_INVALID_HANDLE)
        return false;
    char header[5];
    header[4] = 0;
    dtaRead(handle, header, 4);
    if (header[0] == 'T' && header[1] == 'E' && header[2] == 'X') {
        ushort version = 0xffff;
        dtaRead(handle, &version, sizeof(version));
        if (version == TEXCurrentVersion) {
            struct {
                int sx, sy;
            } size;
            size.sx = 0;
            size.sy = 0;
            dtaRead(handle, &size, sizeof(size));
            if (size.sx == m_Width && size.sy == m_Height) {
                FILETIME file_time;
                dtaRead(handle, &file_time, sizeof(file_time));
                m_MemSize = 0;
                for (int i = 0; i < m_Levels; i++) {
                    IDirect3DSurface8 *surface;
                    m_pD3DTexture8->GetSurfaceLevel(i, &surface);
                    D3DSURFACE_DESC desc;
                    surface->GetDesc(&desc);
                    m_MemSize += desc.Size;
                    D3DLOCKED_RECT lr;
                    surface->LockRect(&lr, NULL, LOCK_FLAGS);
                    dtaRead(handle, lr.pBits, desc.Size);
                    surface->UnlockRect();
                    surface->Release();
                }
                dtaClose(handle);
                return true;
            }
        }
    }
    dtaClose(handle);
    return false;
}

// FUNCTION: LS3DF 0x10078670
// FUNCTION: LS3DF11 0x100754e0
bool ITexture::IsInit()
{
    return m_Init;
}

// FUNCTION: LS3DF 0x10078680
// FUNCTION: LS3DF11 0x100754f0
void ITexture::Close()
{
    Unlock();
    if (m_Flags & ITC_MANAGED) {
        DeleteTextureFromTextureManager(this);
        m_pManaged = NULL;
        m_pD3DTexture8 = NULL;
    }
    if (m_pPixels) {
        delete[] m_pPixels;
        m_pPixels = NULL;
    }
    m_Width = 0;
    m_Height = 0;
    m_Format = D3DFMT_UNKNOWN;
    m_Flags = 0;
    m_ColorKey = 0;
    m_MemSize = 0;
    m_FileName = "";
    m_pName = NULL;
    m_AlphaFileName = "";
    m_pAlphaName = NULL;
    m_CachedTextureList.fast_pop(this);
    m_UncachedTextureList.fast_pop(this);
    if (m_pD3DTexture8) {
        m_pD3DTexture8->Release();
        m_pD3DTexture8 = NULL;
    }
    m_Init = false;
}

// FUNCTION: LS3DF 0x100787c0
// FUNCTION: LS3DF11 0x10075630
void *ITexture::Lock(RECT *rect, uint &pitch, ushort level)
{
    if (m_pLockSurface)
        return NULL;
    m_pD3DTexture8->GetSurfaceLevel(level, &m_pLockSurface);
    D3DLOCKED_RECT lr;
    m_pLockSurface->LockRect(&lr, rect, D3DLOCK_NO_DIRTY_UPDATE | LOCK_FLAGS);
    pitch = lr.Pitch;
    return lr.pBits;
}

// FUNCTION: LS3DF 0x10078820
// FUNCTION: LS3DF11 0x10075690
void ITexture::Unlock()
{
    if (m_pLockSurface) {
        m_pLockSurface->UnlockRect();
        m_pLockSurface->Release();
        m_pLockSurface = NULL;
    }
}

// FUNCTION: LS3DF 0x10078850
// FUNCTION: LS3DF11 0x100756c0
HRESULT ITexture::AddDirtyRect(const RECT *rect)
{
    return m_pD3DTexture8->AddDirtyRect(rect);
}

// Draws a point with the texture, which makes the driver upload it
// FUNCTION: LS3DF 0x10078860
// FUNCTION: LS3DF11 0x100756d0
LS3D_RESULT ITexture::Preload()
{
    if (m_SceneBegun) {
        if (m_CurrVertexFormat != VF_TLVERTEX) {
            m_CurrVertexFormat = VF_TLVERTEX;
            m_pD3DDevice8->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
        }
        m_pD3DDevice8->SetTexture(0, m_pD3DTexture8);
        m_pD3DDevice8->DrawPrimitiveUP(D3DPT_POINTLIST, 1, &preload_vertex, sizeof(LS3D_TLVERTEX));
        return I3D_OK;
    }
    m_pD3DDevice8->BeginScene();
    if (m_CurrVertexFormat != VF_TLVERTEX) {
        m_CurrVertexFormat = VF_TLVERTEX;
        m_pD3DDevice8->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
    }
    m_pD3DDevice8->SetTexture(0, m_pD3DTexture8);
    m_pD3DDevice8->DrawPrimitiveUP(D3DPT_POINTLIST, 1, &preload_vertex, sizeof(LS3D_TLVERTEX));
    m_pD3DDevice8->EndScene();
    return I3D_OK;
}

// Fills a rectangle of a level (the whole level without one) with a color, given as X8R8G8B8
// FUNCTION: LS3DF 0x10078940
// FUNCTION: LS3DF11 0x100757b0
bool ITexture::Fill(RECT *rect, uint color, ushort level)
{
    D3DSURFACE_DESC desc;
    if (FAILED(m_pD3DTexture8->GetLevelDesc(level, &desc)))
        return false;
    uint pitch;
    uchar *p = (uchar *)Lock(rect, pitch, level);
    if (!p)
        return false;
    uint sx = !rect ? desc.Width : rect->right - rect->left;
    uint sy = !rect ? desc.Height : rect->bottom - rect->top;
    switch (m_Format) {
    case D3DFMT_A8R8G8B8:
    case D3DFMT_X8R8G8B8: {
        uint add = pitch - (sx << 2);
        for (uint y = sy; y; y--) {
            for (uint x = sx; x; x--) {
                *(uint *)p = color;
                p += 4;
            }
            p += add;
        }
        break;
    }
    case D3DFMT_R5G6B5:
    case D3DFMT_X1R5G5B5:
    case D3DFMT_A1R5G5B5:
    case D3DFMT_A4R4G4B4: {
        uint add = pitch - (sx << 1);
        for (uint y = sy; y; y--) {
            for (uint x = sx; x; x--) {
                *(ushort *)p = (ushort)color;
                p += 2;
            }
            p += add;
        }
        break;
    }
    case D3DFMT_L8: {
        // Three planes, as m_Convert writes them
        uchar *p0 = p, *p1 = p + desc.Width * desc.Height, *p2 = p + desc.Width * desc.Height * 2;
        uchar r = (uchar)(color >> 16), g = (uchar)(color >> 8);
        for (uint y = sy; y; y--) {
            for (uint x = sx; x; x--) {
                *p0++ = r;
                *p1++ = g;
                *p2++ = (uchar)color;
            }
        }
        break;
    }
    case D3DFMT_R8G8B8: {
        uchar *d = p;
        uchar r = (uchar)(color >> 16), g = (uchar)(color >> 8);
        uint add = pitch - sx * 3;
        for (uint y = sy; y; y--) {
            for (uint x = sx; x; x--) {
                d[0] = r;
                d[1] = g;
                d[2] = (uchar)color;
                d += 3;
            }
            d += add;
        }
        break;
    }
    default:
        Unlock();
        return false;
    }
    Unlock();
    m_pD3DTexture8->AddDirtyRect(rect);
    return true;
}

// Draws the texture on the screen at its size
// FUNCTION: LS3DF 0x10078b70
// FUNCTION: LS3DF11 0x100759e0
bool ITexture::Draw2D(int x, int y)
{
    RECT rect, screen, visible;
    rect.left = x;
    rect.top = y;
    rect.right = x + m_Width;
    rect.bottom = y + m_Height;
    screen.left = 0;
    screen.top = 0;
    screen.right = pGlobalIGraph->Scrn_sx();
    screen.bottom = pGlobalIGraph->Scrn_sy();
    if (!IntersectRect(&visible, &rect, &screen))
        return true;
    draw_quad[0].x = (float)x;
    draw_quad[0].y = (float)y;
    draw_quad[1].x = (float)x + m_Width;
    draw_quad[1].y = (float)y;
    draw_quad[2].x = (float)x;
    draw_quad[2].y = (float)y + m_Height;
    draw_quad[3].x = (float)x + m_Width;
    draw_quad[3].y = (float)y + m_Height;
    pGlobalIGraph->SetTexture(this);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
    if (pGlobalIGraph->DrawPrimitiveList(PT_TRIANGLESTRIP, 2, draw_quad, LS3D_STREAM_TLVERTEX) < 0)
        return false;
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
    return true;
}

// Draws the texture stretched over a rectangle, with a color at each corner
// FUNCTION: LS3DF 0x10078cf0
// FUNCTION: LS3DF11 0x10075b60
bool ITexture::Draw2D(RECT rect, uint color0, uint color1, uint color2, uint color3)
{
    RECT screen, visible;
    screen.left = 0;
    screen.top = 0;
    screen.right = pGlobalIGraph->Scrn_sx();
    screen.bottom = pGlobalIGraph->Scrn_sy();
    if (!IntersectRect(&visible, &rect, &screen))
        return true;
    draw_quad_colored[0].diffuse = color0;
    draw_quad_colored[0].x = (float)rect.left;
    draw_quad_colored[0].y = (float)rect.top;
    draw_quad_colored[1].diffuse = color1;
    draw_quad_colored[1].x = (float)rect.right;
    draw_quad_colored[1].y = (float)rect.top;
    draw_quad_colored[2].diffuse = color2;
    draw_quad_colored[2].x = (float)rect.left;
    draw_quad_colored[2].y = (float)rect.bottom;
    draw_quad_colored[3].diffuse = color3;
    draw_quad_colored[3].x = (float)rect.right;
    draw_quad_colored[3].y = (float)rect.bottom;
    pGlobalIGraph->SetTexture(this);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
    if (pGlobalIGraph->DrawPrimitiveList(PT_TRIANGLESTRIP, 2, draw_quad_colored, LS3D_STREAM_TLVERTEX) < 0)
        return false;
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
    return true;
}

// Saves level 0 as an uncompressed TGA (the 16-bit formats as 1555, A4R4G4B4 as 32 bits)
// FUNCTION: LS3DF 0x10078e40
// FUNCTION: LS3DF11 0x10075cb0
bool ITexture::SaveToTGA(const char *name)
{
    if (m_Format == D3DFMT_DXT1 || m_Format == D3DFMT_DXT2 || m_Format == D3DFMT_DXT3 || m_Format == D3DFMT_DXT4 ||
            m_Format == D3DFMT_DXT5) {
        dbgPrintf("!! ITexture::SaveToTGA() - Cannot create file %s  Compresed pixel format isn't supported", name);
        return false;
    }
    S_tga_header header;
    memset(&header, 0, sizeof(header));
    header.type = TGA_TYPE_TRUECOLOR;
    switch (m_Format) {
    case D3DFMT_A8R8G8B8:
    case D3DFMT_X8R8G8B8:
    case D3DFMT_A4R4G4B4:
        header.bits_per_pixel = 32;
        break;
    case D3DFMT_R5G6B5:
    case D3DFMT_X1R5G5B5:
    case D3DFMT_A1R5G5B5:
        header.bits_per_pixel = 16;
        break;
    case D3DFMT_R8G8B8:
    case D3DFMT_L8:
        header.bits_per_pixel = 24;
        break;
    }
    header.width = m_Width;
    header.height = m_Height;
    int handle = dtaOpenWrite(name, DTA_CREATE_FILE);
    if (handle < 0) {
        dbgPrintf("!! ITexture::SaveToTGA() - Cannot create file %s", name);
        return false;
    }
    dtaWrite(handle, &header, sizeof(header));
    uint pitch;
    uchar *p = (uchar *)Lock(NULL, pitch, 0);
    if (!p) {
        dbgPrintf("!! ITexture::SaveToTGA() - Cannot lock texture");
        return false;
    }
    // TGA's rows go up
    p += (header.height - 1) * pitch;
    switch (m_Format) {
    case D3DFMT_R5G6B5: {
        ushort *row = new ushort[header.width];
        for (int y = header.height; y; y--) {
            for (int x = header.width; x--; ) {
                ushort c = ((ushort *)p)[x];
                row[x] = c >> 1 & 0x7fe0 | c & 0x1f;
            }
            dtaWrite(handle, row, header.bits_per_pixel / 8 * header.width);
            p -= pitch;
        }
        delete[] row;
        break;
    }
    case D3DFMT_A4R4G4B4: {
        uint *row = new uint[header.width];
        for (int y = header.height; y; y--) {
            for (int x = header.width; x--; ) {
                ushort c = ((ushort *)p)[x];
                row[x] = (c & 0xf000) << 16 | (c & 0xf00) << 12 | (c & 0xf0) << 8 | (c & 0xf) << 4;
            }
            dtaWrite(handle, row, header.bits_per_pixel / 8 * header.width);
            p -= pitch;
        }
        delete[] row;
        break;
    }
    default:
        for (int y = header.height; y; y--) {
            dtaWrite(handle, p, header.bits_per_pixel / 8 * header.width);
            p -= pitch;
        }
    }
    dtaClose(handle);
    Unlock();
    return true;
}

// Reads a BMP or a TGA, or a bitmap in memory, into a buffer of rows bottom-up (TGAs as stored), the palette as
// 4 bytes per entry. The BITMAPINFOHEADER's biXPelsPerMeter holds the row pitch. sx and sy scale the image (no
// filtering). The PS2 build also reads its own .imc format.
// FUNCTION: LS3DF 0x10079150
// FUNCTION: LS3DF11 0x10075fc0
bool LoadImage(const char *name, uint sx, uint sy, uint flags, void **bits, void **palette, BITMAPINFOHEADER *bmi,
    bool from_memory, FILETIME *time, int handle)
{
    const uchar *mem = (const uchar *)name;
    uchar *pal = NULL;
    bool flip = false;
    BITMAPINFOHEADER info;
    int type;
    BITMAPFILEHEADER file_header;
    S_tga_header header;
    if (from_memory) {
        type = IMAGE_BMP;
        memcpy(&info, mem, sizeof(info));
        mem += sizeof(info);
    } else {
        const char *ext = strchr(name, '.'), *cp;
        while ((cp = strchr(ext + 1, '.')) != NULL)
            ext = cp;
        if (ext[1] == 't' || ext[1] == 'T')
            type = IMAGE_TGA;
        else if (ext[1] == 'b' || ext[1] == 'B')
            type = IMAGE_BMP;
        else
            return false;
        if (handle == DTA_INVALID_HANDLE) {
            handle = dtaOpen(name, false);
            if (handle == DTA_INVALID_HANDLE) {
                dbgPrintf("LoadImage() - (%s) File not found !!", name);
                return false;
            }
        }
        if (time)
            dtaGetTime(handle, time, false);
        switch (type) {
        case IMAGE_BMP: {
            if ((int)dtaRead(handle, &file_header, sizeof(file_header)) <= 0) {
                dtaClose(handle);
                return false;
            }
            if ((int)dtaRead(handle, &info, sizeof(info)) <= 0) {
                dtaClose(handle);
                return false;
            }
            break;
        }
        case IMAGE_TGA: {
            if ((int)dtaRead(handle, &header, sizeof(header)) <= 0) {
                dtaClose(handle);
                return false;
            }
            if (header.id_length > 0)
                dtaSeek(handle, header.id_length, FILE_CURRENT);
            if (header.desc & UL_TGA_LR)
                dbgPrintf("!! Error. Right-to-left TGA detected, but not reversed !");
            if (header.desc & UL_TGA_BT)
                flip = true;
            info.biSize = sizeof(info);
            info.biBitCount = header.bits_per_pixel;
            info.biClrImportant = 0;
            info.biClrUsed = 0;
            info.biCompression = BI_RGB;
            info.biHeight = header.height;
            info.biWidth = header.width;
            info.biXPelsPerMeter = header.bits_per_pixel / 8 * header.width;
            info.biYPelsPerMeter = 0;
            info.biPlanes = 1;
            info.biSizeImage = header.bits_per_pixel / 8 * header.width * header.height;
            break;
        }
        }
    }
    if (info.biCompression) {
        dbgPrintf("LoadImage() - (%s) Unsupported compresion :%lu!!", name, info.biCompression);
        dtaClose(handle);
        return false;
    }
    uchar bpp = (uchar)(info.biBitCount / 8);
    if (type == IMAGE_BMP) {
        // BMP rows are padded to 4 bytes
        int row = bpp * info.biWidth, dwords = row / 4;
        info.biXPelsPerMeter = flags & ITC_NOALIGN || dwords * 4 == row ? row : (dwords + 1) * 4;
    }
    if (!info.biClrUsed && info.biBitCount <= 8)
        info.biClrUsed = 1 << info.biBitCount;
    if (info.biClrUsed > 0) {
        pal = new uchar[256 * sizeof(RGBQUAD)];
        if (!pal) {
            dtaClose(handle);
            return false;
        }
        memset(pal, 0, 256 * sizeof(RGBQUAD));
        if (from_memory) {
            memcpy(pal, mem, info.biClrUsed * 4);
            mem += info.biClrUsed * 4;
        } else {
            switch (type) {
            case IMAGE_BMP:
                if (dtaRead(handle, pal, info.biClrUsed * 4) != info.biClrUsed * 4) {
                    dbgPrintf("LoadImage() - (%s) Error reading palette !!", name);
                    delete[] pal;
                    dtaClose(handle);
                    return false;
                }
                break;
            case IMAGE_TGA:
                // A TGA's palette entries are 3 bytes
                for (int i = 0; i < (int)info.biClrUsed; i++) {
                    if (dtaRead(handle, pal + i * 4, 3) != 3) {
                        dbgPrintf("LoadImage() - (%s) Error reading palette !!", name);
                        delete[] pal;
                        dtaClose(handle);
                        return false;
                    }
                }
                break;
            }
        }
        *palette = pal;
    } else
        *palette = NULL;
    uint size = info.biXPelsPerMeter * info.biHeight;
    uchar *data = new uchar[size];
    if (!data) {
        delete[] pal;
        dtaClose(handle);
        return false;
    }
    if (from_memory)
        memcpy(data, mem, size);
    else {
        if (dtaRead(handle, data, size) != size) {
            dbgPrintf("LoadImage() - (%s) Error reading bitmap !!", name);
            delete[] data;
            delete[] pal;
            dtaClose(handle);
            return false;
        }
        dtaClose(handle);
    }
    if (flip) {
        uchar *row = new uchar[info.biXPelsPerMeter];
        if (!row) {
            delete[] data;
            delete[] pal;
            return false;
        }
        uchar *top = data, *bottom = data + (info.biHeight - 1) * info.biXPelsPerMeter;
        for (int i = info.biHeight / 2; i; i--) {
            memcpy(row, top, info.biXPelsPerMeter);
            memcpy(top, bottom, info.biXPelsPerMeter);
            memcpy(bottom, row, info.biXPelsPerMeter);
            bottom -= info.biXPelsPerMeter;
            top += info.biXPelsPerMeter;
        }
        delete[] row;
    }
    if (!sx || !sy || (sx == (uint)info.biWidth && sy == (uint)info.biHeight)) {
        if (bmi)
            memcpy(bmi, &info, sizeof(info));
        *bits = data;
        return true;
    }
    int row = bpp * sx;
    int new_size = row * sy;
    uchar *scaled = new uchar[new_size];
    if (!scaled) {
        delete[] data;
        delete[] pal;
        return false;
    }
    int pitch = info.biXPelsPerMeter;
    float scale_x = (float)info.biWidth / sx, scale_y = (float)info.biHeight / sy;
    uchar *dst = scaled;
    for (int y = 0; y < (int)sy; y++) {
        for (int x = 0; x < (int)sx; x++) {
            memcpy(dst, data + (int)(x * scale_x) * bpp + (int)(y * scale_y) * pitch, bpp);
            dst += bpp;
        }
    }
    delete[] data;
    *bits = scaled;
    if (bmi) {
        info.biWidth = sx;
        info.biHeight = sy;
        info.biSizeImage = new_size;
        info.biXPelsPerMeter = row;
        memcpy(bmi, &info, sizeof(info));
    }
    return true;
}

// The dithering's error buffer (PS2 name)
struct S_vector4 {
    float x, y, z, w;
};

// Converts a level from ARGB bytes to the surface's format. The plain conversions are assembly, the dithered ones
// (ITC_DITHER, which no_dither turns off) Floyd-Steinberg. L8 holds three planes, of R, G and B. A4R4G4B4's error is
// taken modulo 8, as for the 5-bit channels, not 16.
// FUNCTION: LS3DF 0x100798c0
// FUNCTION: LS3DF11 0x10076730
bool ITexture::m_Convert(uchar *src, IDirect3DSurface8 *surface, uint sx, uint sy, int no_dither)
{
    S_vector4 *err = NULL;
    if (!no_dither && (m_Flags & ITC_DITHER)) {
        int n = (sx + 2) * (sy + 1);
        // Bytes, by a shift: new S_vector4[n] shares n * 16 with the clearing below, which takes sy's register
        err = (S_vector4 *)new uchar[n << 4];
        // Up to 1024x1024 cleared with memset, larger ones float by float
        if (sx <= 1024 && sy <= 1024)
            memset(err, 0, (sx + 2) * sizeof(S_vector4) * (sy + 1));
        else {
            while (n--) {
                err[n].x = 0.0f;
                err[n].y = 0.0f;
                err[n].z = 0.0f;
                err[n].w = 0.0f;
            }
        }
    }
    D3DSURFACE_DESC desc;
    surface->GetDesc(&desc);
    D3DLOCKED_RECT lr;
    surface->LockRect(&lr, NULL, LOCK_FLAGS);
    switch (desc.Format) {
    case D3DFMT_A4R4G4B4: {
        uchar *dst = (uchar *)lr.pBits;
        int skip = lr.Pitch - sx * 2;
        if (!(m_Flags & ITC_DITHER)) {
            __asm {
                mov esi, src
                mov edi, dst
                mov ebx, sx
                mov ecx, sy
            row_4444:
                push ecx
                mov ecx, ebx
            pixel_4444:
                movzx dx, byte ptr [esi]
                and dl, 0xf0
                shl dx, 8
                inc esi
                movzx ax, byte ptr [esi]
                and al, 0xf0
                shl ax, 4
                add dx, ax
                inc esi
                movzx ax, byte ptr [esi]
                and al, 0xf0
                add dx, ax
                inc esi
                movzx eax, byte ptr [esi]
                shr al, 4
                add dl, al
                mov word ptr [edi], dx
                inc esi
                add edi, 2
                dec ecx
                jnz pixel_4444
                add edi, skip
                pop ecx
                dec ecx
                jnz row_4444
            }
        } else {
            int step = lr.Pitch >> 1;
            for (int y = 0; y < (int)sy; y++) {
                for (int x = 0; x < (int)sx; x++, src++) {
                    S_vector4 &e = err[y * (sx + 2) + x + 1];
                    float a = *src + e.w, r = *++src + e.x, g = *++src + e.y, b = *++src + e.z;
                    float ea = (float)fmod(a, 8.0) / 16.0f, er = (float)fmod(r, 8.0) / 16.0f,
                        eg = (float)fmod(g, 8.0) / 16.0f, eb = (float)fmod(b, 8.0) / 16.0f;
                    S_vector4 &e1 = err[y * (sx + 2) + x + 2], &e2 = err[(y + 1) * (sx + 2) + x];
                    S_vector4 &e3 = err[(y + 1) * (sx + 2) + x + 1], &e4 = err[(y + 1) * (sx + 2) + x + 2];
                    e1.w += ea * 7.0f;
                    e1.x += er * 7.0f;
                    e1.y += eg * 7.0f;
                    e1.z += eb * 7.0f;
                    e2.w += ea * 3.0f;
                    e2.x += er * 3.0f;
                    e2.y += eg * 3.0f;
                    e2.z += eb * 3.0f;
                    e3.w += ea * 5.0f;
                    e3.x += er * 5.0f;
                    e3.y += eg * 5.0f;
                    e3.z += eb * 5.0f;
                    e4.w += ea;
                    e4.x += er;
                    e4.y += eg;
                    e4.z += eb;
                    if (a > 255.0f)
                        a = 255.0f;
                    if (r > 255.0f)
                        r = 255.0f;
                    if (g > 255.0f)
                        g = 255.0f;
                    if (b > 255.0f)
                        b = 255.0f;
                    int ia = FloatToInt(a), ir = FloatToInt(r), ig = FloatToInt(g), ib = FloatToInt(b);
                    ((ushort *)dst + y * step)[x] = (ushort)((ia >> 4) << 12 | (ir & 0xf0) << 4 | ig & 0xf0 | (ib >> 4) & 0xf);
                }
            }
        }
        break;
    }
    case D3DFMT_R5G6B5: {
        uchar *dst = (uchar *)lr.pBits;
        int skip = lr.Pitch - sx * 2;
        if (!(m_Flags & ITC_DITHER)) {
            __asm {
                mov esi, src
                mov edi, dst
                mov ebx, sx
                mov ecx, sy
            row_565:
                push ecx
                mov ecx, ebx
            pixel_565:
                inc esi
                movzx dx, byte ptr [esi]
                and dl, 0xf8
                shl dx, 8
                inc esi
                movzx ax, byte ptr [esi]
                and al, 0xfc
                shl ax, 3
                add dx, ax
                inc esi
                movzx eax, byte ptr [esi]
                shr al, 3
                add dl, al
                mov word ptr [edi], dx
                inc esi
                add edi, 2
                dec ecx
                jnz pixel_565
                add edi, skip
                pop ecx
                dec ecx
                jnz row_565
            }
        } else {
            int step = lr.Pitch >> 1;
            for (int y = 0; y < (int)sy; y++) {
                for (int x = 0; x < (int)sx; x++, src++) {
                    S_vector4 &e = err[y * (sx + 2) + x + 1];
                    float r = *++src + e.x, g = *++src + e.y, b = *++src + e.z;
                    float er = (float)fmod(r, 8.0) / 16.0f, eg = (float)fmod(g, 4.0) / 16.0f,
                        eb = (float)fmod(b, 8.0) / 16.0f;
                    S_vector4 &e1 = err[y * (sx + 2) + x + 2], &e2 = err[(y + 1) * (sx + 2) + x];
                    S_vector4 &e3 = err[(y + 1) * (sx + 2) + x + 1], &e4 = err[(y + 1) * (sx + 2) + x + 2];
                    e1.x += er * 7.0f;
                    e1.y += eg * 7.0f;
                    e1.z += eb * 7.0f;
                    e2.x += er * 3.0f;
                    e2.y += eg * 3.0f;
                    e2.z += eb * 3.0f;
                    e3.x += er * 5.0f;
                    e3.y += eg * 5.0f;
                    e3.z += eb * 5.0f;
                    e4.x += er;
                    e4.y += eg;
                    e4.z += eb;
                    if (r > 255.0f)
                        r = 255.0f;
                    if (g > 255.0f)
                        g = 255.0f;
                    if (b > 255.0f)
                        b = 255.0f;
                    int ir = FloatToInt(r), ig = FloatToInt(g), ib = FloatToInt(b);
                    ((ushort *)dst + y * step)[x] = (ushort)((ir >> 3) << 11 | (ig & 0xfc) << 3 | (ib >> 3) & 0x1f);
                }
            }
        }
        break;
    }
    case D3DFMT_X1R5G5B5:
    case D3DFMT_A1R5G5B5: {
        uchar *dst = (uchar *)lr.pBits;
        int skip = lr.Pitch - sx * 2;
        if (!(m_Flags & ITC_DITHER)) {
            __asm {
                mov esi, src
                mov edi, dst
                mov ebx, sx
                mov ecx, sy
            row_1555:
                push ecx
                mov ecx, ebx
            pixel_1555:
                movzx dx, byte ptr [esi]
                and dl, 0x80
                shl dx, 8
                inc esi
                movzx ax, byte ptr [esi]
                and al, 0xf8
                shl ax, 7
                add dx, ax
                inc esi
                movzx ax, byte ptr [esi]
                and al, 0xf8
                shl ax, 2
                add dx, ax
                inc esi
                movzx eax, byte ptr [esi]
                shr al, 3
                add dl, al
                mov word ptr [edi], dx
                inc esi
                add edi, 2
                dec ecx
                jnz pixel_1555
                add edi, skip
                pop ecx
                dec ecx
                jnz row_1555
            }
        } else {
            int step = lr.Pitch >> 1;
            for (int y = 0; y < (int)sy; y++) {
                for (int x = 0; x < (int)sx; x++, src++) {
                    S_vector4 &e = err[y * (sx + 2) + x + 1];
                    float a = *src + e.w, r = *++src + e.x, g = *++src + e.y, b = *++src + e.z;
                    float ea = (float)fmod(a, 128.0) / 16.0f, er = (float)fmod(r, 8.0) / 16.0f,
                        eg = (float)fmod(g, 8.0) / 16.0f, eb = (float)fmod(b, 8.0) / 16.0f;
                    S_vector4 &e1 = err[y * (sx + 2) + x + 2], &e2 = err[(y + 1) * (sx + 2) + x];
                    S_vector4 &e3 = err[(y + 1) * (sx + 2) + x + 1], &e4 = err[(y + 1) * (sx + 2) + x + 2];
                    e1.w += ea * 7.0f;
                    e1.x += er * 7.0f;
                    e1.y += eg * 7.0f;
                    e1.z += eb * 7.0f;
                    e2.w += ea * 3.0f;
                    e2.x += er * 3.0f;
                    e2.y += eg * 3.0f;
                    e2.z += eb * 3.0f;
                    e3.w += ea * 5.0f;
                    e3.x += er * 5.0f;
                    e3.y += eg * 5.0f;
                    e3.z += eb * 5.0f;
                    e4.w += ea;
                    e4.x += er;
                    e4.y += eg;
                    e4.z += eb;
                    if (a > 255.0f)
                        a = 255.0f;
                    if (r > 255.0f)
                        r = 255.0f;
                    if (g > 255.0f)
                        g = 255.0f;
                    if (b > 255.0f)
                        b = 255.0f;
                    int ia = FloatToInt(a), ir = FloatToInt(r), ig = FloatToInt(g), ib = FloatToInt(b);
                    ((ushort *)dst + y * step)[x] = (ushort)((ia >> 7) << 15 | (ir & 0xf8) << 7 | (ig & 0xf8) << 2 | (ib >> 3) & 0x1f);
                }
            }
        }
        break;
    }
    case D3DFMT_A8R8G8B8: {
        uchar *dst = (uchar *)lr.pBits;
        int skip = lr.Pitch - sx * 4;
        __asm {
            mov esi, src
            mov edi, dst
            mov ebx, sx
            mov ecx, sy
        row_8888:
            push ecx
            mov ecx, ebx
        pixel_8888:
            movzx edx, byte ptr [esi]
            shl edx, 24
            inc esi
            movzx eax, byte ptr [esi]
            shl eax, 16
            add edx, eax
            inc esi
            movzx eax, byte ptr [esi]
            shl eax, 8
            add edx, eax
            inc esi
            movzx eax, byte ptr [esi]
            add edx, eax
            mov dword ptr [edi], edx
            inc esi
            add edi, 4
            dec ecx
            jnz pixel_8888
            add edi, skip
            pop ecx
            dec ecx
            jnz row_8888
        }
        break;
    }
    case D3DFMT_L8: {
        uchar *p0 = (uchar *)lr.pBits, *p1 = p0 + sx * sy, *p2 = p0 + sx * sy * 2;
        while (sy--) {
            for (uint x = sx; x; x--) {
                *p0 = src[1];
                *p1 = src[2];
                *p2 = src[3];
                p0++;
                p1++;
                p2++;
                src += 4;
            }
        }
        break;
    }
    }
    surface->UnlockRect();
    delete[] err;
    return true;
}

// Compresses a level, converted to dxt_format, to the type's DXT format (PRESAVED_DXT*)
// FUNCTION: LS3DF 0x1007a380
// FUNCTION: LS3DF11 0x100771f0
bool CompressTexture(const char *name, int type, IDirect3DSurface8 *src, IDirect3DSurface8 *dst)
{
    // S3TCencode's channel weights (R, G, B): linear luminance
    float weights[3] = {0.3086f, 0.6094f, 0.0820f};
    D3DSURFACE_DESC desc;
    if (FAILED(src->GetDesc(&desc)))
        return false;
    D3DLOCKED_RECT src_lr;
    if (FAILED(src->LockRect(&src_lr, NULL, D3DLOCK_READONLY | LOCK_FLAGS)))
        return false;
    D3DLOCKED_RECT dst_lr;
    if (FAILED(dst->LockRect(&dst_lr, NULL, LOCK_FLAGS)))
        return false;
    DDSURFACEDESC src_desc, dst_desc;
    src_desc.dwSize = sizeof(src_desc);
    src_desc.dwFlags = DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_LPSURFACE | DDSD_PIXELFORMAT;
    src_desc.lPitch = src_lr.Pitch;
    src_desc.dwWidth = desc.Width;
    src_desc.dwHeight = desc.Height;
    src_desc.lpSurface = src_lr.pBits;
    src_desc.ddpfPixelFormat.dwSize = sizeof(src_desc.ddpfPixelFormat);
    DWORD encode = S3TC_ENCODE_RGB_FULL;
    switch (type) {
    case PRESAVED_DXT1_ALPHA:
        encode = S3TC_ENCODE_RGB_ALPHA_COMPARE;
    case PRESAVED_DXT1:
        // A1R5G5B5
        src_desc.ddpfPixelFormat.dwRBitMask = 0x7c00;
        src_desc.ddpfPixelFormat.dwGBitMask = 0x3e0;
        src_desc.ddpfPixelFormat.dwBBitMask = 0x1f;
        src_desc.ddpfPixelFormat.dwRGBAlphaBitMask = 0x8000;
        src_desc.ddpfPixelFormat.dwFlags = DDPF_RGB | DDPF_ALPHAPIXELS;
        src_desc.ddpfPixelFormat.dwRGBBitCount = 16;
        break;
    case PRESAVED_DXT3:
        encode = S3TC_ENCODE_ALPHA_EXPLICIT;
        // A4R4G4B4
        src_desc.ddpfPixelFormat.dwRBitMask = 0xf00;
        src_desc.ddpfPixelFormat.dwGBitMask = 0xf0;
        src_desc.ddpfPixelFormat.dwBBitMask = 0xf;
        src_desc.ddpfPixelFormat.dwRGBAlphaBitMask = 0xf000;
        src_desc.ddpfPixelFormat.dwFlags = DDPF_RGB | DDPF_ALPHAPIXELS;
        src_desc.ddpfPixelFormat.dwRGBBitCount = 16;
        break;
    }
    dst_desc.dwSize = sizeof(dst_desc);
    if (m_InitDesc.flags & IGRAPH_LOG)
        pGlobalIGraph->SetAppNameDebug("Compressing texture %s [%ix%i]", name, desc.Width, desc.Height);
    S3TCencode(&src_desc, NULL, &dst_desc, dst_lr.pBits, encode, weights);
    if (m_InitDesc.flags & IGRAPH_LOG)
        pGlobalIGraph->SetAppNameDebug("");
    src->UnlockRect();
    dst->UnlockRect();
    return true;
}

// The texture manager (PC only, the functions' names guessed). A managed texture's levels are in the file Create would have saved,
// <name>_1.DX1 or <name>_1.565 for a <name> ending in its pool's number (0 to 2). Request queues it for the thread,
// which reads the file into the pool's system memory texture and copies it to a default pool texture of the pool,
// adding one or evicting the least recently used one. The globals are 3.76's (target/LS3D.dll) but sysmem_textures:
// the two arrays hash before the header's zero vector, sysmem_textures and the managed list after it, and the ring's
// counts and the memory per pool are zero-initialized, in declaration order after them, as in both engines
// (tools/bsshash.py); sysmem_textures lands on 0x101c6208 by its 8-byte alignment.

// The record of a managed texture
struct MANAGED_TEXTURE {
    ITexture *texture;
    char *file_name;
    D3DFORMAT format;
    int pool;
    uint last_frame;                    // m_FrameCounter when it was last requested
};

// A texture of a pool, and its owner while it holds one
struct CREATED_TEXTURE {
    ITexture *texture;
    IDirect3DTexture8 *d3d_texture;
    IDirect3DSurface8 *surface;
    D3DSURFACE_DESC desc;
};

// The ring buffer of the textures waiting for the loading thread (the name is a guess)
#define LOAD_QUEUE_SIZE 256

// GLOBAL: LS3DF 0x101c5dc8
// GLOBAL: LS3DF11 0x101c2ec8
ITexture *m_RequestRingArray[LOAD_QUEUE_SIZE];

// GLOBAL: LS3DF 0x101c628c
// GLOBAL: LS3DF11 0x101c338c
C_list<MANAGED_TEXTURE *> m_ManagedTextureList(0x400);

// GLOBAL: LS3DF 0x101c61c8
// GLOBAL: LS3DF11 0x101c32c8
C_list<CREATED_TEXTURE> m_CreatedTextureList[NUM_TEXTURE_POOLS];

// GLOBAL: LS3DF 0x101c6208
// GLOBAL: LS3DF11 0x101c3308
static CREATED_TEXTURE sysmem_textures[NUM_TEXTURE_POOLS];

// GLOBAL: LS3DF 0x101c629c
// GLOBAL: LS3DF11 0x101c339c
int m_CurrentRingStart = 0;

// GLOBAL: LS3DF 0x101c62a0
// GLOBAL: LS3DF11 0x101c33a0
int m_CurrentRingEnd = 0;

// GLOBAL: LS3DF 0x101c62a4
// GLOBAL: LS3DF11 0x101c33a4
int m_CurrentRingCnt = 0;

// GLOBAL: LS3DF 0x101c62a8
// GLOBAL: LS3DF11 0x101c33a8
int m_CurrentAllocatedVRAM[NUM_TEXTURE_POOLS] = {0};

void UnloadManagedTextures();

// Shows the texture manager's pools (the textures and kilobytes of each), the load queue and the camera's height as a
// line of the screen's text, y pixels down. Nothing calls it: the linker drops its copy.
void DebugTextureManager(int y)
{
    char text[0xfc];
    sprintf(text, "[%i:%iKB][%i:%iKB][%i:%iKB],RCnt:%i,Alt:%.1f", m_CreatedTextureList[0].size(),
        m_CurrentAllocatedVRAM[0] / 1024, m_CreatedTextureList[1].size(), m_CurrentAllocatedVRAM[1] / 1024,
        m_CreatedTextureList[2].size(), m_CurrentAllocatedVRAM[2] / 1024, m_CurrentRingCnt,
        pCurrentCamera ? pCurrentCamera->m_LocalMatrix(3, 1) : 0.0f);
    pI3DDriver->DrawText2D(42, y + 32, text, 0, 0.75f);
}

// FUNCTION: LS3DF 0x1007a610
// FUNCTION: LS3DF11 0x10077480
void ReleaseAllManagedTextures()
{
    UnloadManagedTextures();
    for (int i = 0; i < NUM_TEXTURE_POOLS; i++) {
        if (sysmem_textures[i].surface) {
            sysmem_textures[i].surface->Release();
            sysmem_textures[i].surface = NULL;
        }
        if (sysmem_textures[i].d3d_texture) {
            sysmem_textures[i].d3d_texture->Release();
            sysmem_textures[i].d3d_texture = NULL;
        }
        for (int j = m_CreatedTextureList[i].size(); j--; ) {
            m_CreatedTextureList[i][j].surface->Release();
            m_CreatedTextureList[i][j].d3d_texture->Release();
        }
        m_CreatedTextureList[i].clear();
        m_CurrentAllocatedVRAM[i] = 0;
    }
}

// Adds one more texture to a pool (the name is a guess)
static inline CREATED_TEXTURE *AddPoolTexture(int pool, D3DFORMAT format)
{
    CREATED_TEXTURE *slot = m_CreatedTextureList[pool].push_back();
    m_pD3DDevice8->CreateTexture(m_TextureLevelSize[pool], m_TextureLevelSize[pool], 1, 0, format, D3DPOOL_DEFAULT,
        &slot->d3d_texture);
    slot->d3d_texture->GetSurfaceLevel(0, &slot->surface);
    slot->surface->GetDesc(&slot->desc);
    slot->texture = NULL;
    m_CurrentAllocatedVRAM[pool] += slot->desc.Size;
    return slot;
}

// Creates the pools' textures up to their budgets. flags are IGraph::Init's (m_InitDesc.flags), which name no 0x80000:
// the test has ITC_MANAGED_DXT's value. The game sets neither it nor IGRAPH_RENDER_THREAD, which IGraph calls it for.
// FUNCTION: LS3DF 0x1007a710
// FUNCTION: LS3DF11 0x10077580
void RestoreManagedTextures(uint flags)
{
    ReleaseAllManagedTextures();
    D3DFORMAT format;
    if (flags & ITC_MANAGED_DXT && m_DXTTexturePixelFormat)
        format = m_DXTTexturePixelFormat;
    else
        format = m_TexturePixelFormat;
    C_list<CREATED_TEXTURE> *pools = m_CreatedTextureList;
    for (int i = 0; i < NUM_TEXTURE_POOLS; i++) {
        pools[i].SetGrowSize(0x400);
        m_pD3DDevice8->CreateTexture(m_TextureLevelSize[i], m_TextureLevelSize[i], 1, 0, format, D3DPOOL_SYSTEMMEM,
            &sysmem_textures[i].d3d_texture);
        sysmem_textures[i].d3d_texture->GetSurfaceLevel(0, &sysmem_textures[i].surface);
        sysmem_textures[i].surface->GetDesc(&sysmem_textures[i].desc);
        sysmem_textures[i].texture = NULL;
        while (m_MaxAllocatedVRAM[i] > m_CurrentAllocatedVRAM[i])
            AddPoolTexture(i, format);
    }
    m_ManagedTextureList.reserve(0x1000);
}

// Whether a managed texture is loaded; queues it for the thread if it isn't
// FUNCTION: LS3DF 0x1007a910
// FUNCTION: LS3DF11 0x10077780
bool ITexture::IsAvailable()
{
    if (!(m_Flags & ITC_MANAGED))
        return true;
    EnterCriticalSection(&m_TextureManagerCriticalSection);
    m_pManaged->last_frame = m_FrameCounter;
    if (m_Flags & ITC_LOADED) {
        LeaveCriticalSection(&m_TextureManagerCriticalSection);
        return true;
    }
    if (!(m_Flags & ITC_QUEUED) && m_CurrentRingCnt < LOAD_QUEUE_SIZE) {
        m_RequestRingArray[m_CurrentRingEnd] = this;
        if (++m_CurrentRingEnd >= LOAD_QUEUE_SIZE)
            m_CurrentRingEnd = 0;
        m_CurrentRingCnt++;
        m_Flags |= ITC_QUEUED;
    }
    LeaveCriticalSection(&m_TextureManagerCriticalSection);
    return false;
}

// The loading thread (IGraph::Init starts it)
// FUNCTION: LS3DF 0x1007a9b0
// FUNCTION: LS3DF11 0x10077820
DWORD WINAPI RenderThreadProc(void *param)
{
    while (m_TextureManagerThreadCanRun) {
        if (m_CurrentRingCnt) {
            EnterCriticalSection(&m_TextureManagerCriticalSection);
            ITexture *texture;
            // Skip the textures nobody asked for since the last frame
            while (m_CurrentRingCnt > 0) {
                texture = m_RequestRingArray[m_CurrentRingStart];
                if (texture) {
                    if (texture->m_pManaged->last_frame + 1 >= (uint)m_FrameCounter)
                        break;
                    texture->m_Flags &= ~ITC_QUEUED;
                }
                if (++m_CurrentRingStart >= LOAD_QUEUE_SIZE)
                    m_CurrentRingStart = 0;
                m_CurrentRingCnt--;
            }
            if (!m_CurrentRingCnt) {
                LeaveCriticalSection(&m_TextureManagerCriticalSection);
                continue;
            }
            texture->m_RefCount++;
            LeaveCriticalSection(&m_TextureManagerCriticalSection);
            MANAGED_TEXTURE *managed = texture->m_pManaged;
            int pool = managed->pool;
            CREATED_TEXTURE *slot;
            int oldest = 0;
            ITexture *first = m_CreatedTextureList[pool][0].texture;
            if (first) {
                EnterCriticalSection(&m_TextureManagerCriticalSection);
                uint oldest_frame = first->m_pManaged->last_frame;
                for (int i = 1; i < m_CreatedTextureList[pool].size(); i++) {
                    if (!m_CreatedTextureList[pool][i].texture) {
                        oldest_frame = 0;
                        oldest = i;
                        break;
                    }
                    if (m_CreatedTextureList[pool][i].texture->m_pManaged->last_frame < oldest_frame) {
                        oldest_frame = m_CreatedTextureList[pool][i].texture->m_pManaged->last_frame;
                        oldest = i;
                    }
                }
                if (oldest_frame >= (uint)m_FrameCounter - 1) {
                    // All in use: the pool grows
                    LeaveCriticalSection(&m_TextureManagerCriticalSection);
                    slot = AddPoolTexture(pool, managed->format);
                    goto load;
                }
                ITexture *old = m_CreatedTextureList[pool][oldest].texture;
                if (old) {
                    old->m_pD3DTexture8 = NULL;
                    old->m_Flags &= ~(ITC_QUEUED | ITC_LOADED);
                }
                LeaveCriticalSection(&m_TextureManagerCriticalSection);
            }
            slot = &m_CreatedTextureList[pool][oldest];
        load:
            D3DLOCKED_RECT lr;
            sysmem_textures[pool].surface->LockRect(&lr, NULL, LOCK_FLAGS);
            texture->m_Width = (ushort)slot->desc.Width;
            texture->m_Height = (ushort)slot->desc.Height;
            int handle = dtaOpen(managed->file_name, false);
            // After the header: "DXT" or "TEX", the version, the size and the image's time
            dtaSeek(handle, 4 + 2 + 8 + 8, FILE_CURRENT);
            dtaRead(handle, lr.pBits, slot->desc.Size);
            dtaClose(handle);
            sysmem_textures[pool].surface->UnlockRect();
            m_pD3DDevice8->UpdateTexture(sysmem_textures[pool].d3d_texture, slot->d3d_texture);
            EnterCriticalSection(&m_TextureManagerCriticalSection);
            slot->texture = texture;
            texture->m_pD3DTexture8 = slot->d3d_texture;
            texture->m_Flags &= ~ITC_QUEUED;
            texture->m_Flags |= ITC_LOADED;
            texture->Release();
            if (++m_CurrentRingStart >= LOAD_QUEUE_SIZE)
                m_CurrentRingStart = 0;
            m_CurrentRingCnt--;
            LeaveCriticalSection(&m_TextureManagerCriticalSection);
            Sleep(0);
        } else
            Sleep(0);
    }
    return 0;
}

// Creates the record of a managed texture
// FUNCTION: LS3DF 0x1007ad20
// FUNCTION: LS3DF11 0x10077b90
bool AddTextureToTextureManager(ITexture *texture, const char *name, uint flags)
{
    char file[256];
    MANAGED_TEXTURE *managed = new MANAGED_TEXTURE;
    managed->texture = texture;
    managed->last_frame = 0;
    int len, size;
    if ((flags & ITC_DXT) && m_DXTTexturePixelFormat) {
        managed->format = m_DXTTexturePixelFormat;
        len = strlen(name) - 4;
        strncpy(file, name, len);
        managed->pool = name[len - 1] - '0';
        file[len] = 0;
        strncat(file, "_1.DX1", 7);
        size = len + 7;                 // sizeof("_1.DX1")
    } else {
        len = strlen(name) - 4;
        strncpy(file, name, len);
        managed->pool = name[len - 1] - '0';
        file[len] = 0;
        strncat(file, "_1.565", 7);
        managed->format = m_TexturePixelFormat;
        size = len + 7;
        // The original's slip: len + 1 is the level's digit, not the 6, so a 555 texture's file is <name>_5.565
        if (m_TexturePixelFormat != D3DFMT_R5G6B5)
            file[len + 1] = '5';
    }
    managed->file_name = new char[size];
    if (!managed->file_name) {
        delete managed;
        dbgPrintf("AddTextureToTextureManager() - ERROR! Memory low !!!");
        return false;
    }
    strncpy(managed->file_name, file, size);
    texture->m_pD3DTexture8 = NULL;
    texture->m_pManaged = managed;
    m_ManagedTextureList.push_back(managed);
    return true;
}

// Deletes the record of a managed texture and takes it out of the queue and the pools
// FUNCTION: LS3DF 0x1007aee0
// FUNCTION: LS3DF11 0x10077d50
bool DeleteTextureFromTextureManager(ITexture *texture)
{
    EnterCriticalSection(&m_TextureManagerCriticalSection);
    for (int i = m_ManagedTextureList.size(); i--; ) {
        if (m_ManagedTextureList[i]->texture == texture) {
            if (m_CurrentRingCnt > 0 && (texture->m_Flags & ITC_QUEUED)) {
                for (int j = LOAD_QUEUE_SIZE; j--; ) {
                    if (m_RequestRingArray[j] == texture)
                        m_RequestRingArray[j] = NULL;
                }
            }
            delete[] m_ManagedTextureList[i]->file_name;
            delete m_ManagedTextureList[i];
            m_ManagedTextureList.erase(i);
            break;
        }
    }
    if (texture->m_Flags & ITC_LOADED) {
        for (int j = 0; j < NUM_TEXTURE_POOLS; j++) {
            for (int k = m_CreatedTextureList[j].size(); k--; ) {
                if (m_CreatedTextureList[j][k].texture == texture)
                    m_CreatedTextureList[j][k].texture = NULL;
            }
        }
    }
    texture->m_Flags &= ~(ITC_QUEUED | ITC_LOADED);
    LeaveCriticalSection(&m_TextureManagerCriticalSection);
    return true;
}

// Takes every pool texture from its owner without clearing the owners' flags. Nothing calls it: the linker drops its
// copy.
void CloseTextureManager()
{
    EnterCriticalSection(&m_TextureManagerCriticalSection);
    for (int i = 0; i < NUM_TEXTURE_POOLS; i++) {
        for (int j = m_CreatedTextureList[i].size(); j--; )
            m_CreatedTextureList[i][j].texture = NULL;
    }
    LeaveCriticalSection(&m_TextureManagerCriticalSection);
}

// Takes the pools' textures from their owners (I3D code calls it)
// FUNCTION: LS3DF 0x1007afe0
// FUNCTION: LS3DF11 0x10077e50
void UnloadManagedTextures()
{
    EnterCriticalSection(&m_TextureManagerCriticalSection);
    for (int i = 0; i < NUM_TEXTURE_POOLS; i++) {
        for (int j = m_CreatedTextureList[i].size(); j--; ) {
            if (m_CreatedTextureList[i][j].texture) {
                m_CreatedTextureList[i][j].texture->m_Flags &= ~ITC_LOADED;
                m_CreatedTextureList[i][j].texture = NULL;
            }
        }
    }
    LeaveCriticalSection(&m_TextureManagerCriticalSection);
}
