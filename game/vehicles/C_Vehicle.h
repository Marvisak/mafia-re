#pragma once

#include "Main.h"

#include <vector>

#include "I3D/I3D.h"
#include "collision/g_colls.h"

// A surface's grip curve of a tyre, as ConvertTyres makes it from the file's (S_TSRFC_CURVE), 0x2c bytes. The values'
// meanings aren't known: the first is scaled, the second turned from degrees into radians, and the two pairs of
// limits get their ranges. The names are ours.
struct S_SRFC_CURVE
{
    float unknown_00;                   // 0x0, the file's times 1000
    float angle;                        // 0x4, in radians
    float unknown_08;                   // 0x8
    float unknown_0c;                   // 0xc
    float min_1;                        // 0x10
    float max_1;                        // 0x14
    float range_1;                      // 0x18, max_1 - min_1
    float min_2;                        // 0x1c
    float max_2;                        // 0x20
    float range_2;                      // 0x24, max_2 - min_2
    float unknown_28;                   // 0x28
};

// A tyre on one material (PS2 S_SRFC), 0x5c bytes. PS2's is 0x34, of another design.
struct S_SRFC
{
    int material;                       // 0x0, an index into materialList
    S_SRFC_CURVE curve[2];              // 0x4
};

// A tyre (PS2 S_TYRE), 0x28 bytes: tables\tyres.bin's, or the "user" tyre SetTyres puts first
struct S_TYRE
{
    int id;                             // 0x0
    char name[0x20];                    // 0x4
    std::vector<S_SRFC> *surfaces;      // 0x24, NULL for the user tyre
};

// What a car's wheels do on a material (PS2 S_VEH_MATERIAL), 0x30 bytes, from materialList (C_car::LoadMaterials).
// The meanings aren't known; the comments give LoadMaterials' limits and defaults.
struct S_VEH_MATERIAL
{
    int id;                             // 0x0, its index in materialList
    float unknown_04;                   // 0x4, at most unknown_08; 100
    float unknown_08;                   // 0x8, 100
    float unknown_0c;                   // 0xc, at most unknown_10; 100
    float unknown_10;                   // 0x10, 100
    float unknown_14;                   // 0x14, 0 to 0.2 (asphalt 0.012, grass 0.07); 0
    float unknown_18;                   // 0x18, 0 to 1; 0.35
    float unknown_1c;                   // 0x1c, 1 to 2; 1
    int unknown_20;                     // 0x20
    int unknown_24;                     // 0x24
    int unknown_28;                     // 0x28
    bool unknown_2c;                    // 0x2c, set for asphalt, paving, pavement, concrete, rock, rails and brick wall
    bool unknown_2d;                    // 0x2d, the same
};

class I3D_emitor;

// A car's particle emitter (PS2 S_VEH_PARTICLE), 0x1c bytes, one for each of gameParticleTable's (C_car::
// LoadParticles). PS2's is 0x50, of another design (PS2 keeps a pool of them).
struct S_VEH_PARTICLE
{
    I3D_emitor *emitor;                 // 0x0, linked to the scene's primary sector; NULL if its model didn't load
    S_vector velocity;                  // 0x4, its PP_VELOCITY
    S_vector velocity_end;              // 0x10, PP_VELOCITY_END
};

// A skid mark of a wheel (PS2 S_SLAIF), 0x14 bytes: two models from shlaif01.i3d and shlaif02.i3d, each with its visual
// (GameInit; the names are ours)
struct S_SLAIF
{
    I3D_model *model_1;                 // 0x0
    I3D_frame *visual_1;                // 0x4, model_1's first child
    I3D_model *model_2;                 // 0x8
    I3D_frame *visual_2;                // 0xc
    bool unknown_10;                    // 0x10
    uchar unknown_11;                   // 0x11, never set
    bool unknown_12;                    // 0x12
};

// A vehicle's wheel (the name is ours; PS2's C_Vehicle has them through pointers too), 0x1d4 bytes: CbEnumObj makes one
// for each "WH*" frame, in a list (C_Vehicle::wheel_list), and Init points C_Vehicle::wheels at them
struct S_wheel
{
    // 0x0, a copy of the frame's name, "<model>.WH<L|R><number>..." (the name is ours)
    char *name;
    I3D_frame *frame;                   // 0x4, the chases take the last wheel's position
    // 0x8, the frame's parent, which the resets place and turn (Init; the name is ours)
    I3D_frame *parent;
    // 0xc (PS2 0x15c), GetWheelCamPos's distance outwards from pos, to the right for the odd wheels (the name is ours);
    // Init sets it to the frame's local x
    float cam_offset;
    // 0x10 (PS2 0x30), the wheel's position in the vehicle, GetWheelCamPos's (the name is ours)
    S_vector pos;
    S_vector world_pos;                 // 0x1c, the frame's world position (the resets, GameInit; the name is ours)
    S_vector unknown_28;                // 0x28, world_pos less the up axis times radius
    S_vector unknown_34;                // 0x34
    S_vector unknown_40;                // 0x40
    S_vector unknown_4c;                // 0x4c
    S_vector unknown_58;                // 0x58
    S_vector unknown_64;                // 0x64
    S_vector unknown_70;                // 0x70
    S_vector unknown_7c;                // 0x7c, the camera "C In" tilts by their sum
    float unknown_88;                   // 0x88
    float unknown_8c;                   // 0x8c
    float unknown_90;                   // 0x90, unknown_94 times unknown_88
    float unknown_94;                   // 0x94
    float unknown_98;                   // 0x98
    float unknown_9c;                   // 0x9c
    float unknown_a0;                   // 0xa0
    float unknown_a4;                   // 0xa4
    int unknown_a8;                     // 0xa8, a tyre's id (InitCar)
    int tyre;                           // 0xac, its index in C_Vehicle::v_tyre (the names are ours)
    int surface;                        // 0xb0, the index in the tyre's surfaces of the material below, -1 for none
    int material;                       // 0xb4, the material GameInit looks for in them
    float unknown_b8;                   // 0xb8
    float unknown_bc;                   // 0xbc, an angle in radians
    float unknown_c0;                   // 0xc0
    float unknown_c4;                   // 0xc4, a speed in m/s
    float unknown_c8;                   // 0xc8
    float unknown_cc;                   // 0xcc, 0.7 from GameInit
    float unknown_d0;                   // 0xd0, unknown_d4 less the range
    float unknown_d4;                   // 0xd4
    float unknown_d8;                   // 0xd8, unknown_dc less the range
    float unknown_dc;                   // 0xdc
    float unknown_e0;                   // 0xe0
    float unknown_e4;                   // 0xe4
    float unknown_e8;                   // 0xe8, an angle in radians
    float unknown_ec;                   // 0xec
    float unknown_f0;                   // 0xf0, a speed in m/s
    float unknown_f4;                   // 0xf4, unknown_f8 less the range
    float unknown_f8;                   // 0xf8
    float unknown_fc;                   // 0xfc, unknown_100 less the range
    float unknown_100;                  // 0x100
    float unknown_104;                  // 0x104
    float unknown_108;                  // 0x108
    // 0x10c and 0x110, Init's: half the height of the frame's bound box in world space, and 0.8 times it (the names are
    // guesses)
    float radius;
    float radius_2;
    float unknown_114;                  // 0x114
    float unknown_118;                  // 0x118, its share of the car's weight (InitCar)
    float unknown_11c;                  // 0x11c, a ratio of 0 to 1
    // 0x120, WHEELF_*; the chases also test 0x40000000 (the name is ours)
    uint flags;
    g_collision_header *unknown_124;    // 0x124, what the wheel's ray hit (DoWheelsCollision)
    std::vector<S_SLAIF> slaifs;        // 0x128, its skid marks (GameInit; the name is ours)
    // 0x138, Init's: the width of the frame's bound box in world space (the name is a guess); GameInit takes a number
    // in its parent's property times 0.01
    float width;
    S_vector unknown_13c;               // 0x13c
    S_vector unknown_148;               // 0x148
    S_vector unknown_154;               // 0x154
    S_vector unknown_160;               // 0x160
    uint unknown_16c;                   // 0x16c, the skid mark that is next (Slaif)
    float unknown_170;                  // 0x170, an angle in radians
    float unknown_174;                  // 0x174, an angle in radians
    float unknown_178;                  // 0x178, an angle in radians
    float unknown_17c;                  // 0x17c
    float unknown_180;                  // 0x180
    float unknown_184;                  // 0x184, an angle (InitCar)
    float unknown_188;                  // 0x188
    float unknown_18c;                  // 0x18c
    float unknown_190;                  // 0x190
    float unknown_194;                  // 0x194
    float unknown_198;                  // 0x198, a speed in m/s
    float unknown_19c;                  // 0x19c, a speed in m/s
    float unknown_1a0;                  // 0x1a0
    float unknown_1a4;                  // 0x1a4
    float unknown_1a8;                  // 0x1a8
    float unknown_1ac;                  // 0x1ac
    float unknown_1b0;                  // 0x1b0
    float unknown_1b4;                  // 0x1b4
    S_vector unknown_1b8;               // 0x1b8
    float unknown_1c4;                  // 0x1c4
    float unknown_1c8;                  // 0x1c8, 1000 from GameInit
    float unknown_1cc;                  // 0x1cc
    S_wheel *next;                      // 0x1d0, CbEnumObj's list of the wheels (the name is ours)
};

// S_wheel::flags' bits (the names are ours, by value where the role isn't known): InitCar sets 1, WHEELF_DRIVE and 4
// from the init's tables (a car needs a drive wheel, unless its flag 2 at 0xc70 is set), 0x200 for a wheel a strip
// names; the resets turn the frame back to its rest rotation where 1 is set and clear the others
#define WHEELF_UNKNOWN_1 0x1
#define WHEELF_DRIVE 0x2
#define WHEELF_UNKNOWN_4 0x4
// The collision bit, which GetCarWheelColl and SetCarWheelColl copy (the name is ours)
#define WHEELF_COLLISION 8
#define WHEELF_UNKNOWN_10 0x10
#define WHEELF_UNKNOWN_20 0x20
#define WHEELF_UNKNOWN_40 0x40
#define WHEELF_UNKNOWN_80 0x80
#define WHEELF_UNKNOWN_100 0x100
#define WHEELF_UNKNOWN_200 0x200
#define WHEELF_UNKNOWN_10000 0x10000
#define WHEELF_UNKNOWN_1000000 0x1000000
#define WHEELF_UNKNOWN_20000000 0x20000000
#define WHEELF_UNKNOWN_10000000 0x10000000
#define WHEELF_DROPPED_OUT 0x40000000   // the wheel fell off (C_car::Prepare_DropOut_Wheel; the name is ours)
// an irenka's spikes burst the tyre (C_car::Collision_Filter_Body; the name is ours)
#define WHEELF_PUNCTURED 0x80000000

// An exhaust pipe (PS2 S_EXHAUST, 0x30 bytes there), 0x18: where it is in the vehicle and where it points
struct S_EXHAUST
{
    S_vector pos;                       // 0x0
    S_vector dir;                       // 0xc
};

// A weight of the vehicle (PS2 S_BALLAST), 0x1c: Init gives it a place and a direction, SetSeatMass adds its mass
struct S_BALLAST
{
    S_vector pos;                       // 0x0
    S_vector dir;                       // 0xc
    float mass;                         // 0x18
};

// A door (PS2 S_DOOR, the names are ours), 0x58 bytes, with its window: Init makes them from the DOOR* frames, the
// seats point to theirs
struct S_DOOR
{
    I3D_frame *frame;                   // 0x0, the door's
    S_quat rot;                         // 0x4, its rotation
    S_vector pos;                       // 0x14, its place in the vehicle
    float angle;                        // 0x20, the opening so far
    float target_angle;                 // 0x24
    float max_angle;                    // 0x28, SetMaxDoorAngle's, 1.25 from Init
    float open_speed;                   // 0x2c, SetSpeedDoorOpen's, 1.45 from Init
    // 0x30, Init's: 0xc where the door's direction points back (its z is below 0), 4 where its property list
    // has "I"; OpenDoor sets 2
    ushort flags;
    I3D_frame *window;                  // 0x34, the door's WINDOW* child, NULL if it has none
    S_vector window_pos;                // 0x38, the window's position
    S_vector window_pos_2;              // 0x44, its x and y, and z set to y less 0.5
    float unknown_50;                   // 0x50, 0.3 with a window
    // 0x54, the window's deform zone, its index in C_Vehicle::deform_zones (InitRest)
    ushort window_zone;
    bool window_moving;                 // 0x56, OpenWindow sets it, DoWindows runs the window until it is there
    bool window_open;                   // 0x57, OpenWindow's: the window goes down (true) or up
};
// (the names are ours) OpenDoor sets it, DoDoors turns the door until it clears it
#define DOORF_MOVING 2
#define DOORF_I 4                       // the property list has "I"
#define DOORF_BACK 8                    // the door's direction points back (its z is below 0)

// A special collision's settings (PS2 S_DYN_COLL_SETTINGS, which has a third member), 8 bytes: the vehicle's centre has
// one of its own at 0x1ff0
struct S_DYN_COLL_SETTINGS
{
    uint type;                          // 0x0, DYNCOLL_*, 0x40 (the name is ours)
    bool on;                            // 0x4, true
};

