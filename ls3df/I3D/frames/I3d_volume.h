#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// A volume's type (3.76's and Insanity3D's I3D_VOLUMETYPE). Only the constructor sets it in 1.2: the shapes are 3.76's
// I3D_volume::DebugDraw's, which draws its 2, 3 and 7 as boxes. H&D's names by shape, at other numbers.
enum I3D_VOLUMETYPE {
    I3DVOLUME_NULL,                     // the constructor's (H&D's and Insanity3D's name, the same value)
    I3DVOLUME_MESH,                     // the parent object's faces; UpdateV keeps it at scale 1 (the name is a guess)
    I3DVOLUME_RECTANGLE = 4,            // flat in y at the box's middle (H&D's name for its flat one, flat in z there)
    I3DVOLUME_SPHERE,                   // x's scale its radius (H&D's name)
    I3DVOLUME_CYLINDER,                 // upright and endless, x's scale its radius (Insanity3D's name for a cylinder)
};

// A collision volume (PS2 I3D_volume, 0x174 bytes on PC; I3d_volume.cpp). Its world matrix is its local one, made
// again in every UpdateV. LS3DF uses none of its members but the type (the 4ds loader reads a volume as a frame), so
// only the type and the box have names (Insanity3D's volume has both; its other members aren't the PC's).
// VTABLE: LS3DF 0x1009d158
// VTABLE: LS3DF11 0x1009a158
class I3D_volume : public I3D_frame {
    // The driver's CreateFrame makes it
    friend class I3D_driver;
    I3D_volume();
    ~I3D_volume();

public:
    virtual void UpdateV();
    static I3D_volume *CreateAutoVolume(I3D_dummy *dummy, char *name); // 3.76's; GetVolumeType is PS2's name
    virtual I3D_VOLUMETYPE __stdcall GetVolumeType() const;

private:
    // UpdateV's world matrix (I3d_volume.cpp; the names are guesses: PS2 inlines them too)
    void SetWMatrixValid();
    void SetWMatrixFromLocal();

    // The type: UpdateV keeps a mesh at scale 1, a rectangle at y scale 1, and gives the round ones x's scale
    I3D_VOLUMETYPE volume_type;         // 0x140
    uint material_id;                   // 0x144, H&D's name: its high word against 3.76's RS_DEBUGMATVISUALIZE
    uint unknown_148;
    uint unknown_14c;
    uint unknown_150;
    I3D_bbox bbox;                      // 0x154
    uint unknown_16c;
    uint unknown_170;
};

// SYNTHETIC: LS3DF 0x1005a820
// SYNTHETIC: LS3DF11 0x10057ed0
// I3D_volume::`scalar deleting destructor'
