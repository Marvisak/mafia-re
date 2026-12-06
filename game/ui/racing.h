#pragma once

#include "Main.h"

#include <string.h>
#include <vector>

#include "collision/g_colls.h"
#include "ai/C_driver.h"
#include "ai/C_driver.h"

class C_car;
class C_driver;
class C_human;
class I3D_model;
class C_web_node;
class I3D_animation_set;
struct S_vector2;
struct S_car_node;

class C_opponent;
class C_racing_gate;
class C_circuit;
class C_champ_circuit;

// A best time of a circuit (PS2 C_best_time, racing.cpp), 0x28 bytes: what the best times files hold per time
class C_best_time
{
public:
    C_best_time();
    // A time of a racer (the compiler's inline copy in TestBestLap and TestBestRace; the arguments' names are ours)
    C_best_time(const char *driver_name, uint driver_time, uint index)
    {
        strncpy(name, driver_name, 0x20);
        time = driver_time;
        name_index = index;
    }

    char name[0x20];                    // 0x0, the driver's name ("mafia test driver" from the constructor)
    uint time;                          // 0x20, 100 from the constructor (the name is a guess: PS2's compSegID sorts by it)
    uint name_index;                    // 0x24, 0 from the constructor (PS2 saves GetOpponentNameIdx(name) there)
};

// A gate of a circuit (PS2 C_racing_gate, which PS2's InternTestGate takes), 0x2c bytes: a ring, built by
// C_circuit::LoadGatesFromScene
class C_racing_gate
{
public:
    // Inline: LoadGatesFromScene has it expanded (defined there)
    C_racing_gate(C_web_node *node, C_web_node *side_node, bool timed);

    C_web_node *node;                   // 0x0, the path web's node it stands on
    C_web_node *side_node;              // 0x4, the node with a single connection by it (the name is ours)
    S_vector pos;                       // 0x8, the middle between the two nodes
    C_racing_gate *next;                // 0x14 (the names are ours)
    C_racing_gate *prev;                // 0x18
    uint number;                        // 0x1c (PS2 0x20), the gate's number on the circuit (the name is ours; compared unsigned)
    bool timed;                         // 0x20, from the side node's connection (WEBF_ONEWAY); DoGates flashes the lap's time at such a gate (the name is a guess)
    uint pass_time;                     // 0x24, 0 from the constructor; the lap's time of the first racer through a timed gate (the name is a guess)
    float distance;                     // 0x28, the distance to the next gate, which GetDistanceByGates sums
};

// One of a circuit's race cameras (PS2's name isn't known; ours): PS2's C_circuit::DetermineRaceCams gives it the
// circuit's two gates nearest to its node, the lower number first. 0xc bytes
struct S_circuit_race_cam
{
    // Inline: LoadGatesFromScene's
    S_circuit_race_cam(C_web_node *node)
    {
        this->node = node;
        gate_from = NULL;
        gate_to = NULL;
    }

    C_web_node *node;                   // 0x0, the path web's node it stands by (the name is ours)
    C_racing_gate *gate_from;           // 0x4
    C_racing_gate *gate_to;             // 0x8
};

// A circuit of the races (PS2 C_circuit, racing.cpp), 0xdc bytes (LoadCircuits' new): a record of
// tables\circuits.def (0x88 bytes) and what the race builds from the scene. The vectors' names are ours; the PS2
// offsets differ (the vectors there start at 0x4c, the names at 0x88).
class C_circuit
{
public:
    C_circuit(char *circuit_name, char *circuit_name2, uint *a, uint *b);
    ~C_circuit();

    void LoadGatesFromScene();
    C_racing_gate *GetFirstGate();
    void ClearGates();
    void ClearPaths();
    void ClearRaceCams();
    void LoadPaths(uint node_id, std::vector<C_web_node *> *paths);
    // The way points along the circuit's two sides (PS2 names, out of line there; inline here: the
    // segments' code reads the vectors through them)
    std::vector<C_web_node *> &GetLeftPath()
    {
        return paths_a;
    }
    std::vector<C_web_node *> &GetRightPath()
    {
        return paths_b;
    }
    void DetermineRaceCams();
    bool SaveBestTimes(int stream);
    bool LoadBestTimes(int stream);

