#pragma once

#include "Main.h"

#include <vector>

#include "I3D/I3D.h"
#include "collision/g_colls.h"

// A surface's grip curve of a tyre, as ConvertTyres makes it from the file's (S_TSRFC_CURVE), 0x2c bytes. The values'
// meanings aren't known: the first is scaled, the second turned from degrees into radians, and the limits of the
// longitudinal and lateral grip get their ranges. The names are ours.
struct S_SRFC_CURVE
{
    float grip_max;                   // 0x0, the file's times 1000
    float angle;                        // 0x4, in radians
    float skid_factor;                   // 0x8
    float spin_speed;                   // 0xc, ConvertTyres' copy only; Move takes the wheel's (the name is a guess)
    float grip_long_min;                // 0x10
    float grip_long_max;                // 0x14
    float grip_long_range;              // 0x18, grip_long_max - grip_long_min
    float grip_lat_min;                 // 0x1c
    float grip_lat_max;                 // 0x20
    float grip_lat_range;               // 0x24, grip_lat_max - grip_lat_min
    float rolling_friction;                   // 0x28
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
    float bump_flat_min;                   // 0x4, at most bump_flat_max; 100
    float bump_flat_max;                   // 0x8, 100
    float bump_len_min;                   // 0xc, at most bump_len_max; 100
    float bump_len_max;                   // 0x10, 100
    float bump_height_max;                   // 0x14, 0 to 0.2 (asphalt 0.012, grass 0.07); 0
    float friction;                   // 0x18, 0 to 1; 0.35
    float bounce;                   // 0x1c, 1 to 2; 1
    int wheel_fast_particle;                     // 0x20, the particle table's entry above 3 m/s (the name is a guess)
    int wheel_particle;                     // 0x24
    int body_particle;                     // 0x28
    bool has_skid_sound;                    // 0x2c, set for asphalt, paving, pavement, concrete, rock, rails and brick wall
    bool has_slaifs;                    // 0x2d, the same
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
    bool laying;                    // 0x10, the piece being laid now (the name is a guess)
    bool starting;                   // 0x11, a mark's first point: no join piece drawn yet (the name is a guess)
    bool join_on;                    // 0x12, model_2, the join piece between two pieces, is on (the name is a guess)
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
    S_vector contact_pos;                // 0x28, world_pos less the up axis times radius
    S_vector support_force;                // 0x34
    S_vector ground_normal;                // 0x40
    S_vector ground_velocity;                // 0x4c
    S_vector roll_dir;                // 0x58
    S_vector roll_travel;                // 0x64, the moves the wheel turns by (the name is a guess)
    S_vector rest_travel;                // 0x70, the same on the resting path (the name is a guess)
    S_vector tyre_force;                // 0x7c, the camera "C In" tilts by their sum
    float spring_stiffness;                   // 0x88
    float spring_length;                   // 0x8c
    float spring_force;                   // 0x90, compression times spring_stiffness
    float compression;                   // 0x94
    float damping_extend;                   // 0x98
    float damping_compress;                   // 0x9c
    float grip_long;                   // 0xa0
    float grip_lat;                   // 0xa4
    int tyre_id;                     // 0xa8, a tyre's id (InitCar)
    int tyre;                           // 0xac, its index in C_Vehicle::v_tyre (the names are ours)
    int surface;                        // 0xb0, the index in the tyre's surfaces of the material below, -1 for none
    int material;                       // 0xb4, the material GameInit looks for in them
    float grip_max;                   // 0xb8
    float slip_angle;                   // 0xbc, an angle in radians
    float skid_factor;                   // 0xc0
    float spin_speed;                   // 0xc4, a speed in m/s
    float spin;                   // 0xc8
    float spin_rate;                   // 0xcc, 0.7 from GameInit
    float grip_long_range;                   // 0xd0, grip_long_max less the range
    float grip_long_max;                   // 0xd4
    float grip_lat_range;                   // 0xd8, grip_lat_max less the range
    float grip_lat_max;                   // 0xdc
    float rolling_friction;                   // 0xe0
    float flat_grip_max;                   // 0xe4
    float flat_slip_angle;                   // 0xe8, an angle in radians
    float flat_skid_factor;                   // 0xec
    float flat_spin_speed;                   // 0xf0, a speed in m/s; only InitCar writes it (the name is a guess)
    float flat_grip_long_range;                   // 0xf4, flat_grip_long_max less the range
    float flat_grip_long_max;                   // 0xf8
    float flat_grip_lat_range;                   // 0xfc, flat_grip_lat_max less the range
    float flat_grip_lat_max;                  // 0x100
    float flat_rolling_friction;                  // 0x104
    float slip_sin;                  // 0x108
    // 0x10c and 0x110, Init's: half the height of the frame's bound box in world space, and 0.8 times it (the names are
    // guesses)
    float radius;
    float radius_2;
    float roll_angle;                  // 0x114
    float brake_force;                  // 0x118, its share of the car's weight (InitCar)
    float steer_ratio;                  // 0x11c, a ratio of 0 to 1
    // 0x120, WHEELF_*; the chases also test 0x40000000 (the name is ours)
    uint flags;
    g_collision_header *ground_coll;    // 0x124, what the wheel's ray hit (DoWheelsCollision)
    std::vector<S_SLAIF> slaifs;        // 0x128, its skid marks (GameInit; the name is ours)
    // 0x138, Init's: the width of the frame's bound box in world space (the name is a guess); GameInit takes a number
    // in its parent's property times 0.01
    float width;
    S_vector slaif_corner_left;               // 0x13c, the last piece's end corner on the left (the name is a guess)
    S_vector slaif_corner_right;               // 0x148, the other corner (the name is a guess)
    S_vector slaif_heading;               // 0x154
    S_vector slaif_pos;               // 0x160
    uint next_slaif;                   // 0x16c, the skid mark that is next (Slaif)
    float skid_angle;                  // 0x170, an angle in radians
    float skid_snd_angle_min;                  // 0x174, an angle in radians
    float skid_snd_angle_max;                  // 0x178, an angle in radians
    float unknown_17c;                  // 0x17c, Move writes sin(ang) * r * py here: nothing reads it
    float unknown_180;                  // 0x180, Move writes cos(ang) * px: nothing reads it
    float bend_angle_max;                  // 0x184, an angle (InitCar)
    float bend_angle;                  // 0x188
    float energy;                  // 0x18c
    float max_energy;                  // 0x190
    float absorb_pct;                  // 0x194
    float full_force;                  // 0x198, a speed in m/s
    float min_force;                  // 0x19c, a speed in m/s
    float bend_energy;                  // 0x1a0
    float bump_flat_min;                  // 0x1a4
    float bump_flat_max;                  // 0x1a8
    float bump_len_min;                  // 0x1ac
    float bump_len_max;                  // 0x1b0
    float bump_height_max;                  // 0x1b4
    S_vector bump;               // 0x1b8
    float bump_height;                  // 0x1c4
    float bump_distance;                  // 0x1c8, 1000 from GameInit
    float particle_timer;                  // 0x1cc
    S_wheel *next;                      // 0x1d0, CbEnumObj's list of the wheels (the name is ours)
};

// S_wheel::flags' bits (the names are ours, by value where the role isn't known): InitCar sets 1, WHEELF_DRIVE and 4
// from the init's tables (a car needs a drive wheel, unless its flag 2 at 0xc70 is set), 0x200 for a wheel a strip
// names; the resets turn the frame back to its rest rotation where 1 is set and clear the others
#define WHEELF_STEERED 0x1
#define WHEELF_DRIVE 0x2
#define WHEELF_HANDBRAKE 0x4
// The collision bit, which GetCarWheelColl and SetCarWheelColl copy (the name is ours)
#define WHEELF_COLLISION 8
#define WHEELF_SKIDDING 0x10
#define WHEELF_LOCKED 0x20
#define WHEELF_BOTTOMED 0x40            // the spring reached its end, no extension is damped (the name is a guess)
#define WHEELF_SPINNING 0x80
#define WHEELF_HARD_SLIP 0x100          // slip_sin over 0.6 above 15 m/s, scales the grip (the name is a guess)
#define WHEELF_STRIP 0x200
#define WHEELF_ROLLING_FORWARD 0x10000  // roll_dir agrees with ground_velocity (the name is a guess)
#define WHEELF_RECORDED_SKID 0x1000000  // C_car's recording replay sets it with WHEELF_SKIDDING (the name is a guess)
#define WHEELF_RESTING 0x20000000       // DoWheelsCollision's resting path placed the wheel (the name is a guess)
#define WHEELF_DAMAGED 0x10000000       // Deform's energy loss, once per tick; Update bends it (the name is a guess)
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
    float window_speed;                   // 0x50, 0.3 with a window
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
    int unknown_1c;                     // 0x1c, only the save state copies it; nothing sets or reads it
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
#define VLIGHT_LIGHT_L 0x10
#define VLIGHT_LIGHT_R 0x20
#define VLIGHT_BRAKE 0x100
#define VLIGHT_REVERSE 0x1000           // the reverse gear's lamps (DoLights: gear < 0 with VLIGHT_REVERSE_AUTO)
#define VLIGHT_BRAKE_AUTO 0x800
#define VLIGHT_REVERSE_AUTO 0x8000
#define VLIGHT_MAIN 0x10000
#define VLIGHT_PROJECTOR_INDICATOR 0x100000
#define VLIGHT_PROJECTOR_LIGHT 0x200000
#define VLIGHT_PROJECTOR_BACK_INDICATOR 0x400000 // the lights of kinds 3 and 4 (the name is ours, by value)
#define VLIGHT_PROJECTOR_MAIN 0x800000  // CAR_SETPROJECTOR sizes it
#define VLIGHT_PROJECTOR_BRAKE 0x1000000 // kind 8 (the name is ours, by value)
#define VLIGHT_PROJECTOR_REVERSE 0x2000000 // kind 9 (the name is ours, by value)
#define VLIGHT_PROJECTORS 0xff00000
// DoLights' phases (the names are ours): the indicators' blink, its timer at blink_timer; and the flasher's, which
// alternates VLIGHT_LIGHT_L and VLIGHT_LIGHT_R while VLIGHT_LIGHT is on, its timer at flash_timer
#define VLIGHT_BLINK 0x10000000
#define VLIGHT_FLASH 0x20000000

