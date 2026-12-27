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
    float gear_ratio;                   // 0x0
    float upshift_rotations_pct;                   // 0x4
    float downshift_rotations_pct;                   // 0x8
};

// A wheel's values, the elements of the init's arrays at 0x120 + 0x28 * n (ten each), then its three bytes and the
// last five; the tyre is saved as its index in C_Vehicle::v_tyre, the init has its id
struct S_STCARS_WHEEL
{
    float spring_stiffness;        // 0x0
    float spring_length;        // 0x4
    float damping_extend;        // 0x8
    float damping_compress;        // 0xc
    int tyre_id;          // 0x10
    float grip_max;        // 0x14
    float slip_angle;        // 0x18
    float skid_factor;        // 0x1c
    float spin_speed;        // 0x20
    float grip_long_min;        // 0x24
    float grip_long_max;        // 0x28
    float grip_lat_min;        // 0x2c
    float grip_lat_max;        // 0x30
    float rolling_friction;        // 0x34
    float flat_grip_max;        // 0x38
    float flat_slip_angle;        // 0x3c
    float flat_skid_factor;        // 0x40
    float flat_spin_speed;        // 0x44
    float flat_grip_long_min;        // 0x48
    float flat_grip_long_max;        // 0x4c
    float flat_grip_lat_min;        // 0x50
    float flat_grip_lat_max;        // 0x54
    float flat_rolling_friction;        // 0x58
    float steer_pct;        // 0x5c
    uchar axle_drive;        // 0x60
    uchar axle_steered;        // 0x61
    uchar axle_handbrake;        // 0x62
    float brake_pct_left;        // 0x63
    float brake_pct_right;        // 0x67
    float skid_angle;        // 0x6b
    float skid_snd_angle_min;        // 0x6f
    float skid_snd_angle_max;        // 0x73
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
    char crash_1_names[0x10];                  // 0x0, S_CARINIT's without _a/_b (the name is a guess)
    char crash_2_names[0x10];                  // 0x10, likewise (the name is a guess)
    float crash_speeds;                            // 0x20, likewise (the name is a guess)
    uchar crash_airborne;                         // 0x24, likewise (the name is a guess)
};

// One of the car's two sounds' parameters (the init's 0x7f4 to 0xc50 and 0xca4 to 0x1110), 0x44a bytes
struct S_STCARS_SND
{
    S_STCARS_SLOT_F set0[5];            // 0x0
    S_STCARS_SLOT_F set1[5];            // 0xf5
    S_STCARS_SLOT set2[5];              // 0x1ea
    char idle_name[0x10];                  // 0x2da, S_CARINIT's without _a/_b (the name is a guess)
    float idle_rotations_max_pct;       // 0x2ea, S_CARINIT's idle_rotations_max_pct_a / _b
    float idle_volume;                  // 0x2ee
    char environment_name[0x10];                  // 0x2f2, likewise (the name is a guess)
    float environment_pitch_min;        // 0x302, S_CARINIT's environment_pitch_min_a / _b
    float environment_pitch_max;        // 0x306
    float environment_speed_min_pct;    // 0x30a
    float environment_speed_full_pct;   // 0x30e
    float environment_volume;           // 0x312
    char sound_names[10][0x10];               // 0x316, likewise (the name is a guess)
    S_STCARS_REC recs[4];               // 0x3b6
};

