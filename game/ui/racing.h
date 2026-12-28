#pragma once

#include "Main.h"

#include <string.h>
#include <vector>

#include "collision/g_colls.h"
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
    friend class C_champ_circuit;
    friend class C_circuit;
    friend class GM_ChampionshipRace;
    friend class GM_SingleRaceResults;
    friend class GM_SingleRaceSecond;
public:
    C_best_time();
    // A time of a racer (the compiler's inline copy in TestBestLap and TestBestRace; the arguments' names are ours)
    C_best_time(const char *driver_name, uint driver_time, uint index)
    {
        strncpy(name, driver_name, sizeof(name));
        time = driver_time;
        name_index = index;
    }
    // Inline (the name is ours): TestBestLap reads the times through it, which its budget shows (its first
    // push_back's insert and pop_back's copy out of line)
    uint GetTime() const { return time; }

private:
    char name[0x20];                    // 0x0, the driver's name ("mafia test driver" from the constructor)
    uint time;                          // 0x20, 100 from the constructor (the name is a guess: PS2's compSegID sorts by it)
    uint name_index;                    // 0x24, 0 from the constructor (PS2 saves GetOpponentNameIdx(name) there)

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    const char *GetName() const
    {
        return name;
    }
    const uint &GetNameIndex() const
    {
        return name_index;
    }
};

// A gate of a circuit (PS2 C_racing_gate, which PS2's InternTestGate takes), 0x2c bytes: a ring, built by
// C_circuit::LoadGatesFromScene
class C_racing_gate
{
    friend class C_circuit;
    friend class G_Camera;
public:
    // Inline: LoadGatesFromScene has it expanded (defined there)
    C_racing_gate(C_web_node *node, C_web_node *side_node, bool timed);

private:
    C_web_node *node;                   // 0x0, the path web's node it stands on
    C_web_node *side_node;              // 0x4, the node with a single connection by it (the name is ours)
    S_vector pos;                       // 0x8, the middle between the two nodes
    C_racing_gate *next;                // 0x14 (the names are ours)
    C_racing_gate *prev;                // 0x18
    uint number;                        // 0x1c (PS2 0x20), the gate's number on the circuit (the name is ours; compared unsigned)
    bool timed;                         // 0x20, from the side node's connection (WEBF_ONEWAY); DoGates flashes the lap's time at such a gate (the name is a guess)
    uint pass_time;                     // 0x24, 0 from the constructor; the lap's time of the first racer through a timed gate (the name is a guess)
    float distance;                     // 0x28, the distance to the next gate, which GetDistanceByGates sums

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    C_web_node *GetNode() const
    {
        return node;
    }
    C_web_node *GetSideNode() const
    {
        return side_node;
    }
    const S_vector &GetPos() const
    {
        return pos;
    }
    C_racing_gate *const &GetNext() const
    {
        return next;
    }
    void SetNext(C_racing_gate *value)
    {
        next = value;
    }
    C_racing_gate *const &GetPrev() const
    {
        return prev;
    }
    void SetPrev(C_racing_gate *value)
    {
        prev = value;
    }
    const uint &GetNumber() const
    {
        return number;
    }
    void SetNumber(uint value)
    {
        number = value;
    }
    bool IsTimed() const
    {
        return timed;
    }
    // VC6 must read the gate time again when comparing two racers (DoGates).
    uint GetPassTime() const volatile
    {
        return pass_time;
    }
    // DoGates displays the value it just stored for the first racer.
    uint &PassTime()
    {
        return pass_time;
    }
    void SetPassTime(uint value)
    {
        pass_time = value;
    }
    float GetDistance() const
    {
        return distance;
    }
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
    C_circuit(char *circuit_name, char *mission, uint *fast, uint *b);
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
        return left_path;
    }
    std::vector<C_web_node *> &GetRightPath()
    {
        return right_path;
    }
    void DetermineRaceCams();
    bool SaveBestTimes(int stream);
    bool LoadBestTimes(int stream);

