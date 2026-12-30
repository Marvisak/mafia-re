// The mission (PS2 Mission.cpp), the file at 0x53efb0-0x54913c (docs/game-files.md), written whole, in PS2's order
// (PS2's InterCity, Garage and Freeride functions have no PC counterpart). Five functions nothing written calls yet are
// kept with /INCLUDE (game/CMakeLists.txt): AddTimeTransparentObject, FrmActBuff_StoreModel, FrmActBuff_GetModel,
// FrmActBuff_StoreActorSound and FrmActBuff_GetActorSound.
// Open: OpenBin (see its comment), the time shift's Add (0x545280) and the order of the inline copies after OpenBin.
// The copy of C_str's buffer's operator new that OpenBin calls (0x5454c0) adds its two parameters, the buffer's size 9
// (packed, common/C_str.h) and the length.

// Keep enough of VC6's inline budget for the nested object reads in OpenBin.
#define GAME_CHUNK_READ_HEADER

// The engine's headers first (behind windows.h whole): under /YX two more of their copies then come in the
// original's order among the file's.
#include <windows.h>
// Limit recursive inlining to the engine includes. This inlines more of the vector
// cleanup in ~C_game while keeping the map's recursive _Erase out of line.
#pragma inline_recursion(on)
#include "I3D/I3D.h"
#pragma inline_recursion(off)
#include "mission/Mission.h"
#include "I3D_cache.h"
// Including the chunk methods before game.h keeps both car-vector cleanups inline in ~C_game.
#include "C_chunk.h"
#include "mission/game.h"
#include "mission/tshift.h"
#include "ai/pathweb.h"
#include "ai/road_web.h"
#include "mission/C_effects.h"
#include "mission/C_program.h"
#include "mission/C_recorder.h"
#include "mission/m_cache.h"
#include "actors/C_actor.h"
#include "actors/C_actor_shot.h"
#include "actors/C_bottle.h"
#include "actors/C_box_new.h"
#include "actors/C_bridge.h"
#include "actors/c_clock.h"
#include "actors/C_detector.h"
#include "actors/C_dog.h"
#include "actors/C_door.h"
#include "actors/C_dyn_object.h"
#include "actors/C_irenka.h"
#include "actors/C_player.h"
#include "actors/C_public_physics.h"
#include "actors/C_pumper.h"
#include "actors/C_scatter.h"
#include "vehicles/C_Vehicle.h"
#include "vehicles/C_airplane.h"
#include "vehicles/C_car_ex.h"
#include "vehicles/C_rail_generator.h"
#include "vehicles/C_railway.h"
#include "vehicles/C_trf_c.h"
#include "vehicles/C_turnout.h"
#include "vehicles/C_wagon.h"
#include "ai/C_person_traffic.h"
#include "ai/jp_ai_entity.h"
#include "camera/c_racecam.h"
#include "ui/g_loadsave.h"
#include "ui/g_m_func.h"
#include "ui/g_indicators.h"
#include "ui/Load_progress.h"
#include "C_fstr.h"
#include "Winstuff.h"

#include <string.h>
#include <map>

#include "I3D/I3D.h"
#include "ISound/ISound.h"

// Which part of the loading bar ShowProgress fills (PS2 name, the same values in PS2's Open): Open clears it, sets it
// when it finds a cache.bin, which the bar's last four fifths wait for, and again after OpenBin (the names are ours)
#define PROGRESS_WHOLE 0
#define PROGRESS_FIRST_FIFTH 1
#define PROGRESS_LAST_FOUR_FIFTHS 2

// GLOBAL: GAME 0x646db0
int _can_show_progress_;

// The order of OpenBin's map of the frames by name (PC only): the names' strcmp
// FUNCTION: GAME 0x53efb0
bool operator<(const C_str &s1, const C_str &s2)
{
    return strcmp(s1, s2) < 0;
}

// The stores come in the members' order, the vectors' among them: an initializer list
// FUNCTION: GAME 0x53f010
C_mission::C_mission() :
    unknown_0(0),
    unknown_4(0),
    opened(false),
    scene(NULL),
    tshift(NULL),
    mission_name(NULL)
{
}

// FUNCTION: GAME 0x53f110
C_mission::~C_mission()
{
    UnInit();
}

// PS2's also creates the game's members inline (its C_game constructor is inlined), and clears a flag (0xd4c) the PC's
// mission doesn't have
// FUNCTION: GAME 0x53f230
void C_mission::Init(I3D_driver *driver)
{
    if (scene)
        return;
    scene = (I3D_scene *)driver->CreateFrame(FRAME_SCENE);
    if (!tshift)
        tshift = new C_tshift;
    if (!web_path)
        web_path = new C_web_path(50);
    if (!roads)
        roads = new C_roads;
    if (!effects)
        effects = new C_effects;
    t_transparent.clear();
    if (!game)
    {
        game = new C_game;
        game->SetMission(this);
    }
}

// The caches' Clear inlined, as in CloseSystem. PS2's also deletes the arrays at its 0x60.
// FUNCTION: GAME 0x53f3b0
void C_mission::UnInit()
{
    sound_cache.Clear();
    model_cache.Clear();
    anim_cache.Clear();
    Close();
    if (tshift)
    {
        delete tshift;
        tshift = NULL;
    }
    if (web_path)
    {
        delete web_path;
        web_path = NULL;
    }
    if (roads)
    {
        delete roads;
        roads = NULL;
    }
    if (effects)
    {
        delete effects;
        effects = NULL;
    }
    if (game)
    {
        delete game;
        game = NULL;
    }
    if (scene)
    {
        Close();
        scene->Release();
        scene = NULL;
    }
    if (mission_name)
    {
        delete[] mission_name;
        mission_name = NULL;
    }
}

// Unless it is there already, searched from the last one, and only a model with an animation set (PS2's the same)
// FUNCTION: GAME 0x53f520
void C_mission::AddAnimModel(I3D_model *model, bool game_model)
{
    for (int i = anim_models.size(); i--;)
    {
        if (anim_models[i].model == model)
            return;
    }
    if (!model->GetAnimationSet(0))
        return;
    S_anim_model am;
    am.model = model;
    am.game_model = game_model;
    anim_models.push_back(am);
}

// Searched from the last one, as PS2's
// FUNCTION: GAME 0x53f710
void C_mission::DelAnimModel(I3D_model *model)
{
    for (int i = anim_models.size(); i--;)
    {
        if (anim_models[i].model == model)
        {
            anim_models.erase(&anim_models[i]);
            return;
        }
    }
}

// The flagged models leave the list, the last one taking each one's place, as PS2's
// FUNCTION: GAME 0x53f770
void C_mission::ClearGameAnimModels()
{
    for (uint i = 0; i < anim_models.size();)
    {
        if (anim_models[i].game_model)
        {
            anim_models[i] = anim_models.back();
            anim_models.pop_back();
        }
        else
            i++;
    }
}

// An actor of the class for its type, NULL for a type without one; OpenBin initializes it with its frame. PS2's in the
// same order, without the three PC only classes (C_dyn_object, C_seagull and C_scatter), and with its local: the NULL
// is loaded before the switch, which the other types return, and VC6 copies the return into each case. The
// constructors are other files', so each new has an unwind state of its own, in the cases' order.
// FUNCTION: GAME 0x53f7d0
C_actor *C_mission::CreateActor(int type)
{
    C_actor *actor = NULL;
    switch (type)
    {
    case ACTOR_DETECTOR:
        actor = new C_detector;
        break;
    case ACTOR_PLAYER:
        actor = new C_player;
        break;
    case ACTOR_CAR:
        actor = new C_car;
        break;
    case ACTOR_CAR_EX:
        actor = new C_car_ex;
        break;
    case ACTOR_BOTTLE:
        actor = new C_bottle;
        break;
    case ACTOR_RAILWAY:
        actor = new C_railway;
        break;
    case ACTOR_DYN_OBJECT:
        actor = new C_dyn_object;
        break;
    case ACTOR_DOOR:
        actor = new C_door;
        break;
    case ACTOR_TRAFFIC_CAR:
        actor = new C_traffic_car;
        break;
    case ACTOR_ACTOR:
        actor = new C_actor;
        break;
    case ACTOR_AIRPLANE:
        actor = new C_airplane;
        break;
    case ACTOR_TRAFFIC_GENERATOR:
        actor = new C_traffic_generator;
        break;
    case ACTOR_BRIDGE:
        actor = new C_bridge;
        break;
    case ACTOR_DOG:
        actor = new C_dog;
        break;
    case ACTOR_SEAGULL:
        actor = new C_seagull;
        break;
    case ACTOR_TURNOUT:
        actor = new C_turnout;
        break;
    case ACTOR_PUMPER:
        actor = new C_pumper;
        break;
    case ACTOR_ENTITY:
        actor = new C_entity;
        break;
    case ACTOR_RACECAM:
        actor = new C_racecam;
        break;
    case ACTOR_SCATTER:
        actor = new C_scatter;
        break;
    case ACTOR_WAGON:
        actor = new C_wagon;
        break;
    case ACTOR_IRENKA:
        actor = new C_irenka;
        break;
    case ACTOR_PUBLIC_PHYSICS:
        actor = new C_public_physics;
        break;
    case ACTOR_ACTOR_SHOT:
        actor = new C_actor_shot;
        break;
    case ACTOR_CLOCK:
        actor = new C_clock;
        break;
    case ACTOR_BOX_NEW:
        actor = new C_box_new;
        break;
    case ACTOR_RAIL_GENERATOR:
        actor = new C_rail_generator;
        break;
    }
    return actor;
}