// C_Vehicle::vehicle_flags' bits (the names are ours)
#define VEHF_AWAKE 0x1              // set by Reset (the name is ours)
#define VEHF_AUTO_BRAKE 0x1000000 // Tick sets it, SetPower and SetBrake clear it (the name is a guess)
#define VEHF_UNSTABLE 0x8               // IsVehicleUnstable's
#define VEHF_ON_BRIDGE 0x2000000 // C_human::TozNaselJsemTenNejvyssiMost looks for a bridge only with it
#define VEHF_LOCKED 0x10000000          // while LockVehicle's count is above 0
// Tick clears it, then sets it where an empty car has stood a second; Move sets it where the vehicle comes to rest (the
// name is ours, by value)
#define VEHF_AT_REST 0x2
// MotorForce's: a gear in at a standstill without the engine's moment; Move holds the car (the name is a guess)
#define VEHF_GEAR_HOLD 0x4

// gear_flags' bits, the clutch and gear state Tick works (the names are ours, by value)
#define GEARF_ENGAGING 0x1
#define GEARF_DISENGAGING 0x2
#define GEARF_SLIPPING 0x4          // pulling away below clutch_slip_rotations (the name is a guess)
#define GEARF_SLIP_HOLD 0x8         // slipping while slowing down, the engagement held (the name is a guess)
#define GEARF_IDLE 0x10
#define GEARF_CLUTCH_ON 0x20        // set by GameInit, never cleared; Tick's clutch needs it (the name is a guess)

// InitCar's flags: a value out of range is replaced by the vehicle's own instead of failing; the sounds are set up
#define INITCARF_FORCE 0x1
#define INITCARF_SOUNDS 0x2
// C_Vehicle::control_mode (the names are guesses): SetPower takes -1 to 1 for each of two tracks in the second and
// nothing sets it; the third is the init's flag, which keeps the steered wheels straight
#define VEHCONTROL_NORMAL 0
#define VEHCONTROL_TRACKS 1
#define VEHCONTROL_FIXED_STEERING 2
// SoundInit's flags: an ambient sound at the scene's primary sector (none sets it)
#define VEHSND_AMBIENT 0x3
#define VEHSND_FULL_CONE 6.283185f        // a point sound's cone, all around

// C_Vehicle::detail_flags' bits, what of the vehicle runs: C_car::Update sets them each tick by the camera's distance
// and the game's options (the names are ours, after the functions that test them)
#define VEHDETAIL_AXLES 0x1             // the axles (UpdateAxis), within 50 m
#define VEHDETAIL_STEERING_WHEEL 0x2    // the steering wheel turns with the steering, within 10 m
#define VEHDETAIL_ROTATION_WHEELS 0x4   // the wheels turn (UpdateRotationWheels), within 24.5 m
#define VEHDETAIL_DOWNFORCE 0x8         // Move's down forces (always set)
// Move tests the body's collisions: Update sets it while a wheel is off the ground; a driver's PredvidaciKolize
// sets it in the car's axis where the car in the way is within 1.7 m, AI on a car unstable or within 8 m of the
// player
#define VEHDETAIL_BODY_COLLS 0x10
#define VEHDETAIL_PLAYER 0x20           // the player drives the car: the sounds' outside set
#define VEHDETAIL_SLAIF 0x40            // the skid marks (Slaif), within 80 m with the game's effects on
#define VEHDETAIL_LIGHTS 0x80           // DoLights, within 150 m
#define VEHDETAIL_PROJECTORS 0x100      // the lights' projectors, within 100 m
#define VEHDETAIL_PARTICLES 0x200       // the particles, within 100 m with the particles option on
#define VEHDETAIL_BODY_COLLS_EACH_STEP 0x400     // Move keeps the matrices the body's collisions start from
#define VEHDETAIL_WHEEL_RAYS 0x800     // within 20 m while rendered (DoWheelsCollision tests it)
#define VEHDETAIL_PROJECTOR_LIGHTS 0x1000 // the projectors' lights, for the player's car within 100 m
#define VEHDETAIL_DAMAGE 0x4000         // the hits damage the vehicle and its wheels (cleared for an unbreakable car)
#define VEHDETAIL_DEFORM 0x8000         // the hits deform the body (cleared for an unbreakable car)
#define VEHDETAIL_ALL 0xdfff            // every bit above, the constructor's

// C_Vehicle::init_flags's bits, set before Init (the names are guesses): the traffic cars, the wrecks and the road
// blocks have no skid marks; the wrecks' and road blocks' models needn't have the seats, wheels, centre and AI frames
#define VEHINITF_NO_SLAIFS 0x1
#define VEHINITF_NO_RUNNING_GEAR 0x2

// Deactivate's flags (the names are guesses)
#define VEHDEACT_UNLINK 0x1             // the skid mark models and the lights are unlinked
#define VEHDEACT_SLAIFS_OFF 0x2         // the skid marks are switched off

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
};

