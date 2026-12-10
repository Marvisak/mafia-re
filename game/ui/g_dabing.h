#pragma once

#include "Main.h"

#include <vector>

class I3D_sound;
class I3D_frame;
class I3D_visual;
class I3D_model;
class C_human;
struct S_cutscene_dabing;
struct S_cutscene_morph;

// The dubbing, the characters' speech (PS2 g_dabing.cpp, "dabing" Czech for dubbing): sixteen speaking channels, each
// a speech's sound and face data for a speaker, and the cutscenes' face morphs.

// The speaking channels (PS2's 16 of dabingChanel; the PC's are 0x44 bytes, PS2's 0x48)
#define NUM_DABING_CHANELS 16

// S_dabing_chanel::state (the names are ours)
#define DABING_STATE_FREE 0             // DabingGetFreeChanel takes it
#define DABING_STATE_READY 1            // a speaker set (DabingSetHuman, DabingSetModel), no speech yet
#define DABING_STATE_SPEAKING 2         // the face follows the speech's frames
#define DABING_STATE_FADING 3           // the speech ended (DabingTick, DabingStop): the mouth closes over fade_time
// A speech with neither sound nor data, only its subtitle: DabingSpeak gives it a fade_time of 30 ms a character and a
// second, which DabingTick waits out, the face left alone
#define DABING_STATE_SUBTITLE 4
// A speech of kind 5 without a sound of its own, which DabingSpeak gives the scene's sound frame "14_Coucou": the
// scene's, so DabingDone leaves it alone (PS2's DabingDone tests the same 5); DabingTick takes the channel's time from
// the sound's position, the speech never ending by it
#define DABING_STATE_SCENE_SOUND 5

// A speech's frames are 40 ms apart, and the mouth closes over 200 ms after it (the names are ours)
#define DABING_FRAME_TIME 40
#define DABING_FADE_TIME 200

// DabingSpeak's kind, by what it sets (the names are guesses): the sound's type and range and the distance within
// which the subtitle shows. Any other kind (0, the humans' ordinary speech) is a spot sound with a cone.
#define DABING_KIND_NEAR 1              // a point sound, the subtitle within 25
#define DABING_KIND_AMBIENT 2           // an ambient sound, the subtitle everywhere
#define DABING_KIND_CUTSCENE 3          // an ambient sound, the subtitle always (DabingCutscene's)
#define DABING_KIND_NO_POSITION 4       // an ambient sound from a software buffer, the subtitle always
#define DABING_KIND_SCENE_SOUND 5       // the scene's own sound "14_Coucou" (DABING_STATE_SCENE_SOUND)
#define DABING_KIND_FAR 6               // a point sound, the subtitle within 80

// A frame of a speech's data, tables\dat\<speech>.dat (the name is ours): the weights of the face's levels, 0 to
// 255, in another order than S_dabing_chanel::weight. The data starts with a header the size of a frame, whose
// first dword counts the frames and the header.
struct S_dabing_frame
{
    uchar weight[6];
    uchar unknown_6[2];                 // the record's last two bytes, file data
};

// A speaking channel (the name is ours, PS2's array is dabingChanel; the members' names are ours, after DabingSpeak's
// and DabingSetHuman's use), 0x44 bytes
struct S_dabing_chanel
{
    uint *data;                         // 0x0, tables\dat\<speech>.dat, new
    uint time;                          // 0x4, the speech's time
    uint fade_time;                     // 0x8, the time left of DABING_STATE_FADING or DABING_STATE_SUBTITLE
    int state;                          // 0xc, DABING_STATE_*
    uchar unknown_10[4];                // 0x10, untouched
    I3D_sound *sound;                  // 0x14, sounds\<speech>.wav, a sound frame of the driver's
    // 0x18, the speaker's frame (DabingSetHuman's, the actor's; DabingSetModel's), which the sound is linked to where
    // the face has no "neck", and whose distance from the camera decides whether DabingSpeak shows the subtitle
    I3D_frame *speaker_frame;
    I3D_visual *face;                   // 0x1c, the speaker's single morph "base", whose weights the speech sets
    // The speaker's targets "targetN" and "targetE" (DabingSetHuman's, C_human's), which the cutscenes link to a frame
    // (DabingLinkTargets) and DabingUpdateFrames updates while they are on
    I3D_frame *target_n;                // 0x20
    I3D_frame *target_e;                // 0x24
    float weight[6];                    // 0x28, the face's last weights, which the next speech blends from
    float blend;                        // 0x40, how far the speech has blended from them, 0 to 1
};