// Each list searched from its last actor, as AddActorToGlobal does, and PS2's second search through a flag
// FUNCTION: GAME 0x53fea0
void C_mission::AddActor(C_actor *actor, bool not_me)
{
    for (int i = actors.size(); i--;)
    {
        if (actor == actors[i])
            return;
    }
    actors.push_back(actor);
    if (not_me)
    {
        bool add = true;
        for (int i = not_me_actors.size(); i--;)
        {
            if (actor == not_me_actors[i])
            {
                add = false;
                break;
            }
        }
        if (add)
            not_me_actors.push_back(actor);
    }
}

// Each list searched from its last actor, as PS2's
// FUNCTION: GAME 0x540080
bool C_mission::UnloadActor(C_actor *actor)
{
    bool found = false;
    int i;
    for (i = actors.size(); i--;)
    {
        if (actor == actors[i])
        {
            found = true;
            actors.erase(&actors[i]);
            break;
        }
    }
    for (i = not_me_actors.size(); i--;)
    {
        if (actor == not_me_actors[i])
        {
            not_me_actors.erase(&not_me_actors[i]);
            break;
        }
    }
    return found;
}

// Each list searched from its last actor, the frame made to forget the actor as DelActors' do (PS2's the same)
// FUNCTION: GAME 0x540130
bool C_mission::DelActor(C_actor *actor)
{
    for (int i = actors.size(); i--;)
    {
        if (actor == actors[i])
        {
            for (int j = not_me_actors.size(); j--;)
            {
                if (actor == not_me_actors[j])
                {
                    not_me_actors.erase(&not_me_actors[j]);
                    break;
                }
            }
            I3D_frame *frm = actor->GetFrame();
            if (frm)
            {
                C_actor **p = GetFrameActor(frm);
                if (p && *p)
                {
                    *p = NULL;
                    SetFrameActor(frm, p);
                }
            }
            actors[i]->Release();
            actors.erase(&actors[i]);
            return true;
        }
    }
    return false;
}

// From the last actor, as PS2's: each one's frame forgets it first, through a pointer to NULL, which SetFrameActor frees
// FUNCTION: GAME 0x540240
void C_mission::DelActors()
{
    for (int i = actors.size(); i--;)
    {
        I3D_frame *frm = actors[i]->GetFrame();
        if (frm)
        {
            C_actor **p = GetFrameActor(frm);
            if (p && *p)
            {
                *p = NULL;
                SetFrameActor(frm, p);
            }
        }
        actors[i]->Release();
    }
    actors.clear();
    not_me_actors.clear();
}

// The actors of not_me_actors leave the mission as DelActors' do, each looked for from the last actor, as PS2's
// FUNCTION: GAME 0x540300
void C_mission::DelNotMeActors()
{
    for (int i = not_me_actors.size(); i--;)
    {
        for (int j = actors.size(); j--;)
        {
            if (actors[j] == not_me_actors[i])
            {
                I3D_frame *frm = actors[j]->GetFrame();
                if (frm)
                {
                    C_actor **p = GetFrameActor(frm);
                    if (p && *p)
                    {
                        *p = NULL;
                        SetFrameActor(frm, p);
                    }
                }
                actors[j]->Release();
                actors.erase(&actors[j]);
                break;
            }
        }
    }
    not_me_actors.clear();
}

// Each list searched from its last actor
// FUNCTION: GAME 0x540420
bool C_mission::IsOwnActor(C_actor *actor)
{
    for (int i = actors.size(); i--;)
    {
        if (actors[i] == actor)
        {
            bool not_me = false;
            for (int j = not_me_actors.size(); j--;)
            {
                if (actor == not_me_actors[j])
                {
                    not_me = true;
                    break;
                }
            }
            return !not_me;
        }
    }
    return false;
}

// From the last actor, as PS2's
// FUNCTION: GAME 0x540490
C_actor *C_mission::FindActorByName(const char *name)
{
    if (!name)
        return NULL;
    for (int i = actors.size(); i--;)
    {
        if (!strcmp(name, actors[i]->GetFrame()->GetName()))
            return actors[i];
    }
    return NULL;
}

// From the last script, as PS2's
// FUNCTION: GAME 0x540520
void C_mission::GlobalProgramGameInit()
{
    for (int i = programs.size(); i--;)
        programs[i]->Init();
}

// FUNCTION: GAME 0x540550
void C_mission::GlobalProgramGameDone()
{
    for (int i = programs.size(); i--;)
        programs[i]->Done();
}

// The game's scripts first: the mission's of that name runs only where the game has none (PS2's the same)
// FUNCTION: GAME 0x540580
void C_mission::GlobalProgramRun(const char *name)
{
    if (game->GlobalProgramRun(name))
        return;
    for (int i = programs.size(); i--;)
    {
        if (!_strcmpi(programs[i]->GetName(), name))
        {
            programs[i]->CallSubroutine();
            return;
        }
    }
}

// PS2's in another order (its caches after the scripts and the scene, its anim cache only down to a count of its own),
// with PS2's own (its screen cleared, its second block cache, its frames' reference buffer, two arrays deleted) and
// without the cutscene's Close. The scripts are deleted through their virtual destructor, which tests the pointer itself.
// FUNCTION: GAME 0x5405e0
void C_mission::Close()
{
    if (!opened)
        return;
    if (game)
    {
        game->Done();
        game->DoneIntern();
    }
    FrmActBuff_ClearAll();
    cutscene.Close();
    if (tshift)
        tshift->GetElems().clear();
    if (web_path)
        web_path->ClearNode();
    if (roads)
        roads->Clear();
    DelActors();
    anim_models.clear();
    base_cache.Close();
    sound_cache.Clear();
    model_cache.Clear();
    anim_cache.Clear();
    int i;
    for (i = programs.size(); i--;)
        delete programs[i];
    programs.clear();
    for (i = t_transparent.size(); i--;)
    {
        if (t_transparent[i].object)
            t_transparent[i].object->Release();
    }
    t_transparent.clear();
    scene->Close();
    opened = false;
}

// PS2's without the volume (PC only) and with a loop over its actors of its own. The objects that fade out are taken
// from the list by moving the last one into their place: VC6's pop_back is an erase of the last element, whose end
// pointer it folds (an erase written out loads it twice).
// FUNCTION: GAME 0x5407e0
void C_mission::Tick(int time)
{
    if (restore_volume && skip_frames < 1)
    {
        restore_volume = false;
        if (isound)
            isound->SetVolume(mafiaLoadSave.GetSettings().sound_volume);
    }
    if (tshift)
        tshift->Tick(time);
    if (scene)
        scene->Tick(time);
    driver->Tick(time);
    for (int i = anim_models.size(); i--;)
        anim_models[i].model->Tick(time);
    if (game && game->IsInitialized())
        game->Tick(time);
    for (uint j = 0; j < t_transparent.size();)
    {
        t_transparent[j].time += time;
        if (t_transparent[j].time >= t_transparent[j].fade_time)
        {
            t_transparent[j].object->SetTransparency(1.0f);
            t_transparent[j].object->Release();
            t_transparent[j] = t_transparent.back();
            t_transparent.pop_back();
        }
        else
        {
            t_transparent[j].object->SetTransparency((float)t_transparent[j].time / t_transparent[j].fade_time);
            j++;
        }
    }
}

// The loading bar at the file's position: the whole bar, or its first fifth while a cache.bin is to be loaded after the
// file (PS2 name and code)
// FUNCTION: GAME 0x540950
void ShowProgress(C_chunk *chunk)
{
    float progress;
    int pos = chunk->GetPos();
    int size = chunk->GetFileSize();
    if (size)
        progress = (float)pos / size;
    else
        progress = 1.0f;
    switch (_can_show_progress_)
    {
    case PROGRESS_FIRST_FIFTH:
        progress *= .2f;
        break;
    case PROGRESS_LAST_FOUR_FIFTHS:
        progress = progress * .8f + .2f;
        break;
    }
    // Through the float's address, as the original reads it from memory (I3DFloatAsInt's copy goes by the FPU stack)
    cbLoadScene(CBM_MISSION_PROGRESS, *(uint *)&progress, LOAD_PROGRESS_STEP, NULL);
}

static void __stdcall __SceneErrFnc(LS3D_CALLBACK_MESSAGE msg, uint prm1, uint prm2, void *context);
static void cbSectorBitFill(I3D_frame *frm);

