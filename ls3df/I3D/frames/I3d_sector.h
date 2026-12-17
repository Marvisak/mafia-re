#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// A sector's sound environment (PS2 S_sector_sound_properties, 0x68 bytes): the EAX 3.0 listener properties, scaled to
// 0..1 or in milliseconds, which the scene converts (I3D_scene::m_UpdateSoundProperties). The members are named after
// the EAX properties they give; the sector file has SetupDefaults and MakeBlend (PS2 names).
struct S_sector_sound_properties {
    float room_lf;                      // 0x00
    float room_hf;                      // 0x04
    int decay_time;                     // 0x08, in ms
    float decay_hf_ratio;               // 0x0c
    float reflections;                  // 0x10
    int reflections_delay;              // 0x14, in ms
    float reverb;                       // 0x18
    int reverb_delay;                   // 0x1c, in ms
    float environment_diffusion;        // 0x20
    int blend_time;                     // 0x24, in ms: how long the renderer blends into the sector's environment
    float decay_lf_ratio;               // 0x28
    float room;                         // 0x2c
    int echo_time;                      // 0x30, in ms
    float echo_depth;                   // 0x34
    int modulation_time;                // 0x38, in ms
    float modulation_depth;             // 0x3c
    float room_rolloff_factor;          // 0x40
    float air_absorption_hf;            // 0x44
    float hf_reference;                 // 0x48
    float lf_reference;                 // 0x4c
    S_vector reflections_pan;           // 0x50
    S_vector reverb_pan;                // 0x5c

    S_sector_sound_properties() {}

    void SetupDefaults();
    // H&D's: the blend of ssp1 and ssp2, blend from 0 (all ssp1) to 1 (all ssp2)
    void MakeBlend(const S_sector_sound_properties &ssp1, const S_sector_sound_properties &ssp2, float blend,
        bool use_eax = true);
};

// SetSoundData's and GetSoundData's index (PS2 type): the members of S_sector_sound_properties in order, the two pans
// last (the names are guesses)
enum I3D_SECTOR_SOUND_DATA_INDEX {
    SSD_ROOM_LF,
    SSD_ROOM_HF,
    SSD_DECAY_TIME,
    SSD_DECAY_HF_RATIO,
    SSD_REFLECTIONS,
    SSD_REFLECTIONS_DELAY,
    SSD_REVERB,
    SSD_REVERB_DELAY,
    SSD_ENVIRONMENT_DIFFUSION,
    SSD_BLEND_TIME,
    SSD_DECAY_LF_RATIO,
    SSD_ROOM,
    SSD_ECHO_TIME,
    SSD_ECHO_DEPTH,
    SSD_MODULATION_TIME,
    SSD_MODULATION_DEPTH,
    SSD_ROOM_ROLLOFF_FACTOR,
    SSD_AIR_ABSORPTION_HF,
    SSD_HF_REFERENCE,
    SSD_LF_REFERENCE,
    SSD_REFLECTIONS_PAN,                // through a const S_vector *
    SSD_REVERB_PAN,
    SSD_LAST,
};

// I3D_sector::sct_flags (names guessed; PRIMARY to NEAR are the scene's four sectors)
#define SCTF_VISIBLE 0x1                // the portals let the camera see into it this frame (ParsePortalsInSector; the
                                        // scene's weather system shows only where the primary sector has it)
#define SCTF_IN_WALK 0x2                // on the portal walk's stack (ParsePortalsInSector)
#define SCTF_PREPARED 0x4               // MakeReady was called: the sector has its hull's planes
#define SCTF_CULLED 0x10                // its frames were culled this frame (CullThruPortal's CTP_EnumProcFirst)
#define SCTF_OCCLUDER 0x40              // MakeReady makes an occluder of the hull
#define SCTF_OCCLUDER_OFF 0x80          // the walk came back into it through a portal without a twin: the occluder
                                        // made of its hull hides nothing (ProcessOccluders)
#define SCTF_FAR_NO_CHILDREN 0x100      // from the file, Duplicate keeps it: seen through a portal past its range
                                        // (CTP_PartlyOffPortal), the walk culls its frames but not their children
                                        // (CTP_EnumProc)