private:
    char name[0x20];                    // 0x0 (PS2 0x88), the first name of the record
    char mission_name[0x20];                   // 0x20 (PS2 0xa8), the second one
    std::vector<C_racing_gate *> gates; // 0x40 (PS2 0x50, a gif::vector)
    int lock_state;                     // 0x50 (PS2 0x0), 2 from the constructor; C_champ_circuit::SetLockState sets it
    std::vector<C_best_time *> best_times; // 0x54
    uchar unknown_64[4];                // 0x64, between best_times and racer_count, nothing reads it
    // 0x68, the circuit's racers, its opponent slots (the name is ours): LoadCircuits stores the record's +0x40
    // there, the opponents' menu offers as many
    int racer_count;
    // 0x6c (PS2 0xc) and 0x8c (PS2 0x2c), circuits.def's two lists of times in ms, 8 each (the constructor copies the
    // first 7 of the third and the fourth argument; the record's 8th is time-like too); every value of the second
    // is above the first's (the names are guesses)
    uint fast_times[8];
    uint slow_times[8];
    std::vector<C_web_node *> left_path;  // 0xac, LoadPaths(2, ..) (the names are PS2's GetLeftPath and GetRightPath)
    std::vector<C_web_node *> right_path; // 0xbc, LoadPaths(3, ..)
    std::vector<S_circuit_race_cam *> race_cams; // 0xcc (PS2 0x7c)

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    const char *GetName() const
    {
        return name;
    }
    char *GetMissionName()
    {
        return mission_name;
    }
    const std::vector<C_racing_gate *> &GetGates() const
    {
        return gates;
    }
    int GetLockState() const
    {
        return lock_state;
    }
    void SetLockState(int value)
    {
        lock_state = value;
    }
    std::vector<C_best_time *> &GetBestTimes()
    {
        return best_times;
    }
    int GetRacerCount() const
    {
        return racer_count;
    }
    void SetRacerCount(int value)
    {
        racer_count = value;
    }
    std::vector<S_circuit_race_cam *> &GetRaceCams()
    {
        return race_cams;
    }
};

// The lock states of the circuits (C_circuit::lock_state, C_champ_circuit::lock_state: PS2 ER_lock_state; the
// names are guesses by their use: a race's place sets 0, the next circuit opens with 1)
#define ER_LOCK_PASSED 0
#define ER_LOCK_OPEN 1
#define ER_LOCK_LOCKED 2

// The opponents of a race at most, and the racers of a championship: them and the human (the names are guesses)
#define MAX_OPPONENTS 20
#define CHAMP_RACERS (MAX_OPPONENTS + 1)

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

private:
    C_circuit *circuit;                 // 0x0
    bool final_positions_set;                     // 0x4, FinalPositionsSet sets it
    int lock_state;                     // 0x8, 2 from the constructor (PS2 ER_lock_state)
    uint final_positions[CHAMP_RACERS]; // 0xc, SetFinalPos's (the name is ours)
    int laps;                     // 0x60, 3 from the constructor
    std::vector<C_best_time *> best_times; // 0x64

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    C_circuit *GetCircuit() const
    {
        return circuit;
    }
    void SetFinalPositionsSet(bool b)
    {
        final_positions_set = b;
    }
    int GetLockState() const
    {
        return lock_state;
    }
    uint GetFinalPosition(int index) const
    {
        return final_positions[index];
    }
    int GetLaps() const
    {
        return laps;
    }
    void SetLaps(int value)
    {
        laps = value;
    }
    std::vector<C_best_time *> &GetBestTimes()
    {
        return best_times;
    }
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
    uint car_id;                      // 0x0
    uint name_index;                           // 0x4
};

// A championship (PS2 C_championship, racing.cpp), 0xe0 bytes (LoadChamps' new)
class C_championship
{
public:
    C_championship(uint name_text);
    ~C_championship();

    void AddCircuit(C_champ_circuit *circuit);
    bool LoadProfile(int stream);
    bool SaveProfile(int stream);
    void SetOpponents(uint *car_ids, uint *name_indices);
    uint GetResults(C_opponent *opponent);
    uint GetChampionshipPos(C_opponent *opponent);
    bool SaveBestTimes(int stream);
    bool LoadBestTimes(int stream);