// A seat of the vehicle (PS2 C_Vehicle::S_SEAT; the name is ours), 0x24 bytes. PS2's is 0x30, two of its 16-byte
// vectors and three floats.
struct S_vehicle_seat
{
    S_vector pos;                       // 0x0, the seat's frame's place in the vehicle (Init; the name is ours)
    S_vector dir;                       // 0xc, its direction (the name is ours)
    // 0x18 (PS2 0x20), SetSeatMass's: the pedestrians take a car whose driver's seat weighs something for driven
    float mass;
    int unknown_1c;                     // 0x1c
    // 0x20, the seat's door, Init's: the vehicle's door of the same number, if it has one (NULL in the Formula's
    // driver's seat, C_Vehicle::IsFormula)
    S_DOOR *door;
};

// C_Vehicle::lights' bits (the names are ours), which the setters at 0x47b220-0x47b380 and the scripts' CARLIGHT_*
// commands set: the lights themselves, then the projector lights' bits, each the projector of one light
#define VLIGHT_INDICATOR_L 0x1
#define VLIGHT_INDICATOR_R 0x2
// The indicators by the steering: PS2's DoLights sets them while it is set, and their setters (the driver's too) do
// nothing
#define VLIGHT_INDICATOR_AUTO 0x8
#define VLIGHT_LIGHT 0x80
// Set and cleared for the player getting into a car (C_human::Intern_UseCar; the names are ours, by value)
#define VLIGHT_UNKNOWN_10 0x10
#define VLIGHT_UNKNOWN_20 0x20
#define VLIGHT_UNKNOWN_100 0x100
#define VLIGHT_UNKNOWN_1000 0x1000
#define VLIGHT_UNKNOWN_800 0x800
#define VLIGHT_UNKNOWN_8000 0x8000
#define VLIGHT_MAIN 0x10000
#define VLIGHT_PROJECTOR_INDICATOR 0x100000
#define VLIGHT_PROJECTOR_LIGHT 0x200000
#define VLIGHT_PROJECTOR_UNKNOWN_400000 0x400000 // the lights of kinds 3 and 4 (the name is ours, by value)
#define VLIGHT_PROJECTOR_MAIN 0x800000  // CAR_SETPROJECTOR sizes it
#define VLIGHT_PROJECTOR_UNKNOWN_1000000 0x1000000 // kind 8 (the name is ours, by value)
#define VLIGHT_PROJECTOR_UNKNOWN_2000000 0x2000000 // kind 9 (the name is ours, by value)
#define VLIGHT_PROJECTORS 0xff00000
// DoLights' phases (the names are ours): the indicators' blink, its timer at blink_timer; and the flasher's, which
// alternates VLIGHT_UNKNOWN_10 and VLIGHT_UNKNOWN_20 while VLIGHT_LIGHT is on, its timer at flash_timer
#define VLIGHT_BLINK 0x10000000
#define VLIGHT_FLASH 0x20000000

// C_Vehicle::vehicle_flags' bits (the names are ours)
#define VEHF_UNKNOWN_1 0x1              // set by Reset (the name is ours)
#define VEHF_UNKNOWN_1000000 0x1000000 // cleared by SetPower and SetBrake (the name is ours)
#define VEHF_UNSTABLE 0x8               // IsVehicleUnstable's
#define VEHF_UNKNOWN_2000000 0x2000000 // C_human::TozNaselJsemTenNejvyssiMost looks for a bridge only with it
#define VEHF_LOCKED 0x10000000          // while LockVehicle's count is above 0
// Tick clears it, then sets it where an empty car has stood a second; Move sets it where the vehicle comes to rest (the
// name is ours, by value)
#define VEHF_UNKNOWN_2 0x2
// MotorForce's: the engine strains, a gear in at a stand; the gearbox and Move test it (the name is ours, by value)
#define VEHF_UNKNOWN_4 0x4

// unknown_5e8's bits, the clutch and gear state Tick works (the names are ours, by value)
#define GEARF_UNKNOWN_1 0x1
#define GEARF_UNKNOWN_2 0x2
#define GEARF_UNKNOWN_4 0x4
#define GEARF_UNKNOWN_8 0x8
#define GEARF_UNKNOWN_10 0x10
#define GEARF_UNKNOWN_20 0x20

// SoundInit's flags: an ambient sound at the scene's primary sector (none sets it)
#define VEHSND_AMBIENT 0x3
#define VEHSND_FULL_CONE 6.283185f        // a point sound's cone, all around

// C_Vehicle::detail_flags' bits, what of the vehicle runs: C_car::Update sets them each tick by the camera's distance
// and the game's options (the names are ours, after the functions that test them)
#define VEHDETAIL_AXLES 0x1             // the axles (UpdateAxis), within 50 m
#define VEHDETAIL_STEERING_WHEEL 0x2    // the steering wheel turns with the steering, within 10 m
#define VEHDETAIL_ROTATION_WHEELS 0x4   // the wheels turn (UpdateRotationWheels), within 24.5 m
#define VEHDETAIL_UNKNOWN_8 0x8         // Move's down forces (always set)
// Move tests the body's collisions: Update sets it while a wheel is off the ground
#define VEHDETAIL_BODY_COLLS 0x10
#define VEHDETAIL_PLAYER 0x20           // the player drives the car: the sounds' outside set
#define VEHDETAIL_SLAIF 0x40            // the skid marks (Slaif), within 80 m with the game's effects on
#define VEHDETAIL_LIGHTS 0x80           // DoLights, within 150 m
#define VEHDETAIL_PROJECTORS 0x100      // the lights' projectors, within 100 m
#define VEHDETAIL_PARTICLES 0x200       // the particles, within 100 m with the particles option on
#define VEHDETAIL_UNKNOWN_400 0x400     // Move keeps the matrices the body's collisions start from
#define VEHDETAIL_UNKNOWN_800 0x800     // within 20 m while rendered (DoWheelsCollision tests it)
#define VEHDETAIL_PROJECTOR_LIGHTS 0x1000 // the projectors' lights, for the player's car within 100 m
#define VEHDETAIL_DAMAGE 0x4000         // the hits damage the vehicle and its wheels (cleared for an unbreakable car)
#define VEHDETAIL_DEFORM 0x8000         // the hits deform the body (cleared for an unbreakable car)

// One sound set's curves, five slots each (the names are guesses): the playback rate's range, two windows of the
// engine's revolutions (in per cent in the init, in revolutions in the vehicle) and the volume's range; the sets with
// a flag per slot carry it after the curves
struct S_CAR_SND_CURVES
{
    float pitch_min[5];
    float pitch_max[5];
    float rev_a_min[5];
    float rev_a_max[5];
    float rev_b_min[5];
    float rev_b_max[5];
    float vol_min[5];
    float vol_max[5];
};
struct S_CAR_SND_CURVES_F : S_CAR_SND_CURVES
{
    uchar flag[5];
    uchar unknown_a5[3];
};

// The car's parameters (PS2 S_CARINIT), 0x449 dwords: what InitCar takes, kept at C_Vehicle::init (GetInit copies it
// out). The members are InitCar's accesses through its pointer, by offset; the arrays are those it indexes.
struct S_CARINIT
{
    float unknown_0[3];               // 0x0, indexed
    float unknown_c;                      // 0xc
    float unknown_10;                     // 0x10
    float unknown_14;                     // 0x14
    float unknown_18;                     // 0x18
    float unknown_1c;                     // 0x1c
    float unknown_20;                     // 0x20
    float unknown_24;                     // 0x24
    float unknown_28;                     // 0x28
    float unknown_2c;                     // 0x2c
    float unknown_30;                     // 0x30
    float unknown_34;                     // 0x34
    float unknown_38;                     // 0x38
    float unknown_3c;                     // 0x3c
    float unknown_40;                     // 0x40
    float unknown_44;                     // 0x44
    float unknown_48;                     // 0x48
    float unknown_4c;                     // 0x4c
    float unknown_50;                     // 0x50
    // 0x54, 0x80 and 0xac: per gear, InitCar's gear loops index them from 2 ([i - 2]), InitRest sets the first ones
    float unknown_54[10];               // 0x54
    float unknown_7c;
    float unknown_80[10];               // 0x80
    float unknown_a8;
    float unknown_ac[10];               // 0xac
    float unknown_d4;                     // 0xd4
    float unknown_d8;                     // 0xd8
    float unknown_dc;                     // 0xdc
    float unknown_e0;                     // 0xe0
    float unknown_e4;                     // 0xe4
    float unknown_e8;                     // 0xe8
    float unknown_ec;                     // 0xec
    float unknown_f0;                     // 0xf0
    float unknown_f4;                     // 0xf4
    float unknown_f8;                     // 0xf8
    float unknown_fc;                     // 0xfc
    float unknown_100;                    // 0x100
    float unknown_104;                    // 0x104
    float unknown_108;                    // 0x108
    float unknown_10c;                    // 0x10c
    float unknown_110;                    // 0x110
    float unknown_114;                    // 0x114
    float unknown_118;                    // 0x118
    float unknown_11c;                    // 0x11c
    float unknown_120[10];            // 0x120, indexed
    float unknown_148[10];            // 0x148, indexed
    float unknown_170[10];            // 0x170, indexed
    float unknown_198[10];            // 0x198, indexed
    int unknown_1c0[10];              // 0x1c0, indexed
    float unknown_1e8[10];            // 0x1e8, indexed
    float unknown_210[10];            // 0x210, indexed
    float unknown_238[10];            // 0x238, indexed
    float unknown_260[10];            // 0x260, indexed
    float unknown_288[10];            // 0x288, indexed
    float unknown_2b0[10];            // 0x2b0, indexed
    float unknown_2d8[10];            // 0x2d8, indexed
    float unknown_300[10];            // 0x300, indexed
    float unknown_328[10];            // 0x328, indexed
    float unknown_350[10];            // 0x350, indexed
    float unknown_378[10];            // 0x378, indexed
    float unknown_3a0[10];            // 0x3a0, indexed
    float unknown_3c8[10];            // 0x3c8, indexed
    float unknown_3f0[10];            // 0x3f0, indexed
    float unknown_418[10];            // 0x418, indexed
    float unknown_440[10];            // 0x440, indexed
    float unknown_468[10];            // 0x468, indexed
    float unknown_490[10];            // 0x490, indexed
    float unknown_4b8[10];            // 0x4b8, indexed
    uchar unknown_4e0[10];            // 0x4e0, indexed
    uchar unknown_4ea[10];            // 0x4ea, indexed
    uchar unknown_4f4[12];            // 0x4f4, indexed
    float unknown_500[10];            // 0x500, indexed
    float unknown_528[10];            // 0x528, indexed
    float unknown_550[10];            // 0x550, indexed
    float unknown_578[10];            // 0x578, indexed
    float unknown_5a0[10];            // 0x5a0, indexed
    float unknown_5c8;                    // 0x5c8
    float unknown_5cc;                    // 0x5cc
    float unknown_5d0;                    // 0x5d0
    float unknown_5d4;                    // 0x5d4
    float unknown_5d8;                    // 0x5d8
    float unknown_5dc;                    // 0x5dc
    float unknown_5e0;                    // 0x5e0
    bool unknown_5e4;                    // 0x5e4
    float unknown_5e8;                    // 0x5e8
    float unknown_5ec;                    // 0x5ec
    int unknown_5f0;                      // 0x5f0
    bool unknown_5f4;                    // 0x5f4
    bool unknown_5f5;                    // 0x5f5
    bool unknown_5f6;                    // 0x5f6
    float unknown_5f8;                      // 0x5f8
    bool unknown_5fc;                    // 0x5fc
    int unknown_600;                      // 0x600
    float unknown_604;                    // 0x604
    float unknown_608;                    // 0x608
    float unknown_60c;                    // 0x60c
    float unknown_610;                    // 0x610
    float unknown_614;                    // 0x614
    float unknown_618;                    // 0x618
    float unknown_61c;                      // 0x61c
    bool unknown_620;                    // 0x620
    float unknown_624;                      // 0x624
    float unknown_628;                      // 0x628
    float unknown_62c;                      // 0x62c
    float unknown_630;                      // 0x630
    float unknown_634;                      // 0x634
    float unknown_638;                    // 0x638
    float unknown_63c;                    // 0x63c
    float unknown_640;                      // 0x640
    float unknown_644;                      // 0x644
    float unknown_648;                      // 0x648
    float unknown_64c;                      // 0x64c
    float unknown_650;                      // 0x650
    float unknown_654;                    // 0x654
    int unknown_658;                        // 0x658
    int unknown_65c;                      // 0x65c
    float unknown_660;                    // 0x660
    float unknown_664;                    // 0x664
    float unknown_668;                      // 0x668
    float unknown_66c;                      // 0x66c
    float unknown_670;                    // 0x670
    float unknown_674;                    // 0x674
    float unknown_678;                      // 0x678
    float unknown_67c;                      // 0x67c
    float unknown_680;                    // 0x680
    float unknown_684;                      // 0x684
    float unknown_688;                    // 0x688
    float unknown_68c;                    // 0x68c
    float unknown_690;                      // 0x690
    float unknown_694;                    // 0x694
    float unknown_698;                    // 0x698
    float unknown_69c;                    // 0x69c
    float unknown_6a0;                    // 0x6a0
    float unknown_6a4;                    // 0x6a4
    float unknown_6a8;                      // 0x6a8
    float unknown_6ac;                      // 0x6ac
    float unknown_6b0;                    // 0x6b0
    float unknown_6b4;                    // 0x6b4
    float unknown_6b8;                    // 0x6b8
    float unknown_6bc;                    // 0x6bc
    float unknown_6c0;                    // 0x6c0
    float unknown_6c4;                      // 0x6c4
    float unknown_6c8;                      // 0x6c8
    float unknown_6cc;                    // 0x6cc
    float unknown_6d0;                    // 0x6d0
    float unknown_6d4;                    // 0x6d4
    float unknown_6d8;                      // 0x6d8
    char unknown_6dc[0x10];
    char unknown_6ec[0x10];
    float unknown_6fc;                    // 0x6fc
    float unknown_700;                    // 0x700
    float unknown_704;                      // 0x704
    float unknown_708;                      // 0x708
    float unknown_70c;                      // 0x70c
    float unknown_710;                    // 0x710
    float unknown_714;                    // 0x714
    float unknown_718;                    // 0x718
    float unknown_71c;                    // 0x71c
    float unknown_720;                    // 0x720
    float unknown_724;                      // 0x724
    float unknown_728;                      // 0x728
    float unknown_72c;                    // 0x72c
    float unknown_730;                    // 0x730
    float unknown_734;                    // 0x734
    float unknown_738;                    // 0x738
    float unknown_73c;                    // 0x73c
    float unknown_740;                      // 0x740
    float unknown_744;                      // 0x744
    float unknown_748;                    // 0x748
    float unknown_74c;                    // 0x74c
    float unknown_750;                    // 0x750
    float unknown_754;                    // 0x754
    float unknown_758;                    // 0x758
    float unknown_75c;                      // 0x75c
    float unknown_760;                      // 0x760
    float unknown_764;                    // 0x764
    float unknown_768;                    // 0x768
    float unknown_76c;                    // 0x76c
    float unknown_770;                    // 0x770
    float unknown_774;                    // 0x774
    float unknown_778;                      // 0x778
    float unknown_77c;                      // 0x77c
    float unknown_780;                    // 0x780
    float unknown_784;                    // 0x784
    float unknown_788;                    // 0x788
    float unknown_78c;                    // 0x78c
    float unknown_790;                    // 0x790
    float unknown_794;                      // 0x794
    float unknown_798;                      // 0x798
    float unknown_79c;                    // 0x79c
    float unknown_7a0;                    // 0x7a0
    float unknown_7a4;                    // 0x7a4
    float unknown_7a8;                    // 0x7a8
    float unknown_7ac;                    // 0x7ac
    float unknown_7b0;                      // 0x7b0
    float unknown_7b4;                    // 0x7b4
    float unknown_7b8;                    // 0x7b8
    float unknown_7bc;                    // 0x7bc
    float unknown_7c0;                    // 0x7c0
    char unknown_7c4[3][0x10];
    char curve_names_a[3][5][0x10];     // 0x7f4, the three sets' names, five slots each (the name is a guess)
    char unknown_8e4[0x10];
    char unknown_8f4[0x10];
    char unknown_904[10][0x10];
    char unknown_9a4[4][0x10];
    char unknown_9e4[4][0x10];
    char unknown_a24[2][0x10];
    S_CAR_SND_CURVES_F curves_a[2];     // 0xa44, the sets' curves (the name is a guess)
    S_CAR_SND_CURVES curves_a2;         // 0xb94, the third set has no flags
    float unknown_c34;                    // 0xc34
    float unknown_c38;                    // 0xc38
    float unknown_c3c;                    // 0xc3c
    float unknown_c40;                    // 0xc40
    float unknown_c44;                    // 0xc44
    float unknown_c48;                    // 0xc48
    float unknown_c4c;                    // 0xc4c
    float unknown_c50[4];             // 0xc50
    uchar unknown_c60[4];
    char unknown_c64[3][0x10];
    char unknown_c94[0x10];
    char curve_names_b[3][5][0x10];     // 0xca4, as curve_names_a
    char unknown_d94[0x10];
    char unknown_da4[0x10];
    char unknown_db4[10][0x10];
    char unknown_e54[4][0x10];
    char unknown_e94[4][0x10];
    char unknown_ed4[2][0x10];
    float unknown_ef4;                    // 0xef4
    float unknown_ef8;                    // 0xef8
    float unknown_efc;                    // 0xefc
    float unknown_f00;                    // 0xf00
    S_CAR_SND_CURVES_F curves_b[2];     // 0xf04
    S_CAR_SND_CURVES curves_b2;         // 0x1054
    float unknown_10f4;                   // 0x10f4
    float unknown_10f8;                   // 0x10f8
    float unknown_10fc;                   // 0x10fc
    float unknown_1100;                   // 0x1100
    float unknown_1104;                   // 0x1104
    float unknown_1108;                   // 0x1108
    float unknown_110c;                   // 0x110c
    float unknown_1110[4];            // 0x1110
    uchar unknown_1120[4];
};

