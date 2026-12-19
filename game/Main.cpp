// The game's start and its main loop: PS2's Main.cpp (main, InitSystem, CloseSystem, GameLoopSingle,
// InternMissionInit, InitErrorMessageBox, MessageBoxGraph). In the original 0x5bce00-0x5c25ac. Written whole: the
// globals in the order of their initializers, SetWBuffer, cbScene, InternMissionInit, GameLoopSingle, main, InitSystem,
// InitErrorMessageBox and CloseSystem, the PC's InitJoy, CloseJoy, GraphErrorHandler and RacingInMainMenu, and the
// caches' functions the original has here (game/I3D_cache.h).
// Open: InitSystem's registers from the fatal store on and in the version check's failure, CloseSystem's ebx restore.
// The engine's IGraph.h brings LS3DF's I3d_math.h, whose static zero vector gives this file a dynamic initializer
// the original's files don't have (docs/game-files.md). The .bss names: PS2's isound, driver and the caches' don't give
// the original's order (driver, isound, igraph, setting), so at least those had other names on the PC.

#include "Main.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "ui/g_m_func.h"
#include "ui/g_m_carc.h"
#include "ui/racing.h"
#include "ui/g_loadsave.h"
#include "ui/g_indicators.h"
#include "collision/g_colls.h"
#include "Winstuff.h"
#include "I3D_cache.h"
#include "actors/C_actor.h"
#include "actors/C_animations.h"
#include "actors/C_player.h"
#include "vehicles/C_car.h"
#include "vehicles/C_Vehicle.h"
#include "input/C_ff_manager.h"
#include "mission/C_program.h"
#include "input/controls.h"
#include "ui/console.h"
#include "g_lines.h"
#include "tools.h"
#include "mission/C_recorder.h"
#include "mission/m_cache.h"

#include <settings_registry.h>
#include <process.h>
#include <stdio.h>
#include <vector>

#include "IGraph/IGraph.h"
#include "I3D/I3D.h"
#include "ISound/ISound.h"
#include "ijoy.h"
#include "rw_data.h"
#include "res/resource.h"

// The constructed globals in the order of the original's dynamic initializers, from setting's (0x5bce00) to
// ff_manager's (0x5bd580)
// GLOBAL: GAME 0x647ee4
S_settings setting;
// GLOBAL: GAME 0x647df8
C_mission main_mission;
// GLOBAL: GAME 0x63788c
C_mission *act_mission = &main_mission;
// The game's archives, in the order InitSystem opens them and gives them their keys: their places in dta_names and
// RW_data. a1.dta can stay on the first CD. The names are ours.
enum E_ARCHIVE {
    ARCHIVE_A8,
    ARCHIVE_B8,                         // the only one that may be missing
    ARCHIVE_A2,
    ARCHIVE_A6,
    ARCHIVE_A0,
    ARCHIVE_A1,
    ARCHIVE_A3,
    ARCHIVE_AC,
    ARCHIVE_A4,
    ARCHIVE_AA,
    ARCHIVE_A5,
    ARCHIVE_A7,
    ARCHIVE_A9,
    ARCHIVE_AB,
    NUM_ARCHIVES,
};

// The keys InitSystem passes to UnlockPack. a3.dta, ac.dta and a4.dta share one, a0.dta and ab.dta another.
const __int64 ARCHIVE_KEY_A8 = 0xec45d8ce6a63fa71i64;
const __int64 ARCHIVE_KEY_B8 = 0xb60f823f79e21cdbi64;
const __int64 ARCHIVE_KEY_A2 = 0xb6399e191417d340i64;
const __int64 ARCHIVE_KEY_A6 = 0x5055da68728e2db9i64;
const __int64 ARCHIVE_KEY_A0 = 0xec48fe177f3d9b74i64;
const __int64 ARCHIVE_KEY_A1 = 0x0900210ee7375f59i64;
const __int64 ARCHIVE_KEY_A3 = 0x771f3888a94b8d3ci64;
const __int64 ARCHIVE_KEY_AC = 0x771f3888a94b8d3ci64;
const __int64 ARCHIVE_KEY_A4 = 0x771f3888a94b8d3ci64;
const __int64 ARCHIVE_KEY_AA = 0x67da216ed4ad90c6i64;
const __int64 ARCHIVE_KEY_A5 = 0xea3404204f4bb0c6i64;
const __int64 ARCHIVE_KEY_A7 = 0xe266fe62f4f03a72i64;
const __int64 ARCHIVE_KEY_A9 = 0x5b763446959d1117i64;
const __int64 ARCHIVE_KEY_AB = 0xec48fe177f3d9b74i64;

// GLOBAL: GAME 0x637890
const char *dta_names[NUM_ARCHIVES] = {
    // STRING: GAME 0x637930
    "a8.dta",
    // STRING: GAME 0x637928
    "b8.dta",
    // STRING: GAME 0x637920
    "a2.dta",
    // STRING: GAME 0x637918
    "a6.dta",
    // STRING: GAME 0x637910
    "a0.dta",
    // STRING: GAME 0x637908
    "a1.dta",
    // STRING: GAME 0x637900
    "a3.dta",
    // STRING: GAME 0x6378f8
    "ac.dta",
    // STRING: GAME 0x6378f0
    "a4.dta",
    // STRING: GAME 0x6378e8
    "aa.dta",
    // STRING: GAME 0x6378e0
    "a5.dta",
    // STRING: GAME 0x6378d8
    "a7.dta",
    // STRING: GAME 0x6378d0
    "a9.dta",
    // STRING: GAME 0x6378c8
    "ab.dta",
};
// The original's three have dynamic initializers
// GLOBAL: GAME 0x647dd0
C_I3D_model_cache model_cache;
// GLOBAL: GAME 0x647da8
C_I3D_sound_cache sound_cache;
// GLOBAL: GAME 0x647d80
C_I3D_anim_cache anim_cache;
// Constructed by its dynamic initializer (0x5bd450)
// GLOBAL: GAME 0x647c30
C_controls controls;
// The joysticks InitJoy found (PS2's is a vector<C_Joy *>)
// GLOBAL: GAME 0x647c1c
std::vector<C_Joy *> joy;
// CHANGE_MISSION's (PS2 names). The two vectors' empty dynamic initializers are the original's two before
// ff_manager's (0x5bd540, 0x5bd560).
// GLOBAL: GAME 0x647ba0
char NewMission[32];
// GLOBAL: GAME 0x647b9c
bool ActiveNewMission;
// GLOBAL: GAME 0x647b7c
char NewMission_ENTRY[32];
// PS2's, constructed by its dynamic initializer (0x5bd4e0)
// GLOBAL: GAME 0x647bc0
C_silver_screen silver_screen;
// GLOBAL: GAME 0x647b70
S_vector NewMission_POS;
// GLOBAL: GAME 0x647b58
S_vector NewMission_ROT[2];
// The original's has a dynamic initializer (0x5bd590)
// GLOBAL: GAME 0x647b28
C_ff_manager ff_manager;
// PS2's has 12 archives
// GLOBAL: GAME 0x647be4
C_rw_data *RW_data[NUM_ARCHIVES];
// GLOBAL: GAME 0x647ed8
I3D_driver *driver;
// GLOBAL: GAME 0x647edc
ISND_driver *isound;
// GLOBAL: GAME 0x647ee0
IGraph *igraph;
// The name is ours
// GLOBAL: GAME 0x647f24
C_JoyBase *joy_base;
// PS2's is initialized data
// GLOBAL: GAME 0x647f28
C_actor *NewMissionActors[2] = {NULL, NULL};
// GLOBAL: GAME 0x647f30
float NewMissionSpeed = 0.0f;
// GLOBAL: GAME 0x647f34
bool _is_intro_ = false;