// PS2's also copies the name into a buffer of its own first (with a prefix under a flag), opens its scripts' file
// (OpenFQLFile), shows the loading screen itself (InitProgressScreen, whose code the PC's load callback has at the
// load's start), reads the actors of a fourth file and the map after cache.bin's test; the PC's mutes the sound around
// OpenBin. The chunk files are closed through the chunk's inline Close. The name's copy written out (PS2 copies its two
// names with this code) and the inline calls of SetScene and ROpen give the original's budget for the chunk's
// destructors: the one at the early return calls Close and the stack's destructor out of line (the last ROpen is the
// inline call still to come there), the one at the end inlines both but Descend. The scene in a local of its own gives
// the scratch registers' rotation from there on.
// Open: the inlined strcpy addresses [ecx + edx] where ours has [edx + ecx]; no spelling of the copy moved it.
// FUNCTION: GAME 0x5409d0
int C_mission::Open(const char *name, bool log, uint flags, bool progress)
{
    game->ResetIntern();
    last_actor_number = 0;
    Close();
    skip_frames = 0;
    C_actor::global_refs = 0;
    if (!WaitForCD())
        return MISSION_OPEN_NO_CD;
    C_Vehicle::SetScene(scene);
    if (mission_name)
    {
        delete[] mission_name;
        mission_name = NULL;
    }
    mission_name = new char[strlen(name) + 1];
    strcpy(mission_name, name);
    if (progress && !mafiaLoadSave.GetProgress())
        mafiaLoadSave.SetProgress(new GM_LoadProgress(0, .7f, NULL));
    // STRING: GAME 0x6361f4
    scene->Open(C_fstr("missions\\%s\\scene.i3d", name), (log ? I3DLOAD_LOG : 0) | I3DLOAD_PROGRESS | I3DLOAD_ERRORS,
        __SceneErrFnc, NULL);
    scene->WeatherSystemReset();
    scene->SetWeatherSystemParam(WS_PARAM_ON, 0);
    I3D_scene *act_scene = act_mission->scene;
    cbSectorBitFill(act_scene->GetPrimarySector());
    C_chunk chunk;
    // STRING: GAME 0x6361dc
    if (chunk.ROpen(C_fstr("missions\\%s\\check.bin", name)))
    {
        web_path->LoadNodes(&chunk);
        chunk.Close();
    }
    // STRING: GAME 0x6361c4
    if (chunk.ROpen(C_fstr("missions\\%s\\road.bin", name)))
    {
        roads->LoadData(&chunk);
        chunk.Close();
    }
    // STRING: GAME 0x6361a0
    C_fstr dir("missions\\%s", name);
    _can_show_progress_ = PROGRESS_WHOLE;
    // STRING: GAME 0x6361ac
    if (chunk.ROpen(C_fstr("missions\\%s\\cache.bin", name)))
    {
        chunk.Close();
        _can_show_progress_ = PROGRESS_FIRST_FIFTH;
    }
    if (isound)
    {
        isound->SetVolume(0.0f);
        act_mission->scene->Render();
    }
    restore_volume = true;
    int ret = OpenBin(dir, flags);
    if (isound)
        isound->SetVolume(mafiaLoadSave.settings.sound_volume);
    if (_can_show_progress_ == PROGRESS_FIRST_FIFTH)
        _can_show_progress_ = PROGRESS_LAST_FOUR_FIFTHS;
    if (ret)
        return MISSION_OPEN_FAILED;
    opened = true;
    if (chunk.ROpen(C_fstr("missions\\%s\\cache.bin", name)))
    {
        base_cache.Open(&chunk, scene);
        chunk.Close();
    }
    cbLoadScene(CBM_MISSION_PROGRESS, I3DFloatAsInt(1.0f), LOAD_PROGRESS_END, NULL);
    return MISSION_OPEN_OK;
}

// What the scene's loader reports goes to the loading screen, but for its errors and log (PS2 name; PS2's tests CBM_LOG
// first). Defined before Open in PS2's order; VC6 puts a static function after its first caller either way.
// FUNCTION: GAME 0x540fd0
static void __stdcall __SceneErrFnc(LS3D_CALLBACK_MESSAGE msg, uint prm1, uint prm2, void *context)
{
    if (msg != CBM_ERROR && msg != CBM_LOG)
        cbLoadScene(msg, prm1, prm2, context);
}

// Sets every group bit of the sectors in the hierarchy (PS2 C_mission::S_hlp::cbSectorBitFill, the static function of a
// struct of Open's; PS2's Open has its first two levels inlined)
// FUNCTION: GAME 0x540ff0
static void cbSectorBitFill(I3D_frame *frm)
{
    if (frm->GetType() == FRAME_SECTOR)
        ((I3D_sector *)frm)->SetGroupBits((uint)-1);
    for (int i = frm->NumChildren(); i--;)
        cbSectorBitFill(frm->GetChild(i));
}

// The chunks of a mission's scene2.bin (the names are ours)
#define CT_SCENE 0x4c53                 // the file's
#define CT_VERSION 0x1                  // its version, the major and the minor number
#define CT_CAMERA_FOV 0x3010
#define CT_CAMERA_RANGE 0x3011          // the far range, which the options keep
#define CT_CAMERA_ORTHOGONAL 0x3012
#define CT_CAMERA_ORTHO_SCALE 0x3013
#define CT_BG_COLOR 0x3200              // read and ignored: the background stays black (PS2 the same)
#define CT_BACKDROP_RANGE 0x3211
#define CT_OBJECTS 0x4000
#define CT_TSHIFTS 0xae02
#define CT_ACTORS 0xae20
#define CT_WEB 0xae40
#define CT_ROADS 0xae41
#define CT_SCRIPTS 0xae50
#define CT_WEATHER_PARAMS 0xaef0
#define CT_WEATHER_DUMMIES 0xaef1
#define CT_MISSION_DATA 0xafff          // the mission's first two dwords

// In CT_OBJECTS: an object, a frame of the scene, which the chunk creates or changes
#define CT_OBJECT 0x4010
#define CT_NAME 0x10                    // the frame's, and a light's sound's or parent's name
#define CT_POS 0x20
#define CT_ROT 0x22
#define CT_WORLD_POS 0x2c               // the position where the parent isn't found
#define CT_SCALE 0x2d
#define CT_MODEL 0x2012                 // a model's file
#define CT_FRAME_TYPE 0x4011            // a frame to create, I3D_FRAME_TYPE
#define CT_VISUAL_TYPE 0x4012           // the visual's type, for FRAME_VISUAL
#define CT_PARENT 0x4020                // a chunk with the parent's name
#define CT_HIDDEN 0x4033                // switched off (but a sound)
#define CT_LIGHT 0x4040
#define CT_DUMMY_BBOX 0x4050
#define CT_SOUND 0x4060
#define CT_OCCLUDER 0x4083              // the occluder's vertices and faces
#define CT_CHANGE_VISUAL_TYPE 0x4090    // a visual of another type takes the frame's place
#define CT_LIGHTMAP 0x40a0              // the lightmap's data, from version 3
#define CT_UNKNOWN_B100 0xb100
#define CT_LENSFLARE 0xb110             // the lens flare's parameters, from version 5
#define CT_AREA 0xb151                  // the area's vertices and faces
#define CT_SECTOR_SOUND_DATA 0xb400     // the sector's sound data, I3D_SECTOR_SOUND_DATA_INDEX
#define CT_SECTOR_SOUND_DATA2 0xb401

// In CT_LIGHT
#define CT_LIGHT_TYPE 0x4041
#define CT_LIGHT_POWER 0x4042
#define CT_LIGHT_COLOR 0x26
#define CT_LIGHT_CONE 0x4043
#define CT_LIGHT_RANGE 0x4044
#define CT_LIGHT_MODE 0x4045
#define CT_LIGHT_SECTOR 0x4046          // a sector it lights

// In CT_SOUND (CT_NAME is its file)
#define CT_SOUND_TYPE 0x4061
#define CT_SOUND_VOLUME 0x4062
#define CT_SOUND_OUTVOL 0x4063
#define CT_SOUND_CONE 0x4064
#define CT_SOUND_RANGE 0x4065           // the near and far range and the middle one
#define CT_SOUND_LOOP 0x4066
#define CT_SOUND_UNKNOWN_4067 0x4067
#define CT_SOUND_RANGE_VOL 0x4068       // and the middle range's volume
#define CT_SOUND_SECTOR 0xb200          // a sector it sounds in
#define CT_SOUND_AREA 0xb201            // an area it sounds in
#define CT_SOUND_FREQUENCY 0xb800

// In CT_LENSFLARE
#define CT_LENSFLARE_SIZE 0xb112
#define CT_LENSFLARE_INTENSITY 0xb113
#define CT_LENSFLARE_TEST_INTERVAL 0xb114
#define CT_LENSFLARE_FADE_IN 0xb115
#define CT_LENSFLARE_FADE_OUT 0xb116
#define CT_LENSFLARE_RANGE 0xb117

// In CT_TSHIFTS
#define CT_TSHIFT 0xae03

// In CT_ACTORS: an actor and its frame
#define CT_ACTOR 0xae21
#define CT_ACTOR_TYPE 0xae22
#define CT_ACTOR_FRAME 0xae23
#define CT_ACTOR_DATA 0xae24            // what the actor's LoadData reads

// In CT_SCRIPTS
#define CT_SCRIPT 0xae51

