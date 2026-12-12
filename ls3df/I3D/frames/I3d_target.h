#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// I3D_target::target_flags: what the target does to its frames (names guessed). TARGETF_LOOKAT, the default, turns
// them to it; without it they take the parts of its world matrix the others name.
#define TARGETF_LOOKAT 0x1
#define TARGETF_ROT 0x2
#define TARGETF_POS 0x4
#define TARGETF_SCALE 0x8

// A frame that other frames follow (PS2 I3D_target, 0x154 bytes on PC; I3d_target.cpp): its frames, which are in no
// other target's list (FRMFLAGS_TARGET), turn to it or take its world position, rotation or scale. A target that moved
// goes into UpdateTargetList, whose targets I3D_frame::Update updates once the frames are (UpdateFrames). The member
// names are guesses.
// VTABLE: LS3DF 0x1009cf58
// VTABLE: LS3DF11 0x10099f58
class I3D_target : public I3D_frame {
    // The driver's CreateFrame makes it; the loader (load4ds.cpp) fills its frame list
    friend class I3D_driver;
    friend LS3D_RESULT LoadImage(const char *file_name, const FILETIME *time);
    I3D_target();
    ~I3D_target();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
private:
    virtual void UpdateV();
    virtual void LoadImage();
public:
    // PS2 names
    virtual void __stdcall AddToTarget(I3D_frame *frame);
    virtual LS3D_RESULT __stdcall DeleteFromTarget(I3D_frame *frame);
    virtual void __stdcall SetTargetFlags(uint flags);

    // PS2 names: the target whose list has the frame, NULL if none
    static I3D_target *GetTarget(I3D_frame *frame);
    static void DeleteFromAnyTarget(I3D_frame *frame);
    void UpdateFrames();

private:
    C_list<I3D_frame *> frames;         // 0x140, the frames it moves
    uint target_flags;                  // 0x150, TARGETF_*
};

// SYNTHETIC: LS3DF 0x10059590
// SYNTHETIC: LS3DF11 0x10056c50
// I3D_target::`scalar deleting destructor'

// The destructor the target file's thunk registers for globalTargetList: the sixth $E5 in link order, after the
// portal file's
// SYNTHETIC: LS3DF 0x10059470
// SYNTHETIC: LS3DF11 0x10056b30
// $E5

// I3d_frame.cpp's: the targets to update after the frames (PS2 name)
extern C_list<I3D_target *> UpdateTargetList;

// A frame and a target (PS2 type; the names are guesses): a model's duplication keeps the copies of the frames that had
// a target with their targets, to give the copies the copied targets
struct TARGET_ITEM {
    I3D_frame *frame;
    I3D_target *target;
};
