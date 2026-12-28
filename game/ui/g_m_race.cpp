// The racing menus (PS2 g_m_race.cpp, whose first function is GM_Racing::OnClick too; the PC's file is the one at
// 0x5e4920-0x5e84bc, docs/game-files.md), in PS2's order: the racing's main menu, the single race and its choices
// (circuit, car, opponents), the results, the championship and its rounds, the race's menu, the bonus car. The classes
// are in g_m_race.h.

#include "ui/g_m_race.h"
#include "ui/g_m_comps.h"
#include "ui/racing.h"
#include "ui/g_loadsave.h"
#include "ui/g_textdb.h"
#include "ijoy.h"
#include "ui/g_m_func.h"

#include <stdio.h>
#include <string.h>

// The single race's items (tables\menu\singlerace.mnu; the names are ours)
#define SINGLERACE_CIRCUIT 0x1d7
#define SINGLERACE_CAR 0x1d8
#define SINGLERACE_OPPONENTS 0x1da
#define SINGLERACE_TRACK_MODE 0x1db
#define SINGLERACE_DAMAGE 0x1dc
#define SINGLERACE_LAPS 0x1dd
#define SINGLERACE_RACE 0x1de
#define SINGLERACE_DISABLED 0x1df       // always disabled
#define SINGLERACE_EXIT 0x1e0
#define SINGLERACE_CIRCUIT_NAME 0xc
#define SINGLERACE_PICTURE 0x64
#define SINGLERACE_CAR_NAME 0xc8

// The circuit's menu's items (tables\menu\selectcircuit.mnu; the names are ours)
#define SELECTCIRCUIT_ITEM 0x64         // the first circuit's, the others follow; one above 0x96 at most
#define SELECTCIRCUIT_ITEM_END 0x96
#define SELECTCIRCUIT_BACK 0x1f4
#define SELECTCIRCUIT_LINE 0x1f5
#define SELECTCIRCUIT_PICTURE 0x3e8

// The car manufacturer's menu's items (selectcarmanufacturer.mnu): the manufacturers' by their numbers
#define SELECTCARMANUFACTURER_ITEM 0x64
#define SELECTCARMANUFACTURER_ITEM_END 0x96
#define SELECTCARMANUFACTURER_BACK 0x1f4
#define MANUFACTURERS 20                // the manufacturers, the text database's from TEXT_MANUFACTURER on

// The freeride cars' letter Z (FreerideEnableCar's bit for it, G_LoadSaveClass::freeride_cars), which the menus always
// allow (the name is a guess)
#define FREERIDE_CARS_Z (1 << ('Z' - 'A'))

// The car model's menu's items (selectcarmodel.mnu)
#define SELECTCARMODEL_NAME 6           // the car's name above its description
#define SELECTCARMODEL_PICTURE 8        // car<n>.bmp
#define SELECTCARMODEL_DESCRIPTION 0xa
#define SELECTCARMODEL_ITEM 0x64        // the first car's
#define SELECTCARMODEL_ITEM_END 0x96
#define SELECTCARMODEL_BACK 0x1f4
#define SELECTCARMODEL_LINE 0x1f5

// The car modification's menu's items (selectcarmodification.mnu)
#define SELECTCARMODIFICATION_ITEM 0x64 // the first color's
#define SELECTCARMODIFICATION_ITEM_END 0x96
#define SELECTCARMODIFICATION_LINE 0xa
#define SELECTCARMODIFICATION_BACK 0x1f5
#define SELECTCARMODIFICATION_OK 0x1f4  // not in the menu

// The opponents' menu's items (selectopponents.mnu)
#define SELECTOPPONENTS_ITEM 0x64       // the first slot's, as many as the circuit has racers
#define SELECTOPPONENTS_ITEM_END 0x96
#define SELECTOPPONENTS_OK 0x1f4
#define SELECTOPPONENTS_CANCEL 0x1f5

// The single race's second page's items, tables\menu\singleracesecond.mnu (the names are ours, after their texts): the
// circuit's picture, name and the car's, the best times' lists (the numbers' items, the names' 0x64 and the times' 0xc8
// above them) and each item's copies below it
#define SINGLERACESECOND_PICTURE 0x64
#define SINGLERACESECOND_CIRCUIT 0xc
#define SINGLERACESECOND_CAR 0xc8
#define SINGLERACESECOND_PRACTICE 0x1c3
#define SINGLERACESECOND_QUALIFY 0x1c4
#define SINGLERACESECOND_RACE 0x1c5
#define SINGLERACESECOND_UNKNOWN_1C6 0x1c6      // an item PS2 has too, the menu file doesn't; no text of that id either
#define SINGLERACESECOND_DAMAGE 0x1c8           // the menu doesn't have it (the name is a guess, after its texts)
#define SINGLERACESECOND_BACK 0x1c9
#define SINGLERACESECOND_TIMES 0x44c            // the best times' numbers
#define SINGLERACESECOND_TIME_NAMES 0x4b0
#define SINGLERACESECOND_TIME_VALUES 0x514
#define SINGLERACESECOND_COMPETITORS 0x5dc      // the competitors' numbers
#define SINGLERACESECOND_COMPETITOR_NAMES 0x640
#define SINGLERACESECOND_NAME_OFFSET 0x64       // the names' items are the numbers' + this, the times' + 0xc8
#define SINGLERACESECOND_TIME_OFFSET 0xc8

// The text database's "Damage on" and "Damage off" (the names are guesses, after the item's id)
#define TEXT_DAMAGE_ON 0x1ca
#define TEXT_DAMAGE_OFF 0x1cb

// The single race's results' items, tables\menu\singleraceresults.mnu (the names are ours, after their texts): the
// "You finished" line and the best lap and race times under it, the new record, the best lap times' list (the
// numbers', names' and times' items, their copies below), the race's competitors by their places (numbers, names,
// points and times: the item of a place is the first one's + place - 1) and OnClick's items
#define SINGLERACERESULTS_WINDOW 1              // its title the kind of race; the F2 toggle hides the results with it
#define SINGLERACERESULTS_FINISHED 0x65
#define SINGLERACERESULTS_BEST_LAP 0x69
#define SINGLERACERESULTS_RACE_TIME 0x6a
#define SINGLERACERESULTS_RECORD 0x6e           // "New Record:", its label and time hidden without one
#define SINGLERACERESULTS_RECORD_LAP 0x6f
#define SINGLERACERESULTS_RECORD_TIME 0x70
#define SINGLERACERESULTS_CONTINUE 0x1f5
#define SINGLERACERESULTS_UNKNOWN_1F6 0x1f6     // OnClick has these two and 0x2c6, 0x2c7 too, the menu file doesn't
#define SINGLERACERESULTS_UNKNOWN_1F7 0x1f7
#define SINGLERACERESULTS_RETRY 0x1f8
#define SINGLERACERESULTS_UNKNOWN_2C6 0x2c6
#define SINGLERACERESULTS_UNKNOWN_2C7 0x2c7
#define SINGLERACERESULTS_TIMES 0x44c           // the best lap times' numbers, names' and times'
#define SINGLERACERESULTS_TIME_NAMES 0x4b0
#define SINGLERACERESULTS_TIME_VALUES 0x514
#define SINGLERACERESULTS_COMPETITORS 0x5dc     // the competitors' numbers, names', points' and times'
#define SINGLERACERESULTS_COMPETITOR_NAMES 0x640
#define SINGLERACERESULTS_POINTS 0x6a4
#define SINGLERACERESULTS_TOTAL_TIMES 0x708

// The text database's results' titles by the race's mode, the ordinals ("1st!;2nd!;..."), "You finished ", "New
// Record:", "DNF" and "You did not finish" (the names are ours, after the texts)
#define TEXT_RESULTS_PRACTICE 0x20f
#define TEXT_RESULTS_QUALIFYING 0x210
#define TEXT_RESULTS_RACE 0x211
#define TEXT_YOU_FINISHED 0x212
#define TEXT_ORDINALS 0x213
#define TEXT_NEW_RECORD 0x216
#define TEXT_DNF 0x21b
#define TEXT_YOU_DID_NOT_FINISH 0x231

// The damage and difficulty's items, tables\menu\damageanddifficulty.mnu (the names are ours, after their texts)
#define DAMAGEDIFFICULTY_DIFFICULTY 0xa         // "<Very easy>": the difficulty's text
#define DAMAGEDIFFICULTY_OPPONENT_CARS 0xb      // "Opponent Cars:", a choice of two texts: the racing's damage
#define DAMAGEDIFFICULTY_OK 0x1f4
#define DAMAGEDIFFICULTY_CANCEL 0x1f5

// The difficulties' texts, "<Very easy>" to "<Extreme>", and the opponent cars' two (the names are ours)
#define DIFFICULTY_TEXT_FIRST 0x1ef
#define DIFFICULTY_COUNT 5
#define TEXT_OPPONENT_CARS_FIRST 0x327
#define TEXT_OPPONENT_CARS_LAST 0x328

// The championship's items, tables\menu\championship.mnu (the names are ours, after their texts): the class's title
// and the round's item, each with a copy for each championship below it, and the exit's. A championship's round item
// has the number of the championship on from CHAMPIONSHIP_ROUND; its text is its id.
#define CHAMPIONSHIP_WINDOW 1
#define CHAMPIONSHIP_CLASS 0x64                 // "Class A": the texts of CHAMPIONSHIP_CLASS_TEXT on
#define CHAMPIONSHIP_CLASS_TEXT 0x1b1
#define CHAMPIONSHIP_UNKNOWN_1A6 0x1a6          // moved with the exit's, the menu file doesn't have it, nor a text
#define CHAMPIONSHIP_EXIT 0x1a7
#define CHAMPIONSHIP_MAX 20                     // the round items' limit, to 0x1cc

// The championship's round's items, tables\menu\selectinround.mnu (the names are ours): the circuit's item and the
// copies below it
#define SELECTINROUND_WINDOW 1
#define SELECTINROUND_CIRCUIT 0x64              // "Unavailable": the circuit's name
#define SELECTINROUND_BACK 0x1f4
#define SELECTINROUND_MAX 50                    // the circuit items' limit, to 0x96