// What an object's chunks set, which its end applies (the names are ours)
#define OBJF_POS 0x1
#define OBJF_ROT 0x2
#define OBJF_SCALE 0x4
#define OBJF_PARENT 0x10                // the parent is found: linked to it
#define OBJF_LIGHT 0x20
#define OBJF_SOUND 0x40
#define OBJF_OCCLUDER 0x200
#define OBJF_VISUAL 0x400               // the visual changed: another type, its lightmap or its lens flare
#define OBJF_HIDDEN 0x10000
#define OBJF_CREATED 0x20000            // added to the scene: the scene finds its sector
#define OBJF_AREA 0x100000
#define OBJF_SECTOR 0x200000

// A light or a sound whose sector or area comes later in the file, by name (PS2 name, the members' names are ours)
struct S_sound_light_sector
{
    I3D_frame *frm;
    char *name;                         // deleted with the entry
};

// The scene's frames by name (PC only): what the chunks find their frames in
typedef std::map<C_str, I3D_frame *> t_frame_map;

static I3DENUMRET __stdcall cbFrameMap(I3D_frame *frm, uint context);

// The chunk's data, which it then leaves (PS2 names: PS2 has them out of line, the quaternion's components in another
// order). PS2's ReadBBoxOld isn't the PC's: the original reads the dummy's box with Read and Descend written out
static inline S_vector ReadVector3(C_chunk &chunk)
{
    S_vector v;
    chunk.Read(&v, sizeof(v));
    chunk.Descend();
    return v;
}

static inline S_quat ReadQuatOld(C_chunk &chunk)
{
    S_quat q;
    chunk.Read(&q, sizeof(q));
    chunk.Descend();
    return q;
}

