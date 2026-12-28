// The racing's game loop and menu (PS2's file, between Mission.cpp and pathweb.cpp as here, its functions in PS2's
// order with the podium's two added; the PC's file is the one at 0x549140-0x549e9c, docs/game-files.md):
// ExecuteRacingMenu runs the racing's menus (g_m_race.cpp) and RunRacing the races they choose, GameLoopSingle1 a race
// until its menu ends it, with the podium's cutscene after a race; RacingMisse06 and RacingMisse06ExecuteLoop run the
// race of mission 6, which its script starts.

#include "ui/racing.h"
#include "ui/g_m_race.h"
#include "Main.h"
#include "I3D_cache.h"
#include "IGraph/IGraph.h"
#include "collision/g_colls.h"
#include "input/controls.h"
#include "mission/C_recorder.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "mission/m_cache.h"
#include "tools.h"
#include "ui/g_indicators.h"
#include "ui/g_loadsave.h"
#include "ui/g_m_func.h"
#include "vehicles/C_car.h"
#include "actors/C_human.h"

#include <stdio.h>
#include <string.h>

// Sets the FPU's control word (PC only, the name is ours)
static inline void SetFPUControl(ushort control)
{
    __asm fldcw control
}

// The racing's menu scene (PS2 name): the mission "00menu", which the racing's menus are drawn over
// FUNCTION: GAME 0x549140
void OpenMenuScene()
{
    // STRING: GAME 0x636230
    act_mission->Open("00menu", false, -1, true);
    act_mission->GetGame()->Init();
}

// The championship's final movie (PS2 name; PS2's PlayMovie(bool) plays one of two videos: the PC runs the mission
// "fmvchamp" with its own game loop, without the racing, which it puts back after it)
// FUNCTION: GAME 0x549170
void PlayMovie()
{
    act_mission->GetGame()->Done();
    act_mission->Close();
    // STRING: GAME 0x636254
    act_mission->Open("fmvchamp", false, -1, true);
    // STRING: GAME 0x636238
    gifCollision.LoadCollision("missions\\fmvchamp\\tree.klz", true);
    C_racing *racing = CRacing;
    CRacing = NULL;
    act_mission->GetGame()->Init();
    GameLoopSingle1();
    CRacing = racing;
}

// The podium's scene (PC only, the name is ours): the difference data of the circuit, the camera locked and the HUD's
// flags kept as RECLOADFULL does it, and the recording of the race, which plays the camera along the podium
// FUNCTION: GAME 0x5491e0
void StartPodiumCutscene()
{
    C_circuit *circuit = CRacing->GetCurrentCircuit();
    // STRING: GAME 0x636294
    if (!strcmp(circuit->GetMissionName(), "mise06-autodrom"))
        // STRING: GAME 0x636284
        act_mission->GetGame()->LoadDiffData("difrace6.chg");
    else
        // STRING: GAME 0x636278
        act_mission->GetGame()->LoadDiffData("difrace.chg");
    S_vector x_axis(1.0f, 0.0f, 0.0f);
    S_vector y_axis(0.0f, 1.0f, 0.0f);
    act_mission->GetGame()->GetCamera().LockAt(x_axis, y_axis);
    mafiaIndicators.PushFlags();
    mafiaIndicators.SetFlags(INDF_WIDESCREEN);
    // STRING: GAME 0x636260
    cutscene.RecLoadFull("records\\recordrace.rep");
    mafiaIndicators.WideScreenSetRatio(1.0f / 1.85f);
    mafiaIndicators.WideScreenSetOn(true, 250);
    if (act_mission->GetGame()->GetPlayer())
        act_mission->GetGame()->GetPlayer()->SetIdleAnims(false);
    if (act_mission->GetSkipFrames() < 1)
        act_mission->SetSkipFrames(1);
    SetRecordPlaying(true);
}

