#pragma once

#include "ui/g_menu.h"
#include "ui/racing.h"

class C_champ_circuit;

// The racing menus' results, what MenuCloseAll gives ExecuteRacingMenu, RunRacing and C_racing::EndRace (the names are
// ours, after the items that return them; the ones by value are items the menus' definitions don't have)
#define RACEMENU_RESULT_EXIT 0x27
#define RACEMENU_RESULT_PRACTICE 0x2a           // a race's practice, its qualifying, the race and its replay
#define RACEMENU_RESULT_QUALIFY 0x2b
#define RACEMENU_RESULT_RACE 0x2c
#define RACEMENU_RESULT_REPLAY 0x2d
#define RACEMENU_RESULT_UNUSED 0x2e
#define RACEMENU_RESULT_CONTINUE 0x2f           // the results' Continue
#define RACEMENU_RESULT_30 0x30                 // GM_SingleRaceResults' item 0x1f6, which no menu file has
#define RACEMENU_RESULT_31 0x31                 // its item 0x1f7, likewise
#define RACEMENU_RESULT_RETRY 0x32
#define RACEMENU_RESULT_CHAMP_CONTINUE 0x33
#define RACEMENU_RESULT_BONUS_CAR 0x34                 // the bonus car's
#define RACEMENU_RESULT_39 0x39                 // the results' item 0x2c6, which no menu file has
#define RACEMENU_RESULT_3A 0x3a                 // item 0x2c7, likewise
#define RACEMENU_RESULT_NONE 0x100001           // while no menu has returned one (the name is a guess)

// The first championship's item in the championship's menu, "ROUND 1": its text is its id, and the next ones follow
// (the name is ours)
#define CHAMPIONSHIP_ROUND 0x1b8

// The racing menus (PS2 g_m_race.cpp, the PC's file at 0x5e4920-0x5e84bc, docs/game-files.md), in PS2's order, and
// the PC's own GM_SelectChampCarManufacturer. Each menu's OnBeforeCreate is inline, its copy after the first function
// that constructs the menu (multiloop.cpp's, this file's, g_m_func.cpp's or racing.cpp's). The ones that clear
// MENUF_DRAW_PARENT draw without the menu under them. The sizes are the original's (the constructors' `new`); the
// members nothing reads are placeholders by offset.

// The racing's main menu, "racing", 0x30 bytes: ExecuteRacingMenu runs it
// VTABLE: GAME 0x625264
class GM_Racing : public GM_Menu
{
public:
    // FUNCTION: GAME 0x549ce0
    virtual const char *OnBeforeCreate()
    {
        flags &= ~MENUF_DRAW_PARENT;
        // STRING: GAME 0x6362f4
        return "racing";
    }
    virtual int OnClick(uint id);
    virtual int OnTick(uint time);
    virtual int OnChange(GM_Component *active, GM_Component *);

    // The racing's menus and the single race's, with the second menu's (the car's and the race's start) for the
    // flag; and the racing's, the championship's and, from mode 1 on, the round's and from mode 2 on the race's
    // (static, the mode in ecx). They return the last one opened, the one the player acts in.
    static GM_Menu *OpenMenuForSingleRace(bool second);
    static GM_Menu *OpenMenuForChampionship(int mode);
};

// The single race, "singlerace", 0x74 bytes
// VTABLE: GAME 0x627620
class GM_SingleRace : public GM_Menu
{
public:
    // FUNCTION: GAME 0x5e4a20
    virtual const char *OnBeforeCreate()
    {
        flags &= ~MENUF_DRAW_PARENT;
        // STRING: GAME 0x63839c
        return "singlerace";
    }
    virtual int OnCreate();
    virtual int OnCloseChild(GM_Menu *child, uint, uint);
    virtual int OnClick(uint id);
    virtual int OnTick(uint time);

private:
    uint car;                           // 0x30, the chosen car's id in the car database, -1 for none (the name is ours)
    char picture[0x40];                 // 0x34, "circuit<n>.bmp", the circuit's picture (the name is ours)
};