// The levels of a morph's regions that DabingTick clears (the name is ours)
#define DABING_MORPH_LEVELS 8

// A morph of a speaking face (PS2's name, 0x10 bytes; the members' names are ours): in regions 0 and 1 the face
// goes from one level to another over the duration
struct G_DabingMorphObj
{
    I3D_visual *visual;                 // 0x0
    uint duration;                      // 0x4
    uint time;                          // 0x8
    uchar level[2][2];                  // 0xc, for each region the level it goes from and the one it goes to
};

// DabingLinkTargets' which (the names are ours)
#define DABING_TARGET_E 0x1
#define DABING_TARGET_N 0x2

// S_cutscene_dabing::speech besides a speech (the names are ours): the channel's speaker taken from the scene's model
// named in the item, and the channel's targets linked to the scene's frame named in the item (or unlinked without
// a name), their low bits DabingLinkTargets' which
#define DABING_CUTSCENE_NONE 0
#define DABING_CUTSCENE_SPEAKER 1
#define DABING_CUTSCENE_TARGETS 0xffffffff
#define DABING_CUTSCENE_TARGET_N 0xfffffffe
#define DABING_CUTSCENE_TARGET_E 0xfffffffd

// PS2 names
extern S_dabing_chanel dabingChanel[NUM_DABING_CHANELS];
extern std::vector<G_DabingMorphObj> G_DabingMorphActive;

// PS2 names: the channels cleared, and their sounds released at the game's end
void DabingInit();
void DabingDone();
// PS2 names, what the scripts' speech calls: the last channel that isn't speaking (the last one if all are), the
// speaker of a channel (its face reset and set to a closed mouth), its speech (with subtitle its text shows too, near
// the camera; kind, 1 to 6, picks the sound's type and range), and whether the channel still speaks
int DabingGetFreeChanel();
void DabingSetHuman(int chanel, C_human *human);
// The speaker of a channel by its model (PS2 name), C_recorder::Speak's and the cutscenes': its face is the model's
// "base", reset
void DabingSetModel(int chanel, I3D_model *model);
// Each channel's face gets its weights back, in each of three regions the first level 1, the other four 0; then the
// channels' data and sounds are freed (the data first, where DabingDone frees the sound first) and the channels
// cleared, as DabingDone does (PC only, the name is ours; C_recorder::Close calls it)
void DabingReset();
// The channels forget a human (PS2 name), which C_game::InvalidateActor calls: those he speaks on are reset and cleared
void DabingInvalidate(C_human *human);
void DabingSpeak(int chanel, uint speech, bool subtitle, uint kind);
// The channel's targets (which, DABING_TARGET_*) linked to frame and switched on, or switched off for NULL, where the
// channel has a speaker (PC only, the name is ours; DabingCutscene's)
void DabingLinkTargets(int chanel, I3D_frame *frame, uint which);
bool DabingIsSpeaking(int chanel);
// The channel's speech ended, its sound stopped (PS2 name), but a scene sound's (DABING_STATE_SCENE_SOUND), which
// C_game::DeathHumanTalk calls
void DabingStop(int chanel);
// The channels' targets that are on updated (PC only, the name is ours; C_recorder::Tick's)
void DabingUpdateFrames();
// The channels' speech and the faces' morphs moved on by the time passed, which C_game::Tick calls (PS2 name)
void DabingTick(uint time);
// The channels' sounds paused, or played again from the speech's time (PS2 name; PS2's ignores the second parameter,
// the names are ours), which C_game::PauseAllSounds and PlayAllSounds call
void DabingPauseSounds(bool pause, bool unused);
// The cutscene's (C_recorder::Tick's, the names are ours): an item of its dubbing track (a speech of the channel, its
// speaker or its targets, S_cutscene_dabing::speech), and a morph of its morphs track added to G_DabingMorphActive
// (the face the scene's morph named in the item)
void DabingCutscene(const S_cutscene_dabing *item);
void DabingCutsceneMorph(const S_cutscene_morph *item, uint time);