// The podium's scene ended (PC only, the name is ours): as RECUNLOAD, with the difference data cleared
// FUNCTION: GAME 0x549300
void EndPodiumCutscene()
{
    act_mission->GetGame()->SetClearDiffData();
    act_mission->GetGame()->DestroyCutsceneParticles();
    cutscene.Close();
    act_mission->GetGame()->GetCamera().Unlock(false);
    mafiaIndicators.PopFlags();
    mafiaIndicators.WideScreenSetOn(false, 250);
    if (act_mission->GetGame()->GetPlayer())
        act_mission->GetGame()->GetPlayer()->SetIdleAnims(true);
    if (act_mission->GetSkipFrames() < 2)
        act_mission->SetSkipFrames(2);
    act_mission->GetGame()->GetSoundArena().Init();
    SetRecordPlaying(false);
}

// The race's loop (PS2 name), as GameLoopSingle's with the racing's changes: the timer first, the car's
// replacement on its key, the end of the race (the championship's results, the podium and its scene, the movie after
// the last circuit) and the racing's menu on Escape, which ends or restarts the race.
// FUNCTION: GAME 0x5493d0
void GameLoopSingle1()
{
    igraph->NullTimer();
    bool podium_active = false;
    uint frames = 0;
    while (act_mission->GetGame()->IsInitialized())
    {
        int time = igraph->GetTimer(1, 83);
        igraph->ProcessWinMessages();
        igraph->UpdateMouseData();
        igraph->UpdateKeyboardData();
        uchar key = igraph->ReadKey();
        for (int i = joy.size(); i--;)
            joy[i]->Update(JOY_UPDATE_RESET);
        controls.Update(false);
        uchar c = igraph->ReadKey();
        if (c && act_mission->GetGame()->CheatKey(igraph->TranslateKey(c, igraph->GetShiftKeys(false))))
        {
            key = 0;
            float *values, *pressed;
            controls.GetValues(values, 0);
            controls.GetValues(pressed, CONTROLS_PRESSED);
            for (int j = controls.NumControls(); j--;)
            {
                values[j] = 0.0f;
                pressed[j] = 0.0f;
            }
        }
        float *values, *pressed;
        controls.GetValues(values, 0);
        controls.GetValues(pressed, CONTROLS_PRESSED);
        if (values[CTRL_REPLACE_CAR] != 0.0f)
            CRacing->GetHumanOpponent().Recover();
        if (act_mission->GetGame()->IsInitialized())
            cutscene.ScaleTime((uint &)time);
        mafiaLoadSave.ReplayTick(time);
        act_mission->Tick(time);
        // Keep the frame-local flag in BL across the finish and cutscene checks.
        bool podium = podium_active;
        if (CRacing && CRacing->GetHumanOpponent().IsFinished())
        {
            if (!podium)
            {
                CRacing->EndRace();
                CRacing->GetRcamTimer().Set(0);
                if (CRacing->IsMissionRace() || CRacing->IsRepeatRace() || CRacing->GetRaceMode() != RACE_MODE_RACE)
                    return;
                uint place = CRacing->GetHumanOpponent().GetId();
                if (CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP)
                {
                    if (CRacing->IsLastChampCircuit())
                    {
                        podium = true;
                        place = CRacing->GetCurrentChamp()->GetChampionshipPos(&CRacing->GetHumanOpponent());
                    }
                }
                CRacing->FakeFinalPositions();
                if (podium)
                {
                    if (place == 1)
                        PlayMovie();
                    return;
                }
                if (place > 3)
                    return;
                CRacing->CreatePodium();
                StartPodiumCutscene();
                podium = true;
            }
        }
        else if (!podium && CRacing)
            goto race;
        frames++;
        if (!cutscene.IsPlaying())
        {
            if (podium)
            {
                EndPodiumCutscene();
                CRacing->DeletePodium();
                return;
            }
            if (frames > 20)
                return;
        }
    race:
        podium_active = podium;
        if (base_cache.IsOpen())
            base_cache.Tick(time);
        cutscene.Tick(time);
        // The Space test at 0x5497bb also runs during a race unless Escape opened the menu.
        C_racing *race = CRacing;
        if (race)
            race->StartTimer();
        if (race && key == DIK_ESCAPE)
        {
            act_mission->GetGame()->PauseAllSounds();
            GM_GameMenuRacing *menu = new GM_GameMenuRacing;
            int choice = GM_Menu::ExecuteMenu(menu, false, true);
            act_mission->GetGame()->PlayAllSounds(true);
            switch (choice)
            {
            case GAMEMENU_RESULT_CONTROLS:
                act_mission->GetGame()->UpdateControls();
                break;
            case GAMEMENURACING_RESULT_SKIP:
                if (CRacing)
                    CRacing->GetHumanOpponent().SetDeath(true);
                break;
            }
            // Exit is checked after the controls and skip cases at 0x5497a5.
            if (choice == GAMEMENU_RESULT_EXIT)
            {
                mafiaLoadSave.ReplaySet(false, false);
                return;
            }
            CRacing->AddElapsedTime();
        }
        else if (key == DIK_SPACE && cutscene.IsPlaying())
            cutscene.Stop();
        mafiaIndicators.Tick(time);
        act_mission->GetScene()->Render();
        if (act_mission->PresentFrame())
            igraph->Present();
        if (silver_screen.IsActive())
            silver_screen.Tick(time);
        if (act_mission->GetGame()->IsGameFailed() && CRacing)
            CRacing->GetHumanOpponent().SetDeath(true);
        SetFPUControl(0x3f);
    }
}

