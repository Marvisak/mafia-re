#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// I3D_dummy::dummy_flags (names guessed)
#define DUMMYF_NORMALIZED 0x1           // Normalize made the box (0, 0, 0) to (1, 1, 1)
#define DUMMYF_NORMALIZED_CENTER 0x2    // Normalize made the box (-1, -1, -1) to (1, 1, 1)
#define DUMMYF_INV_MAT_VALID 0x10       // PC only: inv_matrix is up to date (cleared when the frame moves or is
                                        // normalized; after Insanity3D's FRMFLAGS_INV_MAT_VALID)

// I3D_dummy::Normalize's mode that keeps the box's center (the name is a guess)
#define I3DDUMMY_NORMALIZE_CENTER 2

// A frame with a box (PS2 I3D_dummy, 0x19c bytes on PC; I3d_dummy.cpp). The game marks places and regions with them,
// and the scenes' weather system takes its regions from them.
// VTABLE: LS3DF 0x1009b920
// VTABLE: LS3DF11 0x10098920
class I3D_dummy : public I3D_frame {
    // The driver's CreateFrame makes it
    friend class I3D_driver;
    I3D_dummy();
    ~I3D_dummy();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
private:
    virtual void LoadImage();
public:
    // Moves the box into the frame's position and scale, which leaves a unit box: (-1, -1, -1) to (1, 1, 1) around the
    // box's center for mode 2, (0, 0, 0) to (1, 1, 1) from its min for the others
    virtual void __stdcall Normalize(uint mode);

    // The inverse of the world matrix (PC only; Insanity3D's frames have it under this name. T&l.cpp's copy is the one
    // linked)
    // FUNCTION: LS3DF 0x10068840
    // FUNCTION: LS3DF11 0x10065b20
    const S_matrix &GetInvMatrix()
    {
        if (!(dummy_flags & DUMMYF_INV_MAT_VALID)) {
            dummy_flags |= DUMMYF_INV_MAT_VALID;
            inv_matrix.Inverse(GetMatrix());
        }
        return inv_matrix;
    }

    // The game's (the name is a guess): C_mission::OpenBin calls the copy in Mission.cpp's range
    // FUNCTION: GAME 0x546d10
    void SetBBox(const I3D_bbox &bb)
    {
        bbox = bb;
    }

    I3D_bbox bbox;                      // 0x140, in local space
private:
    S_matrix inv_matrix;                // 0x158, PC only
    uint dummy_flags;                   // 0x198, DUMMYF_*
};

// SYNTHETIC: LS3DF 0x1001a240
// SYNTHETIC: LS3DF11 0x10019d60
// I3D_dummy::`scalar deleting destructor'
