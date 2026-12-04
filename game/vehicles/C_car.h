#pragma once

#include "actors/C_actor.h"
#include "vehicles/C_Vehicle.h"
#include "tools.h"

struct S_SRFC;
class C_human;
// What WriteSaveStruct and ReadSaveStruct convert a car's init from and to (PS2 name): the car's parameters as the
// save keeps them, packed. The members are named by their offsets in it (the names are ours); each is the S_CARINIT
// member whose value it holds, which the functions' statements name.
#pragma pack(push, 1)
// A gear's three values, the elements of the init's arrays at 0x50, 0x7c and 0xa8 (eleven each)
struct S_STCARS_GEAR
{
    float unknown_50;                   // 0x0
    float unknown_7c;                   // 0x4
    float unknown_a8;                   // 0x8
};

// A wheel's values, the elements of the init's arrays at 0x120 + 0x28 * n (ten each), then its three bytes and the
// last five; the tyre is saved as its index in C_Vehicle::v_tyre, the init has its id
struct S_STCARS_WHEEL
{
    float unknown_120;        // 0x0
    float unknown_148;        // 0x4
    float unknown_170;        // 0x8
    float unknown_198;        // 0xc
    int unknown_1c0;          // 0x10
    float unknown_1e8;        // 0x14
    float unknown_210;        // 0x18
    float unknown_238;        // 0x1c
    float unknown_260;        // 0x20
    float unknown_288;        // 0x24
    float unknown_2b0;        // 0x28
    float unknown_2d8;        // 0x2c
    float unknown_300;        // 0x30
    float unknown_328;        // 0x34
    float unknown_350;        // 0x38
    float unknown_378;        // 0x3c
    float unknown_3a0;        // 0x40
    float unknown_3c8;        // 0x44
    float unknown_3f0;        // 0x48
    float unknown_418;        // 0x4c
    float unknown_440;        // 0x50
    float unknown_468;        // 0x54
    float unknown_490;        // 0x58
    float unknown_4b8;        // 0x5c
    uchar unknown_4e0;        // 0x60
    uchar unknown_4ea;        // 0x61
    uchar unknown_4f4;        // 0x62
    float unknown_500;        // 0x63
    float unknown_528;        // 0x67
    float unknown_550;        // 0x6b
    float unknown_578;        // 0x6f
    float unknown_5a0;        // 0x73
};

// A sound slot's name and curve (the init's S_CAR_SND_CURVES, one element of each of its arrays), 0x30 bytes
struct S_STCARS_SLOT
{
    char name[0x10];                    // 0x0
    float pitch_min;                    // 0x10
    float pitch_max;                    // 0x14
    float rev_a_min;                    // 0x18
    float rev_a_max;                    // 0x1c
    float rev_b_min;                    // 0x20
    float rev_b_max;                    // 0x24
    float vol_min;                      // 0x28
    float vol_max;                      // 0x2c
};
// with its flag (S_CAR_SND_CURVES_F), 0x31
struct S_STCARS_SLOT_F : S_STCARS_SLOT
{
    uchar flag;                         // 0x30
};

// A record of two names, a value and a flag (the init's names at 0x9a4 and 0x9e4, the floats at 0xc50, the flags at
// 0xc60; the second sound's likewise), 0x25 bytes
struct S_STCARS_REC
{
    char name_1[0x10];                  // 0x0
    char name_2[0x10];                  // 0x10
    float f;                            // 0x20
    uchar flag;                         // 0x24
};

// One of the car's two sounds' parameters (the init's 0x7f4 to 0xc50 and 0xca4 to 0x1110), 0x44a bytes
struct S_STCARS_SND
{
    S_STCARS_SLOT_F set0[5];            // 0x0
    S_STCARS_SLOT_F set1[5];            // 0xf5
    S_STCARS_SLOT set2[5];              // 0x1ea
    char name_0[0x10];                  // 0x2da
    float f_0[2];                       // 0x2ea
    char name_1[0x10];                  // 0x2f2
    float f_1[5];                       // 0x302
    char names[10][0x10];               // 0x316
    S_STCARS_REC recs[4];               // 0x3b6
};

