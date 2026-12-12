#pragma once

#include "I3D/I3d_common.h"

// I3D_material::flags (names guessed). The loader reads them from the file, and LoadImage makes the texture's
// ITexture::Create flags from them (MATF_LOD0 to MATF_IMAGE_ALPHA).
#define MATF_ENVMAP_SCALE 0xff          // with MATF_ENVMAP, divides its level's env_scale (SetEnvTile; 1 by default)
#define MATF_ENVMAP_BLEND 0x700         // how the environment map is blended (ENVBLEND_*, I3D_object::m_RenderFGroup)
#define MATF_LOD0 0x800                 // the objects render the face group from their first lod; its texture is the
                                        // texture manager's (ITC_MANAGED), cleared where there is none
#define MATF_ENVMAP_MODE 0x7000         // with MATF_ENVMAP, a level's MESHF_ENVMAP_MODE value
#define MATF_KEEP_PIXELS 0x8000         // ITC_KEEP_PIXELS
#define MATF_ADDRESS_U_CLAMP 0x10000    // the texture is clamped, not wrapped
#define MATF_ADDRESS_V_CLAMP 0x20000
#define MATF_TEXTURE 0x40000            // texture is used; gives its level MESHF_TEXTURE
#define MATF_ENVMAP 0x80000             // env_texture is used; gives its level MESHF_ENVMAP
#define MATF_TRUECOLOR 0x100000         // ITC_TRUECOLOR (also with RS_TEXTURETRUECOLOR)
#define MATF_NO_DXT 0x200000            // no ITC_DXT where RS_TEXTURECOMPRESS asks for it
#define MATF_FULL_SIZE 0x400000         // no ITC_HALF where RS_TEXTURELOWDETAIL asks for it
#define MATF_MIPMAP 0x800000            // ITC_MIPMAP, with RS_LOADMIPMAP
#define MATF_IMAGE_ALPHA 0x1000000      // the alpha is the image's own (ITC_ALPHA), not a second image's
#define MATF_ANIM_ALPHA 0x2000000       // an animated material's alpha images are numbered like its images
#define MATF_ANIMATED 0x4000000         // UpdateTexture picks the frame
#define MATF_KEEP_DIFFUSE 0x8000000     // textured, the lights still take the diffuse color: gives its level
                                        // MESHF_KEEP_DIFFUSE (after Insanity3D's loader's keep_diffuse)
#define MATF_TWO_SIDED 0x10000000       // not culled
// The last three are Insanity3D's names for the same roles (its values differ)
#define MATF_CKEY_ALPHA 0x20000000      // alpha tested against m_AlphaRefValue
#define MATF_TXT_ALPHA 0x40000000       // the texture has alpha: blended (I3D_driver::m_GetSysIconFromRes sets it)
#define MATF_ADD_MODE 0x80000000        // blended additively

// MATF_ENVMAP_BLEND's and MATF_ENVMAP_MODE's place
#define MATF_ENVMAP_BLEND_SHIFT 8
#define MATF_ENVMAP_MODE_SHIFT 12
// MATF_ENVMAP_BLEND's values, as SetEnvTexture and SetEnvType take them (the names are guesses, after the color ops
// they blend with; 3 to 5 take a second pass without HWCAPS_SINGLEPASS), and in place
#define ENVBLEND_FACTOR 1               // by env_alpha (D3DTOP_BLENDFACTORALPHA)
#define ENVBLEND_ALPHA 2                // by the texture's alpha (D3DTOP_BLENDCURRENTALPHA)
#define ENVBLEND_MODULATE 3
#define ENVBLEND_MODULATE2X 4           // m_Modulate2X
#define ENVBLEND_ADD 5
#define MATF_ENVBLEND_FACTOR 0x100
#define MATF_ENVBLEND_ALPHA 0x200
#define MATF_ENVBLEND_MODULATE 0x300
#define MATF_ENVBLEND_MODULATE2X 0x400
#define MATF_ENVBLEND_ADD 0x500

