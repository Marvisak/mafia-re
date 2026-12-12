#pragma once

#include "I3D/I3d_common.h"

// An animation's keys for one frame (I3D_animation_set's data, names guessed): the ANIMF_* flags (a word, padded to
// 4 bytes), then a track for each flag, in the order rotation, position, scale, notes. A track is the number of keys
// (a word), their times (words, in 1/25 s) and their values: S_quats, S_vectors, notes (words) or string notes
// (pointers). Each but the notes' ends aligned to 4 bytes, and the string notes' values start aligned.
#define ANIMF_POS 0x2
#define ANIMF_ROT 0x4
#define ANIMF_SCALE 0x8
#define ANIMF_NOTE 0x10
#define ANIMF_NOTE_STRING 0x20
// The keys' layout (the names are guesses)
#define ANIM_TIME_UNIT 40               // a key time's unit in ms (1/25 s)
#define ANIM_ROT_KEY_WORDS 9            // a rotation key in its track, in words: the time and an S_quat
#define ANIM_VECTOR_KEY_WORDS 7         // a position or scale key: the time and an S_vector

// An animation set's animation of one frame (the name is a guess)
struct ANIMSET_TAB {
    const char *frame_name;
    const ushort *keys;                 // 0x04, see ANIMF_*
};

// An animation file's data as the loader leaves it, in one block (the names are guesses): the number of frames and the
// end time (in 1/25 s), then each frame's name and keys. The pointers are offsets into the block, which Open turns
// into addresses, the string notes' relative to the end of their track.
struct S_anim_set_data {
    ushort num_anims;
    ushort end_time;                    // 0x02
    ANIMSET_TAB anims[1];              // 0x04
};

// An animation file's frames' keys (PS2 I3D_animation_set, 0x14 bytes on PC), reference counted. The PS2 build's has
// no vtable and keeps the file's name; the PC's has neither the name nor the PS2's Close and destructor out of line.
// The key functions take a frame's index (a "link", as their messages say) and a key's.
// VTABLE: LS3DF 0x1009b3e0
// VTABLE: LS3DF11 0x100983e0
class I3D_animation_set {
    // The driver's CreateAnimationSet makes it; the interpolator set reads its options; the loader (Load.cpp) fills it
    friend class I3D_driver;
    friend class I3D_IPolSet;
    friend LS3D_RESULT LoadAnimation(const char *file_name, uint flags, I3D_LOAD_CB_PROC *cb, void *context,
        I3D_animation_set *set);
    I3D_animation_set();
public:
    ~I3D_animation_set();
    void Close();

    // PS2 names but GetAnimLink (Insanity3D's), NumRotKeys, GetRotKey, NumPosKeys, NumSclKeys, GetSclKey and
    // GetNoteKeyStr (their messages')
    virtual int __stdcall Release();
    virtual LS3D_RESULT __stdcall Open(const char *file_name, uint flags, I3D_LOAD_CB_PROC *cb, void *context);
    virtual int __stdcall GetEndTime() const;
    virtual int __stdcall NumAnimations() const;
    virtual const char *__stdcall GetAnimLink(int index) const;
    virtual int __stdcall GetAnimIndex(const char *frame_name) const;
    virtual int __stdcall NumPosKeys(uint link) const;
    virtual LS3D_RESULT __stdcall GetPosKey(uint link, uint key, int &time, S_vector &pos) const;
    virtual int __stdcall NumRotKeys(uint link) const;
    virtual LS3D_RESULT __stdcall GetRotKey(uint link, uint key, int &time, S_quat &rot) const;
    virtual int __stdcall NumSclKeys(uint link) const;
    virtual LS3D_RESULT __stdcall GetSclKey(uint link, uint key, int &time, S_vector &scale) const;
    virtual int __stdcall NumNoteKeys(uint link, int *is_note) const;
    virtual LS3D_RESULT __stdcall GetNoteKey(uint link, uint key, int &time, short &note) const;
    virtual LS3D_RESULT __stdcall GetNoteKeyStr(uint link, uint key, int &time, const char *&note) const;

    void AddRef()
    {
        ref++;
    }

    // PS2 name: the animations
    const ANIMSET_TAB *GetAnims() const;

    // The game's (the name is ours; defined behind the class)
    void SetOptions(uint o);

    int ref;                            // 0x04
private:
    uint options;                       // 0x08, the animations' I3DANIMOP_* where SetAnimation gets none
    uint unknown_0c;                    // 0x0c, nothing touches it, not even the constructor (PS2's set keeps its
                                        // file's name after the options)
    S_anim_set_data *data;              // 0x10
};

// FUNCTION: GAME 0x47ad30
inline void I3D_animation_set::SetOptions(uint o)
{
    options = o;
}