    char name[0x20];                    // 0x0 (PS2 0x88), the first name of the record
    char name2[0x20];                   // 0x20 (PS2 0xa8), the second one
    std::vector<C_racing_gate *> gates; // 0x40 (PS2 0x50, a gif::vector)
    int lock_state;                     // 0x50 (PS2 0x0), 2 from the constructor; C_champ_circuit::SetLockState sets it
    std::vector<C_best_time *> best_times; // 0x54
    uchar unknown_64[4];                // 0x64
    // 0x68, the circuit's racers, its opponent slots (the name is ours): LoadCircuits stores the record's +0x40
    // there, the opponents' menu offers as many
    int racer_count;
    uint unknown_6c[7];                 // 0x6c (PS2 0xc), copied from the constructor's third argument
    uchar unknown_88[4];                // 0x88
    uint unknown_8c[7];                 // 0x8c (PS2 0x2c), the fourth argument's
    uchar unknown_a8[4];                // 0xa8
    std::vector<C_web_node *> paths_a;  // 0xac, LoadPaths(2, ..) (the names are ours)
    std::vector<C_web_node *> paths_b;  // 0xbc, LoadPaths(3, ..)
    std::vector<S_circuit_race_cam *> race_cams; // 0xcc (PS2 0x7c)
};

// The lock states of the circuits (C_circuit::lock_state, C_champ_circuit::lock_state: PS2 ER_lock_state; the
// names are guesses by their use: a race's place sets 0, the next circuit opens with 1)
#define ER_LOCK_PASSED 0
#define ER_LOCK_OPEN 1
#define ER_LOCK_LOCKED 2

// The racers of a championship: the 20 opponents and the human (the name is a guess)
#define CHAMP_RACERS 21

// A circuit in a championship (PS2 C_champ_circuit, racing.cpp), 0x74 bytes: its lock state, the final positions of the
// championship's racers, and the best times
class C_champ_circuit
{
public:
    C_champ_circuit(C_circuit *circuit, uint unused);
    ~C_champ_circuit();

    bool LoadProfile(int stream, uint count);
    bool SaveProfile(int stream, uint count);
    void SetLockState(int state);
    void SetFinalPos(uint index, uint position);
    void FinalPositionsSet();
    bool SaveBestTimes(int stream);
    bool LoadBestTimes(int stream);

    C_circuit *circuit;                 // 0x0
    bool unknown_4;                     // 0x4, FinalPositionsSet sets it
    int lock_state;                     // 0x8, 2 from the constructor (PS2 ER_lock_state)
    uint final_positions[CHAMP_RACERS]; // 0xc, SetFinalPos's (the name is ours)
    int unknown_60;                     // 0x60, 3 from the constructor
    std::vector<C_best_time *> best_times; // 0x64
};

// A racer's result in a championship: FillChampResults sorts them by the points (PS2's name isn't known; ours)
struct S_champ_result
{
    C_opponent *opponent;               // 0x0
    uint points;                        // 0x4
};

// What a championship's SetOpponents stores, 8 bytes: the opponent and its car (the names are ours, after
// C_racing::AddOpponent's parameters)
struct S_champ_opponent
{
    uint opponent;                      // 0x0
    uint car;                           // 0x4
};

// A championship (PS2 C_championship, racing.cpp), 0xe0 bytes (LoadChamps' new)
class C_championship
{
public:
    C_championship(uint unknown);
    ~C_championship();

    void AddCircuit(C_champ_circuit *circuit);
    bool LoadProfile(int stream);
    bool SaveProfile(int stream);
    void SetOpponents(uint *opponents, uint *cars);
    uint GetResults(C_opponent *opponent);
    uint GetChampionshipPos(C_opponent *opponent);
    bool SaveBestTimes(int stream);
    bool LoadBestTimes(int stream);

    S_champ_result results[CHAMP_RACERS]; // 0x0, 0xa8 bytes
    uint unknown_a8;                    // 0xa8, the constructor's argument
    std::vector<C_champ_circuit *> circuits; // 0xac
    std::vector<S_champ_opponent *> opponents; // 0xbc, SetOpponents' (the name is ours)
    int lock_state;                     // 0xcc, 2 from the constructor (the profile saves it)
    int difficulty;                     // 0xd0, 1 from the constructor (what C_racing's difficulty (+0x38) is set from)
    uint opponent_count;                // 0xd4, SetOpponents' count (the name is ours); the profile's count too
    // 0xd8, the car classes (car_class bits) the championship allows: the car manufacturer's and the car
    // models' menus test them (the name is ours)
    uint car_classes;
    uint unknown_dc;                    // 0xdc
};

