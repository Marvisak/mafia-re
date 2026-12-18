#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

class I3D_singlemesh;

// I3D_joint::joint_flags (names guessed)
#define JOINTF_LOADED 0x1               // bone_matrix and index came from the file (LoadImage)
#define JOINTF_BONE_WMAT_VALID 0x4      // bone_wmatrix is up to date: 3.76's GetBoxWorldMatrix tests it
#define JOINTF_BBOX_VALID 0x8           // cleared when the joint moves, tested nowhere (H&D's name; a guess)
#define JOINTF_JMAT_VALID 0x10          // joint_matrix is up to date (PS2's GetJointMatrix tests the same bit)

// A bone of a single mesh (PS2 I3D_joint, 0x20c bytes on PC; I3d_joint.cpp): the single mesh's vertices follow it. The
// file gives it a matrix and its index among the single mesh's joints. Names are guesses; PS2's joint has only the
// index, the flags and the single mesh (at 0x160, 0x164, 0x168).
// VTABLE: LS3DF 0x1009baa8
// VTABLE: LS3DF11 0x10098aa8
class I3D_joint : public I3D_frame {
    // The driver's CreateFrame makes it; the single meshes find it by its index, and set and clear its owner
    friend class I3D_driver;
    friend class I3D_singlemesh;
    friend class I3D_singlemorph;
    I3D_joint();
    ~I3D_joint();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
private:
    virtual void LoadImage();

public:
    // Sets the box (nothing calls it)
    void SetJointBox(const I3D_bbox &box, const S_matrix &mat);

    // joint_matrix, made again if the joint moved (PS2 name; defined after the single meshes' classes)
    const S_matrix &GetJointMatrix();

private:
    // The box's matrix in the world (nothing calls it)
    const S_matrix &GetBoxWorldMatrix();

    S_matrix bone_matrix;               // 0x140, the file's; a scale of 0.01 by default
    uint index;                         // 0x180, among the single mesh's joints; loaded with bone_matrix
    S_matrix bone_wmatrix;              // 0x184, bone_matrix at first; in 3.76 it times the world matrix
    S_matrix joint_matrix;              // 0x1c4, the local matrices of the joint and its parents up to the single mesh
    uint joint_flags;                   // 0x204, JOINTF_*
    I3D_singlemesh *singlemesh;         // 0x208, whose joints it is in
};

// SYNTHETIC: LS3DF 0x1001edc0
// SYNTHETIC: LS3DF11 0x1001e8e0
// I3D_joint::`scalar deleting destructor'
