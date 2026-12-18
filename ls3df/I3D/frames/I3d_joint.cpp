// The single meshes' joints (PS2 I3d_joint.cpp), at 0x1001ed30-0x1001ef60 in the original: I3D_joint in PS2's order,
// the destructor after the constructor. The header's zero vector has its $E at the end (0x1001ef40). Names are the PS2
// build's unless noted.
#include "I3D/I3D.h"
#include "rw_data.h"

// The bone matrix's diagonal is a chain, stored from the right
// FUNCTION: LS3DF 0x1001ed30
// FUNCTION: LS3DF11 0x1001e850
I3D_joint::I3D_joint()
{
    m_Type = FRAME_JOINT;
    bone_matrix.Identity();
    bone_matrix(0, 0) = bone_matrix(1, 1) = bone_matrix(2, 2) = 0.01f;
    bone_wmatrix = bone_matrix;
    joint_flags = 0;
    index = 0;
    singlemesh = NULL;
}

// The joint leaves its single mesh's list. The index is read once, before the stores (PS2's too).
// FUNCTION: LS3DF 0x1001ede0
// FUNCTION: LS3DF11 0x1001e900
I3D_joint::~I3D_joint()
{
    I3D_singlemesh *sm = singlemesh;
    if (sm) {
        uint i = index;
        if (sm->joints && sm->joints[i])
            sm->joints[i]->singlemesh = NULL;
        sm->joints[i] = NULL;
    }
}

// Sets the joint's box from its bounds and a matrix: the matrix scaled by half the box's extents, the box's center
// through it as its position. Nothing calls it: the linker drops its copy.
void I3D_joint::SetJointBox(const I3D_bbox &box, const S_matrix &mat)
{
    bone_matrix = mat;
    bone_matrix(0) *= (box.max.x - box.min.x) * 0.5f;
    bone_matrix(1) *= (box.max.y - box.min.y) * 0.5f;
    bone_matrix(2) *= (box.max.z - box.min.z) * 0.5f;
    bone_matrix(3) = ((box.max + box.min) * 0.5f) * bone_matrix;
    joint_flags = (joint_flags & ~JOINTF_BONE_WMAT_VALID) | JOINTF_LOADED;
}

// A moved joint's matrices are to be computed again, and its single mesh's vertices and bound volume. The first two
// stores go through a local, the others read the member again (PS2's do the same).
// FUNCTION: LS3DF 0x1001ee30
// FUNCTION: LS3DF11 0x1001e950
void I3D_joint::UpdateV()
{
    if (!(m_FrmFlags & (FRMFLAGS_UPDATE | FRMFLAGS_CHANGED)))
        return;
    joint_flags &= ~(JOINTF_BONE_WMAT_VALID | JOINTF_BBOX_VALID | JOINTF_JMAT_VALID);
    if (!(m_FrmFlags & FRMFLAGS_UPDATE))
        return;
    I3D_singlemesh *sm = singlemesh;
    if (!sm)
        return;
    sm->joints_changed++;
    sm->vis_flags &= ~(VISF_BOUND_VALID | VISF_WBOUND_VALID);
    singlemesh->DiscardHRBoundVol();
    singlemesh->m_FrmFlags = (singlemesh->m_FrmFlags & ~(FRMFLAGS_HR_BOUND_W_VALID | FRMFLAGS_HR_BOUND_VALID)) |
        FRMFLAGS_UPDATE;
}

// FUNCTION: LS3DF 0x1001eeb0
// FUNCTION: LS3DF11 0x1001e9d0
LS3D_RESULT I3D_joint::Duplicate(I3D_frame *const frame)
{
    if (!frame)
        return I3DERR_INVALIDPARAMS;
    if (frame->GetType() == FRAME_JOINT) {
        I3D_joint *j = (I3D_joint *)frame;
        bone_matrix = j->bone_matrix;
        joint_flags = j->joint_flags & JOINTF_LOADED;
        index = j->index;
    }
    return I3D_frame::Duplicate(frame);
}

// The box's matrix in the world: the box matrix as it is for a joint without a box, else times the world matrix, made
// once until the joint moves. Nothing calls it: the linker drops its copy.
const S_matrix &I3D_joint::GetBoxWorldMatrix()
{
    if (!(joint_flags & JOINTF_LOADED))
        return bone_matrix;
    if (!(joint_flags & JOINTF_BONE_WMAT_VALID)) {
        joint_flags |= JOINTF_BONE_WMAT_VALID;
        if (!(m_FrmFlags & FRMFLAGS_WMAT_VALID))
            UpdateWMatrixProc();
        bone_wmatrix = bone_matrix * m_Matrix;
    }
    return bone_wmatrix;
}

// The bone matrix and the index, in one read
// FUNCTION: LS3DF 0x1001ef10
// FUNCTION: LS3DF11 0x1001ea30
void I3D_joint::LoadImage()
{
    I3D_frame::LoadImage();
    dtaRead(LoadImageHandle, &bone_matrix, sizeof(bone_matrix) + sizeof(index));
    joint_flags = JOINTF_LOADED;
}
