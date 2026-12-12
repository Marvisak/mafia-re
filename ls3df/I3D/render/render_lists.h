#pragma once

#include "I3D/I3d_common.h"
#include "I3D/mesh/I3d_mesh.h"

// RENDER_FG_HELP_STRUCT::sort_value (Insanity3D's PRIM_SORT_ prefix, its values differ). The queue sorts ascending:
// the opaque face groups first, by texture, then the transparent ones, drawn from the last (the farthest first).
#define PRIM_SORT_ALPHA 0x80000000      // transparent, by distance
#define PRIM_SORT_CKEY_ALPHA 0x40000000 // opaque and color-keyed (MATF_CKEY_ALPHA): after the plain opaque ones
#define PRIM_SORT_DIST_MASK 0x3fffffff  // the transparent ones' distance
#define PRIM_SORT_MAT_MASK 0x7fff       // the opaque ones' texture uid (the lit objects' lightmap's above it, << 15)

// A face group to render, as the visuals' m_AddFGroups queue them for their m_RenderFGroup (PS2 name, 0x20 bytes on PC)
struct RENDER_FG_HELP_STRUCT {
    I3D_visual *vis;
    uint sort_value;                    // 0x04, PRIM_SORT_ALPHA | the distance for the transparent ones, else the
                                        // texture's uid (PRIM_SORT_CKEY_ALPHA | it for MATF_CKEY_ALPHA), 0 untextured
                                        // (Insanity3D's name)
    uint clip;                          // 0x08, the frame's FRMFLAGS_CLIP
    int first;                          // 0x0c, the particles' renderer's: its group's first entry in the sorted order
    I3D_face_group *fg;                 // 0x10
    I3D_sector *sector;                 // 0x14, lit by
    ITexture *texture;                  // 0x18
    union {
        ITexture *env_texture;          // 0x1c
        uint num;                       // 0x1c, the particles' renderer's: its group's number of particles
    };
};

// A list of data to sort by their keys (PS2 C_sort_list<int>, with these three members; the names and the functions
// are H&D Deluxe's C_sort_list's, an earlier relative): it doubles when it is full, and Reserve makes room for n
// entries, dropping the ones it has. RadixSort32 sorts it.
template<class T>
class C_sort_list {
public:
    sort_entry_32 *base;
    uint res_num;                       // 0x04, the entries base has room for
    uint count;                         // 0x08

    C_sort_list() : base(NULL), res_num(0), count(0) {}

    ~C_sort_list()
    {
        delete[] base;
        base = NULL;
        res_num = 0;
        count = 0;
    }

private:
    bool ReAllocate(uint new_res)
    {
        sort_entry_32 *new_base = new sort_entry_32[new_res];
        if (!new_base)
            return false;
        memcpy(new_base, base, count * sizeof(sort_entry_32));
        res_num = new_res;
        delete[] base;
        base = new_base;
        return true;
    }

public:
    void Reserve(uint n)
    {
        if (n > res_num) {
            if (base)
                delete[] base;
            base = new sort_entry_32[n];
            if (base)
                res_num = n;
        }
    }

    bool Add(const T &t, uint sort_value)
    {
        if (count == res_num && !ReAllocate(res_num * 2))
            return false;
        base[count].sort_value = sort_value;
        base[count].data = (uint)t;
        count++;
        return true;
    }

    void Clear()
    {
        count = 0;
    }

    // The first num entries, all with 0
    void Sort(uint num = 0)
    {
        RadixSort32(base, num ? Min(count, num) : count);
    }

    T &operator[](int i)
    {
        return (T &)base[i].data;
    }
};

// The out-of-line copy of ReAllocate the linker kept, the particles' file's in the original
// TEMPLATE: LS3DF 0x10041770
// TEMPLATE: LS3DF11 0x1003f7f0
// C_sort_list<int>::ReAllocate

// What the rendering gives the visuals' m_AddFGroups (PS2 name; the PC's members differ). Its constructor is out of line
// in render.cpp. Aligned to 16 bytes, as PS2's is (its cam_pos is a VU vector): the functions that inline Clear on it,
// render.cpp's Render and BuildAllVBuffers, get the Processor Pack's aligned frames, an ebp frame without ebx (there is
// nothing on the stack to align, so without the and esp). Aligned to 8 they compile the same.
struct __declspec(align(16)) ADD_FG_HELP_STRUCT {
    S_vector cam_pos;                   // 0x00, the camera's position
    uint unknown_0c;
    I3D_camera *camera;                 // 0x10, pCurrentCamera
    I3D_sector *sector;                 // 0x14, the visual's
    I3D_scene *scene;                   // 0x18
    C_list<RENDER_FG_HELP_STRUCT> fgroups; // 0x1c, the face groups to render
    C_sort_list<int> sort;              // 0x2c, the face groups' indices, which the rendering sorts and draws in order
    int num_opaque;                     // 0x38, counts the face groups queued: these come first in the sorted order
    int num_transparent;                // 0x3c, and these after them, drawn from the last

    // FUNCTION: LS3DF 0x100659a0
    // FUNCTION: LS3DF11 0x10062c80
    ADD_FG_HELP_STRUCT() : fgroups(0x400)
    {
        unknown_0c = 0;
    }

    // Empties the queue (the name is a guess)
    void Clear()
    {
        num_opaque = 0;
        num_transparent = 0;
        fgroups.reset();
        sort.Clear();
    }
};

// SYNTHETIC: LS3DF 0x10061da0
// SYNTHETIC: LS3DF11 0x1005f010
// ADD_FG_HELP_STRUCT::~ADD_FG_HELP_STRUCT

// A particle visual queued for the particles' renderer, with its key (PC only, the names are guesses)
struct S_particle_item {
    I3D_visual *vis;
    uint sort_value;                    // 0x04, the particle's sort_group << 16, with PARTF_ALPHA_MASK or'd with its
                                        // sort_dist
};

// The particle visuals the rendering queues (VisualProc) for the particles' renderer, which sorts and renders them
// (PC only, the names are guesses). Its constructor is out of line in render.cpp.
struct ADD_PRTE_HELP_STRUCT {
    C_list<S_particle_item> visuals;    // 0x00
    C_sort_list<int> sort;              // 0x10, visuals' indices
    uint unknown_1c;                    // nothing references it

    // FUNCTION: LS3DF 0x100659d0
    // FUNCTION: LS3DF11 0x10062cb0
    ADD_PRTE_HELP_STRUCT() : visuals(0x2000) {}

    void Clear()
    {
        visuals.reset();
        sort.Clear();
    }
};

// SYNTHETIC: LS3DF 0x10061e00
// SYNTHETIC: LS3DF11 0x1005f070
// ADD_PRTE_HELP_STRUCT::~ADD_PRTE_HELP_STRUCT

// A vertex of a shadow's or a projector's receivers (0x18 bytes, D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1; the name is
// a guess)
struct S_shadow_vertex {
    S_vector pos;                       // in world space
    uint color;                         // the shadow's or projector's color, faded with the depth
    float u, v;                         // in the texture
};
