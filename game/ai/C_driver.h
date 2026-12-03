#pragma once

#include "Main.h"

#include <vector>

#include "collision/g_colls.h"

#include "I3D/I3d_math.h"

// A path's crossing the driver keeps locked (PS2 S_LOCKCROSS, C_driver's std::vector of them), 0x22 bytes: the lanes it
// holds, as counts it added to the lanes' S_road_lanes::S_lane::count (the names are ours)
struct S_LOCKCROSS
{
    uchar first[4][4];                  // 0x0, per road and lane of the crossing: ClearBlocking takes count[1] down
    uchar second[4][4];                 // 0x10, likewise count[0]
    ushort crossing;                    // 0x20, the crossing (an index of C_roads::crossings)
};

// C_driver::unknown_19c's bits (the names by value where the meaning isn't known)
#define DRIVER19C_UNKNOWN_1 0x1          // Tick backs out in reverse until the car faces the path again
#define DRIVER19C_UNKNOWN_2 0x2          // the traffic's change of lane waits while it is set
// OptimizeNextCheckpoints sets it for a node to skip, NevimJakToNazvat goes on past the node
#define DRIVER19C_SKIP_NODE 0x4
// Set where a lane change the traffic's AI marked (DRIVER1D8_UNKNOWN_2) ends: Tick stops the car there, its engine off
#define DRIVER19C_UNKNOWN_8 0x8
#define DRIVER19C_UNKNOWN_10 0x10        // AddCarMoveTo's straight to the place; Tick backs to the node it inserted
// The turn the traffic's car signals ahead (DRIVER19C_TURN_LEFT and DRIVER19C_TURN_RIGHT shifted down; the names are
// ours): Tick switches the indicator on within 30 m of it
#define DRIVER19C_SIGNAL_LEFT 0x100
#define DRIVER19C_SIGNAL_RIGHT 0x200
#define DRIVER19C_UNKNOWN_1000 0x1000
#define DRIVER19C_UNKNOWN_10000 0x10000  // the traffic's AI tests it before it counts the car's lane again
// The turn the traffic's car signals at the path's end (the names are ours): ActivateElems and PrepareNextDir set one
// and clear the other, left for the lane 0, right for the rightmost; shifted down they are the car's indicators
#define DRIVER19C_TURN_LEFT 0x1000000
#define DRIVER19C_TURN_RIGHT 0x2000000
// A car is in the way (blocking_car): TickDriver drives around it; VypicujMiToyotu clears it where it forgets the
// car or unknown_1a4 (the name is ours)
#define DRIVER19C_BLOCKED 0x40000000
// The car in the way comes towards the car (PredvidaciKolize; the name is ours): the traffic's driver flashes the
// lights, sounds the horn and waits
#define DRIVER19C_ONCOMING 0x80000000

// C_driver::unknown_1d8's bits: 2 the traffic's AI sets on a car that changes lane; and flags' bits, 2 at which its
// path's locks are given back (the names by value)
#define DRIVER1D8_UNKNOWN_1 0x1
#define DRIVER1D8_UNKNOWN_2 0x2
#define DRIVER_FLAGS_UNKNOWN_1 0x1
#define DRIVER_FLAGS_UNKNOWN_2 0x2
#define DRIVER_FLAGS_UNKNOWN_1000 0x1000          // the car in the way is the one the driver chases (chased)
#define DRIVER_FLAGS_UNKNOWN_10000000 0x10000000  // Tick inserted nodes to back out by (inserted_node)

class C_actor;
class C_car;

struct S_road_lanes;

// A pattern of the lights' or the horn's flashes the driver plays (the names are ours): Tick fills it with random
// times in ms, DoLights and DoSounds play it, the lights or the horn on for on[i] and off for off[i], count times,
// then a wait of limit. The lights' is 0x1c bytes, the horn's 0x14
struct S_DRIVER_FLASH_LIGHTS
{
    ushort on[6];                       // 0x0
    ushort off[6];                      // 0xc
    ushort count;                       // 0x18
    ushort limit;                       // 0x1a
};

struct S_DRIVER_FLASH_HORN
{
    ushort on[4];                       // 0x0
    ushort off[4];                      // 0x8
    ushort count;                       // 0x10
    ushort limit;                       // 0x12
};

// C_driver::signals' bits (the names are ours): what DoLights and DoSounds do with the car
#define DRIVER_SIGNAL_LEFT 0x1          // the left indicator (from DRIVER19C_SIGNAL_LEFT, or a lane change's)
#define DRIVER_SIGNAL_RIGHT 0x2         // the right one
#define DRIVER_SIGNAL_BRAKE 0x100       // the brake lights, half a second longer than the brake
#define DRIVER_SIGNAL_FLASH 0x1000000   // the lights flash by lights_flash
#define DRIVER_SIGNAL_HORN 0x2000000    // the horn sounds by horn_flash