// A material (PS2 I3D_material, 0x40 bytes on PC), reference counted. I3d_material.cpp; the animated one is in
// I3D/mesh/I3d_anim_material.h. Every function is virtual on PC, where PS2's set the colors directly. Names are
// PS2's unless noted.
// VTABLE: LS3DF 0x1009bea0
// VTABLE: LS3DF11 0x10098ea0
class I3D_material {
    // The driver's CreateMaterial makes it
    friend class I3D_driver;
protected:
    I3D_material();

public:
    virtual int __stdcall Release();
    // Each returns I3D_OK
    virtual LS3D_RESULT __stdcall SetAmbient(const S_vector &color);
    virtual LS3D_RESULT __stdcall SetDiffuse(const S_vector &color);
    virtual LS3D_RESULT __stdcall SetEmissive(const S_vector &color);
    virtual LS3D_RESULT __stdcall SetAlpha(float a);
    virtual LS3D_RESULT __stdcall SetTexture(ITexture *texture);
    // Makes this material a copy of mat
    virtual LS3D_RESULT __stdcall Duplicate(I3D_material *const mat);
    // Sets MATF_TWO_SIDED (Insanity3D's name, whose version takes a bool)
    virtual LS3D_RESULT __stdcall Set2Sided();
    // An animated material's frame. Empty here: the copy the original kept is the scene file's (0x1004e970).
    virtual void __stdcall UpdateTexture()
    {
    }
    // The same for the environment map
    virtual void __stdcall UpdateEnvTexture()
    {
    }
    // Overloads share the slot of the first one, in reverse order: the second is slot 10, this one slot 11
    virtual LS3D_RESULT __stdcall SetEnvTexture(ITexture *texture);
    // The environment map, with its MATF_ENVMAP_BLEND and MATF_ENVMAP_MODE values and env_alpha; a NULL texture
    // clears MATF_ENVMAP
    virtual LS3D_RESULT __stdcall SetEnvTexture(ITexture *texture, uint blend, uint mode, float a);
    // PC only (the names are guesses, after Insanity3D's IsCkey)
    // FUNCTION: LS3DF 0x1002cd80
    // FUNCTION: LS3DF11 0x1002c080
    virtual uint __stdcall IsCkey() const
    {
        return flags & MATF_CKEY_ALPHA;
    }
    // FUNCTION: LS3DF 0x1002cd90
    // FUNCTION: LS3DF11 0x1002c090
    virtual uint __stdcall IsAnim() const
    {
        return flags & MATF_ANIMATED;
    }
    virtual LS3D_RESULT __stdcall SetEnvType(uint type);
    virtual LS3D_RESULT __stdcall SetEnvMode(uint mode);
    // PC only (the name is a guess): MATF_ENVMAP_SCALE
    virtual LS3D_RESULT __stdcall SetEnvTile(uint scale);
    // Without PS2's clamp. The linker folds it with ISND_3Dlistener::SetDistanceFactor, whose copy the original kept.
    virtual LS3D_RESULT __stdcall SetEnvAlpha(float a);
protected:
    virtual ~I3D_material();

public:
    // The material's part of the 4ds file: the colors, the textures' names. The loader calls it (load4ds.cpp).
    void LoadImage();

    int ref;                            // 0x04
    uint flags;                         // 0x08, MATF_*
    ITexture *texture;                  // 0x0c
    ITexture *env_texture;              // 0x10
    S_vector ambient;                   // 0x14
    S_vector diffuse;                   // 0x20
    S_vector emissive;                  // 0x2c
    float alpha;                        // 0x38, 1.0 opaque
    float env_alpha;                    // 0x3c, the environment map's blend factor (MATF_ENVMAP_BLEND 1)

    void AddRef()
    {
        ref++;
    }

    // The name is a guess
    uint GetFlags() const
    {
        return flags;
    }

    // The name is a guess
    // FUNCTION: LS3DF 0x1002acc0
    // FUNCTION: LS3DF11 0x10029b00
    const float &GetAlpha() const
    {
        return alpha;
    }

    ITexture *GetTexture()
    {
        if (flags & MATF_ANIMATED)
            UpdateTexture();
        return texture;
    }

    ITexture *GetEnvTexture()
    {
        if (flags & MATF_ANIMATED)
            UpdateEnvTexture();
        return env_texture;
    }
};

// SYNTHETIC: LS3DF 0x1002ae80
// SYNTHETIC: LS3DF11 0x1002a170
// I3D_material::`scalar deleting destructor'