// The championship's race's items, tables\menu\championshiprace.mnu (the names are ours, after their texts): the
// circuit's, its picture and the car's name, the best times' lists and the competitors' (the numbers' items, the
// names' 0x64 and the times' or points' 0xc8 above them)
#define CHAMPIONSHIPRACE_WINDOW 1               // "Race %d", the championship's text
#define CHAMPIONSHIPRACE_CIRCUIT 0xc
#define CHAMPIONSHIPRACE_PICTURE 0x64
#define CHAMPIONSHIPRACE_CAR 0xc8
#define CHAMPIONSHIPRACE_PRACTICE 0x1c3
#define CHAMPIONSHIPRACE_QUALIFY 0x1c4
#define CHAMPIONSHIPRACE_RACE 0x1c5
#define CHAMPIONSHIPRACE_REPLAY 0x1c6           // the menu doesn't have it
#define CHAMPIONSHIPRACE_GARAGE 0x1c7
#define CHAMPIONSHIPRACE_DAMAGE 0x1c8           // the difficulty and damage's menu
#define CHAMPIONSHIPRACE_BACK 0x1c9
#define CHAMPIONSHIPRACE_TIMES 0x44c
#define CHAMPIONSHIPRACE_TIME_NAMES 0x4b0
#define CHAMPIONSHIPRACE_TIME_VALUES 0x514
#define CHAMPIONSHIPRACE_COMPETITORS 0x5dc
#define CHAMPIONSHIPRACE_COMPETITOR_NAMES 0x640
#define CHAMPIONSHIPRACE_COMPETITOR_POINTS 0x6a4
#define CHAMPIONSHIPRACE_NAME_OFFSET 0x64       // the names' items are the numbers' + this, the times' and points' + 0xc8
#define CHAMPIONSHIPRACE_TIME_OFFSET 0xc8

// The race's menu's items, tables\menu\gamemenuracing.mnu (the names are ours, after their texts)
#define GAMEMENURACING_EXIT 0x3e9
#define GAMEMENURACING_OPTIONS 0x3ea
#define GAMEMENURACING_SKIP 0x3eb
#define GAMEMENURACING_RESUME 0x3ec

// The championship results' items, tables\menu\championshipresults.mnu (the names are ours, after their texts)
#define CHAMPRESULTS_WINDOW 1           // "Racing:", its title the kind of race
#define CHAMPRESULTS_PLACE 0x65         // "You are 1st!"
#define CHAMPRESULTS_BEST_LAP 0x69      // the best lap's time
#define CHAMPRESULTS_TOTAL_TIME 0x6a    // the race's time
#define CHAMPRESULTS_RECORD_LABEL 0x6e  // "New Record:"
#define CHAMPRESULTS_RECORD_TEXT 0x6f   // "Best Total Race Time"
#define CHAMPRESULTS_RECORD_TIME 0x70
#define CHAMPRESULTS_CONTINUE 0x1f5
#define CHAMPRESULTS_RETRY 0x1f8
#define CHAMPRESULTS_UNKNOWN_2C6 0x2c6          // OnClick has these two, the menu file doesn't; no text
#define CHAMPRESULTS_UNKNOWN_2C7 0x2c7
// The best times' three columns, each racer's row a copy of the first, below it: the place, the name, the time
#define CHAMPRESULTS_TIME_PLACE 0x44c
#define CHAMPRESULTS_TIME_NAME 0x4b0
#define CHAMPRESULTS_TIME 0x514
// The championship's standings, the same columns: the place, the racer and his car, the points
#define CHAMPRESULTS_STANDING_PLACE 0x5dc
#define CHAMPRESULTS_STANDING_NAME 0x640
#define CHAMPRESULTS_STANDING_POINTS 0x6a4
#define CHAMPRESULTS_COLUMN 0x64        // the distance between a column's id and the next one's

// The text database's racing-day texts: "Practice Race Results:", "Qualifying Results:", "Race Results:" (race_mode 1
// to 3), "You are ", and the places' words, "1st!;2nd!;3rd!;4th;...", separated by semicolons (the names are ours)
#define TEXT_YOU_ARE 0x224
#define TEXT_PLACES 0x225

// The championship's car menu's items, tables\menu\selectchampcarmanufacturer.mnu (the names are ours)
#define SELECTCHAMPCAR_WINDOW 1         // "Garage:"
#define SELECTCHAMPCAR_FIRST 0x64       // the first manufacturer's, the others copies of it below
#define SELECTCHAMPCAR_END 0x96         // above the last manufacturer's id
#define SELECTCHAMPCAR_BACK 0x1f4
#define SELECTCHAMPCAR_LINE 0x1f5       // the line above BACK
#define TEXT_MANUFACTURER 0x244         // the first manufacturer's name, "Bolt"; the cars' manufacturers' numbers on

// The bonus car's items, tables\menu\bonus_car.mnu (the names are ours)
#define BONUSCAR_NAME 0xa               // "Car Name"
#define BONUSCAR_PICTURE 0xb            // "Specifications", the car's picture "car<id>.bmp"
#define TEXT_CAR_LEVEL_1 0x45d          // the texts that follow the variant's name of a car of level 1 and 2 (the
#define TEXT_CAR_LEVEL_2 0x45e          // names are guesses; the English database has neither)

// FUNCTION: GAME 0x5e4920
int GM_Racing::OnClick(uint id)
{
    switch (id)
    {
    case RACING_SINGLE_RACE:
        CRacing->SetRaceType(RACE_TYPE_SINGLE);
        MenuOpen(new GM_SingleRace, id);
        break;
    case RACING_CHAMPIONSHIP:
        CRacing->SetRaceType(RACE_TYPE_CHAMPIONSHIP);
        MenuOpen(new GM_Championship, id);
        break;
    case RACING_UNUSED:
        MenuCloseAll(-1,RACEMENU_RESULT_UNUSED);
        break;
    case RACING_EXIT:
        MenuCloseAll(-1,RACEMENU_RESULT_EXIT);
        break;
    }
    return 0;
}

// The camera goes to the frame of the item that became active (GM_MainMenu's, the same code, is folded with it; PS2's
// also clears a member)
// FUNCTION: GAME 0x5e4a50 FOLDED
int GM_Racing::OnChange(GM_Component *active, GM_Component *)
{
    if (active)
        SetCameraTargetID(active->GetId());
    return 0;
}

// The racing's menu and over it the single race's, and the car's with the race's start for the flag
// FUNCTION: GAME 0x5e4a70
GM_Menu *GM_Racing::OpenMenuForSingleRace(bool second)
{
    SetCameraTargetID(MENUCAM_START);
    GM_Racing *racing = new GM_Racing;
    racing->Create();
    GM_SingleRace *single_race = new GM_SingleRace;
    racing->MenuOpen(single_race, 0);
    if (second)
    {
        GM_SingleRaceSecond *second_menu = new GM_SingleRaceSecond;
        single_race->MenuOpen(second_menu, 0);
        return second_menu;
    }
    return single_race;
}

// The racing's menu and over it the championship's, with the round's from mode 1 on and the race's from mode 2 on
// FUNCTION: GAME 0x5e4ba0
GM_Menu *GM_Racing::OpenMenuForChampionship(int mode)
{
    SetCameraTargetID(MENUCAM_START);
    GM_Racing *racing = new GM_Racing;
    racing->Create();
    GM_Championship *championship = new GM_Championship;
    racing->MenuOpen(championship, 0);
    GM_Menu *menu = championship;
    if (mode)
    {
        uint index = 0;
        for (C_championship **champ = CRacing->GetChamps().begin(); champ < CRacing->GetChamps().end(); champ++)
        {
            if (*champ == CRacing->GetCurrentChamp())
                break;
            index++;
        }
        GM_SelectInRound *round = new GM_SelectInRound(CRacing->GetCurrentChamp(), index);
        championship->MenuOpen(round, 0);
        menu = round;
    }
    if (mode > 1)
        menu->MenuOpen(new GM_ChampionshipRace, 0);
    return menu;
}

// Out of line, without a marker: the original's entry is the copy the linker kept of a folded group (0x5e4d50,
// whose by-name marker is in g_m_func.h)
int GM_Racing::OnTick(uint time)
{
    return 0;
}

// FUNCTION: GAME 0x5e4d60
int GM_SingleRace::OnCreate()
{
    car = (uint)-1;
    SetRangeDword(SINGLERACE_LAPS, 1, 99);
    SetDword(SINGLERACE_LAPS, CRacing->GetLaps());
    SetRangeDword(SINGLERACE_TRACK_MODE, SINGLERACE_TRACK_MODE, SINGLERACE_DAMAGE);
    SetBool(SINGLERACE_TRACK_MODE, CRacing->IsMirror());
    car = CRacing->GetHumanOpponent().GetCarId();
    SetDisabled(SINGLERACE_RACE, CRacing->CanRunRace());
    SetDisabled(SINGLERACE_DISABLED, false);
    // STRING: GAME 0x6383f0
    sprintf(picture, "circuit%d.bmp", CRacing->GetCurrentCircuitID());
    SetString(SINGLERACE_PICTURE, (uchar *)picture);
    SetText(SINGLERACE_CIRCUIT_NAME, (uchar *)CRacing->GetCurrentCircuit()->GetName());
    car = CRacing->GetHumanOpponent().GetCarId();   // PS2 stores it twice
    if (car && car < (uint)-1)
        SetText(SINGLERACE_CAR_NAME, (uchar *)mafiaCarDatabase.GetCarName(car));
    return 0;
}

// FUNCTION: GAME 0x5e4e60
int GM_SingleRace::OnClick(uint id)
{
    switch (id)
    {
    case SINGLERACE_CIRCUIT:
        MenuOpen(new GM_SelectCircuit, id);
        break;
    case SINGLERACE_CAR:
        MenuOpen(new GM_SelectCarManufacturer(&car, (uint)-1), id);
        break;
    case SINGLERACE_OPPONENTS:
        MenuOpen(new GM_SelectOpponents, 0);
        break;
    case SINGLERACE_TRACK_MODE:
        CRacing->SetMirror(GetBool(id));
        break;
    case SINGLERACE_DAMAGE:
        MenuOpen(new GM_DamageDifficulty, id);
        break;
    case SINGLERACE_LAPS:
        CRacing->SetLaps(GetDword(id));
        break;
    case SINGLERACE_RACE:
        MenuOpen(new GM_SingleRaceSecond, id);
        break;
    case SINGLERACE_EXIT:
        MenuClose(-1);
        break;
    }
    return 0;
}

// FUNCTION: GAME 0x5e5060
int GM_SingleRace::OnTick(uint time)
{
    if (lastKameraTargetID != RACING_SINGLE_RACE)
        SetCameraTargetID(RACING_SINGLE_RACE);
    return 0;
}

// FUNCTION: GAME 0x5e5080
int GM_SingleRace::OnCloseChild(GM_Menu *child, uint id, uint code)
{
    if (id == SINGLERACE_CIRCUIT)
    {
        sprintf(picture, "circuit%d.bmp", CRacing->GetCurrentCircuitID());
        SetString(SINGLERACE_PICTURE, (uchar *)picture);
        SetText(SINGLERACE_CIRCUIT_NAME, (uchar *)CRacing->GetCurrentCircuit()->GetName());
    }
    if (code == 1 && id == SINGLERACE_CAR)
    {
        CRacing->GetHumanOpponent().SetCarId(car);
        CRacing->GenerateOpponents((uint)-1);
        SetDisabled(SINGLERACE_RACE, CRacing->CanRunRace());
        if (car && car < (uint)-1)
            SetText(SINGLERACE_CAR_NAME, (uchar *)mafiaCarDatabase.GetCarName(car));
    }
    SetDisabled(SINGLERACE_RACE, CRacing->CanRunRace());
    return 0;
}

