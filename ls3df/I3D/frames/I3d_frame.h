#pragma once

#include "I3D/I3d_common.h"

// The base of the scene graph's nodes (PS2 I3D_frame, 0x140 bytes on PC, vtable 0x1009b9b8). The game reaches its
// members through the class's inline functions. Member names: m_pOwner is DeleteFromOwner's message's, and the others
// follow it (m_, p for pointers, mixed case), after the roles Insanity3D's frame gives them where they agree (ref,
// user_data, frm_flags, matrix, f_matrix, name, parent, type), the accessors' (GetLocalMatrix, GetScale,
// GetOrigName) and the exported UpdateHRBoundVol and UpdateHRBoundVolW.
// VTABLE: LS3DF 0x1009b9b8
// VTABLE: LS3DF11 0x100989b8
class I3D_frame {
protected:
    I3D_frame();

public:
    virtual int __stdcall Release();
    virtual void __stdcall SetWorldPos(const S_vector &pos);
    virtual void __stdcall SetWorldPosDir(const S_vector &pos, const S_vector &dir, float roll);
    virtual void __stdcall SetDir(const S_vector &dir, float roll);
    virtual void __stdcall SetWorldDir(const S_vector &dir, float roll);
    virtual void __stdcall Tick(int time) {}
    virtual void __stdcall Update();
    virtual void __stdcall SetCallback(I3D_CALLBACK *cb, uint flags);
    virtual LS3D_RESULT __stdcall SetProperty(const char *prop);
    virtual void __stdcall SetOn(bool on);
    virtual LS3D_RESULT __stdcall SetName(const char *new_name);
    virtual LS3D_RESULT __stdcall LinkTo(I3D_frame *frame, uint flags);
    virtual I3D_frame *__stdcall GetChild(int index) const;
    virtual LS3D_RESULT __stdcall EnumFrames(I3D_ENUMPROC *proc, uint user, uint flags, const char *mask) const;
    virtual I3D_frame *__stdcall FindChildFrame(const char *frame_name, uint flags) const;
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
protected:
    virtual ~I3D_frame();
public:
    // Empty, defined out of class (I3d_frame.cpp, as PS2's): the original's slots point at the base classes' copy of
    // the out-of-line empty functions (CBaseVideoRenderer::OnWaitEnd, 0x10088540, renbase.cpp), and LINK folds a
    // function only with others of its kind. I3D_visual::m_AddFGroups is the in-class kind. Which copy of a group
    // survives follows LINK's qsort of all the live functions, not their link order.
    virtual void UpdateV();
    virtual void SaveImage();
    virtual void LoadImage();

private:
    // The scene, the sector's CheckPoint, the mirrors' search for what they reflect and the moving sphere's walk of the
    // hierarchy (sphTestSubtree) call UpdateHRBoundVolW (Insanity3D's frame has the scene as a friend, "for rendering
    // and fast access")
    friend class I3D_scene;
    friend class I3D_sector;
    friend class I3D_mirror;
    friend void sphTestSubtree(I3D_frame *frm);
    // The driver builds the fast find tree (OptimalizeFastFindData), a joint makes its parents' local matrices
    // (GetJointMatrix), the model's duplication links the copies (duplicateChildren)
    friend class I3D_driver;
    friend class I3D_joint;
    friend LS3D_RESULT duplicateChildren(I3D_frame *dst, I3D_frame *src);