// A node of a driver's path (PS2 S_car_node), 0x70 bytes (PS2's 0x90): the chases clear it with memset. pos holds the
// node's position on each lane of its road it can be driven on (num_lanes of them; the first one also where the road
// has no lanes, and the only one the chases set), distance and lane the same lanes' (PS2's four vectors of 0x10 bytes,
// four floats and four bytes likewise)
struct S_car_node
{
    S_vector pos[4];                    // 0x0
    float distance[4];                  // 0x30, from the previous node's position on each lane (the name is ours)
    uchar lane[4];                      // 0x40, the road's lane of each position, an index of S_road_lanes::lane
    uchar cur_lane;                     // 0x44, an index of pos, the lane the car drives on (the name is ours)
    uchar num_lanes;                    // 0x45, the count of pos (the name is ours)
    uchar num_type2;                    // 0x46, of those the lanes of type 2 (the name is ours)
    // 0x48, the speed to drive at, in m/s: the road's (S_road_crossing::speed), the chases' 1000 for none (the name is
    // ours)
    float speed;
    float reach_radius;                   // 0x4c
    float turn_radius;                   // 0x50
    bool unknown_54;                    // 0x54
    uchar unknown_55[3];                // 0x55
    // 0x58 and 0x5c, the counts of the lane the node's road leaves the crossing by (S_road_lanes::S_lane::count[1] and
    // [0]), which PrepareNextDir and ActivateElems set (the names are ours)
    uchar *unknown_58;
    uchar *unknown_5c;
    ushort road_node;                   // 0x60, a node of C_roads (the name is ours)
    // 0x64, the road's lanes from the last road node before it towards the next (PreparePath's; the name is ours)
    S_road_lanes *lanes;
    // 0x68, the semaphore phase the node waits at, one of C_game's two or a bridge's (C_sledovacka::Tick takes a car
    // stopped at a light other than green for waiting there; the name is ours)
    int *semaphore_phase;
    // 0x6c, RecompilePath's: the positions are final (a road node's, or a crossing's once moved; the name is ours)
    bool fixed;
};