// The circuits as items, those still locked disabled
// FUNCTION: GAME 0x5e5160
int GM_SelectCircuit::OnCreate()
{
    uint id = SELECTCIRCUIT_ITEM;
    if (CRacing->GetCircuits().size() > 0)
    {
        std::vector<C_circuit *>::iterator circuit = CRacing->GetCircuits().begin();
        SetText(id, (uchar *)*circuit);
        SetDisabled(id, (*circuit)->GetLockState() != ER_LOCK_LOCKED);
        for (circuit++; circuit < CRacing->GetCircuits().end(); circuit++)
        {
            PridejComponentPod(id, id + 1, 1, SELECTCIRCUIT_BACK, SELECTCIRCUIT_LINE, 0);
            id++;
            SetText(id, (uchar *)*circuit);
            SetDisabled(id, (*circuit)->GetLockState() != ER_LOCK_LOCKED);
        }
    }
    sprintf(picture, "circuit%d.bmp", 0);
    SetString(SELECTCIRCUIT_PICTURE, (uchar *)picture);
    return 0;
}

// A circuit sets the race's and closes the menu
// FUNCTION: GAME 0x5e5230
int GM_SelectCircuit::OnClick(uint id)
{
    if (id == SELECTCIRCUIT_BACK)
        MenuClose(-1);
    else if (id >= SELECTCIRCUIT_ITEM && id < SELECTCIRCUIT_ITEM_END && CRacing->GetCircuits().size() > 0)
    {
        CRacing->SetCurrentCircuit(CRacing->GetCircuits()[id - SELECTCIRCUIT_ITEM]);
        MenuClose(-1);
    }
    return 0;
}

// The active circuit's picture
// FUNCTION: GAME 0x5e5290
int GM_SelectCircuit::OnChange(GM_Component *active, GM_Component *previous)
{
    if (active != previous && active && active->GetId() >= SELECTCIRCUIT_ITEM &&
        active->GetId() < SELECTCIRCUIT_ITEM_END && CRacing->GetCircuits().size() > 0)
    {
        sprintf(picture, "circuit%d.bmp", active->GetId() - SELECTCIRCUIT_ITEM);
        SetString(SELECTCIRCUIT_PICTURE, (uchar *)picture);
    }
    return 0;
}

// The manufacturers as items, each disabled where it has none of the cars the race (or the championship's class, or
// the free ride) allows; the menu's race cars come from the racing, or else from the free ride's
// FUNCTION: GAME 0x5e5300
int GM_SelectCarManufacturer::OnCreate()
{
    chosen = (uint)-1;
    uint freeride_cars = mafiaLoadSave.FreerideGetEnabledCars() | FREERIDE_CARS_Z;
    uint race_cars_enabled;
    uint champ_classes;
    if (CRacing)
        race_cars_enabled = mafiaLoadSave.RaceCarsGetEnabled();
    else
        race_cars_enabled = race_cars;
    if (CRacing && CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP)
        champ_classes = CRacing->GetCurrentChamp()->GetCarClasses();
    else
        champ_classes = (uint)-1;
    std::vector<uint> cars;
    std::vector<uint>::iterator it;
    for (int manufacturer = 0; manufacturer < MANUFACTURERS; manufacturer++)
    {
        cars.clear();
        mafiaCarDatabase.GetCarsByManufacturer(manufacturer, &cars, NULL);
        for (it = cars.begin(); it < cars.end(); it++)
        {
            if (!mafiaCarDatabase.IsEnabledForRace(*it, race_cars_enabled))
            {
                cars.erase(it);
                it--;
            }
        }
        for (it = cars.begin(); it < cars.end(); it++)
        {
            if (!mafiaCarDatabase.IsEnabledForChampionship(*it, champ_classes))
            {
                cars.erase(it);
                it--;
            }
        }
        for (it = cars.begin(); it < cars.end(); it++)
        {
            if (!mafiaCarDatabase.IsEnabledForFreeride(*it, freeride_cars))
            {
                cars.erase(it);
                it--;
            }
        }
        if (cars.empty())
            SetDisabled(SELECTCARMANUFACTURER_ITEM + manufacturer, false);
        else
            SetDisabled(SELECTCARMANUFACTURER_ITEM + manufacturer, true);
    }
    return 0;
}

// A manufacturer opens the car models'
// FUNCTION: GAME 0x5e5560
int GM_SelectCarManufacturer::OnClick(uint id)
{
    switch (id)
    {
    case SELECTCARMANUFACTURER_BACK:
        MenuClose(-1);
        break;
    default:
        if (id >= SELECTCARMANUFACTURER_ITEM && id < SELECTCARMANUFACTURER_ITEM_END)
            MenuOpen(new GM_SelectCarModel(id - SELECTCARMANUFACTURER_ITEM, &chosen), id);
        break;
    }
    return 0;
}

// The car models' menu closed with a car (code 1): it goes where the car goes, and the menu closes. The original's
// is GM_SelectChampCarManufacturer::OnCloseChild's, the same code, which the linker kept.
// FUNCTION: GAME 0x5e8340 FOLDED
int GM_SelectCarManufacturer::OnCloseChild(GM_Menu *child, uint id, uint code)
{
    if (code == 1 && id >= SELECTCARMANUFACTURER_ITEM && id < SELECTCARMANUFACTURER_ITEM_END)
    {
        *car = chosen;
        MenuClose(1);
    }
    return 0;
}

// The manufacturer's cars as items, those the race, the championship or the free ride doesn't allow disabled
// FUNCTION: GAME 0x5e5630
int GM_SelectCarModel::OnCreate()
{
    mafiaCarDatabase.LoadDetails();
    mafiaCarDatabase.GetCarsByManufacturer(manufacturer, &cars, NULL);
    uint freeride_cars = mafiaLoadSave.FreerideGetEnabledCars() | FREERIDE_CARS_Z;
    uint race_cars_enabled = mafiaLoadSave.RaceCarsGetEnabled();
    uint champ_classes;
    if (CRacing && CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP)
        champ_classes = CRacing->GetCurrentChamp()->GetCarClasses();
    else
        champ_classes = (uint)-1;
    uint id = SELECTCARMODEL_ITEM;
    if (cars.size() > 0)
    {
        std::vector<uint>::iterator it = cars.begin();
        if (CRacing && CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP)
            while (!(mafiaCarDatabase.GetCar(*it)->car_class & champ_classes))
                it++;
        SetText(SELECTCARMODEL_ITEM, (uchar *)mafiaCarDatabase.GetCarName(*it));
        if (!mafiaCarDatabase.IsEnabledForRace(*it, race_cars_enabled))
            SetDisabled(SELECTCARMODEL_ITEM, false);
        if (!mafiaCarDatabase.IsEnabledForChampionship(*it, champ_classes))
            SetDisabled(SELECTCARMODEL_ITEM, false);
        if (!mafiaCarDatabase.IsEnabledForFreeride(*it, freeride_cars))
            SetDisabled(SELECTCARMODEL_ITEM, false);
        for (it++; it < cars.end(); it++)
        {
            if (CRacing && CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP &&
                !(mafiaCarDatabase.GetCar(*it)->car_class & champ_classes))
                continue;
            PridejComponentPod(id, id + 1, 1, SELECTCARMODEL_BACK, SELECTCARMODEL_LINE, 0);
            id++;
            SetText(id, (uchar *)mafiaCarDatabase.GetCarName(*it));
            SetDisabled(id, true);
            if (!mafiaCarDatabase.IsEnabledForRace(*it, race_cars_enabled))
                SetDisabled(id, false);
            if (!mafiaCarDatabase.IsEnabledForChampionship(*it, champ_classes))
                SetDisabled(id, false);
            if (!mafiaCarDatabase.IsEnabledForFreeride(*it, freeride_cars))
                SetDisabled(id, false);
        }
    }
    else
    {
        SetDisabled(SELECTCARMODEL_ITEM, false);
        // STRING: GAME 0x638438
        SetText(SELECTCARMODEL_ITEM, (uchar *)"\330ekn\354te n\354komu a\235 dod\354l\341 skupiny aut.");
    }
    uint index;
    char picture[0x34];
    mafiaCarDatabase.GetCarParams(car, &index, 0, 0);
    // STRING: GAME 0x638430
    sprintf(picture, "car%02u", index);
    SetString(SELECTCARMODEL_PICTURE, (uchar *)picture);
    return 0;
}

// FUNCTION: GAME 0x5e58c0
int GM_SelectCarModel::OnClose()
{
    mafiaCarDatabase.UnloadDetails();
    return 0;
}

// The modification's menu closed with a color (code 1): the car is the menu's, and the menu closes
// FUNCTION: GAME 0x5e58d0
int GM_SelectCarModel::OnCloseChild(GM_Menu *child, uint id, uint code)
{
    if (code == 1 && id >= SELECTCARMODEL_ITEM && id < SELECTCARMODEL_ITEM_END)
    {
        *chosen = car;
        MenuClose(1);
    }
    return 0;
}

// A car with colors opens the modification's menu, one without chooses it
// FUNCTION: GAME 0x5e5900
int GM_SelectCarModel::OnClick(uint id)
{
    if (id >= SELECTCARMODEL_BACK && id <= SELECTCARMODEL_LINE)
        MenuClose(-1);
    else if (id >= SELECTCARMODEL_ITEM && id < SELECTCARMODEL_ITEM_END && cars.size() > id - SELECTCARMODEL_ITEM)
    {
        if (mafiaCarDatabase.GetCarMaxColor(cars[id - SELECTCARMODEL_ITEM]) > 1)
            MenuOpen(new GM_SelectCarModification(cars[id - SELECTCARMODEL_ITEM], &car), id);
        else
        {
            *chosen = cars[id - SELECTCARMODEL_ITEM];
            MenuClose(1);
        }
    }
    return 0;
}

// The active car's name, description and picture
// FUNCTION: GAME 0x5e5a20
int GM_SelectCarModel::OnChange(GM_Component *active, GM_Component *previous)
{
    if (active && active != previous && active->GetId() >= SELECTCARMODEL_ITEM &&
        active->GetId() < SELECTCARMODEL_ITEM_END && cars.size() > 0)
    {
        SetText(SELECTCARMODEL_NAME, (uchar *)mafiaCarDatabase.GetCarName(cars[active->GetId() - SELECTCARMODEL_ITEM]));
        if (mafiaCarDatabase.GetCarDetails(cars[active->GetId() - SELECTCARMODEL_ITEM]))
            SetTextID(SELECTCARMODEL_DESCRIPTION,
                mafiaCarDatabase.GetCarDetails(cars[active->GetId() - SELECTCARMODEL_ITEM])->text_id);
        else
            // STRING: GAME 0x638484
            SetText(SELECTCARMODEL_DESCRIPTION, (uchar *)"CHYBA");
        uint index;
        char picture[0x34];
        mafiaCarDatabase.GetCarParams(cars[active->GetId() - SELECTCARMODEL_ITEM], &index, 0, 0);
        // STRING: GAME 0x638478
        sprintf(picture, "car%02u.bmp", index);
        SetString(SELECTCARMODEL_PICTURE, (uchar *)picture);
    }
    return 0;
}