    S_champ_result results[CHAMP_RACERS]; // 0x0, 0xa8 bytes
    uint name_id;                    // 0xa8, the constructor's argument
    std::vector<C_champ_circuit *> circuits; // 0xac
    std::vector<S_champ_opponent *> opponents; // 0xbc, SetOpponents' (the name is ours)
    int lock_state;                     // 0xcc, 2 from the constructor (the profile saves it)
    int difficulty;                     // 0xd0, 1 from the constructor (what C_racing's difficulty (+0x38) is set from)
    uint opponent_count;                // 0xd4, SetOpponents' count (the name is ours); the profile's count too
    // 0xd8, the car classes (car_class bits) the championship allows: the car manufacturer's and the car
    // models' menus test them (the name is ours)
    uint car_classes;
    uint bonus_car;                    // 0xdc

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    S_champ_result &GetResult(int index)
    {
        return results[index];
    }
    std::vector<C_champ_circuit *> &GetCircuits()
    {
        return circuits;
    }
    const std::vector<S_champ_opponent *> &GetOpponents() const
    {
        return opponents;
    }
    int GetLockState() const
    {
        return lock_state;
    }
    void SetLockState(int value)
    {
        lock_state = value;
    }
    int GetDifficulty() const
    {
        return difficulty;
    }
    void SetDifficulty(int value)
    {
        difficulty = value;
    }
    uint GetOpponentCount() const
    {
        return opponent_count;
    }
    void SetOpponentCount(uint value)
    {
        opponent_count = value;
    }
    uint GetCarClasses() const
    {
        return car_classes;
    }
    void SetCarClasses(uint value)
    {
        car_classes = value;
    }
    const uint &GetBonusCar() const
    {
        return bonus_car;
    }
    void SetBonusCar(uint value)
    {
        bonus_car = value;
    }
};

#define OJED_BEHIND_LEFT 0x1
#define OJED_BEHIND_RIGHT 0x20
#define OJED_RIGHT_REAR 0x200
#define OJED_LEFT_FRONT 0x400
#define OJED_RIGHT_FRONT 0x800

// C_opponent::recover_step's last value (the name is ours): TickRecover counts the start lights up to RACE_START_DONE,
// then the car is solid again and the opponent drives
#define RECOVER_DONE 5

#define OJED_NONE 0x0
#define OJED_FRONT_LEFT 0x40
#define OJED_FRONT_RIGHT 0x80
#define OJED_LEFT_REAR 0x100

bool PrusecikPrimek(S_vector2 &p, S_vector2 &p_dir, S_vector2 &q, S_vector2 &q_dir, S_vector2 &hit, float &t, float &s);
bool PrusecikUsecek(const S_vector2 &p, const S_vector2 &p_dir, const S_vector2 &q, const S_vector2 &q_dir, S_vector2 &hit,
    float t_min, float t_max, float s_min, float s_max);

// A timer of the race and of its cars (the names are ours): the time counted up by the frames' and the period it is
// to pass, 200 ms until set
class C_racing_timer
{
public:
    C_racing_timer() : time(0), period(200)
    {
    }
    // A new period, counted from 0
    void Set(uint new_period)
    {
        time = 0;
        period = new_period;
    }
    // The frame's time added: true once the period has passed, which the time then leaves
    bool Tick(uint frame_time)
    {
        time += frame_time;
        if (time > period)
        {
            time -= period;
            return true;
        }
        return false;
    }

private:
    uint time;                          // 0x0
    uint period;                        // 0x4

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    uint GetTime() const
    {
        return time;
    }
    uint GetPeriod() const
    {
        return period;
    }
};

// A car in the race (PS2 C_opponent), 0x1ac bytes (the new of AddOpponent and GenerateOpponents; PS2's is 0x1f0): its
// driver and the path the driver follows, the laps and times, getting round a car in the way (Ojed) and getting back
// on the track (Recover).
class C_opponent
{
    friend class C_program;
    friend class C_racing;
    friend class GM_ChampionshipRace;
    friend class GM_ChampionshipResults;
    friend class GM_SingleRaceResults;
    friend class GM_SingleRaceSecond;
    friend class G_Camera;
public:
    C_opponent();
    C_opponent(uint index);