// A body collision's sphere (PS2 S_COLBODY_EMITOR), 0x3c bytes: a frame under a body collision's frame
struct S_COLBODY_EMITOR
{
    I3D_frame *frame;                   // 0x0, NULL once PrepareBodyColls has unlinked it
    S_vector pos;                       // 0x4, the frame's position
    S_vector unknown_10;                // 0x10
    S_vector unknown_1c;                // 0x1c, ClearBodyCollAddTrack zeroes it
    S_vector unknown_28;                // 0x28
    float radius;                       // 0x34, half the box's height, scaled
    int unknown_38;                     // 0x38

    // Zeroes itself (the local of CbEnumCollsActiveSphere is zeroed before the frame's tests, as inline code)
    S_COLBODY_EMITOR() { memset(this, 0, sizeof(S_COLBODY_EMITOR)); }
};

// A body collision's frame and those under it (PS2 S_COLBODY_HEAD), 0x74 bytes: C_Vehicle's vector at 0x4ac holds them,
// each destroying its own (0x4d1410 is the destructor's out-of-line copy)
struct S_COLBODY_HEAD
{
    std::vector<S_COLBODY_EMITOR> emitors; // 0x0
    std::vector<S_COLBODY_HEAD> children;  // 0x10
    I3D_frame *frame;                   // 0x20
    S_vector pos;                       // 0x24, the frame's position
    S_vector unknown_30;                // 0x30, the way of the sphere (BodyCollision)
    S_vector unknown_3c;                // 0x3c, ClearBodyCollAddTrack zeroes it
    S_vector unknown_48;                // 0x48, the position in the car's world (BodyCollision)
    float radius;                       // 0x54, half the box's height, scaled
    bool unknown_58;                    // 0x58, the name's character 7 after the prefix is 'B'
    I3D_bbox bbox;                      // 0x5c, scaled
};

// What BodyCollision's last sphere test hit (PS2 C_Vehicle::col_resp, 32 bytes with its aligned vector, a static the
// function alone uses; the type and the members are ours): the surface's normal and the actor whose collision it was
struct S_COL_RESP
{
    S_vector normal;                    // 0x0
    C_actor *owner;                     // 0xc, NULL for the level's
    uint unknown_10;                    // 0x10, nothing reads it
};

// The argument of CbEnumBodyColl, EnumColSphere and CbEnumCollsActiveSphere (PS2 S_COL_POM): the length of the
// vehicle's name that the frames' names start with, the vehicle's model, and the list to fill or the head to fill
struct S_COL_POM
{
    int name_len;                       // 0x0
    I3D_frame *root;                    // 0x4
    union
    {
        std::vector<S_COLBODY_HEAD> *heads; // 0x8
        S_COLBODY_HEAD *head;
    };
};

// A strip's frame, as the vehicle's model has them (PS2 S_STRIP, of another design: 0x14 bytes): the frames named
// STRIP[L|R][M|F|B]* (PC only), 0xc bytes
struct S_STRIP
{
    I3D_frame *frame;                   // 0x0
    float length;                       // 0x4, the frame's bounding box's size in z
    ushort number;                      // 0x8, the number in the frame's name, twice, and 1 more for the right side's
    short kind;                         // 0xa, STRIPKIND_*, 0 for the L and R strips
};
// S_STRIP::kind's bits (the names are ours): UpdateStrips turns and stretches the strips with STRIPF_DYNAMIC, a
// FRONT one from its own place to a wheel, a BACK one the other way round, a middle one between two wheels
#define STRIPF_DYNAMIC 1
#define STRIPF_FRONT 2
#define STRIPF_BACK 4
#define STRIPKIND_MIDDLE STRIPF_DYNAMIC         // STRIPML*, STRIPMR* (the names are ours)
#define STRIPKIND_FRONT (STRIPF_DYNAMIC | STRIPF_FRONT)
#define STRIPKIND_BACK (STRIPF_DYNAMIC | STRIPF_BACK)

// A light of the vehicle (PS2 S_LIGHT, 0x40 bytes there), 0x20 bytes: a LIGHT* frame, its BILLBOARD* child and its
// projector, which the destructor releases
struct S_LIGHT
{
    I3D_frame *frame;                   // 0x0, the dummy
    I3D_frame *billboard;               // 0x4, its child, off
    I3D_projector *projector;           // 0x8, CreateLightProjector's (or the pair's special one)
    I3D_light *projector_light;         // 0xc, the projector's light
    ushort type;                        // 0x10, LIGHTTYPE_*
    ushort deform_zone;                 // 0x12, the index of the deform zone it is in, 0x8000 and up for none (Deform)
    // 0x14, LIGHTF_*; LoadVehicleState and SaveVehicleState keep it and health as floats
    uint flags;
    // 0x18, the light's health: InitDamage sets it to the vehicle's, Deform lowers it by the damage, and the light
    // breaks below the vehicle's unknown_d0 (the name is a guess)
    float health;
    ushort projector_index;             // 0x1c, in the projectors (S_LPROJECTOR), for the special ones
};

// S_LIGHT::type, by the frames' names (LIGHTRE*, LIGHTIN*, LIGHTBI*, LIGHTLI*, LIGHTBR*, LIGHTBA*; the names are
// guesses). The side is the frame's x in the vehicle. SetProjectorSize sizes each type's projector by its
// VLIGHT_PROJECTOR_*.
#define LIGHTTYPE_INDICATOR_L 1
#define LIGHTTYPE_INDICATOR_R 2
#define LIGHTTYPE_BACK_INDICATOR_L 3
#define LIGHTTYPE_BACK_INDICATOR_R 4
#define LIGHTTYPE_LIGHT_L 5
#define LIGHTTYPE_LIGHT_R 6
#define LIGHTTYPE_REVERSE 7
#define LIGHTTYPE_BRAKE 8
#define LIGHTTYPE_BACK 9
// S_LIGHT::flags (the names are guesses): the light is broken (Deform sets it, the light stays off); the pair of
// lights of a special projector
#define LIGHTF_BROKEN 0x1
#define LIGHTF_SPECIAL_PROJECTOR 0x80000000

// A projector light (PS2 S_LPROJECTOR), 0x1c bytes: the frame it replaces the light of, and what
// CreateSpecialLightProjector made
struct S_LPROJECTOR
{
    I3D_frame *frame;                   // 0x0, the dummy with the property
    I3D_projector *projector;           // 0x4
    I3D_light *light;                   // 0x8
    ITexture *texture_1;                // 0xc
    ITexture *texture_2;                // 0x10
    ITexture *texture_3;                // 0x14
    ushort flags;                       // 0x18, LPROJF_*
};

// S_LPROJECTOR::flags: the textures in use, 1 and 2 (SwitchSpecialProjectorTexture), and the pair's projector DoLights
// placed this tick (cleared for all at its start; the name is a guess)
#define LPROJF_PLACED 0x80

// A deform zone (PS2 S_DEFORM_ZONE, 0x3c bytes there), 0x34 bytes: what CbEnumDeform makes for each "[DEFORM xxx]"
// frame. C_Vehicle keeps them twice: the zones as they are (0x214) and as they were (0x204, PS2's
// S_DEFORM_ZONE_ORIG), whose fields InitCar sets together.
struct S_DEFORM_ZONE
{
    I3D_frame *frame;                   // 0x0
    I3D_mesh_object *mesh;              // 0x4, the copy of the frame's mesh that the zone deforms
    I3D_material *unknown_8;            // 0x8, the zone's material (a copy for the glass)
    ushort type;                        // 0xc, DEFZONE_*
    ushort flags;                       // 0xe, 1: hidden (LoadVehicleState)
    float unknown_10;                   // 0x10
    float unknown_14;                   // 0x14
    float unknown_18;                   // 0x18, 100 for DEFZONE_BODY
    float unknown_1c;                   // 0x1c
    float unknown_20;                   // 0x20
    float unknown_24;                   // 0x24
    float unknown_28;                   // 0x28
    float unknown_2c;                   // 0x2c
    float unknown_30;                   // 0x30
};
#define DEFZONEF_HIDDEN 1
#define DEFZONEF_DAMAGED 2
#define VEHDAMAGEF_UNKNOWN_1 1
// Deform's flags (the names are guesses): the force counts however small it is; no damage to the zones' state
#define DEFORMF_FORCE 1
#define DEFORMF_NO_DAMAGE 2
#define VEHDAMAGEF_UNKNOWN_2 2
#define VEHDAMAGEF_UNKNOWN_4 4
#define VEHDAMAGEF_UNKNOWN_8 8
#define LIGHT_NO_DEFORM_ZONE 0x8000     // S_LIGHT::deform_zone's bit of "none" (the name is ours)
#define DEFZONE_BODY 1                  // (the names are ours, from the strings)
#define DEFZONE_BUMPER 2
#define DEFZONE_GLASS 3
#define DEFZONE_MIRROR 4
#define DEFZONE_LIGHT 5
#define DEFZONE_WING 6
#define DEFZONE_SPZ 7
#define DEFZONE_DOOR 8
#define DEFZONE_ROOF 9

// An axle (PS2 S_AXLE, 0x20 bytes there), 0x18 bytes: the frame AXIS<type><number> and its place
struct S_AXLE
{
    I3D_frame *frame;                   // 0x0
    int index;                          // 0x4, the number in the frame's name
    S_vector pos;                       // 0x8, from the frame's property, in metres
    bool left;                          // 0x14, the 'L' axles
    bool single;                        // 0x15, the only one of its number on the side, or the middle's ('0')
};