struct STCars
{
    float unknown_0[3];           // 0x0
    float unknown_c;              // 0xc
    float unknown_10;             // 0x10
    float unknown_14;             // 0x14
    float unknown_18;             // 0x18
    float unknown_1c;             // 0x1c
    float unknown_20;             // 0x20
    float unknown_24;             // 0x24
    float unknown_28;             // 0x28
    float unknown_2c;             // 0x2c
    float unknown_30;             // 0x30
    float unknown_34;             // 0x34
    float unknown_38;             // 0x38
    float unknown_3c;             // 0x3c
    float unknown_40;             // 0x40
    float unknown_44;             // 0x44
    float unknown_48;             // 0x48
    float unknown_4c;             // 0x4c
    S_STCARS_GEAR gears[11];      // 0x50
    float unknown_d4;             // 0xd4
    float unknown_d8;             // 0xd8
    float unknown_dc;             // 0xdc
    float unknown_e0;             // 0xe0
    float unknown_e4;             // 0xe4
    float unknown_e8;             // 0xe8
    float unknown_ec;             // 0xec
    float unknown_f0;             // 0xf0
    float unknown_f4;             // 0xf4
    float unknown_f8;             // 0xf8
    float unknown_fc;             // 0xfc
    float unknown_100;            // 0x100
    float unknown_104;            // 0x104
    float unknown_108;            // 0x108
    float unknown_10c;            // 0x10c
    float unknown_110;            // 0x110
    float unknown_114;            // 0x114
    float unknown_118;            // 0x118
    float unknown_11c;            // 0x11c
    S_STCARS_WHEEL wheels[10];    // 0x120
    float unknown_5c6;            // 0x5c6
    float unknown_5ca;            // 0x5ca
    float unknown_5ce;            // 0x5ce
    float unknown_5d2;            // 0x5d2
    float unknown_5d6;            // 0x5d6
    float unknown_5da;            // 0x5da
    float unknown_5de;            // 0x5de
    bool unknown_5e2;             // 0x5e2
    float unknown_5e3;            // 0x5e3
    float unknown_5e7;            // 0x5e7
    int unknown_5eb;              // 0x5eb
    bool unknown_5ef;             // 0x5ef
    bool unknown_5f0;             // 0x5f0
    bool unknown_5f1;             // 0x5f1
    float unknown_5f2;            // 0x5f2
    bool unknown_5f6;             // 0x5f6
    int unknown_5f7;              // 0x5f7
    float unknown_5fb;            // 0x5fb
    float unknown_5ff;            // 0x5ff
    float unknown_603;            // 0x603
    float unknown_607;            // 0x607
    float unknown_60b;            // 0x60b
    float unknown_60f;            // 0x60f
    float unknown_613;            // 0x613
    bool unknown_617;             // 0x617
    float unknown_618;            // 0x618
    float unknown_61c;            // 0x61c
    float unknown_620;            // 0x620
    float unknown_624;            // 0x624
    float unknown_628;            // 0x628
    float unknown_62c;            // 0x62c
    float unknown_630;            // 0x630
    float unknown_634;            // 0x634
    float unknown_638;            // 0x638
    float unknown_63c;            // 0x63c
    float unknown_640;            // 0x640
    float unknown_644;            // 0x644
    float unknown_648;            // 0x648
    int unknown_64c;              // 0x64c, S_CARINIT::unknown_658
    int unknown_650;              // 0x650
    float unknown_654;            // 0x654
    float unknown_658;            // 0x658
    float unknown_65c;            // 0x65c
    float unknown_660;            // 0x660
    float unknown_664;            // 0x664
    float unknown_668;            // 0x668
    float unknown_66c;            // 0x66c
    float unknown_670;            // 0x670
    float unknown_674;            // 0x674
    float unknown_678;            // 0x678
    float unknown_67c;            // 0x67c
    float unknown_680;            // 0x680
    float unknown_684;            // 0x684
    float unknown_688;            // 0x688
    float unknown_68c;            // 0x68c
    float unknown_690;            // 0x690
    float unknown_694;            // 0x694
    float unknown_698;            // 0x698
    float unknown_69c;            // 0x69c
    float unknown_6a0;            // 0x6a0
    float unknown_6a4;            // 0x6a4
    float unknown_6a8;            // 0x6a8
    float unknown_6ac;            // 0x6ac
    float unknown_6b0;            // 0x6b0
    float unknown_6b4;            // 0x6b4
    float unknown_6b8;            // 0x6b8
    float unknown_6bc;            // 0x6bc
    float unknown_6c0;            // 0x6c0
    float unknown_6c4;            // 0x6c4
    float unknown_6c8;            // 0x6c8
    float unknown_6cc;            // 0x6cc
    float unknown_6d0;            // 0x6d0
    float unknown_6d4;            // 0x6d4
    float unknown_6d8;            // 0x6d8
    float unknown_6dc;            // 0x6dc
    char unknown_6e0[0x10];       // 0x6e0
    char unknown_6f0[0x10];       // 0x6f0
    float unknown_700;            // 0x700
    float unknown_704;            // 0x704
    float unknown_708;            // 0x708
    float unknown_70c;            // 0x70c
    float unknown_710;            // 0x710
    float unknown_714;            // 0x714
    float unknown_718;            // 0x718
    float unknown_71c;            // 0x71c
    float unknown_720;            // 0x720
    float unknown_724;            // 0x724
    float unknown_728;            // 0x728
    float unknown_72c;            // 0x72c
    float unknown_730;            // 0x730
    float unknown_734;            // 0x734
    float unknown_738;            // 0x738
    float unknown_73c;            // 0x73c
    float unknown_740;            // 0x740
    float unknown_744;            // 0x744
    float unknown_748;            // 0x748
    float unknown_74c;            // 0x74c
    float unknown_750;            // 0x750
    float unknown_754;            // 0x754
    float unknown_758;            // 0x758
    float unknown_75c;            // 0x75c
    float unknown_760;            // 0x760
    float unknown_764;            // 0x764
    float unknown_768;            // 0x768
    float unknown_76c;            // 0x76c
    float unknown_770;            // 0x770
    float unknown_774;            // 0x774
    float unknown_778;            // 0x778
    float unknown_77c;            // 0x77c
    float unknown_780;            // 0x780
    float unknown_784;            // 0x784
    float unknown_788;            // 0x788
    float unknown_78c;            // 0x78c
    float unknown_790;            // 0x790
    float unknown_794;            // 0x794
    float unknown_798;            // 0x798
    float unknown_79c;            // 0x79c
    float unknown_7a0;            // 0x7a0
    float unknown_7a4;            // 0x7a4
    float unknown_7a8;            // 0x7a8
    float unknown_7ac;            // 0x7ac
    float unknown_7b0;            // 0x7b0
    float unknown_7b4;            // 0x7b4
    float unknown_7b8;            // 0x7b8
    float unknown_7bc;            // 0x7bc
    float unknown_7c0;            // 0x7c0
    float unknown_7c4;            // 0x7c4
    bool unknown_7c8;             // 0x7c8
    char names_a[3][0x10];        // 0x7c9
    S_STCARS_SND snd_a;           // 0x7f9
    char names_a2[6][0x10];       // 0xc43
    float unknown_ca3;            // 0xca3
    float unknown_ca7;            // 0xca7
    float unknown_cab;            // 0xcab
    float unknown_caf;            // 0xcaf
    S_STCARS_SND snd_b;           // 0xcb3
    char names_b[2][0x10];        // 0x10fd
};
#pragma pack(pop)

