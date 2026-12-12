#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"
#include "I3D/frames/I3d_joint.h"
#include "I3D/visuals/I3d_object.h"

// The single meshes (PS2 I3d_singlemesh.cpp; I3d_singlemesh.cpp): a mesh whose vertices the joints below it move.
// For each level of the mesh the file gives the joints' part of its vertices, joint by joint in the order of their
// indices: the vertices the joint moves alone, then those it shares with another joint by their weights; the vertices
// after all joints' stay where the mesh has them. PS2 keeps one SMeshDef in the single mesh, the PC one per lod.

// A joint's part of a level (PS2 SM_INFO, 0x68 bytes on PC; m_vertNum is LoadImage's message's, the other names are
// guesses). The file has it up to weights.
struct SM_INFO {
    S_matrix matrix;                    // 0x00, from the mesh's space into the joint's
    int num_verts;                      // 0x40, the vertices the joint moves alone
    int m_vertNum;                      // 0x44, the vertices after them, blended with blend_joint's moves
    int blend_joint;                    // 0x48, the other joint's index + 1, 0 for the single mesh itself
    I3D_bbox bbox;                      // 0x4c, of the joint's vertices, in its space
    float *weights;                     // 0x64, the joint's share of each of the m_vertNum vertices
};

// The joints' parts of a level, shared by the copies of a single mesh (PS2 SMeshDef, 0x28 bytes on PC), reference
// counted
struct SMeshDef {
    int ref;                            // 0x00
    int num_joints;                     // 0x04, of info
    SM_INFO *info;                      // 0x08
    int num_rigid;                      // 0x0c, the vertices at the level's end that no joint moves
    I3D_bbox bbox;                      // 0x10, of the level

    SMeshDef()
    {
        ref = 1;
        num_joints = 0;
        info = NULL;
        num_rigid = 0;
        bbox.Invalidate();
    }

    ~SMeshDef()
    {
        SM_INFO *p = info;
        for (int i = num_joints; i--; p++)
            delete[] p->weights;
        delete[] info;
    }

    void Release()
    {
        if (--ref >= 0 && !ref)
            delete this;
    }
};

// A single mesh's vertex as the joints move it (0x18 bytes): its position and normal. The lods' vertex buffers are
// transformed and lit from them, and the shadows and projectors clip them (clipper.h).
struct POS_NORM {
    S_vector pos;
    S_vector normal;
};

// A single mesh's lod (PC only, the name is a guess): an object's lod with the joints' part of its level and the
// level's vertices as the joints move them. Its constructor is inlined where the single meshes create one; its
// destructor is defined inline in I3d_singlemesh.cpp, which puts the copy after the scalar deleting destructor.
// VTABLE: LS3DF 0x1009cd38
// VTABLE: LS3DF11 0x10099d38
class SMeshLod : public lod {
    // The single mesh builds, skins and frees its levels
    friend class I3D_singlemesh;
public:
    SMeshLod()
    {
        def = NULL;
        memset(&vb_skin, 0, sizeof(vb_skin));
        joints_changed = (uint)-2000;
    }
    ~SMeshLod();

private:
    SMeshDef *def;                      // 0x30
    COMPLETE_VB_STRUCT vb_skin;         // 0x34, the moved vertices (POS_NORM)
    uint joints_changed;                // 0x40, the single mesh's when they were moved
};

// SYNTHETIC: LS3DF 0x10056ad0
// SYNTHETIC: LS3DF11 0x10054470
// SMeshLod::`scalar deleting destructor'