struct STCars
{
    float mass;                   // 0x0, kg (S_CARINIT's first three floats, split as there)
    float engine_power;           // 0x4, kW
    float power_pct;              // 0x8, per cent
    float power_rotations;              // 0xc
    float max_rotations;             // 0x10
    float min_rotations;             // 0x14
    float moment_peak;             // 0x18
    float moment_at_idle;             // 0x1c
    float moment_at_max;             // 0x20
    float peak_start_rotations;             // 0x24
    float peak_end_rotations;             // 0x28
    float engine_braking;             // 0x2c
    float engine_inertia;             // 0x30
    float clutch_moment;             // 0x34
    float clutch_disengage_time;             // 0x38
    float clutch_engage_time;             // 0x3c
    float clutch_slip_rotations;             // 0x40
    float clutch_bite_rotations;             // 0x44
    float clutch_full_rotations;             // 0x48
    float num_gears;             // 0x4c
    S_STCARS_GEAR gears[11];      // 0x50
    float drag_coef;             // 0xd4
    float drag_area;             // 0xd8
    float downforce_front_coef;             // 0xdc
    float downforce_front_area;             // 0xe0
    float downforce_rear_coef;             // 0xe4
    float downforce_rear_area;             // 0xe8
    float steer_max_slow;             // 0xec
    float steer_max_fast;             // 0xf0
    float steer_diff_max;             // 0xf4
    float steer_speed_slow;             // 0xf8
    float steer_back_speed_slow;             // 0xfc
    float steer_speed_fast;            // 0x100
    float steer_back_speed_fast;            // 0x104
    float center_of_mass_frac_x;            // 0x108
    float center_of_mass_frac_y;            // 0x10c
    float center_of_mass_frac_z;            // 0x110
    float gravity;            // 0x114
    float tank_size;            // 0x118
    float fuel_consumption;            // 0x11c
    S_STCARS_WHEEL wheels[10];    // 0x120
    float inertia_y;            // 0x5c6
    float inertia_z;            // 0x5ca
    float inertia_x;            // 0x5ce
    float brake_force;            // 0x5d2
    float brake_ramp_time;            // 0x5d6
    float handbrake_force;            // 0x5da
    float handbrake_ramp_time;            // 0x5de
    bool own_body_material;             // 0x5e2
    float body_friction;            // 0x5e3
    float body_bounce;            // 0x5e7
    int traction_control_gear;              // 0x5eb
    bool antilock;             // 0x5ef
    bool stability_control;             // 0x5f0
    bool fixed_steering;             // 0x5f1
    float strip_speed;            // 0x5f2
    bool has_roof;             // 0x5f6
    int exhaust_particle;              // 0x5f7
    float max_speed;            // 0x5fb
    float exhaust_speed_min;            // 0x5ff
    float exhaust_speed_max;            // 0x603
    float unknown_607;            // 0x607, S_CARINIT::unknown_610's, which stays (nothing reads it)
    float unknown_60b;            // 0x60b, unknown_614's
    float unknown_60f;            // 0x60f, unknown_618's
    float unknown_613;            // 0x613, unknown_61c's
    bool own_bumps;             // 0x617
    float bump_flat_max;            // 0x618
    float bump_flat_min;            // 0x61c
    float bump_len_max;            // 0x620
    float bump_len_min;            // 0x624
    float bump_height_max;            // 0x628
    float motor_full_speed;            // 0x62c
    float motor_min_speed;            // 0x630
    float motor_max_energy;            // 0x634
    float motor_absorb_pct;            // 0x638
    float motor_min_power_factor;            // 0x63c
    float smoke_energy;            // 0x640
    float heavy_smoke_energy;            // 0x644
    float smoke_max_speed;            // 0x648
    int smoke_particle;              // 0x64c, S_CARINIT::smoke_particle's
    int heavy_smoke_particle;              // 0x650
    float gearbox_full_speed;            // 0x654
    float gearbox_min_speed;            // 0x658
    float gearbox_max_energy;            // 0x65c
    float gearbox_absorb_pct;            // 0x660
    float wheel_full_speed;            // 0x664
    float wheel_min_speed;            // 0x668
    float wheel_max_energy;            // 0x66c
    float wheel_absorb_pct;            // 0x670
    float wheel_bend_angle_max;            // 0x674
    float wheel_bend_energy;            // 0x678
    float car_full_speed;            // 0x67c
    float car_min_speed;            // 0x680
    float car_max_energy;            // 0x684
    float car_absorb_pct;            // 0x688
    float body_full_speed;            // 0x68c
    float body_min_speed;            // 0x690
    float body_absorb_pct;            // 0x694
    float body_max_deform_x;            // 0x698
    float body_max_deform_y;            // 0x69c
    float body_max_deform_z;            // 0x6a0
    float bumper_full_speed;            // 0x6a4
    float bumper_min_speed;            // 0x6a8
    float bumper_max_energy;            // 0x6ac
    float bumper_absorb_pct;            // 0x6b0
    float bumper_max_deform_x;            // 0x6b4
    float bumper_max_deform_y;            // 0x6b8
    float bumper_max_deform_z;            // 0x6bc
    float glass_full_speed;            // 0x6c0
    float glass_min_speed;            // 0x6c4
    float glass_max_energy;            // 0x6c8
    float glass_absorb_pct;            // 0x6cc
    float glass_max_deform_x;            // 0x6d0
    float glass_max_deform_y;            // 0x6d4
    float glass_max_deform_z;            // 0x6d8
    float glass_break_energy;            // 0x6dc
    char glass_texture[0x10];       // 0x6e0
    char glass_alpha_texture[0x10];       // 0x6f0
    float light_full_speed;            // 0x700
    float light_min_speed;            // 0x704
    float light_max_energy;            // 0x708
    float light_break_energy;            // 0x70c
    float light_absorb_pct;            // 0x710
    float light_max_deform_x;            // 0x714
    float light_max_deform_y;            // 0x718
    float light_max_deform_z;            // 0x71c
    float spz_full_speed;            // 0x720
    float spz_min_speed;            // 0x724
    float spz_max_energy;            // 0x728
    float spz_absorb_pct;            // 0x72c
    float spz_max_deform_x;            // 0x730
    float spz_max_deform_y;            // 0x734
    float spz_max_deform_z;            // 0x738
    float mirror_full_speed;            // 0x73c
    float mirror_min_speed;            // 0x740
    float mirror_max_energy;            // 0x744
    float mirror_absorb_pct;            // 0x748
    float mirror_max_deform_x;            // 0x74c
    float mirror_max_deform_y;            // 0x750
    float mirror_max_deform_z;            // 0x754
    float wing_full_speed;            // 0x758
    float wing_min_speed;            // 0x75c
    float wing_max_energy;            // 0x760
    float wing_absorb_pct;            // 0x764
    float wing_max_deform_x;            // 0x768
    float wing_max_deform_y;            // 0x76c
    float wing_max_deform_z;            // 0x770
    float door_full_speed;            // 0x774
    float door_min_speed;            // 0x778
    float door_max_energy;            // 0x77c
    float door_absorb_pct;            // 0x780
    float door_max_deform_x;            // 0x784
    float door_max_deform_y;            // 0x788
    float door_max_deform_z;            // 0x78c
    float roof_full_speed;            // 0x790
    float roof_min_speed;            // 0x794
    float roof_max_energy;            // 0x798
    float roof_absorb_pct;            // 0x79c
    float roof_max_deform_x;            // 0x7a0
    float roof_max_deform_y;            // 0x7a4
    float roof_max_deform_z;            // 0x7a8
    float skid_spin_speed;            // 0x7ac
    float skid_spin_range;            // 0x7b0
    float skid_volume_rate;            // 0x7b4
    float load_moment_min_pct;            // 0x7b8
    float load_moment_max_pct;            // 0x7bc
    float load_rise_rate;            // 0x7c0
    float load_fall_rate;            // 0x7c4
    bool ai_car;             // 0x7c8
    char engine_switch_names_a[3][0x10];        // 0x7c9
    S_STCARS_SND snd_a;           // 0x7f9
    char door_names_a[2][0x10];       // 0xc43, the first set's door names
    char engine_switch_names_b[3][0x10]; // 0xc63, the second set's engine names (the record mixes the sets' ends)
    char engine_ai_name_b[0x10];      // 0xc93, the second set's AI engine name
    float engine_ai_pitch_min_b;            // 0xca3
    float engine_ai_pitch_max_b;            // 0xca7
    float engine_ai_rotations_full_pct_b;            // 0xcab
    float engine_ai_volume_b;            // 0xcaf
    S_STCARS_SND snd_b;           // 0xcb3
    char door_names_b[2][0x10];        // 0x10fd
};
#pragma pack(pop)