// A surface's grip curve as tables\tyres.bin has it (S_SRFC_CURVE before ConvertTyres), 0x24 bytes; the names are ours
struct S_TSRFC_CURVE
{
    float unknown_00;                   // 0x0
    float angle;                        // 0x4, in degrees
    float unknown_08;                   // 0x8
    float unknown_0c;                   // 0xc
    float min_1;                        // 0x10
    float max_1;                        // 0x14
    float min_2;                        // 0x18
    float max_2;                        // 0x1c
    float unknown_20;                   // 0x20
};

// A tyre on one material as the file has it (PS2 S_TSRFC), after the material: 0x4c bytes in the file, of which
// ConvertTyres reads 0x48
struct S_TSRFC
{
    S_TSRFC_CURVE curve[2];             // 0x0
};

// C_car::unbreakable's value, which the scripts' CAR_UNBREAKABLE sets or clears (the name is ours; PS2's sets 0xc000)
#define CARF_UNBREAKABLE 0x4000

// C_car::unknown_212c's bits (the names are ours, by value): ChcesMeSejmout has checked the wheels' materials
#define CAR_UNKNOWN_212C_1 1

// What CarExplosion hands C_game::NewExplosion: the range and the power, and the sound table's sound (the names are
// ours)
#define CAR_EXPLOSION_RANGE 10.0f
#define CAR_EXPLOSION_POWER 200.0f
#define CAR_EXPLOSION_SOUND 0xb7

// C_car::axis's value the chases give the cars they take (C_sledovacka's AddCar functions; PS2's 0xc10; the
// name is ours, by value)
#define CARAXIS_UNKNOWN_C00 0xc00

// The value the fights' Tick gives C_car::death_fade_time, 1332 ms of its 4000 (the name is ours)
#define CAR_DEATH_FADE_START 0x534
// Half of it: what a new party in the car sets (ai_fight_manager::NewCarParty) and DisbandCarParty takes off again;
// ai_group::GetCarClosestAndUsable takes only a car under it (the name is ours)
#define CAR_DEATH_FADE_PARTY 0x29a

// C_car::IsCarUsable's checks (the names are ours): the car's parts in order and its fuel, the car's speed under 1 with
// at least 3 wheels on the ground, a working wheel on each side
#define CARUSABLE_ORDER 0x1
#define CARUSABLE_WHEELS 0x2
#define CARUSABLE_SIDES 0x4

// A tuning level of the car (PS2 name, the element of the vector PS2's constructor constructs), which LoadLevelTables
// reads: the init ReadSaveStruct fills and the tuning SetActualLevel copies to the car
struct S_CARINIT_CAR
{
    S_CARINIT init;                     // 0x0, what ReadSaveStruct reads
    // 0x1124, the six dwords SetActualLevel copies to the car's 0x20b4 (the names are ours, from the car's)
    struct S_tuning
    {
        S_vector unknown_0;
        float unknown_c;
        float unknown_10;
        bool unknown_14;
    } tuning;
};

// STCars's size on the PC, the bytes SaveData compresses (the name is ours)
#define CAR_SAVE_SIZE 0x111d

// A part that fell off the car while a cutscene records it (the names are ours): the C_DropOut it became and its place
// in the car (S_car_record::part's), which RecordKey takes the last of
struct S_car_dropped_part
{
    C_actor *actor;                     // 0x0
    uint part;                          // 0x4
};

// The parts that fell off while a cutscene records the car, C_car's at 0x21f4 (the names are ours): car_dropouts points
// to the ones of the car whose AI ran last, and Drop_Out adds to them while recording is set
struct S_car_dropouts
{
    std::vector<S_car_dropped_part> items; // 0x0
    bool recording;                     // 0x10, from the actor's flags (AI)
};

// A car's record (C_car::AddToCutscene gives the sizes; the names are ours), 0x38 bytes: the frame's placement, the
// car's state and, in the records of a part that fell off, the part and the name of its actor's records
struct S_car_record
{
    int time;                           // 0x0
    int type;                           // 0x4, CAR_REC_TYPE_*
    S_vector pos;                       // 0x8
    S_quat rot;                         // 0x14
    // 0x24, the state PlayStep gives record_state: the gear plus 1 from bit CAR_REC_GEAR_SHIFT, the steering's share of
    // its limit in 1/127 from CAR_REC_STEER_SHIFT, the engine's revolutions in 1/65535 of the highest below (0 with the
    // engine off)
    uint state;
    // 0x28, a bit for each of the first CAR_REC_MAX_WHEELS wheels, which record_broken_wheels gets
    uint broken_wheels;
    // 0x2c, a part's record only: the kind (DROPOUT_*) and from CAR_PART_INDEX_SHIFT on the wheel's or the deform
    // zone's code
    uint part;
    char name[8];                       // 0x30, the records' name of the part's actor
};