// The circuit's choice, "selectcircuit", 0x74 bytes
// VTABLE: GAME 0x627710
class GM_SelectCircuit : public GM_Menu
{
public:
    // FUNCTION: GAME 0x5e5030
    virtual const char *OnBeforeCreate()
    {
        flags &= ~MENUF_DRAW_PARENT;
        // STRING: GAME 0x638400
        return "selectcircuit";
    }
    virtual int OnCreate();
    virtual int OnClick(uint id);
    virtual int OnChange(GM_Component *active, GM_Component *);

private:
    char picture[0x44];                 // 0x30, "circuit<n>.bmp", the picture's file name (the name is ours)
};

// The car's manufacturer, "selectcarmanufacturer" (PS2's GM_SelectCarManufacturer), 0x3c bytes (PS2's 0x38), which the
// free ride's car button opens, and the single race's menus too: a manufacturer's item opens the car models' menu,
// which puts the car it chooses into chosen; OnCloseChild then gives it to car and closes the menu with 1. Its
// constructor is inline (the free ride's OnClick has it), and its OnBeforeCreate's copy is g_m_func.cpp's, after the
// free ride's OnClick.
// VTABLE: GAME 0x627494
class GM_SelectCarManufacturer : public GM_Menu
{
public:
    GM_SelectCarManufacturer(uint *car, uint race_cars) : car(car), race_cars(race_cars) {}

    virtual const char *OnBeforeCreate();
    virtual int OnCreate();
    virtual int OnCloseChild(GM_Menu *child, uint, uint);
    virtual int OnClick(uint id);

private:
    uint *car;                          // 0x30, where the car's descriptor goes (the names are ours)
    uint chosen;                        // 0x34, the car models' menu's car, -1 from OnCreate
    // 0x38, the race cars the menu offers, RaceCarsGetEnabled's bits (the name is a guess), which OnCreate reads
    // outside a race
    uint race_cars;
};

// Without the menu under it
// FUNCTION: GAME 0x5e1db0
inline const char *GM_SelectCarManufacturer::OnBeforeCreate()
{
    flags &= ~MENUF_DRAW_PARENT;
    // STRING: GAME 0x6382ac
    return "selectcarmanufacturer";
}

// The car's model, "selectcarmodel", 0x4c bytes: the manufacturer's menu opens it
// VTABLE: GAME 0x627740
class GM_SelectCarModel : public GM_Menu
{
public:
    GM_SelectCarModel(uint manufacturer, uint *chosen) : manufacturer(manufacturer), chosen(chosen) {}

    // FUNCTION: GAME 0x5e5610
    virtual const char *OnBeforeCreate()
    {
        flags &= ~MENUF_DRAW_PARENT;
        // STRING: GAME 0x638420
        return "selectcarmodel";
    }
    virtual int OnCreate();
    virtual int OnClose();
    virtual int OnCloseChild(GM_Menu *child, uint, uint);
    virtual int OnClick(uint id);
    virtual int OnChange(GM_Component *active, GM_Component *);

private:
    uint manufacturer;                  // 0x30, the manufacturer's number (its item's id - 0x64), whose cars the menu lists
    std::vector<uint> cars;             // 0x34, the manufacturer's cars, one item each
    uint *chosen;                       // 0x44, where the chosen car goes (the manufacturer's chosen)
    uint car;                           // 0x48, the car the modification's menu puts its descriptor into (not set by the constructor)
};

// The car's modification (its color), "selectcarmodification", 0x3c bytes: the car models' menu opens it
// VTABLE: GAME 0x627770
class GM_SelectCarModification : public GM_Menu
{
public:
    GM_SelectCarModification(uint car, uint *chosen) : car(car), chosen(chosen) {}

    // FUNCTION: GAME 0x5e5a10
    virtual const char *OnBeforeCreate()
    {
        // STRING: GAME 0x638460
        return "selectcarmodification";
    }
    virtual int OnCreate();
    virtual int OnClick(uint id);

private:
    uint car;                           // 0x30, the car (its descriptor); the chosen variant goes into it
    uint *chosen;                       // 0x34, where the chosen car's descriptor goes (the car models' menu's car)
    uint unknown_38;                    // 0x38, the last dword: not set by the constructor, nothing reads it
};