static bool InitSystem(void *hinstance, bool &fatal);
static void InitErrorMessageBox(LS3D_RESULT result, int base);

// The w-buffer only where setup.exe turned it on, as PS2's
// FUNCTION: GAME 0x5bd5c0
void SetWBuffer(bool on)
{
    if (on && setting.w_buffer)
        driver->SetState(RS_WBUFFER, true);
    else
        driver->SetState(RS_WBUFFER, false);
}

// The joysticks (PC only, the name is ours): every device IJoy finds, with force feedback reset and turned on. Its y
// axis is inverted only when CreateJoy fails, which leaves the joystick NULL: CreateJoy returns true on success.
// FUNCTION: GAME 0x5bd5f0
void InitJoy(HINSTANCE hinstance)
{
    if (!CreateJoyBase(&joy_base, hinstance, (HWND)igraph->GetMainHWND(), NULL, 0))
        return;
    int count = joy_base->GetDeviceCount();
    for (int i = 0; i < count; i++)
    {
        C_Joy *j;
        if (!joy_base->CreateJoy(&j, i, JOY_BACKGROUND))
            j->SetAxisMode(JOY_Y, JOY_AXIS_INVERT);
        joy.push_back(j);
        j->SendFFCommand(JOY_FF_RESET);
        j->SendFFCommand(JOY_FF_STOP_ALL);
        j->SendFFCommand(JOY_FF_SET_ACTUATORS_OFF);
        j->SendFFCommand(JOY_FF_SET_ACTUATORS_ON);
    }
}

// Releases the joysticks and IJoy (PC only, the name is ours)
// FUNCTION: GAME 0x5bd870
void CloseJoy()
{
    for (int i = 0; i < joy.size(); i++)
        joy[i]->Release();
    joy.clear();
    if (joy_base)
    {
        joy_base->Release();
        joy_base = NULL;
    }
}

// The scene's callback (PS2 name), which InitSystem asks for after the scene and after the whole frame. After the frame
// it draws over it, in PS2's order but for PS2's inventory and LSI setup: the frame's lines, the HUD, the active menu
// and the consoles. After the scene it does nothing, as PS2's: the empty case shares the default's code.
// FUNCTION: GAME 0x5bd8d0
uint __stdcall cbScene(SCN_CALLBACK_MESSAGE message, uint param1, uint param2)
{
    switch (message)
    {
    case SCN_CALLBACK_POST_RENDER:
        DrawLines();
        ClearLines();
        mafiaIndicators.DrawAll();
        if (GM_Menu::activeMenuWindow)
            GM_Menu::activeMenuWindow->Draw(MENUDRAW_ALL);
        ConsoleRender();
        break;
    case SCN_CALLBACK_POST_SCENE:
        break;
    }
    return 0;
}