// The scene2.bin of a mission's folder: the scene's camera, then its chunks, the objects in the order of the file, a
// frame's chunks setting it up or creating it, and finally the lights and sounds whose sector or area came later.
// PS2's has the frames found by FindFrame and more chunks (the inter-city missions' among them); the PC's finds them in
// a map of its own, which the models' frames are added to.
// The cases are in PS2's order, which its compare chains give (reversed): VC6 lays the case bodies out by value but
// spends the inline budget in source order, and in that order the original's budget runs out at the model's chunk. From
// the dummy's box on it calls every inline function out of line (GetType, GetParent, the box's constructor and setter,
// GetHandle, GetTShift, ...), which shows the calls the source makes there; where a member is read or written
// directly, no call can have been. The chunk methods' accessors (C_chunk.h) give the budget the rest of the function
// spends. A single value is read through the chunk's ReadDword and ReadFloat, whose nested Read and Descend the budget
// leaves out of line (PS2's the same), the light's mode too.
// ReadHeader lets VC6 inline the five scene header reads without charging the usual cost. That leaves room for
// the frame name's Release, the light cone and range size checks and all three accesses to the model name.
// Open: register choices, stack slots and the sharing of chunk cleanup paths.
// FUNCTION: GAME 0x541030
int C_mission::OpenBin(const char *dir, uint flags)
{
    C_str name;
    C_chunk chunk;
    short version = 0, version_minor = 0;
    std::vector<S_sound_light_sector> sectors;
    std::vector<S_sound_light_sector> areas;
    // STRING: GAME 0x636220
    if (!chunk.ROpen(C_fstr("%s\\scene2.bin", dir)))
        return OPENBIN_NOFILE;
    t_frame_map frames;
    scene->EnumFrames(cbFrameMap, (uint)&frames, ENUMF_ALL | ENUMF_BACKDROP, NULL);
    frames[scene->primary_sector->GetName()] = scene->primary_sector;
    frames[scene->backdrop_sector->GetName()] = scene->backdrop_sector;
    frames[scene->omni_sector->GetName()] = scene->omni_sector;
    I3D_camera *cam = scene->GetActiveCamera();
    if (!cam)
    {
        cam = (I3D_camera *)driver->CreateFrame(FRAME_CAMERA);
        // STRING: GAME 0x636214
        cam->SetName("GameCamera");
        scene->SetActiveCamera(cam);
        cam->SetDir(S_vector(-1.0f, -.1f, -1.0f), 0.0f);
        cam->SetPos(S_vector(10.0f, 5.0f, 10.0f));
        cam->SetRange(.05f, 250.0f);
        options.far_range = 250.0f;
        cam->Update();
        cam->Release();
    }
    cam->SetOrthogonal(false);
    cam->SetRange(.05f, 250.0f);
    options.far_range = 250.0f;
    mafiaIndicators.SetCameraFOV(cam, PI / 2);
    cam->Update();
    ushort type;
    if (!chunk.RAscend(type))
        goto fail;
    if (type == CT_SCENE)
    {
        while (chunk.Size())
        {
            if (!chunk.RAscend(type))
                goto fail;
            ShowProgress(&chunk);
            switch (type)
            {
            case CT_VERSION:
                chunk.ReadHeader(&version, sizeof(version));
                chunk.ReadHeader(&version_minor, sizeof(version_minor));
                break;
            case CT_MISSION_DATA:
                chunk.ReadHeader(&unknown_0, sizeof(unknown_0) + sizeof(unknown_4));
                break;
            case CT_BG_COLOR:
            {
                S_vector color;
                chunk.ReadHeader(&color, sizeof(color));
                color = S_vector(0.0f, 0.0f, 0.0f);
                scene->bg_color = color;
                break;
            }
            case CT_CAMERA_FOV:
            case CT_CAMERA_RANGE:
            case CT_CAMERA_ORTHO_SCALE:
            {
                float value;
                chunk.ReadHeader(&value, sizeof(value));
                switch (type)
                {
                case CT_CAMERA_FOV:
                    mafiaIndicators.SetCameraFOV(cam, value);
                    break;
                case CT_CAMERA_RANGE:
                    cam->SetRange(.05f, value);
                    options.far_range = value;
                    break;
                case CT_CAMERA_ORTHO_SCALE:
                    cam->SetOrthoScale(value);
                    break;
                }
                break;
            }
            case CT_CAMERA_ORTHOGONAL:
                cam->SetOrthogonal(true);
                break;
            case CT_BACKDROP_RANGE:
            {
                float range[2];
                chunk.Read(range, sizeof(range));
                if (range[1] < 3000.0f)
                    range[1] = 3000.0f;
                scene->SetBackdropRange(range[0], range[1]);
                break;
            }
            case CT_OBJECTS:
                while (chunk.Size())
                {
                    ShowProgress(&chunk);
                    if (chunk.Size() && !chunk.RAscend(type))
                        goto fail;
                    ShowProgress(&chunk);
                    if (type == CT_OBJECT)
                    {
                        int frame_type = FRAME_NULL;
                        I3D_frame *frm = NULL;
                        uint obj_flags = 0;
                        S_vector scale(1.0f, 1.0f, 1.0f);
                        bool world_pos_read = false;
                        // PS2's OpenBin has a vector of uints here too (it inserts into it); the original's code has
                        // its constructor and destructor, and nothing of ours uses it
                        std::vector<uint> unused;
                        int visual_type;
                        S_vector pos, world_pos;
                        S_quat rot;
                        I3D_frame *parent;
                        while (chunk.Size())
                        {
                            if (!chunk.RAscend(type))
                                goto fail;
                            switch (type)
                            {
                            case CT_FRAME_TYPE:
                                frame_type = chunk.ReadDword();
                                break;
                            case CT_VISUAL_TYPE:
                                visual_type = chunk.ReadDword();
                                break;
                            case CT_NAME:
                                chunk.ReadString(name);
                                if (frame_type == FRAME_NULL)
                                    frm = frames[name];
                                else if (!frames[name])
                                {
                                    if (frame_type == FRAME_VISUAL)
                                        frm = driver->CreateVisual((I3D_VISUAL_TYPE)visual_type);
                                    else
                                        frm = driver->CreateFrame((I3D_FRAME_TYPE)frame_type);
                                    if (frm)
                                    {
                                        frm->SetName(name);
                                        obj_flags |= OBJF_CREATED;
                                        scene->AddFrame(frm);
                                        frm->Release();
                                        frames[frm->GetName()] = frm;
                                    }
                                }
                                break;
                            case CT_POS:
                                pos = ReadVector3(chunk);
                                obj_flags |= OBJF_POS;
                                break;
                            case CT_WORLD_POS:
                                world_pos = ReadVector3(chunk);
                                world_pos_read = true;
                                break;
                            case CT_ROT:
                                rot = ReadQuatOld(chunk);
                                obj_flags |= OBJF_ROT;
                                break;
                            case CT_SCALE:
                                scale = ReadVector3(chunk);
                                obj_flags |= OBJF_SCALE;
                                break;
                            // CT_LIGHT_SECTOR supplies the new list. DeleteLight unlinks both objects
                            // and moves the last sector into the vacated slot.
                            case CT_LIGHT:
                                if (frm && frm->GetType() == FRAME_LIGHT)
                                {
                                    I3D_light *light = (I3D_light *)frm;
                                    while (light->sectors.size())
                                    {
                                        I3D_sector *sector = light->sectors.begin()[0];
                                        if (sector)
                                            sector->DeleteLight(light);
#if !defined(_MSC_VER) || _MSC_VER != 1200
                                        // The original retries a null entry. Avoid spinning on a broken list.
                                        else
                                            break;
#endif
                                    }
                                    while (chunk.Size())
                                    {
                                        if (!chunk.RAscend(type))
                                            goto fail;
                                        switch (type)
                                        {
                                        case CT_LIGHT_TYPE:
                                        {
                                            light->SetLightType((I3D_LIGHTTYPE)chunk.ReadDword());
                                            break;
                                        }
                                        case CT_LIGHT_COLOR:
                                            light->SetDiffuse(ReadVector3(chunk));
                                            break;
                                        case CT_LIGHT_POWER:
                                        {
                                            light->SetDiffusePower(chunk.ReadFloat());
                                            break;
                                        }
                                        case CT_LIGHT_CONE:
                                        {
                                            float cone[2];
                                            chunk.Read(cone, sizeof(cone));
                                            chunk.Descend();
                                            light->SetCone(cone[0], cone[1]);
                                            break;
                                        }
                                        case CT_LIGHT_RANGE:
                                        {
                                            float range[2];
                                            chunk.Read(range, sizeof(range));
                                            chunk.Descend();
                                            if (range[0] <= MRG_ZERO)
                                                range[0] = .1f;
                                            if (range[1] <= range[0])
                                                range[1] = range[0] + .1f;
                                            light->SetRange(range[0], range[1]);
                                            break;
                                        }
                                        // Files before 5.10 lack a mode bit
                                        case CT_LIGHT_MODE:
                                        {
                                            uint mode = chunk.ReadDword();
                                            if (version * 100 + version_minor < 510)
                                                mode |= I3DLIGHTMODE_LIGHTNESS;
                                            light->SetMode(mode);
                                            break;
                                        }
                                        case CT_LIGHT_SECTOR:
                                        {
                                            chunk.ReadString(name);
                                            I3D_frame *sct = frames[name];
                                            if (sct && sct->GetType() == FRAME_SECTOR)
                                                ((I3D_sector *)sct)->AddLight(light);
                                            else
                                            {
                                                S_sound_light_sector s;
                                                s.name = new char[strlen(name) + 1];
                                                strcpy(s.name, name);
                                                s.frm = light;
                                                sectors.push_back(s);
                                            }
                                            break;
                                        }
                                        default:
                                            chunk.Descend();
                                        }
                                    }
                                    obj_flags |= OBJF_LIGHT;
                                }
                                chunk.Descend();
                                break;
                            // The sound is switched off while it is set up, and its file opened through the cache
                            case CT_SOUND:
                                if (frm && frm->GetType() == FRAME_SOUND)
                                {
                                    I3D_sound *sound = (I3D_sound *)frm;
                                    sound->SetOn(false);
                                    sound->SetLoop(false);
                                    while (chunk.Size())
                                    {
                                        if (!chunk.RAscend(type))
                                            goto fail;
                                        switch (type)
                                        {
                                        case CT_NAME:
                                            chunk.ReadString(name);
                                            sound_cache.Open(sound, name, 0, NULL, NULL, NULL);
                                            break;
                                        case CT_SOUND_TYPE:
                                        {
                                            sound->SetSoundType((I3D_SOUNDTYPE)chunk.ReadDword());
                                            break;
                                        }
                                        case CT_SOUND_VOLUME:
                                        {
                                            sound->SetVolume(chunk.ReadFloat());
                                            break;
                                        }
                                        case CT_SOUND_OUTVOL:
                                        {
                                            sound->SetOutVol(chunk.ReadFloat());
                                            break;
                                        }
                                        case CT_SOUND_CONE:
                                        {
                                            float cone[2];
                                            chunk.Read(cone, sizeof(cone));
                                            chunk.Descend();
                                            sound->SetCone(cone[0], cone[1]);
                                            break;
                                        }
                                        case CT_SOUND_RANGE:
                                        {
                                            float range[3];
                                            chunk.Read(range, sizeof(range));
                                            chunk.Descend();
                                            sound->SetRange(range[0], range[1], range[2], 1.0f);
                                            break;
                                        }
                                        case CT_SOUND_RANGE_VOL:
                                        {
                                            // Four reads: one of the whole array changes OpenBin's code
                                            float range[4];
                                            chunk.Read(&range[0], sizeof(float));
                                            chunk.Read(&range[1], sizeof(float));
                                            chunk.Read(&range[2], sizeof(float));
                                            chunk.Read(&range[3], sizeof(float));
                                            chunk.Descend();
                                            sound->SetRange(range[0], range[1], range[2], range[3]);
                                            break;
                                        }
                                        case CT_SOUND_LOOP:
                                            sound->SetLoop(true);
                                            chunk.Descend();
                                            break;
                                        // PS2 sets a flag of its own
                                        case CT_SOUND_UNKNOWN_4067:
                                            chunk.Descend();
                                            break;
                                        case CT_SOUND_FREQUENCY:
                                        {
                                            sound->SetFrequency(chunk.ReadFloat());
                                            break;
                                        }
                                        case CT_SOUND_SECTOR:
                                        {
                                            chunk.ReadString(name);
                                            I3D_frame *sct = frames[name];
                                            if (sct && sct->GetType() == FRAME_SECTOR)
                                                ((I3D_sector *)sct)->AddSound(sound);
                                            else
                                            {
                                                S_sound_light_sector s;
                                                s.frm = sound;
                                                s.name = new char[strlen(name) + 1];
                                                strcpy(s.name, name);
                                                sectors.push_back(s);
                                            }
                                            break;
                                        }
                                        case CT_SOUND_AREA:
                                        {
                                            chunk.ReadString(name);
                                            I3D_frame *area = frames[name];
                                            if (area && area->GetType() == FRAME_AREA)
                                                ((I3D_area *)area)->AddSound(sound);
                                            else
                                            {
                                                S_sound_light_sector s;
                                                s.frm = sound;
                                                s.name = new char[strlen(name) + 1];
                                                strcpy(s.name, name);
                                                areas.push_back(s);
                                            }
                                            break;
                                        }
                                        default:
                                            chunk.Descend();
                                        }
                                    }
                                    obj_flags |= OBJF_SOUND;
                                    sound->SetOn(true);
                                }
                                chunk.Descend();
                                break;
                            // Each chunk's type is the index of its data; the first's (0) sets index 11 too
                            case CT_SECTOR_SOUND_DATA:
                                if (frm && frm->GetType() == FRAME_SECTOR)
                                {
                                    while (chunk.Size())
                                    {
                                        ushort index;
                                        chunk.RAscend(index);
                                        uint data;
                                        chunk.Read(&data, sizeof(data));
                                        if (index == SSD_ROOM_LF)
                                            ((I3D_sector *)frm)->SetSoundData(SSD_ROOM, data);
                                        ((I3D_sector *)frm)->SetSoundData((I3D_SECTOR_SOUND_DATA_INDEX)index, data);
                                        chunk.Descend();
                                    }
                                    obj_flags |= OBJF_SECTOR;
                                }
                                chunk.Descend();
                                break;
                            // The same, with 12 bytes of data for indices 20 and 21, passed by address. A switch: the
                            // original compares the index as an int range (PS2 tests 20 and 21) and shares the call
                            case CT_SECTOR_SOUND_DATA2:
                                if (frm && frm->GetType() == FRAME_SECTOR)
                                {
                                    while (chunk.Size())
                                    {
                                        ushort index;
                                        chunk.RAscend(index);
                                        uint data;
                                        S_vector v;
                                        switch (index)
                                        {
                                        case SSD_REFLECTIONS_PAN:
                                        case SSD_REVERB_PAN:
                                            chunk.Read(&v, sizeof(v));
                                            ((I3D_sector *)frm)->SetSoundData((I3D_SECTOR_SOUND_DATA_INDEX)index,
                                                (uint)&v);
                                            break;
                                        default:
                                            chunk.Read(&data, sizeof(data));
                                            ((I3D_sector *)frm)->SetSoundData((I3D_SECTOR_SOUND_DATA_INDEX)index, data);
                                        }
                                        if (!chunk.Descend())
                                            break;
                                    }
                                    obj_flags |= OBJF_SECTOR;
                                }
                                chunk.Descend();
                                break;
                            case CT_UNKNOWN_B100:
                                chunk.Descend();
                                break;
                            // Through the lens flare's setters: the values pass through the FPU into the members, and
                            // each fade stores the other one again
                            case CT_LENSFLARE:
                                if (frm && version >= 5)
                                {
                                    I3D_lensflare *lf = (I3D_lensflare *)frm;
                                    ushort lf_type;
                                    obj_flags |= OBJF_VISUAL;
                                    while (chunk.Size())
                                    {
                                        chunk.RAscend(lf_type);
                                        switch (lf_type)
                                        {
                                        case CT_LENSFLARE_SIZE:
                                        {
                                            lf->SetSize(chunk.ReadFloat());
                                            break;
                                        }
                                        case CT_LENSFLARE_INTENSITY:
                                        {
                                            lf->SetIntensity(chunk.ReadFloat());
                                            break;
                                        }
                                        case CT_LENSFLARE_TEST_INTERVAL:
                                        {
                                            lf->SetTestInterval((uint)chunk.ReadFloat());
                                            break;
                                        }
                                        case CT_LENSFLARE_FADE_IN:
                                        {
                                            lf->SetFade(chunk.ReadFloat(), lf->fade_out);
                                            break;
                                        }
                                        case CT_LENSFLARE_FADE_OUT:
                                        {
                                            lf->SetFade(lf->fade_in, chunk.ReadFloat());
                                            break;
                                        }
                                        case CT_LENSFLARE_RANGE:
                                        {
                                            lf->SetRange(chunk.ReadFloat());
                                            break;
                                        }
                                        }
                                    }
                                }
                                chunk.Descend();
                                break;
                            case CT_PARENT:
                                if (frm)
                                {
                                    if (!chunk.RAscend(type))
                                        goto fail;
                                    if (type == CT_NAME)
                                    {
                                        chunk.ReadString(name);
                                        parent = frames[name];
                                        if (parent)
                                            obj_flags |= OBJF_PARENT;
                                        else if (world_pos_read)
                                            pos = world_pos;
                                    }
                                    else
                                        chunk.Descend();
                                }
                                chunk.Descend();
                                break;
                            // The file's name without its extension: an empty one removes the model. The model's frames
                            // are added to the map.
                            case CT_MODEL:
                                if (frm && frm->m_Type == FRAME_MODEL)
                                {
                                    chunk.ReadString(name);
                                    if (!name[0])
                                    {
                                        frm->m_RefCount++;
                                        scene->DeleteFrame(frm);
                                        frm->Release();
                                        frm = NULL;
                                        break;
                                    }
                                    int i;
                                    for (i = name.Size(); i; i--)
                                    {
                                        if (name[i - 1] == '.')
                                            break;
                                    }
                                    if (i)
                                        name[i - 1] = 0;
                                    name = (const char *)name;
                                    // Copied again, so the string's size is the shortened length
                                    // STRING: GAME 0x63620c
                                    name += ".i3d";
                                    if (model_cache.Open((I3D_model *)frm, name, 0, NULL, NULL, NULL) >= I3D_OK)
                                        frm->EnumFrames(cbFrameMap, (uint)&frames, ENUMF_ALL, NULL);
                                    break;
                                }
                                chunk.Descend();
                                break;
                            case CT_DUMMY_BBOX:
                            {
                                I3D_bbox bbox;
                                chunk.Read(&bbox, sizeof(bbox));
                                chunk.Descend();
                                if (frm && frm->GetType() == FRAME_DUMMY)
                                    ((I3D_dummy *)frm)->SetBBox(bbox);
                                break;
                            }
                            // A visual of the new type takes the frame's place: its copy, linked where the frame was,
                            // with its children. The model that owns the frame is searched for in the loop's condition:
                            // the original's loop is unrotated, one GetParent call, the found case right after it
                            case CT_CHANGE_VISUAL_TYPE:
                            {
                                int new_type = chunk.ReadDword();
                                if (frm && frm->GetType() == FRAME_VISUAL &&
                                    ((I3D_visual *)frm)->GetVisualType() != new_type)
                                {
                                    I3D_visual *vis = driver->CreateVisual((I3D_VISUAL_TYPE)new_type);
                                    if (vis)
                                    {
                                        if (vis->Duplicate(frm) >= I3D_OK)
                                        {
                                            vis->LinkTo(frm->GetParent(), 0);
                                            while (frm->NumChildren())
                                                frm->GetChild(0)->LinkTo(vis, 0);
                                            vis->Update();
                                            frm->LinkTo(NULL, 0);
                                            frames[frm->GetName()] = vis;
                                            I3D_frame *owner = vis;
                                            while ((owner = owner->GetParent()) != NULL &&
                                                owner->GetType() != FRAME_MODEL)
                                                ;
                                            if (owner)
                                            {
                                                ((I3D_model *)owner)->DeleteFrame(frm);
                                                ((I3D_model *)owner)->AddFrame(vis);
                                            }
                                            else
                                            {
                                                scene->DeleteFrame(frm);
                                                scene->AddFrame(vis);
                                            }
                                            frm = vis;
                                            obj_flags |= OBJF_VISUAL;
                                        }
                                        vis->Release();
                                    }
                                }
                                break;
                            }
                            case CT_LIGHTMAP:
                                if (version >= 3 && frm && frm->GetType() == FRAME_VISUAL &&
                                    ((I3D_visual *)frm)->GetVisualType() == I3D_VISUAL_LIT_OBJECT)
                                {
                                    ((I3D_lit_object *)frm)->Load(chunk.GetHandle());
                                    obj_flags |= OBJF_VISUAL;
                                }
                                chunk.Descend();
                                break;
                            case CT_OCCLUDER:
                                if (frm && frm->GetType() == FRAME_OCCLUDER)
                                {
                                    uint num_verts = 0;
                                    chunk.Read(&num_verts, sizeof(num_verts));
                                    S_vector *verts = new S_vector[num_verts];
                                    chunk.Read(verts, num_verts * sizeof(S_vector));
                                    uint num_faces = 0;
                                    chunk.Read(&num_faces, sizeof(num_faces));
                                    ushort *faces = new ushort[num_faces * 3];
                                    chunk.Read(faces, num_faces * 3 * sizeof(ushort));
                                    ((I3D_occluder *)frm)->Build(verts, num_verts, faces, num_faces, sizeof(S_vector));
                                    delete[] verts;
                                    delete[] faces;
                                    obj_flags |= OBJF_OCCLUDER;
                                }
                                chunk.Descend();
                                break;
                            case CT_AREA:
                                if (frm && frm->GetType() == FRAME_AREA)
                                {
                                    uint num_verts = 0;
                                    chunk.Read(&num_verts, sizeof(num_verts));
                                    S_vector *verts = new S_vector[num_verts];
                                    chunk.Read(verts, num_verts * sizeof(S_vector));
                                    uint num_faces = 0;
                                    chunk.Read(&num_faces, sizeof(num_faces));
                                    ushort *faces = new ushort[num_faces * 3];
                                    chunk.Read(faces, num_faces * 3 * sizeof(ushort));
                                    ((I3D_area *)frm)->Build(verts, num_verts, faces, num_faces, sizeof(S_vector));
                                    delete[] verts;
                                    delete[] faces;
                                    obj_flags |= OBJF_AREA;
                                }
                                chunk.Descend();
                                break;
                            case CT_HIDDEN:
                                if (!frm || frm->GetType() != FRAME_SOUND)
                                    obj_flags |= OBJF_HIDDEN;
                                chunk.Descend();
                                break;
                            default:
                                chunk.Descend();
                            }
                        }
                        if (frm)
                        {
                            if (obj_flags & OBJF_PARENT && parent)
                                frm->LinkTo(parent, 0);
                            if (obj_flags & OBJF_POS)
                                frm->SetPos(pos);
                            if (obj_flags & OBJF_ROT)
                                frm->SetRot(rot);
                            if (obj_flags & OBJF_SCALE)
                                frm->SetScale(scale);
                            if (obj_flags & OBJF_HIDDEN)
                                frm->SetOn(false);
                            frm->Update();
                            if (frm->GetType() == FRAME_MODEL && ((I3D_model *)frm)->GetAnimationSet(0))
                            {
                                S_anim_model m;
                                m.model = (I3D_model *)frm;
                                m.game_model = false;
                                anim_models.push_back(m);
                            }
                            if (obj_flags & OBJF_CREATED && !(obj_flags & OBJF_PARENT))
                                scene->SetFrameSector(frm);
                        }
                    }
                    chunk.Descend();
                }
                break;
            // The lightmapped and plain objects' meshes the time shift moves: the frame's name, then its numbers
            case CT_TSHIFTS:
                while (chunk.Size())
                {
                    if (!chunk.RAscend(type))
                        goto fail;
                    if (type == CT_TSHIFT)
                    {
                        ushort shift_flags;
                        float u_speed, v_speed;
                        int len;
                        char frame_name[256];
                        chunk.Read(&shift_flags, sizeof(shift_flags));
                        chunk.Read(&u_speed, sizeof(u_speed));
                        chunk.Read(&v_speed, sizeof(v_speed));
                        chunk.Read(&len, sizeof(len));
                        chunk.Read(frame_name, len);
                        frame_name[len] = 0;
                        // A string of its own: the original destroys it at the block's end, after the time shift's
                        // Add, where a temporary would go right after the lookup
                        C_str fname = frame_name;
                        I3D_frame *frm = frames[fname];
                        if (frm && frm->GetType() == FRAME_VISUAL)
                        {
                            I3D_VISUAL_TYPE vt = ((I3D_visual *)frm)->GetVisualType();
                            I3D_mesh_object *mesh;
                            if ((vt == I3D_VISUAL_LIT_OBJECT || vt == I3D_VISUAL_OBJECT) &&
                                (mesh = ((I3D_object *)frm)->GetMesh()) != NULL)
                            {
                                S_tshift_elem elem;
                                elem.Init((I3D_visual *)frm, mesh, u_speed, v_speed, shift_flags);
                                GetTShift()->Add(&elem);
                            }
                        }
                    }
                    chunk.Descend();
                }
                break;
            // Each actor's chunk has its frame's name, then its type, which creates it, then its data
            case CT_ACTORS:
                while (chunk.Size())
                {
                    if (!chunk.RAscend(type))
                        goto fail;
                    if (type == CT_ACTOR)
                    {
                        C_actor *actor = NULL;
                        I3D_frame *frm = NULL;
                        while (chunk.Size())
                        {
                            if (!chunk.RAscend(type))
                                goto fail;
                            switch (type)
                            {
                            // A frame that has an actor already gets no other
                            case CT_ACTOR_FRAME:
                            {
                                chunk.ReadString(name);
                                frm = frames[name];
                                actor = NULL;
                                C_actor **p;
                                if (frm && (p = GetFrameActor(frm)) != NULL && *p)
                                    frm = NULL;
                                break;
                            }
                            case CT_ACTOR_TYPE:
                            {
                                int actor_type = chunk.ReadDword();
                                if (frm)
                                {
                                    actor = CreateActor(actor_type);
                                    if (actor)
                                    {
                                        if (actor->Init(frm))
                                        {
                                            actor->SetFromMission();
                                            AddActor(actor, false);
                                            C_actor **p = GetFrameActor(frm);
                                            if (!p)
                                                p = new C_actor *;
                                            *p = actor;
                                            SetFrameActor(frm, p);
                                        }
                                        else
                                        {
                                            actor->Release();
                                            actor = NULL;
                                        }
                                    }
                                }
                                break;
                            }
                            case CT_ACTOR_DATA:
                                if (actor && chunk.Size())
                                    actor->LoadData(&chunk);
                                chunk.Descend();
                                break;
                            }
                        }
                    }
                    chunk.Descend();
                }
                break;
            case CT_WEATHER_PARAMS:
                while (chunk.Size())
                {
                    int param;
                    uint value;
                    chunk.Read(&param, sizeof(param));
                    chunk.Read(&value, sizeof(value));
                    scene->SetWeatherSystemParam((WS_PARAM)param, value);
                }
                break;
            case CT_WEATHER_DUMMIES:
            {
                int count;
                chunk.Read(&count, sizeof(count));
                // Counting up (with the loop's continue) changes OpenBin's code
                for (int i = count; i; i--)
                {
                    int len;
                    chunk.Read(&len, sizeof(len));
                    if (!len)
                        continue;
                    char *s = new char[len];
                    chunk.Read(s, len);
                    I3D_frame *frm = frames[s];
                    if (frm && frm->GetType() == FRAME_DUMMY)
                        scene->WeatherSystemAddDummy((I3D_dummy *)frm);
                    delete[] s;
                }
                break;
            }
            case CT_WEB:
                web_path->LoadNodes(&chunk);
                break;
            case CT_ROADS:
                roads->LoadData(&chunk);
                break;
            case CT_SCRIPTS:
                while (chunk.Size())
                {
                    if (!chunk.RAscend(type))
                        goto fail;
                    if (type == CT_SCRIPT)
                    {
                        C_program *prog = new C_program;
                        prog->LoadSourceCode(&chunk);
                        programs.push_back(prog);
                    }
                    chunk.Descend();
                }
                break;
            }
            chunk.Descend();
        }
    }
    chunk.Close();
    {
        int i;
        for (i = sectors.size(); i--;)
        {
            if (sectors[i].frm->GetType() == FRAME_LIGHT)
            {
                I3D_frame *sct = frames[sectors[i].name];
                if (sct && sct->GetType() == FRAME_SECTOR)
                    ((I3D_sector *)sct)->AddLight((I3D_light *)sectors[i].frm);
            }
            else if (sectors[i].frm->GetType() == FRAME_SOUND)
            {
                I3D_frame *sct = frames[sectors[i].name];
                if (sct && sct->GetType() == FRAME_SECTOR)
                    ((I3D_sector *)sct)->AddSound((I3D_sound *)sectors[i].frm);
            }
            delete[] sectors[i].name;
        }
        for (i = areas.size(); i--;)
        {
            if (areas[i].frm->GetType() == FRAME_SOUND)
            {
                I3D_frame *area = frames[areas[i].name];
                if (area && area->GetType() == FRAME_AREA)
                    ((I3D_area *)area)->AddSound((I3D_sound *)areas[i].frm);
            }
            delete[] areas[i].name;
        }
    }
    return OPENBIN_OK;
fail:
    {
        int i;
        for (i = sectors.size(); i--;)
            delete[] sectors[i].name;
        for (i = areas.size(); i--;)
            delete[] areas[i].name;
    }
    chunk.Close();
    return OPENBIN_CORRUPTED;
}