// The element of C_Vehicle's vector at 0x1fc0 (a placeholder: nothing in this file fills it)
struct S_unknown_1fc0
{
    uchar unknown_0[0x4];
};

// The callbacks C_car sets through the SetCallback* functions (PS2's types, as the setters' mangled names give them;
// the names are ours, after the setters), each given C_Vehicle::callback_context first
typedef bool (*VEH_CALLBACK_ACI)(const void *context, const S_vector &, const S_vector &, S_vector *, S_vector *,
                                 float *,
                                 S_vector *, float *, bool &);
typedef void (*VEH_CALLBACK_CC)(const void *context, const void *, const S_vector &, const S_vector &, const S_vector &,
                                float);
typedef void (*VEH_CALLBACK_CC1)(const void *context, const void *, const S_vector &, const S_vector &,
                                 const S_vector &);
typedef bool (*VEH_CALLBACK_AF)(const void *context, const void *, bool &);
typedef void (*VEH_CALLBACK_WC)(const void *context, const S_vector &, const S_vector &, const S_vector &, float,
                                const S_vector &, const void *, const void *, bool);
typedef bool (*VEH_CALLBACK_PD)(const void *context, int, const S_vector &, const S_vector *);
typedef bool (*VEH_CALLBACK_PDW)(const void *context, int, const S_vector &, const S_vector *);
typedef void (*VEH_CALLBACK_BG)(const void *context, int, const S_vector &, const char *);
typedef void (*VEH_CALLBACK_WU)(const void *context);
typedef const void *(*VEH_CALLBACK_CFB)(const void *context, const void *, const S_vector &, const S_vector &);
typedef const void *(*VEH_CALLBACK_CFW)(const void *context, const void *, int);
typedef void (*VEH_CALLBACK_DVP)(const void *context, I3D_frame *, uint, const S_vector &, const S_vector &, bool);
typedef void (*VEH_CALLBACK_VR)(const void *context);
// Init's own two, which nothing sets on the PC (the names are ours): a seat's frame; a special collision's
// frame, its settings and its number
typedef void (*VEH_CALLBACK_SEAT)(const void *context, I3D_frame *frame);
typedef void (*VEH_CALLBACK_DYNCOLL)(const void *context, I3D_frame *frame, S_DYN_COLL_SETTINGS *settings, int index);

// What SaveVehicleState writes and LoadVehicleState reads (PS2 name of the functions; the types' names are ours):
// packed, a header of the placement, the motion and the state by value (a member of the vehicle each, named after it),
// the counts of the four tables that follow, and the tables. Version 9.
#define VEHICLE_STATE_VERSION 9

#pragma pack(push, 1)
struct S_VEHICLE_STATE
{
    int version;                        // 0x0
    uint size;                          // 0x4, GetVehicleStateSize's
    S_vector pos;                       // 0x8, the model frame's
    S_quat rot;                         // 0x14
    S_vector velocity;                  // 0x24
    S_vector angular_velocity;          // 0x30
    bool      unknown_bc; // 0x3c
    int       lock_count; // 0x3d
    int       unknown_f8; // 0x41
    uint      lights; // 0x45
    int       old_lights; // 0x49
    float     blink_on_time; // 0x4d
    float     blink_off_time; // 0x51
    float     blink_timer; // 0x55
    float     indicator_steer_min; // 0x59
    float     flash_period; // 0x5d
    float     flash_timer; // 0x61
    int       unknown_140; // 0x65
    float     unknown_144; // 0x69
    float     unknown_148; // 0x6d
    int       unknown_150; // 0x71
    float     steering_linearity;       // 0x198, SetSteeringLinearity's, SetSteer's analog bend
    float     unknown_19c; // 0x79
    int       unknown_1a0; // 0x7d
    uint      vehicle_flags; // 0x81
    int       unknown_1a8; // 0x85
    float     unknown_1b0; // 0x89
    float     unknown_1b4; // 0x8d
    float     unknown_1ec; // 0x91
    int       unknown_224; // 0x95
    bool      unknown_228; // 0x99
    bool      has_driver; // 0x9a
    bool      unknown_2e0; // 0x9b
    float     unknown_350; // 0x9c
    float     unknown_354; // 0xa0
    float     unknown_3bc; // 0xa4
    float     unknown_3c0; // 0xa8
    float     unknown_3cc; // 0xac
    // 0x3f8, with the seats' and ballasts' masses (SetSeatMass); world_pos is it times model_matrix
    S_vector  center_of_mass;
    bool      sounds_enabled; // 0xbc
    float     unknown_434; // 0xbd
    // 0x438, the inverse inertia per axis with the load, between the matrices at 0xda8 and 0xd68
    S_vector  inv_inertia;
    bool      inside_view; // 0xcd
    bool      inside_sounds; // 0xce
    float     unknown_494; // 0xcf
    float     unknown_4a0; // 0xd3
    float     speed_limit; // 0xd7
    bool      analog_steer; // 0xdb
    bool      analog_power; // 0xdc
    bool      analog_brake; // 0xdd
    bool      analog_clutch; // 0xde
    float     time_step;                // 0x4c8, the tick's time step, which the brake's and handbrake's ramps add
    bool      auto_gearing; // 0xe3
    float     unknown_540; // 0xe4
    float     unknown_544; // 0xe8
    float     rotations; // 0xec
    bool      unknown_550; // 0xf0
    float     unknown_554; // 0xf1
    int       gear; // 0xf5
    int       wanted_gear;              // 0x560, SetGear's
    float     unknown_5b4; // 0xfd
    float     brake_value;              // 0x5b8, SetBrake's
    float     unknown_5dc; // 0x105
    float     unknown_5e4; // 0x109
    float     clutch_value;             // 0x5e0, SetClutch's
    int       unknown_5e8; // 0x111
    bool      unknown_5f0; // 0x115
    float     mass; // 0x116
    float     steer_max; // 0x11a
    float     steer_target;             // 0x624, SetSteer's
    float     steer; // 0x122
    float     unknown_634; // 0x126
    bool      unknown_638; // 0x12a
    float     cut_time;                 // 0xc24, SetCutTime's, in seconds: 0.028 from the constructor
    bool      engine_on; // 0x12f
    float     tank_fuel; // 0x130
    bool      wake_request; // 0x134
    float     velocity_angle; // 0x135
    int       detail_flags; // 0x139
    int       old_detail_flags; // 0x13d
    S_vector  force_sum;                // 0xcd0, ExternalForce's sum of the forces
    S_vector  torque_sum;               // 0xcdc, and of their moments
    float     odometer; // 0x159
    bool      unknown_1fa8; // 0x15d
    bool      unknown_1fa9; // 0x15e
    bool      special_dynamic_colls; // 0x15f
    int num_doors;                      // 0x160, the records of C_Vehicle::lamps (the name is a guess)
    int num_zones;                      // 0x164, of deform_zones, the deform zones
    int num_seats;                      // 0x168
    int num_wheels;                     // 0x16c
    bool dynamic_colls_off;             // 0x170, SetDynamicCollsOn's inverse
};

// A door's record, 12 bytes: the position's code (CodePos) finds the door nearest to it, which takes the two values
struct S_VEHICLE_STATE_DOOR
{
    uint code;
    uint flags;                         // S_LIGHT::flags
    float health;                       // S_LIGHT::health
};

// A deform zone's record, 0x12 bytes, then the vertices' deltas of the first level of detail and of the second
struct S_VEHICLE_STATE_ZONE
{
    uint code;                          // DecodeIndexDan's
    short flags;                        // the zone's
    float unknown_20;                   // the zone's unknown_20
    int num_lod0;
    int num_lod1;
};

// A vertex's displacement in 0.02 m units on each axis, in 6 bits each (z, y, x from the lowest), the vertex's index in
// the 14 above: a signed 6-bit value (the name is ours)
inline int VEHICLE_STATE_DELTA(uint v)
{
    char c = v & 0x3f;
    if (c & 0x20)
        c |= 0xc0;
    return c;
}

// A seat's record, 18 bytes
struct S_VEHICLE_STATE_SEAT
{
    float mass;
    int unknown_1c;                     // the seat's
    float door_angle;                   // its door's angle, target_angle and flags, where it has a door
    float door_target_angle;
    ushort door_flags;
};

// A wheel's record, 0x64 bytes: five vectors and ten values, each for the wheel member at the offset named
struct S_VEHICLE_STATE_WHEEL
{
    S_vector unknown_34;
    S_vector unknown_40;
    S_vector unknown_4c;
    S_vector unknown_58;
    S_vector unknown_7c;
    float unknown_94;
    float unknown_a0;
    float unknown_a4;
    int surface;
    int material;
    float unknown_108;
    float unknown_114;
    uint flags;
    float unknown_188;
    float unknown_18c;
};
#pragma pack(pop)

// The vehicles' shared part (PS2 C_Vehicle: C_Vehicle.cpp, C_Vehicle_effects.cpp, C_Vehicle_kernel.cpp and
// C_Vehicle_sounds.cpp), a base of C_car at 0x70 (the car offsets in the members' comments), 0x2040 bytes: the model's
// parts Init reads (the wheels, doors, seats, axles, lights, strips, body collisions and deform zones), the S_CARINIT
// InitCar takes, the physics' state, the callbacks C_car sets, and the tables InitSystem loads through C_car, which
// CloseSystem frees through this class, as PS2's. The members' layout comes from the constructor and the accesses
// to this in the four files: the placeholders are the offsets whose roles nothing written shows yet.
// VTABLE: GAME 0x624df0
class C_Vehicle
{
public:
    // BodyCollision's last hit (PS2 name). The first static the file defines: the original's .bss has them in the
    // reverse of the definition order, from here at the highest address, and its constructor (the vector's, empty) is
    // the file's first initializer
    static S_COL_RESP col_resp;
    // The scene the vehicles are in, which C_mission::Open sets (PS2 name)
    static I3D_scene *scene;
    // The name is ours. Open sets the scene through it: the inline call's cost, with the name copy's helper, gives the
    // budget that leaves Open's chunk destructors' calls out of line as the original's
    static void SetScene(I3D_scene *s)
    {
        scene = s;
    }
    // The vehicles' sounds' volume, the profile's for the cars relative to the sounds' (PC only, the name is ours): 1
    // until G_LoadSaveClass::Refresh sets it
    static float sound_volume;
    // The tyres, the "user" one first (PS2 name)
    static std::vector<S_TYRE> v_tyre;
    // The materials (PS2 name), and the index of each material's entry in it (PS2's is an int array)
    static std::vector<S_VEH_MATERIAL> v_materials;
    static uchar s_material_conv_tbl[0x100];
    // The particle emitters (PS2 name)
    static std::vector<S_VEH_PARTICLE> v_particle;
    // The sectors with projector lights and those with sounds (PS2 names), which C_game::Init fills
    static std::vector<I3D_sector *> v_light_sector;
    static std::vector<I3D_sector *> v_sound_sector;

    // Copies the tyres, each with its own copy of its surfaces
    static bool SetTyres(const std::vector<S_TYRE> *tyres);
    static void CloseTyres();
    static bool SetVehicleMaterials(const std::vector<S_VEH_MATERIAL> *materials);
    static void CloseVehicleMaterials();
    // Takes the emitters (PC only, the name is ours; PS2 adds one at a time through AddParticle)
    static bool SetParticles(const std::vector<S_VEH_PARTICLE> *particles);
    // Unlinks and releases the emitters
    static void CloseParticles();
    // Sets sound_volume (C_Vehicle_sounds.cpp; PC only, the name is ours)
    static void SetSoundVolume(float volume);
    // Opens a sound of the vehicle through the sound cache (PS2 name and parameters): the class's one virtual
    // function, as PS2's
    virtual LS3D_RESULT OpenSnd(I3D_sound *snd, const char *name, uint flags);
    // A sector for v_light_sector (PS2 name)
    static void AddSectorForProjectorLights(I3D_sector *sector);
    // A sector for v_sound_sector (PS2 name), the same way
    static void AddSectorForSounds(I3D_sector *sector);

