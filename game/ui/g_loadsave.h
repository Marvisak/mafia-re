#pragma once

#include "Main.h"

#include <vector>

#include "input/controls.h"

// The game's controls, each an entry of the controls' tables (C_controls::SetControl's index; the name is ours)
#define NUM_CONTROLS 60

// The controls' indices (the names are ours, after the controls menus' texts, optionsc1 and optionsc2). Those with two
// columns there have a secondary binding at the next index, CTRL_SECONDARY.
#define CTRL_FORWARD 0x00
#define CTRL_BACKWARD 0x02
#define CTRL_LEFT 0x04
#define CTRL_RIGHT 0x06
#define CTRL_WALK 0x08                  // "Walk / Run"
#define CTRL_ACTION 0x0a
#define CTRL_FIRE 0x0c
#define CTRL_CROUCH 0x0e
#define CTRL_JUMP 0x10
#define CTRL_AIM 0x12
#define CTRL_CYCLE_UP 0x14
#define CTRL_CYCLE_DOWN 0x16
#define CTRL_INVENTORY 0x18
#define CTRL_HIDE_WEAPON 0x19
#define CTRL_DROP_WEAPON 0x1a
#define CTRL_TOGGLE_RUN 0x1b            // "Toggle Run / Walk"
#define CTRL_RELOAD 0x1c
#define CTRL_SNIPER 0x1d                // "Sniper Mode"
#define CTRL_OBJECTIVES 0x1e
#define CTRL_MAP 0x1f                   // "City Map"
// 0x20 is in neither menu
#define CTRL_ACCELERATE 0x21
#define CTRL_BRAKE 0x23                 // "Brake / Reverse"
#define CTRL_STEER_LEFT 0x25
#define CTRL_STEER_RIGHT 0x27
#define CTRL_HANDBRAKE 0x29
#define CTRL_SPEED_LIMITER 0x2b
#define CTRL_GEAR_UP 0x2d
#define CTRL_GEAR_DOWN 0x2f
#define CTRL_HORN 0x31
#define CTRL_LOOK_LEFT 0x33
#define CTRL_LOOK_RIGHT 0x35
#define CTRL_CLUTCH 0x37
#define CTRL_GEARING 0x39               // "Manual/Auto Gearing"
#define CTRL_CAMERA 0x3a
#define CTRL_REPLACE_CAR 0x3b           // "Replace car (racing)"
#define CTRL_SECONDARY 1
// The player's controls come first, the car's from CTRL_ACCELERATE (the name is ours)
#define NUM_PLAYER_CONTROLS CTRL_ACCELERATE

// G_LoadSaveClass::Refresh's flags, which options it applies (the names are ours)
#define REFRESH_SOUND 0x1               // the sound driver's volume and the cars', which depends on it
#define REFRESH_MUSIC 0x2               // the videos' and the music's
#define REFRESH_GAMMA 0x4
#define REFRESH_FORCE_FEEDBACK 0x8
#define REFRESH_FF_PLAYER 0x10          // the player movement's force feedback, which Refresh doesn't apply
#define REFRESH_CARS 0x20               // the cars' volume
#define REFRESH_SPEECH 0x40             // the speech's volume, which Refresh doesn't apply
#define REFRESH_ALL 0xffffffff

// The flags of G_LoadSaveClass::DefaultControls and DefaultSettings (the names are ours, after the controls menu's
// pages, whose Reset to Defaults passes the page's flag to both): 0x80 clears the block first, the other bits choose
// groups of defaults, DefaultControls' DEFAULTS_PLAYER and DEFAULTS_CAR, DefaultSettings' DEFAULTS_OTHER and
// DEFAULTS_AUDIO_VIDEO (the Audio & Video menu's)
#define DEFAULTS_PLAYER 0x1
#define DEFAULTS_CAR 0x2
#define DEFAULTS_OTHER 0x4
#define DEFAULTS_AUDIO_VIDEO 0x8
#define DEFAULTS_CLEAR 0x80
#define DEFAULTS_ALL 0xffff

// The profiles' files that ProfileEnumFiles looks for, savegame\mafia000.sav to mafia031.sav (the name is ours)
#define MAX_PROFILES 32

// The longest name ProfileCreate gives a profile (the head has room for more; the name is ours)
#define PROFILE_NAME_LENGTH 0x1f

// The saved games' files of a profile that ProfileDelete removes with it, savegame\mafia<profile>.000 to .599 (the name
// is ours)
#define PROFILE_SAVE_FILES 600

// The garage's slots (the name is ours)
#define MAX_GARAGE_CARS 25

// S_profile_settings::cursor, the texts of the Cursor setting's choices (the names are ours)
#define CURSOR_CROSSHAIR 0
#define CURSOR_CENTER_POINT 1
#define CURSOR_BOTH 2                   // "Crosshair + Center Point"

class C_actor;
class C_car;
class G_EnabledCars;
class G_Stream;
class GM_LoadProgress;
struct S_garage_item;

// G_Profile_FileHead::magic and version (the names are ours)
#define PROFILE_MAGIC 'Prof'
#define PROFILE_VERSION 1

// A profile's head (the name is ours, after PS2's G_SaveGame_FileHead), 0x54 bytes: the first record of its file,
// savegame\mafia<number>.sav, which ProfileSave writes and ProfileEnumFiles reads from each file into the list
struct G_Profile_FileHead
{
    uint magic;                         // 0x0, PROFILE_MAGIC
    uint version;                       // 0x4, PROFILE_VERSION
    uint number;                        // 0x8, the file's
    uint unknown_c;                     // 0xc, 0 when saved; nothing reads it
    uchar name[0x34];                   // 0x10, the player's, which the profiles' menu shows
    uint freeride_enabled;              // 0x44, G_LoadSaveClass::freeride_enabled
    uint freeride_cars;                 // 0x48, G_LoadSaveClass::freeride_cars
    uint unknown_4c;                    // 0x4c, 0 when saved; nothing reads it
    uint race_cars;                     // 0x50, G_LoadSaveClass::race_cars
};