// Adds a frame to the map by its name (PC only, the name is ours)
// FUNCTION: GAME 0x5455e0
static I3DENUMRET __stdcall cbFrameMap(I3D_frame *frm, uint context)
{
    (*(t_frame_map *)context)[frm->GetName()] = frm;
    return I3DENUMRET_OK;
}

// The object kept until its fade ends (PS2's the same)
// FUNCTION: GAME 0x5457a0
void C_mission::AddTimeTransparentObject(I3D_object *object, short fade_time)
{
    if (!object)
        return;
    if (fade_time < 83)
        return;
    object->m_RefCount++;
    object->SetTransparency(0.0f);
    S_t_transparent t;
    t.object = object;
    t.time = 0;
    t.fade_time = fade_time;
    t_transparent.push_back(t);
}

// From the last one, as Tick ends a fade
// FUNCTION: GAME 0x5459b0
void C_mission::FinishTimeTransparentObjects()
{
    for (int i = t_transparent.size(); i--;)
    {
        t_transparent[i].object->SetTransparency(1.0f);
        t_transparent[i].object->Release();
    }
    t_transparent.clear();
}

// With the city's blocks open the camera sees the options' part of its range, and the level of detail can go below 1
// (PS2's the same). The level's bits are read through its address, which keeps it in memory from its copy on, as the
// original's (I3DFloatAsInt's copy leaves it on the FPU stack)
// FUNCTION: GAME 0x545a30
void C_mission::UpdateSettings()
{
    I3D_camera *cam = scene->GetActiveCamera();
    if (cam)
    {
        if (base_cache.IsOpen())
            cam->SetRange(.05f, options.far_range * options.draw_distance);
        else
            cam->SetRange(.05f, options.far_range);
        cam->Update();
    }
    float lod = options.level_of_detail;
    if (!base_cache.IsOpen() && lod < 1.0f)
        lod = 1.0f;
    driver->SetState(RS_LOD_QUALITY, *(int *)&lod);
    game->OsefujPocasi(false, (uint)-1);
}

