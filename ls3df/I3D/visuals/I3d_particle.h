#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_billboard.h"

// I3D_part_element_base::part_flags (names guessed). The blend is one of the first three bits: the game sets 1 << its blend.
#define PARTF_OPAQUE 0x1                // rendered opaque while not faded, else blended
#define PARTF_ALPHA 0x2                 // with PARTF_OPAQUE (PARTF_ALPHA_MASK): blended by alpha (else added), sort_dist
                                        // in the rendering's key
#define PARTF_ALPHA_MASK 0x3
#define PARTF_ADD 0x4                   // added, what the renderers do without PARTF_ALPHA_MASK, so nothing tests it
                                        // (the emitter's default, the game's blend 2)
#define PARTF_ON 0x100                  // in every default (the base's constructor, the emitter's Reset, the game's
                                        // particles and emitters, 3.76's); nothing tests it (the name is a guess)
#define PARTF_MESH 0x200                // the particles' renderer draws the mesh, else a quad
#define PARTF_RENDERER 0x600            // queued for the particles' renderer (VisualProc)

// The particles (PC only, 0x284 and 0x310 bytes; I3d_particle.cpp), named after VisualType2String's
// I3D_VISUAL_PART_BASE and I3D_VISUAL_PART_ELEMENT: billboards of one color, which turn to the camera only with
// billboard set. The rendering queues them for the particles'
// renderer with a key from sort_group and sort_dist (VisualProc), or renders them itself. An element is an emitter's
// particle, which moves, turns, grows and fades over its life. The names but the classes' are guesses.
// VTABLE: LS3DF 0x1009c660 I3D_frame
// VTABLE: LS3DF11 0x10099660 I3D_frame
// VTABLE: LS3DF 0x1009c650 I3D_void_interface
// VTABLE: LS3DF11 0x10099650 I3D_void_interface
class I3D_part_element_base : public I3D_billboard {
    // The driver's CreateVisual makes it; the particles' renderer reads the color through a macro of its own
    friend class I3D_driver;
    friend class I3D_particle_element_render;
protected:
    I3D_part_element_base();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void __stdcall SetSpace(bool world);
    virtual void m_AddFGroups();
    virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *help);
    // The sector it is lit by, else the rendering's
    // FUNCTION: LS3DF 0x100417d0
    // FUNCTION: LS3DF11 0x1003f850
    virtual void __stdcall SetSector(I3D_sector *s)
    {
        sector = s;
    }
    // FUNCTION: LS3DF 0x100417f0
    // FUNCTION: LS3DF11 0x1003f870
    virtual I3D_sector *__stdcall GetSector()
    {
        return sector;
    }

    // The game's (the names are ours). The setters set the value and have m_AddFGroups write the colors again: inline
    // methods, the game loads the visual once for both stores, where written out it loads it again for the flags.
    const float &GetTransparency() const
    {
        return transparency;
    }

    void SetPartTransparency(float t)
    {
        transparency = t;
        vis_flags |= VISF_COLOR_CHANGED;
    }

    void SetBillboard(bool b)
    {
        billboard = b;
        vis_flags |= VISF_COLOR_CHANGED;
    }

    // For the game's particles, which set both, and the engine's code outside the class (the names are guesses)
    void SetSortGroup(ushort v) { sort_group = v; }
    void SetPartFlags(uint v) { part_flags = v; }
    const ushort &GetSortGroup() const { return sort_group; }
    const uint &GetPartFlags() const { return part_flags; }

protected:
    ushort sort_group;                  // 0x268, the high word of the rendering's key
    uint part_flags;                    // 0x26c, PARTF_*
    S_vector color;                     // 0x270
    bool billboard;                     // 0x27c, turned to the camera
private:
    I3D_sector *sector;                 // 0x280
};

// SYNTHETIC: LS3DF 0x10040740
// SYNTHETIC: LS3DF11 0x1003ea30
// I3D_part_element_base::`scalar deleting destructor'

// The implicit destructor, a jump to the billboard's
// SYNTHETIC: LS3DF 0x10040760
// SYNTHETIC: LS3DF11 0x1003ea50
// I3D_part_element_base::~I3D_part_element_base

// VTABLE: LS3DF 0x1009c5b8 I3D_frame
// VTABLE: LS3DF11 0x100995b8 I3D_frame
// VTABLE: LS3DF 0x1009c5a4 I3D_void_interface
// VTABLE: LS3DF11 0x100995a4 I3D_void_interface
class I3D_part_element : public I3D_part_element_base {
    // The driver's CreateVisual makes it; the emitter sets up each element it emits
    friend class I3D_driver;
    friend class I3D_emitor;
    I3D_part_element();
    ~I3D_part_element();

public:
    virtual void __stdcall Tick(int time);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);

private:
    I3D_emitor *emitor;                 // 0x284, which created it, until it dies
    uint life;                          // 0x288
    int life_max;                       // 0x28c, the emitter's longest
    uint unknown_290;                   // 0x290, 0 from the constructor, copied by Duplicate; nothing reads it
    S_vector dir_start;                 // 0x294, the start velocity's direction
    S_vector dir_end;                   // 0x2a0, the end velocity's
    S_vector dir;                       // 0x2ac, where it heads, dir_end strayed
    uint dir_time;                      // 0x2b8, the emitter's PP_DIR_TIME
    uint dir_time_rnd;                  // 0x2bc
    float dir_time_stray;               // 0x2c0
    float rot_speed;                    // 0x2c4, per ms
    float speed_start;                  // 0x2c8
    float speed_end;                    // 0x2cc
    uint fade_in;                       // 0x2d0, ms
    uint fade_out;                      // 0x2d4
    float grow;                         // 0x2d8, per ms
    S_vector color_start;               // 0x2dc
    S_vector color_end;                 // 0x2e8
    S_vector dir_prev;                  // 0x2f4, where it headed before dir
    int age;                            // 0x300
    float speed;                        // 0x304
    int dir_period;                     // 0x308, until it strays again, 0 never
    int dir_counter;                    // 0x30c
};

// SYNTHETIC: LS3DF 0x1003fbe0
// SYNTHETIC: LS3DF11 0x1003ded0
// I3D_part_element::`scalar deleting destructor'