// A surface's grip curve as tables\tyres.bin has it (S_SRFC_CURVE before ConvertTyres), 0x24 bytes; the names are ours
struct S_TSRFC_CURVE
{
    float grip_max;                   // 0x0
    float angle;                        // 0x4, in degrees
    float skid_factor;                   // 0x8
    float spin_speed;                   // 0xc
    float min_1;                        // 0x10
    float max_1;                        // 0x14
    float min_2;                        // 0x18
    float max_2;                        // 0x1c
    float rolling_friction;                   // 0x20
};

// A tyre on one material as the file has it (PS2 S_TSRFC), after the material: 0x4c bytes in the file, of which
// ConvertTyres reads 0x48
struct S_TSRFC
{
    S_TSRFC_CURVE curve[2];             // 0x0
};

// C_car::unbreakable's value, which the scripts' CAR_UNBREAKABLE sets or clears: the detail bits Update takes off the
// vehicle's (the name is ours; PS2's sets 0xc000, VEHDETAIL_DAMAGE and VEHDETAIL_DEFORM)
#define CARF_UNBREAKABLE VEHDETAIL_DAMAGE

// C_car::cache_flags's bits (the names are ours, by value): ChcesMeSejmout has checked the wheels' materials
#define CARCACHE_ON_ROAD 1