// The AI that drives a car (PS2 C_driver, C_driver.cpp; the PC's file is the one at 0x43bd90-0x4435ac, which starts
// with its constructor), 0x29c bytes: the traffic's cars, the chases' and the races' each have one. The layout is from
// the file's accesses and the constructors; PS2's members are in another order, its offsets in the comments where the
// constructors pair them. The names are ours.
class C_driver
{
public:
    // 0x0 (PS2 0x120, a gif::vector): the course of the next seconds as spheres, which PredvidaciKolize tests the car
    // in the way against
    std::vector<g_collision::gcol_CurveSphereStruct> curve;
    C_car *car;                         // 0x10 (PS2 0x12c)
    float least_brake_share;            // 0x14 (PS2 0x130), 0.4: brake_force's share for least_brake_force
    float brake_share;                  // 0x18 (PS2 0x134), 0.7: brake_force's share for braking_force
    // 0x1c and 0x28, the points the spheres probing for walls start from, in the car's space (SetCar's: half its width
    // and height, at its front and its back less probe_radius, from its pivot)
    S_vector front_probe;
    S_vector rear_probe;
    float probe_radius;                 // 0x34, the vehicle's smallest size times 0.7
    float unknown_38;                   // 0x38, TakNaCemToUbrzdim's time to stop, MinV's distance to the node
    float brake_distance;               // 0x3c, TakNaCemToUbrzdim's
    S_vector hit_pos;                   // 0x40, where IsPossibleCollAll found something in the way
    S_vector look_ahead;                // 0x4c, PredvidaciKolize's: the direction of travel times the look ahead
    S_vector look_from;                 // 0x58, and where it starts
    uint num_nodes;                     // 0x64, Tick's path.size()
    int following_node;                 // 0x68, next_node + 1, wrapped to 0
    S_vector target_pos;                // 0x6c, the position driven to
    uint inserted_node;                 // 0x78, the node Tick inserted to back out by
    float unknown_7c;                   // 0x7c (PS2 0x150), 1; the races' car's unknown_20d8 while it is rendered
    float unknown_80;                   // 0x80 (PS2 0x154), likewise while it isn't
    float power_factor;                 // 0x84 (PS2 0x164), 1; the chases' factor
    S_vector to_target;                 // 0x88, target_pos - car_pos, which the helpers shorten or zero
    uchar unknown_94[0xc];              // 0x94
    S_vector forward;                   // 0xa0, the car's dir
    S_vector side;                      // 0xac, the car's unknown_c48
    S_vector up;                        // 0xb8, the car's up
    S_vector car_pos;                   // 0xc4, C_car::GetAIPos's
    S_vector steer_dir;                 // 0xd0, to_target across up: the steering's direction
    float brake;                        // 0xdc, C_Vehicle::SetBrake's
    S_vector curve_point;               // 0xe0, SnizRychlostVzatacce's point at the turn's radius on the target's side
    // 0xec to 0x100, FillStartValues' forces (C_Vehicle's; the names are guesses): brake_force is forward_force
    // clamped below 0.9 of grip and unknown_100, at least 1, braking_force and least_brake_force its shares
    // (UtekloPraseZase brakes with braking_force and not below least_brake_force), grip what MinV and
    // SnizRychlostVzatacce take the curves' speeds from
    float brake_force;
    float braking_force;
    float least_brake_force;
    float forward_force;
    float grip;
    float unknown_100;
    float throttle;                     // 0x104, 1, 0 where the driver waits: the power is power_factor * throttle
    int brake_node;                     // 0x108, LastRouteInBrakePath's last node within brake_path
    S_vector last_look_ahead;           // 0x10c (PS2 0xf0), PredvidaciKolize's last look_ahead
    S_vector last_look_from;            // 0x118, and look_from
    // From 0x124 to 0x218 what the chases' saved game keeps of the driver (C_sledovacka::SaveGameSave), each member by
    // its size there; the flash patterns are copied whole
    S_vector prev_pos;                  // 0x124, the previous node's position on its lane
    S_DRIVER_FLASH_LIGHTS lights_flash; // 0x130, DoLights'
    S_DRIVER_FLASH_HORN horn_flash;     // 0x14c, DoSounds'
    std::vector<S_car_node> path;       // 0x160 (PS2 0x1bc, a gif::vector)
    uint next_node;                     // 0x170, the node of path the car drives to
    int prev_node;                      // 0x174, next_node - 1, wrapped
    bool unknown_178;                   // 0x178, the traffic's AI recomputes the path where it is set
    float speed_limit;                  // 0x17c (PS2 0x1d0), 17; C_Vehicle::SetSpeedLimit's
    int unknown_180;                    // 0x180
    int unknown_184;                    // 0x184
    ushort unknown_188;                 // 0x188
    ushort unknown_18a;                 // 0x18a
    ushort unknown_18c;                 // 0x18c
    S_vector2 unknown_190;              // 0x190, the direction of the path's last road (ActivateElems, AI)
    uchar unknown_198[4];               // 0x198
    uint unknown_19c;                   // 0x19c (PS2 0x1e8), DRIVER19C_* bits
    // 0x1a0, the car in the way (DRIVER19C_BLOCKED), and 0x1a4 an actor C_sledovacka::VypicujMiToyotu forgets as it
    // does the car (clearing DRIVER19C_BLOCKED)
    C_car *blocking_car;
    C_actor *unknown_1a4;
    uchar unknown_1a8[4];               // 0x1a8
    std::vector<S_LOCKCROSS> lock_crosses;  // 0x1ac (PS2 0x1f8)
    int tolerance_node;                 // 0x1bc, the last node within brake_distance and a tolerance
    float max_speed;                    // 0x1c0, MinV's: the least of the nodes' speeds and the curves' (m/s)
    int unknown_1c4;                    // 0x1c4 (PS2 0x20c)
    // 0x1c8 to 0x1d0 (PS2 0x210-0x218), the traffic's factor of the nodes' speeds, 0.65 to 1, drawn again every
    // speed_factor_period ms (5000; ActivateElems: 3000 to 10999), and the time since
    float speed_factor;
    float speed_factor_period;
    float speed_factor_time;
    // 0x1d4 (PS2 0x21c, which PS2's constructor sets to 80), 30 from the constructor and Reset, at least 25 where the
    // traffic's AI and NevimJakToNazvat draw it
    float lane_change_distance;
    int unknown_1d8;                    // 0x1d8 (PS2 0x220), DRIVER1D8_* bits
    uint flags;                         // 0x1dc (PS2 0x224), DRIVER_FLAGS_* bits
    float steer;                        // 0x1e0 (PS2 0x228), Zatoc's, -1 to 1: C_Vehicle::SetSteer's
    uint signals;                       // 0x1e4 (PS2 0x22c), DRIVER_SIGNAL_* bits
    uint stopped_time;                  // 0x1e8 (PS2 0x230), ms since the brake was last on
    uint flash_time;                    // 0x1ec (PS2 0x234), lights_flash's time and its index
    ushort flash_index;                 // 0x1f0 (PS2 0x306)
    uint horn_time;                     // 0x1f4, horn_flash's time and index
    ushort horn_index;                  // 0x1f8
    // 0x1fc and 0x200 (PS2 0x23c and 0x240), actors or 1 (the chases' saved game and VypicujMiToyotu take values above
    // 1 for actors): PredvidaciKolize ignores them in its way
    C_actor *unknown_1fc;
    C_actor *unknown_200;
    C_actor *chased;                    // 0x204 (PS2 0x244), the chases' chased car (DRIVER_FLAGS_UNKNOWN_1000)
    int mode;                           // 0x208 (PS2 0x248), Tick's: 0 the traffic, 1 the chases, 2 the races
    uint clear_time;                    // 0x20c (PS2 0x24c), 2000; ms since a wall was last ahead
    float brake_path;                   // 0x210 (PS2 0x250), brake_distance followed (MinSOld)
    bool follow_path;                   // 0x214 (PS2 0x311), true: the chases' path is followed while it is set
    float end_speed;                    // 0x218 (PS2 0x254), max_speed at the path's last node
    // 0x21c (PS2 0x258), 1: Tick adds its time, and the car has power while it is above 0 (DRIVER19C_ONCOMING's wait
    // sets it below)
    int drive_time;
    uint moving_time;                   // 0x220 (PS2 0x25c), ms the car went on along its path
    int stop_node;                      // 0x224 (PS2 0x260), the node the car waits at, -1 for none
    uchar unknown_228[0x70];            // 0x228 (PS2 0x270, an S_car_node there)
    bool road_speeds;                   // 0x298 (PS2 0x310), MinV takes the roads' speeds where it is set