    void GameDone();
    void GameInit(I3D_animation_set *anim_set, uint index);
    void CreateDriver(bool at_start);
    void Recover();
    void DoRecover(S_vector &pos, S_vector &dir);
    void TickRecover(uint time);
    void CreateDriverPath(bool at_start);
    uint GetRacePoints();
    static uint GetRacePoints(uint place);
    void SetDeath(bool dead);
    void PlayDeath();
    void Tick(uint time);
    void TickObjizdecka(uint time);
    void EndOjed();
    void ObjzTestNodeValidCars(S_car_node &node);
    void ObjzTestNodeValid(S_car_node &node, uint index);
    void OjedMeZePredu(C_car *car);
    void OjedMeZleva(C_car *car);
    void OjedMeZprava(C_car *car);
    void OjedMeZeZadu(C_car *car);
    void Ojed(C_car *car);
    void FillObjzNode(S_vector &pos, float speed, S_vector &prev_pos, S_car_node *node);
    uint GetNextDriverRoute();
    uint GetPrevDriverRoute();
    uint GetNextDriverRoute(uint index);
    uint GetPrevDriverRoute(uint index);
    void Finish(uint place, uint time);
    // Inline (the names are ours): the records TestBestRace and TestBestLap set, which their budgets show (the
    // out-of-line pop_back's copy); a lap keeps the faster record, both branches storing it as in the original
    void SetBestRaceRecord(C_best_time *record) { best_race_record = record; }
    void SetBestLapRecord(C_best_time *record)
    {
        if (!best_lap_record)
            best_lap_record = record;
        else if (best_lap_record->GetTime() > record->GetTime())
            best_lap_record = record;
    }

private:
    char name[0x20];                    // 0x0, the constructors strcpy a name there
    // 0x20, the driver's model, its index in tables\playerindex.def (G_CarDatabase::GetPlayerModel's), which
    // RACING_CHANGE_MODEL gives the human (the name is ours); 0x3a from the constructors
    uint driver_model;
    uint car_id;                        // 0x24, the car's id in the car database: -1, or the second constructor's argument
    C_car *car;                         // 0x28 (PS2 0x134)
    C_human *human;                     // 0x2c, the person in the car: GameInit's C_player or driver (the name is a guess)
    I3D_model *car_model;               // 0x30, the car's model GameInit creates; GameDone releases it
    I3D_model *human_model;             // 0x34, the person's model (GameDone passes it to DelDriverMan too)
    int qtime;                          // 0x38, the qualifying's time, what compareQtime sorts by (the name is ours)
    uint lap_start_time;                    // 0x3c
    uchar unknown_40[4];                // 0x40, between lap_start_time and finished, nothing reads it
    bool finished;                      // 0x44, out of the race: SetDeath sets it and Finish tests it (the name is a guess)
    // 0x45, 1 from the constructors, false once the racer is two gates past the start: DoGates counts a lap at the
    // first gate only without it, TickObjizdecka passes it to CreateDriverPath (the name is a guess)
    bool starting;
    // 0x46, DoGates: the first crossing of the start line only sets it, TestBestLap runs at the later ones; cleared
    // driving back over the line (the name is a guess)
    bool lap_started;
    // 0x47, DoGates sets it at the middle gate and two gates past the start; TickObjizdecka runs CreateDriverPath and
    // clears it (the name is a guess)
    bool recreate_path;
    C_driver *driver;                   // 0x48, CreateDriver's; GameDone deletes it
    // 0x4c, InternTestGate's t, 0 to 1: where the racer is between its gate and the next; Recover uses 1 - it,
    // comparePos orders the racers by it (the name is a guess)
    float gate_progress;
    float power_coeff;                   // 0x50, 1.0 from the constructors
    // 0x54 (PS2 0x13c), the gate the opponent passed last, which PS2's TestGate tests the next from (the name is ours)
    C_racing_gate *gate;
    bool is_player;                     // 0x58, GameInit makes a C_player of the person (the name is a guess)
    uint position;                    // 0x5c
    // 0x60, what RACING_CHANGE_MODEL looks the opponent up by (the name is ours); the race's place as well
    // (FakeFinalPositions, comparePos, GetRacePoints)
    int id;
    uint lap;                    // 0x64
    C_best_time *best_lap_record;       // 0x68, the best times' lap record the racer set (the names are ours)
    C_best_time *best_race_record;      // 0x6c, the race's record
    uint best_lap_time;                 // 0x70, the racer's best lap
    int race_time;                      // 0x74, the race's total time
    bool dead;                          // 0x78, SetDeath's argument: GetRacePoints and the comparisons test it first
    uint unusable_timer;                    // 0x7c, Tick: ms the car isn't usable, over 5000 it is repaired (a guess)
    uint still_timer;                    // 0x80, Tick: ms within 1 m of start_pos, over 15000 Recover runs (a guess)
    S_vector start_pos;                // 0x84, the starting frame's place GameInit copies (the name is a guess)
    C_racing_timer recover_timer;       // 0x90, TickRecover's steps, a second each
    // 0x98, 5 from GameInit (a byte, not a bool); TickRecover steps it from 0 to RACE_START_DONE while the car is
    // placed again and blinks, then RECOVER_DONE (the name is a guess)
    uchar recover_step;
    S_car_node ojed_node1;              // 0x9c, the first node Ojed puts into the driver's path (the name is a guess)
    S_car_node ojed_node2;              // 0x10c, the second
    C_car *ojed_car;                    // 0x17c, the car Ojed drives around (the name is a guess)
    uint ojed_state;                    // 0x180, OJED_* (the name is a guess)
    uint ojed_flags;                    // 0x184, OJED_* bits (the name is a guess)
    uchar ojed_steps;                   // 0x188, the nodes Ojed moved the driver on past the car (at most 2)
    uchar ojed_skipped;                 // 0x189, the nodes it skipped for the new ones
    uint ojed_end_node;                 // 0x18c, the node after the two Ojed inserted
    uint ojed_route;                    // 0x190, the first node Ojed inserted (the driver's next node then)
    float ojed_dist_sq;                  // 0x194, the squared distance to the car in the way when Ojed started
    uint ojed_test_node;                // 0x198, the node of the driver's path ObjzTestNodeValid tests from
    I3D_frame *start_frame;             // 0x19c, the scene's frame "start<index>" GameInit finds: the car's starting place
    // 0x1a0, 1/3 from the first constructor: the starting frame's place across the track between the left and the
    // right path, 0 to 1 (GameInit); CreateDriverPath puts the first nodes at pa + (pb - pa) * it (the name is a guess)
    float track_pos;
    int unknown_1a4;                    // 0x1a4, 0 from the second constructor, nothing reads it
    // 0x1a8, 1000 from the first constructor: GameInit's delay + (index * 5 + 10) * 10, the path length the racer keeps
    // its start lane for before it blends over 500 to the racing line (CreateDriverPath; the name is a guess)
    int start_lane_length;

public:
    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours)
    // FUNCTION: GAME 0x47a370
    int GetId() const
    {
        return id;
    }

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    char *GetName()
    {
        return name;
    }
    uint GetDriverModel() const
    {
        return driver_model;
    }
    void SetDriverModel(uint value)
    {
        driver_model = value;
    }
    uint GetCarId() const
    {
        return car_id;
    }
    void SetCarId(uint value)
    {
        car_id = value;
    }
    C_car *const &GetCar() const
    {
        return car;
    }
    C_human *GetHuman() const
    {
        return human;
    }
    I3D_model *GetHumanModel() const
    {
        return human_model;
    }
    int GetQtime() const
    {
        return qtime;
    }
    void SetQtime(int value)
    {
        qtime = value;
    }
    uint GetLapStartTime() const
    {
        return lap_start_time;
    }
    void SetLapStartTime(uint value)
    {
        lap_start_time = value;
    }
    bool IsFinished() const
    {
        return finished;
    }
    void SetFinished(bool b)
    {
        finished = b;
    }
    bool IsStarting() const
    {
        return starting;
    }
    void SetStarting(bool b)
    {
        starting = b;
    }
    bool IsLapStarted() const
    {
        return lap_started;
    }
    void SetLapStarted(bool b)
    {
        lap_started = b;
    }
    void SetRecreatePath(bool b)
    {
        recreate_path = b;
    }
    C_driver *const &GetDriver() const
    {
        return driver;
    }
    void SetDriver(C_driver *value)
    {
        driver = value;
    }
    float GetGateProgress() const
    {
        return gate_progress;
    }
    const float &GetPowerCoeff() const
    {
        return power_coeff;
    }
    C_racing_gate *GetGate() const
    {
        return gate;
    }
    void SetGate(C_racing_gate *value)
    {
        gate = value;
    }
    void SetPlayer(bool b)
    {
        is_player = b;
    }
    uint GetPosition() const
    {
        return position;
    }
    void SetPosition(uint value)
    {
        position = value;
    }
    void SetId(int value)
    {
        id = value;
    }
    uint GetLap() const
    {
        return lap;
    }
    void SetLap(uint value)
    {
        lap = value;
    }
    C_best_time *GetBestLapRecord() const
    {
        return best_lap_record;
    }
    C_best_time *GetBestRaceRecord() const
    {
        return best_race_record;
    }
    uint GetBestLapTime() const
    {
        return best_lap_time;
    }
    void SetBestLapTime(uint value)
    {
        best_lap_time = value;
    }
    int GetRaceTime() const
    {
        return race_time;
    }
    void SetRaceTime(int value)
    {
        race_time = value;
    }
    bool IsDead() const
    {
        return dead;
    }
    C_car *GetOjedCar() const
    {
        return ojed_car;
    }
};

