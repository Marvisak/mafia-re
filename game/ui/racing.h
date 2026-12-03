#pragma once

#include "Main.h"

#include <vector>

class C_car;
class C_web_node;

// A gate of a circuit (PS2 C_racing_gate, which PS2's InternTestGate takes). Only what the race cameras read.
class C_racing_gate
{
public:
    uchar unknown_0[0x1c];
    int number;                         // 0x1c (PS2 0x20), the gate's number on the circuit (the name is ours)
};

// One of a circuit's race cameras (PS2's name isn't known; ours): PS2's C_circuit::DetermineRaceCams gives it the
// circuit's two gates nearest to its node, the lower number first
struct S_circuit_race_cam
{
    C_web_node *node;                   // 0x0, the path web's node it stands by (the name is ours)
    C_racing_gate *gate_from;           // 0x4
    C_racing_gate *gate_to;             // 0x8
};

// A circuit of the races (PS2 C_circuit, racing.cpp). Only what the race cameras read; the vectors' names are ours.
class C_circuit
{
public:
    uchar unknown_0[0x40];
    std::vector<C_racing_gate *> gates;             // 0x40 (PS2 0x50, a gif::vector)
    uchar unknown_50[0x7c];
    std::vector<S_circuit_race_cam *> race_cams;    // 0xcc (PS2 0x7c)
};

// A car in the race (PS2 C_opponent). Only what the race camera and the scripts read.
class C_opponent
{
public:
    uchar unknown_0[0x20];
    // 0x20, the driver's model, its index in tables\playerindex.def (G_CarDatabase::GetPlayerModel's), which
    // RACING_CHANGE_MODEL gives the human (the name is ours)
    uint driver_model;
    uchar unknown_24[4];
    C_car *car;                         // 0x28 (PS2 0x134)
    uchar unknown_2c[0x28];             // 0x2c
    // 0x54 (PS2 0x13c), the gate the opponent passed last, which PS2's TestGate tests the next from (the name is ours)
    C_racing_gate *gate;
    uchar unknown_58[8];
    int id;                             // 0x60, what RACING_CHANGE_MODEL looks the opponent up by (the name is ours)

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours)
    // FUNCTION: GAME 0x47a370
    int GetId() const
    {
        return id;
    }
};

class C_car;
class C_driver;

// The racing championship (PS2 C_racing, racing.cpp), 0x688 bytes, which exists while its menu runs. Only what main
// and the race camera use so far.
class C_racing
{
public:
    C_racing();
    ~C_racing();

    // PS2 names
    void GameInit();
    void GameDone();
    // The race by the time passed, which C_game::Tick calls (PS2 name)
    void Tick(uint time);
    // The race's part of a replay, size bytes, which G_LoadSaveClass::ReplayLoad reads (PS2 name)
    void LoadReplay(uint size, void *data);
    // The circuit raced (PS2 name): out of line, in racing.cpp
    C_circuit *GetCurrentCircuit();
    // The car in the way of a driver's car in a race, which C_driver::PredvidaciKolize asks for (PS2 name)
    C_car *TestniPredvidaciKolize(C_car *car, C_driver *driver);

    uchar unknown_0;
    // 0x1, set by RacingMisse06, which creates the racing for mission 6's race: C_game::Done deletes the racing then
    // (the name is ours)
    bool mission_race;
    uchar unknown_2[0x2a];
    C_circuit *current_circuit;         // 0x2c (the name is ours, after PS2's GetCurrentCircuit)
    uchar unknown_30[0x208];
    // The race's cars (the names are ours), two counts of them: RACING_CHANGE_MODEL walks opponent_count of them (most
    // likely PS2's GetOpponentCount's, 0xac0, which AddOpponents counts up), the race camera num_opponents
    C_opponent *opponents[0x18];        // 0x238 (PS2 0xa3c)
    int opponent_count;                 // 0x298
    uint num_opponents;                 // 0x29c (PS2 0xac8)
    uchar unknown_2a0[0x27];
    bool unknown_2c7;                   // 0x2c7 (PS2 0xb07), the humans take hits only while it is set
    uchar unknown_2c8[0x3c0];           // 0x2a0

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours; the count's
    // most likely PS2's, an accessor of 0xac0)
    // FUNCTION: GAME 0x47a380
    C_opponent **GetOpponents()
    {
        return opponents;
    }
    // FUNCTION: GAME 0x47a390
    int GetOpponentCount() const
    {
        return opponent_count;
    }
};

extern C_racing *CRacing;

// The championship's menu, with CRacing created (PS2's file isn't known, perhaps g_m_race.cpp)
void ExecuteRacingMenu();
// The racing mission's (mission 6's) race, which its script starts (PS2 name, after ExecuteRacingMenu as on the PC;
// the parameters' meaning isn't known)
void RacingMisse06(uint a, uint b, uint c, uint d);
// The race's frame, which C_game::Tick calls (PS2 name; the result's meaning isn't known, the caller converts it to a
// float as an unsigned int)
uint RacingMisse06ExecuteLoop();