    // Settles the vehicle at the game's start (PS2 name; PS2's on C_car takes three parameters)
    bool CalmVehicle(uint time);
    // A hit by a vehicle that stays on its rails: the place, the surface's normal and the vehicle's move (PS2 name;
    // C_railway::Collide's)
    void DoCollisionStatic(const S_vector &pos, const S_vector &normal, const S_vector &move);
    // The number of seats, as an int (the name is ours: the scripts' CAR_GETSEATCOUNT returns it,
    // G_LoadSaveClass::GarageGameDone's loop over the seats compares it signed, the scripts' CAR_SETDOOROPEN a door's
    // number)
    // FUNCTION: GAME 0x47b1f0
    int GetNumSeats() const
    {
        return seats.size();
    }
    // PS2 name and parameter, which G_LoadSaveClass::GarageGameInit calls with 0 for a car kept between missions
    void Deactivate(uint flags);
    // PC's takes the gravity's direction twice (PS2's has the time, the direction and a bool); true wheels
    // settled on the ground
    S_vector DoWheelsCollision(float time, const S_vector &gravity, bool settle);
    // Fills the tank up to fuel, at most its size (PS2 name); true
    bool SetFuel(float fuel);
    // Counts the locks up or down, the vehicle locked while there are any (PS2 name)
    void LockVehicle(bool lock);
    // A projector light's size, VLIGHT_PROJECTOR_* (PS2 name)
    void SetProjectorSize(uint projector, const S_vector &size);
    // Opens a door so far (PS2 name)
    void OpenDoor(int door, float open, bool unknown);
    // The seat's window (PS2 names)
    bool IsWindowOpen(int seat);
    void OpenWindow(int seat, bool open);
    // Turns the special dynamic collisions on or off (PS2 name)
    bool SetSpecialDynamicColls(bool on);
    // Adds the dynamic collisions or takes them away (PS2 name)
    void SetDynamicCollsOn(bool on, bool unknown);
    // The engine started or stopped (PS2 name)
    bool SetEngineOn(bool on, bool immediate);
    // The engine's sounds (PS2 names, C_Vehicle_sounds.cpp): EngineSnd starts or stops them, EngineSndNFS is the
    // variant for a start that fails (the flag at 0xc68 and no fuel)
    void EngineSnd(bool on);
    void EngineSndNFS();
    void SoundOff();
    // The sound of a tyre bursting, on the wheel (PS2 name)
    void TyreBreakSnd(int wheel);
    // PS2 names
    void EnableSounds(bool on);
    // The vehicle's projector lights and sounds added to the sectors of v_light_sector and v_sound_sector, and
    // taken from them (PS2 names), which InternMissionInit calls for the car it carries into the new mission
    void AddProjectorLightsToSectors();
    void DeleteProjectorLightsFromSectors();
    void AddSoundsToSectors();
    void DeleteSoundsFromSectors();
    // Whether the sounds are on (the name is ours, after EnableSounds): C_game::TickCarSoundManager tests them through
    // it, an inline call still to come after its push_back, whose nested insert the original calls out of line
    bool SoundsEnabled() const
    {
        return sounds_enabled;
    }
    bool SetSpeedLimit(float limit);
    bool SetSteeringLinearity(float linearity);
    // Whether the driver sits as in the Formula (FormuleStativ.i3d), the first seat's door NULL (the name is a
    // guess; PS2's C_human::Update has the same test inline)
    bool IsFormula()
    {
        uint n = seats.size();
        if (n && !seats[0].door)
            return true;
        return false;
    }
    // The engine's revolutions a minute, 0 while it is off (PS2 name)
    float GetRotations();
    // The mass (the name is ours): Call_Collision1 passes it to the other actor's Collision through a load on the FPU
    // The steering's limit (the name is ours), which C_driver::Zatoc reads
    float GetSteerMax() const
    {
        return steer_max;
    }
    float GetMass() const
    {
        return mass;
    }
    // PS2 names
    bool SetBrake(float brake);
    bool SetPower(float power, bool forward);
    // PS2 names (PS2's SetHandbrake takes two bools)
    bool SetGear(int gear);
    bool SetClutch(float clutch);
    bool SetSteer(float steer);
    bool SetHandbrake(bool on);
    // Which of the steering, the throttle, the brake and the clutch take the secondary binding's value (the
    // name is ours: C_player::AI_drive's stores go through the vehicle's pointer, as an inline method's do)
    void SetAnalogInputs(bool steer, bool power, bool brake, bool clutch)
    {
        analog_steer = steer;
        analog_power = power;
        analog_brake = brake;
        analog_clutch = clutch;
    }
    // The tachometer's values (the names are ours): C_player's AI and AI_drive pass the gearing to TachometrSetGear
    // from a stack slot and read the others through these, as inline functions' results: the highest revolutions a
    // minute are computed before GetRotations' call and kept across it
    bool GetAutoGearing() const
    {
        return auto_gearing;
    }
    float GetMaxRotations() const
    {
        return max_rotations * 60.0f;
    }
    float GetOdometer() const
    {
        return odometer;
    }
    float GetTankFuel() const
    {
        return tank_fuel;
    }
    // An impulse pushing the vehicle at pos (PS2 name; the parameters' names are ours)
    void ExternalImpuls(const S_vector &impuls, const S_vector &pos, uint flags, const S_vector &unknown);