    // PS2's functions in PS2's (and the PC's) order
    C_driver();
    // Not virtual: the chases delete their drivers through it
    ~C_driver();
    void ComputeRadius(int from, int to);
    void Reset();
    void SetCar(C_car *car);
    bool Tick(uint time);
    void FillStartValues(int time, bool first);
    void OptimizeNextCheckpoints();
    void NevimJakToNazvat();
    void TakNaCemToUbrzdim();
    void LastRouteInBrakePathPlusToleranciaLaskaASvoboda(float tolerance);
    void MinSOld(float s);
    float LastRouteInBrakePath();
    void MinV();
    void PathCorrection();
    void PrejezdZPruhuDoPruhuAParkovani();
    void PredvidaciKoulePripPrejezduMeziPruhy();
    void PredvidaciKolize(float time);
    bool SnizRychlostVzatacce();
    void UtekloPraseZase();
    void Zatoc();
    void DoLights(uint time, float braking);
    void DoSounds(uint time);
};

// The path's vector helpers C_sledovacka::Tick calls out of line (that file's copies but insert(P, n, x), this
// file's): operator[], push_back's insert(P, x), clear's erase and the copy of erase's inlined body
// TEMPLATE: GAME 0x4a99a0
// ??A?$vector@US_car_node@@V?$allocator@US_car_node@@@std@@@std@@QAEAAUS_car_node@@I@Z

// TEMPLATE: GAME 0x4a99c0
// ?insert@?$vector@US_car_node@@V?$allocator@US_car_node@@@std@@@std@@QAEPAUS_car_node@@PAU3@ABU3@@Z

// TEMPLATE: GAME 0x4a9ec0
// ?erase@?$vector@US_car_node@@V?$allocator@US_car_node@@@std@@@std@@QAEPAUS_car_node@@PAU3@0@Z

// TEMPLATE: GAME 0x4aa250
// ?copy@std@@YIPAUS_car_node@@PAU2@00@Z

// The path's out-of-line copies after this file's functions: size() (which Tick, the chases and the traffic call out
// of line), insert(P, n, x) and its helpers
// TEMPLATE: GAME 0x4431a0
// ?size@?$vector@US_car_node@@V?$allocator@US_car_node@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x4431d0
// ?insert@?$vector@US_car_node@@V?$allocator@US_car_node@@@std@@@std@@QAEXPAUS_car_node@@IABU3@@Z

// TEMPLATE: GAME 0x4434f0
// ?_Ucopy@?$vector@US_car_node@@V?$allocator@US_car_node@@@std@@@std@@IAEPAUS_car_node@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x443530
// ?_Ufill@?$vector@US_car_node@@V?$allocator@US_car_node@@@std@@@std@@IAEXPAUS_car_node@@IABU3@@Z

// TEMPLATE: GAME 0x443560
// ?_Construct@std@@YIXPAUS_car_node@@ABU2@@Z