// The scripts' CHANGE_MISSION (PS2 name), which GameLoopSingle runs once a script asked for another mission: without
// an entry (NewMission_ENTRY) the new mission just opens, its collisions load and its game starts. With one, the player
// and the car carried in NewMissionActors leave the old mission's game, the player's inventory kept aside, and join
// the new one's at NewMission_POS and NewMission_ROT relative to the entry's frame: the new mission's own player is
// deleted, the carried car's frame gets an underscore after its name where the new mission has a frame of that name,
// and the car keeps only the player in its seats and starts at NewMissionSpeed (km/h), the camera following it.
// The game, the scene and the camera through their accessors: those inline calls still to come leave the inventory's
// arrays' construction, its cycle's erase and the active actors' insert out of line, as the original has them, where
// the members read directly let VC6 inline all three.
// FUNCTION: GAME 0x5bd910
void InternMissionInit()
{
    igraph->Clear(0, 1.0f, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER);
    igraph->Present();
    if (!strlen(NewMission_ENTRY))
    {
        act_mission->GetGame()->Done();
        act_mission->Close();
        act_mission->Open(NewMission, false, (uint)-1, true);
        char name[128];
        sprintf(name, "missions\\%s\\tree.klz", NewMission);
        gifCollision.LoadCollision(name, true);
        act_mission->GetGame()->Init();
        return;
    }

    // The carried actors leave the old mission's game
    if (NewMissionActors[0])
    {
        switch (NewMissionActors[0]->GetType())
        {
        case ACTOR_PLAYER:
            ((C_human *)NewMissionActors[0])->DeactivateColls(false);
            break;
        case ACTOR_CAR:
            ((C_car *)NewMissionActors[0])->DeleteProjectorLightsFromSectors();
            ((C_car *)NewMissionActors[0])->DeleteSoundsFromSectors();
            ((C_car *)NewMissionActors[0])->DeactivateCar(1);
            ((C_car *)NewMissionActors[0])->EnableSounds(false);
            break;
        }
        NewMissionActors[0]->GetFrame()->LinkTo(NULL, 0);
    }

    // The player's inventory, kept aside while the missions change (constructed as C_human's constructor does it: the
    // arrays and Clear out of line)
    G_Inventory inventory;
    int i;
    for (i = 0; i < 2; i++)
    {
        if (NewMissionActors[i] && NewMissionActors[i]->GetType() == ACTOR_PLAYER)
        {
            inventory = ((C_human *)NewMissionActors[i])->GetInventory();
            ((C_human *)NewMissionActors[i])->GetInventory().Clear();
            ((C_human *)NewMissionActors[i])->ChangeWeaponModel();
            break;
        }
    }

    act_mission->GetGame()->Done();
    act_mission->Close();
    act_mission->Open(NewMission, false, (uint)-1, true);
    char name[128];
    sprintf(name, "missions\\%s\\tree.klz", NewMission);
    gifCollision.LoadCollision(name, true);

    // The new mission's own player goes, the search starting again after each (PS2's flag, which VC6 threads into the
    // jump back)
    std::vector<C_actor *> &actors = act_mission->GetActors();
    bool found;
    do
    {
        found = false;
        for (i = actors.size(); i--;)
        {
            if (actors[i]->GetType() == ACTOR_PLAYER)
            {
                I3D_frame *frm = actors[i]->GetFrame();
                act_mission->DelActor(actors[i]);
                frm->LinkTo(NULL, 0);
                frm->Release();
                found = true;
                break;
            }
        }
    } while (found);
    // A frame of the carried car's name in the new mission: the car's own gets an underscore after it (the name's copy
    // isn't freed)
    if (NewMissionActors[0] && NewMissionActors[0]->GetType() == ACTOR_CAR && NewMissionActors[0]->GetFrame())
    {
        for (i = actors.size(); i--;)
        {
            if (actors[i]->GetFrame() &&
                !strcmp(actors[i]->GetFrame()->GetName(), NewMissionActors[0]->GetFrame()->GetName()))
            {
                char *new_name = new char[strlen(NewMissionActors[0]->GetFrame()->GetName()) + 2];
                strcpy(new_name, NewMissionActors[0]->GetFrame()->GetName());
                strcat(new_name, "_");
                NewMissionActors[0]->GetFrame()->SetName(new_name);
                break;
            }
        }
    }
    act_mission->GetGame()->Init();

    for (i = 0; i < 2; i++)
    {
        if (NewMissionActors[i])
        {
            // The original pushes a temporary's address, PS2's too, so the argument is an rvalue, not the global (VC6
            // keeps a cast to the same type an lvalue); through a reference to the vector, the temporary is stored
            // after the mission's load, as the original's
            std::vector<C_actor *> &carried = act_mission->GetGame()->GetCarriedActors();
            carried.push_back(&*NewMissionActors[i]);
            if (NewMissionActors[i]->GetType() != ACTOR_CAR)
                NewMissionActors[i]->SetOwnFrame(true);
            NewMissionActors[i]->SetSavedParent(NULL);
        }
    }
    // The player gets the inventory back
    for (i = 0; i < 2; i++)
    {
        if (NewMissionActors[i] && NewMissionActors[i]->GetType() == ACTOR_PLAYER)
        {
            ((C_human *)NewMissionActors[i])->inventory = inventory;
            ((C_human *)NewMissionActors[i])->ChangeWeaponModel();
            if (!act_mission->GetGame()->GetPlayer())
                ((C_player *)NewMissionActors[i])->AddAlphaObject(((C_human *)NewMissionActors[i])->GetWeaponModel());
            break;
        }
    }

    // At the entry
    I3D_frame *entry = act_mission->GetScene()->GetPrimarySector()->FindChildFrame(NewMission_ENTRY, ENUMF_ALL);
    std::vector<C_actor *> &active_actors = act_mission->GetGame()->GetActiveActors();
    if (NewMissionActors[0] && NewMissionActors[0]->GetFrame())
    {
        NewMissionActors[0]->GetFrame()->LinkTo(act_mission->GetScene()->GetPrimarySector(), 0);
        NewMissionActors[0]->GetFrame()->Update();
        if (entry)
        {
            S_matrix m = entry->GetMatrix();
            NewMission_POS *= m;
            NewMissionActors[0]->GetFrame()->SetPos(NewMission_POS);
            m(3).x = m(3).y = m(3).z = 0.0f;
            NewMission_ROT[0] *= m;
            NewMission_ROT[1] *= m;
            NewMissionActors[0]->GetFrame()->SetDir1(NewMission_ROT[0], NewMission_ROT[1]);
            NewMissionActors[0]->GetFrame()->Update();
        }
        mafiaIndicators.show_flags &= ~INDF_MAP;
        if (NewMissionActors[0])
        {
            switch (NewMissionActors[0]->GetType())
            {
            case ACTOR_PLAYER:
                {
                    ((C_human *)NewMissionActors[0])->SetTrackTest(0);
                    // The placement from the frame through one load of the actor and of its frame, kept across
                    // GetDir's calls (PS2 the same): the global written at each use is loaded again after the stores
                    C_actor *player = NewMissionActors[0];
                    player->pos = player->GetFrame()->GetPos();
                    player->dir = player->GetFrame()->GetDir();
                    mafiaIndicators.show_flags &= ~INDF_TACHOMETR;
                    ((C_player *)NewMissionActors[0])->IndicatorSetAimed();
                    ((C_player *)NewMissionActors[0])->LockControls(true);
                    ((C_player *)NewMissionActors[0])->LockControls(false);
                    ((C_human *)NewMissionActors[0])->GetAnimMachine().Reset();
                    ((C_human *)NewMissionActors[0])->ActivateColls(HUMAN_COLLS_ALL);
                    // Each case's spare in a block of its own: they share the slot of GetDir's square, where an
                    // address taken in the case's scope keeps them apart, and VC6 merges the two cases from GetAmmo
                    {
                        int spare;
                        uint ammo = ((C_human *)NewMissionActors[0])->GetInventory().GetAmmo(&spare);
                        mafiaIndicators.PlayerSetAmmo(ammo, spare);
                    }
                }
                break;
            case ACTOR_CAR:
                {
                    C_car *car = (C_car *)NewMissionActors[0];
                    car->ResetCar();
                    car->EnableSounds(true);
                    // The seats keep only the player
                    for (int seat = car->GetNumSeats(); seat--;)
                    {
                        if (car->GetOwner(seat) != NewMissionActors[1])
                            car->SetOwner(NULL, seat, 0.0f);
                    }
                    if (!((C_human *)NewMissionActors[1])->GetSeat())
                        mafiaIndicators.show_flags |= INDF_RADAR | INDF_TACHOMETR;
                    mafiaIndicators.show_flags &= ~INDF_CROSSHAIR;
                    mafiaIndicators.RadarAddCar((C_car *)NewMissionActors[0], (uint)-1);
                    car->AddProjectorLightsToSectors();
                    car->AddSoundsToSectors();
                    mafiaLoadSave.CarIsStolen((C_car *)NewMissionActors[0]);
                    if (car->GetSpeedLimit() < 800.0f)
                        mafiaIndicators.show_flags |= INDF_SPEED_LIMITER;
                    if (NewMissionActors[1])
                    {
                        ((C_player *)NewMissionActors[1])->IndicatorSetAimed();
                        int spare;
                        uint ammo = ((C_human *)NewMissionActors[1])->GetInventory().GetAmmo(&spare);
                        mafiaIndicators.PlayerSetAmmo(ammo, spare);
                    }
                }
                break;
            }
        }
    }

    // Into the new mission's game
    for (i = 0; i < 2; i++)
    {
        if (NewMissionActors[i])
        {
            NewMissionActors[i]->InternalPlacementReset();
            act_mission->AddActor(NewMissionActors[i], false);
            active_actors.push_back(NewMissionActors[i]);
            C_human *human = (C_human *)NewMissionActors[i];
            if (human->GetType() == ACTOR_PLAYER)
            {
                // The HUD's health, never 0 while he lives
                uint lives = (int)(human->GetProperty(HUMAN_PROPERTY_ENERGY) /
                    human->GetMaxProperty(HUMAN_PROPERTY_ENERGY) * 100.0f);
                if (human->GetAlive() && lives < 1)
                    lives = 1;
                mafiaIndicators.PlayerSetLives(lives);
                C_game *game = act_mission->GetGame();
                game->SetPlayer(game->camera_human = human);
                game->GetCamera().SetPlayer(human);
                human->GetBlobLog().Clear();
                human->loc.Init(human);
            }
            NewMissionActors[i]->number |= ACTOR_NUMBER_CARRIED;
        }
    }
    act_mission->GetGame()->GetCamera().Reset();
    act_mission->GetGame()->GetCamera().SetCamera(act_mission->GetScene()->GetActiveCamera());
    for (i = 0; i < 2; i++)
    {
        if (NewMissionActors[i] && NewMissionActors[i]->type == ACTOR_PLAYER)
            act_mission->GetGame()->GetCamera().SetPlayer((C_human *)NewMissionActors[i]);
    }
    // The car at its speed, or settled where it stands. The camera gets the global again, which VC6 loads into the
    // car's register after the calls and takes from it where none came.
    if (NewMissionActors[0] && NewMissionActors[0]->type == ACTOR_CAR)
    {
        C_car *car = (C_car *)NewMissionActors[0];
        if (NewMissionSpeed > 0.0f)
        {
            car->Deactivate(0);
            car->Reset(NewMissionSpeed / 3.6f, true);
        }
        else if (NewMissionSpeed == 0.0f)
        {
            car->Deactivate(0);
            car->Reset(0.0f, true);
            car->CalmVehicle(20);
        }
        act_mission->GetGame()->GetCamera().SetCar((C_car *)NewMissionActors[0]);
    }
    act_mission->GetGame()->GetCamera().mode_changed = true;
    // Cleared as main clears them: the memset's zero register is its own
    memset(NewMissionActors, 0, sizeof(NewMissionActors));
}

