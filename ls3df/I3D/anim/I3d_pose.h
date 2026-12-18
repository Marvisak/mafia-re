#pragma once

#include "I3D/I3d_common.h"

// I3D_pose::pose_flags (names guessed): what the pose sets
#define POSEF_POS 0x1
#define POSEF_SCALE 0x2
#define POSEF_ROT_ADD 0x4               // rot turns the animation's rotation
#define POSEF_ROT 0x8                   // rot replaces it

// A frame's pose, which a model's or scene's interpolator blends into its animations (PS2 I3D_pose, 0x38 bytes on PC;
// I3d_pose.cpp), reference counted. The PS2's has no vtable; the PC's has its setters, for the game. The member names
// are guesses.
// VTABLE: LS3DF 0x1009c790
// VTABLE: LS3DF11 0x10099790
class I3D_pose {
    // The driver's CreatePose makes it; the interpolator blends by its flags, the set returns its name; both add
    // references
    friend class I3D_driver;
    friend class I3D_interpolator;
    friend class I3D_pose_set;
    I3D_pose();
public:
    ~I3D_pose();

    virtual int __stdcall Release();
    // Insanity3D's names (I3D_anim_pose). Clear unsets all; a setter's NULL pointer unsets its value.
    virtual void __stdcall Clear();
    virtual void __stdcall SetPos(const S_vector *p);
    virtual void __stdcall SetScale(const S_vector *s);
    // A rotation that turns the animation's (POSEF_ROT_ADD), and one that replaces it (POSEF_ROT; the name is a guess)
    virtual void __stdcall SetRot(const S_quat *q);
    virtual void __stdcall SetAbsRot(const S_quat *q);
    // The same from a direction and a roll (PS2 name, the reference's): a name's overloads take its first one's slot in
    // reverse declaration order, so the vtable has the reference's first
    virtual void __stdcall SetDir(const S_vector *dir, float roll);
    virtual void __stdcall SetDir(const S_vector &dir, float roll);
    virtual void __stdcall SetAbsDir(const S_vector &dir, float roll);

    // Names the frame it is for; the pose set's AddPose calls it (the name is its message's)
    void SetName(const char *n);

    // The name of the frame it is for
    const char *GetName() const
    {
        return name ? name : "";
    }

    // Insanity3D's names (its pose has the position's and rotation's). The interpolator reads the values through them,
    // as their inline calls show (I3D_interpolator::Update).
    const S_vector &GetPos1() const
    {
        return pos;
    }

    const S_vector &GetScale1() const
    {
        return scale;
    }

    const S_quat &GetRot1() const
    {
        return rot;
    }

private:
    int ref;                            // 0x04
    char *name;                         // 0x08
    uint pose_flags;                    // 0x0c, POSEF_*
    S_vector pos;                       // 0x10
    S_vector scale;                     // 0x1c
    S_quat rot;                         // 0x28
};

// Poses for several frames (PS2 I3D_pose_set, 0x18 bytes on PC; I3d_pose.cpp), reference counted. The PS2's has no
// vtable. The virtual functions' names are guesses.
// VTABLE: LS3DF 0x1009c7b4
// VTABLE: LS3DF11 0x100997b4
class I3D_pose_set {
    // The driver's CreatePoseSet makes it; the interpolator set walks its poses (SetPose, the blend)
    friend class I3D_driver;
    friend class I3D_IPolSet;
    I3D_pose_set();
    ~I3D_pose_set();

public:
    virtual int __stdcall Release();
    // Keeps the pose, for the frame of the name
    virtual void __stdcall AddPose(I3D_pose *pose, const char *frame_name);
    virtual LS3D_RESULT __stdcall DeletePose(I3D_pose *pose);
    // The name of the frame of a pose, "" past the end
    virtual const char *__stdcall GetPoseLink(int index) const;

private:
    void ReleasePoses();

    int ref;                            // 0x04
    C_list<I3D_pose *> poses;           // 0x08
};