// G_Stream::magic of the saved games' files, and G_SaveGame_FileHead::magic, the same letters the other way round (the
// names are ours)
#define SAVEGAME_MAGIC 'SavG'
#define SAVEGAME_HEAD_MAGIC 'GvaS'

// G_SaveGame_FileHead::version, the only one SaveGameEnumFiles and SaveGameLoadHeader take (the name is ours)
#define SAVEGAME_VERSION 0x10

// SaveGameCreate's numbers from this one take the lowest number no saved game has (the name is ours)
#define SAVEGAME_NEW 100000

// The text database's names of the saved games, by their numbers from this id (the name is ours): SaveGameEnumFiles
// looks only for the numbers it has a name for, and a mission's script saves by the name's id (SaveGameFromScript)
#define TEXT_SAVEGAME_NAMES 5000

// SaveGameFromScript's console message, of the text database (the name is a guess)
#define TEXT_GAME_SAVED 0x89b

// The text database's "PLEASE WAIT ...", which C_game::Done and g_loadsave.cpp's PleaseWait show (the name is ours)
#define TEXT_PLEASE_WAIT 0x581

// A saved game's head (PS2's name; PS2's is 0x38 bytes, with G_SaveGame_Info's values), 0x18 bytes: the first record of
// its file, savegame\mafia<profile>.<number>, which SaveGameEnumFiles reads into the list, numbered after the file
struct G_SaveGame_FileHead
{
    uint magic;                         // 0x0, SAVEGAME_HEAD_MAGIC
    uint version;                       // 0x4, SAVEGAME_VERSION
    uint number;                        // 0x8, the file's
    uchar unknown_c[8];                 // 0xc, 0: SaveGameCreate clears them, nothing sets them
    // 0x14, G_LoadSaveClass::mission_name_id when it was saved: the saved game's name, TEXT_SAVEGAME_NAMES + number from
    // SaveGameFromScript (the name is ours)
    uint mission_name_id;
};

// What the load menu shows of a saved game (the name is ours; PS2 keeps it in G_SaveGame_FileHead), 0x20 bytes: the
// file's second record, which SaveGameLoadHeader reads with the head. The members' names are ours.
struct G_SaveGame_Info
{
    uint number;                        // 0x0, the saved game's, which GetScreenShotIdx takes
    uint unknown_4;                     // 0x4, 0 when saved
    uint time;                         // 0x8, when it was saved: the hour << 16 | the minute << 8 | the second
    uint date;                          // 0xc, the year << 16 | the month << 8 | the day
    // 0x10, the player's energy in percent of his highest, at least 1 for a player not dead; 100 without a player or C_game
    // not initialized
    uint health;
    uint play_time;                     // 0x14, G_IndicatorsClass::play_time, in ms
    uint unknown_18;                    // 0x18, 0 when saved
    uint steal_cars;                    // 0x1c, G_LoadSaveClass::steal_cars, which SaveGameLoad takes back
};

// The game's head of a saved game (PS2's name; PS2's is 0xb0 bytes, its mission's name 0x40), 0x108 bytes: the file's
// third record, which the game's record (C_game::SaveGameSave's) and the AI's follow. The members' names are ours.
struct G_SaveGame_GameHead
{
    char mission[0x20];                 // 0x0, the mission's name (C_mission::mission_name), which SaveGameLoad opens
    uint size;                          // 0x20, the game's record's, C_game::SaveGameGetSize's
    uint unknown_24;                    // 0x24, 0 when saved
    // 0x28, G_LoadSaveClass::garage's cars and shown_cars, their levels cleared (PS2's G_GarageClass::SaveGameSave
    // writes its 10 of each at 0x48 and 0x70)
    uint garage_cars[MAX_GARAGE_CARS];
    uint shown_cars[MAX_GARAGE_CARS];   // 0x8c
    uint groups_size;                   // 0xf0, AIManager's groups' record's (ai_groups::GetSize's), 0 for none
    uint follow_size;                   // 0xf4, its following's (ai_follow_manager::GetSize's)
    // The free ride's (S_freeride's), the densities in this order (PS2's too)
    uint freeride_active;               // 0xf8
    float freeride_police_density;      // 0xfc
    float freeride_traffic_density;     // 0x100
    float freeride_pedestrian_density;  // 0x104
};

// An actor's head in a saved game (PS2's name, the same 0x8c bytes; the members' names are ours), before its record
// (the actor's SaveGameSave's), which _SaveProc writes
struct G_SaveGame_ActorHead
{
    char name[0x40];                    // 0x0, the frame's
    char model[0x40];                   // 0x40, the model's file without its path, empty for a frame not a model
    int type;                           // 0x80, the actor's, ACTOR_*
    uint size;                          // 0x84, the record's, the actor's SaveGameGetSize
    // 0x88, the car's slot in G_LoadSaveClass::garage (PC only), -1 for none, which SaveGameLoad's unsigned test skips
    uint garage_slot;
};