    // A camera's position at a wheel, offset from it (PS2 name): the offset's x mirrored for the even wheels, which
    // are on the left
    S_vector GetWheelCamPos(int wheel, const S_vector &offset);
    // The driver's head (PS2 name), where the camera "C In" sits
    const S_vector &GetHeadPos();
    // While it is set, the car cameras' faktorStability falls (PS2 name)
    bool IsVehicleUnstable();
    // Whether VEHF_UNKNOWN_2000000 is set, as a bool (PS2 materializes it; the name is ours)
    bool IsUnknown2000000() const
    {
        return (vehicle_flags >> 25) & 1;
    }
    // One of the vehicle's two sizes (PS2 name)
    const S_vector &GetVehicleSize(bool b);
    // The pivot's position in the vehicle (PS2 name), the same way
    const S_vector &GetVehiclePivotPos(bool b);
    // The velocity, by value (the name is a guess): the camera copies it before each use, as for the actors' vectors
    S_vector GetVelocity() const
    {
        return velocity;
    }
    // The tank's size (the name is ours): C_mission::FrmActBuff_IsActiveActor passes it to SetFuel through the FPU, as
    // an inline function's float result, where the member read directly is pushed with integer moves
    float GetTankSize() const
    {
        return tank_size;
    }
    // SetDynamicCollsOn's second flag (the name is ours), which C_car::SetDynamicCollsOff passes on through it: where
    // C_sledovacka::Tick inlines SetDynamicCollsOff, the value is a variable of its own, spilled to a stack slot and
    // pushed from there (mov [esp + n], cl; mov edx, [esp + n]; push edx), as in the original; the member read in the
    // call pushes the register. It also spends the inline budget Tick runs out of.
    bool GetUnknown1fac() const
    {
        return unknown_1fac;
    }

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours). The setters
    // wake the vehicle up through wake_up.
    // The lights' blink times (the name is ours; C_driver::Reset's, with randoms)
    void SetBlinkTimes(float on, float off)
    {
        blink_off_time = off;
        blink_on_time = on;
    }
    // The two limits C_driver::FillStartValues reads (the names are ours, by offset)
    float GetUnknown144() const
    {
        return unknown_144;
    }
    float GetUnknown148() const
    {
        return unknown_148;
    }
    // FUNCTION: GAME 0x47b0e0
    bool GetSpecialDynamicColls() const
    {
        return special_dynamic_colls;
    }
    // FUNCTION: GAME 0x47b0f0
    float GetSpeed() const
    {
        return speed;
    }
    // FUNCTION: GAME 0x47b100
    void SetVelocity(const S_vector &v)
    {
        velocity = v;
        speed = velocity.Magnitude();
        if (wake_up)
            wake_up(callback_context);
    }
    // FUNCTION: GAME 0x47b1b0
    void SetAngularVelocity(const S_vector &v)
    {
        angular_velocity = v;
        if (wake_up)
            wake_up(callback_context);
    }
    // Without a wake-up
    // FUNCTION: GAME 0x47b220
    void SetIndicatorAuto(bool on)
    {
        if (on)
            lights |= VLIGHT_INDICATOR_AUTO;
        else
            lights &= ~VLIGHT_INDICATOR_AUTO;
    }
    // The lights' bits C_human::Intern_UseCar sets and clears for the player getting into a car (the names are ours, by
    // value, as the bits'); no copies of them are left. 0x10 and 0x20 only while VLIGHT_LIGHT is off, waking the
    // vehicle up.
    void SetLightUnknown800(bool on)
    {
        if (on)
            lights |= VLIGHT_UNKNOWN_800;
        else
            lights &= ~VLIGHT_UNKNOWN_800;
    }
    void SetLightUnknown8000(bool on)
    {
        if (on)
            lights |= VLIGHT_UNKNOWN_8000;
        else
            lights &= ~VLIGHT_UNKNOWN_8000;
    }
    void SetLightUnknown10(bool on)
    {
        if (lights & VLIGHT_LIGHT)
            return;
        if (on)
            lights |= VLIGHT_UNKNOWN_10;
        else
            lights &= ~VLIGHT_UNKNOWN_10;
        if (wake_up)
            wake_up(callback_context);
    }
    void SetLightUnknown20(bool on)
    {
        if (lights & VLIGHT_LIGHT)
            return;
        if (on)
            lights |= VLIGHT_UNKNOWN_20;
        else
            lights &= ~VLIGHT_UNKNOWN_20;
        if (wake_up)
            wake_up(callback_context);
    }
    // The bits 0x100 and 0x1000, the way 0x10 and 0x20 are bound to VLIGHT_LIGHT, bound to VLIGHT_UNKNOWN_800 and
    // VLIGHT_UNKNOWN_8000 (the names are ours, by value): C_car::CarExplosion's
    void SetLightUnknown100(bool on)
    {
        if (lights & VLIGHT_UNKNOWN_800)
            return;
        if (on)
            lights |= VLIGHT_UNKNOWN_100;
        else
            lights &= ~VLIGHT_UNKNOWN_100;
        if (wake_up)
            wake_up(callback_context);
    }
    void SetLightUnknown1000(bool on)
    {
        if (lights & VLIGHT_UNKNOWN_8000)
            return;
        if (on)
            lights |= VLIGHT_UNKNOWN_1000;
        else
            lights &= ~VLIGHT_UNKNOWN_1000;
        if (wake_up)
            wake_up(callback_context);
    }
    // FUNCTION: GAME 0x47b250
    void SetLight(bool on)
    {
        if (on)
            lights |= VLIGHT_LIGHT;
        else
            lights &= ~VLIGHT_LIGHT;
        if (wake_up)
            wake_up(callback_context);
    }
    // The member at 0xc68, waking the vehicle up (the name is ours): the chases' SaveGameLoad sets -1
    void SetDetailFlags(int value)
    {
        detail_flags = value;
        if (wake_up)
            wake_up(callback_context);
    }
    // The indicators wake the vehicle up only when they go on
    // FUNCTION: GAME 0x47b280
    void SetIndicatorL(bool on)
    {
        if (lights & VLIGHT_INDICATOR_AUTO)
            return;
        if (on)
        {
            lights |= VLIGHT_INDICATOR_L;
            if (wake_up)
                wake_up(callback_context);
        }
        else
            lights &= ~VLIGHT_INDICATOR_L;
    }
    // FUNCTION: GAME 0x47b2c0
    void SetIndicatorR(bool on)
    {
        if (lights & VLIGHT_INDICATOR_AUTO)
            return;
        if (on)
        {
            lights |= VLIGHT_INDICATOR_R;
            if (wake_up)
                wake_up(callback_context);
        }
        else
            lights &= ~VLIGHT_INDICATOR_R;
    }
    // FUNCTION: GAME 0x47b300
    void SetMainLights(bool on)
    {
        if (on)
            lights |= VLIGHT_MAIN;
        else
            lights &= ~VLIGHT_MAIN;
        if (wake_up)
            wake_up(callback_context);
    }
    // Two statements, as PS2's: VC6 merges them into a masked xor that reads lights twice, as the original's copy does
    // (one expression reads it once)
    // FUNCTION: GAME 0x47b340
    void SetProjectors(uint projectors)
    {
        lights &= ~VLIGHT_PROJECTORS;
        lights |= projectors & VLIGHT_PROJECTORS;
        if (wake_up)
            wake_up(callback_context);
    }
    // FUNCTION: GAME 0x47b380
    uint GetProjectors() const
    {
        return lights & VLIGHT_PROJECTORS;
    }
    // FUNCTION: GAME 0x47b390
    int GetNumWheels() const
    {
        return num_wheels;
    }

    // The wheels' forward forces added up (PS2 name; InitCar's sum, which PS2's sums on each call)
    float GetForwardForceMax() const
    {
        return forward_force_max;
    }

    // The accessors whose copies are among C_sledovacka.cpp's (the names are ours)
    // FUNCTION: GAME 0x4a9bf0
    bool GetEngineOn() const
    {
        return engine_on;
    }
    // FUNCTION: GAME 0x4a9c00
    void SetAutoGearing(bool b)
    {
        auto_gearing = b;
    }
    // FUNCTION: GAME 0x4a9c10
    void SetHorn(bool b)
    {
        horn = b;
    }
    // FUNCTION: GAME 0x4a9c20
    bool GetSiren() const
    {
        return siren;
    }
    // FUNCTION: GAME 0x4a9c30
    const S_vector &GetVelocityRef() const
    {
        return velocity;
    }
    // FUNCTION: GAME 0x4a9c40
    bool IsUnknown540() const
    {
        if (unknown_540 != 0.0f || unknown_544 != 0.0f)
            return true;
        return false;
    }
    // FUNCTION: GAME 0x4a9c70
    const S_vector &GetUnknownC48() const
    {
        return unknown_c48;
    }
    // FUNCTION: GAME 0x4a9c80
    const S_vector &GetUp() const
    {
        return up;
    }
    // FUNCTION: GAME 0x4a9c90
    S_wheel *GetWheel(int i) const
    {
        return wheels[i];
    }

    // The vehicle's whole life, in the original's order (PS2 names but where said; the parameters' names are guesses
    // where PS2 shows only types)
    C_Vehicle();
    // Frees what Init made, PS2's CloseVehicle inlined
    ~C_Vehicle();
    // Reads the model's frames (PS2 name)
    bool Init(I3D_frame *frm);
    // The rest of PS2's Init (PC only, the name is ours): the strips, the steering wheel, the motor's smoke, the deform
    // zones, the lights and InitCar's result
    bool InitRest();
    void InitAxis();
    // PS2's InitSpecialLightProjectors inlined
    void InitLights();
    I3D_projector *CreateLightProjector(I3D_frame *frm, I3D_light **light);
    I3D_projector *CreateSpecialLightProjector(I3D_frame *frm, I3D_light **light);
    void Reset1();
    // The vehicle placed again, at the speed given (the engine on unless it is 0), repaired where repair is set
    void Reset(float speed, bool repair);
    void GameInit();
    void GameDone();
    bool InitCar(S_CARINIT *init, uint flags);
    bool GetInit(S_CARINIT *init);
    bool SetCutTime(int time);
    void ExternalForce(const S_vector &force, const S_vector &pos, uint flags, const S_vector &unknown);
    void DoCollision(const void *other, float unknown, const S_vector &pos, const S_vector &normal,
                     const S_vector &move,
                     float unknown2);
    void GetRVelMassJ(const S_vector &pos, const S_vector &dir, S_vector *rvel, S_vector *unknown, float *mass,
                      S_vector *unknown2);
    bool _GetMaxMomentByRot(float rot, float *moment, int gear, bool unknown);
    // PS2's ComputeMass inlined
    void SetSeatMass(int seat, float mass);
    void ComputeMass(int num_seats, int num_ballast);
    uint CodePos(int bits, const S_vector &pos);
    S_vector DecodePos(int bits, uint code);
    uint CodeIndexDan(int index);
    int DecodeIndexDan(uint code);
    // PC only, C_car's recordings (the names are placeholders): a deform zone's position packed by CodePos, and the
    // zone nearest to a packed position, -1 for none
    uint unknown_4ccd20(int bits, int index);
    int unknown_4ccf20(int bits, uint code, ushort id, bool flag);
    void SetMaxDoorAngle(int door, float angle);
    float SetSpeedDoorOpen(int door, float speed);
    void UpdateImportantVariables();
    void ClearBodyCollAddTrack(std::vector<S_COLBODY_HEAD> *heads);
    uint GetVehicleStateSize();
    bool SaveVehicleState(void *buf);
    bool LoadVehicleState(void *buf);
    // PS2's member, a recursive helper of Init here: whether a head's name marks it (the frames unlinked)
    static bool PrepareBodyColls(std::vector<S_COLBODY_HEAD> *heads, const S_matrix *to_local, I3D_model *model,
                                 int name_len, bool in_body);
    void SetCallbackACI(VEH_CALLBACK_ACI cb);
    void SetCallbackCC(VEH_CALLBACK_CC cb);
    void SetCallbackCC1(VEH_CALLBACK_CC1 cb);
    void SetCallbackAF(VEH_CALLBACK_AF cb);
    void SetCallbackWC(VEH_CALLBACK_WC cb);
    void SetCallbackPD(VEH_CALLBACK_PD cb);
    void SetCallbackPDW(VEH_CALLBACK_PDW cb);
    void SetCallbackBG(VEH_CALLBACK_BG cb);
    void SetCallbackWU(VEH_CALLBACK_WU cb);
    void SetCallbackCFB(VEH_CALLBACK_CFB cb);
    void SetCallbackCFW(VEH_CALLBACK_CFW cb);
    void SetCallbackDVP(VEH_CALLBACK_DVP cb);
    void SetCallbackVR(VEH_CALLBACK_VR cb);

    // The next files' functions (PS2 names but where said), in their order: the effects'
    // (C_Vehicle_effects.cpp), the kernel's and the sounds'
    void Slaif(int wheel);
    void SlaifEnd(int wheel);
    bool PrepareDeformZone();
    bool InitDeformGlassTexture(const char *a, const char *b);
    void InitDeform(bool init);
    void InitDamage();
    void Deform(const S_vector &pos, const S_vector &dir, float f1, float f2, uint flags, const S_vector *p);
    bool SwitchSpecialProjectorTexture(I3D_frame *frm, ushort texture);
    // A glass deform zone broken by a hit from dir (PS2 name)
    void DeformGlass(int zone, const S_vector &dir);
    void DamageVehicle(float damage);
    void UpdateAxis();
    void DoDoors(float time);
    void DoWindows(float time);
    void DoLights(float time);
    void UpdateStrips(float time);
    // PS2's takes no parameter
    bool UpdateMotorParticles(uint time);
    void UpdateSteeringWheels(float time);
    void UpdateRotationWheels(float time);
    // PS2's take no parameter
    void UpdateWheelParticles(uint time);
    void UpdateExhaustParticles(uint time);
    bool UpdateBodyParticles(uint time, const S_vector *pos, int material);
    // The vehicle's physics step and the update after it (C_Vehicle_kernel.cpp)
    void Tick(uint time);
    int Update(uint time);
    float MotorForce(float a, float b);
    float ComputeMoment(float rpm, float throttle);
    // PS2's takes three floats
    void MotorRot(float a, float b);
    bool Engine(float dt, float a, float b);
    bool Move(float a, float b, float c, float d, float e, float f);
    bool BodyCollision(std::vector<S_COLBODY_HEAD> *heads, S_vector &level_push, S_vector &actor_push,
                       float &max_force, S_vector &max_dir, S_vector &box_pos, uint time);
    // The sounds (C_Vehicle_sounds.cpp)
    bool InitSounds(S_CARINIT *init);
    void EngineFreq(float time);
    void EnvironmentalSnd();
    void CrashTyreSnd(bool on);
    void SkidSnd(float time);
    void GearSnd();
    void HandBrake();
    void HornSnd(bool on);
    void SirenSnd(bool on);
    void CrashSnd(float force, bool muted);
    // PS2's takes a float
    void WheelSnd();
    void DoorSnd(int door, bool open);
    // PS2's takes a bool
    void MotorSoundOff();
    void SoundInit(char *name, I3D_sound **snd, uint flags, float a, float b, float c, float d, bool loop,
                   bool at_smoke);
    void ReleaseSounds();

    // Our names are guesses after the members' uses. The vtable is at 0x0 (car 0x70).
    uint unknown_4;                     // 0x4, the vtable at 0x0 (car 0x70)
    S_vector unknown_8;                 // 0x8, the model's world position, GameInit's copy of model_pos
    // 0x14, 30000 from a repairing Reset (the vehicle's health most likely)
    ushort unknown_14;
    float unknown_18;                   // 0x18
    float strip_u_l;                    // 0x1c, the left strips' texture offset (UpdateStrips)
    float strip_u_r;                    // 0x20, the right strips'
    float unknown_24;                   // 0x24
    bool unknown_28;                    // 0x28
    float unknown_2c;                   // 0x2c
    S_vector unknown_30;                // 0x30
    bool unknown_3c;                    // 0x3c
    float unknown_40;                   // 0x40
    float unknown_44;                   // 0x44
    bool unknown_48;                    // 0x48
    S_vector unknown_4c;                // 0x4c
    S_vector unknown_58;                // 0x58
    // 0x64 to 0x98, Engine's and Move's (Engine stores both shorts and passes the vectors' addresses on)
    ushort unknown_64;                  // 0x64
    ushort unknown_66;                  // 0x66
    S_vector unknown_68;                // 0x68
    S_vector unknown_74;                // 0x74
    S_vector unknown_80;                // 0x80
    S_vector unknown_8c;                // 0x8c
    bool unknown_98;                       // 0x98
    bool unknown_99;                       // 0x99
    // 0x9c and 0xa0, the masks of DoWheelsCollision's lines down, the collision tests' flags and flags2 (the moving
    // objects with a bit of the first left out, DYNCOLLF_*, the level's volumes with one of the second); 0xa4 and
    // 0xa8, BodyCollision's, for its boxes and spheres. The constructor sets them; C_car sets both flags2 to
    // COLF2_UNKNOWN_80000 for a car the player doesn't drive, to 0 for the player's (the names are ours).
    int wheel_coll_flags;
    int wheel_coll_flags2;
    int body_coll_flags;
    int body_coll_flags2;
    I3D_frame *unknown_ac;                // 0xac, the model frame's parent, the sector it is in
    float unknown_b0;                     // 0xb0
    uint unknown_b4;                      // 0xb4
    // 0xb8, 0 and 2 normal, 1 the mode where SetPower takes -1 to 1 and SetBrake and reverse refuse (the name is a
    // guess)
    int control_mode;
    bool unknown_bc;                    // 0xbc (car 0x12c), C_sledovacka::RemoveCar clears it
    int lock_count;                     // 0xc0 (PS2 0x51c), LockVehicle's count
    float unknown_c4;                     // 0xc4
    float unknown_c8;                     // 0xc8
    float unknown_cc;                     // 0xcc
    float unknown_d0;                     // 0xd0
    float unknown_d4;                     // 0xd4
    std::vector<S_STRIP> strips_l;      // 0xd8, the STRIPL* frames (InitRest)
    std::vector<S_STRIP> strips_r;      // 0xe8, the STRIPR* frames
    int unknown_f8;                       // 0xf8
    std::vector<S_LIGHT> lamps;         // 0xfc, the LIGHT* frames (InitLights; the name is ours, lights being the bits)
    std::vector<S_LPROJECTOR> light_projectors; // 0x10c, the special projectors (CreateSpecialLightProjector)
    uint lights;                        // 0x11c (car 0x18c, PS2 0x578), VLIGHT_*
    int old_lights;                      // 0x120
    float blink_on_time;                    // 0x124
    float blink_off_time;                    // 0x128
    float blink_timer;                    // 0x12c
    float indicator_steer_min;                    // 0x130
    float flash_period;                    // 0x134
    float flash_timer;                    // 0x138
    bool unknown_13c;                      // 0x13c
    bool unknown_13d;                      // 0x13d
    int unknown_140;                      // 0x140
    float unknown_144;                    // 0x144
    float unknown_148;                    // 0x148
    float forward_force_max;            // 0x14c, InitCar's sum of the wheels' forward forces (PS2's GetForwardForceMax)
    int unknown_150;                      // 0x150
    bool unknown_154;                      // 0x154
    // GetVehicleSize's and GetVehiclePivotPos', each the false one first (PS2 0xc0 to 0xf0)
    S_vector vehicle_size;              // 0x158 (car 0x1c8)
    S_vector vehicle_size_2;            // 0x164 (car 0x1d4)
    S_vector pivot_pos;                 // 0x170 (car 0x1e0)
    S_vector pivot_pos_2;               // 0x17c (car 0x1ec)
    float unknown_188;                    // 0x188
    float unknown_18c;                    // 0x18c
    float unknown_190;                    // 0x190
    float unknown_194;                    // 0x194
    float steering_linearity;                    // 0x198
    float unknown_19c;                    // 0x19c
    int unknown_1a0;                      // 0x1a0
    uint vehicle_flags;                 // 0x1a4 (car 0x214, PS2 0x5c8), VEHF_*
    uint unknown_1a8;                     // 0x1a8
    float unknown_1ac;                    // 0x1ac
    float unknown_1b0;                    // 0x1b0
    float unknown_1b4;                    // 0x1b4
    float unknown_1b8;                    // 0x1b8
    float unknown_1bc;                    // 0x1bc
    float unknown_1c0;                    // 0x1c0
    float unknown_1c4;                    // 0x1c4
    float unknown_1c8;                    // 0x1c8
    float unknown_1cc;                    // 0x1cc
    float unknown_1d0;                    // 0x1d0
    int unknown_1d4;                      // 0x1d4, the particle table's entry of the engine's smoke
    int unknown_1d8;                      // 0x1d8
    int unknown_1dc;                      // 0x1dc
    // 0x1e0, the SMOKE_MOTOR dummy's place in body_frame's space, zero without one (InitRest)
    S_vector smoke_pos;
    float unknown_1ec;                    // 0x1ec
    float unknown_1f0;                    // 0x1f0
    float unknown_1f4;                    // 0x1f4
    float unknown_1f8;                    // 0x1f8
    float unknown_1fc;                    // 0x1fc
    int unknown_200;                      // 0x200
    std::vector<S_DEFORM_ZONE> deform_zones_orig;              // 0x204, the deform zones as they were
    std::vector<S_DEFORM_ZONE> deform_zones;              // 0x214, the deform zones (CbEnumDeform's)
    int unknown_224;                      // 0x224
    bool unknown_228;                      // 0x228
    bool unknown_229;                      // 0x229
    // 0x22c (car 0x29c, PS2's car 0x480), the vehicle's own moving collision, which C_human's car tests leave out
    // (the name is ours)
    tDynamicCollObject dyn_coll;
    tDynamicCollObject unknown_274;     // 0x274, another one
    int num_slaifs;                     // 0x2bc, the skid marks' pairs per wheel, 50 from the constructor (GameInit)
    bool has_driver;                    // 0x2c0 (car 0x330), C_car::SetDriver's (the name is ours, after it)
    S_vector unknown_2c4;                    // 0x2c4, InitCar's
    float unknown_2d0;                    // 0x2d0
    S_vector head_pos;                  // 0x2d4 (car 0x344), the driver's head (GetHeadPos)
    bool unknown_2e0;                      // 0x2e0
    // 0x2e4 to 0x318, the callbacks C_car::Init sets through the SetCallback* functions (PS2's, the setters in PS2's
    // order; the names are ours, after them), each given callback_context first. PS2's LP and CP aren't on the PC.
    VEH_CALLBACK_CC callback_CC;          // 0x2e4
    VEH_CALLBACK_CC1 callback_CC1;        // 0x2e8
    VEH_CALLBACK_ACI callback_ACI;        // 0x2ec
    VEH_CALLBACK_AF callback_AF;          // 0x2f0
    VEH_CALLBACK_WC callback_WC;          // 0x2f4
    VEH_CALLBACK_PD callback_PD;          // 0x2f8
    VEH_CALLBACK_PDW callback_PDW;        // 0x2fc
    VEH_CALLBACK_BG callback_BG;          // 0x300
    VEH_CALLBACK_SEAT unknown_304;                    // 0x304, Init sets it
    // 0x308 (car 0x378), what wakes the vehicle up (PS2's SetCallbackWU, C_car::Wake_Up)
    void (*wake_up)(const void *context);
    VEH_CALLBACK_CFB callback_CFB;        // 0x30c
    VEH_CALLBACK_CFW callback_CFW;        // 0x310
    VEH_CALLBACK_DVP callback_DVP;        // 0x314
    VEH_CALLBACK_VR callback_VR;          // 0x318
    VEH_CALLBACK_DYNCOLL unknown_31c;                  // 0x31c, Init sets it
    S_vector model_pos;                 // 0x320, the model frame's position (InitRest, GameInit; the save state's)
    std::vector<S_AXLE> middle_axles;   // 0x32c, the AXIS0* axles (InitAxis)
    std::vector<S_AXLE> side_axles;     // 0x33c, the AXISL* and AXISR* axles
    I3D_frame *model_frame;             // 0x34c (car 0x3bc), the frame whose world matrix model_matrix is
    float unknown_350;                    // 0x350
    float unknown_354;                    // 0x354
    S_vector velocity_dir;              // 0x358, velocity normalized (the impulses, the collisions, the resets)
    S_vector unknown_364;                    // 0x364
    S_vector unknown_370;                    // 0x370
    S_vector steering_wheel_dir;        // 0x37c, the SWHEEL frame's direction (InitRest)
    float unknown_388;                    // 0x388
    float unknown_38c;                    // 0x38c
    float unknown_390;                    // 0x390
    bool unknown_394;                      // 0x394
    // 0x398 (car 0x408), the position most likely (the name is a guess): the point the car cameras look at, which the
    // chases measure their distances from, C_car::GetAIPos' stub's
    S_vector world_pos;
    float power_forward;                // 0x3a4, SetPower's throttle forward
    float power_reverse;                // 0x3a8, backward
    float unknown_3ac;                    // 0x3ac
    float unknown_3b0;                    // 0x3b0
    float unknown_3b4;                    // 0x3b4
    float unknown_3b8;                    // 0x3b8
    float unknown_3bc;                    // 0x3bc
    float unknown_3c0;                    // 0x3c0
    float unknown_3c4;                    // 0x3c4
    float unknown_3c8;                    // 0x3c8
    float unknown_3cc;                    // 0x3cc
    float unknown_3d0;                    // 0x3d0
    float unknown_3d4;                    // 0x3d4
    float unknown_3d8;                    // 0x3d8
    float unknown_3dc;                    // 0x3dc
    S_vector unknown_3e0;                 // 0x3e0
    S_vector unknown_3ec;                 // 0x3ec
    S_vector center_of_mass;               // 0x3f8, a copy of empty_center_of_mass
    S_vector empty_center_of_mass;      // 0x404, the empty vehicle's (InitCar)
    S_vector weight_force;              // 0x410, (0, -mass * gravity, 0) (InitCar)
    float unknown_41c;                    // 0x41c
    // 0x420 (car 0x490), most likely the angular velocity (the name is a guess): the scripts' CAR_SETSPECCOLL zeroes it
    // with the velocity
    S_vector angular_velocity;
    float unknown_42c;                    // 0x42c
    // 0x430 and 0x431 (car 0x4a0 and 0x4a1, PS2 0x221c and 0x221d), PS2's C_Vehicle::Update passes them to HornSnd and
    // SirenSnd (the names are ours): the chases sound the horn, unless the siren is on
    bool horn;
    bool siren;
    // 0x432 (car 0x4a2), the sounds are on: EnableSounds sets it (turning them off first where it clears a set one),
    // C_game::TickCarSoundManager tests it (the name is ours, after EnableSounds)
    bool sounds_enabled;
    float unknown_434;                    // 0x434
    S_vector inv_inertia;                    // 0x438
    S_vector empty_inv_inertia;         // 0x444, the empty vehicle's (InitCar, the init's 0x5c8 to 0x5d0 inverted)
    std::vector<S_EXHAUST> exhausts;    // 0x450, the EXHAUST* frames (Init)
    int unknown_460;                      // 0x460
    int unknown_464;                      // 0x464
    float max_speed;                    // 0x468, the init's 0x604, km/h to m/s (InitCar)
    float unknown_46c;                    // 0x46c
    float unknown_470;                    // 0x470
    float unknown_474;                    // 0x474
    float unknown_478;                    // 0x478
    float unknown_47c;                    // 0x47c
    float unknown_480;                    // 0x480
    float unknown_484;                    // 0x484
    float unknown_488;                    // 0x488
    float unknown_48c;                    // 0x48c
    // 0x490 (car 0x500, PS2 0x229f), what C_human::Update copies from the camera's unknown_22 for the player's car
    bool inside_view;
    bool inside_sounds;                      // 0x491
    float unknown_494;                    // 0x494
    float unknown_498;                    // 0x498
    float gravity;                      // 0x49c, the init's 0x114 (InitCar)
    float unknown_4a0;                    // 0x4a0
    // 0x4a4 (car 0x514, PS2's car 0x7bc), SetSpeedLimit's: below 800 the HUD's INDF_SPEED_LIMITER light is on
    // (C_human::SaveGameLoad after getting into the car; the name is ours)
    float speed_limit;
    // 0x4a8 to 0x4ab (car 0x518, PS2 0x2221), the steering's, the throttle's, the brake's and the clutch's value
    // from the secondary binding, a joystick's axis most likely: C_player::AI_drive sets them, SetSteer and
    // SetClutch read theirs (the names are guesses)
    bool analog_steer;
    bool analog_power;
    bool analog_brake;
    bool analog_clutch;
    std::vector<S_COLBODY_HEAD> body_colls; // 0x4ac, the BODYCOL* frames (Init, CbEnumBodyColl)
    // 0x4bc, a copy of the model frame's name, which the parts' names start with (Init)
    char *frame_name;
    int num_axles;                      // 0x4c0, num_wheels / 2: wheel j is axle j / 2's
    int num_wheels;                     // 0x4c4 (car 0x534)
    float time_step;                    // 0x4c8
    // 0x4cc (car 0x53c, PS2 0x2225), the gearing, automatic most likely while it is set (the name is a guess): the
    // HUD's TachometrSetGear shows it (PS2's C_player::AI_drive passes it), CTRL_GEARING toggles it, PS2's AI drivers
    // and chases set it, and PS2's SetPower takes reverse throttle as the brake with it
    bool auto_gearing;
    float unknown_4d0;                    // 0x4d0
    uchar unknown_4d4[0x4];                    // 0x4d4
    float unknown_4d8[10];                // 0x4d8, indexed [i - 2]
    float unknown_500;                    // 0x500
    float unknown_504;                    // 0x504
    float unknown_508[10];                // 0x508, indexed [i - 2]
    float unknown_530;                    // 0x530
    uchar unknown_534[0x4];                    // 0x534
    float unknown_538;                    // 0x538
    float unknown_53c;                    // 0x53c
    float unknown_540;                  // 0x540 (car 0x5b0)
    float unknown_544;                  // 0x544 (car 0x5b4)
    // 0x548 (car 0x5b8, PS2 0x80c), the engine's revolutions a second most likely (the name is a guess): GetRotations
    // gives 60 times it while the engine runs
    float rotations;
    float unknown_54c;                    // 0x54c
    bool unknown_550;                      // 0x550
    float unknown_554;                    // 0x554
    float unknown_558;                    // 0x558
    int gear;                           // 0x55c (car 0x5cc, PS2's car 0x89c), TachometrSetGear's (the name is ours)
    int wanted_gear;                      // 0x560
    float unknown_564;                    // 0x564
    int num_gears;                      // 0x568, the highest gear, SetGear's limit (InitCar)
    float reverse_gear_ratio;           // 0x56c, the init's 0x50 (InitCar)
    // 0x570 (car 0x5e0), the gears' ratios, indexed by gear, the first a copy of the second (SetGear divides the new
    // gear's by the current one's; InitCar fills them)
    float gear_ratios[11];
    float speed;                        // 0x59c (car 0x60c), in m/s: velocity's magnitude (SetVelocity)
    float unknown_5a0;                    // 0x5a0
    float unknown_5a4;                    // 0x5a4
    float unknown_5a8;                    // 0x5a8
    float unknown_5ac;                    // 0x5ac
    float unknown_5b0;                    // 0x5b0
    float unknown_5b4;                    // 0x5b4
    float brake_value;                    // 0x5b8
    float unknown_5bc;                    // 0x5bc
    float unknown_5c0;                    // 0x5c0
    float unknown_5c4;                    // 0x5c4
    float unknown_5c8;                    // 0x5c8
    float unknown_5cc;                    // 0x5cc
    float unknown_5d0;                    // 0x5d0
    float unknown_5d4;                    // 0x5d4
    float unknown_5d8;                    // 0x5d8
    float unknown_5dc;                    // 0x5dc
    float clutch_value;                    // 0x5e0
    float unknown_5e4;                    // 0x5e4
    int unknown_5e8;                      // 0x5e8
    // 0x5ec (car 0x65c), the engine's lowest revolutions a second (the name is a guess): the init's in rpm over
    // 60; the gears' shift points and C_car_ex's shaking run from it up to max_rotations
    float min_rotations;
    bool unknown_5f0;                      // 0x5f0
    // 0x5f4 (car 0x664), the mass most likely (the name is a guess): C_game::ScratchAdd divides a hit's force by it
    // where it is above 1
    float mass;
    float empty_mass;                   // 0x5f8, the init's mass in kg, which mass starts from (InitCar)
    float unknown_5fc;                    // 0x5fc
    float unknown_600;                    // 0x600
    float unknown_604;                    // 0x604
    float unknown_608;                    // 0x608
    float unknown_60c;                    // 0x60c
    // 0x610 (car 0x680) and 0x628 (car 0x698), the steering's limit and angle most likely (the names are guesses):
    // C_game::TickDriverMan turns the driver's steering wheel by their ratio
    float steer_max;
    float unknown_614;                    // 0x614
    float unknown_618;                    // 0x618
    float unknown_61c;                    // 0x61c
    float unknown_620;                    // 0x620
    float steer_target;                    // 0x624
    float steer;                        // 0x628
    float unknown_62c;                    // 0x62c
    uchar unknown_630[0x4];                    // 0x630
    float unknown_634;                    // 0x634
    bool unknown_638;                      // 0x638
    float unknown_63c;                    // 0x63c
    float unknown_640;                    // 0x640
    float unknown_644;                    // 0x644
    float unknown_648;                    // 0x648
    I3D_sound *engine_switch_snd_a[2];            // 0x64c
    I3D_sound *engine_nfs_snd_a;               // 0x654
    I3D_sound *engine_snd_1_a[5];            // 0x658
    I3D_sound *engine_snd_2_a[5];            // 0x66c
    I3D_sound *engine_snd_reverse_a[5];            // 0x680
    I3D_sound *idle_snd_a;               // 0x694
    I3D_sound *environment_snd_a;               // 0x698
    I3D_sound *horn_snd_a;               // 0x69c
    I3D_sound *siren_snd_a;               // 0x6a0
    I3D_sound *handbrake_snd_a;               // 0x6a4
    I3D_sound *gear_snd_a[2];            // 0x6a8
    I3D_sound *skid_snd_a;               // 0x6b0
    I3D_sound *unknown_6b4;               // 0x6b4
    I3D_sound *wheel_snd_a;               // 0x6b8
    I3D_sound *tyre_break_snd_a;               // 0x6bc
    I3D_sound *crash_snd_1_a[4];            // 0x6c0
    I3D_sound *crash_snd_2_a[4];            // 0x6d0
    I3D_sound *door_open_snd_a;               // 0x6e0
    I3D_sound *door_close_snd_a;               // 0x6e4
    I3D_sound *puncture_snd_a;               // 0x6e8
    S_CAR_SND_CURVES_F curves_a[2];     // 0x6ec
    S_CAR_SND_CURVES curves_a2;         // 0x83c
    float unknown_8dc;                    // 0x8dc
    float unknown_8e0;                    // 0x8e0
    float unknown_8e4;                    // 0x8e4
    float unknown_8e8;                    // 0x8e8
    float unknown_8ec;                    // 0x8ec
    float unknown_8f0;                    // 0x8f0
    float unknown_8f4;                    // 0x8f4
    float unknown_8f8;                    // 0x8f8
    float unknown_8fc;                    // 0x8fc
    float unknown_900;                    // 0x900
    float unknown_904;                    // 0x904
    float unknown_908;                    // 0x908
    float unknown_90c;                    // 0x90c
    float unknown_910;                    // 0x910
    float unknown_914;                    // 0x914
    float unknown_918[4];                 // 0x918
    uchar unknown_928[4];
    I3D_sound *engine_switch_snd_b[2];            // 0x92c
    I3D_sound *engine_nfs_snd_b;               // 0x934
    I3D_sound *unknown_938;               // 0x938
    I3D_sound *engine_snd_1_b[5];            // 0x93c
    I3D_sound *engine_snd_2_b[5];            // 0x950
    I3D_sound *engine_snd_reverse_b[5];            // 0x964
    I3D_sound *idle_snd_b;               // 0x978
    I3D_sound *environment_snd_b;               // 0x97c
    I3D_sound *horn_snd_b;               // 0x980
    I3D_sound *siren_snd_b;               // 0x984
    I3D_sound *handbrake_snd_b;               // 0x988
    I3D_sound *gear_snd_b[2];            // 0x98c
    I3D_sound *skid_snd_b;               // 0x994
    I3D_sound *unknown_998;               // 0x998
    I3D_sound *wheel_snd_b;               // 0x99c
    I3D_sound *tyre_break_snd_b;               // 0x9a0
    I3D_sound *crash_snd_1_b[4];            // 0x9a4
    I3D_sound *crash_snd_2_b[4];            // 0x9b4
    I3D_sound *door_open_snd_b;               // 0x9c4
    I3D_sound *door_close_snd_b;               // 0x9c8
    I3D_sound *puncture_snd_b;               // 0x9cc
    float unknown_9d0;                    // 0x9d0
    float unknown_9d4;                    // 0x9d4
    float unknown_9d8;                    // 0x9d8
    float unknown_9dc;                    // 0x9dc
    S_CAR_SND_CURVES_F curves_b[2];     // 0x9e0
    S_CAR_SND_CURVES curves_b2;         // 0xb30
    float unknown_bd0;                    // 0xbd0
    float unknown_bd4;                    // 0xbd4
    float unknown_bd8;                    // 0xbd8
    float unknown_bdc;                    // 0xbdc
    float unknown_be0;                    // 0xbe0
    float unknown_be4;                    // 0xbe4
    float unknown_be8;                    // 0xbe8
    float unknown_bec;                    // 0xbec
    float unknown_bf0;                    // 0xbf0
    float unknown_bf4;                    // 0xbf4
    float unknown_bf8;                    // 0xbf8
    float unknown_bfc;                    // 0xbfc
    float unknown_c00;                    // 0xc00
    float unknown_c04;                    // 0xc04
    float unknown_c08;                    // 0xc08
    float unknown_c0c[4];                 // 0xc0c
    uchar unknown_c1c[4];                 // 0xc1c
    float start_timer;                  // 0xc20, a start-up timer: 5000 from an immediate SetEngineOn
    float cut_time;                    // 0xc24, SetCutTime's, in seconds: 0.028 from the constructor
    I3D_frame *steering_wheel;               // 0xc28
    // 0xc2c (car 0xc9c, PS2 0x2247), the engine runs (the name is ours): PS2's SetEngineOn sets it, SetPower,
    // MotorForce and the engine's sounds test it; the chases count the time a car with it stands
    bool engine_on;
    float tank_fuel;                    // 0xc30 (car 0xca0, PS2 0xf04), SetFuel's store
    S_wheel *wheel_list;                // 0xc34, the WH* frames' wheels, CbEnumObj's list (Init)
    S_wheel **wheels;                   // 0xc38 (car 0xca8)
    S_vector unknown_c3c;               // 0xc3c (car 0xcac), a direction the chases compare theirs with
    S_vector unknown_c48;               // 0xc48 (car 0xcb8), the chases look 5 m along it for room at the target's side
    // 0xc54 (car 0xcc4), the car's up axis most likely (the name is a guess): the camera's right is the direction
    // crossed with it, and the chases take the car for overturned once it is 0.52 off the world's
    S_vector up;
    // 0xc60 (car 0xcd0, PS2 0x2248), most likely a request to wake the vehicle up (the name is a guess): set by
    // SetEnterProtect1 and, on PS2, by SetOwner, SetSeatMass, ExternalImpuls, ExternalForce, the collisions and
    // CalmVehicle; PS2's Tick sets the vehicle's flags' 1 with it
    bool wake_request;
    // 0xc64 (car 0xcd4), the angle between the velocity and the car's direction most likely (the name is a guess):
    // below pi/2 the car goes forward
    float velocity_angle;
    int detail_flags;                    // 0xc68 (car 0xcd8, PS2 0xf94), -1 from the chases' SaveGameLoad
    int old_detail_flags;                      // 0xc6c
    int unknown_c70;                      // 0xc70
    const void *callback_context;       // 0xc74 (car 0xce4, PS2 0xf20), what the callbacks get
    int unknown_c78[10];                // 0xc78, GameInit clears it (PS2's too, in a loop)
    // 0xca0 (car 0xd10, PS2 0xf50), the seats (the name is ours; PS2's SetSeatMass reads its vector of S_SEAT there):
    // G_LoadSaveClass::GarageGameDone asks C_car::GetOwner for each
    std::vector<S_vehicle_seat> seats;
    std::vector<S_DOOR> door_list;      // 0xcb0, the DOOR* frames (Init)
    std::vector<S_BALLAST> ballasts;    // 0xcc0, the BALLAST* frames (Init)
    S_vector force_sum;                    // 0xcd0
    S_vector torque_sum;                    // 0xcdc
    S_matrix model_matrix;              // 0xce8 (car 0xd58), C_car::GetInvModelMatrix's
    S_matrix inv_model_matrix;          // 0xd28 (car 0xd98)
    S_matrix unknown_d68;               // 0xd68
    S_matrix unknown_da8;               // 0xda8
    S_matrix unknown_de8;               // 0xde8
    S_matrix unknown_e28;               // 0xe28
    I3D_frame *body_frame;                    // 0xe68
    // 0xe6c, the S_CARINIT InitCar took (GetInit copies it out; the name is a guess)
    S_CARINIT init;
    S_vector velocity;                  // 0x1f90 (car 0x2000), speed's vector (SetVelocity)
    // 0x1f9c (car 0x200c, PS2 0x21b8), the engine's highest revolutions a second most likely, the tachometer's full
    // scale (the name is a guess)
    float max_rotations;
    float tank_size;                    // 0x1fa0 (car 0x2010, PS2 0x21bc), SetFuel's upper bound
    float odometer;                     // 0x1fa4 (car 0x2014, PS2 0x21c0), the tachometer's (the name is ours)
    bool unknown_1fa8;                  // 0x1fa8
    bool unknown_1fa9;                  // 0x1fa9
    bool special_dynamic_colls;         // 0x1faa (car 0x201a, PS2 0x224b), SetSpecialDynamicColls'
    bool dynamic_colls_on;              // 0x1fab (car 0x201b), SetDynamicCollsOn's first flag
    bool unknown_1fac;                  // 0x1fac (car 0x201c), its second
    std::vector<S_vector> special_coll_boxes; // 0x1fb0, the SPECCOLL* frames' boxes, min and max (Init)
    std::vector<S_unknown_1fc0> unknown_1fc0;            // 0x1fc0
    std::vector<tDynamicCollObject *> special_coll_ptrs; // 0x1fd0, special_colls' addresses (GameInit)
    std::vector<tDynamicCollObject> special_colls; // 0x1fe0, the collisions GameInit makes of them
    S_DYN_COLL_SETTINGS centre_coll_settings;   // 0x1ff0, the centre's collision settings
    std::vector<S_DYN_COLL_SETTINGS> special_coll_settings; // 0x1ff8, a settings entry for each SPECCOLL*
    // 0x2008 (car 0x2078), the damage the seats' people took this tick, which C_car::Update sums and C_car_ex::Update
    // passes on to the people on the back (the name is ours)
    float seats_damage;
    // 0x200c (car 0x207c, PS2 0x2469), ShadowCarOn's: the car's shadow is on (the name is ours)
    bool shadow_on;
    // 0x2010 to 0x2040 (car 0x2080 to 0x20b0): the AI00 and AI01 dummies' places in the body (C_car::Init), and the two
    // in world space, times model_matrix (C_car::GetAIPos, which returns the first for true)
    S_vector unknown_2010;              // 0x2010 (car 0x2080), AI00's
    S_vector unknown_201c;              // 0x201c (car 0x208c), AI01's
    S_vector unknown_2028;              // 0x2028 (car 0x2098)
    S_vector unknown_2034;              // 0x2034 (car 0x20a4)
};