#define OJED_UNKNOWN_1 0x1
#define OJED_UNKNOWN_20 0x20
#define OJED_UNKNOWN_200 0x200
#define OJED_UNKNOWN_400 0x400
#define OJED_UNKNOWN_800 0x800

#define RECOVER_DONE 5

#define OJED_NONE 0x0
#define OJED_UNKNOWN_40 0x40
#define OJED_UNKNOWN_80 0x80
#define OJED_UNKNOWN_100 0x100

bool PrusecikUsecek(const S_vector2 &a, const S_vector2 &b, const S_vector2 &c, const S_vector2 &d, S_vector2 &e, float f, float g,
    float h, float i);

#define OJED_UNKNOWN_1 0x1
#define OJED_UNKNOWN_20 0x20
#define OJED_UNKNOWN_200 0x200
#define OJED_UNKNOWN_400 0x400
#define OJED_UNKNOWN_800 0x800

// A car in the race (PS2 C_opponent), 0x1ac bytes (the new of AddOpponent and GenerateOpponents; PS2's is 0x1f0): its
// driver and the path the driver follows, the laps and times, getting round a car in the way (Ojed) and getting back
// on the track (Recover).
class C_opponent
{
public:
    C_opponent();
    C_opponent(uint index);

    void GameDone();
    void GameInit(I3D_animation_set *anim_set, uint index);
    void CreateDriver(bool player);
    void Recover();
    void DoRecover(S_vector &pos, S_vector &dir);
    void TickRecover(uint time);
    void CreateDriverPath(bool a);
    uint GetRacePoints();
    static uint GetRacePoints(uint place);
    void SetDeath(bool dead);
    void PlayDeath();
    void Tick(uint time);
    void TickObjizdecka(uint time);
    void EndOjed();
    void ObjzTestNodeValidCars(S_car_node &node);
    void ObjzTestNodeValid(S_car_node &node, uint a);
    void OjedMeZePredu(C_car *car);
    void OjedMeZleva(C_car *car);
    void OjedMeZprava(C_car *car);
    void OjedMeZeZadu(C_car *car);
    void Ojed(C_car *car);
    void FillObjzNode(S_vector &pos, float width, S_vector &dir, S_car_node *node);
    uint GetNextDriverRoute();
    uint GetPrevDriverRoute();
    uint GetNextDriverRoute(uint index);
    uint GetPrevDriverRoute(uint index);
    void Finish(uint a, uint b);