// The profile's options (the name is ours), 0x5c bytes, which ProfileSave writes after the controls; DefaultSettings
// sets their defaults. The names are ours, after the texts of the menus that set them: the controls menu's Other page
// (optionsc3) and the Audio & Video menu (optionsa).
struct S_profile_settings
{
    float steering_linearity;           // 0x0, "Nonlinear / Linear"
    float blood_level;                  // 0x4, "Level of Blood"
    // The mouse camera's filter (G_Camera::Tick's CAMERA_P_MOUSE: each older movement weighs mouse_filter_base to the
    // power of mouse_filter_rate times its age in hundredths of a second); nothing else reads them, and no menu sets
    // them
    float mouse_filter_rate;            // 0x8
    float mouse_filter_base;            // 0xc
    uchar unknown_10[4];                // 0x10, written with the profile; nothing reads it
    float aiming_sensitivity_x;        // 0x14
    float aiming_sensitivity_y;         // 0x18
    float aiming_speed_x;               // 0x1c, "Max Aiming Speed X"
    float sound_volume;                 // 0x20, "Sounds"
    float music_volume;                 // 0x24
    float car_volume;                   // 0x28, "Cars"
    float speech_volume;                // 0x2c
    // 1 to 3 (Refresh resets others to 1): the camera G_Camera::Reset takes, the number of an
    // entry of the camera's cameraParams (where PS2's Reset takes 1)
    uint camera;                        // 0x30
    // The same for the car's cameras, 7 to 15, 7 otherwise: G_Camera::SetCar takes it, SetMode stores the car's
    // camera here (the name is ours)
    uint car_camera;                    // 0x34
    float gamma;                        // 0x38
    // Force feedback
    float ff_volume;                    // 0x3c, "Global Stick Volume"
    float ff_suspension;                // 0x40
    float ff_collisions;                // 0x44
    float ff_revs;                      // 0x48
    float ff_tire_grip;                 // 0x4c
    float ff_player_movement;           // 0x50
    uint cursor;                        // 0x54, CURSOR_*
    bool speedometer_mph;               // 0x58, "Miles per Hour" or "Kilometers per Hour"
    bool side_roll;                     // 0x59
    bool mouse_inverted;                // 0x5a, "Mouse control": "Inverted" or "Normal"
    bool subtitles;                     // 0x5b

    // The speech's volume against the sounds' (the sounds' is the sound driver's), which the voices and the dubbing
    // set (the name is ours): an inline call, as Do_ThrowCocotFromCar's out-of-line calls after its sound show
    float GetSpeechVolume() const { return speech_volume / (sound_volume + .01f) * .95f + .05f; }
};

// A car in the garage (the names are ours), which the slot's car descriptor and the car's actor occupy
struct S_garage_car
{
    uint car;                           // the car database's index and flags, 0 for a free slot
    C_car *actor;                       // 0x4
};

// S_freeride::flags, the free ride menu's check boxes (the names are ours)
#define FREERIDE_ROOF_OFF 0x100         // the car without its roof (C_car::OdjebajTuStrechu)

// The free ride's choices (PS2's name, the same 0x1c bytes; the members' names are ours), which the free ride menu
// sets through PS2's FreerideStoreA and FreerideStoreB, the main menu resets, and FreerideSetup, FreerideSetupAfter and
// FreerideSetupFromScript use
struct S_freeride
{
    uint car;                           // the car database's descriptor of Tommy's car
    uint flags;                         // 0x4, FREERIDE_*
    // 0x8, the place the free ride starts at, the frame emeth_<location> (1 to 7, the free ride menu's locations; 0
    // once FreerideSetupAfter has used it); PS2's FreerideGetState returns it
    uint location;
    // 0xc, the free ride menu's densities, which FreerideSetupFromScript gives the traffic in Free Ride Extreme
    float traffic_density;
    float pedestrian_density;           // 0x10
    float police_density;               // 0x14
    // 0x18, set by FreerideSetup, cleared by SaveGameNewGame, kept in the saved games: a free ride is on (the name is
    // a guess)
    bool active;
};

// G_LoadSaveClass::freeride_enabled, how much of the free ride is open (the names are ours, after the texts of the
// locations it opens): the small city only, then the city and the countryside by night too (GM_FreeRideTrack), then by
// day as well; above that also the main menu's Free Ride Extreme and the free ride menu's densities
#define FREERIDE_SMALL_CITY 0
#define FREERIDE_CITY 1
#define FREERIDE_COUNTRYSIDE 2
#define FREERIDE_EXTREME 3              // and the main menu's Free Ride Extreme, whose traffic takes the free ride
                                        // menu's densities (FreerideSetupFromScript)

// The keys G_Stream's encryption starts with (the names are ours): two dates, 23.10.1976 and 10.7.2002
#define STREAM_KEY1 0x23101976
#define STREAM_KEY2 0x10072002

// G_LoadSaveClass::replay_mode (the names are ours): ReplaySet's, the first ReplayTick of a recording turning
// REPLAY_RECORD_START into REPLAY_RECORD
#define REPLAY_RECORD_START -2
#define REPLAY_RECORD -1
#define REPLAY_OFF 0
#define REPLAY_PLAY 1

// The replay's buffer, a dword for each tick (PS2's replayBuffer; the name is ours)
#define REPLAY_LENGTH 0x4000

// The keys a tick of the replay keeps, the low bits of its dword (the name is ours)
#define REPLAY_KEYS 0x7f