    // Exported (the decorated names say private; UpdateWMatrixProc __thiscall, the others __stdcall)
    __declspec(dllexport) void UpdateWMatrixProc();
    __declspec(dllexport) void __stdcall UpdateHRBoundVol();
    __declspec(dllexport) void __stdcall UpdateHRBoundVolW();

protected:
#ifndef LS3DF_ENGINE
    friend class C_Vehicle; // FindZoneByPos calls UpdateMatrix directly.
#endif
    // Makes the local matrix from the scale and rotation, or the rotation from the matrix (PS2 name). The dummy file's
    // copy is the one linked (the game's, the airplane file's). Both branches scale the rows: the volume's UpdateV calls
    // S_vector::operator*= in each.
    // FUNCTION: LS3DF 0x1001a6e0
    // FUNCTION: LS3DF11 0x1001a200
    // FUNCTION: GAME 0x40de20
    void UpdateMatrix()
    {
        if (!(m_FrmFlags & FRMFLAGS_MAT_VALID)) {
            m_FrmFlags |= FRMFLAGS_MAT_VALID | FRMFLAGS_ROT_VALID;
            m_LocalMatrix.SetRot3(m_Rot);
            m_LocalMatrix(0) *= m_Scale.x;
            m_LocalMatrix(1) *= m_Scale.y;
            m_LocalMatrix(2) *= m_Scale.z;
        } else if (!(m_FrmFlags & FRMFLAGS_ROT_VALID)) {
            if (!(m_FrmFlags & FRMFLAGS_QUAT_VALID))
                m_Rot.Make(m_LocalMatrix);
            m_FrmFlags |= FRMFLAGS_ROT_VALID | FRMFLAGS_QUAT_VALID;
            m_LocalMatrix(0) *= m_Scale.x;
            m_LocalMatrix(1) *= m_Scale.y;
            m_LocalMatrix(2) *= m_Scale.z;
        }
    }

public:
#ifdef LS3DF_ENGINE
    I3D_FRAME_TYPE GetType() const
    {
        return m_Type;
    }
#else
    // FUNCTION: GAME 0x47a6c0
    const I3D_FRAME_TYPE &GetType() const
    {
        return m_Type;
    }
#endif

    // Insanity3D's name
    // FUNCTION: GAME 0x460980
    void SetPos(const S_vector &pos)
    {
        if (m_FrmFlags & FRMFLAGS_LOCKED)
            return;
        m_LocalMatrix(3) = pos;
        m_FrmFlags = (m_FrmFlags & ~(FRMFLAGS_HR_BOUND_W_VALID | FRMFLAGS_WMAT_VALID)) | FRMFLAGS_UPDATE;
    }

    // The same from three values (the game's, and the landscape patch's Init)
    // The matrix's elements directly: stored through the row (m_LocalMatrix(3).x), they may alias the flags, which
    // VC6 then reads again after them
    // FUNCTION: GAME 0x47a6d0
    void SetPos(const float &x, const float &y, const float &z)
    {
        if (m_FrmFlags & FRMFLAGS_LOCKED)
            return;
        m_LocalMatrix.m[3][0] = x;
        m_LocalMatrix.m[3][1] = y;
        m_LocalMatrix.m[3][2] = z;
        m_FrmFlags = (m_FrmFlags & ~(FRMFLAGS_HR_BOUND_W_VALID | FRMFLAGS_WMAT_VALID)) | FRMFLAGS_UPDATE;
    }

    // The local position (Insanity3D's name; the game's cameras read it in place)
    // FUNCTION: GAME 0x47a720
    const S_vector &GetPos() const
    {
        return m_LocalMatrix(3);
    }

    // PS2 name
    // FUNCTION: GAME 0x47a730
    const S_vector &GetWorldPos()
    {
        return GetMatrix()(3);
    }

    // Sets the scale; the matrix is made again from it and the rotation, which is taken from the matrix first if it
    // isn't up to date (the game inlines it too)
    // FUNCTION: GAME 0x47a750
    void SetScale(const S_vector &s)
    {
        m_Scale = s;
        if (!(m_FrmFlags & FRMFLAGS_QUAT_VALID))
            m_Rot.Make(m_LocalMatrix);
        m_FrmFlags = (m_FrmFlags & ~(FRMFLAGS_HR_BOUND_W_VALID | FRMFLAGS_WMAT_VALID | FRMFLAGS_MAT_VALID |
            FRMFLAGS_ROT_VALID)) | FRMFLAGS_UPDATE | FRMFLAGS_QUAT_VALID;
    }