// A segment of the circuit the cars' times are kept by (PS2 C_racing_osegment), 0xa8 bytes: file 33 makes them (its
// constructor 0x481930), C_racing keeps them in vectors for each car and copies the first of the player's car's
// as its current one
class C_racing_osegment
{
    friend class C_racing;
public:
    C_racing_osegment();

private:
    S_vector pos[10];                   // 0x0 (R10's names)
    float width[10];                    // 0x78
    uint count;                         // 0xa0, the points in use
    // 0xa4, the time the car took along the segment, -1 for none (the name is ours): the player's own copy of it adds
    // up while the car drives it (current_segment.time, 0x638), and the best one is kept in the circuit's list
    uint time;

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    S_vector &GetPos(int index)
    {
        return pos[index];
    }
    void SetPos(int index, const S_vector &value)
    {
        pos[index] = value;
    }
    float GetWidth(int index) const
    {
        return width[index];
    }
    void SetWidth(int index, float value)
    {
        width[index] = value;
    }
    float *GetWidthArray()
    {
        return width;
    }
    const uint &GetCount() const
    {
        return count;
    }
    void SetCount(uint value)
    {
        count = value;
    }
    uint GetTime() const
    {
        return time;
    }
    void SetTime(uint value)
    {
        time = value;
    }
};