// A button for each color
// FUNCTION: GAME 0x5e5b40
int GM_SelectCarModification::OnCreate()
{
    for (uint i = 1; i < mafiaCarDatabase.GetCarMaxColor(car); i++)
        PridejComponentPod(SELECTCARMODIFICATION_ITEM + i - 1, SELECTCARMODIFICATION_ITEM + i, 1, SELECTCARMODIFICATION_LINE,
            SELECTCARMODIFICATION_BACK, 0);
    for (uint color = 0; color < mafiaCarDatabase.GetCarMaxColor(car); color++)
        SetTextID(SELECTCARMODIFICATION_ITEM + color, mafiaCarDatabase.GetCarSecondName(car, color));
    return 0;
}

// A color gives the car's descriptor with it to the car models' menu and closes the menu with 1
// FUNCTION: GAME 0x5e5be0
int GM_SelectCarModification::OnClick(uint id)
{
    switch (id)
    {
    case SELECTCARMODIFICATION_OK:
        *chosen = car;
        // falls through
    case SELECTCARMODIFICATION_BACK:
        MenuClose(-1);
        break;
    default:
        if (id >= SELECTCARMODIFICATION_ITEM && id < SELECTCARMODIFICATION_ITEM_END)
        {
            car = mafiaCarDatabase.GetIDByParams(car, 0, id - SELECTCARMODIFICATION_ITEM);
            *chosen = car;
            MenuClose(1);
        }
        break;
    }
    return 0;
}

// A slot for each racer of the circuit, the cars the racing has already shown
// FUNCTION: GAME 0x5e5c50
int GM_SelectOpponents::OnCreate()
{
    uint racers = CRacing->GetCurrentCircuit()->GetRacerCount();
    uint i;
    uint id = SELECTOPPONENTS_ITEM;
    for (i = 0; i < racers - 1; i++, id++)
        PridejComponentPod(id, id + 1, 1, SELECTOPPONENTS_OK, SELECTOPPONENTS_CANCEL, 0);
    for (uint slot = 0; slot < sizeof(cars) / sizeof(*cars); slot++)
        cars[slot] = 0;
    for (i = 0; i < racers; i++)
    {
        if (CRacing->GetChampOpponents() && CRacing->GetChampOpponent(i))
            cars[i] = CRacing->GetChampOpponent(i)->GetCarId();
        if (cars[i])
            SetText(SELECTOPPONENTS_ITEM + i, (uchar *)mafiaCarDatabase.GetCarName(cars[i]));
    }
    return 0;
}

// A car chosen for a slot is its text
// FUNCTION: GAME 0x5e5d10
int GM_SelectOpponents::OnCloseChild(GM_Menu *child, uint id, uint code)
{
    if (code && id >= SELECTOPPONENTS_ITEM && id < SELECTOPPONENTS_ITEM_END)
        SetText(id, (uchar *)mafiaCarDatabase.GetCarName(cars[id - SELECTOPPONENTS_ITEM]));
    return 0;
}

// A slot opens the manufacturers' menu for its car; OK gives the cars to the racing, and both close the menu
// FUNCTION: GAME 0x5e5d50
int GM_SelectOpponents::OnClick(uint id)
{
    switch (id)
    {
    case SELECTOPPONENTS_OK:
        CRacing->ClearOpponents();
        CRacing->AddOpponents(cars, CRacing->GetCurrentCircuit()->GetRacerCount());
        MenuClose(-1);
        break;
    case SELECTOPPONENTS_CANCEL:
        MenuClose(-1);
        break;
    default:
        if (id >= SELECTOPPONENTS_ITEM && id < SELECTOPPONENTS_ITEM_END)
            MenuOpen(new GM_SelectCarManufacturer(&cars[id - SELECTOPPONENTS_ITEM], (uint)-1), id);
        break;
    }
    return 0;
}

// The best times of the circuit (the human's among them marked in the alternate color and style), the opponents and
// the circuit's picture, the car and the damage's setting
// GLOBAL: GAME 0x6bd7f0
static char singleRacePicture[0x40];

// FUNCTION: GAME 0x5e5e30
int GM_SingleRaceSecond::OnCreate()
{
    car = CRacing->GetHumanOpponent().GetCarId();
    std::vector<C_best_time *> &times = CRacing->GetCurrentCircuit()->GetBestTimes();
    C_best_time best_time;  // nothing reads it; PS2 constructs it too
    char text[0x100];
    if (times.size())
    {
        uint n = 2;
        C_best_time **it = times.begin();
        SetDword(SINGLERACESECOND_TIMES, 1);
        SetDword(SINGLERACESECOND_TIME_VALUES, (*it)->GetTime());
        // STRING: GAME 0x63848c
        sprintf(text, "%s/%s", (*it)->name, mafiaCarDatabase.GetCarName((*it)->GetNameIndex()));
        SetText(SINGLERACESECOND_TIME_NAMES, (uchar *)text);
        if (strncmp((*it)->GetName(), CRacing->GetHumanOpponent().GetName(),
            sizeof(CRacing->GetHumanOpponent().name)) == 0)
        {
            SetAlternateColor(SINGLERACESECOND_TIMES, false);
            SetAlternateColor(SINGLERACESECOND_TIME_NAMES, false);
            SetAlternateColor(SINGLERACESECOND_TIME_VALUES, false);
            SetAlternateStyle(SINGLERACESECOND_TIMES, true);
            SetAlternateStyle(SINGLERACESECOND_TIME_NAMES, true);
            SetAlternateStyle(SINGLERACESECOND_TIME_VALUES, true);
        }
        else
        {
            SetAlternateColor(SINGLERACESECOND_TIMES, true);
            SetAlternateColor(SINGLERACESECOND_TIME_NAMES, true);
            SetAlternateColor(SINGLERACESECOND_TIME_VALUES, true);
            SetAlternateStyle(SINGLERACESECOND_TIMES, false);
            SetAlternateStyle(SINGLERACESECOND_TIME_NAMES, false);
            SetAlternateStyle(SINGLERACESECOND_TIME_VALUES, false);
        }
        uint id_number = SINGLERACESECOND_TIMES;
        uint id_name = SINGLERACESECOND_TIME_NAMES;
        uint id_time = SINGLERACESECOND_TIME_VALUES;
        for (it++; it < times.end(); it++)
        {
            PridejComponentPod(id_number, id_number + 1, 0, 0, 0, 0);
            PridejComponentPod(id_name, id_name + 1, 0, 0, 0, 0);
            PridejComponentPod(id_time, id_time + 1, 0, 0, 0, 0);
            id_number++;
            id_name++;
            id_time++;
            SetDword(id_number, n++);
            SetDword(id_time, (*it)->GetTime());
            sprintf(text, "%s/%s", (*it)->name, mafiaCarDatabase.GetCarName((*it)->GetNameIndex()));
            SetText(id_name, (uchar *)text);
            if (strncmp((*it)->GetName(), CRacing->GetHumanOpponent().GetName(),
                sizeof(CRacing->GetHumanOpponent().name)) == 0)
            {
                SetAlternateColor(id_number, false);
                SetAlternateColor(id_name, false);
                SetAlternateColor(id_time, false);
                SetAlternateStyle(id_number, true);
                SetAlternateStyle(id_name, true);
                SetAlternateStyle(id_time, true);
            }
            else
            {
                SetAlternateColor(id_number, true);
                SetAlternateColor(id_name, true);
                SetAlternateColor(id_time, true);
                SetAlternateStyle(id_number, false);
                SetAlternateStyle(id_name, false);
                SetAlternateStyle(id_time, false);
            }
        }
    }
    else
    {
        SetHidden(SINGLERACESECOND_TIMES, false);
        SetHidden(SINGLERACESECOND_TIME_NAMES, false);
        SetHidden(SINGLERACESECOND_TIME_VALUES, false);
    }
    uint m = 2;
    uint i = 0;
    uint id_number = SINGLERACESECOND_COMPETITORS;
    SetDword(SINGLERACESECOND_COMPETITORS, 1);
    C_opponent &driver = CRacing->GetHumanOpponent();
    sprintf(text, "%s/%s", driver.GetName(), mafiaCarDatabase.GetCarName(driver.GetCarId()));
    SetText(SINGLERACESECOND_COMPETITOR_NAMES, (uchar *)text);
    while (i < CRacing->GetOpponentCount())
    {
        PridejComponentPod(id_number, id_number + 1, 0, 0, 0, 0);
        PridejComponentPod(id_number + SINGLERACESECOND_NAME_OFFSET,
            id_number + SINGLERACESECOND_NAME_OFFSET + 1, 0, 0, 0, 0);
        i++;
        id_number++;
        SetDword(id_number, m++);
    }
    for (uint j = 0; j < CRacing->GetOpponentCount(); j++)
    {
        C_opponent *opponent = CRacing->GetChampOpponent(j);
        sprintf(text, "%s/%s", opponent->GetName(), mafiaCarDatabase.GetCarName(opponent->GetCarId()));
        SetText(SINGLERACESECOND_COMPETITOR_NAMES + 1 + j, (uchar *)text);
    }
    sprintf(singleRacePicture, "circuit%d.bmp", CRacing->GetCurrentCircuitID());
    SetString(SINGLERACESECOND_PICTURE, (uchar *)singleRacePicture);
    SetText(SINGLERACESECOND_CIRCUIT, (uchar *)CRacing->GetCurrentCircuit()->GetName());
    SetText(SINGLERACESECOND_CAR, (uchar *)mafiaCarDatabase.GetCarName(car));
    if (CRacing->IsDamage())
        SetTextID(SINGLERACESECOND_DAMAGE, TEXT_DAMAGE_ON);
    else
        SetTextID(SINGLERACESECOND_DAMAGE, TEXT_DAMAGE_OFF);
    return 0;
}

// FUNCTION: GAME 0x5e62e0
int GM_SingleRaceSecond::OnClick(uint id)
{
    switch (id)
    {
    case SINGLERACESECOND_PRACTICE:
        MenuCloseAll(-1,RACEMENU_RESULT_PRACTICE);
        break;
    case SINGLERACESECOND_QUALIFY:
        MenuCloseAll(-1,RACEMENU_RESULT_QUALIFY);
        break;
    case SINGLERACESECOND_RACE:
        MenuCloseAll(-1,RACEMENU_RESULT_RACE);
        break;
    case SINGLERACESECOND_UNKNOWN_1C6:
        MenuCloseAll(-1,RACEMENU_RESULT_REPLAY);
        break;
    case SINGLERACESECOND_BACK:
        MenuClose(-1);
        break;
    }
    return 0;
}