    // The scale, by reference (the game's out-of-line copy is at 0x47aec0 in Game.exe)
    const S_vector &GetScale() const
    {
        return m_Scale;
    }

    // The scale in world space: the frame's own at the top of the hierarchy, else the world matrix's (the name is a
    // guess). Returned from each branch, so VC6 writes the result where it goes; a conditional expression selects a
    // pointer to either and copies after (the collision tests' billboards in mode 2).
    // FUNCTION: GAME 0x47a7b0
    S_vector GetWorldScale()
    {
        if (!m_pParent)
            return m_Scale;
        return GetMatrix().GetScale();
    }

    // The game was compiled against the engine's interface as it shipped, which differs from the engine's own build
    // (LS3DF_ENGINE, ls3df/CMakeLists.txt) in a few inline functions: the game's out-of-line copies return GetType,
    // I3D_visual::GetVisualType and I3D_object::GetMesh by reference, and its SetRot normalizes the rotation,
    // where the engine's own has them by value and doesn't normalize (SetDir inlines that SetRot).
#ifdef LS3DF_ENGINE
    // Insanity3D's name
    void SetRot(const S_quat &q)
    {
        m_Rot = q;
        m_FrmFlags = (m_FrmFlags & ~(FRMFLAGS_HR_BOUND_W_VALID | FRMFLAGS_WMAT_VALID | FRMFLAGS_MAT_VALID |
            FRMFLAGS_ROT_VALID)) | FRMFLAGS_UPDATE | FRMFLAGS_QUAT_VALID;
    }
#else
    // FUNCTION: GAME 0x43bce0
    void SetRot(const S_quat &q)
    {
        m_Rot = q;
        m_Rot.Normalize();
        m_FrmFlags = (m_FrmFlags & ~(FRMFLAGS_HR_BOUND_W_VALID | FRMFLAGS_WMAT_VALID | FRMFLAGS_MAT_VALID |
            FRMFLAGS_ROT_VALID)) | FRMFLAGS_UPDATE | FRMFLAGS_QUAT_VALID;
    }
#endif

    // The rotation, made from the local matrix first if it isn't up to date (the name is a guess; the game's
    // out-of-line copy is at 0x47a810 in Game.exe)
    // FUNCTION: GAME 0x47a810
    const S_quat &GetRot()
    {
        if (!(m_FrmFlags & FRMFLAGS_QUAT_VALID)) {
            m_FrmFlags |= FRMFLAGS_QUAT_VALID;
            m_Rot.Make(m_LocalMatrix);
        }
        return m_Rot;
    }

    // The world rotation, made from the world matrix (the name is ours; the game's)
    // FUNCTION: GAME 0x47a840
    S_quat GetWorldRot()
    {
        S_quat q;
        q.Make(GetMatrix());
        return q;
    }

    // Turns the local matrix to dir, with up as the up vector (the name is Insanity3D's as far as we know, not checked
    // against its source; SetWorldDir sets the flags the same way)
    // FUNCTION: GAME 0x4609c0
    void SetDir1(const S_vector &dir, const S_vector &up)
    {
        m_LocalMatrix.SetDir3(dir, up);
        m_FrmFlags = (m_FrmFlags & ~(FRMFLAGS_HR_BOUND_W_VALID | FRMFLAGS_WMAT_VALID | FRMFLAGS_QUAT_VALID |
            FRMFLAGS_ROT_VALID)) | FRMFLAGS_UPDATE | FRMFLAGS_MAT_VALID;
    }