// The save files' stream (PS2 G_Stream, in g_loadsave.cpp as on PS2; the members' names are ours), 0x3c bytes: a file
// read and written through the C library, the data encrypted with two running keys when crypt is set
class G_Stream
{
private:
    bool crypt;                         // 0x0, SetParams's
    bool unknown_1;                     // 0x1, SetParams's fourth parameter; nothing reads it (PS2's neither)
    uint key1;                          // 0x4
    uint key2;                          // 0x8
    uint magic;                         // 0xc, SetParams's, the file's kind (PROFILE_MAGIC)
    // The file's first bytes, which OpenRead reads and OpenWrite writes: the magic, 0, 1, then zeros
    uint head[6];                       // 0x10
    FILE *file;                         // 0x28
    bool unknown_2c;                    // 0x2c, Close returns whether this or unknown_2d is set; nothing sets them
    bool unknown_2d;                    // 0x2d, as unknown_2c
    uint size;                          // 0x30, WantWrite's (0x60b1a0)
    uint pos;                           // 0x34, PS2 adds the bytes moved to it (the name is a guess)
    void *buffer;                       // 0x38, WantWrite's

public:
    G_Stream();
    ~G_Stream();
    void SetParams(uint magic, bool crypt, bool unknown);
    // Opens the file for reading and reads its head, with the keys reset
    bool OpenRead(char *name);
    // Creates the file and writes its head, with the keys reset
    bool OpenWrite(char *name);
    bool Close();
    // A buffer of size bytes to write into, which Write writes (encrypted if crypt is set) and frees; Read reads
    // size bytes into a new one (decrypted). Both return the buffer, NULL for no bytes, which the caller frees
    // after Read (PS2 names).
    void *WantWrite(uint size);
    void Write();
    void *Read(uint size);
    // Encrypts size bytes (whole dwords) in place, the keys running on, as Decrypt reverses it (PS2's is empty)
    void Crypt(void *data, uint size);
    void Decrypt(void *data, uint size);
    // Writes size bytes from adr, through an encrypted copy if crypt is set; returns what fwrite wrote
    uint WriteAdr(void *adr, uint size);
    // Reads size bytes into adr, decrypted if crypt is set; returns what fread read
    uint ReadAdr(void *adr, uint size);
};

// The saved games, profiles and the game's progress (PS2 G_LoadSaveClass, g_loadsave.cpp), at least 0x5d8 bytes (the
// constructor clears 0x5d4). The PC's has PS2's G_GarageClass in it too.
class G_LoadSaveClass
{
    friend class C_game;
    friend class C_human;
    friend class C_mission;
    friend class C_program;
    friend class G_Camera;
    friend class G_IndicatorsClass;
private:
    std::vector<G_Profile_FileHead> profiles;   // 0x0, what ProfileEnumFiles found
    std::vector<G_SaveGame_FileHead> savegames; // 0x10, the profile's saved games
    G_Profile_FileHead profile;         // 0x20, the profile's head
    G_SaveGame_FileHead savegame;       // 0x74, the head SaveGameSelect copied (the name is ours)
    int replay_mode;                    // 0x8c, REPLAY_* (PS2's 0x2ac; the name is ours)
    bool unknown_90;                    // 0x90, set by Init (PS2's 0x2b0 the same); nothing reads it
    // 0x91, set by the constructor and while ProfileLoad reads the profile, cleared once the whole profile was read: a
    // failed load leaves the defaults (the name is ours)
    bool load_failed;
    uint race_cars;                     // 0x94, RaceCarsEnable's bits
    // 0x98, cleared by SaveGameNewGame: the cars EnableSteal lets steal (PS2's G_GarageClass 0x78), a bit for each
    // letter, which CanSteal tests against the car's (the name is ours)
    uint steal_cars;
    // 0x9c, FreerideEnableCar's bits, a bit for each letter, PS2's FreerideGetEnabledCars' (the name is ours)
    uint freeride_cars;
    S_garage_car garage[MAX_GARAGE_CARS];   // 0xa0, the cars AddCarByIdx and AddCarByActor add
    // 0x168, the garage's cars when GarageShowResultsProc showed them last, cleared with them (the name is ours)
    uint shown_cars[MAX_GARAGE_CARS];
    // Cleared by GarageGameInit, set by the scripts' GARAGE_SHOW and GARAGE_ADDLASTSTOLEN (the names are ours):
    // GarageGameDone then takes last_stolen into the garage, and with show_results runs GarageShowResultsProc
    bool show_results;                  // 0x1cc, GarageShowResults' (PS2's G_GarageClass 0x7c)
    bool add_last_stolen;               // 0x1cd, GarageAddLastStolen's (PS2's 0x7d)
    uint mission_name_id;               // 0x1d0, SetMissionNameID's, of the text database (the name is ours)
    // 0x1d4, set by SaveGameLoad, which runs the mission's script again from its save: SaveGameFromScript then skips
    // the first save and clears it, as does ProfileLoad (the name is ours)
    bool skip_save;
    std::vector<uint> objectives;       // 0x1d8, ObjectivesClear and ObjectivesRemove's
    // 0x1e8, the car the player stole last, PS2's G_GarageClass::CarIsStolen's (0x80, next to its CarCantGetOut's as
    // here): cleared by SaveGameNewGame, GarageGameDone adds it to the garage with show_results or add_last_stolen set
    // (the name is ours)
    C_car *last_stolen;
    C_car *cant_get_out;                // 0x1ec, CarCantGetOut's car (the name is ours)
    // 0x1f0, how much of the free ride is open (FREERIDE_*; the name is ours): PS2's FreerideEnable sets it (the PC's
    // 0x60e910), the profile keeps it
    uint freeride_enabled;
    S_control bindings[NUM_CONTROLS];   // 0x1f4, the profile's controls, which ApplyControls hands to the controls
    S_profile_settings settings;        // 0x4c4
    uchar unknown_520[0x9c];            // 0x520, which ProfileSave writes last (PS2's 0x2fc, as AllDefault clears it)
    uchar unknown_5bc[0x18];            // 0x5bc, the constructor clears it; nothing else touches it
    // The loading screen C_mission::Open creates when asked to, which the load callback (cbLoadScene) fills and the
    // game's Init then (PS2's 0x3d0; the name is ours)
    GM_LoadProgress *progress;          // 0x5d4

public:
    G_LoadSaveClass();
    ~G_LoadSaveClass();