// What CarExplosion hands C_game::NewExplosion: the range and the power, and the sound table's sound (the names are
// ours)
#define CAR_EXPLOSION_RANGE 10.0f
#define CAR_EXPLOSION_POWER 200.0f
#define CAR_EXPLOSION_SOUND 0xb7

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
        S_vector car_energy_params;
        float car_absorb_pct;
        float car_energy;
        bool car_energy_taken;          // C_car's (the name is a guess)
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
// (C_Vehicle::FindZoneByPos's) or a wheel's index above them (the names are ours)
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
    bool reset_at_rest;                  // 0x2, C_car's (the name is a guess)
    bool enter_protected;               // 0x3
    bool police_watched;               // 0x4
    bool break_motor;                   // 0x5
    uint break_motor_period;                  // 0x6
    uint break_motor_timer;                  // 0xa
    bool break_motor_running;                  // 0xe
    int cache_flags;                   // 0xf, C_car's (the name is a guess)
    bool on_road;                  // 0x13
    bool driver_killed;                 // 0x14
    int tank_hits_left;                 // 0x15
    int tank_hit_count;                 // 0x19
    bool illegal_path;                  // 0x1d
    bool traffic_car;                   // 0x1e
    int actual_level;                   // 0x1f
    int seat_objects;                   // 0x23
    int locks;                          // 0x27
    bool destroy_motor;                 // 0x2b
    bool destroy_motor_braking;                  // 0x2c
    bool temporary;                     // 0x2d
    int death_fade_time;                // 0x2e
    bool hit_front_static;                  // 0x32
    bool hit_rear_static;                  // 0x33
    bool no_projector_lights;                  // 0x34, C_car's (the name is a guess)
    float driver_power_coeff;                 // 0x35
    float slope_power_coeff;                 // 0x39
    uint quiet_timer;                  // 0x3d
    int explosion_time;                 // 0x41
    int explosion_delay;                // 0x45
    bool explosion_pending;             // 0x49
    bool show_damage;                   // 0x4a
    bool mafia_car;                     // 0x4b
    bool must_steal;                    // 0x4c
    int axis;                           // 0x4d
    uint unbreakable;                   // 0x51
    float max_cut_time;                 // 0x55
    bool police_car;                    // 0x59
    bool mafia_driven;                  // 0x5a
    bool replaced_by_wreck;                  // 0x5b
    int door_lock_time;                 // 0x5c
    bool door_locked;                   // 0x60
    bool main_lights_manual;                  // 0x61
    bool invisible;                     // 0x62
    uchar car_energy_block[0x18];           // 0x63, the 0x18 bytes from the car's 0x20b4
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
    void SetEngineSoundPriority(uint priority);