// The opponents' choice, "selectopponents", 0x80 bytes
// VTABLE: GAME 0x6276e0
class GM_SelectOpponents : public GM_Menu
{
public:
    // FUNCTION: GAME 0x5e5050
    virtual const char *OnBeforeCreate()
    {
        // STRING: GAME 0x638410
        return "selectopponents";
    }
    virtual int OnCreate();
    virtual int OnCloseChild(GM_Menu *child, uint, uint);
    virtual int OnClick(uint id);

private:
    uint cars[10];                      // 0x30, each slot's car (a descriptor), 0 for an empty one
    uchar unknown_58[0x28];             // 0x58, ten dwords after cars to the class's end, nothing reads them
};

// The single race's second page, "singleracesecond", 0x34 bytes
// VTABLE: GAME 0x627650
class GM_SingleRaceSecond : public GM_Menu
{
public:
    // FUNCTION: GAME 0x5e4b80
    virtual const char *OnBeforeCreate()
    {
        flags &= ~MENUF_DRAW_PARENT;
        // STRING: GAME 0x6383b8
        return "singleracesecond";
    }
    virtual int OnCreate();
    virtual int OnClick(uint id);

private:
    uint car;                           // 0x30, the human's car (its id in the car database), which OnCreate reads from the racing
};

// A single race's results, "singleraceresults", 0xc0 bytes: C_racing::EndRace runs it
// VTABLE: GAME 0x625330
class GM_SingleRaceResults : public GM_Menu
{
public:
    GM_SingleRaceResults() : unknown_30(0), unknown_34(200) {}

    // FUNCTION: GAME 0x556f30
    virtual const char *OnBeforeCreate()
    {
        // STRING: GAME 0x6364ec
        return "singleraceresults";
    }
    virtual int OnCreate();
    virtual int OnKey(uchar key, uint);
    virtual int OnClick(uint id);
    virtual int OnTick(uint time);

private:
    int unknown_30;                     // 0x30, 0 from the constructor, nothing reads it
    int unknown_34;                     // 0x34, 200 from the constructor, nothing reads it
    uchar unknown_38[0x84];             // 0x38, PS2's text buffer, unused
    // 0xbc, the time OnTick counts up to a second: the menu then makes its components again (PS2's text buffer here
    // isn't used; the name is a guess)
    uint refresh_time;
};

// The damage and difficulty choice before a race, "damageanddifficulty", 0x34 bytes: C_racing::Tick runs it
// VTABLE: GAME 0x6252a0
class GM_DamageDifficulty : public GM_Menu
{
public:
    // FUNCTION: GAME 0x5564d0
    virtual const char *OnBeforeCreate()
    {
        // STRING: GAME 0x6364ac
        return "damageanddifficulty";
    }
    virtual int OnCreate();
    virtual int OnClick(uint id);

private:
    // 0x30, the racing's difficulty, which OnCreate reads and OK stores (the name is ours): 0 to 4, the texts of
    // DAMAGEDIFFICULTY_TEXT_FIRST on
    uint difficulty;
};

// The championship, "championship", 0x30 bytes
// VTABLE: GAME 0x6275f0
class GM_Championship : public GM_Menu
{
public:
    // FUNCTION: GAME 0x5e4a40
    virtual const char *OnBeforeCreate()
    {
        // STRING: GAME 0x6383a8
        return "championship";
    }
    virtual int OnCreate();
    virtual int OnClick(uint id);
    virtual int OnTick(uint time);
};

// The championship's round, "selectinround", 0x38 bytes
// VTABLE: GAME 0x6276b0
class GM_SelectInRound : public GM_Menu
{
public:
    // FUNCTION: GAME 0x5e4d20
    virtual const char *OnBeforeCreate()
    {
        // STRING: GAME 0x6383cc
        return "selectinround";
    }
    // The championship and its index in the racing's: its circuits, and the window's text, the championship item's id
    // (which is its text's)
    GM_SelectInRound(C_championship *champ, uint index) : circuits(&champ->circuits), text_id(index + CHAMPIONSHIP_ROUND) {}
    // The same with the circuits taken before (the championship's menu opens it so, its item's id the text's)
    GM_SelectInRound(std::vector<C_champ_circuit *> *circuits, uint text_id) : circuits(circuits), text_id(text_id) {}

    virtual int OnCreate();
    virtual int OnClick(uint id);
    // The original's is GM_Championship::OnTick's (0x5e6fc0), folded
    virtual int OnTick(uint time);

private:
    std::vector<C_champ_circuit *> *circuits; // 0x30, the championship's (the names are ours)
    uint text_id;                       // 0x34, the window's text
};