    // Sets up the profiles at the start, the player choosing one in the profiles' menu; false is fatal, the player
    // quitting there
    bool Init();
    // Saves the profile and frees the game's tables, at CloseSystem
    void Close();
    // The player chose another profile; true to restart the menu with it
    bool ProfileChange();
    // The defaults: the car database, the controls, the options, the race cars and a new game
    void AllDefault();
    // Reads the head of each profile file into profiles, which it returns (PS2's returns its list)
    std::vector<G_Profile_FileHead> *ProfileEnumFiles();
    // Forgets them
    void ProfileEnumRelease();
    // The list ProfileEnumFiles read (PS2 name)
    std::vector<G_Profile_FileHead> *ProfileGetList();
    // The list's profile of that index becomes the profile, which ProfileLoad then reads (PS2 name)
    void ProfileSelect(uint index);
    // A new profile of that name, the list's last and the profile: its file has only the head. False where a profile
    // has the name already, whatever the case (PS2 name).
    bool ProfileCreate(uchar *name);
    // Deletes the list's profile of that index, its file and its saved games' (PS2 name)
    void ProfileDelete(uint index);
    // Reads the profile's file, which profile.number names, or takes the defaults
    void ProfileLoad();
    // Writes the profile's file
    void ProfileSave();
    // The profile's saved games (PS2 names; PS2's SaveGameEnumFiles takes a bool, its SaveGameCreate a second
    // argument): SaveGameEnumFiles reads their heads into savegames, which it returns, SaveGameEnumRelease forgets
    // them, SaveGameSelect copies the head of that index into savegame, SaveGameCreate selects the saved game of
    // that number, a new one where there is none
    std::vector<G_SaveGame_FileHead> *SaveGameEnumFiles();
    void SaveGameEnumRelease();
    void SaveGameSelect(uint index);
    void SaveGameCreate(uint number);
    // A new game's progress: no saved position, an empty garage
    void SaveGameNewGame();
    // Reads the head and the info of the list's saved game of that index (PS2 name; PS2's has no info)
    void SaveGameLoadHeader(uint index, G_SaveGame_FileHead *head, G_SaveGame_Info *info);
    // Loads the saved game the player chose and opens its mission
    void SaveGameLoad();
    // An actor's head and record of the saved game, the record size bytes, nothing for an actor without a frame (PS2
    // name; PS2's takes a fifth parameter, a uint &, which it counts up)
    void _SaveProc(G_Stream *stream, C_actor *actor, G_SaveGame_ActorHead *head, uint size);
    // Writes the saved game savegame names (PS2 name; the parameter's name is a guess): with full every actor
    void SaveGameSave(bool full);
    // A saved game's screen shot (PS2 name): the index itself
    uint GetScreenShotIdx(uint index);
    // Saves the game in the slot from a mission's script (PS2 name; the parameters' names are guesses): the profile
    // too, and with message the console says so
    void SaveGameFromScript(uint slot, bool full, bool message);
    // The game's language, two lowercase letters as a multicharacter constant ('en')
    void LanguageSelect(uint language);
    // The binding of the control of that index (PC only, the name is ours)
    S_control &GetBinding(int index) { return bindings[index]; }
    // One control's binding (PC only, the name is ours), which DefaultControls passes
    void SetBinding(int index, ushort device, ushort code, int joy, int half);
    // Another control bound to the same key, button or axis (PC only, the name is ours), any half with any_half: among
    // the player's controls for one of the player's, among the car's for the car's or when other is one of them; skips
    // index and other. -1 for none, and for an unbound control.
    int FindBinding(int index, S_control *control, bool any_half, int other);
    // A joystick axis's binding for the control of that index, the other half of the axis of the binding given (PC
    // only, the name is ours): the control of the opposite direction takes it; other bindings change nothing
    void SetOppositeBinding(int index, S_control *control);
    // Unbinds the controls of index's group (the player's or the car's) bound to the same key, button or axis (PC only,
    // the name is ours): of an axis's opposite half too with any_half, otherwise only the same half or the whole axis
    void RemoveBinding(int index, S_control *control, bool any_half);
    // The controls' defaults (PC only, the name is ours): DEFAULTS_CLEAR unbinds them first, DEFAULTS_PLAYER and
    // DEFAULTS_CAR choose the groups
    void DefaultControls(uint flags);
    // Hands the profile's controls to the controls' object (PC only, the name is ours)
    void ApplyControls();
    // The options' defaults: DEFAULTS_CLEAR clears them first, DEFAULTS_OTHER and DEFAULTS_AUDIO_VIDEO choose groups
    void DefaultSettings(uint flags);
    // The replay (PS2 names; the parameters' names are guesses): ReplayTick records the keys of each tick, at most
    // REPLAY_KEYS, or plays them back into keys; ReplaySet starts recording or playing it, or turns it off;
    // ReplayLoad reads the profile's replay of that number, savegame\reply<profile>.r<number>, into the buffer
    // and hands the race's part to the racing, if there is one
    void ReplayTick(int &keys);
    void ReplaySet(bool record, bool play);
    bool ReplayLoad(uint number);
    uint _replayGetNext();
    void _replayPutNext(uint value);
    void RaceCarsEnable(uint cars);
    void RaceCarsDisable(uint cars);
    // RaceCarsEnable's bits (PS2 name)
    uint RaceCarsGetEnabled();
    // Enables the race cars a car of the database enables (PS2 name)
    void RaceCarsAddWin(uint car);
    // Empties the garage (PC only, the name is ours; PS2's SaveGameNewGame clears its G_GarageClass instead)
    void GarageClear();
    // PS2's G_GarageClass's (the PC has the garage here): IsCarIn, GameInit and GameDone
    bool IsCarIn(C_car *car);
    void GarageGameInit();
    // The garage at the mission's end: the cars the mission leaves in it, the actors taken away (but those of cars,
    // which the next mission keeps), the menu to choose which go where there are more than room
    void GarageGameDone(std::vector<C_car *> *cars);
    // PS2's G_GarageClass's: the garage's results' screen at a mission's end
    void GarageShowResultsProc();
    // PS2's G_GarageClass's too (the Garage prefix ours, where the name is the class's). Into the garage: a car of the
    // database, with two values it passes on to the database in the other order (PS2's takes one), or a car actor; out
    // of it the car of that model (the level is passed, not read). GenerateCars and ReleaseCars are empty on the PC
    // (the calls go to a folded empty function, 0x4aabe0). CarManager is the garage's manager; GarageShowResults and
    // GarageAddLastStolen set the flags GarageGameDone reads at the mission's end. Then the car the player can't get
    // out of, and the cars that can be stolen, a letter each (A to Z, either case), and whether a model's car can.
    void AddCarByIdx(uint car, uint color, uint level);
    void AddCarByActor(C_car *car);
    void RemoveCar(char *model, int level);
    void GenerateCars();
    void ReleaseCars();
    void CarManager();
    // A car the garage manager's player chose to destroy, an item of CarManager's (PS2's takes the car)
    void DestroyCar(S_garage_item *item);
    void GarageShowResults();
    void GarageAddLastStolen();
    void CarCantGetOut(C_car *car);
    // Sets last_stolen (PS2's G_GarageClass::CarIsStolen)
    void CarIsStolen(C_car *car);
    void EnableSteal(uchar c);
    bool CanSteal(uchar *model);
    // The mission's objectives, texts of the text database (PS2 names)
    void ObjectivesClear();
    void ObjectivesAdd(uint id);
    void ObjectivesRemove(uint id);
    // Shows them in the HUD's mission help (PS2 name)
    void ObjectivesDisplay();
    // The saved game's mission (PS2 name, a real function on PS2): the copy is in the file's range
    // FUNCTION: GAME 0x605e80
    uint SaveGameGetSelectedNumber() const
    {
        return savegame.number;
    }
    // Applies the options REFRESH_* chooses, and puts the cameras back in their ranges
    void Refresh(uint flags);
    // The text database's id of the controls menus' label of the control of that index, "Mafia" for another index (PC
    // only, the name is ours)
    uint GetControlTextID(int index);
    // Plays tables\credits.def
    void ExecuteCredits();
    // The free ride's cars, a bit for each letter (A to Z, either case), and how much of it is open, FREERIDE_* (PS2
    // names)
    void FreerideEnableCar(uchar c);
    // The cars' bits (PS2 name), which the car encyclopedia shows
    uint FreerideGetEnabledCars();
    void FreerideEnable(uint level);
    // The free ride's state (PS2's names)
    void FreerideStoreA(uint car, uint flags, float traffic, float pedestrians, float police);
    void FreerideStoreB(uint location);
    uint FreerideGetState();
    // The free ride set up from its mission's script (PS2 name)
    void FreerideSetupFromScript();
    void FreerideSetup();
    // Finds Tommy and his car in the free ride's mission
    void FreerideSetupAfter();

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours)
    // FUNCTION: GAME 0x47b0d0
    void SetMissionNameID(uint id)
    {
        mission_name_id = id;
    }

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    const G_Profile_FileHead &GetProfile() const
    {
        return profile;
    }
    uint GetFreerideEnabled() const
    {
        return freeride_enabled;
    }
    S_profile_settings &GetSettings()
    {
        return settings;
    }
    GM_LoadProgress *GetProgress() const
    {
        return progress;
    }
    void SetProgress(GM_LoadProgress *value)
    {
        progress = value;
    }
};