// The results of a practice, qualifying or race: where the human finished, its best lap and race time, the circuit's
// best lap times and the competitors by their places, the human's rows in the alternate color and style
// FUNCTION: GAME 0x5e6360
int GM_SingleRaceResults::OnCreate()
{
    char text[0x100];
    char finished[0x100];
    refresh_time = 0;
    if (CRacing->IsMissionRace())
        SetHidden(SINGLERACERESULTS_RETRY, false);
    if (!CRacing->GetCurrentCircuit())
        return -1;
    std::vector<C_best_time *> &times = CRacing->GetCurrentCircuit()->GetBestTimes();
    C_best_time *record = CRacing->GetHumanOpponent().GetBestLapRecord();
    uint place = CRacing->GetHumanOpponent().GetId();
    uint record_number = 0;
    uint record_name = 0;
    uint record_time = 0;
    switch (CRacing->GetRaceMode())
    {
    case RACE_MODE_PRACTICE:
        SetTextID(SINGLERACERESULTS_WINDOW, TEXT_RESULTS_PRACTICE);
        break;
    case RACE_MODE_QUALIFYING:
        SetTextID(SINGLERACERESULTS_WINDOW, TEXT_RESULTS_QUALIFYING);
        break;
    case RACE_MODE_RACE:
        SetTextID(SINGLERACERESULTS_WINDOW, TEXT_RESULTS_RACE);
        break;
    }
    char *ordinal = textDatabase.GetText(TEXT_ORDINALS);
    uint i;
    for (i = 1; i < place; i++)
    {
        if (ordinal)
            ordinal = strchr(ordinal + 1, ';');
    }
    if (ordinal)
    {
        if (*ordinal == ';')
            ordinal++;
        char *end = strchr(ordinal, ';');
        if (!end)
            end = strchr(ordinal, 0);
        strcpy(finished, textDatabase.GetText(TEXT_YOU_FINISHED));
        if (CRacing->GetHumanOpponent().IsDead())
            strcpy(finished, textDatabase.GetText(TEXT_YOU_DID_NOT_FINISH));
        else
            strncat(finished, ordinal, end - ordinal);
        SetText(SINGLERACERESULTS_FINISHED, (uchar *)finished);
    }
    if (record)
    {
        SetDword(SINGLERACERESULTS_RECORD_TIME, record->GetTime());
        SetText(SINGLERACERESULTS_RECORD, (uchar *)textDatabase.GetText(TEXT_NEW_RECORD));
    }
    else
    {
        SetHidden(SINGLERACERESULTS_RECORD, false);
        SetHidden(SINGLERACERESULTS_RECORD_LAP, false);
        SetHidden(SINGLERACERESULTS_RECORD_TIME, false);
    }
    C_best_time **it = times.begin();
    uint standing;
    if (times.size())
    {
        standing = 1;
        SetDword(SINGLERACERESULTS_TIMES, standing++);
        SetDword(SINGLERACERESULTS_TIME_VALUES, (*it)->GetTime());
        if (CRacing->IsMissionRace() && !strncmp((*it)->GetName(), "Martin Lichtenberg", sizeof((*it)->name)))
            sprintf(text, "%s", "Georgio Popino");
        else
            sprintf(text, "%s", (*it)->GetName());
        SetText(SINGLERACERESULTS_TIME_NAMES, (uchar *)text);
        if (*it == record)
        {
            record_number = SINGLERACERESULTS_TIMES;
            record_name = SINGLERACERESULTS_TIME_NAMES;
            record_time = SINGLERACERESULTS_TIME_VALUES;
        }
        uint row = 0;
        i = 1;
        for (it++; it < times.end() && i < CRacing->NumOpponents(); i++, it++)
        {
            const uint id_number = SINGLERACERESULTS_TIMES + row;
            const uint id_time = SINGLERACERESULTS_TIME_VALUES + row;
            PridejComponentPod(id_number, id_number + 1, 0, 0, 0, 0);
            PridejComponentPod(SINGLERACERESULTS_TIME_NAMES + row, SINGLERACERESULTS_TIME_NAMES + row + 1, 0, 0, 0, 0);
            PridejComponentPod(id_time, id_time + 1, 0, 0, 0, 0);
            row++;
            SetDword(SINGLERACERESULTS_TIMES + row, standing++);
            SetDword(SINGLERACERESULTS_TIME_VALUES + row, (*it)->GetTime());
            if (CRacing->IsMissionRace() && !strncmp((*it)->GetName(), "Martin Lichtenberg", sizeof((*it)->name)))
                sprintf(text, "%s", "Georgio Popino");
            else
                sprintf(text, "%s", (*it)->GetName());
            SetText(SINGLERACERESULTS_TIME_NAMES + row, (uchar *)text);
            if (*it == record)
            {
                record_number = SINGLERACERESULTS_TIMES + row;
                record_name = SINGLERACERESULTS_TIME_NAMES + row;
                record_time = SINGLERACERESULTS_TIME_VALUES + row;
            }
        }
    }
    else
    {
        SetHidden(SINGLERACERESULTS_TIMES, false);
        SetHidden(SINGLERACERESULTS_TIME_NAMES, false);
        SetHidden(SINGLERACERESULTS_TIME_VALUES, false);
    }
    if (record_number)
    {
        SetAlternateColor(record_number, false);
        SetAlternateColor(record_name, false);
        SetAlternateColor(record_time, false);
        SetAlternateStyle(record_number, true);
        SetAlternateStyle(record_name, true);
        SetAlternateStyle(record_time, true);
    }
    if (CRacing->GetRaceMode() != RACE_MODE_QUALIFYING && CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP)
        SetHidden(SINGLERACERESULTS_TOTAL_TIMES, false);
    else
        SetHidden(SINGLERACERESULTS_POINTS, false);
    uint grid_row = 0;
    standing = 1;
    if (CRacing->NumOpponents())
    {
        SetDword(SINGLERACERESULTS_COMPETITORS, standing++);
        for (i = 1; i < CRacing->NumOpponents(); i++)
        {
            PridejComponentPod(SINGLERACERESULTS_COMPETITORS + grid_row, SINGLERACERESULTS_COMPETITORS + grid_row + 1, 0, 0, 0, 0);
            PridejComponentPod(SINGLERACERESULTS_COMPETITOR_NAMES + grid_row, SINGLERACERESULTS_COMPETITOR_NAMES + grid_row + 1, 0, 0, 0, 0);
            if (CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP && CRacing->GetRaceMode() != RACE_MODE_QUALIFYING)
                PridejComponentPod(SINGLERACERESULTS_POINTS + grid_row, SINGLERACERESULTS_POINTS + grid_row + 1, 0, 0, 0, 0);
            else
                PridejComponentPod(SINGLERACERESULTS_TOTAL_TIMES + grid_row, SINGLERACERESULTS_TOTAL_TIMES + grid_row + 1, 0, 0, 0, 0);
            grid_row++;
            SetDword(SINGLERACERESULTS_COMPETITORS + grid_row, standing++);
        }
    }
    else
    {
        SetHidden(SINGLERACERESULTS_COMPETITORS, false);
        SetHidden(SINGLERACERESULTS_COMPETITOR_NAMES, false);
        SetHidden(SINGLERACERESULTS_POINTS, false);
        SetHidden(SINGLERACERESULTS_TOTAL_TIMES, false);
    }
    for (i = 0; i < CRacing->NumOpponents(); i++)
    {
        C_opponent *opponent = CRacing->GetOpponents()[i];
        standing = opponent->GetId();
        if (standing)
        {
            uint name_id = SINGLERACERESULTS_COMPETITOR_NAMES + standing - 1;
            uint points_id = SINGLERACERESULTS_POINTS + standing - 1;
            uint time_id = SINGLERACERESULTS_TOTAL_TIMES + standing - 1;
            if (opponent->IsDead())
            {
                SetTextID(points_id, TEXT_DNF);
                SetDword(points_id, 0);
                SetTextID(time_id, TEXT_DNF);
                SetDword(time_id, 0);
            }
            else
            {
                SetDword(points_id, opponent->GetRacePoints());
                if (CRacing->GetRaceMode() == RACE_MODE_QUALIFYING)
                    SetDword(time_id, opponent->GetQtime());
                else
                    SetDword(time_id, opponent->GetRaceTime());
            }
            sprintf(text, "%s/%s", opponent->GetName(), mafiaCarDatabase.GetCarName(opponent->car_id));
            SetText(name_id, (uchar *)text);
            if (opponent == &CRacing->GetHumanOpponent())
            {
                SetAlternateColor(SINGLERACERESULTS_COMPETITORS + standing - 1, false);
                SetAlternateColor(name_id, false);
                SetAlternateColor(points_id, false);
                SetAlternateColor(time_id, false);
                SetAlternateStyle(SINGLERACERESULTS_COMPETITORS + standing - 1, true);
                SetAlternateStyle(name_id, true);
                SetAlternateStyle(points_id, true);
                SetAlternateStyle(time_id, true);
            }
        }
        else
        {
            SetHidden(SINGLERACERESULTS_COMPETITORS + i, false);
            SetHidden(SINGLERACERESULTS_COMPETITOR_NAMES + i, false);
            SetHidden(SINGLERACERESULTS_POINTS + i, false);
        }
    }
    SetDword(SINGLERACERESULTS_BEST_LAP, CRacing->GetHumanOpponent().GetBestLapTime());
    SetDword(SINGLERACERESULTS_RACE_TIME, CRacing->GetHumanOpponent().GetRaceTime());
    return 0;
}

// FUNCTION: GAME 0x5e6aa0
int GM_SingleRaceResults::OnClick(uint id)
{
    switch (id)
    {
    case SINGLERACERESULTS_CONTINUE:
        MenuCloseAll(-1,RACEMENU_RESULT_CONTINUE);
        break;
    case SINGLERACERESULTS_UNKNOWN_1F6:
        MenuCloseAll(-1,RACEMENU_RESULT_30);
        break;
    case SINGLERACERESULTS_UNKNOWN_1F7:
        MenuCloseAll(-1,RACEMENU_RESULT_31);
        break;
    case SINGLERACERESULTS_RETRY:
        MenuCloseAll(-1,RACEMENU_RESULT_RETRY);
        break;
    case SINGLERACERESULTS_UNKNOWN_2C6:
        MenuCloseAll(-1,RACEMENU_RESULT_39);
        break;
    case SINGLERACERESULTS_UNKNOWN_2C7:
        MenuCloseAll(-1,RACEMENU_RESULT_3A);
        break;
    }
    return 0;
}