// The car's parameters (PS2 S_CARINIT), 0x449 dwords: what InitCar takes, kept at C_Vehicle::init (GetInit copies it
// out). The members are InitCar's accesses through its pointer, by offset; the arrays are those it indexes.
struct S_CARINIT
{
    float mass;                       // 0x0, kg: empty_mass
    float engine_power;               // 0x4, kW: engine_power is it times 1000, times power_efficiency
    float power_pct;                  // 0x8, per cent: power_efficiency is it over 100
    float power_rotations;                      // 0xc
    float max_rotations;                     // 0x10
    float min_rotations;                     // 0x14
    float moment_peak;                     // 0x18
    float moment_at_idle;                     // 0x1c
    float moment_at_max;                     // 0x20
    float peak_start_rotations;                     // 0x24
    float peak_end_rotations;                     // 0x28
    float engine_braking;                     // 0x2c
    float engine_inertia;                     // 0x30
    float clutch_moment;                     // 0x34, C_Vehicle::clutch_moment (the name is a guess)
    float clutch_disengage_time;                     // 0x38
    float clutch_engage_time;                     // 0x3c
    float clutch_slip_rotations;                     // 0x40, per minute (the name is a guess)
    float clutch_bite_rotations;                     // 0x44, per minute (the name is a guess)
    float clutch_full_rotations;                     // 0x48, per minute (the name is a guess)
    float num_gears;                     // 0x4c
    float gear_ratios[11];              // 0x50, by gear, [0] the reverse gear's; InitRest sets the first ones
    // 0x7c and 0xa8, by gear as well ([0] unused): the shift points, in per cent between min_rotations and
    // max_rotations, of C_Vehicle::upshift_rotations and downshift_rotations
    float upshift_rotations_pct[11];    // 0x7c
    float downshift_rotations_pct[11];  // 0xa8
    float drag_coef;                     // 0xd4
    float drag_area;                     // 0xd8
    float downforce_front_coef;                     // 0xdc
    float downforce_front_area;                     // 0xe0
    float downforce_rear_coef;                     // 0xe4
    float downforce_rear_area;                     // 0xe8
    float steer_max_slow;                     // 0xec
    float steer_max_fast;                     // 0xf0
    float steer_diff_max;                     // 0xf4, degrees at full lock (the name is a guess)
    float steer_speed_slow;                     // 0xf8
    float steer_back_speed_slow;                     // 0xfc
    float steer_speed_fast;                    // 0x100
    float steer_back_speed_fast;                    // 0x104
    float center_of_mass_frac_x;                    // 0x108
    float center_of_mass_frac_y;                    // 0x10c
    float center_of_mass_frac_z;                    // 0x110
    float gravity;                    // 0x114
    float tank_size;                    // 0x118
    float fuel_consumption;                    // 0x11c, C_Vehicle::fuel_use_rate derives from it (the name is a guess)
    float spring_stiffness[10];            // 0x120, indexed
    float spring_length[10];            // 0x148, indexed
    float damping_extend[10];            // 0x170, indexed
    float damping_compress[10];            // 0x198, indexed
    int tyre_id[10];              // 0x1c0, indexed
    float grip_max[10];            // 0x1e8, indexed
    float slip_angle[10];            // 0x210, indexed
    float skid_factor[10];            // 0x238, indexed
    float spin_speed[10];            // 0x260, indexed
    float grip_long_min[10];            // 0x288, indexed
    float grip_long_max[10];            // 0x2b0, indexed
    float grip_lat_min[10];            // 0x2d8, indexed
    float grip_lat_max[10];            // 0x300, indexed
    float rolling_friction[10];            // 0x328, indexed
    float flat_grip_max[10];            // 0x350, indexed
    float flat_slip_angle[10];            // 0x378, indexed
    float flat_skid_factor[10];            // 0x3a0, indexed
    float flat_spin_speed[10];            // 0x3c8, indexed, km/h (the name is a guess)
    float flat_grip_long_min[10];            // 0x3f0, indexed
    float flat_grip_long_max[10];            // 0x418, indexed
    float flat_grip_lat_min[10];            // 0x440, indexed
    float flat_grip_lat_max[10];            // 0x468, indexed
    float flat_rolling_friction[10];            // 0x490, indexed
    float steer_pct[10];            // 0x4b8, indexed
    uchar axle_drive[10];            // 0x4e0, indexed
    uchar axle_steered[10];            // 0x4ea, indexed
    uchar axle_handbrake[10];            // 0x4f4, indexed
    float brake_pct_left[10];            // 0x500, indexed
    float brake_pct_right[10];            // 0x528, indexed
    float skid_angle[10];            // 0x550, indexed
    float skid_snd_angle_min[10];            // 0x578, indexed
    float skid_snd_angle_max[10];            // 0x5a0, indexed
    float inertia_y;                    // 0x5c8
    float inertia_z;                    // 0x5cc
    float inertia_x;                    // 0x5d0
    float brake_force;                    // 0x5d4
    float brake_ramp_time;                    // 0x5d8
    float handbrake_force;                    // 0x5dc
    float handbrake_ramp_time;                    // 0x5e0
    bool own_body_material;                    // 0x5e4, BodyCollision's own friction and bounce (the name is a guess)
    float body_friction;                    // 0x5e8
    float body_bounce;                    // 0x5ec
    int traction_control_gear;                      // 0x5f0, 20 by default: off (the name is a guess)
    bool antilock;                    // 0x5f4, brakes held below the grip (the name is a guess)
    bool stability_control;                    // 0x5f5, C_trf_c's traffic cars set it (the name is a guess)
    bool fixed_steering;                    // 0x5f6
    float strip_speed;                      // 0x5f8, the strips' texture scroll (the name is a guess)
    bool has_roof;                    // 0x5fc, C_car's crash: no roof, the people die (the name is a guess)
    int exhaust_particle;                      // 0x600
    float max_speed;                    // 0x604
    float exhaust_speed_min;                    // 0x608, the gas speed factor at idle (the name is a guess)
    float exhaust_speed_max;                    // 0x60c, at max_rotations (the name is a guess)
    float unknown_610;                    // 0x610, with 0x614, 0x618: unknown_2c4's copy; nothing reads it
    float unknown_614;                    // 0x614
    float unknown_618;                    // 0x618
    float unknown_61c;                      // 0x61c, InitCar copies it into C_Vehicle::unknown_2d0; nothing reads it
    bool own_bumps;                    // 0x620, Update takes the wheel's bump_* values (the name is a guess)
    float bump_flat_max;                      // 0x624
    float bump_flat_min;                      // 0x628
    float bump_len_max;                      // 0x62c
    float bump_len_min;                      // 0x630
    float bump_height_max;                      // 0x634
    float motor_full_speed;                    // 0x638
    float motor_min_speed;                    // 0x63c
    float motor_max_energy;                      // 0x640
    float motor_absorb_pct;                      // 0x644
    float motor_min_power_factor;                      // 0x648, DamageVehicle's floor (the name is a guess)
    float smoke_energy;                      // 0x64c
    float heavy_smoke_energy;                      // 0x650, below it the second smoke takes over (the name is a guess)
    float smoke_max_speed;                    // 0x654
    int smoke_particle;                        // 0x658
    int heavy_smoke_particle;                      // 0x65c, the entry below heavy_smoke_energy (the name is a guess)
    float gearbox_full_speed;                    // 0x660, km/h; the gearbox, a guess (see C_Vehicle::gearbox_energy)
    float gearbox_min_speed;                    // 0x664, km/h (the name is a guess)
    float gearbox_max_energy;                      // 0x668 (the name is a guess)
    float gearbox_absorb_pct;                      // 0x66c (the name is a guess)
    float wheel_full_speed;                    // 0x670
    float wheel_min_speed;                    // 0x674
    float wheel_max_energy;                      // 0x678
    float wheel_absorb_pct;                      // 0x67c
    float wheel_bend_angle_max;                    // 0x680
    float wheel_bend_energy;                      // 0x684
    float body_full_speed;                    // 0x688
    float body_min_speed;                    // 0x68c
    float body_absorb_pct;                      // 0x690
    float body_max_deform_x;                    // 0x694
    float body_max_deform_y;                    // 0x698
    float body_max_deform_z;                    // 0x69c
    float bumper_full_speed;                    // 0x6a0
    float bumper_min_speed;                    // 0x6a4
    float bumper_max_energy;                      // 0x6a8
    float bumper_absorb_pct;                      // 0x6ac
    float bumper_max_deform_x;                    // 0x6b0
    float bumper_max_deform_y;                    // 0x6b4
    float bumper_max_deform_z;                    // 0x6b8
    float glass_full_speed;                    // 0x6bc
    float glass_min_speed;                    // 0x6c0
    float glass_max_energy;                      // 0x6c4
    float glass_absorb_pct;                      // 0x6c8
    float glass_max_deform_x;                    // 0x6cc
    float glass_max_deform_y;                    // 0x6d0
    float glass_max_deform_z;                    // 0x6d4
    float glass_break_energy;                      // 0x6d8
    char glass_texture[0x10];
    char glass_alpha_texture[0x10];
    float light_full_speed;                    // 0x6fc
    float light_min_speed;                    // 0x700
    float light_max_energy;                      // 0x704
    float light_break_energy;                      // 0x708
    float light_absorb_pct;                      // 0x70c
    float light_max_deform_x;                    // 0x710
    float light_max_deform_y;                    // 0x714
    float light_max_deform_z;                    // 0x718
    float spz_full_speed;                    // 0x71c
    float spz_min_speed;                    // 0x720
    float spz_max_energy;                      // 0x724
    float spz_absorb_pct;                      // 0x728
    float spz_max_deform_x;                    // 0x72c
    float spz_max_deform_y;                    // 0x730
    float spz_max_deform_z;                    // 0x734
    float mirror_full_speed;                    // 0x738
    float mirror_min_speed;                    // 0x73c
    float mirror_max_energy;                      // 0x740
    float mirror_absorb_pct;                      // 0x744
    float mirror_max_deform_x;                    // 0x748
    float mirror_max_deform_y;                    // 0x74c
    float mirror_max_deform_z;                    // 0x750
    float wing_full_speed;                    // 0x754
    float wing_min_speed;                    // 0x758
    float wing_max_energy;                      // 0x75c
    float wing_absorb_pct;                      // 0x760
    float wing_max_deform_x;                    // 0x764
    float wing_max_deform_y;                    // 0x768
    float wing_max_deform_z;                    // 0x76c
    float door_full_speed;                    // 0x770
    float door_min_speed;                    // 0x774
    float door_max_energy;                      // 0x778
    float door_absorb_pct;                      // 0x77c
    float door_max_deform_x;                    // 0x780
    float door_max_deform_y;                    // 0x784
    float door_max_deform_z;                    // 0x788
    float roof_full_speed;                    // 0x78c
    float roof_min_speed;                    // 0x790
    float roof_max_energy;                      // 0x794
    float roof_absorb_pct;                      // 0x798
    float roof_max_deform_x;                    // 0x79c
    float roof_max_deform_y;                    // 0x7a0
    float roof_max_deform_z;                    // 0x7a4
    float skid_spin_speed;                    // 0x7a8
    float skid_spin_range;                    // 0x7ac
    float skid_volume_rate;                      // 0x7b0
    float load_moment_min_pct;                    // 0x7b4, of engine_braking, negative (the name is a guess)
    float load_moment_max_pct;                    // 0x7b8, of moment_peak (the name is a guess)
    float load_rise_rate;                    // 0x7bc
    float load_fall_rate;                    // 0x7c0
    char engine_switch_names_a[3][0x10];
    char curve_names_a[3][5][0x10];     // 0x7f4, the three sets' names, five slots each (the name is a guess)
    char idle_name_a[0x10];
    char environment_name_a[0x10];
    char sound_names_a[10][0x10];
    char crash_1_names_a[4][0x10];
    char crash_2_names_a[4][0x10];
    char door_names_a[2][0x10];
    S_CAR_SND_CURVES_F curves_a[2];     // 0xa44, the sets' curves (the name is a guess)
    S_CAR_SND_CURVES curves_a2;         // 0xb94, the third set has no flags
    float idle_rotations_max_pct_a;                    // 0xc34
    float idle_volume_a;                    // 0xc38
    float environment_pitch_min_a;                    // 0xc3c
    float environment_pitch_max_a;                    // 0xc40
    float environment_speed_min_pct_a;                    // 0xc44
    float environment_speed_full_pct_a;                    // 0xc48
    float environment_volume_a;                    // 0xc4c, 0 to 1 (the name is a guess)
    float crash_speeds_a[4];             // 0xc50
    uchar crash_airborne_a[4];          // 0xc60, CrashSnd's 'muted' skips a level with it set (the name is a guess)
    char engine_switch_names_b[3][0x10];
    char engine_ai_name_b[0x10];
    char curve_names_b[3][5][0x10];     // 0xca4, as curve_names_a
    char idle_name_b[0x10];
    char environment_name_b[0x10];
    char sound_names_b[10][0x10];
    char crash_1_names_b[4][0x10];
    char crash_2_names_b[4][0x10];
    char door_names_b[2][0x10];
    float engine_ai_pitch_min_b;                    // 0xef4
    float engine_ai_pitch_max_b;                    // 0xef8
    float engine_ai_rotations_full_pct_b;                    // 0xefc
    float engine_ai_volume_b;                    // 0xf00
    S_CAR_SND_CURVES_F curves_b[2];     // 0xf04
    S_CAR_SND_CURVES curves_b2;         // 0x1054
    float idle_rotations_max_pct_b;                   // 0x10f4
    float idle_volume_b;                   // 0x10f8
    float environment_pitch_min_b;                   // 0x10fc
    float environment_pitch_max_b;                   // 0x1100
    float environment_speed_min_pct_b;                   // 0x1104
    float environment_speed_full_pct_b;                   // 0x1108
    float environment_volume_b;                   // 0x110c, the second set's (the name is a guess)
    float crash_speeds_b[4];            // 0x1110
    uchar crash_airborne_b[4];          // 0x1120, the second set's (the name is a guess)
};

