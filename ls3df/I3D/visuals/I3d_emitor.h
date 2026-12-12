#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// I3D_emitor's parameters (PS2 type; PS2's emitter is another design, so the names are guesses after their roles).
// The times are in ms, the angles in radians, the rates per second.
enum PARTICLE_PARAM {
    PP_EMIT_TIME,                       // the time between two particles
    PP_EMIT_TIME_RND,                   // a random part of it
    PP_LIFE_TIME,                       // a particle's life
    PP_LIFE_TIME_RND,
    PP_GROW_1,                          // a particle's scale grows by a rate between these two
    PP_GROW_2,
    PP_POS_RND,                         // the size of the box around the emitter a particle starts in
    PP_DIR_RND,                         // how far its end direction strays
    PP_DIR_TIME,                        // the time after which it strays again, 0 never
    PP_DIR_TIME_RND,
    PP_DIR_TIME_STRAY,                  // how far it strays then
    PP_FADE_IN,                         // the part of its life it fades in over
    PP_FADE_OUT,                        // the part of its life after which it fades out
    PP_VELOCITY_X,                      // its velocity at its start
    PP_VELOCITY_Y,
    PP_VELOCITY_Z,
    PP_VELOCITY_END_X,                  // and at its end
    PP_VELOCITY_END_Y,
    PP_VELOCITY_END_Z,
    PP_FLAGS,                           // the particles' part_flags: their blend bits and PARTF_RENDERER
    PP_MAX_PARTICLES,                   // the emitter switches itself off after so many, 0 never; turns it on
    PP_VELOCITY_WORLD,                  // the velocities are in world space, not turned with the emitter
    PP_VELOCITY_END_WORLD,
    PP_PRE_TICK,                        // a time to run the emitter for at once
    PP_ROT_SPEED_1,                     // a particle turns at a speed between these two
    PP_ROT_SPEED_2,
    PP_SCALE,                           // a particle's scale, times the emitter's
    PP_UNUSED_27,
    PP_BILLBOARD,                       // the particles turn to the camera
    PP_COLOR,                           // their color at their start (a pointer to an S_vector)
    PP_COLOR_END,                       // and at their end
    PP_OMNI_SECTOR,                     // they go into the scene's omni sector, not the emitter's sector
    PP_ROT_AXIS,                        // their billboards' rot_axis
    PP_AXIS_MODE,                       // and axis_mode
    PP_LAST,
};

class I3D_part_element;

// A particle emitter (PS2 I3D_emitor, 0x1f8 bytes on PC; I3d_particle.cpp): a frame that creates a particle
// (I3D_part_element) with its mesh every so often in its sector, which the particle leaves when it dies. Its
// parameters are SetParam's. PS2's is another design (its particles are its own elements in a vertex buffer), so
// all but the class's and SetParam's names are guesses.
// VTABLE: LS3DF 0x1009c538
// VTABLE: LS3DF11 0x10099538
class I3D_emitor : public I3D_frame {
    // The driver's CreateFrame makes it
    friend class I3D_driver;
    I3D_emitor();
    ~I3D_emitor();

public:
    virtual void __stdcall Tick(int time);
    virtual void __stdcall SetOn(bool on);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
private:
    virtual void LoadImage();
public:
    // The mesh of the particles it creates (PS2 SetTexture's slot)
    virtual void __stdcall SetMesh(I3D_mesh_object *const m);
    virtual LS3D_RESULT __stdcall SetParam(PARTICLE_PARAM param, uint value);
    virtual uint __stdcall GetParam(PARTICLE_PARAM param) const;
    // The parameters' defaults
    virtual void __stdcall Reset();
    // Kills its particles (PS2 name)
    virtual void __stdcall KillElements();
    // Ticks its particles
    virtual void __stdcall TickElements(int time);
    // Switches its particles on or off
    virtual void __stdcall SetOnElements(bool on);

private:
    ushort id;                          // 0x140, from the driver: the particles' sort_group with PARTF_RENDERER
    uint part_flags;                    // 0x144, PP_FLAGS
public:
    I3D_mesh_object *mesh;              // 0x148, its particles' (I3D_object::Duplicate)
    C_list<I3D_part_element *> elements; // 0x14c, the living particles it created
private:
    uint time;                          // 0x15c, since the last particle
    uint emit_time;                     // 0x160, until the next one
    int num_emitted;                    // 0x164
    I3D_sector *sector;                 // 0x168, the first sector above it, where the particles go
    uint p_emit_time;                   // 0x16c, the parameters: PP_EMIT_TIME
    uint p_emit_time_rnd;               // 0x170
    uint p_life_time;                   // 0x174
    uint p_life_time_rnd;               // 0x178
    float p_scale;                      // 0x17c
    float p_grow_1;                     // 0x180
    float p_grow_2;                     // 0x184
    float p_pos_rnd;                    // 0x188
    float p_dir_rnd;                    // 0x18c
    float p_fade_in;                    // 0x190
    float p_fade_out;                   // 0x194
    uint p_dir_time;                    // 0x198
    uint p_dir_time_rnd;                // 0x19c
    float p_dir_time_stray;             // 0x1a0
    S_vector p_velocity;                // 0x1a4
    S_vector p_velocity_end;            // 0x1b0
    int p_max_particles;                // 0x1bc
    uchar p_velocity_world;             // 0x1c0
    uchar p_velocity_end_world;         // 0x1c1
    float p_rot_speed_1;                // 0x1c4
    float p_rot_speed_2;                // 0x1c8
    uint p_pre_tick;                    // 0x1cc
    bool p_billboard;                   // 0x1d0
    S_vector p_color;                   // 0x1d4
    S_vector p_color_end;               // 0x1e0
    bool p_omni_sector;                 // 0x1ec
    uint p_rot_axis;                    // 0x1f0
    int p_axis_mode;                    // 0x1f4
};

// SYNTHETIC: LS3DF 0x1003df00
// SYNTHETIC: LS3DF11 0x1003c1f0
// I3D_emitor::`scalar deleting destructor'