public:
    // A seat (PS2 C_car::S_INPOINT), 0xa0 bytes (PS2's 0xd0)
    struct S_INPOINT
    {
        S_vector pos;                       // 0x0, in the car's frame (C_human::Update seats the human there)
        bool occupied;                      // 0xc
        // 0xd, GetSeatProperty's third (inverted); Init sets it for a seat's SM dummy
        bool small_seat;
        bool unknown_e;                     // 0xe (PS2 0xc6), a bool of the original's: nothing reads it
        bool unknown_f;                     // 0xf (PS2 0xc7), likewise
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
    bool SetOwner(C_actor *act, int seat, float mass);
    // False for a seat the car hasn't (PS2 name; the bools' names are ours: the seat on the right, in the front row,
    // of a big car (GetAnimIDForUseCar's table), with its door open (Movement)
    bool GetSeatProperty(int seat, bool &right, bool &front, bool &big, bool &door_open);
    // The human in a seat (PS2 name), NULL for none
    C_human *GetOwner(int seat);
    // PS2 name and parameter
    void SetDriver(bool driver);
    // The car's tuning levels (PS2 name), which GameInit loads
    bool LoadLevelTables();
    // PS2 name; the scripts' CAR_REPAIR passes true
    void _RepairPosition(bool repair);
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
    bool CarExplosion(uint unused);
    // The car taken out of the game (PS2 name and parameter), which C_mission's FrmActBuff_StoreActor and
    // FrmActBuff_StoreActiveActor call with 2 for a kept car
    void DeactivateCar(uint flags);
    // PS2 name and parameters, which C_mission::FrmActBuff_IsActiveActor calls with 0 and true
    void Reset(float new_speed, bool repair);
    // PS2 name; the scripts call it after C_Vehicle::Deactivate(0), as PS2's
    void ResetCar();
    // PS2 name (Czech): the car itself where it would run the point over, else NULL
    C_car *ChcesMeSejmout(const S_vector &pos, float range);
    // PS2 names, which C_racing calls
    void SetShadowsToMe(bool on);
    void SetTransparency(float alpha);
    // PS2 name and parameters, Hit's
    int DetectWheel(int wheel, const S_vector &pos, bool local);
    // The vehicle's callbacks, which Init sets (PS2 names, static members as PS2's; the parameters' names are ours)
    static bool Actor_Col_Info(const void *other, const S_vector &point, const S_vector &axis, S_vector *rel,
        S_vector *point_vel, float *mass, S_vector *rot_response, float *f2, bool &b);
    static void Call_Collision(const void *context, const void *other, const S_vector &v1, const S_vector &v2,
        const S_vector &v3, float f);
    static void Call_Collision1(const void *context, const void *other, const S_vector &v1, const S_vector &v2,
        const S_vector &v3);
    static bool Actor_Filter(const void *context, const void *other, bool &b);
    static void Was_Collision(const void *context, const S_vector &impulse, const S_vector &v2, const S_vector &point,
        float f, const S_vector &rel_vel, const void *other_actor, const void *other_coll, bool b);
    static void Deform_Vehicle_Part(const void *context, I3D_frame *frm, uint flags, const S_vector &v1,
        const S_vector &v2, bool b);
    static void Vehicle_Repair(const void *context);
    static void Break_Glass(const void *context, int i, const S_vector &pos, const char *name);
    static void Wake_Up(const void *context);
    static const void *Collision_Filter_Body(const void *context, const void *other, const S_vector &point,
        const S_vector &normal);
    static const void *Collision_Filter_Wheel(const void *context, const void *other, int wheel);
    static bool Prepare_DropOut_Wheel(const void *context, int wheel, const S_vector &v, const S_vector *p);
    static bool Prepare_DropOut(const void *context, int i, const S_vector &v, const S_vector *p);
    // A part of the car falling off (PS2 name and parameters)
    static bool Drop_Out(C_car *car, I3D_frame *frm, void *p, int i, int j);
    // The car's init to the saved structure and back (PS2 names and parameters)
    void WriteSaveStruct(STCars *save, S_CARINIT *init, bool tyre_indices);
    void ReadSaveStruct(STCars *save, S_CARINIT *init, bool tyre_indices);
    // The model matrix's inverse, made from the frame's world matrix first with update (PS2 name)
    const S_matrix &GetInvModelMatrix(bool update);
    // The car's energy for the HUD (PS2 name)
    float ShowCarEnergy();
    // A point of the car in world space: one of the model's two points (the AI00 dummy's, ai_point_front, for front,
    // else the AI01's) times the model matrix, kept in ai_point_front_world or ai_point_back_world (PS2 name and
    // parameter)
    const S_vector &GetAIPos(bool front);
    // The tank's place in the world (the name is ours): the AI's actionTick reads it for a burning car
    // FUNCTION: GAME 0x51ad30
    void GetTankPos(S_vector &pos) const
    {
        pos = tank_pos * model_matrix;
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
    // Takes the roof of a model off, or puts it back (PS2 name, Czech slang): its frames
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
    void SetTemporary(bool on)
    {
        temporary = on;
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
    void SetMainLightsManual(bool on)
    {
        main_lights_manual = on;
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
    // GetUpperCollOn); the name is ours. The chases and CAR_INVISIBLE turn them off for an invisible car, each setting
    // invisible itself: the copy stores nothing but negates the parameter.
    // FUNCTION: GAME 0x47b4b0
    void SetDynamicCollsOff(bool off)
    {
        SetDynamicCollsOn(!off, GetUpperCollOn());
    }

    // 0x20b0, Hit's HIT_SHOT sets it where the shot's frame belongs to another actor, GetMaterialID skips the deform
    // zones while it is set (the name is a guess)
    bool shot_forwarded;
    // 0x20b1 (PS2 0x2468), SoundsChange's: ChangeState turns the sounds on again with it (the name is ours)
    bool sounds_on;
    // 0x20b2 (PS2 0x246a; the name is ours): PS2's Init sets it for the models POLCAD, POLI, POLIMFOR and POLIMTUD;
    // G_LoadSaveClass::GarageGameDone doesn't take such a car into the garage
    bool police_model;
    // 0x20b3, Update adds VEHDETAIL_PROJECTOR_LIGHTS for the player's car only while it is clear; nothing sets it (the
    // name is a guess)
    bool no_projector_lights;
    // 0x20b4, the car's own energy: x the impact (mass times speed) that takes all of it, y the least impact that
    // takes any, z the full energy (Hit, Was_Collision, ShowCarEnergy)
    S_vector car_energy_params;
    float car_absorb_pct;                 // 0x20c0
    float car_energy;                 // 0x20c4
    // 0x20c8, set where Hit or Was_Collision took energy off, Update clears it each tick (the name is a guess)
    bool car_energy_taken;
    C_actor *collision_actor;              // 0x20cc
    int parking_time;                   // 0x20d0, the game's time GetTimeParking counts from (the name is ours)
    bool in_tunnel;                  // 0x20d4
    float driver_power_coeff;                 // 0x20d8
    float slope_power_coeff;                 // 0x20dc
    // 0x20e0, gear_ratios[1] * moment_peak / (mass * drive_wheel_radius): Update boosts a car below 3.4 on a slope by
    // 3.4 / it (the name is a guess)
    float first_gear_accel;
    uint quiet_timer;                  // 0x20e4
    // The car blows up a while after its energy is gone or its tank was hit (the names are ours): Update counts
    // explosion_time up to explosion_delay (10 to 16 s, Hit's 0 to 99 ms) and calls CarExplosion; ChangeState doesn't
    // let such a car sleep (PS2 0x23c0, 0x23c4, 0x246c)
    int explosion_time;                 // 0x20e8
    int explosion_delay;                // 0x20ec
    bool explosion_pending;             // 0x20f0
    // The names of these are ours, after the scripts' commands
    bool show_damage;                   // 0x20f1, SHOWCARDAMAGE's
    // 0x20f2, Collision_Filter_Body's MAT_MASLOVKA branch sets it and pushes the car only while it is clear; Update
    // clears it each tick (the name is a guess)
    bool maslovka_handled;
    // 0x20f3 (PS2 0x246f), GameDone counts the traffic's mafia cars down with it (the name is a guess)
    bool mafia_car;
    bool enter_protected;               // 0x20f4 (PS2 0x2470), SetEnterProtect's (the name is ours)
    // 0x20f5, the police watch the car (the name is a guess): C_shvestky::DriveCar sets it for a record's car while
    // its human is in it, and the car's collisions go to C_shvestky::CarCollision while it is set
    bool police_watched;
    bool must_steal;                    // 0x20f6 (PS2 0x2472), CAR_MUSTSTEAL's
    int axis;                           // 0x20f8 (PS2 0x23c8), CAR_SETAXIS sets 1
    uint unbreakable;                   // 0x20fc (PS2 0x23cc), CARF_UNBREAKABLE or 0
    float max_cut_time;                 // 0x2100, 1 again where the chases let the car go (C_sledovacka::RemoveCar)
    // 0x2104 (PS2 0x2473), a car in the police's service (the name is ours): PS2's C_shvestky sets it for the cars it
    // sends and its PocetPolicejnichPlechovekVRici ("the number of police cans in the region") counts the cars with it;
    // a car leaving the police's faces with it set runs C_traffic_car::ChlupatejVystrik
    bool police_car;
    // 0x2105 (PS2 0x2474), set by C_traffic_car (0x4b6d95), cleared at 0x41f429: C_player::Do_AB_OwnerNULL hijacks a
    // car of the traffic with it set no more than a police car
    bool mafia_driven;
    bool replaced_by_wreck;                  // 0x2106
    // 0x2108 and 0x210c (PS2 0x23d4 and 0x2476), the doors locked for a while (the names are ours): 2000 ms from
    // C_human::Use_Actor's getting out, 2500 from _intern_ThrowMeFromCar's throw; AI counts it down and locks the vehicle
    // meanwhile
    int door_lock_time;
    bool door_locked;
    bool break_motor;                   // 0x210d (PS2 0x2477), CAR_BREAKMOTOR's
    uint break_motor_period;                  // 0x2110
    uint break_motor_timer;                  // 0x2114
    bool break_motor_running;                  // 0x2118
    // 0x2119 (PS2 0x2479), set with the camera's CAMPF_HIDE_CAR, which turns the car's frame off (G_Camera::Begin),
    // cleared by G_Camera::End (the name is ours)
    bool hidden_by_camera;
    uint color;                         // 0x211c, the model's variant, GetColor's (the name is ours)
    S_vector prev_pos;              // 0x2120
    // 0x212c, CARCACHE_* bits: what Update clears each tick and ChcesMeSejmout computes once (the name is a guess)
    int cache_flags;
    bool on_road;                  // 0x2130
    // 0x2131 (PS2 0x247a), set by C_human::HitInCar when the human in the driver's seat dies (the name is a guess)
    bool driver_killed;
    float driver_killed_steer;                 // 0x2134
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
    S_vector entry_pos;              // 0x2160
    uint collision_timer;                  // 0x216c
    // 0x2170 (PS2 0x2463), the car drives where it mustn't (the name is ours): PS2's AI clears it and sets it again
    // where it calls C_shvestky::CarIllegalPath, for a wheel on a surface of type 3; the police's SHVF_ILLEGAL_PATH
    // ends without it
    bool illegal_path;
    // 0x2174, AI sets CAR_MAX_STEP / time where a tick is longer than CAR_MAX_STEP, else 1; nothing reads it (the name
    // is a guess)
    float step_scale;
    int show_energy;                    // 0x2178, CAR_SWITCHSHOWENERGY's (the name is ours)
    bool main_lights_manual;                  // 0x217c (PS2 0x2464), CARLIGHT_MAIN clears it with the lights on, sets it off
    // 0x217d (PS2 0x2460), SetTrafficCar's: a car of the traffic (the name is ours, after the setter)
    bool traffic_car;
    bool lane_change;                  // 0x217e (PS2 0x2461)
    S_vector lane_change_pos;              // 0x2180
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
    bool give_way;                  // 0x2208
    // 0x2209, with give_way: AI steers +0.2 with it, -0.2 without (the name is a guess)
    bool give_way_right;
    bool destroy_motor;                 // 0x220a, CAR_SETDESTROYMOTOR's (the name is ours)
    bool destroy_motor_braking;                  // 0x220b
    // 0x220c (PS2 0x247f; the name is a guess), set for the cars the player left in the garage, and by the scripts'
    // DAN_INTERNAL_1; C_game::Done removes such cars (PS2's C_game::VyhjebejTemporaryho, "throw the temporary one
    // out", clears it, CarExplosion sets it)
    bool temporary;
    // 0x2210 (PS2 0x23ac; the name is a guess), set to CAR_DEATH_FADE_START or 0 by the fights' Tick when its party's
    // hunt ends; in ms, which PS2's Update counts up with a flag of its (PS2 0x2480) set, to C_game::AddDeathHumanFade
    // at 4000
    int death_fade_time;
    bool hit_front_static;                  // 0x2214
    bool hit_rear_static;                  // 0x2215
    bool hit_front;                  // 0x2216
    bool hit_rear;                  // 0x2217
    // 0x2218, set by GameInit, ResetCar and Reset with speed 0: the next Update holds an empty car still once and
    // clears it (the name is a guess)
    bool reset_at_rest;
    // The names are ours, after the scripts' commands
    bool in_water;                      // 0x2219 (PS2 0x248a), CAR_INWATER reads it
    bool invisible;                     // 0x221a, CAR_INVISIBLE sets it
    bool collided;                  // 0x221b

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    bool IsPoliceModel() const
    {
        return police_model;
    }
    C_actor *GetCollisionActor() const
    {
        return collision_actor;
    }
    void SetCollisionActor(C_actor *value)
    {
        collision_actor = value;
    }
    bool IsShowDamage() const
    {
        return show_damage;
    }
    void SetPoliceWatched(bool b)
    {
        police_watched = b;
    }
    bool MustSteal() const
    {
        return must_steal;
    }
    void SetMaxCutTime(float value)
    {
        max_cut_time = value;
    }
    bool IsPoliceCar() const
    {
        return police_car;
    }
    void SetPoliceCar(bool b)
    {
        police_car = b;
    }
    bool IsMafiaDriven() const
    {
        return mafia_driven;
    }
    void SetDoorLockTime(int value)
    {
        door_lock_time = value;
    }
    void SetHiddenByCamera(bool b)
    {
        hidden_by_camera = b;
    }
    bool IsDriverKilled() const
    {
        return driver_killed;
    }
    void SetDriverKilled(bool b)
    {
        driver_killed = b;
    }
    const S_vector &GetFuelPos() const
    {
        return fuel_pos;
    }
    bool IsDrivenByPlayer() const
    {
        return driven_by_player;
    }
    bool IsIllegalPath() const
    {
        return illegal_path;
    }
    bool IsTrafficCar() const
    {
        return traffic_car;
    }
    void SetLaneChange(bool b)
    {
        lane_change = b;
    }
    void SetLaneChangePos(const S_vector &value)
    {
        lane_change_pos = value;
    }
    const std::vector<S_INPOINT> &GetVSeats() const
    {
        return v_seats;
    }
    bool IsTemporary() const
    {
        return temporary;
    }
    int GetDeathFadeTime() const
    {
        return death_fade_time;
    }
    void SetDeathFadeTime(int value)
    {
        death_fade_time = value;
    }
    bool IsHitRearStatic() const
    {
        return hit_rear_static;
    }
    bool IsHitFront() const
    {
        return hit_front;
    }
    void SetResetAtRest(bool b)
    {
        reset_at_rest = b;
    }
    void SetInvisible(bool b)
    {
        invisible = b;
    }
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