    char name[0x20];                    // 0x0, the constructors strcpy a name there
    // 0x20 (PS2 0x?), the driver's model, its index in tables\playerindex.def (G_CarDatabase::GetPlayerModel's), which
    // RACING_CHANGE_MODEL gives the human (the name is ours); 0x3a from the constructors
    uint driver_model;
    uint car_id;                        // 0x24, the car's id in the car database: -1, or the second constructor's argument
    C_car *car;                         // 0x28 (PS2 0x134)
    C_human *human;                     // 0x2c, the person in the car: GameInit's C_player or driver (the name is a guess)
    I3D_model *car_model;               // 0x30, the car's model GameInit creates; GameDone releases it
    I3D_model *human_model;             // 0x34, the person's model (GameDone passes it to DelDriverMan too)
    int qtime;                          // 0x38, the qualifying's time, what compareQtime sorts by (the name is ours)
    uint unknown_3c;                    // 0x3c
    uchar unknown_40[4];                // 0x40
    bool finished;                      // 0x44, out of the race: SetDeath sets it and Finish tests it (the name is a guess)
    bool unknown_45;                    // 0x45, 1 from the constructors
    bool unknown_46;                    // 0x46
    bool unknown_47;                    // 0x47
    C_driver *driver;                   // 0x48, CreateDriver's; GameDone deletes it
    float unknown_4c;                   // 0x4c
    float unknown_50;                   // 0x50, 1.0 from the constructors
    // 0x54 (PS2 0x13c), the gate the opponent passed last, which PS2's TestGate tests the next from (the name is ours)
    C_racing_gate *gate;
    bool is_player;                     // 0x58, GameInit makes a C_player of the person (the name is a guess)
    uint unknown_5c;                    // 0x5c
    // 0x60, what RACING_CHANGE_MODEL looks the opponent up by (the name is ours); the race's place as well
    // (FakeFinalPositions, comparePos, GetRacePoints)
    int id;
    uint unknown_64;                    // 0x64
    C_best_time *best_lap_record;       // 0x68, the best times' lap record the racer set (the names are ours)
    C_best_time *best_race_record;      // 0x6c, the race's record
    uint best_lap_time;                 // 0x70, the racer's best lap
    int race_time;                      // 0x74, the race's total time
    bool dead;                          // 0x78, SetDeath's argument: GetRacePoints and the comparisons test it first
    uint unknown_7c;                    // 0x7c
    uint unknown_80;                    // 0x80
    S_vector start_pos;                 // 0x84, the starting frame's place GameInit copies (the name is a guess)
    uint unknown_90;                    // 0x90
    uint unknown_94;                    // 0x94, 200 from the constructors
    uchar unknown_98;                   // 0x98, 5 from GameInit (a byte, not a bool)
    S_car_node ojed_node1;              // 0x9c, the first node Ojed puts into the driver's path (the name is a guess)
    S_car_node ojed_node2;              // 0x10c, the second
    C_car *ojed_car;                    // 0x17c, the car Ojed drives around (the name is a guess)
    uint ojed_state;                    // 0x180, OJED_* (the name is a guess)
    uint ojed_flags;                    // 0x184, OJED_* bits (the name is a guess)
    uchar ojed_steps;                   // 0x188, the nodes Ojed moved the driver on past the car (at most 2)
    uchar ojed_skipped;                 // 0x189, the nodes it skipped for the new ones
    uint ojed_end_node;                 // 0x18c, the node after the two Ojed inserted
    uint ojed_route;                    // 0x190, the first node Ojed inserted (the driver's next node then)
    float unknown_194;                  // 0x194, the squared distance to the car in the way when Ojed started
    uint ojed_test_node;                // 0x198, the node of the driver's path ObjzTestNodeValid tests from
    I3D_frame *start_frame;             // 0x19c, the scene's frame "start<index>" GameInit finds: the car's starting place
    float unknown_1a0;                  // 0x1a0, 1/3 from the first constructor
    int unknown_1a4;                    // 0x1a4
    int unknown_1a8;                    // 0x1a8, 1000 from the first constructor

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours)
    // FUNCTION: GAME 0x47a370
    int GetId() const
    {
        return id;
    }
};

// A segment of the circuit the cars' times are kept by (PS2 C_racing_osegment), 0xa8 bytes: file 33 makes them (its
// constructor 0x481930), C_racing keeps them in vectors for each car and copies the first of the player's car's
// as its current one
class C_racing_osegment
{
public:
    C_racing_osegment();

    S_vector pos[10];                   // 0x0 (R10's names)
    float width[10];                    // 0x78
    uint count;                         // 0xa0, the points in use
    // 0xa4, the time the car took along the segment, -1 for none (the name is ours): the player's own copy of it adds
    // up while the car drives it (current_segment.time, 0x638), and the best one is kept in the circuit's list
    uint time;
};

// C_racing::race_type's values (the names are ours)
#define RACE_TYPE_CHAMPIONSHIP 1
#define RACE_TYPE_SINGLE 2

// C_racing::race_mode's values, the race's menus' practice, qualifying and race (the names are ours, after the results'
// titles)
#define RACE_MODE_PRACTICE 1
#define RACE_MODE_QUALIFYING 2
#define RACE_MODE_RACE 3

// The racing championship (PS2 C_racing, racing.cpp), 0x688 bytes, which exists while its menu runs. Offsets are the
// PC's (PS2's class is larger: its arrays have 5 entries where the PC's have 20, and it has a replay's state).
class C_racing
{
public:
    C_racing();
    ~C_racing();