// The championship's race, "championshiprace", 0x34 bytes
// VTABLE: GAME 0x627680
class GM_ChampionshipRace : public GM_Menu
{
public:
    // FUNCTION: GAME 0x5e4d30
    virtual const char *OnBeforeCreate()
    {
        flags &= ~MENUF_DRAW_PARENT;
        // STRING: GAME 0x6383dc
        return "championshiprace";
    }
    virtual int OnCreate();
    virtual int OnCloseChild(GM_Menu *child, uint, uint);
    virtual int OnClick(uint id);

private:
    // 0x30, the human's car (its id in the car database), which the garage's menu changes (the name is ours)
    uint car;
};

// What ExecuteMenu returns for the menu of a race under way besides GAMEMENU_RESULT_EXIT and GAMEMENU_RESULT_RESUME (the
// name is ours): Skip Race
#define GAMEMENURACING_RESULT_SKIP 0x23

// The menu of a race under way, "gamemenuracing", 0x30 bytes: RunRacing runs it
// VTABLE: GAME 0x625234
class GM_GameMenuRacing : public GM_Menu
{
public:
    // FUNCTION: GAME 0x549910
    virtual const char *OnBeforeCreate()
    {
        // STRING: GAME 0x6362a4
        return "gamemenuracing";
    }
    virtual int OnClick(uint id);
};

// The championship's results, "championshipresults", 0xc0 bytes: C_racing::EndRace runs it
// VTABLE: GAME 0x625300
class GM_ChampionshipResults : public GM_Menu
{
public:
    GM_ChampionshipResults() : unknown_30(0), unknown_34(200) {}

    // FUNCTION: GAME 0x556f40
    virtual const char *OnBeforeCreate()
    {
        // STRING: GAME 0x636500
        return "championshipresults";
    }
    virtual int OnCreate();
    // The original's is GM_SingleRaceResults' (0x5e6c10), folded
    virtual int OnKey(uchar key, uint);
    virtual int OnClick(uint id);
    virtual int OnTick(uint time);

private:
    int unknown_30;                     // 0x30, 0 from the constructor, nothing reads it
    int unknown_34;                     // 0x34, 200 from the constructor, nothing reads it
    uchar unknown_38[0x84];             // 0x38, PS2's text buffer, unused
    // 0xbc, the time in milliseconds to the next MenuExchange, 500 from OnCreate (the name is ours): the tick
    // counts it down and makes the menu again, which shows the standings of the racers still driving
    uint exchange_timer;
};

// The championship's car manufacturer, "selectchampcarmanufacturer" (PC only, the name is ours, after its menu), 0x3c
// bytes: the championship's race opens it
// VTABLE: GAME 0x6277a0
class GM_SelectChampCarManufacturer : public GM_Menu
{
public:
    // Inline: the championship's menu has it expanded (0x5e7740); the car goes where car points
    GM_SelectChampCarManufacturer(uint *car) : car(car), race_cars(-1) {}

    // FUNCTION: GAME 0x5e7870
    virtual const char *OnBeforeCreate()
    {
        flags &= ~MENUF_DRAW_PARENT;
        // STRING: GAME 0x638494
        return "selectchampcarmanufacturer";
    }
    virtual int OnCreate();
    virtual int OnCloseChild(GM_Menu *child, uint, uint);
    virtual int OnClick(uint id);

private:
    uint *car;                          // 0x30, where the car's descriptor goes (the names are ours)
    uint chosen;                        // 0x34, the car models' menu's car, -1 from OnCreate
    uint race_cars;                     // 0x38, -1 from the constructor: OnCreate reads it without a racing
};

// The bonus car a championship wins, "bonus_car", 0x34 bytes: C_racing::EndRace runs it with the car's id
// VTABLE: GAME 0x6252d0
class GM_BonusCar : public GM_Menu
{
public:
    GM_BonusCar(uint car_id)
    {
        car = car_id;
    }

    // FUNCTION: GAME 0x556f50
    virtual const char *OnBeforeCreate()
    {
        // STRING: GAME 0x636514
        return "bonus_car";
    }
    virtual int OnCreate();
    virtual int OnClick(uint id);

private:
    uint car;                           // 0x30, the car's descriptor (the name is ours)
};
