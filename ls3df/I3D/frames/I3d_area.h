#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// A part of the scene closed by its faces (PS2 I3D_area, 0x17c bytes on PC; I3d_area.cpp), which knows the sounds
// that play in it. The scene keeps a ring of them, and render.cpp the areas the camera is in (CheckPoint). The member
// names are guesses.
// VTABLE: LS3DF 0x1009b460
// VTABLE: LS3DF11 0x10098460
class I3D_area : public I3D_frame {
    // The driver's Render walks the scene's areas and fades their sounds
    friend class I3D_driver;
    I3D_area();
    ~I3D_area();

public:
    virtual LS3D_RESULT __stdcall LinkTo(I3D_frame *frame, uint flags);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
private:
    virtual void SaveImage();
    virtual void LoadImage();

public:
    // PS2 names; the PC's vtable has CheckPoint after the sounds' functions, where PS2's source has it before them.
    // Build's last parameter is the distance from one vertex to the next.
    virtual LS3D_RESULT __stdcall Build(const S_vector *verts, uint num_verts, const ushort *faces, uint num_faces,
        uint stride);
    virtual void __stdcall AddSound(I3D_sound *sound);
    virtual LS3D_RESULT __stdcall DeleteSound(I3D_sound *sound);
    // Whether the point is behind all the faces' planes
    virtual bool __stdcall CheckPoint(const S_vector &pos);

    // PS2 names, out of line after the constructor, for the vtable. The time is at least 1.
    // FUNCTION: LS3DF 0x10005250
    // FUNCTION: LS3DF11 0x10005240
    virtual void __stdcall SetSwitchFadeTime(uint time)
    {
        switch_fade_time = time > 1 ? time : 1;
    }

    // FUNCTION: LS3DF 0x10005280
    // FUNCTION: LS3DF11 0x10005270
    virtual uint __stdcall GetSwitchFadeTime()
    {
        return switch_fade_time;
    }

    // PS2 name
    void AddToRemoveFromSceneRing(I3D_scene *new_scene);

private:
    int num_verts;                      // 0x140
    S_vector *verts;                    // 0x144, in local space
    S_vector *verts_w;                  // 0x148, in world space (UpdateV)
    int num_faces;                      // 0x14c
    ushort *faces;                      // 0x150, three vertex indices each
    I3D_area *prev_in_scene;            // 0x154, the scene's ring of areas
    I3D_area *next_in_scene;            // 0x158
    S_plane *planes;                    // 0x15c, one for each face, in world space (UpdateV)
    I3D_scene *scene;                   // 0x160
    int last_update_count;              // 0x164, its m_UpdateCount as of the renderer's last test of the camera in
                                        // it; -1 when the sounds change, which has it tested again
    C_list<I3D_sound *> sounds;         // 0x168, the sounds that play in it
    uint switch_fade_time;              // 0x178, 500 by default
};

// SYNTHETIC: LS3DF 0x10005290
// SYNTHETIC: LS3DF11 0x10005280
// I3D_area::`scalar deleting destructor'

// LoadImage is folded with I3D_sound's, the same code. The original keeps the area file's copy; which one our linker
// keeps changes with the link, so the marker is by the name our PDB keeps (tools/foldfix.py updates it).
// FUNCTION: LS3DF 0x10005ce0
// ?LoadImage@I3D_sound@@UAEXXZ

// FUNCTION: LS3DF11 0x10005cd0
// ?LoadImage@I3D_sound@@UAEXXZ