// The segment ids of the cars: C_racing::osegments has a list for each, which GetSegmentIdFromCarIdG indexes by car
#define RACING_SEGMENT_IDS 0x2c

// C_racing::difficulty's values, C_championship::difficulty's too (the names are ours, after the menu's texts)
#define RACING_DIFFICULTY_VERY_EASY 0
#define RACING_DIFFICULTY_EASY 1
#define RACING_DIFFICULTY_NORMAL 2
#define RACING_DIFFICULTY_HARD 3
#define RACING_DIFFICULTY_EXTREME 4

// C_racing::race_type's values (the names are ours)
#define RACE_TYPE_CHAMPIONSHIP 1
#define RACE_TYPE_SINGLE 2
#define RACE_TYPE_REPLAY 3              // a replay of the best race (the name is a guess)

// The mission number the racing's missions are opened as (the name is a guess)
#define RACING_MISSION_NUMBER 0x75b3

// C_racing::race_mode's values, the race's menus' practice, qualifying and race (the names are ours, after the results'
// titles)
#define RACE_MODE_PRACTICE 1
#define RACE_MODE_QUALIFYING 2
#define RACE_MODE_RACE 3

// C_racing::race_state's values (the names are ours): the start lights count down, the race is on
#define RACE_STATE_START 0
#define RACE_STATE_RUN 1

