#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_singlemesh.h"
#include "I3D/visuals/I3d_morph.h"

// A single morph (PS2 I3D_singlemorph, 0x248 bytes on PC; I3d_singlemorph.cpp): a single mesh whose levels are summed
// by the weights before the joints move the vertices. Its copies share the mesh; Duplicate gives it a copy of a morph's
// or single morph's own.
// VTABLE: LS3DF 0x1009cd90 I3D_frame
// VTABLE: LS3DF11 0x10099d90 I3D_frame
// VTABLE: LS3DF 0x1009cd80 I3D_void_interface
// VTABLE: LS3DF11 0x10099d80 I3D_void_interface
class I3D_singlemorph : public I3D_singlemesh, public morphBase {
    // The driver's CreateVisual makes it
    friend class I3D_driver;
    I3D_singlemorph();
    ~I3D_singlemorph();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void LoadImage();
private:
    virtual void __stdcall UpdateBoundProc();
public:
    virtual void __stdcall SetMesh(I3D_mesh_object *const m, bool keep_lods);
    virtual int __stdcall NumLevels() const;
    virtual int __stdcall NumRegions() const;
    virtual LS3D_RESULT __stdcall SetWeight(int region, int level, float weight);
    virtual float __stdcall GetWeight(int region, int level) const;
private:
    // The levels summed into the mesh first, if the weights changed
    virtual void UpdateLod(int lod_index);
};

// SYNTHETIC: LS3DF 0x10056ef0
// SYNTHETIC: LS3DF11 0x100545b0
// I3D_singlemorph::`scalar deleting destructor'
