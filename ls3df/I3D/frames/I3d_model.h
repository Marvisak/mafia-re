#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"
#include "I3D/anim/I3d_pose.h"
#include "I3D/anim/I3d_interpolator.h"

// A hierarchy of frames loaded from a file, which it owns, and its animations (PS2 I3D_model, 0x158 bytes on PC)
// VTABLE: LS3DF 0x1009c160
// VTABLE: LS3DF11 0x10099160
class I3D_model : public I3D_frame {
    // The driver's CreateFrame makes it
    friend class I3D_driver;
    I3D_model();

public:
    virtual LS3D_RESULT __stdcall Open(const char *name, uint flags, I3D_LOAD_CB_PROC *cb, void *context);
    virtual void __stdcall Close();
    virtual void __stdcall AddFrame(I3D_frame *frame);
    virtual LS3D_RESULT __stdcall DeleteFrame(I3D_frame *frame);
    virtual LS3D_RESULT __stdcall SetAnimation(I3D_animation_set *set, uint index, float blend, I3D_ANIMOPTIONS options);
    virtual I3D_animation_set *__stdcall GetAnimationSet(uint index) const;
    virtual void __stdcall StopAnimation(uint index);
    virtual void __stdcall StartAnimation(uint index);
    virtual LS3D_RESULT __stdcall SetAnimBlend(uint index, float blend);
    virtual float __stdcall GetAnimBlend(uint index) const;
    virtual LS3D_RESULT __stdcall SetAnimTime(uint index, int time);
    virtual int __stdcall GetAnimTime(uint index) const;
    virtual LS3D_RESULT __stdcall SetAnimOptions(uint index, I3D_ANIMOPTIONS options);
    virtual I3D_ANIMOPTIONS __stdcall GetAnimOptions(uint index) const;
    virtual bool __stdcall AnimIsOn(uint index) const;
    virtual void __stdcall Tick(int time);
    virtual void __stdcall Tick(const int *const times);
    // A name's new overloads take its first one's slot in reverse declaration order: the vtable has SetPose(I3D_pose_set
    // *) and SetPoseBlend(float, I3D_pose_set *) first
    virtual LS3D_RESULT __stdcall SetPose(I3D_frame *const frame, I3D_pose *pose);
    virtual LS3D_RESULT __stdcall SetPose(const char *frame_name, I3D_pose *pose);
    virtual LS3D_RESULT __stdcall SetPose(I3D_pose_set *const set);
    virtual LS3D_RESULT __stdcall SetPoseBlend(float blend);
    virtual LS3D_RESULT __stdcall SetPoseBlend(float blend, I3D_pose_set *const set);
    virtual float __stdcall GetPoseBlend() const;
    virtual void __stdcall ResetAllPoses();
    virtual int __stdcall NumInterpolators() const;
    virtual I3D_interpolator *const *__stdcall GetInterpolators() const;
    virtual LS3D_RESULT __stdcall DuplicateHierarchy(I3D_model *const model);
    virtual LS3D_RESULT __stdcall SetName(const char *new_name);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
private:
    virtual ~I3D_model();

    // Gives the frames the model's name, or their own if it has none
    LS3D_RESULT SetName();

public:
    // Insanity3D's name; the game's, defined behind the class
    const char *GetFileName() const;

    C_list<I3D_frame *> frames;         // 0x140, the frames it owns
    I3D_IPolSet *ipol_set;              // 0x150
    char *file_name;                    // 0x154, Open's, with a reference count in the int before it: the copies share
                                        // it
};

// FUNCTION: GAME 0x47adc0
inline const char *I3D_model::GetFileName() const
{
    return file_name ? file_name : "";
}

// SYNTHETIC: LS3DF 0x10033460
// SYNTHETIC: LS3DF11 0x10032430
// I3D_model::`scalar deleting destructor'

// The destructors the model file's thunks register for DuplTargetList and DuplShadowList (by name: see the scene's)
// SYNTHETIC: LS3DF11 0x10032b90
// $E14

// SYNTHETIC: LS3DF 0x10033b80
// $E14

// SYNTHETIC: LS3DF11 0x10032be0
// $E19

// SYNTHETIC: LS3DF 0x10033bd0
// $E19