// The places of the podium: C_racing::podium_actors and podium_frames have the winners' persons, then their cars
#define PODIUM_PLACES 3

// The racing championship (PS2 C_racing, racing.cpp), 0x688 bytes, which exists while its menu runs. Offsets are the
// PC's (PS2's class is larger: its arrays have 5 entries where the PC's have 20, and it has a replay's state).
class C_racing
{
    friend class C_game;
    friend class G_Camera;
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
    void AddOpponents(uint *car_ids, uint count);
    void AddOpponent(uint car_id, uint name_index);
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
    // from prev_car_pos
    bool TickSegments(uint time, const S_vector &pos, const S_vector &move, float speed);
    // The next segment, TickSegments' (file 33's, PC only, the name is ours)
    void NextSegment(uint id);
    void FlushText(char *text, uint text_id, uint time);
    bool TestBestLap(C_opponent *opponent, uint time);
    bool TestBestRace(C_opponent *opponent);
    bool EndRace();
    void SetCurrentCircuit(C_circuit *circuit);
    void GenerateQualification();
    float GetDifficulty2();
    void GetPowerCoeffByDifficulty(float &power, float &hidden_power);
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
    float GetDistanceByGates(C_opponent *racer, C_opponent *other);
    C_car *TestniPredvidaciKolize(C_car *car, C_driver *driver);
    // The racer driving the car, NULL for none (PS2 name): inlined by TestniPredvidaciKolize
    C_opponent *GetOpponentFromCar(C_car *car);
    void FillDriverCurve(C_car *car, C_driver *driver, std::vector<g_collision::gcol_CurveSphereStruct> *curve, bool from_rear, float margin);

private:
    bool results_visible;               // 0x0 (PS2 0xb08), what GMenuTogleResultsVisibility toggles
    // 0x1, set by RacingMisse06, which creates the racing for mission 6's race: C_game::Done deletes the racing then
    // (the name is ours)
    bool mission_race;
    // 0x2, 0 from the constructor: Tick shows GM_DamageDifficulty once for the mission's race and sets it;
    // multiloop.cpp clears it (the name is a guess)
    bool damage_asked;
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
    C_opponent *champ_opponents[MAX_OPPONENTS]; // 0x1e8 (PS2 0xa28, 5 entries), AddOpponent's, deleted by ClearOpponents
    // The race's cars (the names are ours), two counts of them: RACING_CHANGE_MODEL walks opponent_count of them
    // (PS2's count at 0xac4), the race camera num_opponents (PS2 0xac8)
    C_opponent *opponents[MAX_OPPONENTS]; // 0x238 (PS2 0xa3c)
    int unknown_288;                    // 0x288, 0 from the constructor, nothing reads it
    int laps;                           // 0x28c, 3 from the constructor, the champ circuit's (the name is ours)
    int saved_laps;                    // 0x290, 3 from the constructor
    uint champ_opponent_count;          // 0x294, what GetOpponentCount returns (PS2 0xac0, the name is ours)
    uint opponent_count;                // 0x298
    uint num_opponents;                 // 0x29c
    uint race_time;                   // 0x2a0
    // 0x2a4, StartTimer stores timeGetTime() there, AddElapsedTime turns it into the time since and adds it to
    // start_time (the name is a guess)
    uint pause_time;
    uint start_time;                   // 0x2a8, the time added up
    C_racing_timer tick_timer;          // 0x2ac
    int race_state;                    // 0x2b4
    int start_step;                    // 0x2b8
    int wrong_way_time;                    // 0x2bc
    int bonus_car;                    // 0x2c0
    // 0x2c4, the circuit mirrored, the single race's track mode (missions\<name>_mirror, its segments' ddsegmentm<id>.sav),
    // 1 from the constructor
    bool mirror;
    bool replay;                        // 0x2c5, the race is a replay
    // 0x2c6, NextSegment replaces the circuit's segment by the car's faster one only with it; the constructor
    // clears it, nothing sets it (the name is a guess)
    bool keep_best_segments;
    bool damage;                        // 0x2c7 (PS2 0xb07, SetDamage's), the humans take hits only while it is set
    uint rcam_index;                    // 0x2c8, SetRCamIndex's (the name is ours)
    C_racing_timer rcam_timer;          // 0x2cc
    // 0x2d4, the segments of each car's circuit (the name is ours): 0x2c vectors, which the vector constructor
    // iterator constructs
    std::vector<C_racing_osegment *> osegments[RACING_SEGMENT_IDS];
    C_racing_osegment current_segment;  // 0x594, the player's car's segment now, a copy of the circuit's (the name is ours)
    // The segment of the car's list the copy is of, and the point of it TickSegments is at (the names are ours)
    uint segment_index;                 // 0x63c
    uint point_index;                   // 0x640
    S_vector prev_car_pos;               // 0x644, a position (the player's car's, GameInit's)
    C_actor *podium_actors[PODIUM_PLACES * 2]; // 0x650, CreatePodium's (the names are ours)
    I3D_model *podium_frames[PODIUM_PLACES * 2]; // 0x668, the models loaded for them
    C_racing_timer power_timer;         // 0x680

public:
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

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    bool IsMissionRace() const
    {
        return mission_race;
    }
    void SetMissionRace(bool b)
    {
        mission_race = b;
    }
    void SetDamageAsked(bool b)
    {
        damage_asked = b;
    }
    bool IsRepeatRace() const
    {
        return repeat_race;
    }
    void SetRepeatRace(bool b)
    {
        repeat_race = b;
    }
    std::vector<C_circuit *> &GetCircuits()
    {
        return circuits;
    }
    std::vector<C_championship *> &GetChamps()
    {
        return champs;
    }
    int GetRaceType() const
    {
        return race_type;
    }
    void SetRaceType(int value)
    {
        race_type = value;
    }
    int GetRaceMode() const
    {
        return race_mode;
    }
    void SetRaceMode(int value)
    {
        race_mode = value;
    }
    C_champ_circuit *GetCurrentChampCircuit() const
    {
        return current_champ_circuit;
    }
    C_championship *GetCurrentChamp() const
    {
        return current_champ;
    }
    int GetDifficulty() const
    {
        return difficulty;
    }
    void SetDifficulty(int value)
    {
        difficulty = value;
    }
    C_opponent &GetHumanOpponent()
    {
        return human_opponent;
    }
    C_opponent *GetChampOpponent(int index) const
    {
        return champ_opponents[index];
    }
    C_opponent *const *GetChampOpponents() const
    {
        return champ_opponents;
    }
    int GetLaps() const
    {
        return laps;
    }
    void SetLaps(int value)
    {
        laps = value;
    }
    void SetSavedLaps(int value)
    {
        saved_laps = value;
    }
    uint NumOpponents() const
    {
        return num_opponents;
    }
    int GetRaceState() const
    {
        return race_state;
    }
    bool IsMirror() const
    {
        return mirror;
    }
    void SetMirror(bool b)
    {
        mirror = b;
    }
    bool IsReplay() const
    {
        return replay;
    }
    void SetReplay(bool b)
    {
        replay = b;
    }
    bool IsDamage() const
    {
        return damage;
    }
    C_racing_timer &GetRcamTimer()
    {
        return rcam_timer;
    }
    std::vector<C_racing_osegment *> &GetOsegment(int index)
    {
        return osegments[index];
    }
};

extern C_racing *CRacing;

// The callbacks of the qsorts of InitRacers and FillChampResults
int __cdecl compareQtime(const void *a, const void *b);
int __cdecl compareChampPoint(const void *a, const void *b);
int __cdecl comparePos(const void *a, const void *b);

// What the PC's racing menu and file 33 (the segments) use of racing.cpp: the car's segment from its id (PS2 name)
uint GetSegmentIdFromCarIdG(uint car_id);

// multiloop.cpp's: the racing's menus (g_m_race.cpp), with CRacing created
void ExecuteRacingMenu();
// multiloop.cpp's pieces (PS2 names but StartPodiumCutscene and EndPodiumCutscene, the PC's own): the menu's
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