// F2 shows or hides the results (the championship's results' OnKey is this one, folded)
// FUNCTION: GAME 0x5e6c10 FOLDED
int GM_SingleRaceResults::OnKey(uchar key, uint)
{
    if (key == DIK_F2)
    {
        CRacing->GMenuTogleResultsVisibility();
        if (CRacing)
            SetHidden(SINGLERACERESULTS_WINDOW, CRacing->GMenuGetResultsVisibility());
    }
    return 0;
}

// FUNCTION: GAME 0x5e6c50
int GM_SingleRaceResults::OnTick(uint time)
{
    refresh_time += time;
    if (refresh_time > 1000)
    {
        refresh_time = 0;
        MenuExchange();
        SetHidden(SINGLERACERESULTS_WINDOW, CRacing->GMenuGetResultsVisibility());
    }
    return 0;
}

// The difficulty and the opponent cars' damage of the racing
// FUNCTION: GAME 0x5e6ca0
int GM_DamageDifficulty::OnCreate()
{
    difficulty = CRacing->GetDifficulty();
    SetTextID(DAMAGEDIFFICULTY_DIFFICULTY, difficulty + DIFFICULTY_TEXT_FIRST);
    SetRangeDword(DAMAGEDIFFICULTY_OPPONENT_CARS, TEXT_OPPONENT_CARS_FIRST, TEXT_OPPONENT_CARS_LAST);
    SetBool(DAMAGEDIFFICULTY_OPPONENT_CARS, CRacing->IsDamage());
    return 0;
}

// The difficulty's item goes on to the next one, round from the last; OK stores both in the racing, Cancel closes
// FUNCTION: GAME 0x5e6cf0
int GM_DamageDifficulty::OnClick(uint id)
{
    switch (id)
    {
    case DAMAGEDIFFICULTY_CANCEL:
        MenuClose(-1);
        return 0;
    case DAMAGEDIFFICULTY_OK:
        CRacing->SetDifficulty(difficulty);
        CRacing->SetDamage(GetBool(DAMAGEDIFFICULTY_OPPONENT_CARS));
        MenuClose(-1);
        return 0;
    case DAMAGEDIFFICULTY_DIFFICULTY:
        if (++difficulty >= DIFFICULTY_COUNT)
            difficulty = 0;
        SetTextID(DAMAGEDIFFICULTY_DIFFICULTY, difficulty + DIFFICULTY_TEXT_FIRST);
        break;
    }
    return 0;
}

// An item for each championship, the first one's the menu's own, in the class's title and the round's item: the item of
// a championship that is passed is checked, one that is open isn't, and a locked one is disabled
// FUNCTION: GAME 0x5e6d80
int GM_Championship::OnCreate()
{
    uint id = CHAMPIONSHIP_ROUND;
    std::vector<C_championship *> &champs = CRacing->GetChamps();
    std::vector<C_championship *>::iterator it = champs.begin();
    float y;
    if (champs.size())
    {
        SetTextID(CHAMPIONSHIP_CLASS, CHAMPIONSHIP_CLASS_TEXT);
        SetTextID(id, id);
        switch ((*it)->GetLockState())
        {
        case ER_LOCK_PASSED:
            SetBool(id, true);
            break;
        case ER_LOCK_OPEN:
            SetBool(id, false);
            break;
        default:
            SetDisabled(id, false);
        }
        GM_Component *component = FindComponentByID(id);
        if (component)
            y = component->GetSy() + component->y;
        for (it++; it < champs.end(); it++)
        {
            y = PridejComponent(y, id - (CHAMPIONSHIP_ROUND - CHAMPIONSHIP_CLASS), id - (CHAMPIONSHIP_ROUND - CHAMPIONSHIP_CLASS) + 1, CHAMPIONSHIP_WINDOW,
                CHAMPIONSHIP_UNKNOWN_1A6, CHAMPIONSHIP_EXIT, 0);
            uint next_id = id + 1;
            y = PridejComponent(y, id, next_id, CHAMPIONSHIP_WINDOW, CHAMPIONSHIP_UNKNOWN_1A6, CHAMPIONSHIP_EXIT, 0);
            id = next_id;
            SetTextID(id - (CHAMPIONSHIP_ROUND - CHAMPIONSHIP_CLASS), id - (CHAMPIONSHIP_ROUND - CHAMPIONSHIP_CLASS_TEXT));
            SetTextID(id, id);
            switch ((*it)->GetLockState())
            {
            case ER_LOCK_PASSED:
                SetBool(id, true);
                SetDisabled(id, true);
                break;
            case ER_LOCK_OPEN:
                SetBool(id, false);
                SetDisabled(id, true);
                break;
            default:
                SetDisabled(id, false);
            }
        }
    }
    return 0;
}

// A championship's item opens the menu of its circuits, Exit closes (the tests are nested as the original's: one
// condition changes the code)
// FUNCTION: GAME 0x5e6ed0
int GM_Championship::OnClick(uint id)
{
    if (id != CHAMPIONSHIP_EXIT)
    {
        if (id >= CHAMPIONSHIP_ROUND && id < CHAMPIONSHIP_ROUND + CHAMPIONSHIP_MAX)
        {
            if (CRacing->GetChamps().size())
            {
                CRacing->SetCurrentChamp(CRacing->GetChamps()[id - CHAMPIONSHIP_ROUND]);
                MenuOpen(new GM_SelectInRound(&CRacing->GetChamps()[id - CHAMPIONSHIP_ROUND]->GetCircuits(), id), id);
            }
        }
    }
    else
        MenuClose(-1);
    return 0;
}

// GM_SelectInRound's is folded with it: which copy the linker keeps moves with LINK's qsort
// FUNCTION: GAME 0x5e6fc0 FOLDED
int GM_Championship::OnTick(uint time)
{
    if (lastKameraTargetID != RACING_CHAMPIONSHIP)
        SetCameraTargetID(RACING_CHAMPIONSHIP);
    return 0;
}

// An item for each circuit of the championship, the first one's the menu's own: the circuit's name, checked where it is
// passed, not where it is open and disabled where it is locked
// FUNCTION: GAME 0x5e6fe0
int GM_SelectInRound::OnCreate()
{
    if (text_id)
        SetTextID(SELECTINROUND_WINDOW, text_id);
    uint id = SELECTINROUND_CIRCUIT;
    float y = 0.0f;
    std::vector<C_champ_circuit *>::iterator it;
    if (circuits->size())
    {
        it = circuits->begin();
        if ((*it)->GetCircuit())
            SetText(id, (uchar *)(*it)->GetCircuit()->GetName());
        switch ((*it)->GetLockState())
        {
        case ER_LOCK_PASSED:
            SetBool(id, true);
            break;
        case ER_LOCK_OPEN:
            SetBool(id, false);
            break;
        default:
            SetDisabled(id, false);
        }
        GM_Component *component = FindComponentByID(id);
        if (component)
            y = component->GetSy() + component->y;
        for (it++; it < circuits->end(); it++)
        {
            y = PridejComponent(y, id, id + 1, SELECTINROUND_WINDOW, SELECTINROUND_BACK, 0, 0);
            id++;
            if ((*it)->GetCircuit())
                SetText(id, (uchar *)(*it)->GetCircuit()->GetName());
            switch ((*it)->GetLockState())
            {
            case ER_LOCK_PASSED:
                SetBool(id, true);
                SetDisabled(id, true);
                break;
            case ER_LOCK_OPEN:
                SetBool(id, false);
                SetDisabled(id, true);
                break;
            default:
                SetDisabled(id, false);
            }
        }
    }
    return 0;
}

// A circuit's item opens the championship's race, Back closes (nested tests, as Championship's)
// FUNCTION: GAME 0x5e70f0
int GM_SelectInRound::OnClick(uint id)
{
    if (id != SELECTINROUND_BACK)
    {
        if (id >= SELECTINROUND_CIRCUIT && id < SELECTINROUND_CIRCUIT + SELECTINROUND_MAX)
        {
            if (circuits->size())
            {
                CRacing->SetCurrentChampCircuit((*circuits)[id - SELECTINROUND_CIRCUIT]);
                MenuOpen(new GM_ChampionshipRace, 0);
            }
        }
    }
    else
        MenuClose(-1);
    return 0;
}

// The same code as GM_Championship's, folded
// FUNCTION: GAME 0x5e6fc0 FOLDED
int GM_SelectInRound::OnTick(uint time)
{
    if (lastKameraTargetID != RACING_CHAMPIONSHIP)
        SetCameraTargetID(RACING_CHAMPIONSHIP);
    return 0;
}

// The race's menu: the championship's circuit and its picture, the car, the human's best times on the circuit and the
// championship's points of the racers (the human's among them marked in the alternate color and style)
// GLOBAL: GAME 0x6bd7b0
static char championshipRacePicture[0x40];