// The race (PS2 name): opens the circuit's mission (mirrored if the race is), runs the race with its loop
// until it is not to be repeated, and opens the menu it ends in, which the racing menu runs; result is what the menu
// returns while it runs (RACEMENU_RESULT_NONE for none)
// FUNCTION: GAME 0x549920
GM_Menu *RunRacing(uint &result)
{
    char name[256];
    int failed;
    if (CRacing->IsMirror())
    {
        // STRING: GAME 0x6362e8
        sprintf(name, "%s_mirror", CRacing->GetCurrentCircuit()->GetMissionName());
        failed = act_mission->Open(name, false, -1, true);
    }
    else
    {
        char *circuit_name = CRacing->GetCurrentCircuit()->GetMissionName();
        failed = act_mission->Open(circuit_name, false, -1, true);
    }
    if (!failed)
    {
        act_mission->ResetMissionNumbers();
        act_mission->SetMissionNumber(RACING_MISSION_NUMBER);
        act_mission->KeepMissionNumber();
        CRacing->SetRepeatRace(true);
        while (CRacing->IsRepeatRace())
        {
            CRacing->SetRepeatRace(false);
            if (CRacing->IsReplay())
                mafiaLoadSave.ReplaySet(false, true);
            else
                mafiaLoadSave.ReplaySet(true, false);
            if (CRacing->IsMirror())
                // STRING: GAME 0x6362cc
                sprintf(name, "missions\\%s_mirror\\tree.klz", CRacing->GetCurrentCircuit()->GetMissionName());
            else
                // STRING: GAME 0x6362b4
                sprintf(name, "missions\\%s\\tree.klz", CRacing->GetCurrentCircuit()->GetMissionName());
            gifCollision.LoadCollision(name, true);
            act_mission->GetGame()->Init();
            GameLoopSingle1();
            act_mission->GetGame()->Done();
            mafiaLoadSave.ReplaySet(false, false);
        }
        switch (CRacing->GetRaceMode())
        {
        case RACE_MODE_RACE:
            result = RACEMENU_RESULT_NONE;
            OpenMenuScene();
            if (CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP)
            {
                if (CRacing->GetRaceMode() == RACE_MODE_PRACTICE)   // never true in this case, the original tests it
                    return GM_Racing::OpenMenuForChampionship(2);
                std::vector<C_champ_circuit *> &circuits = CRacing->GetCurrentChamp()->GetCircuits();
                uint count = circuits.size();
                C_champ_circuit *last = count ? circuits[count - 1] : NULL;
                if (CRacing->GetCurrentChampCircuit() == last && CRacing->GetCurrentChamp()->GetLockState() == 0)
                    return GM_Racing::OpenMenuForChampionship(0);
                return GM_Racing::OpenMenuForChampionship(1);
            }
            if (CRacing->GetRaceType() == RACE_TYPE_SINGLE)
                return GM_Racing::OpenMenuForSingleRace(false);
            return GM_Racing::OpenMenuForSingleRace(true);
        case RACE_MODE_PRACTICE:
        case RACE_MODE_QUALIFYING:
            result = RACEMENU_RESULT_NONE;
            OpenMenuScene();
            if (CRacing->GetRaceType() == RACE_TYPE_CHAMPIONSHIP)
                return GM_Racing::OpenMenuForChampionship(2);
            return GM_Racing::OpenMenuForSingleRace(true);
        default:
            result = 2;
        }
    }
    OpenMenuScene();
    return NULL;
}