// FUNCTION: GAME 0x545ad0
void C_mission::RestoreSettings()
{
    I3D_camera *cam = scene->GetActiveCamera();
    if (cam)
    {
        cam->SetRange(.05f, options.far_range);
        cam->Update();
    }
    driver->SetState(RS_LOD_QUALITY, I3DFloatAsInt(1.0f));
}

// An else if on the parameter: the lower bound's branch returns at once, and the upper bound compares the parameter, where
// SetDrawDistance's reads the member back
// FUNCTION: GAME 0x545b20
void S_mission_options::SetLevelOfDetail(float level)
{
    level_of_detail = level;
    if (level < LOD_MIN)
        level_of_detail = LOD_MIN;
    else if (level > LOD_MAX)
        level_of_detail = LOD_MAX;
}

// FUNCTION: GAME 0x545b60
void S_mission_options::SetDrawDistance(float distance)
{
    draw_distance = distance;
    if (draw_distance < DRAW_DISTANCE_MIN)
        draw_distance = DRAW_DISTANCE_MIN;
    if (draw_distance > DRAW_DISTANCE_MAX)
        draw_distance = DRAW_DISTANCE_MAX;
}

// FUNCTION: GAME 0x545ba0
void S_mission_options::SetGameEffects(int level)
{
    game_effects = level;
    if (game_effects < OPTION_LOW)
        game_effects = OPTION_LOW;
    if (game_effects > OPTION_HIGH)
        game_effects = OPTION_HIGH;
}

// FUNCTION: GAME 0x545bd0
void S_mission_options::SetGameSounds(int level)
{
    game_sounds = level;
    if (game_sounds < OPTION_LOW)
        game_sounds = OPTION_LOW;
    if (game_sounds > OPTION_HIGH)
        game_sounds = OPTION_HIGH;
}

// FUNCTION: GAME 0x545c00
void S_mission_options::SetShadows(int index)
{
    int levels[NUM_SHADOWS] = {0, 1, 3, 6, 9, 15};
    shadows = index;
    if (shadows < SHADOWS_VERY_LOW)
        shadows = SHADOWS_VERY_LOW;
    if (shadows > SHADOWS_HIGHEST)
        shadows = SHADOWS_HIGHEST;
    shadows = levels[shadows];
}

// FUNCTION: GAME 0x545c60
int S_mission_options::GetShadows()
{
    int levels[NUM_SHADOWS] = {0, 1, 3, 6, 9, 15};
    for (int i = 0; i < NUM_SHADOWS; i++)
    {
        if (shadows == levels[i])
            return i;
    }
    return SHADOWS_MEDIUM;
}

