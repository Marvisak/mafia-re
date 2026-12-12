#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// I3D_occluder::occl_flags (the names are guesses)
#define OCCLF_ACTIVE 0x2                // UpdateShadow made its volume this frame, and nothing hides it
#define OCCLF_PORTAL 0x4                // the camera is on both sides of its sector's portals: it hides no portal
// UpdateShadow gives up past so many side or face planes; the arrays have room for one face's more (3 side planes, 1
// face plane)
#define OCCL_MAX_PLANES 32
// I3D_occluder::face_flags
#define OCCLFF_FACING 0x1               // the face faces the camera (UpdateShadow)

// A convex body that hides what is behind it (PS2 I3D_occluder, 0x5ec bytes on PC; I3d_occluder.cpp). For the camera
// UpdateShadow makes the volume it hides: the planes of the faces turned to the camera, the planes through the camera
// and the silhouette's edges, and a plane along the view through the silhouette's farthest vertex. The scene keeps a
// ring of them, each sector a list of those in it (OCCL_UpdateOcclLists). The member names are guesses.
// VTABLE: LS3DF 0x1009c420
// VTABLE: LS3DF11 0x10099420
class I3D_occluder : public I3D_frame {
    // The driver's CreateFrame makes it; the sector keeps its occluders' list; the functions that prepare and cull by
    // the lists (I3d_occluder.cpp) and the portal walk's first pass (I3d_portal.cpp) read the planes and the ring
    friend class I3D_driver;
    friend class I3D_sector;
    friend void CullOcclsEachOther(I3D_sector *sct);
    friend void POIS_EnumProc(I3D_sector *sct);
    friend void ProcessOccludersInSector(I3D_sector *sct);
    friend void UOL_EnumProc(I3D_frame *frm);
    friend void OCCL_PrepareSector2(I3D_sector *sct);
    friend void CTP_EnumProcFirst(I3D_frame *root);
    I3D_occluder();
    ~I3D_occluder();

public:
    virtual LS3D_RESULT __stdcall LinkTo(I3D_frame *frame, uint flags);
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
private:
    virtual void LoadImage();

public:
    // PS2 name and parameters: copies the faces and the vertices, which are stride bytes apart
    virtual LS3D_RESULT __stdcall Build(const S_vector *verts, uint num_verts, const ushort *faces, uint num_faces,
        uint stride);

    // PS2 names
    void AddToRemoveFromSceneRing(I3D_scene *scene);
private:
    LS3D_RESULT Build();
public:
    void UpdateShadow();
    bool TestVertListW(int num, S_vector *verts);

private:
    uint num_verts;                     // 0x140
    uint num_faces;                     // 0x144
    S_vector *verts;                    // 0x148, in local space
    S_vector *verts_w;                  // 0x14c, in world space (UpdateV)
    ushort *faces;                      // 0x150, three vertex indices each
    I3D_occluder *prev_in_scene;        // 0x154, the scene's ring of occluders
    I3D_occluder *next_in_scene;        // 0x158
    ushort *edge_faces;                 // 0x15c, three for each face: the face across each edge (Build)
    uchar *edge_sides;                  // 0x160, and which of that face's edges it is
    S_plane *planes;                    // 0x164, one for each face, in world space (UpdateV)
    ushort *face_flags;                 // 0x168, one for each face: OCCLFF_*
    S_plane side_planes[OCCL_MAX_PLANES + 3]; // 0x16c, through the camera and the silhouette's edges (UpdateShadow)
    int num_side_planes;                // 0x39c
    S_plane face_planes[OCCL_MAX_PLANES + 1]; // 0x3a0, of the faces turned to the camera
    int num_face_planes;                // 0x5b0
    S_plane depth_plane;                // 0x5b4, along the view, through the silhouette's farthest vertex
    uint occl_flags;                    // 0x5c4, OCCLF_*
    I3D_scene *scene;                   // 0x5c8
    S_vector center;                    // 0x5cc, of the vertices' box in world space (UpdateV)
    float radius;                       // 0x5d8, of the sphere around it; Build sets 1, 0 means never built
    float radius_2;                     // 0x5dc, its square
    I3D_occluder *next_in_sector;       // 0x5e0, the sector's list (I3D_sector::occluders)
    I3D_sector *sector;                 // 0x5e4, the sector whose hull it is (I3D_sector::MakeReady)
    float dist;                         // 0x5e8, from the camera: CullOcclsEachOther takes the nearer ones first
};

// SYNTHETIC: LS3DF 0x1003a500
// SYNTHETIC: LS3DF11 0x10038a40
// I3D_occluder::`scalar deleting destructor'

// The occluder file's static functions, defined before their callers as PS2 has them: VC6 emits them after
// ProcessOccluders, their first caller, so their markers would be out of address order there. They have no public
// symbol, so their names are the PDB's procedure names.
// FUNCTION: LS3DF 0x1003c2e0
// FUNCTION: LS3DF11 0x1003a820
// CullOcclsEachOther

// FUNCTION: LS3DF 0x1003c480
// FUNCTION: LS3DF11 0x1003a9c0
// POIS_EnumProc