    // The local z axis, normalized unless the matrix is made from the rotation here (PS2 name; the game's out-of-line
    // copy is at 0x47a890 in Game.exe)
    // FUNCTION: GAME 0x47a890
    S_vector GetDir()
    {
        if (!(m_FrmFlags & FRMFLAGS_MAT_VALID)) {
            m_FrmFlags |= FRMFLAGS_MAT_VALID;
            m_Rot.Normalize();
            m_LocalMatrix.SetRot3(m_Rot);
            return m_LocalMatrix(2);
        }
        S_vector dir = m_LocalMatrix(2);
        dir.Normalize();
        return dir;
    }

#ifdef GAME_I3D_FRAME_GETDIR_ZYX
    // LoseHead squares Z before Y when the local matrix is valid (0x435052).
    S_vector GetDirZYX()
    {
        if (!(m_FrmFlags & FRMFLAGS_MAT_VALID)) {
            m_FrmFlags |= FRMFLAGS_MAT_VALID;
            m_Rot.Normalize();
            m_LocalMatrix.SetRot3(m_Rot);
            return m_LocalMatrix(2);
        }
        S_vector dir = m_LocalMatrix(2);
        dir.NormalizeZYX();
        return dir;
    }
#endif

#ifdef GAME_I3D_FRAME_GETDIR_YZX
    // The ballast direction in C_Vehicle::Init adds the squared Y and Z components first (0x4beb98).
    S_vector GetDirYZX()
    {
        if (!(m_FrmFlags & FRMFLAGS_MAT_VALID)) {
            m_FrmFlags |= FRMFLAGS_MAT_VALID;
            m_Rot.Normalize();
            m_LocalMatrix.SetRot3(m_Rot);
            return m_LocalMatrix(2);
        }
        S_vector dir = m_LocalMatrix(2);
        dir.NormalizeStepwiseYZX();
        return dir;
    }
#endif

#ifdef GAME_I3D_FRAME_GETDIR_STEPWISE
    // The same body with the local z axis normalized by the stepwise sum, in the order S_rail_human::MoveTo's
    // inlined expansion has (original 0x4836c4-0x4836ec): x2 (0x14), then y2 (0x18), then z2 (0x1c). The single
    // expression above lets VC6 emit (y2 + z2) + x2 there, while it stays matching at this file's other callers that
    // keep GetDir. Guarded for the translation unit that defines the switch (C_railway.cpp); a non-virtual member, so
    // the class layout and the vtable are unchanged.
    S_vector GetDirStepwise()
    {
        if (!(m_FrmFlags & FRMFLAGS_MAT_VALID)) {
            m_FrmFlags |= FRMFLAGS_MAT_VALID;
            m_Rot.Normalize();
            m_LocalMatrix.SetRot3(m_Rot);
            return m_LocalMatrix(2);
        }
        S_vector dir = m_LocalMatrix(2);
        dir.NormalizeStepwise();
        return dir;
    }
#endif

    // The world z axis, normalized (PS2 name; the game's out-of-line copy is at 0x47aa40 in Game.exe)
    // FUNCTION: GAME 0x47aa40
    S_vector GetWorldDir()
    {
        S_vector dir = GetMatrix()(2);
        dir.Normalize();
        return dir;
    }

#ifdef GAME_RAILWAY_PASSENGER
    S_vector GetPassengerWorldDir()
    {
        S_vector dir = GetMatrix()(2);
        dir.NormalizePassenger();
        return dir;
    }
#endif

#ifdef GAME_I3D_FRAME_WORLD_DIR_XYZ
    // The head axis in C_entity::AI (0x50818d) sums X, Y, Z.
    S_vector GetWorldDirXYZ()
    {
        S_vector dir = GetMatrix()(2);
        dir.NormalizeSavedXYZ();
        return dir;
    }
#endif

#ifdef GAME_I3D_FRAME_WORLD_DIR_YZX
    // DoLights first sums the squared Y and Z components, then adds X (0x4d8092).
    S_vector GetWorldDirYZX()
    {
        S_vector dir = GetMatrix()(2);
        dir.NormalizeStepwiseYZX();
        return dir;
    }
#endif

    // Insanity3D's name
    // FUNCTION: GAME 0x47abb0
    const S_matrix &GetLocalMatrix()
    {
        UpdateMatrix();
        return m_LocalMatrix;
    }