// A car of tables\carindex.def (the name is ours), 0xa8 bytes
struct S_car_index
{
    char id[0x20];                      // 0x0, "fordttud"
    char wreck_model[0x20];             // 0x20, "fordTrun.I3D", GetWreckageByModel's
    char shadow_model[0x20];            // 0x40, "fordTrunS.i3d", GetShadowByModel's
    char name[0x20];                    // 0x60, "Bolt Ace Tudor"
    // 0x80, the car's manufacturer, a bit for each (GetCarsByManufacturer's 1 << the manufacturer's number: Bolt 1,
    // Schubert 2, Falconer 4, ...)
    uint manufacturer;
    // 0x84, the race cars the car enables (RaceCarsEnable's bits): GarageGameDone enables those of the cars it keeps,
    // and PS2's AllDefault enables these too; IsEnabledForRace tests them (the name is ours)
    uint race_cars;
    // 0x88, the car's class, GetCarClass's, which GetCarsByClass and IsEnabledForChampionship test with a mask
    uint car_class;
    // 0x8c, the letters' bits of EnableSteal the car has, one of which CanSteal wants (the name is ours)
    uint steal_mask;
    uint steal_time;                    // 0x90, in milliseconds, GetStealTime's
    uint unknown_94;                    // 0x94, 0 in every row of carindex.def
    uint civil_mask;                    // 0x98, GetCivilMaskByModel's (the name is ours)
    uint doors;                         // 0x9c, 2 for tudors and coupes, 4 for fordors (the name is a guess)
    uint freeride_mask;                 // 0xa0, IsEnabledForFreeride's
    uint segment_id;                    // 0xa4, PS2's GetSegmentIdFromCarIdG returns it
};