// The tables' vector helpers the loaders and the Set functions call out of line: each push_back's insert(P, n, x) and
// the parts of it the inlined copies call. The size, copy, fill and construct helpers have a copy for each element
// size, so the linker folded them with other vectors' of that size; the original kept other files' copies of most.
// TEMPLATE: GAME 0x42d1f0
// ?insert@?$vector@US_VEH_PARTICLE@@V?$allocator@US_VEH_PARTICLE@@@std@@@std@@QAEXPAUS_VEH_PARTICLE@@IABU3@@Z

// TEMPLATE: GAME 0x42d510
// ?insert@?$vector@US_VEH_MATERIAL@@V?$allocator@US_VEH_MATERIAL@@@std@@@std@@QAEXPAUS_VEH_MATERIAL@@IABU3@@Z

// TEMPLATE: GAME 0x42d800
// ?insert@?$vector@US_TYRE@@V?$allocator@US_TYRE@@@std@@@std@@QAEXPAUS_TYRE@@IABU3@@Z

// TEMPLATE: GAME 0x42de10
// ?insert@?$vector@US_SRFC@@V?$allocator@US_SRFC@@@std@@@std@@QAEXPAUS_SRFC@@IABU3@@Z

// TEMPLATE: GAME 0x42e140
// ?size@?$vector@Uai_ghost_actor@@V?$allocator@Uai_ghost_actor@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x4d2010
// ?size@?$vector@US_SRFC@@V?$allocator@US_SRFC@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x4d2aa0
// ?_Ufill@?$vector@US_SRFC@@V?$allocator@US_SRFC@@@std@@@std@@IAEXPAUS_SRFC@@IABU3@@Z