    // The circuit raced (PS2 name): out of line, in racing.cpp
    C_circuit *GetCurrentCircuit();
    void FillChampResults();
    void SetRCamIndex(uint index);
    bool LoadCircuits();
    bool LoadChamps();
    C_circuit *GetCircuit(uint index);
    void SetCurrentChamp(C_championship *champ);
    void SetCurrentChampCircuit(C_champ_circuit *circuit);
    void AddOpponents(uint *opponents, uint count);
    void AddOpponent(uint opponent, uint car);
    void GenerateOpponents(uint count);
    void ClearOpponents();
    uint GetOpponentCount();
    uint FillOpponentNameModel(C_opponent *opponent, uint index);
    void PlaceCars();
    void InitRacers();
    bool LoadChampsProfile();
    bool SaveChampsProfile();
    bool LoadBestTimes();
    bool SaveBestTimes();
    bool CanRunRace();
    void GameInit();
    void GameDone();
    void ActivateRacers();
    // File 33's (PS2 names, the first one's parameters differ): the segments of the circuit the cars' times are
    // kept by, which GameInit loads or creates, and the segment of the player's car
    bool LoadSegments(bool unused);
    bool SaveSegments();
    void CreateSegments();
    void ClearSegments();
    uint GetSegmentIdFromCarId();
    void Tick(uint time);
    // File 33's (0x481950; the name is ours): adds the time to the current segment's and takes the car's way
    // from unknown_644
    bool TickSegments(uint time, const S_vector &pos, const S_vector &move, float speed);
    // The next segment, TickSegments' (file 33's, PC only, the name is ours)
    void NextSegment(uint id);
    void FlushText(char *text, uint a, uint b);
    bool TestBestLap(C_opponent *opponent, uint time);
    bool TestBestRace(C_opponent *opponent);
    bool EndRace();
    void SetCurrentCircuit(C_circuit *circuit);
    void GenerateQualification();
    float GetDifficulty2();
    void GetPowerCoeffByDifficulty(float &a, float &b);
    void StartTimer();
    void AddElapsedTime();
    void GMenuTogleResultsVisibility();
    bool GMenuGetResultsVisibility();
    void LoadReplay(uint size, void *data);
    int GetCurrentCircuitID();
    int GetCurrentChampID();
    void SetDamage(bool damage);
    void CreatePodium();
    void DeletePodium();
    void FakeFinalPositions();
    uint GetSegmentTotalTime(uint segment);
    int TestGate(C_opponent *opponent);
    int TestAllGates(C_opponent *opponent);
    bool InternTestGate(C_racing_gate *gate, S_vector &pos, float &t);
    void DoGates(C_opponent *opponent);
    bool IsLastChampCircuit();
    void UpdateDriverPowerC();
    float GetDistanceByGates(C_opponent *a, C_opponent *b);
    C_car *TestniPredvidaciKolize(C_car *car, C_driver *driver);
    // The racer driving the car, NULL for none (PS2 name): inlined by TestniPredvidaciKolize
    C_opponent *GetOpponentFromCar(C_car *car);
    void FillDriverCurve(C_car *car, C_driver *driver, std::vector<g_collision::gcol_CurveSphereStruct> *curve, bool a, float b);

