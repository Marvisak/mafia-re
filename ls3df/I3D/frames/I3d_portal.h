#pragma once

#include "I3D/I3d_common.h"

// I3D_portal::portal_flags (the names are guesses; the loader reads them)
#define PORTALF_OCCLUDED 0x2            // an occluder hides it (OCCL_PrepareSector2)
#define PORTALF_ON 0x4                  // the walk goes through it (SetOn; set by the constructor)
#define PORTALF_PASSED 0x8              // the walk went through it this frame
#define PORTALF_RANGE_STOP 0x10         // farther than its range, the walk doesn't go through it, else it goes on with
                                        // the frames' children only in the sectors' own hierarchies
#define PORTALF_DIVIDES 0x20            // reported: it divides its sector (ReportBadPortals)
#define PORTALF_IN_PORTAL 0x80          // it has the place of another portal of its sector

// I3D_portal::parse_flags (the names are guesses): ParsePortal's vertices' sides of the camera
#define PORTALPF_SOME_BEHIND 0x1        // a vertex is behind the camera
#define PORTALPF_ALL_BEHIND 0x2         // all are

// A portal between sectors (PS2 I3D_portal, 0x150 bytes on PC; not a frame; I3d_portal.cpp). The scene keeps a ring of
// them. The portals of two sectors that have the same place are twins, each leading into the other's sector; one
// without a twin leads into the sector its first vertex is in (UpdatePortalInterconnection). The member names are
// guesses.
// VTABLE: LS3DF 0x1009c738
// VTABLE: LS3DF11 0x10099738
class I3D_portal {
    // The scene keeps the portals' ring, a sector its own; the portal walk (I3d_portal.cpp) and the occluders'
    // sector setup read the shape, the twin and the clip rectangles
    friend class I3D_scene;
    friend class I3D_sector;
#ifdef I3D_FULL
    friend void CullThruPortal(I3D_frame *frm, I3D_portal *portal, uint flags);
    friend void ParsePortal(I3D_portal *parent, I3D_portal *p, bool in);
    friend void ParsePortalsInSector(I3D_sector *sct, I3D_portal *p);
    friend void UpdatePortalInterconnection(I3D_scene *scene);
    friend void ReportBadPortals(I3D_scene *scene);
    friend void ProcessPortals(I3D_scene *scene);
    friend void OCCL_PrepareSector2(I3D_sector *sct);
#endif
public:
    // PS2 names
    I3D_portal();
    ~I3D_portal();
    void AddToSceneRing(I3D_scene *scene);
    void UpdatePortal();
    void LoadImage();

    // PC only (the names are guesses): the game switches a portal and its twin
    virtual void __stdcall SetOn(bool on);
    virtual bool __stdcall IsOn() const;

private:
    int num_verts;                      // 0x04
    uint portal_flags;                  // 0x08, PORTALF_*
    float range_2;                      // 0x0c, the square of the distance from the camera, at the field of view's
                                        // correction, out to which it is all seen (PORTALF_RANGE_STOP), 0 for any
    uchar unknown_10[0x14];
    D3DVECTOR verts[8];                 // 0x24, in its sector's space (a constructor would construct them)
    D3DVECTOR verts_w[8];               // 0x84, in world space (UpdatePortal)
    S_plane plane;                      // 0xe4, in world space, facing out of its sector
    I3D_sector *sector;                 // 0xf4, the sector it leads out of
    I3D_sector *connect_sector;         // 0xf8, the one it leads into
    I3D_portal *twin;                   // 0xfc, the other sector's portal at its place: an occluder doesn't hide that
    I3D_portal *prev_in_scene;          // 0x100, the scene's ring of portals
    I3D_portal *next_in_scene;          // 0x104
    uchar parse_flags;                  // 0x108, PORTALPF_*
    I3D_scene *scene;                   // 0x10c
    S_vector center;                    // 0x110, of its box in world space
    float radius;                       // 0x11c, of the sphere around it
    S_vector rect_min, rect_max;        // 0x120, its vertices' box on the screen (x and y, -1 to 1; ParsePortal)
    S_vector clip_min, clip_max;        // 0x138, rect cut down to the box of the portals the walk came through
};

// The initializer of the portal file's CTP_VFnormals, empty (S_vector's constructor is): the fifth $E5 in link order,
// after the model file's
// SYNTHETIC: LS3DF 0x10041de0
// SYNTHETIC: LS3DF11 0x1003fe60
// $E5

// The sectors' file's counts of the sectors' and the portals' changes (PS2 names)
extern int portalVersion;
extern int sectorVersion;
