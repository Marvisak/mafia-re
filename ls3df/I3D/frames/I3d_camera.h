#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// A camera (PS2 I3D_camera, 0x4f4 bytes on PC; I3d_camera.cpp). Besides the view it projects the scene's backdrop (with
// the scene's backdrop range) and things near the viewer (the near field of view and range, PS2's SetNearFOV and
// SetNearRange). Names are Insanity3D's where it has the member (fov_a, ncp, fcp, ortho_scale, m_view, m_proj; the
// scene's aspect_ratio, the orthogonal flag, curr_sector's role), the others are guesses.
// VTABLE: LS3DF 0x1009b6d0
// VTABLE: LS3DF11 0x100986d0
class I3D_camera : public I3D_frame {
    // The driver's CreateFrame makes it and its Render updates its sector
    friend class I3D_driver;
    I3D_camera();
    ~I3D_camera();

    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
public:
    // PS2 names
    virtual void __stdcall SetFOV(float fov);
    virtual void __stdcall SetNearFOV(float fov);
    virtual void __stdcall SetRange(float near1, float far1);
    virtual void __stdcall SetNearRange(float near1, float far1);
    virtual void __stdcall SetOrthoScale(float scale);
    virtual void __stdcall SetOrthogonal(bool b);
    virtual void __stdcall SetAspectRatio(float aspect);

    // PS2 names
    void UpdateProjMatrix();
private:
    void UpdateSector();

public:
    // Defined behind the class (the game's copy follows the object's GetMesh)
    const float &GetFOV() const;
    // By value (the name is a guess, H&D's font has one so); defined in I3d_scene.cpp, its only caller's file. UpdateV
    // reads the member: through this getter its code changes
    float GetAspectRatio() const;
    // H&D Deluxe's names: the clipping planes, read by the portal walk's occluder test (defined in I3d_portal.cpp)
    const float &GetNCP() const;
    const float &GetFCP() const;
    // The game's (Insanity3D's name): C_game::CheatKey's, whose push of near1 goes through the FPU as an inline
    // function's result does
    void GetRange(float &near1, float &far1) const
    {
        near1 = ncp;
        far1 = fcp;
    }

    float fov_a;                        // 0x140, the field of view
    float ncp, fcp;                     // 0x144, the clipping planes
    float near_fov_a;                   // 0x14c, the near projection's
    float near_ncp, near_fcp;           // 0x150
    float aspect_ratio;                 // 0x158, the screen's width / height
    bool orthogonal;                    // 0x15c
    float ortho_scale;                  // 0x160
    S_matrix m_view;                    // 0x164, the inverse of the world matrix
    S_matrix m_proj;                    // 0x1a4
    S_matrix m_view_proj;               // 0x1e4
    S_matrix view_inv;                  // 0x224, the inverse of m_view: the billboards align to it
    S_matrix m_bd_view;                 // 0x264, the backdrop's: m_view without the translation
    S_matrix m_bd_view_inv;             // 0x2a4, view_inv without the translation
    S_matrix m_bd_proj;                 // 0x2e4
    S_matrix m_bd_view_proj;            // 0x324
    S_matrix m_near_proj;               // 0x364, the near projection, with m_view
    S_matrix m_near_view_proj;          // 0x3a4
    float ncp_x, ncp_y;                 // 0x3e4, half the near clipping plane's width and height
    float near_ncp_x, near_ncp_y;       // 0x3ec, the same for the near projection
    I3D_scene *scene;                   // 0x3f4, the scene the camera is active in (I3D_scene::current_camera)
    I3D_sector *sector;                 // 0x3f8, the sector it is in
    uint last_update_count;             // 0x3fc, its m_UpdateCount as of the last render that found it moved
    uint last_sector_update_count;      // 0x400, and its sector's
    // The planes that bound what the camera sees (UpdateV), as the portal walk's CTP_VFnormals and CTP_VFds (PS2
    // names; these are guesses after them): unit normals pointing inside and their distances (normal.Dot(p) + d = 0
    // on the plane), the first the view direction's, the others the sides'. Arrays of their own, not a struct of
    // both, by UpdateV's inline decisions; their readers take a pointer to the normals and read the distances
    // directly. No constructor: the camera's constructs nothing for them, as S_vector arrays would need.
    D3DVECTOR VFnormals[5];             // 0x404, the view's
    float VFds[5];                      // 0x440
    D3DVECTOR bd_VFnormals[5];          // 0x454, the backdrop's (the scene's backdrop range)
    float bd_VFds[5];                   // 0x490
    D3DVECTOR near_VFnormals[5];        // 0x4a4, the near projection's
    float near_VFds[5];                 // 0x4e0
};

// FUNCTION: GAME 0x47ad90
inline const float &I3D_camera::GetFOV() const
{
    return fov_a;
}

// SYNTHETIC: LS3DF 0x1000b250
// SYNTHETIC: LS3DF11 0x1000adf0
// I3D_camera::`scalar deleting destructor'