// FUNCTION: GAME 0x5e71b0
int GM_ChampionshipRace::OnCreate()
{
    char text[0x100];
    car = CRacing->GetHumanOpponent().GetCarId();
    if (!CRacing->CanRunRace())
    {
        SetDisabled(CHAMPIONSHIPRACE_PRACTICE, false);
        SetDisabled(CHAMPIONSHIPRACE_QUALIFY, false);
        SetDisabled(CHAMPIONSHIPRACE_RACE, false);
    }
    else
    {
        SetDisabled(CHAMPIONSHIPRACE_PRACTICE, true);
        SetDisabled(CHAMPIONSHIPRACE_QUALIFY, true);
        SetDisabled(CHAMPIONSHIPRACE_RACE, true);
    }
    SetDisabled(CHAMPIONSHIPRACE_REPLAY, false);
    std::vector<C_best_time *> &times = CRacing->GetCurrentChampCircuit()->GetBestTimes();
    C_best_time best_time;  // nothing reads it; PS2 constructs it too
    if (times.size())
    {
        uint n = 2;
        C_best_time **it = times.begin();
        SetDword(CHAMPIONSHIPRACE_TIMES, 1);
        SetDword(CHAMPIONSHIPRACE_TIME_VALUES, (*it)->GetTime());
        sprintf(text, "%s/%s", (*it)->name, mafiaCarDatabase.GetCarName((*it)->GetNameIndex()));
        SetText(CHAMPIONSHIPRACE_TIME_NAMES, (uchar *)text);
        if (strncmp((*it)->GetName(), CRacing->GetHumanOpponent().GetName(),
            sizeof(CRacing->GetHumanOpponent().name)) == 0)
        {
            SetAlternateColor(CHAMPIONSHIPRACE_TIMES, false);
            SetAlternateColor(CHAMPIONSHIPRACE_TIME_NAMES, false);
            SetAlternateColor(CHAMPIONSHIPRACE_TIME_VALUES, false);
            SetAlternateStyle(CHAMPIONSHIPRACE_TIMES, true);
            SetAlternateStyle(CHAMPIONSHIPRACE_TIME_NAMES, true);
            SetAlternateStyle(CHAMPIONSHIPRACE_TIME_VALUES, true);
        }
        else
        {
            SetAlternateColor(CHAMPIONSHIPRACE_TIMES, true);
            SetAlternateColor(CHAMPIONSHIPRACE_TIME_NAMES, true);
            SetAlternateColor(CHAMPIONSHIPRACE_TIME_VALUES, true);
            SetAlternateStyle(CHAMPIONSHIPRACE_TIMES, false);
            SetAlternateStyle(CHAMPIONSHIPRACE_TIME_NAMES, false);
            SetAlternateStyle(CHAMPIONSHIPRACE_TIME_VALUES, false);
        }
        uint id = CHAMPIONSHIPRACE_TIMES;
        uint id_name = CHAMPIONSHIPRACE_TIME_NAMES;
        uint id_time = CHAMPIONSHIPRACE_TIME_VALUES;
        for (it++; it < times.end(); it++)
        {
            PridejComponentPod(id, id + 1, 0, 0, 0, 0);
            PridejComponentPod(id_name, id_name + 1, 0, 0, 0, 0);
            PridejComponentPod(id_time, id_time + 1, 0, 0, 0, 0);
            id++;
            id_name++;
            id_time++;
            SetDword(id, n++);
            SetDword(id_time, (*it)->GetTime());
            sprintf(text, "%s/%s", (*it)->name, mafiaCarDatabase.GetCarName((*it)->GetNameIndex()));
            SetText(id_name, (uchar *)text);
            if (strncmp((*it)->GetName(), CRacing->GetHumanOpponent().GetName(),
                sizeof(CRacing->GetHumanOpponent().name)) == 0)
            {
                SetAlternateColor(id, false);
                SetAlternateColor(id_name, false);
                SetAlternateColor(id_time, false);
                SetAlternateStyle(id, true);
                SetAlternateStyle(id_name, true);
                SetAlternateStyle(id_time, true);
            }
            else
            {
                SetAlternateColor(id, true);
                SetAlternateColor(id_name, true);
                SetAlternateColor(id_time, true);
                SetAlternateStyle(id, false);
                SetAlternateStyle(id_name, false);
                SetAlternateStyle(id_time, false);
            }
        }
    }
    else
    {
        DeleteComponent(CHAMPIONSHIPRACE_TIMES);
        DeleteComponent(CHAMPIONSHIPRACE_TIME_NAMES);
        DeleteComponent(CHAMPIONSHIPRACE_TIME_VALUES);
    }
    if (CRacing->GetCurrentChamp()->GetOpponentCount())
    {
        uint number = 2;
        SetDword(CHAMPIONSHIPRACE_COMPETITORS, 1);
        uint i = 0;
        while (i < CRacing->GetCurrentChamp()->GetOpponentCount())
        {
            PridejComponentPod(CHAMPIONSHIPRACE_COMPETITORS + i, CHAMPIONSHIPRACE_COMPETITORS + i + 1, 0, 0, 0, 0);
            PridejComponentPod(CHAMPIONSHIPRACE_COMPETITOR_NAMES + i, CHAMPIONSHIPRACE_COMPETITOR_NAMES + i + 1, 0, 0, 0, 0);
            PridejComponentPod(CHAMPIONSHIPRACE_COMPETITOR_POINTS + i, CHAMPIONSHIPRACE_COMPETITOR_POINTS + i + 1, 0, 0, 0, 0);
            i++;
            SetDword(CHAMPIONSHIPRACE_COMPETITORS + i, number++);
        }
        for (uint j = 0; j <= CRacing->GetCurrentChamp()->opponent_count; j++)
        {
            C_opponent *opponent = CRacing->GetCurrentChamp()->results[j].opponent;
            sprintf(text, "%s/%s", opponent->name, mafiaCarDatabase.GetCarName(opponent->car_id));
            SetText(CHAMPIONSHIPRACE_COMPETITOR_NAMES + j, (uchar *)text);
            if (opponent == &CRacing->GetHumanOpponent())
            {
                SetAlternateColor(CHAMPIONSHIPRACE_COMPETITOR_NAMES + j, false);
                SetAlternateColor(CHAMPIONSHIPRACE_COMPETITOR_POINTS + j, false);
                SetAlternateColor(CHAMPIONSHIPRACE_COMPETITORS + j, false);
                SetAlternateStyle(CHAMPIONSHIPRACE_COMPETITOR_NAMES + j, true);
                SetAlternateStyle(CHAMPIONSHIPRACE_COMPETITOR_POINTS + j, true);
                SetAlternateStyle(CHAMPIONSHIPRACE_COMPETITORS + j, true);
            }
            if (CRacing->GetCurrentChamp()->results[j].points)
                SetDword(CHAMPIONSHIPRACE_COMPETITOR_POINTS + j, CRacing->GetCurrentChamp()->results[j].points);
            else
                DeleteComponent(CHAMPIONSHIPRACE_COMPETITOR_POINTS + j);
        }
    }
    else
    {
        DeleteComponent(CHAMPIONSHIPRACE_COMPETITORS);
        DeleteComponent(CHAMPIONSHIPRACE_COMPETITOR_NAMES);
        DeleteComponent(CHAMPIONSHIPRACE_COMPETITOR_POINTS);
    }
    sprintf(championshipRacePicture, "circuit%d.bmp", CRacing->GetCurrentCircuitID());
    SetString(CHAMPIONSHIPRACE_PICTURE, (uchar *)championshipRacePicture);
    SetText(CHAMPIONSHIPRACE_CIRCUIT, (uchar *)CRacing->GetCurrentCircuit()->GetName());
    if (car && car < (uint)-1)
        SetText(CHAMPIONSHIPRACE_CAR, (uchar *)mafiaCarDatabase.GetCarName(car));
    SetTextID(CHAMPIONSHIPRACE_WINDOW, CRacing->GetCurrentChampID() + CHAMPIONSHIP_ROUND);
    return 0;
}

// FUNCTION: GAME 0x5e7740
int GM_ChampionshipRace::OnClick(uint id)
{
    switch (id)
    {
    case CHAMPIONSHIPRACE_PRACTICE:
        MenuCloseAll(-1,RACEMENU_RESULT_PRACTICE);
        break;
    case CHAMPIONSHIPRACE_QUALIFY:
        MenuCloseAll(-1,RACEMENU_RESULT_QUALIFY);
        break;
    case CHAMPIONSHIPRACE_RACE:
        MenuCloseAll(-1,RACEMENU_RESULT_RACE);
        break;
    case CHAMPIONSHIPRACE_REPLAY:
        MenuCloseAll(-1,RACEMENU_RESULT_REPLAY);
        break;
    case CHAMPIONSHIPRACE_GARAGE:
        MenuOpen(new GM_SelectChampCarManufacturer(&car), id);
        break;
    case CHAMPIONSHIPRACE_DAMAGE:
        MenuOpen(new GM_DamageDifficulty, id);
        break;
    case CHAMPIONSHIPRACE_BACK:
        MenuClose(-1);
        break;
    }
    return 0;
}

// The garage's menu closed with a car: the human drives it, and the menu is made again
// FUNCTION: GAME 0x5e7890
int GM_ChampionshipRace::OnCloseChild(GM_Menu *child, uint id, uint code)
{
    if (id == CHAMPIONSHIPRACE_GARAGE && code == 1)
    {
        CRacing->GetHumanOpponent().SetCarId(car);
        MenuExchange();
    }
    return 0;
}

// FUNCTION: GAME 0x5e78c0
int GM_GameMenuRacing::OnClick(uint id)
{
    switch (id)
    {
    case GAMEMENURACING_EXIT:
        MenuOpen(new GM_GameMenuExit, id);
        break;
    case GAMEMENURACING_OPTIONS:
        MenuOpen(new GM_Options, id);
        break;
    case GAMEMENURACING_RESUME:
        MenuCloseAll(-1,GAMEMENU_RESULT_RESUME);
        break;
    case GAMEMENURACING_SKIP:
        MenuCloseAll(-1,GAMEMENURACING_RESULT_SKIP);
        break;
    }
    return 0;
}