    // Makes m the local matrix, with its scale (the name is a guess; the targets, sectors and the mirrors' file inline
    // it, at 0x10059e99, 0x1004fc29 and 0x100330c9)
    void SetLocalMatrix(const S_matrix &m)
    {
        m_LocalMatrix = m;
        m_Scale = m_LocalMatrix.GetScale();
        m_FrmFlags = (m_FrmFlags & ~(FRMFLAGS_WMAT_VALID | FRMFLAGS_QUAT_VALID)) | FRMFLAGS_UPDATE |
            FRMFLAGS_MAT_VALID | FRMFLAGS_ROT_VALID;
    }

    // PS2 name
    void UpdateWMatrix()
    {
        if (!(m_FrmFlags & FRMFLAGS_WMAT_VALID))
            UpdateWMatrixProc();
    }

    // FUNCTION: GAME 0x47acd0
    const S_matrix &GetMatrix()
    {
        UpdateWMatrix();
        return m_Matrix;
    }

    // Insanity3D's name. The single meshes' proxies reach their visual through it; written as the member, VC6 inlines
    // more of I3D_singlemesh::UpdateLod's calls than the original.
    uint GetData() const
    {
        return m_UserData;
    }

    // Whether the frame is on (the name is a guess; the projectors' CollectReceivers reads the flags through it, so VC6
    // loads them again for the bound volume's test after it)
    // FUNCTION: GAME 0x47acf0
    bool IsOn() const
    {
        return m_FrmFlags & FRMFLAGS_ON;
    }

    // FUNCTION: GAME 0x47ad00
    // FUNCTION: LS3DF 0x10027570
    // FUNCTION: LS3DF11 0x10026f50
    const char *GetName() const
    {
        return m_pName ? m_pName : "";
    }

    // The name without the model's (Insanity3D's name)
    const char *GetOrigName() const
    {
        return m_pOrigName ? m_pOrigName : "";
    }

    // Insanity3D's name
    // FUNCTION: GAME 0x47ad10
    I3D_frame *const &GetParent() const
    {
        return m_pParent;
    }

    // FUNCTION: GAME 0x47ad20
    const int &NumChildren() const
    {
        return m_numChildren;
    }

    // The frame's property string, "" for none (the name is ours; the game's alone: C_human::ChangeWeaponModel reads
    // the number of the weapon's muzzle from it)
    const char *GetProperty() const
    {
        return m_pProperty ? m_pProperty : "";
    }

    // The first child (the name is ours; the game's alone): C_game's walks of a subtree test it after their push_back,
    // whose nested insert the original calls out of line, as an inline call still to come gives it
    I3D_frame *const &GetFirstChild() const
    {
        return m_pChild;
    }

    // The hierarchy's bound volume in the frame's space, updated first if it isn't (the name is a guess, after
    // GetHRBoundVolumeW; the game's garage reaches the private UpdateHRBoundVol through it). Defined behind the class.
    const I3D_bvolume &GetHRBoundVolume();
    // The same copied out (the game's; the name is ours): the doors' AI and SaveGameLoad call it out of line
    // FUNCTION: GAME 0x43bd30
    void GetHRBoundVolume(I3D_bvolume &bvol)
    {
        if (!(m_FrmFlags & FRMFLAGS_HR_BOUND_VALID))
            UpdateHRBoundVol();
        bvol = m_HRBoundVol;
    }

    // The hierarchy's bound volume in world space, updated first if it isn't (the name is a guess, after the visuals'
    // GetWBoundVolume; the collision tests, free functions, reach the private UpdateHRBoundVolW through it)
    const I3D_bvolume &GetHRBoundVolumeW()
    {
        if (!(m_FrmFlags & FRMFLAGS_HR_BOUND_W_VALID))
            UpdateHRBoundVolW();
        return m_HRBoundVolW;
    }

    void DeleteFromOwner();
private:
    void RemoveFromFFTree();
    void AddToFFTree();