// The FPU's control word the frame ends with: all exceptions masked, 24-bit precision, round to nearest
#define FPU_CONTROL_SINGLE 0x3f

// Loads the FPU's control word (PC only, the name is ours)
static inline void SetFPUControl(ushort control)
{
    __asm fldcw control
}

// The game's loop (PS2's), which main runs after loading each mission, while the game is initialized: the windows'
// messages and the input, the joysticks and the controls, the cheats' keys (a key a cheat took leaves the controls
// without values and Escape unpressed), the cutscene's time and the mission's tick, the city's blocks, Escape's menu (in
// the intro it skips the cutscene instead, as Space and Enter always do), the mission's end, the HUD, the frame, the
// cinema bars and CHANGE_MISSION; each frame ends with the FPU in single precision, as Direct3D sets it.
// The cheats' key and the cutscene's test reach the game through GetGame(): an inline call, which VC6 evaluates before
// CheatKey's argument (the original keeps the game in edi across TranslateKey), where the member read directly comes
// after it.
// The loop's test goes through IsInitialized(), which has the first test reuse eax for the flag (cl read directly).
// FUNCTION: GAME 0x5be750
void GameLoopSingle()
{
    igraph->NullTimer();
    while (act_mission->GetGame()->IsInitialized())
    {
        igraph->ProcessWinMessages();
        igraph->UpdateMouseData();
        igraph->UpdateKeyboardData();
        uchar key = igraph->ReadKey();
        uint time = igraph->GetTimer(16, 83);
        for (int i = joy.size(); i--;)
            joy[i]->Update(JOY_UPDATE_RESET);
        controls.Update(false);
        uchar c = igraph->ReadKey();
        if (c && act_mission->GetGame()->CheatKey(igraph->TranslateKey(c, igraph->GetShiftKeys(false) & 0xf)))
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
        if (act_mission->GetGame()->IsInitialized())
            cutscene.ScaleTime(time);
        act_mission->Tick(time);
        cutscene.Tick(time);
        if (base_cache.IsOpen())
            base_cache.Tick(time);
        if (key == DIK_ESCAPE)
        {
            if (cutscene.IsPlaying() && _is_intro_)
                cutscene.Stop();
            else
            {
                act_mission->GetGame()->PauseAllSounds();
                int choice = GM_Menu::ExecuteMenu(new GM_GameMenu, false, true);
                act_mission->GetGame()->PlayAllSounds(choice != GAMEMENU_RESULT_EXIT);
                if (choice == GAMEMENU_RESULT_CONTROLS)
                    act_mission->GetGame()->UpdateControls();
                else if (choice == GAMEMENU_RESULT_EXIT)
                {
                    if (cutscene.IsPlaying())
                    {
                        cutscene.Stop();
                        cutscene.Close();
                    }
                    return;
                }
                else if (choice == MAINMENU_LOAD_GAME)
                    mafiaLoadSave.SaveGameLoad();
            }
        }
        else if (key == DIK_SPACE || key == DIK_RETURN)
        {
            if (cutscene.IsPlaying())
                cutscene.Stop();
        }
        if (act_mission->GetGame()->GetMissionEnd())
        {
            if (act_mission->GetGame()->GetMissionEnd() == MISSION_END_EXIT)
                return;
            if (act_mission->GetGame()->GetMissionEnd() == MISSION_END_RETRY)
            {
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameLoad();
            }
        }
        mafiaIndicators.Tick(time);
        act_mission->GetScene()->Render();
        if (act_mission->PresentFrame())
            igraph->Present();
        if (silver_screen.IsActive())
            silver_screen.Tick(time);
        if (ActiveNewMission)
        {
            ActiveNewMission = false;
            InternMissionInit();
        }
        SetFPUControl(FPU_CONTROL_SINGLE);
    }
}

// IGraph's error handler (PC only, the name is ours). Out of video memory, the game saves the settings without true
// color textures for the next start, says so and quits.
// FUNCTION: GAME 0x5beb00
void __cdecl GraphErrorHandler(LS3D_RESULT result, E_SEVERITY severity, const char *message)
{
    if (result == I3DERR_OUTOFMEM)
    {
        setting.texture_true_color = false;
        SaveSettings(setting);
        igraph->Clear(0, 1.0f, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER);
        igraph->Present();
        // STRING: GAME 0x637948
        MessageBox(igraph ? (HWND)igraph->GetMainHWND() : NULL, "error: #8888\r\nVideo memory overflow...", NULL,
            MB_ICONERROR);
        igraph->Close();
        exit(0);
    }
}

// Whether the main menu has Racing ("mainmenurac", PC only, the name is ours): GM_MainMenu::OnBeforeCreate asks, and
// the answer is no
// FUNCTION: GAME 0x5bebd0
bool RacingInMainMenu()
{
    return false;
}