// A mesh moved by joints (PS2 I3D_singlemesh, 0x22c bytes on PC): an object whose lods are SMeshLods. Its joints are
// the I3D_joints among the frames below it (DBuild), by their index. The single morph is one too: the model's
// duplication builds both.
// VTABLE: LS3DF 0x1009cc98 I3D_frame
// VTABLE: LS3DF11 0x10099c98 I3D_frame
// VTABLE: LS3DF 0x1009cc88 I3D_void_interface
// VTABLE: LS3DF11 0x10099c88 I3D_void_interface
class I3D_singlemesh : public I3D_object {
    // The driver's CreateVisual makes it; a joint takes itself out of its joints and counts its moves
    friend class I3D_driver;
    friend class I3D_joint;
protected:
    I3D_singlemesh();
    ~I3D_singlemesh();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
protected:
    virtual void LoadImage();
public:
    // Empty: the vertices stay in local space. The linker folded it with the billboard's (0x10005e30).
    virtual void __stdcall SetSpace(bool world);
protected:
    virtual void __stdcall UpdateBoundProc();
public:
    virtual void m_AddFGroups();
    // The joints are moved again too (PS2 names; VC6 puts the second at the first's slot)
    virtual void __stdcall UpdateVertices();
    virtual void __stdcall UpdateVertices(int index);
    // A joint's box in its space, or the first level's (index -1), from the first lod (PS2 name)
    virtual const I3D_bbox *__stdcall GetJointBBox(int index) const;
    // The lod's moved vertices, locked, moved again first if the joints moved (PS2 name; PS2's returns the positions,
    // in a buffer of its own)
    virtual const POS_NORM *__stdcall GetVertexPos(int lod_index);
    // The joint that moves the lod's vertex (PS2 name)
    virtual I3D_joint *__stdcall GetVertexJoint(int vertex, int lod_index);
protected:
    // Moves the lod's vertices by the joints (PC only, the name is a guess)
    virtual void UpdateLod(int lod_index);

    // PS2 names
    LS3D_RESULT DuplicateSinglemeshDef(I3D_singlemesh *const sm);
    void UpdateBVolumeProc();
public:
    // Finds the joints again; false if it has none
    bool DBuild();
protected:
    // The positions of the lod's vertices into its vertex buffer, stride bytes apart: those no joint moves from the
    // mesh, then the moved ones (PC only, the names are guesses)
    void UpdateVBPos0(uchar *dst, uint stride, int lod_index);
    void UpdateVBPos(uchar *dst, uint stride, int lod_index);

    int num_joints;                     // 0x21c
    I3D_joint **joints;                 // 0x220, by their index (PS2 0x214)
    uint joints_changed;                // 0x224, counts the moves of its joints (PS2 0x218; the name is a guess)
private:
    uint bvol_joints_changed;           // 0x228, joints_changed when the bound volume was computed
};

// SYNTHETIC: LS3DF 0x10054290
// SYNTHETIC: LS3DF11 0x10052010
// I3D_singlemesh::`scalar deleting destructor'

// I3D_joint::GetJointMatrix: its local matrix times its parents' up to the single mesh's level (the first visual,
// sector or model), or up to a parent joint whose own is up to date. Here, after SMeshLod: the single meshes' file has
// the out-of-line copy, which the precompiled header defers to the end of the file, after SMeshLod's scalar deleting
// destructor and destructor, as in the original, only if the header has it after that class. The local matrix through
// GetLocalMatrix, one inline level deeper than the loop's UpdateMatrix: the copy then calls S_vector::operator*= out of
// line for four of the first UpdateMatrix's row scalings and inlines the loop's, as the original.
// 1.1 has no copy: the single mesh's UpdateLod inlines both its calls, each keeping its first UpdateMatrix out
// of line and inlining the loop's, with the parents' types read as the member (in 1.2 that inlines the copy away).
// FUNCTION: LS3DF 0x10056ba0
inline const S_matrix &I3D_joint::GetJointMatrix()
{
    if (!(joint_flags & JOINTF_JMAT_VALID)) {
        joint_flags |= JOINTF_JMAT_VALID;
        joint_matrix = GetLocalMatrix();
        for (I3D_frame *frm = m_pParent; frm; frm = frm->m_pParent) {
#if ENGINE_VERSION >= 395
            switch (frm->GetType()) {
#else
            switch (frm->m_Type) {
#endif
            case FRAME_VISUAL:
            case FRAME_SECTOR:
            case FRAME_MODEL:
                return joint_matrix;
            case FRAME_JOINT:
                if (((I3D_joint *)frm)->joint_flags & JOINTF_JMAT_VALID) {
                    joint_matrix = joint_matrix * ((I3D_joint *)frm)->joint_matrix;
                    return joint_matrix;
                }
            default:
                frm->UpdateMatrix();
                joint_matrix = joint_matrix * frm->m_LocalMatrix;
            }
        }
    }
    return joint_matrix;
}