// S_car_record::type (the names are ours): the car's frame and state, or a part that fell off (the original's
// sizes for the type 3 are the same as the 2's, nothing records it)
#define CAR_REC_TYPE_PLAIN 1
#define CAR_REC_TYPE_PART 2
// The first kind's size, up to the part (PS2 has no records)
#define CAR_REC_SIZE_PLAIN 0x2c
// RecordKey's shortest time between two plain records, in ms
#define CAR_REC_MIN_TIME 50
#define CAR_REC_MAX_WHEELS 8
#define CAR_REC_GEAR_SHIFT 24
#define CAR_REC_STEER_SHIFT 16

// S_car_record::part: the kind in the low bits (DROPOUT_*, C_DropOut.h), a deform zone's code
// (C_Vehicle::unknown_4ccf20's) or a wheel's index above them (the names are ours)
#define CAR_PART_KIND 7
#define CAR_PART_INDEX_SHIFT 8

// The car's saved data (C_car::SaveGameSave's, after the actor's and the vehicle's state; the names are ours, after
// the members they keep), 0x7b bytes, packed. PS2's has the same fields in the same order (0x80 bytes, 5 for the
// version).
#define CAR_SAVEGAME_VERSION 3

#pragma pack(push, 1)
struct S_car_savegame
{
    ushort version;                     // 0x0, CAR_SAVEGAME_VERSION
    bool unknown_2218;                  // 0x2
    bool enter_protected;               // 0x3
    bool police_watched;               // 0x4
    bool break_motor;                   // 0x5
    uint unknown_2110;                  // 0x6
    uint unknown_2114;                  // 0xa
    bool unknown_2118;                  // 0xe
    int unknown_212c;                   // 0xf
    bool unknown_2130;                  // 0x13
    bool driver_killed;                 // 0x14
    int tank_hits_left;                 // 0x15
    int tank_hit_count;                 // 0x19
    bool illegal_path;                  // 0x1d
    bool traffic_car;                   // 0x1e
    int actual_level;                   // 0x1f
    int seat_objects;                   // 0x23
    int locks;                          // 0x27
    bool destroy_motor;                 // 0x2b
    bool unknown_220b;                  // 0x2c
    bool temporary;                     // 0x2d
    int death_fade_time;                // 0x2e
    bool unknown_2214;                  // 0x32
    bool unknown_2215;                  // 0x33
    bool unknown_20b3;                  // 0x34
    float unknown_20d8;                 // 0x35
    float unknown_20dc;                 // 0x39
    uint unknown_20e4;                  // 0x3d
    int explosion_time;                 // 0x41
    int explosion_delay;                // 0x45
    bool explosion_pending;             // 0x49
    bool show_damage;                   // 0x4a
    bool mafia_car;                     // 0x4b
    bool must_steal;                    // 0x4c
    int axis;                           // 0x4d
    uint unbreakable;                   // 0x51
    float unknown_2100;                 // 0x55
    bool police_car;                    // 0x59
    bool unknown_2105;                  // 0x5a
    bool unknown_2106;                  // 0x5b
    int door_lock_time;                 // 0x5c
    bool door_locked;                   // 0x60
    bool unknown_217c;                  // 0x61
    bool invisible;                     // 0x62
    uchar unknown_20b4[0x18];           // 0x63, the 0x18 bytes from the car's 0x20b4
};
#pragma pack(pop)

// A car (PS2 C_car, C_car.cpp), 0x221c bytes (PS2's 0x2490), an actor with a C_Vehicle at 0x70 (PS2's constructor
// constructs both, the PC's stores a second vtable there, 0x6236b0). Its tables, which InitSystem loads once
// (C_game::Init loads them again, with the game's tables loaded), and which C_Vehicle keeps, the force feedback's
// scales, the actor's life, the vehicle's callbacks, the saved state and the car encyclopedia's models. The members'
// layout comes from the constructor and the accesses to this in the file: the placeholders are the offsets whose roles
// nothing written shows yet.
// VTABLE: GAME 0x623618 C_actor
// VTABLE: GAME 0x6236b0 C_Vehicle
class C_car : public C_actor, public C_Vehicle
{
public:
    // A seat (PS2 C_car::S_INPOINT), 0xa0 bytes (PS2's 0xd0)
    struct S_INPOINT
    {
        S_vector pos;                       // 0x0, in the car's frame (C_human::Update seats the human there)
        bool occupied;                      // 0xc
        // 0xd, GetSeatProperty's third (inverted); Init sets it for a seat's SM dummy
        bool unknown_d;
        bool unknown_e;                     // 0xe (PS2 0xc6)
        bool unknown_f;                     // 0xf (PS2 0xc7)
        C_human *owner;                     // 0x10
        C_using_object::S_using_object using_object;   // 0x14, the using objects of the seat (PS2 0x10 and 0x50)
        C_using_object::S_using_object using_object_2; // 0x4c
        S_vector place_a;                   // 0x84, a place in the car's frame (GetPlacementFromTCK1)
        S_vector place_b;                   // 0x90, a direction in it
        // 0x9c (PS2 0xc0), the damage the owner takes (the name is ours): Was_Collision adds the car's, Update hits
        // the owner with it and clears it, Collision_Filter_Body sets it to a human's energy and one
        float damage;
    };

