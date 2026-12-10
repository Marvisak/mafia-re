#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// A light's type (PS2 type; the values are Insanity3D's I3DLIGHT_*, whose order the PC's lighting code agrees with)
enum I3D_LIGHTTYPE {
    I3DLIGHT_NULL,
    I3DLIGHT_POINT,
    I3DLIGHT_SPOT,
    I3DLIGHT_DIRECTIONAL,
    I3DLIGHT_AMBIENT,
    I3DLIGHT_FOG,
    I3DLIGHT_POINTAMBIENT,
    I3DLIGHT_POINTFOG,
    I3DLIGHT_LAYEREDFOG,                // only the shadows know it: it adds to their lights' sum as a point light
                                        // does, but never gives their direction (Insanity3D's name for the value)
};

// I3D_light::mode: what the light lights (Insanity3D's names; PrepareLights is given the first, the lightmaps' code
// tests the second)
#define I3DLIGHTMODE_VERTEX 0x1
#define I3DLIGHTMODE_LIGHTMAP 0x2
#define I3DLIGHTMODE_DYNAMIC_SHADOW 0x8 // the shadows (I3D_shadow) take it (the name is a guess)
#define I3DLIGHTMODE_DYNAMIC_LM 0x10    // lights the lit objects' lightmapped levels per vertex, over their lightmaps
                                        // (I3D_lit_object::m_AddFGroups; Insanity3D's name for the same role, its value
                                        // is 8)
#define I3DLIGHTMODE_SHADOW 0x20        // the lightmaps test rays to the light (the name is a guess)
#define I3DLIGHTMODE_LIGHTNESS 0x40     // taken by I3D_scene::GetLightness (the name is a guess)
#define I3DLIGHTMODE_DEFAULT 0xff6b     // a new light's: every bit but 0x4, 0x10 and 0x80

#ifdef I3D_FULL
class I3D_object;
class lod;
#endif

// A light (PS2 I3D_light, 0x1f0 bytes on PC; I3d_light.cpp). The PC's has only PS2's diffuse color and one power: its
// virtual functions are PS2's in PS2's order without the specular, ambient and attenuation setters and SetFogRange
// (SetRange takes both ranges, as Insanity3D's), SetDiffuse's overloads in reverse, as MSVC orders them. Member names
// are Insanity3D's where the roles agree (ltype, power, cone_in, cone_out, inner_cos, outer_cos), the others are
// guesses. UpdateV computes the world values from the others; the setters compute the ones they change themselves.
// VTABLE: LS3DF 0x1009bc88
// VTABLE: LS3DF11 0x10098c88
class I3D_light : public I3D_frame {
    // The driver, the scene, a sector and the shadows light by its world values, as the vertex lighting does
    // (T_l.cpp)
    friend class I3D_driver;
    friend class I3D_scene;
    friend class I3D_sector;
    friend class I3D_shadow;
#ifdef I3D_FULL
    friend bool PrepareLights(uchar *dst, uint dst_stride, I3D_mesh_level *level, const uchar *src, uint src_stride,
        I3D_object *obj, const S_matrix &m, uint mode, bool force, lod *rec);
    friend void VertexLightingProcess(S_vector &out, S_vector pos, S_vector normal, I3D_material *mat,
        I3D_scene *scene, uint flags, bool *inside, I3D_frame *frm, int x);
    friend void FogProcess(uchar *dst, const float *src, uint stride, uint count, I3D_light *light, int mode);
#endif
public:
    I3D_light();
    ~I3D_light();

    virtual void __stdcall SetOn(bool on);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *frame);
    virtual void UpdateV();
    virtual void LoadImage();
    // PS2 names (SetDiffusePower is Insanity3D's SetPower)
    virtual void __stdcall SetLightType(I3D_LIGHTTYPE type);
    virtual void __stdcall SetDiffuse(const S_vector &color);
    virtual void __stdcall SetDiffuse(float r, float g, float b);
    virtual void __stdcall SetDiffusePower(float power);
    virtual void __stdcall SetMode(uint mode);
    virtual void __stdcall SetRange(float near1, float far1);
    virtual void __stdcall SetCone(float inner, float outer);

    C_list<I3D_sector *> sectors;       // 0x140, the sectors it lights (Insanity3D's light_sectors)
private:
    // LoadImage reads the members from mode to cone_out
    uint mode;                          // 0x150, I3DLIGHTMODE_*
public:
    I3D_LIGHTTYPE ltype;                // 0x154
private:
    float power;                        // 0x158
    S_vector diffuse;                   // 0x15c, SetDiffuse's
public:
    float near_range, far_range;        // 0x168, a point light fades out between them (GetLightness); a fog's
                                        // density is near_range
private:
    float cone_in, cone_out;            // 0x170, the spot's cone angles
    S_vector w_pos;                     // 0x178, in world space
    S_vector w_dir;                     // 0x184, in world space
    S_vector color;                     // 0x190, the power applied
    float range_n;                      // 0x19c
    float outer_cos;                    // 0x1a0, of the spot's cone
    uchar unknown_1a4[0xc];
    float inner_cos;                    // 0x1b0
    uchar unknown_1b4[0xc];
    float cone_scale;                   // 0x1c0, 1 / (inner_cos - outer_cos)
    uchar unknown_1c4[0xc];
    float range_f;                      // 0x1d0
    float range_delta;                  // 0x1d4, range_f - range_n
    float range_f_2;                    // 0x1d8, its square
    float cone_radius;                  // 0x1dc, of the sphere around the spot's cone, unscaled
    I3D_bsphere bsphere;                // 0x1e0, what a spot lights
};

// SYNTHETIC: LS3DF 0x10020740
// SYNTHETIC: LS3DF11 0x10020270
// I3D_light::`scalar deleting destructor'