// A body collision's sphere (PS2 S_COLBODY_EMITOR), 0x3c bytes: a frame under a body collision's frame
struct S_COLBODY_EMITOR
{
    I3D_frame *frame;                   // 0x0, NULL once PrepareBodyColls has unlinked it
    S_vector pos;                       // 0x4, the frame's position
    S_vector track;                // 0x10, the sphere's way in this step (BodyCollision; the name is a guess)
    S_vector add_track;                // 0x1c, ClearBodyCollAddTrack zeroes it
    S_vector start_pos;                // 0x28
    float radius;                       // 0x34, half the box's height, scaled
    int particle_timer;                     // 0x38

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
    S_vector track;                // 0x30, the way of the sphere in this step (BodyCollision; the name is a guess)
    S_vector add_track;                // 0x3c, ClearBodyCollAddTrack zeroes it
    S_vector start_pos;                // 0x48, the position in the car's world (BodyCollision)
    float radius;                       // 0x54, half the box's height, scaled
    bool is_box;                    // 0x58, the name's character 7 after the prefix is 'B'
    I3D_bbox bbox;                      // 0x5c, scaled
};

// What BodyCollision's last sphere test hit (PS2 C_Vehicle::col_resp, 32 bytes with its aligned vector, a static the
// function alone uses; the type and the members are ours): the surface's normal and the actor whose collision it was
struct S_COL_RESP
{
    S_vector normal;                    // 0x0
    C_actor *owner;                     // 0xc, NULL for the level's
    uint unknown_10;                    // 0x10, nothing reads or writes it; the static's size (PS2's is 32) keeps it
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
    // 0x14, LIGHTF_*; LoadVehicleState and SaveVehicleState keep it and energy as floats
    uint flags;
    // 0x18, the light's energy: InitDamage sets it to the vehicle's lamp_max_energy, Deform lowers it by the damage,
    // and the light breaks below lamp_break_energy
    float energy;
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
#define LIGHTTYPE_REAR 7                // LIGHTRE*: lit with VLIGHT_MAIN
#define LIGHTTYPE_BRAKE 8
#define LIGHTTYPE_REVERSE 9             // LIGHTBA*: lit with VLIGHT_REVERSE, the reverse gear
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

#define LPROJF_TEXTURE_3 0x1            // S_LPROJECTOR::flags: the textures in use (SwitchSpecialProjectorTexture)
#define LPROJF_TEXTURE_2 0x2
#define LPROJF_PLACED 0x80              // the pair's projector DoLights placed this tick (the name is a guess)

// A deform zone (PS2 S_DEFORM_ZONE, 0x3c bytes there), 0x34 bytes: what CbEnumDeform makes for each "[DEFORM xxx]"
// frame. C_Vehicle keeps them twice: the zones as they are (0x214) and as they were (0x204, PS2's
// S_DEFORM_ZONE_ORIG), whose fields InitCar sets together.
struct S_DEFORM_ZONE
{
    I3D_frame *frame;                   // 0x0
    I3D_mesh_object *mesh;              // 0x4, the copy of the frame's mesh that the zone deforms
    I3D_material *material;            // 0x8, the zone's material (a copy for the glass)
    ushort type;                        // 0xc, DEFZONE_*
    ushort flags;                       // 0xe, 1: hidden (LoadVehicleState)
    float full_force;                   // 0x10
    float min_force;                   // 0x14
    float max_energy;                   // 0x18, 100 for DEFZONE_BODY
    float break_energy;                   // 0x1c
    float energy;                   // 0x20
    float absorb_pct;                   // 0x24
    float max_deform_x;                   // 0x28
    float max_deform_y;                   // 0x2c
    float max_deform_z;                   // 0x30
};
#define DEFZONEF_HIDDEN 1
#define DEFZONEF_DAMAGED 2
#define VEHDAMAGEF_DEFORMED 1           // Deform sets it where a zone's mesh moved (the name is a guess)
// Deform's flags (the names are guesses): the force counts however small it is; no damage to the zones' state
#define DEFORMF_FORCE 1
#define DEFORMF_NO_DAMAGE 2
#define VEHDAMAGEF_PARTS 2
#define VEHDAMAGEF_MOTOR 4
#define VEHDAMAGEF_GEARBOX 8            // the gearbox's energy took this tick's hit (the name is a guess)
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

// The element of C_Vehicle's vector at 0x1fc0, which nothing fills (PS2's vector<S_DYN_COLL_MOVABLE> is a candidate)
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
    bool      handbrake_lock; // 0x3c (the name is a guess)
    int       lock_count; // 0x3d
    int       damage_flags; // 0x41
    uint      lights; // 0x45
    int       old_lights; // 0x49
    float     blink_on_time; // 0x4d
    float     blink_off_time; // 0x51
    float     blink_timer; // 0x55
    float     indicator_steer_min; // 0x59
    float     flash_period; // 0x5d
    float     flash_timer; // 0x61
    int       unknown_140; // 0x65, C_Vehicle::unknown_140's copy
    float     side_force_max; // 0x69
    float     brake_force_max; // 0x6d (the name is a guess)
    int       unknown_150; // 0x71, C_Vehicle::unknown_150's copy
    float     steering_linearity;       // 0x198, SetSteeringLinearity's, SetSteer's analog bend
    float     clutch_linearity; // 0x79 (the name is a guess)
    int       unknown_1a0; // 0x7d, C_Vehicle::unknown_1a0's copy
    uint      vehicle_flags; // 0x81
    int       rest_timer; // 0x85
    float     motor_power_factor; // 0x89
    float     motor_energy; // 0x8d
    float     gearbox_energy; // 0x91 (the name is a guess)
    int       traction_control_gear; // 0x95 (the name is a guess)
    bool      antilock; // 0x99 (the name is a guess)
    bool      has_driver; // 0x9a
    bool      model_rendered; // 0x9b
    float     turn_radius; // 0x9c
    float     min_turn_radius; // 0xa0
    float     prev_power_forward; // 0xa4
    float     prev_power_reverse; // 0xa8
    float     brake_timer; // 0xac
    // 0x3f8, with the seats' and ballasts' masses (SetSeatMass); world_pos is it times model_matrix
    S_vector  center_of_mass;
    bool      sounds_enabled; // 0xbc
    float     handbrake_value; // 0xbd
    // 0x438, the inverse inertia per axis with the load, between the matrices at 0xda8 and 0xd68
    S_vector  inv_inertia;
    bool      inside_view; // 0xcd
    bool      inside_sounds; // 0xce
    float     reverse_timer; // 0xcf
    float     engine_load; // 0xd3
    float     speed_limit; // 0xd7
    bool      analog_steer; // 0xdb
    bool      analog_power; // 0xdc
    bool      analog_brake; // 0xdd
    bool      analog_clutch; // 0xde
    float     time_step;                // 0x4c8, the tick's time step, which the brake's and handbrake's ramps add
    bool      auto_gearing; // 0xe3
    float     power_forward_applied; // 0xe4
    float     power_reverse_applied; // 0xe8
    float     rotations; // 0xec
    bool      wheelspin; // 0xf0
    float     wheel_grip_moment; // 0xf1 (the name is a guess)
    int       gear; // 0xf5
    int       wanted_gear;              // 0x560, SetGear's
    float     step_distance; // 0xfd
    float     brake_value;              // 0x5b8, SetBrake's
    float     clutch_engagement; // 0x105
    float     clutch_smoothed; // 0x109
    float     clutch_value;             // 0x5e0, SetClutch's
    int       gear_flags; // 0x111
    bool      engine_stalled; // 0x115
    float     mass; // 0x116
    float     steer_max; // 0x11a
    float     steer_target;             // 0x624, SetSteer's
    float     steer; // 0x122
    float     steer_diff; // 0x126 (the name is a guess)
    bool      engine_starting; // 0x12a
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
    bool      motor_cut; // 0x15d (the name is a guess)
    bool      motor_cut_engine_on; // 0x15e (the name is a guess)
    bool      special_dynamic_colls; // 0x15f
    int num_lamps;                      // 0x160, the records of C_Vehicle::lamps (the name is a guess)
    int num_zones;                      // 0x164, of deform_zones, the deform zones
    int num_seats;                      // 0x168
    int num_wheels;                     // 0x16c
    bool dynamic_colls_off;             // 0x170, SetDynamicCollsOn's inverse
};

// A lamp's record, 12 bytes: the position's code (CodePos) finds the lamp nearest to it, which takes the two values
struct S_VEHICLE_STATE_LAMP
{
    uint code;
    uint flags;                         // S_LIGHT::flags
    float energy;                       // S_LIGHT::energy
};

// A deform zone's record, 0x12 bytes, then the vertices' deltas of the first level of detail and of the second
struct S_VEHICLE_STATE_ZONE
{
    uint code;                          // DecodeIndexDan's
    short flags;                        // the zone's
    float energy;                   // the zone's energy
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
    int unknown_1c;                     // S_vehicle_seat::unknown_1c's copy
    float door_angle;                   // its door's angle, target_angle and flags, where it has a door
    float door_target_angle;
    ushort door_flags;
};

// A wheel's record, 0x64 bytes: five vectors and ten values, each for the wheel member at the offset named
struct S_VEHICLE_STATE_WHEEL
{
    S_vector support_force;
    S_vector ground_normal;
    S_vector ground_velocity;
    S_vector roll_dir;
    S_vector tyre_force;
    float compression;
    float grip_long;
    float grip_lat;
    int surface;
    int material;
    float slip_sin;
    float roll_angle;
    uint flags;
    float bend_angle;
    float energy;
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
    // The lists emptied (the names are ours): C_game's Init, Done and DoneIntern call these clear()s' erase, copy
    // or _Destroy out of line where the same calls of other lists around them are inlined, one call deeper
    static void ClearSectorsForProjectorLights() { v_light_sector.clear(); }
    static void ClearSectorsForSounds() { v_sound_sector.clear(); }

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
    void OpenDoor(int door, float open, bool at_once);
    // The seat's window (PS2 names)
    bool IsWindowOpen(int seat);
    void OpenWindow(int seat, bool open);
    // Turns the special dynamic collisions on or off (PS2 name)
    bool SetSpecialDynamicColls(bool on);
    // Adds the dynamic collisions or takes them away (PS2 name)
    void SetDynamicCollsOn(bool on, bool upper_on);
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
    void ExternalImpuls(const S_vector &impuls, const S_vector &pos, uint flags, const S_vector &axis_scale);