    C_car();
    virtual ~C_car();
    // The vtable's other overrides (the slots' names are C_actor's)
    virtual int RecordKey(int a);
    virtual void PlayRecord(int a);
    virtual void PlayStep(int a);
    virtual bool PlaceAtTime(int a);
    virtual S_vector GetRecordPos(int a);
    virtual bool AddToCutscene();
    virtual void AI(uint time);
    virtual void Update(uint time);
    virtual bool Init(I3D_frame *frm);
    virtual bool SaveData(C_chunk *chunk);
    virtual bool LoadData(C_chunk *chunk);
    virtual void DuplicateFrom(C_actor *act);
    virtual int SaveGameGetSize();
    virtual bool SaveGameSave(void **buf);
    virtual bool SaveGameLoad(void **buf);
    virtual void GameInit();
    virtual void GameDone();
    virtual void ChangeState();
    virtual void GetActorSpeed(S_vector &speed);
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);
    virtual int GetMaterialID(I3D_frame *frm);
    virtual bool IsPossibleColl(C_actor *act, S_vector v1, S_vector v2, float f, float &dist, C_actor **coll);
    virtual void SoundsChange(int i);

    // The profile's force feedback options, which the cars' effects scale by (PC only, the names are ours, after the
    // options), 1 until G_LoadSaveClass::Refresh sets them
    static float ff_volume;
    static float ff_tire_grip;
    static float ff_collisions;
    static float ff_suspension;
    static float ff_revs;

    // Where the animation of getting into the seat starts, and its direction (PS2 name; the parameters' names are
    // ours): false where the seat has no such place
    bool GetPlacementFromTCK(int seat, int anim, S_vector &pos, S_vector &dir);
    // PS2 names and parameters, which C_traffic_generator::TryGoToAssHole calls: a place by the car and its direction,
    // false for none
    bool GetPlacementFromTCK1(int seat, S_vector &pos, S_vector &dir, bool only_free);
    // The seat of the car's using object (PS2 name), -1 for one of no seat
    int GetUSindex(const C_using_object::S_using_object *obj);
    // From materialList, one default material without it
    static bool LoadMaterials();
    // An emitter for each of gameParticleTable's, one without an emitter without it
    static bool LoadParticles();
    // From tables\tyres.bin
    static bool LoadTyres();
    static void ConvertTyres(S_TSRFC *src, S_SRFC *dst);
    // The actor into a seat, NULL to empty it (PS2 name and parameters; the names are ours): false for a seat the car
    // hasn't
    bool SetOwner(C_actor *act, int seat, float unknown);
    // False for a seat the car hasn't (PS2 name; the bools' meanings aren't known, the last opens the door in
    // C_human::Movement)
    bool GetSeatProperty(int seat, bool &b1, bool &b2, bool &b3, bool &b4);
    // The human in a seat (PS2 name), NULL for none
    C_human *GetOwner(int seat);
    // PS2 name and parameter
    void SetDriver(bool driver);
    // The car's tuning levels (PS2 name), which GameInit loads
    bool LoadLevelTables();
    // PS2 name; the scripts' CAR_REPAIR passes true
    void _RepairPosition(bool unknown);
    // PS2's SetTrafficCar: a car of the traffic
    void SetTrafficCar(bool on);
    // The number of tuning levels the car has (PS2 name)
    int GetLevelsCount();
    // The car's tuning level (PS2 names): G_CarDatabase::GetCarParams' level to set, false for one the car hasn't
    int GetActualLevel();
    bool SetActualLevel(int level);
    // The cars' force feedback effects, which C_game's Init and Done create and free when the profile has them (PC
    // only, the names are ours)
    static void InitFFEffects();
    static void DoneFFEffects();
    // A car a cutscene plays: the engine, the steering and the wheels from what PlayStep took, the velocity from the
    // position's change (PC only, Update's; the name is a guess)
    void UpdateFromRecord(uint time);
    // Blows the car up (PS2 name); true
    bool CarExplosion(uint unknown);
    // The car taken out of the game (PS2 name and parameter), which C_mission's FrmActBuff_StoreActor and
    // FrmActBuff_StoreActiveActor call with 2 for a kept car
    void DeactivateCar(uint unknown);
    // PS2 name and parameters, which C_mission::FrmActBuff_IsActiveActor calls with 0 and true
    void Reset(float unknown, bool unknown2);
    // PS2 name; the scripts call it after C_Vehicle::Deactivate(0), as PS2's
    void ResetCar();
    // PS2 name (Czech, "do you want to knock me down"): the car itself where it would run the point over, else NULL
    C_car *ChcesMeSejmout(const S_vector &pos, float range);
    // PS2 names, which C_racing calls
    void SetShadowsToMe(bool on);
    void SetTransparency(float alpha);
    // PS2 name and parameters, Hit's
    int DetectWheel(int wheel, const S_vector &pos, bool local);
    // The vehicle's callbacks, which Init sets (PS2 names, static members as PS2's; the parameters' names are ours)
    static bool Actor_Col_Info(const void *context, const S_vector &v1, const S_vector &v2, S_vector *p1,
        S_vector *p2, float *f1, S_vector *p3, float *f2, bool &b);
    static void Call_Collision(const void *context, const void *other, const S_vector &v1, const S_vector &v2,
        const S_vector &v3, float f);
    static void Call_Collision1(const void *context, const void *other, const S_vector &v1, const S_vector &v2,
        const S_vector &v3);
    static bool Actor_Filter(const void *context, const void *other, bool &b);
    static void Was_Collision(const void *context, const S_vector &v1, const S_vector &v2, const S_vector &v3,
        float f, const S_vector &v4, const void *p1, const void *p2, bool b);
    static void Deform_Vehicle_Part(const void *context, I3D_frame *frm, uint flags, const S_vector &v1,
        const S_vector &v2, bool b);
    static void Vehicle_Repair(const void *context);
    static void Break_Glass(const void *context, int i, const S_vector &pos, const char *name);
    static void Wake_Up(const void *context);
    static const void *Collision_Filter_Body(const void *context, const void *other, const S_vector &v1,
        const S_vector &v2);
    static const void *Collision_Filter_Wheel(const void *context, const void *other, int wheel);
    static bool Prepare_DropOut_Wheel(const void *context, int wheel, const S_vector &v, const S_vector *p);
    static bool Prepare_DropOut(const void *context, int i, const S_vector &v, const S_vector *p);
    // A part of the car falling off (PS2 name and parameters)
    static bool Drop_Out(C_car *car, I3D_frame *frm, void *p, int i, int j);
    // The car's init to the saved structure and back (PS2 names and parameters)
    void WriteSaveStruct(STCars *save, S_CARINIT *init, bool b);
    void ReadSaveStruct(STCars *save, S_CARINIT *init, bool b);
    // The model matrix's inverse, made from the frame's world matrix first with update (PS2 name)
    const S_matrix &GetInvModelMatrix(bool update);
    // The car's energy for the HUD (PS2 name)
    float ShowCarEnergy();
    // A point of the car in world space: one of the model's two points (0x2080, 0x208c) times the model matrix,
    // kept in 0x2098 or 0x20a4 (PS2 name and parameter; which point the parameter picks isn't known)
    const S_vector &GetAIPos(bool b);
    // The tank's place in the world (the name is ours): the AI's actionTick reads it for a burning car
    // FUNCTION: GAME 0x51ad30
    S_vector GetTankPos() const
    {
        S_vector pos = tank_pos * model_matrix;
        return pos;
    }
    // Keeps the humans from getting in or out (PS2 name)
    void SetEnterProtect(bool protect);
    // The same for one seat (PS2 name)
    void SetEnterProtect1(int seat, bool on);
    // Each wheel's collision flag into colls or out of it, at most num of them (PS2 names)
    void GetCarWheelColl(bool *colls, int num);
    void SetCarWheelColl(bool *colls, int num);
    // Whether the car can be driven (PS2 name and parameter): G_LoadSaveClass::GarageGameDone asks with 1
    bool IsCarUsable(uint flags);
    // The four points around the car, in its model's space (PS2 names and parameters)
    void GetNavigationPoints(float margin, S_vector &p1, S_vector &p2, S_vector &p3, S_vector &p4);
    // PS2 name and parameter
    void ShadowCarOn(bool on);
    // The time it has been parked, in ms, from the game's time SetTimeParking keeps (PS2 names)
    void SetTimeParking();
    uint GetTimeParking();
    // A car's model made ready for the car encyclopedia (PS2 name): its lights, wheels and axes
    static void PrepareCarToShow(I3D_model *model);
    // Whether the seat is on the car's left (PS2 name)
    bool IsSeatLeft(int seat);
    // Takes the roof of a model off, or puts it back (PS2 name, Czech slang for "rip the roof off"): its frames
    // switched off or on; false for a model without them
    static bool OdjebajTuStrechu(I3D_model *model, bool off);
    // PS2 name
    void RefreshActivePlayer();
    // Sets the force feedback's scales (PC only, the name is ours)
    static void SetForceFeedback(float volume, float tire_grip, float collisions, float suspension, float revs);
    // The model's variant (the name is ours), which G_LoadSaveClass::AddCarByActor passes to the car database
    uint GetColor() { return color; }

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours, most after
    // the scripts' commands)
    // FUNCTION: GAME 0x47b3a0
    void SetTankHitCount(int count)
    {
        tank_hits_left = tank_hit_count = count;
    }
    // FUNCTION: GAME 0x47b3c0
    void SetMustSteal(bool on)
    {
        must_steal = on;
    }
    // FUNCTION: GAME 0x47b3d0
    void SetDestroyMotor(bool destroy)
    {
        destroy_motor = destroy;
    }
    // FUNCTION: GAME 0x47b3e0
    void SetBreakMotor(bool on)
    {
        break_motor = on;
    }
    // FUNCTION: GAME 0x47b3f0
    char *GetModelName()
    {
        return model_name;
    }
    // FUNCTION: GAME 0x47b400
    void SetShowDamage(bool show)
    {
        show_damage = show;
    }
    // FUNCTION: GAME 0x47b410
    void Lock(bool lock)
    {
        if (lock)
            locks++;
        else
            locks--;
    }
    // FUNCTION: GAME 0x47b440
    void SetTemporary(bool b)
    {
        temporary = b;
    }
    // The old value
    // FUNCTION: GAME 0x47b450
    int SetShowEnergy(int show)
    {
        int old = show_energy;
        show_energy = show;
        return old;
    }
    // FUNCTION: GAME 0x47b470
    void SetUnknown217c(bool on)
    {
        unknown_217c = on;
    }
    // FUNCTION: GAME 0x47b480
    void SetAxis(int value)
    {
        axis = value;
    }
    // FUNCTION: GAME 0x47b490
    void SetUnbreakable(uint flags)
    {
        unbreakable = flags;
    }
    // The vehicle's dynamic collisions off, or on again, their second flag kept (read through its accessor: see
    // GetUnknown1fac); the name is ours. The chases and CAR_INVISIBLE turn them off for an invisible car, each setting
    // invisible itself: the copy stores nothing but negates the parameter.
    // FUNCTION: GAME 0x47b4b0
    void SetDynamicCollsOff(bool off)
    {
        SetDynamicCollsOn(!off, GetUnknown1fac());
    }

    bool unknown_20b0;                  // 0x20b0
    // 0x20b1 (PS2 0x2468), SoundsChange's: ChangeState turns the sounds on again with it (the name is ours)
    bool sounds_on;
    // 0x20b2 (PS2 0x246a; the name is ours): PS2's Init sets it for the models POLCAD, POLI, POLIMFOR and POLIMTUD;
    // G_LoadSaveClass::GarageGameDone doesn't take such a car into the garage
    bool police_model;
    bool unknown_20b3;                  // 0x20b3
    S_vector unknown_20b4;              // 0x20b4
    float unknown_20c0;                 // 0x20c0
    float unknown_20c4;                 // 0x20c4
    bool unknown_20c8;                  // 0x20c8
    C_actor *unknown_20cc;              // 0x20cc
    int parking_time;                   // 0x20d0, the game's time GetTimeParking counts from (the name is ours)
    bool unknown_20d4;                  // 0x20d4
    float unknown_20d8;                 // 0x20d8
    float unknown_20dc;                 // 0x20dc
    float unknown_20e0;                 // 0x20e0
    uint unknown_20e4;                  // 0x20e4
    // The car blows up a while after its energy is gone or its tank was hit (the names are ours): Update counts
    // explosion_time up to explosion_delay (10 to 16 s, Hit's 0 to 99 ms) and calls CarExplosion; ChangeState doesn't
    // let such a car sleep (PS2 0x23c0, 0x23c4, 0x246c)
    int explosion_time;                 // 0x20e8
    int explosion_delay;                // 0x20ec
    bool explosion_pending;             // 0x20f0
    // The names of these are ours, after the scripts' commands
    bool show_damage;                   // 0x20f1, SHOWCARDAMAGE's
    bool unknown_20f2;                  // 0x20f2
    // 0x20f3 (PS2 0x246f), GameDone counts the traffic's mafia cars down with it (the name is a guess)
    bool mafia_car;
    bool enter_protected;               // 0x20f4 (PS2 0x2470), SetEnterProtect's (the name is ours)
    // 0x20f5, the police watch the car (the name is a guess): C_shvestky::DriveCar sets it for a record's car while
    // its human is in it, and the car's collisions go to C_shvestky::CarCollision while it is set
    bool police_watched;
    bool must_steal;                    // 0x20f6 (PS2 0x2472), CAR_MUSTSTEAL's
    int axis;                           // 0x20f8 (PS2 0x23c8), CAR_SETAXIS sets 1
    uint unbreakable;                   // 0x20fc (PS2 0x23cc), CARF_UNBREAKABLE or 0
    float unknown_2100;                 // 0x2100, 1 again where the chases let the car go (C_sledovacka::RemoveCar)
    // 0x2104 (PS2 0x2473), a car in the police's service (the name is ours): PS2's C_shvestky sets it for the cars it
    // sends and its PocetPolicejnichPlechovekVRici ("the number of police cans in the region") counts the cars with it;
    // a car leaving the police's faces with it set runs C_traffic_car::ChlupatejVystrik
    bool police_car;
    // 0x2105 (PS2 0x2474), set by C_traffic_car (0x4b6d95), cleared at 0x41f429: C_player::Do_AB_OwnerNULL hijacks a
    // car of the traffic with it set no more than a police car
    bool unknown_2105;
    bool unknown_2106;                  // 0x2106
    // 0x2108 and 0x210c (PS2 0x23d4 and 0x2476), the doors locked for a while (the names are ours): 2000 ms from
    // C_human::Use_Actor's getting out, 2500 from _intern_ThrowMeFromCar's throw; AI counts it down and locks the vehicle
    // meanwhile
    int door_lock_time;
    bool door_locked;
    bool break_motor;                   // 0x210d (PS2 0x2477), CAR_BREAKMOTOR's
    uint unknown_2110;                  // 0x2110
    uint unknown_2114;                  // 0x2114
    bool unknown_2118;                  // 0x2118
    // 0x2119 (PS2 0x2479), set with the camera's CAMPF_HIDE_CAR, which turns the car's frame off (G_Camera::Begin),
    // cleared by G_Camera::End (the name is ours)
    bool hidden_by_camera;
    uint color;                         // 0x211c, the model's variant, GetColor's (the name is ours)
    S_vector unknown_2120;              // 0x2120
    int unknown_212c;                   // 0x212c, CAR_UNKNOWN_212C_*
    bool unknown_2130;                  // 0x2130
    // 0x2131 (PS2 0x247a), set by C_human::HitInCar when the human in the driver's seat dies (the name is a guess)
    bool driver_killed;
    float unknown_2134;                 // 0x2134
    // The FUEL and TANK dummies' places in the model (Init) and the tank's radius, which Hit's shots test (the names
    // are ours)
    S_vector fuel_pos;                  // 0x2138
    S_vector tank_pos;                  // 0x2144
    float tank_radius;                  // 0x2150
    // SetTankHitCount's (PS2 0x23f0 and 0x23f4, the names are ours): PS2's Hit counts the first down, GameInit and
    // Reset set it to the second again, which the constructor sets to 5 to 9
    int tank_hits_left;                 // 0x2154
    int tank_hit_count;                 // 0x2158
    // 0x215c (PS2 0x2462), RefreshActivePlayer's: the player drives (the name is a guess)
    bool driven_by_player;
    S_vector unknown_2160;              // 0x2160
    uint unknown_216c;                  // 0x216c
    // 0x2170 (PS2 0x2463), the car drives where it mustn't (the name is ours): PS2's AI clears it and sets it again
    // where it calls C_shvestky::CarIllegalPath, for a wheel on a surface of type 3; the police's SHVF_ILLEGAL_PATH
    // ends without it
    bool illegal_path;
    float unknown_2174;                 // 0x2174
    int show_energy;                    // 0x2178, CAR_SWITCHSHOWENERGY's (the name is ours)
    bool unknown_217c;                  // 0x217c (PS2 0x2464), CARLIGHT_MAIN clears it with the lights on, sets it off
    // 0x217d (PS2 0x2460), SetTrafficCar's: a car of the traffic (the name is ours, after the setter)
    bool traffic_car;
    bool unknown_217e;                  // 0x217e (PS2 0x2461)
    S_vector unknown_2180;              // 0x2180
    // 0x218c (PS2 0x240c), the model's name, which the constructor clears and C_traffic_generator::PlayerInTaxi
    // compares with the taxis' (the name is ours)
    char model_name[32];
    int actual_level;                   // 0x21ac, GetActualLevel's (the name is ours)
    // GetLevelsCount's (the name is ours; PS2's vector of S_CARINIT_CAR at 0x2430)
    std::vector<S_CARINIT_CAR> v_levels; // 0x21b0
    // 0x21c0 (PS2 0x243c), a bit for each seat whose using objects are in the game's (the name is ours)
    int seat_objects;
    // SetEnterProtect1's one bit a seat (the name is ours)
    uint enter_protect;                 // 0x21c4
    // GetOwner's (the name is ours): 0xa0 bytes each
    std::vector<S_INPOINT> v_seats;    // 0x21c8
    // 0x21d8 (PS2 0x2450), the car's own shadow, "cars low shadow.I3D"'s Box01 (GameInit), which ShadowCarOn turns off
    // while the game's shadow is on (the name is ours)
    I3D_frame *shadow_frame;
    int locks;                          // 0x21dc, CAR_LOCK's count (Lock; the name is ours)
    // What PlayStep took from the cutscene's record (PS2 0x2458, 0x245c; the names are ours): the engine's state
    // (CAR_REC_*_SHIFT) and the broken wheels, which UpdateFromRecord applies, and the position, for the speed
    uint record_state;                  // 0x21e0
    uint record_broken_wheels;          // 0x21e4
    S_vector record_pos;                // 0x21e8
    S_car_dropouts dropouts;            // 0x21f4
    bool unknown_2208;                  // 0x2208
    bool unknown_2209;                  // 0x2209
    bool destroy_motor;                 // 0x220a, CAR_SETDESTROYMOTOR's (the name is ours)
    bool unknown_220b;                  // 0x220b
    // 0x220c (PS2 0x247f; the name is a guess), set for the cars the player left in the garage, and by the scripts'
    // DAN_INTERNAL_1; C_game::Done removes such cars (PS2's C_game::VyhjebejTemporaryho, "throw the temporary one
    // out", clears it, CarExplosion sets it)
    bool temporary;
    // 0x2210 (PS2 0x23ac; the name is a guess), set to CAR_DEATH_FADE_START or 0 by the fights' Tick when its party's
    // hunt ends; in ms, which PS2's Update counts up with a flag of its (PS2 0x2480) set, to C_game::AddDeathHumanFade
    // at 4000
    int death_fade_time;
    bool unknown_2214;                  // 0x2214
    bool unknown_2215;                  // 0x2215
    bool unknown_2216;                  // 0x2216
    bool unknown_2217;                  // 0x2217
    bool unknown_2218;                  // 0x2218
    // The names are ours, after the scripts' commands
    bool in_water;                      // 0x2219 (PS2 0x248a), CAR_INWATER reads it
    bool invisible;                     // 0x221a, CAR_INVISIBLE sets it
    bool unknown_221b;                  // 0x221b
};