#define SCTF_PRIMARY 0x200
#define SCTF_SOUND_FADE_IN 0x400        // the renderer blends into the sound environment, not out of it
#define SCTF_SOUND_CHANGED 0x800        // the sound properties are to be given to the listener
#define SCTF_BACKDROP 0x1000
#define SCTF_OMNI 0x2000
#define SCTF_NEAR 0x4000

class I3D_portal;
class I3D_occluder;

// A part of the scene closed by its hull (PS2 I3D_sector, 0x234 bytes on PC; I3d_sector.cpp), which holds the lights
// and sounds that reach into it and the portals that lead out of it. The member names are guesses.
// VTABLE: LS3DF 0x1009ca88
// VTABLE: LS3DF11 0x10099a88
class I3D_sector : public I3D_frame {
    // The driver's CreateFrame and the scene's CreateSector make it
    friend class I3D_driver;
    friend class I3D_scene;
    I3D_sector();
    ~I3D_sector();

public:
    virtual LS3D_RESULT __stdcall SetName(const char *new_name);
private:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void UpdateV();
    virtual void LoadImage();

public:
    // PS2 names, in PS2's order, without its CheckPointDepth
    virtual void __stdcall AddLight(I3D_light *light);
    virtual LS3D_RESULT __stdcall DeleteLight(I3D_light *light);
    virtual void __stdcall AddSound(I3D_sound *sound);
    virtual LS3D_RESULT __stdcall DeleteSound(I3D_sound *sound);
    virtual LS3D_RESULT __stdcall SetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index, uint data);
    virtual uint __stdcall GetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index) const;
    // Whether the point is inside the sector: its world box and its hull
    virtual bool __stdcall CheckPoint(const S_vector &pos);

#ifdef LS3DF_ENGINE // PS2 name: the engine's is defined behind LoadImage (I3d_sector.cpp), where PS2 has it
    virtual void __stdcall SetGroupBits(uint bits);
#else
    virtual void __stdcall SetGroupBits(uint bits)
    {
        group_bits = bits;
        lights_changed++;
    }
#endif
private:
    // PS2 names
    void UpdateCHPlanesW();
public:
    void AddToRemoveFromSceneRing(I3D_scene *scene);
    void MakeReady();

    uint lights_changed;                // 0x140, counts the changes to its lights (the name is a guess)
    C_list<I3D_light *> lights;         // 0x144, the lights that reach into it
    int num_fog_lights;                 // 0x154, of the fog types
    C_list<I3D_sound *> sounds;         // 0x158
    S_sector_sound_properties sound_props; // 0x168
    uint sct_flags;                     // 0x1d0, SCTF_*
    uint group_bits;                    // 0x1d4
    int num_verts;                      // 0x1d8, the hull's
    int num_faces;                      // 0x1dc
    S_vector *verts;                    // 0x1e0
    ushort *faces;                      // 0x1e4, three vertex indices each
    float sound_blend;                  // 0x1e8, the renderer's blend into the sound environment, 0 to 1; its sounds'
                                        // volumes follow it
    uint sound_blend_time;              // 0x1ec, the time of the blend's last step, in ms
    I3D_light *fog_light;               // 0x1f0, the fog light of the lights that is on
    C_list<I3D_portal *> portals;       // 0x1f4, its own, leading out
    C_list<I3D_portal *> portals_in;    // 0x204, the other sectors' that lead into it
    I3D_scene *scene;                   // 0x214
    int num_planes;                     // 0x218, the hull's in world space (UpdateCHPlanesW)
    S_plane *planes;                    // 0x21c
    I3D_sector *next_in_scene;          // 0x220, the scene's ring of sectors
    I3D_sector *prev_in_scene;          // 0x224
    I3D_occluder *occluders;            // 0x228, the occluders in it, linked through their next_in_sector
                                        // (OCCL_UpdateOcclLists)
    I3D_occluder *occluder;             // 0x22c, made of the hull by MakeReady (SCTF_OCCLUDER)
    I3D_frame *last_visual;             // 0x230, the last of its visuals to render (m_pNextVisual), the sector itself
                                        // while there are none (the portals' CullThruPortal_First)
};

// SYNTHETIC: LS3DF 0x1004ee60
// SYNTHETIC: LS3DF11 0x1004ccc0
// I3D_sector::`scalar deleting destructor'

// SetName's buffer, a function-local static: VC6 puts it into the PDB under its plain name
// GLOBAL: LS3DF 0x100a86e0
// GLOBAL: LS3DF11 0x100a5848
// name