// A player's model of tables\playerindex.def (the name is ours), 0x24 bytes
struct S_player_index
{
    char model[0x20];                   // "civil02.i3d"
    uint flags;                         // GetPlayerCivilMaskByModel's
};

// A car's details of tables\carcyclopedia.def, the car encyclopedia's (the names are ours), 0xcc bytes: one for each
// car of tables\carindex.def, by the same index
struct S_car_details
{
    S_car_index car;                    // 0x0, the car's record of carindex.def again
    uint num_colors;                    // 0xa8, the variants, GetCarMaxColor's
    uint unknown_ac;                    // 0xac, 3 in every row; nothing reads it
    uint carcyclopedia_mask;            // 0xb0, GetCarsByCarcyclopediaMask's
    // 0xb4, the variants' names, of the text database (GetCarSecondName; the first for variant 0 and those above 4)
    uint color_names[5];
    uint text_id;                       // 0xc8, the description, of the text database
};

// A set of cars (PS2 G_EnabledCars, in g_loadsave.cpp), 0x40 bytes: a bit for each car of the database by its index,
// once for every level and once for each level (the names are ours)
class G_EnabledCars
{
private:
    uint cars[4];                       // 0x0
    uint level_cars[3][4];              // 0x10, by the level (0 to 2)

public:
    // Whether the set has the car (PS2 name; the parameters' names are ours): with by_level in the set of the
    // descriptor's level, false for a level above 2, otherwise in the set of every level
    bool HaveCar(uint car, bool by_level);
};

// The cars and the players' models (PS2 G_CarDatabase, in g_loadsave.cpp as on PC), 0xc4 bytes
class G_CarDatabase
{
private:
    uint num_cars;                      // 0x0
    S_car_index *cars;                  // 0x4, tables\carindex.def
    uint num_players;                   // 0x8
    S_player_index *players;            // 0xc, tables\playerindex.def
    S_car_index none;                   // 0x10, what PS2's GetCar returns for an index out of range
    // 0xb8, LoadDetails' count, 1 once the details are loaded; UnloadDetails clears it whatever it was, so after the
    // car encyclopedia's two LoadDetails it frees nothing, and the next LoadDetails reads the file again over the old
    // details (PS2's is a flag UnloadDetails tests)
    int details_ref;
    uint num_details;                   // 0xbc
    S_car_details *details;             // 0xc0, tables\carcyclopedia.def

public:
    G_CarDatabase();
    ~G_CarDatabase() { Close(); }

    // Reads both tables
    void Init();
    // Frees them
    void Close();
    // The model's file of a car descriptor (PS2 name): the car's id and the variant's two digits, the variant 10 higher
    // with second; false for an index out of range
    bool GetCarModel(uint car, char *name, bool second);
    // A car descriptor's parts (PS2 name), each pointer may be NULL: the index, the level (0 to 2) and the variant (0 to
    // 4); false, all 0, for an index out of range
    bool GetCarParams(uint car, uint *index, uint *level, uint *variant);
    // A car descriptor's car (PS2 name): the first car for an index out of range, none without the table
    S_car_index *GetCar(uint car);
    // A car descriptor's details (PS2 name), NULL for an index out of range or without them
    S_car_details *GetCarDetails(uint car);
    // A player's model of tables\playerindex.def, "-" for an index out of range or without the table (PS2 name)
    char *GetPlayerModel(uint id);
    // The index of the first car (from 1) whose id is the model, whatever the case, 0 for none (PS2 name; PS2's takes
    // a uchar *)
    uint GetIdxByModel(const char *model);
    // The index of a model's file, "<id><variant>.i3d" with a path, and its variant (PS2 name); 0 for none
    uint GetIdxByModelLong(const char *model, uint &variant);
    // A car's name by its index (PS2 name; PS2's returns a uchar *)
    const char *GetCarName(uint car);
    // A variant's name, of the text database, the descriptor's variant for color 0 (PS2 name); 0 for an index out of
    // range or without the details
    uint GetCarSecondName(uint car, uint color);
    // Puts a car descriptor's index back into range (PS2 name)
    void RepairIndex(uint &car);
    // A car's highest variant, 0 for one without variants, for an index out of range or without the details (PS2 name)
    uint GetCarMaxColor(uint car);
    // A car descriptor of the car's index and the variant (PS2 name and parameters): the level isn't kept, as
    // GetCarParams doesn't read it
    uint GetIDByParams(uint car, uint level, uint color);
    // A car descriptor of a car's id and the variant (PC only, the name is ours), GetIDByParams' by the id
    uint GetIDByModel(const char *model, uint level, uint color);
    // The indices of the cars whose details have a bit of the mask (PS2 name), in the vector, and their number; 0 and
    // none without the details
    uint GetCarsByCarcyclopediaMask(uint mask, std::vector<uint> *list);
    // Reads tables\carcyclopedia.def for the car encyclopedia, if no other LoadDetails did, and frees it (PS2 names;
    // see details_ref)
    void LoadDetails();
    void UnloadDetails();
    // A car actor's descriptor, from its model's file and level (PS2 name), the level cleared as GetCarParams reads it
    uint GetIDByActor(C_car *car);
    // The wreck's and the shadow's models of a car's id (PS2 names)
    const char *GetWreckageByModel(const char *model);
    const char *GetShadowByModel(const char *model);
    // The masks of a car's id (from the second car) and of a player's model (from the first), whatever the case, 0 for
    // none (PS2 names; PS2's take a uchar *): C_traffic_generator::TryGoToAssHole sends a pedestrian only to a car the
    // two share a bit of
    uint GetCivilMaskByModel(const char *model);
    // The cars of a class mask and of a manufacturer (its number), those of enabled only unless it is NULL, into
    // the vector, and their number (PS2 names)
    uint GetCarsByClass(uint car_class, std::vector<uint> *list, G_EnabledCars *enabled);
    uint GetCarsByManufacturer(uint manufacturer, std::vector<uint> *list, G_EnabledCars *enabled);
    // Whether a car is enabled for the race, the championship and the free ride (PS2 names)
    bool IsEnabledForRace(uint car, uint mask);
    bool IsEnabledForChampionship(uint car, uint mask);
    bool IsEnabledForFreeride(uint car, uint mask);
    // A car's class and the time a model's car takes to steal, STEAL_TIME_DEFAULT for an unknown model (PS2 names)
    uint GetCarClass(uint car);
    uint GetStealTime(const char *model);
    uint GetPlayerCivilMaskByModel(const char *model);
    // The models of tables\playerindex.def whose mask has a bit of mask, into the vector, and their number (PC
    // only, the name is ours; PS2's GetCarsByRaceMask is in its place there): C_traffic_car::GameInit picks a
    // driver from them
    uint GetPlayersByCivilMask(uint mask, std::vector<char *> *list);

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    uint NumCars() const
    {
        return num_cars;
    }
};