// SYNTHETIC: GAME 0x41bc90
// C_car::`scalar deleting destructor'

// The out-of-line vector helpers at the file's end: the levels' and the seats' (Init's insert), and S_AXLE's insert and
// construct, which PrepareCarToShow calls out of line (other vectors of their element sizes fold with them)
// TEMPLATE: GAME 0x42cfc0
// ?size@?$vector@US_CARINIT_CAR@@V?$allocator@US_CARINIT_CAR@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x42cff0
// ?insert@?$vector@US_EXHAUST@@V?$allocator@US_EXHAUST@@@std@@@std@@QAEPAUS_EXHAUST@@PAU3@ABU3@@Z

// TEMPLATE: GAME 0x42db00
// ?insert@?$vector@US_INPOINT@C_car@@V?$allocator@US_INPOINT@C_car@@@std@@@std@@QAEXPAUS_INPOINT@C_car@@IABU34@@Z

// TEMPLATE: GAME 0x42e170
// ?_Ucopy@?$vector@US_CARINIT_CAR@@V?$allocator@US_CARINIT_CAR@@@std@@@std@@IAEPAUS_CARINIT_CAR@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x42e1b0
// ?_Ufill@?$vector@US_CARINIT_CAR@@V?$allocator@US_CARINIT_CAR@@@std@@@std@@IAEXPAUS_CARINIT_CAR@@IABU3@@Z

// TEMPLATE: GAME 0x42e1f0
// ?_Construct@std@@YIXPAUS_sound_play@C_game@@ABU23@@Z

// Set while the scripts' RECLOADFULL plays a cutscene's record; the cars read it (the names are ours)
extern bool record_playing;

// The flag's setter, whose copy is among the accessors at the end of the file at 0x460a50
// FUNCTION: GAME 0x47b4a0
inline void SetRecordPlaying(bool on)
{
    record_playing = on;
}