// The menu's window title, the racer's place in words, the best times of the circuit with the human's one marked and
// the championship's standings with the human's row marked (PS2's, in a different order)
// FUNCTION: GAME 0x5e79a0
int GM_ChampionshipResults::OnCreate()
{
    exchange_timer = 500;
    if (!CRacing->GetCurrentCircuit())
        return -1;
    C_best_time *record = CRacing->GetHumanOpponent().GetBestRaceRecord();
    std::vector<C_best_time *> &times = CRacing->GetCurrentChampCircuit()->GetBestTimes();
    uint time_place = 0, time_name = 0, time_time = 0;
    uint place = CRacing->GetCurrentChamp()->GetChampionshipPos(&CRacing->GetHumanOpponent());
    switch (CRacing->GetRaceMode())
    {
    case RACE_MODE_PRACTICE:
        SetTextID(CHAMPRESULTS_WINDOW, TEXT_RESULTS_PRACTICE);
        break;
    case RACE_MODE_QUALIFYING:
        SetTextID(CHAMPRESULTS_WINDOW, TEXT_RESULTS_QUALIFYING);
        break;
    case RACE_MODE_RACE:
        SetTextID(CHAMPRESULTS_WINDOW, TEXT_RESULTS_RACE);
        break;
    }
    char *places = textDatabase.GetText(TEXT_PLACES);
    for (uint skip = 1; skip < place; skip++)
    {
        if (places)
            places = strchr(places + 1, ';');
    }
    char text[0x100];
    if (places)
    {
        if (*places == ';')
            places++;
        char *end = strchr(places, ';');
        if (!end)
            end = strchr(places, 0);
        char title[0x100];
        strcpy(title, textDatabase.GetText(TEXT_YOU_ARE));
        strncat(title, places, end - places - 1);
        SetText(CHAMPRESULTS_PLACE, (uchar *)title);
    }
    if (record)
        SetDword(CHAMPRESULTS_RECORD_TIME, record->GetTime());
    else
    {
        DeleteComponent(CHAMPRESULTS_RECORD_LABEL);
        DeleteComponent(CHAMPRESULTS_RECORD_TEXT);
        DeleteComponent(CHAMPRESULTS_RECORD_TIME);
    }
    uint index;
    if (times.size())
    {
        uint row = 0;
        uint time_rank = 1;
        std::vector<C_best_time *>::iterator it = times.begin();
        SetDword(CHAMPRESULTS_TIME_PLACE + row, time_rank++);
        SetDword(CHAMPRESULTS_TIME + row, (*it)->GetTime());
        sprintf(text, "%s", (*it)->GetName());
        SetText(CHAMPRESULTS_TIME_NAME + row, (uchar *)text);
        if (*it == record)
        {
            time_place = CHAMPRESULTS_TIME_PLACE + row;
            time_name = CHAMPRESULTS_TIME_NAME + row;
            time_time = CHAMPRESULTS_TIME + row;
        }
        index = 1;
        for (it++; it < times.end() && index < CRacing->NumOpponents(); index++, it++)
        {
            const uint place_id = CHAMPRESULTS_TIME_PLACE + row;
            const uint time_id = CHAMPRESULTS_TIME + row;
            PridejComponentPod(place_id, place_id + 1, 0, 0, 0, 0);
            PridejComponentPod(CHAMPRESULTS_TIME_NAME + row, CHAMPRESULTS_TIME_NAME + row + 1, 0, 0, 0, 0);
            PridejComponentPod(time_id, time_id + 1, 0, 0, 0, 0);
            row++;
            SetDword(CHAMPRESULTS_TIME_PLACE + row, time_rank++);
            SetDword(CHAMPRESULTS_TIME + row, (*it)->GetTime());
            sprintf(text, "%s", (*it)->GetName());
            SetText(CHAMPRESULTS_TIME_NAME + row, (uchar *)text);
            if (*it == record)
            {
                time_place = CHAMPRESULTS_TIME_PLACE + row;
                time_name = CHAMPRESULTS_TIME_NAME + row;
                time_time = CHAMPRESULTS_TIME + row;
            }
        }
    }
    else
    {
        DeleteComponent(CHAMPRESULTS_TIME_PLACE);
        DeleteComponent(CHAMPRESULTS_TIME_NAME);
        DeleteComponent(CHAMPRESULTS_TIME);
    }
    if (time_place)
    {
        SetAlternateStyle(time_place, true);
        SetAlternateStyle(time_name, true);
        SetAlternateStyle(time_time, true);
        SetAlternateColor(time_place, false);
        SetAlternateColor(time_name, false);
        SetAlternateColor(time_time, false);
    }
    if (CRacing->NumOpponents())
    {
        uint row = 0;
        uint standing_rank = 1;
        SetDword(CHAMPRESULTS_STANDING_PLACE, standing_rank++);
        for (uint i = 1; i < CRacing->NumOpponents(); i++)
        {
            PridejComponentPod(CHAMPRESULTS_STANDING_PLACE + row, CHAMPRESULTS_STANDING_PLACE + row + 1, 0, 0, 0, 0);
            PridejComponentPod(CHAMPRESULTS_STANDING_NAME + row, CHAMPRESULTS_STANDING_NAME + row + 1, 0, 0, 0, 0);
            PridejComponentPod(CHAMPRESULTS_STANDING_POINTS + row, CHAMPRESULTS_STANDING_POINTS + row + 1, 0, 0, 0, 0);
            row++;
            SetDword(CHAMPRESULTS_STANDING_PLACE + row, standing_rank++);
        }
    }
    else
    {
        DeleteComponent(CHAMPRESULTS_STANDING_PLACE);
        DeleteComponent(CHAMPRESULTS_STANDING_NAME);
        DeleteComponent(CHAMPRESULTS_STANDING_POINTS);
    }
    for (index = 0; index < CRacing->NumOpponents(); index++)
    {
        C_opponent *opponent = CRacing->GetOpponents()[index];
        uint standing = CRacing->GetCurrentChamp()->GetChampionshipPos(opponent);
        uint place_id = standing + CHAMPRESULTS_STANDING_PLACE - 1;
        uint name_id = standing + CHAMPRESULTS_STANDING_NAME - 1;
        uint points_id = standing + CHAMPRESULTS_STANDING_POINTS - 1;
        if (opponent->IsFinished())
        {
            SetDword(points_id, CRacing->GetCurrentChamp()->GetResults(opponent));
            sprintf(text, "%s/%s", opponent->GetName(), mafiaCarDatabase.GetCarName(opponent->car_id));
            SetText(name_id, (uchar *)text);
            if (opponent == &CRacing->GetHumanOpponent())
            {
                SetAlternateColor(place_id, false);
                SetAlternateColor(name_id, false);
                SetAlternateColor(points_id, false);
                SetAlternateStyle(place_id, true);
                SetAlternateStyle(name_id, true);
                SetAlternateStyle(points_id, true);
            }
        }
        else
        {
            SetHidden(place_id, false);
            SetHidden(name_id, false);
            SetHidden(points_id, false);
        }
    }
    {
    SetDword(CHAMPRESULTS_BEST_LAP, CRacing->GetHumanOpponent().GetBestLapTime());
    }
    SetDword(CHAMPRESULTS_TOTAL_TIME, CRacing->GetHumanOpponent().GetRaceTime());
    return 0;
}

// A half second after the menu was made, again: the racers' rows show who has finished by then (PS2's has a flag of
// the racing's for it)
// FUNCTION: GAME 0x5e7f20
int GM_ChampionshipResults::OnTick(uint time)
{
    if (exchange_timer > time)
    {
        exchange_timer -= time;
        return 0;
    }
    exchange_timer = 500;
    MenuExchange();
    SetHidden(CHAMPRESULTS_WINDOW, CRacing->GMenuGetResultsVisibility());
    return 0;
}

// FUNCTION: GAME 0x5e7f70
int GM_ChampionshipResults::OnClick(uint id)
{
    switch (id)
    {
    case CHAMPRESULTS_CONTINUE:
        MenuCloseAll(-1,RACEMENU_RESULT_CHAMP_CONTINUE);
        break;
    case CHAMPRESULTS_RETRY:
        MenuCloseAll(-1,RACEMENU_RESULT_RETRY);
        break;
    case CHAMPRESULTS_UNKNOWN_2C6:
        MenuCloseAll(-1,RACEMENU_RESULT_39);
        break;
    case CHAMPRESULTS_UNKNOWN_2C7:
        MenuCloseAll(-1,RACEMENU_RESULT_3A);
        break;
    }
    return 0;
}

// The linker folded it with GM_SingleRaceResults', the same code
// FUNCTION: GAME 0x5e6c10 FOLDED
int GM_ChampionshipResults::OnKey(uchar key, uint)
{
    if (key == DIK_F2)
    {
        CRacing->GMenuTogleResultsVisibility();
        if (CRacing)
            SetHidden(CHAMPRESULTS_WINDOW, CRacing->GMenuGetResultsVisibility());
    }
    return 0;
}

// The manufacturers that have a car of the championship's classes: an item for each, the others left out. The two
// branches repeat the item's text as the original does (one statement after the test changes the code); the first two
// calls' results aren't used, the calls are there
// FUNCTION: GAME 0x5e80b0
int GM_SelectChampCarManufacturer::OnCreate()
{
    chosen = -1;
    mafiaLoadSave.FreerideGetEnabledCars();
    if (CRacing)
        mafiaLoadSave.RaceCarsGetEnabled();
    uint classes;
    if (CRacing && CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP)
        classes = CRacing->GetCurrentChamp()->GetCarClasses();
    else
        classes = -1;
    std::vector<uint> cars;
    uint id = SELECTCHAMPCAR_FIRST;
    for (int manufacturer = 0; manufacturer < MANUFACTURERS; manufacturer++)
    {
        cars.clear();
        mafiaCarDatabase.GetCarsByManufacturer(manufacturer, &cars, NULL);
        for (std::vector<uint>::iterator it = cars.begin(); it < cars.end(); it++)
        {
            if (!(mafiaCarDatabase.GetCar(*it)->car_class & classes))
            {
                cars.erase(it);
                it--;
            }
        }
        if (cars.size())
        {
            if (id == SELECTCHAMPCAR_FIRST)
            {
                SetTextID(id, TEXT_MANUFACTURER + manufacturer);
                id++;
            }
            else
            {
                PridejComponentPod(id - 1, id, SELECTCHAMPCAR_WINDOW, SELECTCHAMPCAR_BACK, SELECTCHAMPCAR_LINE, 0);
                SetTextID(id, TEXT_MANUFACTURER + manufacturer);
                id++;
            }
        }
    }
    return 0;
}

// A manufacturer's item opens its cars' menu, BACK closes this one (nested tests, as Championship's)
// FUNCTION: GAME 0x5e8260
int GM_SelectChampCarManufacturer::OnClick(uint id)
{
    if (id != SELECTCHAMPCAR_BACK)
    {
        if (id >= SELECTCHAMPCAR_FIRST && id < SELECTCHAMPCAR_END)
        {
            uint manufacturer = GetTextID(id) - TEXT_MANUFACTURER;
            MenuOpen(new GM_SelectCarModel(manufacturer, &chosen), id);
        }
    }
    else
        MenuClose(-1);
    return 0;
}

// The car models' menu closed with a car: it is the car, and this menu closes too. GM_SelectCarManufacturer's is the
// same code (G2's, folded with this)
// FUNCTION: GAME 0x5e8340 FOLDED
int GM_SelectChampCarManufacturer::OnCloseChild(GM_Menu *child, uint id, uint code)
{
    if (code == 1 && id >= SELECTCHAMPCAR_FIRST && id < SELECTCHAMPCAR_END)
    {
        *car = chosen;
        MenuClose(1);
    }
    return 0;
}

// The car's name with its variant's, and its picture
// FUNCTION: GAME 0x5e8370
int GM_BonusCar::OnCreate()
{
    mafiaCarDatabase.LoadDetails();
    uint level;
    mafiaCarDatabase.GetCarParams(car, NULL, &level, NULL);
    char picture[0x14];
    char text[0x100];
    switch (level)
    {
    case 1:
        // STRING: GAME 0x6384b0
        sprintf(text, "%s %s%s", mafiaCarDatabase.GetCarName(car),
            textDatabase.GetText(mafiaCarDatabase.GetCarSecondName(car, 0)), textDatabase.GetText(TEXT_CAR_LEVEL_1));
        break;
    case 2:
        sprintf(text, "%s %s%s", mafiaCarDatabase.GetCarName(car),
            textDatabase.GetText(mafiaCarDatabase.GetCarSecondName(car, 0)), textDatabase.GetText(TEXT_CAR_LEVEL_2));
        break;
    default:
        sprintf(text, "%s %s", mafiaCarDatabase.GetCarName(car),
            textDatabase.GetText(mafiaCarDatabase.GetCarSecondName(car, 0)));
        break;
    }
    SetText(BONUSCAR_NAME, (uchar *)text);
    sprintf(picture, "car%02u.bmp", car);
    SetString(BONUSCAR_PICTURE, (uchar *)picture);
    mafiaCarDatabase.UnloadDetails();
    return 0;
}

// Any item closes it: the only one is Continue. The PC's arguments are the other way round from the other menus' (PS2's
// are as theirs)
// FUNCTION: GAME 0x5e8480
int GM_BonusCar::OnClick(uint id)
{
    MenuCloseAll(RACEMENU_RESULT_BONUS_CAR, -1);
    return 0;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x5e8490
// $E49

// SYNTHETIC: GAME 0x5e84b0
// $E48