// FUNCTION: GAME 0x545cb0
void S_mission_options::SetParticles(int level)
{
    particles = level;
    if (particles < OPTION_LOW)
        particles = OPTION_LOW;
    if (particles > OPTION_HIGH)
        particles = OPTION_HIGH;
}

// The car's seats emptied, from the last one (PS2 name; static, defined before its first caller as PS2 has it: VC6
// emits it after StoreActor, Mission.h)
static void ClearCarSeats(C_car *car)
{
    for (int i = car->GetSeats().size(); i--;)
        car->SetOwner(NULL, i, 0.0f);
}

// Taken out of the game first, a human deactivated, a car too with its seats emptied, the frame put back where the game
// found it. The name is the model's file name without its folders. PS2's the same, with its inter-city actors.
// FUNCTION: GAME 0x545ce0
bool C_mission::FrmActBuff_StoreActor(C_actor *actor, bool release_frame)
{
    if (!actor)
        return false;
    I3D_frame *frm = actor->GetFrame();
    if (!frm || frm->GetType() != FRAME_MODEL || NewMissionActors[0] == actor || NewMissionActors[1] == actor)
        return false;
    for (int i = frame_actor_buffer.size(); i--;)
    {
        if (frame_actor_buffer[i].actor == actor)
            return false;
    }
    switch (actor->GetType())
    {
    case ACTOR_PLAYER:
    case ACTOR_ENTITY:
        ((C_human *)actor)->Deactivate();
        break;
    case ACTOR_CAR:
        ((C_car *)actor)->DeactivateCar(2);
        ClearCarSeats((C_car *)actor);
        break;
    }
    actor->ResetPlacement();
    S_frame_actor_buffer b;
    b.release_frame = release_frame;
    b.actor = actor;
    b.frame = actor->GetFrame();
    const char *name = ((I3D_model *)b.frame)->GetFileName();
    const char *s = strrchr(name, '\\');
    if (s)
        s++;
    else
        s = name;
    b.name = new char[strlen(s) + 1];
    strcpy(b.name, s);
    frame_actor_buffer.push_back(b);
    return true;
}

// Unless it is kept already (PS2's the same)
// FUNCTION: GAME 0x546010
void C_mission::FrmActBuff_StoreModel(I3D_model *model)
{
    if (!model)
        return;
    for (int i = frame_actor_buffer.size(); i--;)
    {
        if (frame_actor_buffer[i].frame == model)
            return;
    }
    S_frame_actor_buffer b;
    b.actor = NULL;
    b.release_frame = false;
    b.frame = model;
    const char *name = model->GetFileName();
    const char *s = strrchr(name, '\\');
    if (s)
        s++;
    else
        s = name;
    b.name = new char[strlen(s) + 1];
    strcpy(b.name, s);
    frame_actor_buffer.push_back(b);
}

// An actor of that type, from the last entry, which leaves the buffer (the last one taking its place). The actor is
// reborn, a human activated, an entity's state reset first, a car reset with its tank full (PS2's the same).
// FUNCTION: GAME 0x546280
C_actor *C_mission::FrmActBuff_GetActor(const char *name, int type)
{
    for (int i = frame_actor_buffer.size(); i--;)
    {
        if (!_stricmp(frame_actor_buffer[i].name, name) && frame_actor_buffer[i].actor &&
            frame_actor_buffer[i].actor->GetType() == type)
        {
            C_actor *actor = frame_actor_buffer[i].actor;
            actor->Rebirth();
            delete[] frame_actor_buffer[i].name;
            frame_actor_buffer[i] = frame_actor_buffer.back();
            frame_actor_buffer.pop_back();
            switch (actor->GetType())
            {
            case ACTOR_ENTITY:
                ((C_entity *)actor)->ResetState();
                // Falls through: an entity is activated as a player is
            case ACTOR_PLAYER:
                ((C_human *)actor)->Activate();
                break;
            case ACTOR_CAR:
                ((C_car *)actor)->Reset(0.0f, true);
                ((C_car *)actor)->SetFuel(((C_car *)actor)->GetTankSize());
                break;
            }
            return actor;
        }
    }
    return NULL;
}

// A model, an entry without an actor, as GetActor takes its entry (PS2's the same)
// FUNCTION: GAME 0x5463d0
I3D_model *C_mission::FrmActBuff_GetModel(const char *name)
{
    for (int i = frame_actor_buffer.size(); i--;)
    {
        if (!_stricmp(frame_actor_buffer[i].name, name) && frame_actor_buffer[i].frame && !frame_actor_buffer[i].actor)
        {
            I3D_model *model = (I3D_model *)frame_actor_buffer[i].frame;
            delete[] frame_actor_buffer[i].name;
            frame_actor_buffer[i] = frame_actor_buffer.back();
            frame_actor_buffer.pop_back();
            return model;
        }
    }
    return NULL;
}

// Taken out of the game, as StoreActor takes its actor, a car's seats emptied before it is deactivated (PS2's the same)
// FUNCTION: GAME 0x5464d0
bool C_mission::FrmActBuff_StoreActiveActor(C_actor *actor)
{
    if (NewMissionActors[0] == actor || NewMissionActors[1] == actor)
        return false;
    for (int i = active_actors.size(); i--;)
    {
        if (active_actors[i] == actor)
            return false;
    }
    if (actor->GetType() == ACTOR_CAR)
    {
        ClearCarSeats((C_car *)actor);
        ((C_car *)actor)->DeactivateCar(2);
    }
    actor->ResetPlacement();
    active_actors.push_back(actor);
    return true;
}

// The actor's GameDone first, as FrmActBuff_ClearAll's (PS2's the same)
// FUNCTION: GAME 0x5466e0
bool C_mission::FrmActBuff_RemoveActiveActor(C_actor *actor)
{
    for (int i = active_actors.size(); i--;)
    {
        if (active_actors[i] == actor)
        {
            active_actors[i]->GameDone();
            active_actors[i] = active_actors.back();
            active_actors.pop_back();
            return true;
        }
    }
    return false;
}

// Whether the actor was kept active between missions: it leaves the list (the last one taking its place) and is reborn, a
// car reset with its tank full first (PS2's the same)
// FUNCTION: GAME 0x546770
bool C_mission::FrmActBuff_IsActiveActor(C_actor *actor)
{
    for (int i = active_actors.size(); i--;)
    {
        if (active_actors[i] == actor)
        {
            if (active_actors[i]->GetType() == ACTOR_CAR)
            {
                ((C_car *)active_actors[i])->Reset(0.0f, true);
                ((C_car *)active_actors[i])->SetFuel(((C_car *)active_actors[i])->GetTankSize());
            }
            active_actors[i]->Rebirth();
            active_actors[i] = active_actors.back();
            active_actors.pop_back();
            return true;
        }
    }
    return false;
}

// Unless the actor has a sound of that number kept (PS2's the same)
// FUNCTION: GAME 0x546830
void C_mission::FrmActBuff_StoreActorSound(C_actor *actor, int number, I3D_sound *sound)
{
    for (int i = actor_sound_buffer.size(); i--;)
    {
        if (actor_sound_buffer[i].actor == actor && actor_sound_buffer[i].number == number)
            return;
    }
    S_actor_sound_buffer b;
    b.actor = actor;
    b.number = number;
    b.sound = sound;
    actor_sound_buffer.push_back(b);
}

// The entry leaves the buffer, the last one taking its place (PS2's the same)
// FUNCTION: GAME 0x546aa0
I3D_sound *C_mission::FrmActBuff_GetActorSound(C_actor *actor, int number)
{
    for (int i = actor_sound_buffer.size(); i--;)
    {
        if (actor_sound_buffer[i].actor == actor && actor_sound_buffer[i].number == number)
        {
            I3D_sound *sound = actor_sound_buffer[i].sound;
            actor_sound_buffer[i] = actor_sound_buffer.back();
            actor_sound_buffer.pop_back();
            return sound;
        }
    }
    return NULL;
}

// Each buffer from its last entry, as PS2's. An entry's name is deleted before the entry is read again: the original
// reloads the array after the delete, then keeps the entry's address
// FUNCTION: GAME 0x546b70
void C_mission::FrmActBuff_ClearAll()
{
    int i;
    for (i = frame_actor_buffer.size(); i--;)
    {
        delete[] frame_actor_buffer[i].name;
        S_frame_actor_buffer &b = frame_actor_buffer[i];
        if (b.actor)
        {
            b.actor->GameDone();
            b.actor->Release();
            if (b.release_frame && b.frame)
                b.frame->Release();
        }
        else if (b.frame)
            b.frame->Release();
    }
    frame_actor_buffer.clear();
    for (i = active_actors.size(); i--;)
        active_actors[i]->GameDone();
    active_actors.clear();
    for (i = actor_sound_buffer.size(); i--;)
        actor_sound_buffer[i].sound->Release();
    actor_sound_buffer.clear();
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x549110
// $E117

// SYNTHETIC: GAME 0x549130
// $E116