    // A camera's position at a wheel, offset from it (PS2 name): the offset's x mirrored for the even wheels, which
    // are on the left
    S_vector GetWheelCamPos(int wheel, const S_vector &offset);
    // The driver's head (PS2 name), where the camera "C In" sits
    const S_vector &GetHeadPos();
    // While it is set, the car cameras' faktorStability falls (PS2 name)
    bool IsVehicleUnstable();
    // Whether VEHF_ON_BRIDGE is set, as a bool (PS2 materializes it; the name is ours)
    bool IsOnBridge() const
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
    bool GetUpperCollOn() const
    {
        return upper_coll_on;
    }

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours). The setters
    // wake the vehicle up through wake_up.
    // The lights' blink times (the name is ours; C_driver::Reset's, with randoms)
    void SetBlinkTimes(float on, float off)
    {
        blink_off_time = off;
        blink_on_time = on;
    }
    // The two limits C_driver::FillStartValues reads (GetSideForceMax is PS2's name; GetBrakeForceMax is a guess)
    float GetSideForceMax() const
    {
        return side_force_max;
    }
    float GetBrakeForceMax() const
    {
        return brake_force_max;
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
    void SetBrakeLightAuto(bool on)
    {
        if (on)
            lights |= VLIGHT_BRAKE_AUTO;
        else
            lights &= ~VLIGHT_BRAKE_AUTO;
    }
    void SetReverseLightAuto(bool on)
    {
        if (on)
            lights |= VLIGHT_REVERSE_AUTO;
        else
            lights &= ~VLIGHT_REVERSE_AUTO;
    }
    void SetLightL(bool on)
    {
        if (lights & VLIGHT_LIGHT)
            return;
        if (on)
            lights |= VLIGHT_LIGHT_L;
        else
            lights &= ~VLIGHT_LIGHT_L;
        if (wake_up)
            wake_up(callback_context);
    }
    void SetLightR(bool on)
    {
        if (lights & VLIGHT_LIGHT)
            return;
        if (on)
            lights |= VLIGHT_LIGHT_R;
        else
            lights &= ~VLIGHT_LIGHT_R;
        if (wake_up)
            wake_up(callback_context);
    }
    // The bits 0x100 and 0x1000, the way 0x10 and 0x20 are bound to VLIGHT_LIGHT, bound to VLIGHT_BRAKE_AUTO and
    // VLIGHT_REVERSE_AUTO (the names are ours, by value): C_car::CarExplosion's
    void SetBrakeLight(bool on)
    {
        if (lights & VLIGHT_BRAKE_AUTO)
            return;
        if (on)
            lights |= VLIGHT_BRAKE;
        else
            lights &= ~VLIGHT_BRAKE;
        if (wake_up)
            wake_up(callback_context);
    }
    void SetReverseLight(bool on)
    {
        if (lights & VLIGHT_REVERSE_AUTO)
            return;
        if (on)
            lights |= VLIGHT_REVERSE;
        else
            lights &= ~VLIGHT_REVERSE;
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
    void SetAutoGearing(bool on)
    {
        auto_gearing = on;
    }
    // FUNCTION: GAME 0x4a9c10
    void SetHorn(bool on)
    {
        horn = on;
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
    // Whether either throttle is applied (the name is a guess)
    // FUNCTION: GAME 0x4a9c40
    bool IsPowerApplied() const
    {
        if (power_forward_applied != 0.0f || power_reverse_applied != 0.0f)
            return true;
        return false;
    }
    // FUNCTION: GAME 0x4a9c70
    const S_vector &GetModelRight() const
    {
        return model_right;
    }
    // FUNCTION: GAME 0x4a9c80
    const S_vector &GetModelUp() const
    {
        return model_up;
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
    void ExternalForce(const S_vector &force, const S_vector &pos, uint flags, const S_vector &axis_scale);
    void DoCollision(const void *other, float bounce, const S_vector &pos, const S_vector &normal,
                     const S_vector &move,
                     float unused);
    void GetRVelMassJ(const S_vector &pos, const S_vector &dir, S_vector *rvel, S_vector *point_vel, float *mass,
                      S_vector *rot_response);
    bool _GetMaxMomentByRot(float rot, float *moment, int gear, bool with_drag);
    // PS2's ComputeMass inlined
    void SetSeatMass(int seat, float mass);
    void ComputeMass(int num_seats, int num_ballast);
    uint CodePos(int bits, const S_vector &pos);
    S_vector DecodePos(int bits, uint code);
    uint CodeIndexDan(int index);
    int DecodeIndexDan(uint code);
    // PC only, C_car's recordings (the names are guesses): a deform zone's position packed by CodePos, and the
    // zone nearest to a packed position, of one DEFZONE_* type (0 any) and visible if asked, -1 for none
    uint CodeZonePos(int bits, int index);
    int FindZoneByPos(int bits, uint code, ushort type, bool visible_only);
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
    bool InitDeformGlassTexture(const char *glass_texture, const char *glass_alpha_texture);
    void InitDeform(bool init);
    void InitDamage();
    void Deform(const S_vector &pos, const S_vector &dir, float radius, float force, uint flags, const S_vector *p);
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
    float MotorForce(float dt, float throttle);
    float ComputeMoment(float rot, float throttle);
    // PS2's takes three floats
    void MotorRot(float dt, float moment);
    bool Engine(float dt, float force_f, float force_r);
    bool Move(float dt, float drag_force, float downforce_front, float downforce_rear, float force_f, float force_r);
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
    void SoundInit(char *name, I3D_sound **snd, uint flags, float near_range, float far_range, float mid,
                   float mid_vol, bool loop, bool at_smoke);
    void ReleaseSounds();

    // Our names are guesses after the members' uses. The vtable is at 0x0 (car 0x70).
    uint still_timer;                     // 0x4, the vtable at 0x0 (car 0x70)
    S_vector still_pos;                 // 0x8, the model's world position, GameInit's copy of model_pos
    // 0x14, Update's counter; a repairing Reset sets 30000, which only silences CrashTyreSnd
    ushort puncture_timer;
    float strip_speed;                   // 0x18, UpdateStrips moves the texture offsets by it (the name is a guess)
    float strip_u_l;                    // 0x1c, the left strips' texture offset (UpdateStrips)
    float strip_u_r;                    // 0x20, the right strips'
    float idle_throttle;                   // 0x24
    bool on_bridge;                    // 0x28
    float bump_factor;                   // 0x2c, tested only against 0, 1 from GameInit (the name is a guess)
    S_vector steer_point;                // 0x30
    bool steer_to_point;                    // 0x3c
    float grip_bonus;                   // 0x40, added to every wheel's grips in Move (the name is a guess)
    float power_boost;                   // 0x44, scales the drive forces and clutch_moment (the name is a guess)
    bool body_hit;                    // 0x48
    S_vector front_axle_pos;                // 0x4c
    S_vector rear_axle_pos;                // 0x58
    // 0x64 to 0x98, Engine's and Move's (Engine stores both shorts and passes the vectors' addresses on)
    ushort num_steps;                  // 0x64
    ushort step_index;                  // 0x66
    S_vector start_pos;                // 0x68
    S_vector start_dir;                // 0x74
    S_vector start_up;                // 0x80
    S_vector start_right;                // 0x8c
    bool has_roof;                       // 0x98, without it a hit on the roof kills the people (the name is a guess)
    bool has_strips;                       // 0x99
    // 0x9c and 0xa0, the masks of DoWheelsCollision's lines down, the collision tests' flags and flags2 (the moving
    // objects with a bit of the first left out, DYNCOLLF_*, the level's volumes with one of the second); 0xa4 and
    // 0xa8, BodyCollision's, for its boxes and spheres. The constructor sets them; C_car sets both flags2 to
    // COLF2_PLAYER_ONLY for a car the player doesn't drive, to 0 for the player's (the names are ours).
    int wheel_coll_flags;
    int wheel_coll_flags2;
    int body_coll_flags;
    int body_coll_flags2;
    I3D_frame *model_sector;                // 0xac, the model frame's parent, the sector it is in
    float lightness;                     // 0xb0
    uint lightness_timer;                      // 0xb4
    // 0xb8, 0 and 2 normal, 1 the mode where SetPower takes -1 to 1 and SetBrake and reverse refuse (the name is a
    // guess)
    int control_mode;
    bool handbrake_lock;                    // 0xbc (car 0x12c), C_sledovacka sets it for its cars (the name is a guess)
    int lock_count;                     // 0xc0 (PS2 0x51c), LockVehicle's count
    float lamp_full_force;                     // 0xc4
    float lamp_min_force;                     // 0xc8
    float lamp_max_energy;                     // 0xcc
    float lamp_break_energy;                     // 0xd0
    float lamp_absorb_pct;                     // 0xd4
    std::vector<S_STRIP> strips_l;      // 0xd8, the STRIPL* frames (InitRest)
    std::vector<S_STRIP> strips_r;      // 0xe8, the STRIPR* frames
    int damage_flags;                       // 0xf8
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
    bool own_body_material;                      // 0x13c, BodyCollision's own friction and bounce (the name is a guess)
    bool own_bumps;                      // 0x13d, Update takes the wheel's bump_* values (the name is a guess)
    int unknown_140;                      // 0x140, Update zeroes it, the save state keeps it; nothing reads it
    float side_force_max;                    // 0x144
    float brake_force_max;                    // 0x148, the braking the grip allows (the name is a guess)
    float forward_force_max;            // 0x14c, InitCar's sum of the wheels' forward forces (PS2's GetForwardForceMax)
    int unknown_150;                      // 0x150, GameInit zeroes it, the save state keeps it; nothing reads it
    bool handbrake_snd_played;                      // 0x154
    // GetVehicleSize's and GetVehiclePivotPos', each the false one first (PS2 0xc0 to 0xf0)
    S_vector vehicle_size;              // 0x158 (car 0x1c8)
    S_vector vehicle_size_2;            // 0x164 (car 0x1d4)
    S_vector pivot_pos;                 // 0x170 (car 0x1e0)
    S_vector pivot_pos_2;               // 0x17c (car 0x1ec)
    float skid_spin_speed;                    // 0x188
    float skid_spin_range;                    // 0x18c
    float skid_volume_rate;                    // 0x190
    float skid_volume;                    // 0x194
    float steering_linearity;                    // 0x198
    float clutch_linearity;                    // 0x19c, SetClutch's analog bend (the name is a guess)
    int unknown_1a0;                      // 0x1a0, only the save state copies it
    uint vehicle_flags;                 // 0x1a4 (car 0x214, PS2 0x5c8), VEHF_*
    uint rest_timer;                     // 0x1a8
    float motor_min_power_factor;                    // 0x1ac, DamageVehicle's floor (the name is a guess)
    float motor_power_factor;                    // 0x1b0
    float motor_energy;                    // 0x1b4
    float motor_max_energy;                    // 0x1b8
    float motor_absorb_pct;                    // 0x1bc
    float motor_full_force;                    // 0x1c0
    float motor_min_force;                    // 0x1c4
    float smoke_energy;                    // 0x1c8
    float heavy_smoke_energy;                    // 0x1cc, below it the heavy smoke starts (the name is a guess)
    float smoke_max_speed;                    // 0x1d0
    int smoke_particle;                      // 0x1d4, the particle table's entry of the engine's smoke
    int heavy_smoke_particle;                      // 0x1d8, the entry below heavy_smoke_energy (the name is a guess)
    int smoke_timer;                      // 0x1dc
    // 0x1e0, the SMOKE_MOTOR dummy's place in body_frame's space, zero without one (InitRest)
    S_vector smoke_pos;
    // 0x1ec to 0x1fc, the second part that takes damage (PS2 ShowCarEnergy's first): at 0 SetGear refuses and the
    // automatic shifting stops; 'gearbox' is a guess, the six names go together
    float gearbox_energy;                    // 0x1ec
    float gearbox_max_energy;                    // 0x1f0
    float gearbox_absorb_pct;                    // 0x1f4
    float gearbox_full_force;                    // 0x1f8
    float gearbox_min_force;                    // 0x1fc
    int gear_snd_index;                      // 0x200
    std::vector<S_DEFORM_ZONE> deform_zones_orig;              // 0x204, the deform zones as they were
    std::vector<S_DEFORM_ZONE> deform_zones;              // 0x214, the deform zones (CbEnumDeform's)
    int traction_control_gear;                      // 0x224, the drive stays in the grip from it (the name is a guess)
    bool antilock;                      // 0x228, each brake held below its grip: ABS (the name is a guess)
    bool stability_control;                      // 0x229, a sliding rear wheel releases the drive (the name is a guess)
    // 0x22c (car 0x29c, PS2's car 0x480), the vehicle's own moving collision, which C_human's car tests leave out
    // (the name is ours)
    tDynamicCollObject dyn_coll;
    tDynamicCollObject upper_coll;     // 0x274, another one
    int num_slaifs;                     // 0x2bc, the skid marks' pairs per wheel, 50 from the constructor (GameInit)
    bool has_driver;                    // 0x2c0 (car 0x330), C_car::SetDriver's (the name is ours, after it)
    S_vector unknown_2c4;                    // 0x2c4, the init's 0x610 to 0x618; nothing reads it
    float unknown_2d0;                    // 0x2d0, InitCar copies the init's 0x61c; nothing reads it
    S_vector head_pos;                  // 0x2d4 (car 0x344), the driver's head (GetHeadPos)
    bool model_rendered;                      // 0x2e0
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
    VEH_CALLBACK_SEAT callback_seat;                    // 0x304, Init calls it per SEAT* frame (the name is a guess)
    // 0x308 (car 0x378), what wakes the vehicle up (PS2's SetCallbackWU, C_car::Wake_Up)
    void (*wake_up)(const void *context);
    VEH_CALLBACK_CFB callback_CFB;        // 0x30c
    VEH_CALLBACK_CFW callback_CFW;        // 0x310
    VEH_CALLBACK_DVP callback_DVP;        // 0x314
    VEH_CALLBACK_VR callback_VR;          // 0x318
    VEH_CALLBACK_DYNCOLL callback_special_coll;                  // 0x31c, Init calls it for each SPECCOLL* frame
    S_vector model_pos;                 // 0x320, the model frame's position (InitRest, GameInit; the save state's)
    std::vector<S_AXLE> middle_axles;   // 0x32c, the AXIS0* axles (InitAxis)
    std::vector<S_AXLE> side_axles;     // 0x33c, the AXISL* and AXISR* axles
    I3D_model *model_frame;             // 0x34c (car 0x3bc), the frame whose world matrix model_matrix is
    float turn_radius;                    // 0x350
    float min_turn_radius;                    // 0x354
    S_vector velocity_dir;              // 0x358, velocity normalized (the impulses, the collisions, the resets)
    S_vector box_min;                    // 0x364
    S_vector box_max;                    // 0x370
    S_vector steering_wheel_dir;        // 0x37c, the SWHEEL frame's direction (InitRest)
    float top_gear_speed;                    // 0x388
    float body_friction;                    // 0x38c
    float body_bounce;                    // 0x390
    bool drive_wheel_grounded;                      // 0x394
    // 0x398 (car 0x408), the position most likely (the name is a guess): the point the car cameras look at, which the
    // chases measure their distances from, C_car::GetAIPos' stub's
    S_vector world_pos;
    float power_forward;                // 0x3a4, SetPower's throttle forward
    float power_reverse;                // 0x3a8, backward
    float power_efficiency;                    // 0x3ac, the init's power_pct / 100 (the name is a guess)
    float handbrake_force;                    // 0x3b0
    float handbrake_ramp_time;                    // 0x3b4
    float handbrake_timer;                    // 0x3b8
    float prev_power_forward;                    // 0x3bc
    float prev_power_reverse;                    // 0x3c0
    float brake_force;                    // 0x3c4
    float brake_ramp_time;                    // 0x3c8
    float brake_timer;                    // 0x3cc
    float downforce_front_coef;                    // 0x3d0
    float downforce_front_area;                    // 0x3d4
    float downforce_rear_coef;                    // 0x3d8
    float downforce_rear_area;                    // 0x3dc
    S_vector downforce_front_pos;                 // 0x3e0
    S_vector downforce_rear_pos;                 // 0x3ec
    S_vector center_of_mass;               // 0x3f8, a copy of empty_center_of_mass
    S_vector empty_center_of_mass;      // 0x404, the empty vehicle's (InitCar)
    S_vector weight_force;              // 0x410, (0, -mass * gravity, 0) (InitCar)
    float engine_inertia;                    // 0x41c
    // 0x420 (car 0x490), most likely the angular velocity (the name is a guess): the scripts' CAR_SETSPECCOLL zeroes it
    // with the velocity
    S_vector angular_velocity;
    float num_drive_wheels;                    // 0x42c
    // 0x430 and 0x431 (car 0x4a0 and 0x4a1, PS2 0x221c and 0x221d), PS2's C_Vehicle::Update passes them to HornSnd and
    // SirenSnd (the names are ours): the chases sound the horn, unless the siren is on
    bool horn;
    bool siren;
    // 0x432 (car 0x4a2), the sounds are on: EnableSounds sets it (turning them off first where it clears a set one),
    // C_game::TickCarSoundManager tests it (the name is ours, after EnableSounds)
    bool sounds_enabled;
    float handbrake_value;                    // 0x434
    S_vector inv_inertia;                    // 0x438
    S_vector empty_inv_inertia;         // 0x444, the empty vehicle's (InitCar, the init's 0x5c8 to 0x5d0 inverted)
    std::vector<S_EXHAUST> exhausts;    // 0x450, the EXHAUST* frames (Init)
    int exhaust_particle;                      // 0x460
    int exhaust_timer;                      // 0x464
    float max_speed;                    // 0x468, the init's 0x604, km/h to m/s (InitCar)
    float exhaust_speed_min;                    // 0x46c, the gas speed factor at idle (the name is a guess)
    float exhaust_speed_max;                    // 0x470, at max_rotations (the name is a guess)
    float moment_at_idle;                    // 0x474
    float moment_peak;                    // 0x478
    float moment_at_power;                    // 0x47c
    float moment_at_max;                    // 0x480
    float peak_start_rotations;                    // 0x484
    float peak_end_rotations;                    // 0x488
    float power_rotations;                    // 0x48c
    // 0x490 (car 0x500, PS2 0x229f), what C_human::Update copies from the camera's inside_view for the player's car
    bool inside_view;
    bool inside_sounds;                      // 0x491
    float reverse_timer;                    // 0x494
    float fuel_use_rate;                    // 0x498, Tick's fuel use (the name is a guess)
    float gravity;                      // 0x49c, the init's 0x114 (InitCar)
    float engine_load;                    // 0x4a0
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
    float unknown_4d0;                    // 0x4d0, nothing uses it
    float upshift_rotations[11];          // 0x4d4, by gear: Tick shifts up above [gear]; [0] unused
    float unknown_500;                    // 0x500, nothing uses it
    float downshift_rotations[11];        // 0x504, by gear: Tick shifts down below [gear]; [0] unused
    float engine_power;                    // 0x530
    uchar unknown_534[0x4];                    // 0x534, nothing uses it; not alignment: a float neighbour at each side
    float drag_coef;                    // 0x538
    float drag_area;                    // 0x53c
    float power_forward_applied;                  // 0x540 (car 0x5b0)
    float power_reverse_applied;                  // 0x544 (car 0x5b4)
    // 0x548 (car 0x5b8, PS2 0x80c), the engine's revolutions a second most likely (the name is a guess): GetRotations
    // gives 60 times it while the engine runs
    float rotations;
    float prev_rotations;                    // 0x54c, Tick stores rotations here; unread (the name is a guess)
    bool wheelspin;                      // 0x550
    float wheel_grip_moment;                    // 0x554, Move's sum of grip_long * radius (the name is a guess)
    float unknown_558;                    // 0x558, InitCar stores min_rotations * 0.5; nothing reads it
    int gear;                           // 0x55c (car 0x5cc, PS2's car 0x89c), TachometrSetGear's (the name is ours)
    int wanted_gear;                      // 0x560
    float power_rotations_init;                    // 0x564, the init's power_rotations per second (the name is a guess)
    int num_gears;                      // 0x568, the highest gear, SetGear's limit (InitCar)
    float reverse_gear_ratio;           // 0x56c, the init's 0x50 (InitCar)
    // 0x570 (car 0x5e0), the gears' ratios, indexed by gear, the first a copy of the second (SetGear divides the new
    // gear's by the current one's; InitCar fills them)
    float gear_ratios[11];
    float speed;                        // 0x59c (car 0x60c), in m/s: velocity's magnitude (SetVelocity)
    float prev_speed;                    // 0x5a0
    float roll_speed;                    // 0x5a4
    float prev_roll_speed;                    // 0x5a8, Tick copies roll_speed here; unread (the name is a guess)
    float drive_wheel_circumference;                    // 0x5ac
    float drive_wheel_radius;                    // 0x5b0
    float step_distance;                    // 0x5b4
    float brake_value;                    // 0x5b8
    float engine_braking;                    // 0x5bc
    float clutch_slip_rotations;                    // 0x5c0, below it the clutch slips (the name is a guess)
    float clutch_bite_rotations;                    // 0x5c4, the clutch engages from it (the name is a guess)
    float clutch_full_rotations;                    // 0x5c8, where it is fully engaged (the name is a guess)
    float slip_engagement;                    // 0x5cc, the engagement at the slip's start (the name is a guess)
    float clutch_moment;                    // 0x5d0, with the engagement it limits the drive (the name is a guess)
    float clutch_engage_rate;                    // 0x5d4
    float clutch_disengage_rate;                    // 0x5d8
    float clutch_engagement;                    // 0x5dc
    float clutch_value;                    // 0x5e0
    float clutch_smoothed;                    // 0x5e4
    int gear_flags;                      // 0x5e8
    // 0x5ec (car 0x65c), the engine's lowest revolutions a second (the name is a guess): the init's per minute over
    // 60; the gears' shift points and C_car_ex's shaking run from it up to max_rotations
    float min_rotations;
    bool engine_stalled;                      // 0x5f0
    // 0x5f4 (car 0x664), the mass most likely (the name is a guess): C_game::ScratchAdd divides a hit's force by it
    // where it is above 1
    float mass;
    float empty_mass;                   // 0x5f8, the init's mass in kg, which mass starts from (InitCar)
    float center_of_mass_frac_x;                    // 0x5fc
    float center_of_mass_frac_y;                    // 0x600
    float center_of_mass_frac_z;                    // 0x604
    float steer_max_slow;                    // 0x608
    float steer_max_fast;                    // 0x60c
    // 0x610 (car 0x680) and 0x628 (car 0x698), the steering's limit and angle most likely (the names are guesses):
    // C_game::TickDriverMan turns the driver's steering wheel by their ratio
    float steer_max;
    float steer_speed_slow;                    // 0x614
    float steer_back_speed_slow;                    // 0x618
    float steer_speed_fast;                    // 0x61c
    float steer_back_speed_fast;                    // 0x620
    float steer_target;                    // 0x624
    float steer;                        // 0x628
    float steer_diff_max;                    // 0x62c, steer_diff at full lock (the name is a guess)
    uchar unknown_630[0x4];                    // 0x630, nothing uses it; not alignment: a float neighbour at each side
    float steer_diff;                    // 0x634, the inner front wheel's offset (the name is a guess)
    bool engine_starting;                      // 0x638
    float load_moment_min;                    // 0x63c, engine_load is 0 below this moment (the name is a guess)
    float load_moment_max;                    // 0x640, engine_load is 1 at this moment (the name is a guess)
    float load_rise_rate;                    // 0x644
    float load_fall_rate;                    // 0x648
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
    I3D_sound *unknown_6b4;               // 0x6b4, sound_names_a[6]'s: loaded and released, never played
    I3D_sound *wheel_snd_a;               // 0x6b8
    I3D_sound *tyre_break_snd_a;               // 0x6bc
    I3D_sound *crash_snd_1_a[4];            // 0x6c0
    I3D_sound *crash_snd_2_a[4];            // 0x6d0
    I3D_sound *door_open_snd_a;               // 0x6e0
    I3D_sound *door_close_snd_a;               // 0x6e4
    I3D_sound *puncture_snd_a;               // 0x6e8
    S_CAR_SND_CURVES_F curves_a[2];     // 0x6ec
    S_CAR_SND_CURVES curves_a2;         // 0x83c
    float idle_rotations_max_a;                    // 0x8dc
    float idle_rotations_min_a;                    // 0x8e0
    float idle_volume_a;                    // 0x8e4
    float environment_pitch_min_a;                    // 0x8e8
    float environment_pitch_max_a;                    // 0x8ec
    float environment_speed_min_a;                    // 0x8f0
    float environment_speed_max_a;                    // 0x8f4
    float environment_speed_full_a;                    // 0x8f8
    float environment_volume_a;                    // 0x8fc, the init's, 0 to 1; nothing reads it (the name is a guess)
    float puncture_pitch_min_a;                    // 0x900
    float puncture_pitch_max_a;                    // 0x904
    float puncture_speed_min_a;                    // 0x908
    float puncture_speed_max_a;                    // 0x90c
    float puncture_speed_full_a;                    // 0x910
    float puncture_volume_a;                    // 0x914, InitCar sets 1; nothing reads it (the name is a guess)
    float crash_forces_a[4];                 // 0x918
    uchar crash_airborne_a[4];          // 0x928, CrashSnd skips a level with it (the name is a guess)
    I3D_sound *engine_switch_snd_b[2];            // 0x92c
    I3D_sound *engine_nfs_snd_b;               // 0x934
    I3D_sound *engine_ai_snd_b;               // 0x938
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
    I3D_sound *unknown_998;               // 0x998, sound_names_b[6]'s: loaded and released, never played
    I3D_sound *wheel_snd_b;               // 0x99c
    I3D_sound *tyre_break_snd_b;               // 0x9a0
    I3D_sound *crash_snd_1_b[4];            // 0x9a4
    I3D_sound *crash_snd_2_b[4];            // 0x9b4
    I3D_sound *door_open_snd_b;               // 0x9c4
    I3D_sound *door_close_snd_b;               // 0x9c8
    I3D_sound *puncture_snd_b;               // 0x9cc
    float engine_ai_pitch_min_b;                    // 0x9d0
    float engine_ai_pitch_max_b;                    // 0x9d4
    float engine_ai_rotations_full_b;                    // 0x9d8
    float engine_ai_volume_b;                    // 0x9dc
    S_CAR_SND_CURVES_F curves_b[2];     // 0x9e0
    S_CAR_SND_CURVES curves_b2;         // 0xb30
    float idle_rotations_max_b;                    // 0xbd0
    float idle_rotations_min_b;                    // 0xbd4
    float idle_volume_b;                    // 0xbd8
    float environment_pitch_min_b;                    // 0xbdc
    float environment_pitch_max_b;                    // 0xbe0
    float environment_speed_min_b;                    // 0xbe4
    float environment_speed_max_b;                    // 0xbe8
    float environment_speed_full_b;                    // 0xbec
    float environment_volume_b;                    // 0xbf0, the second set's (the name is a guess)
    float puncture_pitch_min_b;                    // 0xbf4
    float puncture_pitch_max_b;                    // 0xbf8
    float puncture_speed_min_b;                    // 0xbfc
    float puncture_speed_max_b;                    // 0xc00
    float puncture_speed_full_b;                    // 0xc04
    float puncture_volume_b;                    // 0xc08, the second set's (the name is a guess)
    float crash_forces_b[4];                 // 0xc0c
    uchar crash_airborne_b[4];                 // 0xc1c, the second set's (the name is a guess)
    float start_timer;                  // 0xc20, a start-up timer: 5000 from an immediate SetEngineOn
    float cut_time;                    // 0xc24, SetCutTime's, in seconds: 0.028 from the constructor
    I3D_frame *steering_wheel;               // 0xc28
    // 0xc2c (car 0xc9c, PS2 0x2247), the engine runs (the name is ours): PS2's SetEngineOn sets it, SetPower,
    // MotorForce and the engine's sounds test it; the chases count the time a car with it stands
    bool engine_on;
    float tank_fuel;                    // 0xc30 (car 0xca0, PS2 0xf04), SetFuel's store
    S_wheel *wheel_list;                // 0xc34, the WH* frames' wheels, CbEnumObj's list (Init)
    S_wheel **wheels;                   // 0xc38 (car 0xca8)
    S_vector model_dir;               // 0xc3c (car 0xcac), a direction the chases compare theirs with
    S_vector model_right;               // 0xc48 (car 0xcb8), the chases look 5 m along it for room at the target's side
    // 0xc54 (car 0xcc4), the car's up axis most likely (the name is a guess): the camera's right is the direction
    // crossed with it, and the chases take the car for overturned once it is 0.52 off the world's
    S_vector model_up;
    // 0xc60 (car 0xcd0, PS2 0x2248), most likely a request to wake the vehicle up (the name is a guess): set by
    // SetEnterProtect1 and, on PS2, by SetOwner, SetSeatMass, ExternalImpuls, ExternalForce, the collisions and
    // CalmVehicle; PS2's Tick sets the vehicle's flags' 1 with it
    bool wake_request;
    // 0xc64 (car 0xcd4), the angle between the velocity and the car's direction most likely (the name is a guess):
    // below pi/2 the car goes forward
    float velocity_angle;
    int detail_flags;                    // 0xc68 (car 0xcd8, PS2 0xf94), -1 from the chases' SaveGameLoad
    int old_detail_flags;                      // 0xc6c
    int init_flags;                      // 0xc70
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
    S_matrix model_rot_matrix;               // 0xd68
    S_matrix inv_model_rot_matrix;               // 0xda8
    S_matrix start_matrix;               // 0xde8
    S_matrix start_inv_matrix;               // 0xe28
    I3D_frame *body_frame;                    // 0xe68
    // 0xe6c, the S_CARINIT InitCar took (GetInit copies it out; the name is a guess)
    S_CARINIT init;
    S_vector velocity;                  // 0x1f90 (car 0x2000), speed's vector (SetVelocity)
    // 0x1f9c (car 0x200c, PS2 0x21b8), the engine's highest revolutions a second most likely, the tachometer's full
    // scale (the name is a guess)
    float max_rotations;
    float tank_size;                    // 0x1fa0 (car 0x2010, PS2 0x21bc), SetFuel's upper bound
    float odometer;                     // 0x1fa4 (car 0x2014, PS2 0x21c0), the tachometer's (the name is ours)
    bool motor_cut;                  // 0x1fa8, C_car::AI sets it in CAR_BREAKMOTOR's stutter (the name is a guess)
    bool motor_cut_engine_on;                  // 0x1fa9, Tick keeps engine_on in it meanwhile (the name is a guess)
    bool special_dynamic_colls;         // 0x1faa (car 0x201a, PS2 0x224b), SetSpecialDynamicColls'
    bool dynamic_colls_on;              // 0x1fab (car 0x201b), SetDynamicCollsOn's first flag
    bool upper_coll_on;                  // 0x1fac (car 0x201c), its second
    std::vector<S_vector> special_coll_boxes; // 0x1fb0, the SPECCOLL* frames' boxes, min and max (Init)
    std::vector<S_unknown_1fc0> unknown_1fc0;            // 0x1fc0, unused: only its constructor and destructor run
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
    // in world space, times model_matrix (C_car::GetAIPos, which returns the first for true; racing takes -z of the
    // front one as the car's length behind it; front and back are guesses)
    S_vector ai_point_front;              // 0x2010 (car 0x2080), AI00's
    S_vector ai_point_back;              // 0x201c (car 0x208c), AI01's
    S_vector ai_point_front_world;              // 0x2028 (car 0x2098)
    S_vector ai_point_back_world;              // 0x2034 (car 0x20a4)

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    void SetSteerPoint(const S_vector &value)
    {
        steer_point = value;
    }
    void SetSteerToPoint(bool b)
    {
        steer_to_point = b;
    }
    void SetWheelCollFlags2(int value)
    {
        wheel_coll_flags2 = value;
    }
    void SetBodyCollFlags2(int value)
    {
        body_coll_flags2 = value;
    }
    void SetHandbrakeLock(bool b)
    {
        handbrake_lock = b;
    }
    tDynamicCollObject &GetDynColl()
    {
        return dyn_coll;
    }
    const float &GetMinTurnRadius() const
    {
        return min_turn_radius;
    }
    const S_vector &GetVehiclePos() const
    {
        return world_pos;
    }
    const S_vector &GetAngularVelocity() const
    {
        return angular_velocity;
    }
    void SetSiren(bool b)
    {
        siren = b;
    }
    void SetInsideView(bool b)
    {
        inside_view = b;
    }
    const float &GetSpeedLimit() const
    {
        return speed_limit;
    }
    void SetAnalogSteer(bool b)
    {
        analog_steer = b;
    }
    void SetAnalogPower(bool b)
    {
        analog_power = b;
    }
    void SetAnalogBrake(bool b)
    {
        analog_brake = b;
    }
    void SetAnalogClutch(bool b)
    {
        analog_clutch = b;
    }
    const int &GetGear() const
    {
        return gear;
    }
    float GetSteer() const
    {
        return steer;
    }
    S_wheel **GetWheels() const
    {
        return wheels;
    }
    const S_vector &GetModelDir() const
    {
        return model_dir;
    }
    float GetVelocityAngle() const
    {
        return velocity_angle;
    }
    void SetInitFlags(int value)
    {
        init_flags = value;
    }
    const void *GetCallbackContext() const
    {
        return callback_context;
    }
    const std::vector<S_vehicle_seat> &GetSeats() const
    {
        return seats;
    }
    const S_matrix &GetModelMatrix() const
    {
        return model_matrix;
    }
    const S_vector &GetAiPointFront() const
    {
        return ai_point_front;
    }
};

// The tables' vector helpers the loaders and the Set functions call out of line: each push_back's insert(P, n, x) and
// the parts of it the inlined copies call. The size, copy, fill and construct helpers have a copy for each element
// size, so the linker folded them with other vectors' of that size; the original kept other files' copies of most.
// TEMPLATE: GAME 0x42d1f0
// ?insert@?$vector@US_VEH_PARTICLE@@V?$allocator@US_VEH_PARTICLE@@@std@@@std@@QAEXPAUS_VEH_PARTICLE@@IABU3@@Z

// TEMPLATE: GAME 0x42d510
// ?insert@?$vector@US_VEH_MATERIAL@@V?$allocator@US_VEH_MATERIAL@@@std@@@std@@QAEXPAUS_VEH_MATERIAL@@IABU3@@Z

// TEMPLATE: GAME 0x42d800
// ?insert@?$vector@US_npc_kill_event@C_game@@V?$allocator@US_npc_kill_event@C_game@@@std@@@std@@QAEXPAUS_npc_kill_event@C_game@@IABU34@@Z

// TEMPLATE: GAME 0x42de10
// ?insert@?$vector@US_SRFC@@V?$allocator@US_SRFC@@@std@@@std@@QAEXPAUS_SRFC@@IABU3@@Z

// TEMPLATE: GAME 0x42e140
// ?size@?$vector@UG_MIIntroSubtitles@@V?$allocator@UG_MIIntroSubtitles@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x4d2010
// ?size@?$vector@US_SRFC@@V?$allocator@US_SRFC@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x4d2aa0
// ?_Ufill@?$vector@US_seagull@@V?$allocator@US_seagull@@@std@@@std@@IAEXPAUS_seagull@@IABU3@@Z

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
// ?insert@?$vector@UI3D_vertex@@V?$allocator@UI3D_vertex@@@std@@@std@@QAEXPAUI3D_vertex@@IABU3@@Z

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
// ?erase@?$vector@US_BRIDGE@C_traffic_car@@V?$allocator@US_BRIDGE@C_traffic_car@@@std@@@std@@QAEPAUS_BRIDGE@C_traffic_car@@PAU34@0@Z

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
// ?_Ucopy@?$vector@US_VEH_PARTICLE@@V?$allocator@US_VEH_PARTICLE@@@std@@@std@@IAEPAUS_VEH_PARTICLE@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x604da0
// ?_Ufill@?$vector@UG_MIIntroSubtitles@@V?$allocator@UG_MIIntroSubtitles@@@std@@@std@@IAEXPAUG_MIIntroSubtitles@@IABU3@@Z

// The guard the destructors of C_Vehicle.cpp's static vectors test and set (0x63d9c0), a bit each, as our PDB names it.
// Four .CRT$XCU entries have the name too, C_effects.cpp's (0x62e08c), C_cutscene_records.cpp's (0x62e288),
// g_colls.cpp's (0x62e2a0) and g_shot.cpp's (0x62e2a8), and reccmp pairs globals of one name in address order, so all
// five are annotated: the names hold while no other object has a $S28
// GLOBAL: GAME 0x62e08c
// $S28

// GLOBAL: GAME 0x62e288
// $S28

// GLOBAL: GAME 0x62e2a0
// $S28

// GLOBAL: GAME 0x62e2a8
// $S28

// GLOBAL: GAME 0x63d9c0
// $S28

// The guard of BodyCollision's statics (C_Vehicle_kernel.cpp, 0x63da0c), as our PDB names it. Seven .CRT$XCU entries
// have the name too, C_dyn_object.cpp's (0x62e034), C_effects.cpp's (0x62e088), console.cpp's (0x62e14c),
// jp_ai_checkbuild.cpp's (0x62e160), C_recorder.cpp's (0x62e238), unnamed_114.cpp's (0x62e3c8) and unnamed_115.cpp's
// (0x62e3d0), and reccmp pairs globals of one name in address order, so all eight are annotated: the names hold while
// no other object has a $S23
// GLOBAL: GAME 0x62e034
// $S23

// GLOBAL: GAME 0x62e088
// $S23

// GLOBAL: GAME 0x62e14c
// $S23

// GLOBAL: GAME 0x62e160
// $S23

// GLOBAL: GAME 0x62e238
// $S23

// GLOBAL: GAME 0x62e3c8
// $S23

// GLOBAL: GAME 0x62e3d0
// $S23

// GLOBAL: GAME 0x63da0c
// S23