// The loop runs the main menu, then what the player chose, until they quit or choose another profile; a new profile
// restarts it. Each choice that plays a mission opens it, loads its collisions and runs it, and the menu's mission is
// opened again on the next pass. The cases are in the original's order, which a single jump table keeps.
// Every exit after the CD check leaves through the end, as PS2's main jumps to its own: with a return inside the loop,
// VC6 saves ebp, esi and edi at the start, where the original saves them after the CD check.
// FUNCTION: GAME 0x5bebe0
int main(HINSTANCE hInstance)
{
    SECURITY_ATTRIBUTES mutex_attributes;
    mutex_attributes.nLength = sizeof(mutex_attributes);
    mutex_attributes.lpSecurityDescriptor = NULL;
    mutex_attributes.bInheritHandle = FALSE;
    // STRING: GAME 0x637b48
    CreateMutex(&mutex_attributes, FALSE, "Mafia Launcher Super Mutex Shit");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;
    // STRING: GAME 0x637b38
    if (!TEV("Main program", ENGINE_VERSION / 10))
        return 0;
    if (!WaitForCD())
        return 0;
    if (!LoadSettings(setting))
    {
        // STRING: GAME 0x637b2c
        _spawnl(_P_NOWAIT, "setup.exe", "setup.exe", NULL);
        goto end;
    }

    SetCursor(NULL);
    bool fatal;
    // An int: the original widens the result once (and eax, 0xff). Assigned apart: the setup.exe branch's goto passes
    // the declaration.
    int ok;
    ok = InitSystem(hInstance, fatal);
    if (fatal)
    {
        CloseSystem();
        goto end;
    }
    if (!ok)
        goto end;

    act_mission->GetOptions().SetLevelOfDetail(setting.level_of_detail);
    act_mission->GetOptions().SetDrawDistance(setting.draw_distance);
    act_mission->GetOptions().SetGameEffects(setting.game_effects);
    act_mission->GetOptions().SetGameSounds(setting.game_sounds);
    act_mission->GetOptions().SetShadows(setting.shadows);
    act_mission->GetOptions().SetParticles(setting.particles);
    _is_intro_ = false;
    act_mission->GetGame()->Init();

    int choice;
    bool restart;
    do
    {
        choice = 0;
        // InitSystem opened the menu's mission for the first pass
        bool reload = false;
        while (choice != MAINMENU_QUIT && choice != MAINMENU_PROFILE_CHANGE)
        {
            // The original stores both through a zero register of their own, an inlined memset's; two assignments use
            // the function's (ebx)
            memset(NewMissionActors, 0, sizeof(NewMissionActors));
            igraph->NullTimer();
            if (reload)
            {
                if (act_mission->Open("00menu", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                act_mission->GetGame()->Init();
            }
            reload = true;
            choice = GM_Menu::ExecuteMenu(new GM_MainMenu, true, true);

            switch (choice)
            {
            case MAINMENU_LOAD_GAME:
                act_mission->Close();
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameLoad();
                GameLoopSingle();
                act_mission->Close();
                break;
            case MAINMENU_TUTORIAL:
                act_mission->Close();
                // STRING: GAME 0x637b20
                if (act_mission->Open("tutorial", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x637b04
                gifCollision.LoadCollision("missions\\tutorial\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameNewGame();
                act_mission->GetGame()->Init();
                GameLoopSingle();
                act_mission->Close();
                break;
            case MAINMENU_NEW_GAME:
                act_mission->Close();
                // STRING: GAME 0x63437c
                if (act_mission->Open("intro", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x637aec
                gifCollision.LoadCollision("missions\\intro\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                act_mission->GetGame()->Init();
                _is_intro_ = true;
                GameLoopSingle();
                _is_intro_ = false;
                act_mission->Close();
                // STRING: GAME 0x637ae4
                if (act_mission->Open("mise01", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x637ac8
                gifCollision.LoadCollision("missions\\mise01\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameNewGame();
                act_mission->GetGame()->Init();
                GameLoopSingle();
                act_mission->Close();
                break;
            case MAINMENU_FREEITALY:
                act_mission->Close();
                // STRING: GAME 0x637abc
                if (act_mission->Open("freeitaly", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x637aa0
                gifCollision.LoadCollision("missions\\freeitaly\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameNewGame();
                mafiaLoadSave.FreerideSetup();
                act_mission->GetGame()->Init();
                mafiaLoadSave.FreerideSetupAfter();
                GameLoopSingle();
                act_mission->Close();
                break;
            case MAINMENU_FREERIDE:
                act_mission->Close();
                // STRING: GAME 0x637a94
                if (act_mission->Open("freeride", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x637a78
                gifCollision.LoadCollision("missions\\freeride\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameNewGame();
                mafiaLoadSave.FreerideSetup();
                act_mission->GetGame()->Init();
                mafiaLoadSave.FreerideSetupAfter();
                GameLoopSingle();
                act_mission->Close();
                break;
            case MAINMENU_FREERIDENOC:
                act_mission->Close();
                // STRING: GAME 0x637a6c
                if (act_mission->Open("freeridenoc", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x637a4c
                gifCollision.LoadCollision("missions\\freeridenoc\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameNewGame();
                mafiaLoadSave.FreerideSetup();
                act_mission->GetGame()->Init();
                mafiaLoadSave.FreerideSetupAfter();
                GameLoopSingle();
                act_mission->Close();
                break;
            case MAINMENU_FREEKRAJINA:
                act_mission->Close();
                // STRING: GAME 0x637a40
                if (act_mission->Open("freekrajina", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x637a20
                gifCollision.LoadCollision("missions\\freekrajina\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameNewGame();
                mafiaLoadSave.FreerideSetup();
                act_mission->GetGame()->Init();
                mafiaLoadSave.FreerideSetupAfter();
                GameLoopSingle();
                act_mission->Close();
                break;
            case MAINMENU_FREEKRAJINANOC:
                act_mission->Close();
                // STRING: GAME 0x637a10
                if (act_mission->Open("freekrajinanoc", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x6379ec
                gifCollision.LoadCollision("missions\\freekrajinanoc\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameNewGame();
                mafiaLoadSave.FreerideSetup();
                act_mission->GetGame()->Init();
                mafiaLoadSave.FreerideSetupAfter();
                GameLoopSingle();
                act_mission->Close();
                break;
            case MAINMENU_EXTREME:
                act_mission->Close();
                // STRING: GAME 0x6379e4
                if (act_mission->Open("extreme", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x6379c8
                gifCollision.LoadCollision("missions\\extreme\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                mafiaLoadSave.SaveGameNewGame();
                act_mission->GetGame()->Init();
                GameLoopSingle();
                act_mission->Close();
                break;
            case MAINMENU_RACING:
                // The championship keeps the menu's mission
                CRacing = new C_racing;
                ExecuteRacingMenu();
                delete CRacing;
                CRacing = NULL;
                reload = false;
                break;
            case MAINMENU_CARCYCLOPEDIA:
                act_mission->Close();
                // STRING: GAME 0x6379bc
                if (act_mission->Open("autosalon", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                // STRING: GAME 0x6379a0
                gifCollision.LoadCollision("missions\\autosalon\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                act_mission->GetGame()->Init();
                mafiaIndicators.ParheliaSetCenter(true);
                GM_Menu::ExecuteMenu(new GM_Carcyclopedia, false, true);
                mafiaIndicators.ParheliaSetCenter(false);
                act_mission->Close();
                break;
            case MAINMENU_INTRO:
                act_mission->Close();
                if (act_mission->Open("intro", false, (uint)-1, true))
                {
                    CloseSystem();
                    goto end;
                }
                gifCollision.LoadCollision("missions\\intro\\tree.klz", true);
                act_mission->ResetMissionNumbers();
                act_mission->GetGame()->Init();
                _is_intro_ = true;
                GameLoopSingle();
                _is_intro_ = false;
                act_mission->Close();
                break;
            case MAINMENU_CREDITS:
                mafiaLoadSave.ExecuteCredits();
                reload = false;
                break;
            }
        }
        // Through a flag: tested in the loop's condition directly, the call's result gets test al, al where the
        // original compares it with the zero register (PS2 materializes the value too)
        restart = choice == MAINMENU_PROFILE_CHANGE ? mafiaLoadSave.ProfileChange() : false;
    } while (restart);

    act_mission->Close();
    setting.level_of_detail = act_mission->GetOptions().GetLevelOfDetail();
    setting.draw_distance = act_mission->GetOptions().GetDrawDistance();
    setting.game_effects = act_mission->GetOptions().game_effects;
    setting.game_sounds = act_mission->GetOptions().game_sounds;
    setting.shadows = act_mission->GetOptions().GetShadows();
    setting.particles = act_mission->GetOptions().GetParticles();
    SaveSettings(setting);
    CloseSystem();
end:
    return 0;
}

// Starts the engine and loads what the game needs throughout: the archives and their keys, the version check, IGraph,
// the sound, I3D, the mission's scene, the input, the caches' folders, the tables, the language and the logo videos.
// False after a message box if something is missing. Once it got that far, fatal is set if the profiles can't be set
// up; main reads it also after a failure, when it isn't set.
// The version check and the language are blocks of their own: the language's buffer shares the version's stack slots.
// Open: from the fatal store on, the code generator's registers are one step on in the rotation from the original's
// (edx and cl for its ecx and al), and so are those of the version check's failure, which VC6 generates last.
// FUNCTION: GAME 0x5bf5a0
static bool InitSystem(void *hinstance, bool &fatal)
{
    dtaSetDtaFirstForce();
    // Unsigned: the loops that count up compare the byte offset VC6 walks with jb
    uint i;
    for (i = 0; i < NUM_ARCHIVES; i++)
        RW_data[i] = dtaCreate(dta_names[i]);
    char text[512];
    if (!RW_data[ARCHIVE_A1] && FindGameFile("a1.dta", text))
        RW_data[ARCHIVE_A1] = dtaCreate(text);
    // Every archive but b8.dta has to be there
    for (i = NUM_ARCHIVES; i--;)
    {
        if (!RW_data[i] && i != ARCHIVE_B8)
        {
            // STRING: GAME 0x637c3c
            sprintf(text, "error: #3075\r\nFile  \"%s\"  not found...", dta_names[i]);
            MessageBox(NULL, text, "Init error", MB_ICONERROR);
            return false;
        }
    }

    if (RW_data[ARCHIVE_A8])
        RW_data[ARCHIVE_A8]->UnlockPack(ARCHIVE_KEY_A8);
    if (RW_data[ARCHIVE_B8])
        RW_data[ARCHIVE_B8]->UnlockPack(ARCHIVE_KEY_B8);
    if (RW_data[ARCHIVE_A2])
        RW_data[ARCHIVE_A2]->UnlockPack(ARCHIVE_KEY_A2);
    if (RW_data[ARCHIVE_A6])
        RW_data[ARCHIVE_A6]->UnlockPack(ARCHIVE_KEY_A6);
    if (RW_data[ARCHIVE_A0])
        RW_data[ARCHIVE_A0]->UnlockPack(ARCHIVE_KEY_A0);
    if (RW_data[ARCHIVE_A1])
        RW_data[ARCHIVE_A1]->UnlockPack(ARCHIVE_KEY_A1);
    if (RW_data[ARCHIVE_A3])
        RW_data[ARCHIVE_A3]->UnlockPack(ARCHIVE_KEY_A3);
    if (RW_data[ARCHIVE_AC])
        RW_data[ARCHIVE_AC]->UnlockPack(ARCHIVE_KEY_AC);
    if (RW_data[ARCHIVE_A4])
        RW_data[ARCHIVE_A4]->UnlockPack(ARCHIVE_KEY_A4);
    if (RW_data[ARCHIVE_AA])
        RW_data[ARCHIVE_AA]->UnlockPack(ARCHIVE_KEY_AA);
    if (RW_data[ARCHIVE_A5])
        RW_data[ARCHIVE_A5]->UnlockPack(ARCHIVE_KEY_A5);
    if (RW_data[ARCHIVE_A7])
        RW_data[ARCHIVE_A7]->UnlockPack(ARCHIVE_KEY_A7);
    if (RW_data[ARCHIVE_A9])
        RW_data[ARCHIVE_A9]->UnlockPack(ARCHIVE_KEY_A9);
    if (RW_data[ARCHIVE_AB])
        RW_data[ARCHIVE_AB]->UnlockPack(ARCHIVE_KEY_AB);

    // The data's version against the patch's, two letters each
    {
        char version[2] = {'?', '?'};
        char patch_version[2] = {'?', '?'};
        // STRING: GAME 0x637ca8
        int file = dtaOpen("tables\\version.txt", false);
        if (file != DTA_INVALID_HANDLE)
        {
            dtaRead(file, version, sizeof(version));
            dtaClose(file);
        }
        // STRING: GAME 0x637c94
        file = dtaOpen("patch\\version.txt", false);
        if (file != DTA_INVALID_HANDLE)
        {
            dtaRead(file, patch_version, sizeof(patch_version));
            dtaClose(file);
        }
        if (patch_version[0] != version[0] || patch_version[1] != version[1])
        {
            for (i = 0; i < NUM_ARCHIVES; i++)
            {
                if (RW_data[i])
                {
                    RW_data[i]->Release();
                    RW_data[i] = NULL;
                }
            }
            // STRING: GAME 0x637b78
            sprintf(text, "error: #7453\r\nMaster data:\t'%c%c'\n\rPatch data:\t'%c%c'", version[0], version[1],
                patch_version[0], patch_version[1]);
            MessageBox(NULL, text, "Init error", MB_ICONERROR);
            return false;
        }
    }

    // The window at 50, 50 and a child window the size of the screen mode to render into
    IGRAPH_INIT_DESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.adapter = setting.adapter;
    desc.hinstance = (HINSTANCE)hinstance;
    desc.error_handler = GraphErrorHandler;
    SetRect((RECT *)&desc.x, 50, 50, setting.width, setting.height);
    SetRect(&desc.child_rect, 0, 0, setting.width, setting.height);
    // IGRAPH_HWTL is set either way. VC6 evaluates the last five terms in the reverse of their order here (the original
    // evaluates the clipping's first); bpp is assigned after the flags, whose computation loads it last.
    desc.flags = (setting.multipass_rendering ? IGRAPH_MULTIPASS : 0) |
        (setting.antialiasing == D3DMULTISAMPLE_4_SAMPLES ? IGRAPH_FSAA4 : 0) |
        (setting.antialiasing == D3DMULTISAMPLE_2_SAMPLES ? IGRAPH_FSAA2 : 0) |
        (setting.vsync ? IGRAPH_VSYNC : 0) | (setting.suspend_when_inactive ? IGRAPH_SLEEP : 0) |
        (setting.triple_buffering ? IGRAPH_TRIPLE_BUFFER : 0) | (setting.fullscreen ? IGRAPH_FULLSCREEN : 0) |
        (setting.hardware_transform ? IGRAPH_HWTL : 0) | (setting.clip_always ? IGRAPH_CLIP_ALWAYS : 0) |
        IGRAPH_NO_DEBUG_KEYS | IGRAPH_CHILD_WINDOW | IGRAPH_HWTL;
    desc.bpp = setting.bit_depth;
    desc.refresh_rate = setting.refresh_rate;
    igraph = GetIGraph();
    if (!igraph)
    {
        // STRING: GAME 0x637c64
        MessageBox(NULL, "error: #4103\r\nIGraph not found...", "Init error", MB_ICONERROR);
        return false;
    }
    LS3D_RESULT result = igraph->Init(&desc);
    if (result != I3D_OK)
    {
        InitErrorMessageBox(result, 4200);
        return false;
    }
    char name[128];
    LoadResString((HINSTANCE)hinstance, IDS_APP_TITLE, name, sizeof(name) - 1);
    igraph->SetAppName(name);
    igraph->ResetRenderProps();
    igraph->Clear(0, 1.0f, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER);
    igraph->Present();
    igraph->Clear(0, 1.0f, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER);
    igraph->Present();
    igraph->Clear(0, 1.0f, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER);
    igraph->Present();
    SetWindowIcon((HINSTANCE)hinstance, (HWND)igraph->GetMainHWND());

    // A sound failure leaves the game without sound
    if (!setting.disable_sound)
    {
        uint speakers = 0;
        switch (setting.sound_type)
        {
        case SOUND_TYPE_HEADPHONES:
            speakers = ISNDINIT_HEADPHONES;
            break;
        case SOUND_TYPE_STEREO:
            speakers = ISNDINIT_STEREO;
            break;
        case SOUND_TYPE_QUAD:
            speakers = ISNDINIT_QUAD;
            break;
        case SOUND_TYPE_SURROUND:
            speakers = ISNDINIT_SURROUND;
            break;
        }
        isound = ISndGetDriver();
        // The driver doesn't test ISNDINIT_VERBOSE. VC6 evaluates the first two terms the other way round.
        result = isound->Init(igraph->GetMainHWND(), 22050, 2, 16,
            (setting.disable_eax ? ISNDINIT_NOEAX : 0) | (setting.software_mixing_only ? ISNDINIT_NOHWCHANNELS : 0) |
            speakers | ISNDINIT_VERBOSE);
        if (result < I3D_OK)
        {
            InitErrorMessageBox(result, 8810);
            isound = NULL;
        }
    }

    driver = I3DGetDriver();
    result = driver->Init(0);
    if (result < I3D_OK)
    {
        InitErrorMessageBox(result, 5630);
        return false;
    }
    driver->SetState(RS_FAST_FIND, true);
    driver->SetState(RS_LOADMIPMAP, true);
    driver->SetState(RS_FOG, true);
    driver->SetState(RS_ZBIAS_PROJECTOR, 8);
    driver->SetState(RS_ZBIAS_SHADOW, 8);
    driver->SetState(RS_USESHADOWS, true);
    driver->SetState(RS_DEBUGDRAWSHADOWS, false);
    driver->SetState(RS_DEBUGDRAWSHADOWMESH, false);
    driver->SetState(RS_DEBUGDRAWSHADOWTEXTURE, false);
    driver->SetState(RS_DEBUGDRAWSHDRECS, false);
    driver->SetState(RS_USE_OCCLUSION, true);
    driver->SetState(RS_TEXTURETRUECOLOR, setting.texture_true_color);
    driver->SetState(RS_TEXTURELOWDETAIL, setting.texture_low_detail);
    driver->SetState(RS_TEXTURECOMPRESS, setting.texture_compressed);
    driver->SetState(RS_LMTRUECOLOR, setting.lightmap_true_color);
    driver->SetState(RS_MIPMAP, D3DTEXF_LINEAR);
    igraph->SetState(DXS_ALPHAREF, 200);
    driver->SetState(RS_TEXTURELOWDETAIL, setting.texture_low_detail);
    act_mission->Init(driver);
    act_mission->GetScene()->SetCallback(cbScene, 1 << SCN_CALLBACK_POST_SCENE | 1 << SCN_CALLBACK_POST_RENDER);
    igraph->KeyboardInit(KBINIT_EXCLUSIVE);
    igraph->MouseInit(MOUSEMODE_EXCLUSIVE);
    ShowCursor(FALSE);
    InitJoy((HINSTANCE)hinstance);
    controls.Init(igraph, joy.begin(), joy.size());
    ff_manager.Reset();

    // STRING: GAME 0x637c34
    igraph->AddMapsDir("Maps", false);
    // STRING: GAME 0x637c2c
    model_cache.AddDir("Models");
    // STRING: GAME 0x637c24
    sound_cache.AddDir("Sounds");
    // STRING: GAME 0x637c1c
    anim_cache.AddDir("Anims");
    ConsolesInit();
    C_car::LoadTyres();
    C_car::LoadMaterials();
    C_car::LoadParticles();
    // STRING: GAME 0x637c0c
    LoadPatchFile("patch\\a1.bin");
    // STRING: GAME 0x637bfc
    LoadPatchFile("patch\\a2.bin");
    // STRING: GAME 0x637bec
    LoadPatchFile("patch\\a3.bin");
    // STRING: GAME 0x637bdc
    LoadPatchFile("patch\\a4.bin");
    InitAnimIndex();
    // STRING: GAME 0x637bc8
    sound_table.LoadTables("tables\\sounds.dat");

    // The language is the data's version, two letters: their swapped bytes make the multicharacter constant. The
    // uppercase test subtracts 0x20 where lowercasing adds it.
    {
        int file = dtaOpen("tables\\version.txt", false);
        if (file != DTA_INVALID_HANDLE)
        {
            char language[4] = {0, 0, 0, 0};
            if (dtaRead(file, language, 2) == 2)
            {
                if (language[0] >= 'A' && language[0] <= 'Z')
                    language[0] -= 0x20;
                if (language[1] >= 'A' && language[1] <= 'Z')
                    language[1] -= 0x20;
                language[2] = language[0];
                language[0] = language[1];
                language[1] = language[2];
                language[2] = 0;
                mafiaLoadSave.LanguageSelect(*(uint *)language);
            }
            else
                mafiaLoadSave.LanguageSelect('en');
            dtaClose(file);
        }
        else
            mafiaLoadSave.LanguageSelect('en');
    }

    // STRING: GAME 0x637bc0
    PlayLogo("logo1", 800.0f, 600.0f);
    // STRING: GAME 0x637bb8
    PlayLogo("logo3", 800.0f, 600.0f);
    // STRING: GAME 0x637bb0
    PlayLogo("logo2", 704.0f, 400.0f);
    fatal = !mafiaLoadSave.Init();
    return true;
}

// The message box of an engine error at the start: the error's text and a number, the error code's low word plus the
// caller's base. The unknown error's format has no %.
// FUNCTION: GAME 0x5bfec0
static void InitErrorMessageBox(LS3D_RESULT result, int base)
{
    char text[128];
    int code = HRESULT_CODE(result) + base;
    switch (result)
    {
    case I3DERR_NOFILE:
        // STRING: GAME 0x637f40
        sprintf(text, "error: #%i\r\nNo file...", code);
        break;
    case I3DERR_OUTOFMEM:
        // STRING: GAME 0x637f20
        sprintf(text, "error: #%i\r\nOut of memory...", code);
        break;
    case I3DERR_BADTEXTUREFORMAT:
        // STRING: GAME 0x637efc
        sprintf(text, "error: #%i\r\nBad texture format...", code);
        break;
    case I3DERR_BADTEXTURE:
        // STRING: GAME 0x637ee0
        sprintf(text, "error: #%i\r\nBad texture...", code);
        break;
    case I3DERR_GENERIC:
        // STRING: GAME 0x637ec8
        sprintf(text, "error: #%i\r\nGeneric...", code);
        break;
    case I3DERR_OBJECTNOTFOUND:
        // STRING: GAME 0x637ea8
        sprintf(text, "error: #%i\r\nObject not found...", code);
        break;
    case I3DERR_INVALIDPARAMS:
        // STRING: GAME 0x637e88
        sprintf(text, "error: #%i\r\nInvalid param...", code);
        break;
    case I3DERR_NOTLOADED:
        // STRING: GAME 0x637e6c
        sprintf(text, "error: #%i\r\nNot loaded...", code);
        break;
    case I3DERR_NOTINITIALIZED:
        // STRING: GAME 0x637e4c
        sprintf(text, "error: #%i\r\nNot initialized...", code);
        break;
    case I3DERR_FILECORRUPTED:
        // STRING: GAME 0x637e2c
        sprintf(text, "error: #%i\r\nFile corupted...", code);
        break;
    case I3DERR_NOFILE1:
        // STRING: GAME 0x637e10
        sprintf(text, "error: #%i\r\nNo file 1...", code);
        break;
    case I3DERR_CYCLICLINK:
        // STRING: GAME 0x637df4
        sprintf(text, "error: #%i\r\nCyclic link...", code);
        break;
    case I3DERR_CANCELED:
        // STRING: GAME 0x637ddc
        sprintf(text, "error: #%i\r\nCanceled...", code);
        break;
    case I3DERR_UNSUPPORTED:
        // STRING: GAME 0x637dc0
        sprintf(text, "error: #%i\r\nUnsupported...", code);
        break;
    case I3DERR_NO3DHARDWARE:
        // STRING: GAME 0x637da0
        sprintf(text, "error: #%i\r\nNo 3D hardware...", code);
        break;
    case I3DERR_BUFFERLOST:
        // STRING: GAME 0x637d84
        sprintf(text, "error: #%i\r\nBuffer lost...", code);
        break;
    case I3DERR_USERBREAK:
        // STRING: GAME 0x637d68
        sprintf(text, "error: #%i\r\nUser break...", code);
        break;
    case I3DERR_FILESYSTEM:
        // STRING: GAME 0x637d44
        sprintf(text, "error: #%i\r\nFile system error...", code);
        break;
    case I3DERR_BADVERSION:
        // STRING: GAME 0x637d24
        sprintf(text, "error: #%i\r\nBad file version...", code);
        break;
    case I3DERR_BADTIMESTAMP:
        // STRING: GAME 0x637d04
        sprintf(text, "error: #%i\r\nBad file time...", code);
        break;
    case I3DERR_LIMITEXCEEDED:
        // STRING: GAME 0x637ce8
        sprintf(text, "error: #%i\r\nOut of limit...", code);
        break;
    default:
        // STRING: GAME 0x637cbc
        sprintf(text, "error: 0x08X\r\nUnknown graph init error...", result);
        break;
    }
    // STRING: GAME 0x637c88
    MessageBox(NULL, text, "Init error", MB_ICONERROR);
}

// Closes what InitSystem started, as PS2's: the profiles and the game's tables, the caches, the tracks, the engine's
// drivers, the joysticks and the archives. The caches' Clear and the tracks' clear are inlined, and the inline budget
// gives the original's mix: the first two caches copy inline and destroy out of line, the animation cache copies out of
// line too, and the tracks are destroyed inline, each through its scalar deleting destructor with 0.
// Open: the original restores ebx, which only the clears use, between the driver's load and its test; ours after the
// test (100%*).
// FUNCTION: GAME 0x5c0080
void CloseSystem()
{
    mafiaLoadSave.Close();
    DoneAnimIndex();
    C_Vehicle::CloseTyres();
    C_Vehicle::CloseVehicleMaterials();
    C_Vehicle::CloseParticles();
    ConsolesDone();
    act_mission->UnInit();
    model_cache.Clear();
    sound_cache.Clear();
    anim_cache.Clear();
    C_animations_machine_de_luxe::ClearTracks();
    UnloadPatchFiles();
    if (driver)
    {
        driver->Close();
        driver = NULL;
    }
    ff_manager.Close();
    CloseJoy();
    if (isound)
    {
        isound->Close();
        isound = NULL;
    }
    if (igraph)
    {
        igraph->Close();
        igraph = NULL;
    }
    // Unsigned, as InitSystem's
    for (uint i = 0; i < NUM_ARCHIVES; i++)
    {
        if (RW_data[i])
        {
            RW_data[i]->Release();
            RW_data[i] = NULL;
        }
    }
    sound_table.FreeTables();
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x5bcf00
// $E72

// SYNTHETIC: GAME 0x5bcf10
// $E71

// SYNTHETIC: GAME 0x5bcf40
// $E77

// SYNTHETIC: GAME 0x5bcf50
// $E76

// SYNTHETIC: GAME 0x00460a60
// $E82

// SYNTHETIC: GAME 0x5bd100
// $E82

// SYNTHETIC: GAME 0x5bd110
// $E81

// SYNTHETIC: GAME 0x5bd2b0
// $E87

// SYNTHETIC: GAME 0x00460a50
// $E86

// SYNTHETIC: GAME 0x00486540
// $E86

// SYNTHETIC: GAME 0x004aa630
// $E86

// SYNTHETIC: GAME 0x5bd2c0
// $E86

// SYNTHETIC: GAME 0x5bd460
// $E92

// SYNTHETIC: GAME 0x5bd470
// $E91

// SYNTHETIC: GAME 0x5bd4b0
// $E97

// SYNTHETIC: GAME 0x004aa730
// $E96

// SYNTHETIC: GAME 0x5bd4c0
// $E96

// SYNTHETIC: GAME 0x5bd520
// $E102

// SYNTHETIC: GAME 0x5bd530
// $E101

// SYNTHETIC: GAME 0x005a0760
// $E106

// SYNTHETIC: GAME 0x5bd540
// $E106

// SYNTHETIC: GAME 0x5bd550
// $E105

// SYNTHETIC: GAME 0x5bd560
// $E109

// SYNTHETIC: GAME 0x005a07b0
// $E108

// SYNTHETIC: GAME 0x5bd570
// $E108

// SYNTHETIC: GAME 0x5bd5a0
// $E113

// SYNTHETIC: GAME 0x5bd5b0
// $E112

// SYNTHETIC: GAME 0x5c2580
// $E125

// SYNTHETIC: GAME 0x5c25a0
// $E124