// The racing's menu (PS2 name): the racing's main menu with CRacing created, whose choices run a race of
// that mode (RunRacing opens the menu it ends in) or the replay of the best one, until the player leaves
// FUNCTION: GAME 0x549b80
void ExecuteRacingMenu()
{
    uint choice = RACEMENU_RESULT_NONE;
    GM_Menu *menu = new GM_Racing;
    while (choice != RACEMENU_RESULT_EXIT && choice != GAMEMENU_RESULT_EXIT && menu)
    {
        choice = GM_Menu::ExecuteMenu(menu, true, true);
        menu = NULL;
        switch (choice)
        {
        case RACEMENU_RESULT_PRACTICE:
            CRacing->SetRaceMode(RACE_MODE_PRACTICE);
            CRacing->SetSavedLaps(CRacing->GetLaps());
            CRacing->SetLaps(99);
            menu = RunRacing(choice);
            choice = RACEMENU_RESULT_NONE;
            break;
        case RACEMENU_RESULT_QUALIFY:
            CRacing->SetRaceMode(RACE_MODE_QUALIFYING);
            CRacing->SetSavedLaps(CRacing->GetLaps());
            CRacing->SetLaps(2);
            menu = RunRacing(choice);
            choice = RACEMENU_RESULT_NONE;
            break;
        case RACEMENU_RESULT_RACE:
            CRacing->SetRaceMode(RACE_MODE_RACE);
            menu = RunRacing(choice);
            choice = RACEMENU_RESULT_NONE;
            break;
        case RACEMENU_RESULT_REPLAY:
            if (mafiaLoadSave.ReplayLoad(CRacing->GetCurrentCircuitID()))
            {
                CRacing->SetRaceType(RACE_TYPE_REPLAY);
                CRacing->SetReplay(true);
                menu = RunRacing(choice);
            }
            choice = RACEMENU_RESULT_NONE;
            break;
        }
    }
}

// The race of mission 6 (PS2 name): creates the racing the mission's script asks for, a race on the
// circuit of that number with that many laps and opponents, and the player's car (the parameters' names are ours)
// FUNCTION: GAME 0x549d00
void RacingMisse06(uint laps, uint opponents, uint circuit, uint car_id)
{
    if (!CRacing)
    {
        CRacing = new C_racing;
        CRacing->SetMissionRace(true);
        // STRING: GAME 0x6362fc
        strcpy(CRacing->GetHumanOpponent().GetName(), "Tommy Angelo");
        CRacing->SetDamageAsked(false);
        if (circuit < CRacing->GetCircuits().size())
            CRacing->SetCurrentCircuit(CRacing->GetCircuits()[circuit]);
        CRacing->SetDifficulty(1);
        CRacing->GetHumanOpponent().SetCarId(car_id);
        CRacing->SetLaps(laps);
        CRacing->SetRaceType(RACE_TYPE_SINGLE);
        CRacing->SetRaceMode(RACE_MODE_RACE);
        CRacing->GenerateOpponents(opponents);
        CRacing->SetDamage(true);
    }
}

// The race of mission 6's frame (PS2 name): runs the race, and gives the script its result, 1 for a win
// and 2 for a race not finished, otherwise 0; 3 where there is no race
// FUNCTION: GAME 0x549e20
uint RacingMisse06ExecuteLoop()
{
    if (CRacing->IsMissionRace())
    {
        mafiaLoadSave.ReplaySet(true, false);
        GameLoopSingle1();
        int place = CRacing->GetHumanOpponent().GetId();
        if (place == 1)
            return 1;
        return place ? 0 : 2;
    }
    return 3;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x549e70
// $E72

// SYNTHETIC: GAME 0x549e90
// $E71
