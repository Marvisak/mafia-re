#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"

// A sound's type (PS2 type; the names are Insanity3D's, which has the same first four values)
enum I3D_SOUNDTYPE {
    I3DSOUND_NULL,                      // silent: SetOn switches it off
    I3DSOUND_POINT,                     // fades out with the distance
    I3DSOUND_SPOT,                      // and outside its cone
    I3DSOUND_AMBIENT,                   // everywhere at its volume; the only type for a sound without a 3D buffer
};

// I3D_sound::Open's flags (Insanity3D's name for the same value and role)
#define I3DLOAD_SOUND_FREQUENCY 0x8     // the source's frequency can be changed (ISND_FREQUENCY)

// I3D_sound::snd_flags (the names are guesses): what m_UpdateSound has to give the voice, and the playing's own state
#define SOUNDF_POS 0x1                  // the position
#define SOUNDF_DIR 0x2                  // the direction
#define SOUNDF_RANGE 0x4                // SetRange: the scaled ranges are to be computed again
#define SOUNDF_VOLUME 0x8               // SetVolume: the volume is given to the voice even if it changed little
#define SOUNDF_OUTVOL 0x10              // SetOutVol
#define SOUNDF_FREQUENCY 0x20           // SetFrequency
#define SOUNDF_CONE 0x40                // SetCone
#define SOUNDF_SCALE 0x80               // the scaled ranges are to be computed again
#define SOUNDF_TYPE 0x100               // SetSoundType: the voice's 3D mode is to be set
#define SOUNDF_CAMERA_SECTOR 0x200      // the camera is in one of its sectors (SetOn)
#define SOUNDF_FADE_IN 0x400            // fade's direction, in its areas (SetOn)
#define SOUNDF_FADE_OUT 0x800
#define SOUNDF_PLAY 0x1000              // the voice is to be started by the next m_UpdateSound
#define SOUNDF_VELOCITY 0x2000          // SetVelocity

// I3D_sound::state (the names are guesses; PS2's m_SetState sets it)
enum {
    SOUNDSTATE_STOP = 1,
    SOUNDSTATE_PLAY,
    SOUNDSTATE_PAUSE,                   // out of range: the voice is stopped, the time keeps running
    SOUNDSTATE_RESUME,                  // m_UpdateSound switches it on again
    SOUNDSTATE_NOCAMERA,                // switched on without a camera: m_UpdateSound switches it on again
};

// A sound in the scene (PS2 I3D_sound, 0x1ec bytes on PC; I3d_sound.cpp), which plays a source through a 3D sound of
// the sound driver, its voice. Insanity3D's I3D_sound gives the names of the members whose roles agree (voice,
// snd_src, snd_flags, snd_type, open_flags, the ranges, volumes, cone and pause members); the others are guesses.
// VTABLE: LS3DF 0x1009ce78
// VTABLE: LS3DF11 0x10099e78
class I3D_sound : public I3D_frame {
    // The driver's Render updates the sounds and their voices; a sector and an area keep themselves in a sound's
    // lists; the sound driver stops the sounds it closes
    friend class I3D_driver;
    friend class I3D_sector;
    friend class I3D_area;
    friend class ISND_driver;
    I3D_sound();
    ~I3D_sound();

public:
    // The game's (PS2 names). In PS2's order but for SetVelocity, which comes after GetRange and GetCone there.
    virtual LS3D_RESULT __stdcall Open(const char *file_name, uint flags, I3D_LOAD_CB_PROC *cb, void *context);
    // Whether the voice plays, or with real false whether the sound would (it keeps time while paused)
    virtual bool __stdcall IsPlaying(bool real) const;
    virtual void __stdcall SetSoundType(I3D_SOUNDTYPE type);
    // The volume is 1 up to range_n, falls to mid_vol at range_mid of the way to range_f and to 0 at range_f
    virtual void __stdcall SetRange(float near_range, float far_range, float mid, float mid_vol);
    virtual void __stdcall SetCone(float in_angle, float out_angle);
    virtual void __stdcall SetOutVol(float vol);
    virtual void __stdcall SetVolume(float vol);
    virtual void __stdcall SetLoop(bool loop);
    virtual LS3D_RESULT __stdcall SetCurrTime(uint time);
    virtual void __stdcall SetFrequency(float freq);
    virtual void __stdcall GetRange(float &near_range, float &far_range, float &mid, float &mid_vol) const;
    virtual void __stdcall GetCone(float &in_angle, float &out_angle) const;
    virtual uint __stdcall GetCurrTime() const;
    virtual uint __stdcall GetPlayTime() const;
    virtual void __stdcall SetOn(bool on, bool update);
    virtual void __stdcall SetVelocity(const S_vector &v);
    virtual void __stdcall ForceUpdate();

    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void LoadImage();