// The vector helpers and the implicit S_COLBODY_HEAD functions whose original copies end this file's range (0x4d1410
// on): the body collisions', the path nodes', the lights' (its copy is in the railways' range), the doors', the dynamic
// collision objects' and the sorts' (its copy is in the traffic's range)
// SYNTHETIC: GAME 0x4d1410
// ??1S_COLBODY_HEAD@@QAE@XZ

// TEMPLATE: GAME 0x4d1fa0
// ?size@?$vector@US_COLBODY_EMITOR@@V?$allocator@US_COLBODY_EMITOR@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x4d1fd0
// ??1?$vector@US_COLBODY_HEAD@@V?$allocator@US_COLBODY_HEAD@@@std@@@std@@QAE@XZ

// TEMPLATE: GAME 0x4d2050
// ?insert@?$vector@US_COLBODY_HEAD@@V?$allocator@US_COLBODY_HEAD@@@std@@@std@@QAEXPAUS_COLBODY_HEAD@@IABU3@@Z

// TEMPLATE: GAME 0x498cc0
// ?insert@?$vector@US_LIGHT@@V?$allocator@US_LIGHT@@@std@@@std@@QAEXPAUS_LIGHT@@IABU3@@Z

// TEMPLATE: GAME 0x4d23e0
// ?insert@?$vector@US_DOOR@@V?$allocator@US_DOOR@@@std@@@std@@QAEXPAUS_DOOR@@IABU3@@Z

// TEMPLATE: GAME 0x4d26e0
// ?insert@?$vector@UtDynamicCollObject@@V?$allocator@UtDynamicCollObject@@@std@@@std@@QAEXPAUtDynamicCollObject@@IABU3@@Z

// TEMPLATE: GAME 0x4d2ad0
// ?copy@std@@YIPAUS_LPROJECTOR@@PAU2@00@Z

// TEMPLATE: GAME 0x4d2b00
// ?copy@std@@YIPAUtDynamicCollObject@@PAU2@00@Z

// TEMPLATE: GAME 0x4d2b30
// ?_Construct@std@@YIXPAUS_COLBODY_HEAD@@ABU2@@Z

// TEMPLATE: GAME 0x4d2cf0
// ?_Construct@std@@YIXPAUS_DEFORM_ZONE@@ABU2@@Z

// SYNTHETIC: GAME 0x4d2d10
// ??4S_COLBODY_HEAD@@QAEAAU0@ABU0@@Z

// SYNTHETIC: GAME 0x4d2f50
// ??_GS_COLBODY_HEAD@@QAEPAXI@Z

// TEMPLATE: GAME 0x4d2f70
// ??4?$vector@US_COLBODY_EMITOR@@V?$allocator@US_COLBODY_EMITOR@@@std@@@std@@QAEAAV01@ABV01@@Z

// TEMPLATE: GAME 0x4d31d0
// ??4?$vector@US_COLBODY_HEAD@@V?$allocator@US_COLBODY_HEAD@@@std@@@std@@QAEAAV01@ABV01@@Z

// TEMPLATE: GAME 0x4d3450
// ?copy@std@@YIPAUS_COLBODY_EMITOR@@PBU2@0PAU2@@Z

// TEMPLATE: GAME 0x4bc2c0
// ?erase@?$vector@US_SORT@@V?$allocator@US_SORT@@@std@@@std@@QAEPAUS_SORT@@PAU3@0@Z

// DoLights' out-of-line element accesses: it is so large that VC6 inlines nothing
// TEMPLATE: GAME 0x4df940
// ??A?$vector@US_LIGHT@@V?$allocator@US_LIGHT@@@std@@@std@@QAEAAUS_LIGHT@@I@Z

// TEMPLATE: GAME 0x4df950
// ??A?$vector@US_LPROJECTOR@@V?$allocator@US_LPROJECTOR@@@std@@@std@@QAEAAUS_LPROJECTOR@@I@Z

// TEMPLATE: GAME 0x5490d0
// ?_Construct@std@@YIXPAUS_tshift_elem@@ABU2@@Z

// TEMPLATE: GAME 0x5bc780
// ?_Ucopy@?$vector@US_seagull@@V?$allocator@US_seagull@@@std@@@std@@IAEPAUS_seagull@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x5bc7c0
// ?_Ucopy@?$vector@UG_MIIntroSubtitles@@V?$allocator@UG_MIIntroSubtitles@@@std@@@std@@IAEPAUG_MIIntroSubtitles@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x604da0
// ?_Ufill@?$vector@US_DEBRIS@@V?$allocator@US_DEBRIS@@@std@@@std@@IAEXPAUS_DEBRIS@@IABU3@@Z