// GetStealTime's for a model the database doesn't have, in milliseconds (the name is ours)
#define STEAL_TIME_DEFAULT 15000

// Cars GarageGameDone doesn't take into the garage (the names are ours, after tables\carindex.def's ids): the trucks,
// and the racing Bugatti as the car of last_stolen
#define CAR_RACING_BUGATTI 0x2b         // bugatti, "Carrozella C-Otto 4WD"
#define CAR_TRUCK_FLATBED 0x39          // trucka
#define CAR_TRUCK_COVERED 0x3a          // truckb
#define CAR_TRUCK 0x3d                  // TruckBx

// The cars the garage keeps at a mission's end, past which GarageGameDone runs its menu (the name is ours)
#define GARAGE_ROOM 16

// A car GarageGameDone keeps (the names are ours), 0xc bytes
struct S_garage_item
{
    uint car;                           // the descriptor, its level cleared; 0 for an item to drop
    C_car *actor;                       // 0x4, NULL for a garage car without one
    int slot;                           // 0x8, its garage slot, -1 for a car new to the garage
};

// A car descriptor (S_garage_car::car; the names are ours): the car database's index, the level and the variant
#define CAR_INDEX_MASK 0xffff
#define CAR_LEVEL_SHIFT 16
#define CAR_LEVEL_MASK (0xff << CAR_LEVEL_SHIFT)
#define CAR_VARIANT_SHIFT 24

// The profiles' vector's helpers, which ProfileEnumFiles' inlined push_back calls
// TEMPLATE: GAME 0x60efa0
// ?size@?$vector@UG_Profile_FileHead@@V?$allocator@UG_Profile_FileHead@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x60f520
// ?_Ucopy@?$vector@UG_Profile_FileHead@@V?$allocator@UG_Profile_FileHead@@@std@@@std@@IAEPAUG_Profile_FileHead@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x60f560
// ?_Ufill@?$vector@UG_Profile_FileHead@@V?$allocator@UG_Profile_FileHead@@@std@@@std@@IAEXPAUG_Profile_FileHead@@IABU3@@Z

// ProfileCreate's push_back calls it; the original's copy is a folded one in the file at 0x4f6a60
// TEMPLATE: GAME 0x4f7cf0
// ?insert@?$vector@UG_Profile_FileHead@@V?$allocator@UG_Profile_FileHead@@@std@@@std@@QAEXPAUG_Profile_FileHead@@IABU3@@Z

// The saved games' vector's helpers, which SaveGameEnumFiles' inlined push_back and SaveGameCreate call: the
// original's copies are folded ones in other files' ranges
// TEMPLATE: GAME 0x5bc800
// ?_Ucopy@?$vector@Uai_path_specnode@@V?$allocator@Uai_path_specnode@@@std@@@std@@IAEPAUai_path_specnode@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x4d2a70
// ?_Ufill@?$vector@UG_SaveGame_FileHead@@V?$allocator@UG_SaveGame_FileHead@@@std@@@std@@IAEXPAUG_SaveGame_FileHead@@IABU3@@Z

// TEMPLATE: GAME 0x430470
// ?insert@?$vector@US_sound_play@C_game@@V?$allocator@US_sound_play@C_game@@@std@@@std@@QAEXPAUS_sound_play@C_game@@IABU34@@Z

// The garage items' insert(P, x), which CarManager's push_backs call (their insert(P, n, x) is the folded copy at
// 0x60f1f0, named after the controls')
// TEMPLATE: GAME 0x60efd0
// ?insert@?$vector@US_garage_item@@V?$allocator@US_garage_item@@@std@@@std@@QAEPAUS_garage_item@@PAU3@ABU3@@Z

// ProfileGetList's code (mov eax, ecx; ret) is the cutscene's CutsceneTime's too, which the linker folds it with:
// by name, as which copy our linker keeps changes with the link
// SYNTHETIC: GAME 0x605560
// ?ProfileGetList@G_LoadSaveClass@@QAEPAV?$vector@UG_Profile_FileHead@@V?$allocator@UG_Profile_FileHead@@@std@@@std@@XZ

// Set while the profile mustn't be saved: from the start until Init has loaded one, and when the player quit in the
// profiles' menu (PS2's name)
extern bool profileIgnoreSave;
extern G_LoadSaveClass mafiaLoadSave;
extern G_CarDatabase mafiaCarDatabase;
extern S_freeride freeride;
