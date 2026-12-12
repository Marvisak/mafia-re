#pragma once

#include "I3D/I3d_common.h"
#include "I3D/anim/I3d_pose.h"

// The animation options (PS2's and 3.76's type; the enumerators' names are guesses)
enum I3D_ANIMOPTIONS {
    I3DANIMOP_NONE,                     // none given: the animation set's own (SetAnimation)
    I3DANIMOP_ONCE,                     // stops at the end: the sets' default (any value but I3DANIMOP_LOOP)
    I3DANIMOP_LOOP,                     // starts again at the other end
};

// The animations a model or a scene plays at once: the interpolator set's slots (the name is a guess)
#define I3D_MAX_ANIMS 8

// One of the interpolator set's animations (0x1c bytes; the names are guesses)
struct S_ipol_anim {
    I3D_animation_set *set;
    bool on;                            // 0x04
    uint options;                       // 0x08, I3DANIMOP_*, the model's SetAnimOptions
    int time;                           // 0x0c, in ms
    int last_time;                      // 0x10, the time when the interpolators were updated last
    int delta;                          // 0x14, the last tick's, negative backwards
    float blend;                        // 0x18
};

class I3D_IPolSet;

// One animation's keys of an interpolator's frame (0x1c bytes; the names are guesses): the tracks of the animation's
// data (ANIMF_*), each its key times followed by the values. flags is 0 where the animation doesn't move the frame.
struct S_anim_keys {
    const ushort *pos;                  // 0x00
    const ushort *rot;                  // 0x04
    const ushort *scale;                // 0x08
    const ushort *note;                 // 0x0c
    ushort num_pos;                     // 0x10
    ushort num_rot;                     // 0x12
    ushort num_scale;                   // 0x14
    ushort num_note;                    // 0x16
    ushort flags;                       // 0x18, ANIMF_*
};

// Moves one frame by the animations of its set and a pose (PS2 I3D_interpolator, 0xf4 bytes on PC;
// I3d_interpolator.cpp). The PC's has a vtable, for the game (I3D_model::GetInterpolators). The member names are
// guesses.
// VTABLE: LS3DF 0x1009ba58
// VTABLE: LS3DF11 0x10098a58
class I3D_interpolator {
    // The set gives it its frame, its keys and its pose
    friend class I3D_IPolSet;
public:
    I3D_interpolator(I3D_IPolSet *set);
    ~I3D_interpolator();

    // Forgets the keys of one of the set's animations (the name is a guess)
    virtual LS3D_RESULT __stdcall Disable(int index);
    // PS2 names
    virtual void __stdcall SetPose(I3D_pose *const p);
    virtual void __stdcall SetPoseBlend(float blend);

private:
    // PS2 name
    void Update();

    I3D_pose *pose;                     // 0x04
    float pose_blend;                   // 0x08
    S_anim_keys keys[I3D_MAX_ANIMS];    // 0x0c, by the set's animations
public:
    I3D_frame *frame;                   // 0xec
private:
    I3D_IPolSet *ipol_set;              // 0xf0
};

// The animations a scene or a model plays (PS2 I3D_IPolSet, 0xf8 bytes on PC; I3d_interpolator.cpp): an interpolator
// for each frame that an animation or a pose moves
class I3D_IPolSet {
    // The model's and the scene's animation calls set its animations; an interpolator blends by them
    friend class I3D_interpolator;
    friend class I3D_model;
    friend class I3D_scene;
public:
    // Out of line on PS2, inlined on PC
    I3D_IPolSet(I3D_frame *f) : frame(f)
    {
        memset(anims, 0, sizeof(anims));
    }

    ~I3D_IPolSet();

    // PS2 names, in PS2's order
    void Clear();
    void Tick(const int *const times);
    void Tick(int time);
    LS3D_RESULT SetAnimation(I3D_animation_set *set, uint index, float blend, I3D_ANIMOPTIONS options);
    LS3D_RESULT SetPose(I3D_frame *const frame, I3D_pose *pose);
    LS3D_RESULT SetPose(const char *frame_name, I3D_pose *pose);
    LS3D_RESULT SetPose(I3D_pose_set *const set);
    void SetPoseBlend(float blend);
    LS3D_RESULT SetPoseBlend(float blend, I3D_pose_set *const set);
    float GetPoseBlend() const;
    void ResetAllPoses();
private:
    void m_releaseUnusedInterpolators();
    I3D_interpolator *GetFrameInterpolator(I3D_frame *const frm);
    I3D_interpolator *GetFrameInterpolator(const char *frame_name);

    I3D_frame *frame;                   // the model or scene
    bool changed;                       // 0x04, an animation's blend or time was set
    S_ipol_anim anims[I3D_MAX_ANIMS];   // 0x08
    C_list<I3D_interpolator *> interpolators; // 0xe8
};
