#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// A frame that carries the game's data (PS2 I3D_user, 0x144 bytes on PC; I3d_user.cpp). Insanity3D's has the one
// member, under this name.
// VTABLE: LS3DF 0x1009cff8
// VTABLE: LS3DF11 0x10099ff8
class I3D_user : public I3D_frame {
    // The driver's CreateFrame makes it
    friend class I3D_driver;
    I3D_user();
    ~I3D_user();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);

private:
    uint add_data;                      // 0x140
};

// SYNTHETIC: LS3DF 0x1005a170
// SYNTHETIC: LS3DF11 0x10057830
// I3D_user::`scalar deleting destructor'