    bool results_visible;               // 0x0 (PS2 0xb08), what GMenuTogleResultsVisibility toggles
    // 0x1, set by RacingMisse06, which creates the racing for mission 6's race: C_game::Done deletes the racing then
    // (the name is ours)
    bool mission_race;
    bool unknown_2;                     // 0x2, 0 from the constructor
    bool repeat_race;                   // 0x3, the race is run again; GameInit clears it (the name is a guess)
    std::vector<C_circuit *> circuits;  // 0x4, LoadCircuits' (the names are ours)
    std::vector<C_championship *> champs; // 0x14, LoadChamps'
    int race_type;                      // 0x24, RACE_TYPE_*, what CanRunRace tests (the name is ours)
    // 0x28, RACE_MODE_*, which the race's menu chooses; InitRacers' choice of the cars: the race puts the
    // championship's opponents in it, the qualifying and the race count them (the name is ours)
    int race_mode;
    C_circuit *current_circuit;         // 0x2c (the name is ours, after PS2's GetCurrentCircuit)
    C_champ_circuit *current_champ_circuit; // 0x30 (PS2 0xa58)
    C_championship *current_champ;      // 0x34 (PS2 0xa5c)
    int difficulty;                     // 0x38, 2 from the constructor, 1 to 3 (PS2's GetDifficulty2 reads it at 0xab0)
    C_opponent human_opponent;          // 0x3c, constructed by the constructor; FillChampResults counts it as the last
    C_opponent *champ_opponents[0x14];  // 0x1e8 (PS2 0xa28, 5 entries), AddOpponent's, deleted by ClearOpponents
    // The race's cars (the names are ours), two counts of them: RACING_CHANGE_MODEL walks opponent_count of them
    // (PS2's count at 0xac4), the race camera num_opponents (PS2 0xac8)
    C_opponent *opponents[0x14];        // 0x238 (PS2 0xa3c)
    int unknown_288;                    // 0x288
    int laps;                           // 0x28c, 3 from the constructor, the champ circuit's (the name is ours)
    int unknown_290;                    // 0x290, 3 from the constructor
    uint champ_opponent_count;          // 0x294, what GetOpponentCount returns (PS2 0xac0, the name is ours)
    uint opponent_count;                // 0x298
    uint num_opponents;                 // 0x29c
    uint unknown_2a0;                   // 0x2a0
    uint unknown_2a4;                   // 0x2a4, a timeGetTime value (StartTimer, AddElapsedTime)
    uint unknown_2a8;                   // 0x2a8, the time added up
    uint unknown_2ac;                   // 0x2ac
    uint unknown_2b0;                   // 0x2b0
    int unknown_2b4;                    // 0x2b4
    int unknown_2b8;                    // 0x2b8
    int unknown_2bc;                    // 0x2bc
    int unknown_2c0;                    // 0x2c0
    // 0x2c4, the circuit mirrored, the single race's track mode (missions\<name>_mirror, its segments' ddsegmentm<id>.sav),
    // 1 from the constructor
    bool mirror;
    bool replay;                        // 0x2c5, the race is a replay
    bool unknown_2c6;                   // 0x2c6
    bool damage;                        // 0x2c7 (PS2 0xb07, SetDamage's), the humans take hits only while it is set
    uint rcam_index;                    // 0x2c8, SetRCamIndex's (the name is ours)
    uint unknown_2cc;                   // 0x2cc
    uint unknown_2d0;                   // 0x2d0
    // 0x2d4, the segments of each car's circuit (the name is ours): 0x2c vectors, which the vector constructor
    // iterator constructs
    std::vector<C_racing_osegment *> osegments[0x2c];
    C_racing_osegment current_segment;  // 0x594, the player's car's segment now, a copy of the circuit's (the name is ours)
    // The segment of the car's list the copy is of, and the point of it TickSegments is at (the names are ours)
    uint segment_index;                 // 0x63c
    uint point_index;                   // 0x640
    S_vector unknown_644;               // 0x644, a position (the player's car's, GameInit's)
    C_actor *podium_actors[6];          // 0x650, CreatePodium's (the names are ours)
    I3D_model *podium_frames[6];             // 0x668, the models loaded for them
    uint unknown_680;                   // 0x680
    uint unknown_684;                   // 0x684

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours; PS2's
    // GetOpponentCount, out of line at 0x552620, returns the other count)
    // FUNCTION: GAME 0x47a380
    C_opponent **GetOpponents()
    {
        return opponents;
    }
    // FUNCTION: GAME 0x47a390
    int GetRacerCount() const
    {
        return opponent_count;
    }
};

extern C_racing *CRacing;

// The callbacks of the qsorts of InitRacers and FillChampResults
int __cdecl compareQtime(const void *a, const void *b);
int __cdecl compareChampPoint(const void *a, const void *b);
int __cdecl comparePos(const void *a, const void *b);

// What the PC's racing menu and file 33 (the segments) use of racing.cpp: the car's segment from its id (PS2 name)
uint GetSegmentIdFromCarIdG(uint car_id);

// racing_loop.cpp's (PS2's Main.cpp's): the racing's menus (g_m_race.cpp), with CRacing created
void ExecuteRacingMenu();
// The racing's pieces (PS2 names; PlayMovie, StartPodiumCutscene and EndPodiumCutscene are the PC's own): the menu's
// mission, the final movie, the podium's scene, the race's loop and the race with its menus
void OpenMenuScene();
void PlayMovie();
void StartPodiumCutscene();
void EndPodiumCutscene();
void GameLoopSingle1();
class GM_Menu;
GM_Menu *RunRacing(uint &result);
// The racing mission's (mission 6's) race, which its script starts: its laps, opponents, circuit and the player's car
// (PS2 name, after ExecuteRacingMenu as on the PC)
void RacingMisse06(uint laps, uint opponents, uint circuit, uint car_id);
// The race's frame, which C_game::Tick calls (PS2 name; the result's meaning isn't known, the caller converts it to a
// float as an unsigned int)
uint RacingMisse06ExecuteLoop();