    // The fast find tree (PS2 OFFD_*): the number of frames in the branch from this one, and the list of them in name
    // order
    int OFFD_CountFrames();
    void AlphabeticalListOfFrames_();

public:
    LS3D_RESULT SetModelName(const char *model_name);
    LS3D_RESULT ResetModelName();
private:
    I3D_frame *AddChild(I3D_frame *frame);
    I3D_frame *RemoveChild(I3D_frame *frame);
    LS3D_RESULT EnumSubtree(I3D_ENUMPROC *proc, uint user, uint flags, const char *mask) const;
public:
    I3D_frame *GetChildFrame(const char *frame_name, uint flags);
private:
    void UpdateChildren();
public:
    void DiscardHRBoundVol();
protected:
    void SetHRBBox(const I3D_bbox &bbox);

private:
    void OFFD_CountFrames_();

public:
#ifdef GAME_HOLE_MODELS
    // The inlined cache lookup in C_game::Init calls this accessor at 0x5a32a9.
    const int &GetReferenceCount() const { return m_RefCount; }
#endif
    int m_RefCount;                     // 0x04
    uint m_UserData;                    // 0x08
    char *m_pProperty;                  // 0x0c, SetProperty's
    S_matrix m_Matrix;                  // 0x10, the world matrix
    S_matrix m_LocalMatrix;             // 0x50, the local one
    S_vector m_Scale;                   // 0x90
    S_quat m_Rot;                       // 0x9c
    uint m_FrmFlags;                    // 0xac, FRMFLAGS_*
    I3D_bvolume m_HRBoundVol;           // 0xb0, the hierarchy's, in local space
    I3D_bvolume m_HRBoundVolW;          // 0xd8, in world space
    char *m_pName;                      // 0x100, "model.frame" in a model
    const char *m_pOrigName;            // 0x104, the frame's own name, inside m_pName
    I3D_CALLBACK *m_pCallback;          // 0x108
    I3D_frame *m_pOwner;                // 0x10c, the model or scene the frame is in
    I3D_FRAME_TYPE m_Type;              // 0x110
    float m_WorldScale;                 // 0x114
    uint m_UpdateCount;                 // 0x118, counts the updates that moved it
    int m_numChildren;                  // 0x11c
    I3D_frame *m_pParent;               // 0x120
    I3D_frame *m_pChild;                // 0x124, the first child
    I3D_frame *m_pPrev, *m_pNext;       // 0x128, the siblings
    I3D_visual *m_pNextVisual;          // 0x130, a sector's visuals to render, linked from the sector's own (the
                                        // rendering's; the name is a guess)
    I3D_frame *m_pFFLeft, *m_pFFRight;  // 0x134, the fast find tree (PS2 0x114, 0x118)
    int m_RenderNumber;                 // 0x13c, the driver's RenderNumber when the frame was last rendered, -1
};

inline const I3D_bvolume &I3D_frame::GetHRBoundVolume()
{
    if (!(m_FrmFlags & FRMFLAGS_HR_BOUND_VALID))
        UpdateHRBoundVol();
    return m_HRBoundVol;
}

// SYNTHETIC: LS3DF 0x1001a980
// SYNTHETIC: LS3DF11 0x1001a4a0
// I3D_frame::`scalar deleting destructor'

// The destructor I3d_frame.cpp's thunk registers for UpdateTargetList: the second $E5 in link order, after
// clipper.cpp's. reccmp pairs the annotations of one name with our functions of that name in address order, so the
// landscape, model, target and 4ds loader files' are annotated too, the later files' aren't.
// SYNTHETIC: LS3DF 0x1001c7b0
// SYNTHETIC: LS3DF11 0x1001c2d0
// $E5

// The function-local statics of I3d_frame.cpp (PS2 names): AddToFFTree's count of the frames added, Update's guard
// against updating the targets twice. VC6 puts a function's static into the PDB with its plain name, so they have
// by-name markers.
// GLOBAL: LS3DF 0x100c0044
// GLOBAL: LS3DF11 0x100bd164
// addcounter

// GLOBAL: LS3DF 0x100c0048
// GLOBAL: LS3DF11 0x100bd168
// updating