    // Out of line at the file's end, for the vtable
    // FUNCTION: LS3DF 0x10059420
    // FUNCTION: LS3DF11 0x10056ae0
    virtual void __stdcall SetOn(bool on)
    {
        SetOn(on, false);
    }

    // PS2 names
    void m_Pause();
private:
    void m_UpdateSound();
public:
    void m_SetState(uchar new_state);

    float GetRangeVolume(float dist) const;

    // The game's (defined behind the class)
    const float &GetVolume() const;

    // For the code outside the class and its friends. GetSoundSource, GetOutVol and GetOpenFlags are H&D Deluxe's
    // names (virtual there); GetLoop's is a guess
    ISND_source *const &GetSoundSource() const { return snd_src; }
    const bool &GetLoop() const { return loop; }
    const float &GetOutVol() const { return volume_out; }
    const uint &GetOpenFlags() const { return open_flags; }

private:
    uint snd_flags;                     // 0x140, SOUNDF_*
    uchar state;                        // 0x144, SOUNDSTATE_*
public:
    uint priority;                      // 0x148, the voice's Play's
private:
    uint last_update_count;             // 0x14c, the frame's m_UpdateCount as of the voice's last placing (the name is
                                        // ours): the renderer places the voice again where the count differs, and
                                        // sets the count back to it, which stays the constructor's 0
    uint start_time;                    // 0x150, timeGetTime when it played from the start
    uint pause_time;                    // 0x154, timeGetTime when it paused
    uint pause_pos;                     // 0x158, the position it paused at
    ISND_3Dsound *voice;                // 0x15c
    ISND_source *snd_src;               // 0x160
    bool loop;                          // 0x164
    float range_n;                      // 0x168
    float scaled_range_n;               // 0x16c, scaled by the world scale
    float range_f;                      // 0x170
    float scaled_range_f;               // 0x174
    float scaled_range_f_2;             // 0x178, its square
    float range_mid;                    // 0x17c, of the way from range_n to range_f
    float scaled_range_mid;             // 0x180, the distance
    float range_mid_vol;                // 0x184, the volume there
    float volume_out;                   // 0x188, outside the cone
    float volume;                       // 0x18c
    float virtual_volume;               // 0x190, the voice's
    float frequency;                    // 0x194, of the source's
    uint open_flags;                    // 0x198, ISND_*: the source's
    I3D_SOUNDTYPE snd_type;             // 0x19c
    float cone_in;                      // 0x1a0
    float cos_cone_in;                  // 0x1a4, of half of it
    float cone_out;                     // 0x1a8
    float cos_cone_out;                 // 0x1ac
    I3D_sector *fade_sector;            // 0x1b0, whose blend it follows (SCTF_SOUND_FADE_IN)
    float fade;                         // 0x1b4, its fading's volume, 0 to 1, -1 when it doesn't fade
    uint fade_time;                     // 0x1b8, timeGetTime at its last step
    uint fade_length;                   // 0x1bc, in ms
    S_vector velocity;                  // 0x1c0
    C_list<I3D_sector *> sectors;       // 0x1cc, the sectors it sounds in (I3D_sector::AddSound)
    C_list<I3D_area *> areas;           // 0x1dc, the areas it sounds in (I3D_area::AddSound)
};

// FUNCTION: GAME 0x47ae20
inline const float &I3D_sound::GetVolume() const
{
    return volume;
}

// SYNTHETIC: LS3DF 0x100577c0
// SYNTHETIC: LS3DF11 0x10054e80
// I3D_sound::`scalar deleting destructor'
