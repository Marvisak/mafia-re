// The game's camera (PS2 g_camera.cpp; the PC's file is the one at 0x5ece70-0x5f4b5c, docs/game-files.md), written
// whole, PS2's functions in PS2's order: the constructor, destructor and Reset, the setters C_game, the humans and the
// scripts call, Tick and what it calls, the free look, the locks, the pushed modes, the dialog's camera, the race
// cameras and the sniper's. PS2's CalcUpDown, HardLockAt and HardUnlock have no PC copy.
// The file's uninitialized globals lie in the exact reverse of PS2's definition order (Tick's local statics oldS and
// oldSpeed lowest, then its three oldDirY, filteringBuffer, ..., oldDir, oldPos), with the zero-initialized ones after
// them in PS2's order (naklon to filteringLastPos, then Tick's rot, kl, kl2, cameraDirRot, cameraDirUpDown): what a
// precompiled header of another file (/Yu) gives, as for g_indicators.cpp; game/CMakeLists.txt compiles this file
// that way, and they are defined here in that order.
// Open: the original's .bss also has 0xc bytes nothing reads between oldDir and oldDist and 8 between oldDist and
// camInPos (PS2 defines a lastSphereDistance before oldDist), and its initializers construct six vectors: four before
// humansInDialog's, two after (ours declares oldPos and oldDir together for the four, as one of the original's
// declarations has two of the five; which isn't known).

// The engine's math first: under /YX the copies of S_vector's inline functions then come due before WantPos and
// CumNaNe, as the original's do. Compiled after them, the out-of-line constructor they call is unknown to VC6 when it
// compiles them, and each vector the constructor makes keeps a stack slot of its own (CumNaNe's temporaries share
// five in the original).
#define GAME_S_VECTOR_CAMERA_HEADING
#define GAME_S_VECTOR_ROW_LENGTH
#define GAME_S_VECTOR_NORMALIZE_STEPWISE
// Keep the neck direction in CAMERA_P_IN normalized as (y*y + z*z) + x*x (0x5f0d0e).
#define GAME_I3D_FRAME_WORLD_DIR_YZX
#define GAME_S_VECTOR_NORMALIZE_YZX
#include "I3D/I3d_math.h"
#include "vc6_inlining.h"
#include "camera/g_camera.h"

#include "actors/C_human.h"
#include "actors/C_player.h"
#include "ai/pathweb.h"
#include "collision/g_colls.h"
#include "input/controls.h"
#include "mission/Mission.h"
#include "ui/g_indicators.h"
#include "ui/g_loadsave.h"
#include "ui/racing.h"
#include "vehicles/C_car.h"

#include <float.h>
#include <math.h>

#include "IGraph/IGraph.h"
#include "I3D/I3D.h"

// The longest frame Tick moves the camera by, in milliseconds (the name is ours)
#define MAX_TICK_TIME 83
// The mouse camera's samples (the name is ours)
#define FILTERING_SIZE 30
// The height of the player's eyes above his position (the name is ours)
#define EYE_HEIGHT 1.65f

// How fast the car cameras follow the car (PS2's name): it falls while the vehicle is unstable
// GLOBAL: GAME 0x6386e8
float faktorStability = 1.0f;

// The side of the dialog's two humans the dialog camera takes, 1 or -1 (PS2's name; DialogLook sets it)
// GLOBAL: GAME 0x6386f8
float dialogSide = 1.0f;

// The cameras (PS2's name), from 0x638700, after the file's other initialized data
// GLOBAL: GAME 0x638700
S_camera_params cameraParams[NUM_CAMERAS] = {
    {CAMERA_P_BEHIND, 0,
        {0.5f, 0.31f, 0.09f, 0.09f, 0.3f, 0.5f, 0.2f, 0.1f, 0.27f, 0.27f}, "P Behind", CAMPF_EYES},
    {CAMERA_P_IN, CAMERA_P_BEHIND,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "P In", CAMPF_EYES},
    {CAMERA_DEATH, 0,
        {0.5f, 0.29f, 0.09f, 0.09f, 0.3f, 0.5f, 0.2f, 0.1f, 0.27f, 0.27f}, "P Behind", 0},
    {CAMERA_C_BEHIND_HELLBOY_VELOCITY, CAMERA_C_OVER,
        {0.08f, 0.14f, 0.27f, 0.35f, 0.86f, 0.4f, 0.2f, 0.6f, 0.14f, 0.54f}, "C Beh. Hellboy", 0},
    {CAMERA_C_BEHIND_HELLBOY, CAMERA_C_BEHIND_EMETH,
        {0.08f, 0.14f, 0.27f, 0.35f, 0.86f, 0.4f, 0.2f, 0.6f, 0.14f, 0.54f}, "C Beh. Hellboy", 0},
    {CAMERA_C_BEHIND_EMETH, CAMERA_C_BEHIND3,
        {0.15f, 0.05f, 0.6f, 0.2f, 0.33f, 0.33f, 0.08f, 0.65f, 0.11f, 0.28f}, "C Behind Emeth", 0},
    {CAMERA_C_BEHIND3, CAMERA_C_CHASE,
        {0.12f, 0.02f, 0.06f, 0.5f, 0.8f, 0.36f, 0.2f, 1.0f, 0.48f, 0.2f}, "C Behind3", 0},
    {CAMERA_C_CHASE, CAMERA_C_IN,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "C Chase", CAMPF_HIDE_CAR},
    {CAMERA_C_IN, CAMERA_C_OVER,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "C In", 0},
    {CAMERA_C_OVER, CAMERA_C_BEHIND_HELLBOY,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "C Over", 0},
    {CAMERA_C_RAILWAY_IN, 0,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "C RailwayIn", CAMPF_INSIDE_VIEW},
    {CAMERA_P_BEHIND_TRUCK, 0,
        {0.5f, 0.21f, 0.09f, 0.09f, 0.3f, 0.5f, 0.2f, 0.1f, 0.27f, 0.27f}, "P Behind", CAMPF_INSIDE_VIEW},
    {CAMERA_CP_SNIPER, 0,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "CP Sniper", CAMPF_INSIDE_VIEW},
    {CAMERA_C_LOOK_TO, 0,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "C LookTo", CAMPF_SCRIPTED},
    {CAMERA_C_LOCK, 0,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "C Lock", CAMPF_SCRIPTED},
    {CAMERA_C_DIALOG, 0,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "C Dialog", CAMPF_SCRIPTED},
    {CAMERA_C_RACING, CAMERA_C_BEHIND_HELLBOY,
        {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f}, "C Racing", 0},
};

// The car cameras' position and direction, filtered from frame to frame (PS2's names). One declaration of both, which
// VC6 gives one initializer: the original constructs four vectors before humansInDialog's, where ours has five. Which
// two of the five it declares together isn't known
// GLOBAL: GAME 0x6bdaf8
// oldPos
// GLOBAL: GAME 0x6bdaec
S_vector oldPos, oldDir;

// The on-foot camera's distance, filtered (PS2's name)
// GLOBAL: GAME 0x6bdadc
float oldDist;

// Where the player's eyes are and look, for the move into them (PS2's names)
// GLOBAL: GAME 0x6bdac8
S_vector camInPos;
// GLOBAL: GAME 0x6bdabc
S_vector camInDir;

// The point needLookFromEyes measures the player's head against (PS2's name)
// GLOBAL: GAME 0x6bdab0
S_vector camBehindPos;

// The race camera CAMERA_C_RACING shows (PS2's name)
// GLOBAL: GAME 0x6bdaac
G_RaceCamera *activeRaceCam;

// One of the dialog's humans (PS2 G_CameraDialog, 0x14 bytes on PC, PS2's 0x30 with its aligned vector; the members'
// names are ours): DialogStart gives them sides 1 and 2 in turn, and DialogLook's camera takes the side of the one of
// its two humans listed first
struct G_CameraDialog
{
    C_human *human;                     // 0x0
    S_vector unknown_4;                 // 0x4, zero: nothing reads it
    uint side;                          // 0x10, 1 or 2
};

// The dialog's humans, which DialogStart lists (PS2's name; PS2's is a gif::vector)
// GLOBAL: GAME 0x6bda9c
std::vector<G_CameraDialog> humansInDialog;

// The death camera's position and the point it looked at (PS2's names), and how far it has turned to the killer
// GLOBAL: GAME 0x6bda90
S_vector cameraInDeath;
// GLOBAL: GAME 0x6bda84
S_vector destInDeath;
// GLOBAL: GAME 0x6bda80
float interpInDeath;

// The mouse camera's last 30 movements: x, y and the time (PS2's names)
// GLOBAL: GAME 0x6bd918
float filteringBuffer[FILTERING_SIZE][3];

// The camera's sway, 0 to 2 (PS2's name)
// GLOBAL: GAME 0x6bdb04
float naklon = 0.0f;

// How far the camera has dropped with the player crouching, up to 0.7 (PS2's name, Czech: "drop into a squat")
// GLOBAL: GAME 0x6bdb08
float poklesVDrepu = 0.0f;

// PS2's name; Begin clears it for "C In"
// GLOBAL: GAME 0x6bdb0c
float rotInAct = 0.0f;

// PS2's name
// GLOBAL: GAME 0x6bdb10
float needLookFromEyes = 0.0f;

// How far the camera has moved into the player's eyes, 0 to 1 (PS2's name)
// GLOBAL: GAME 0x6bdb14
float faktorVOcich = 0.0f;

// The dialog camera's two humans (PS2's names; DialogLook sets them)
// GLOBAL: GAME 0x6bdb18
C_human *dialogLookFrom = NULL;
// GLOBAL: GAME 0x6bdb1c
C_human *dialogLookTo = NULL;

// The free look's angles: the turn, 0 to 2 pi, and the tilt, -1.5 to 1.5 (PS2's names)
// GLOBAL: GAME 0x6bdb20
float freeLookX = 0.0f;
// GLOBAL: GAME 0x6bdb24
float freeLookZ = 0.0f;

// The next entry of filteringBuffer (PS2's name)
// GLOBAL: GAME 0x6bdb28
uint filteringLastPos = 0;

// PS2's also reserves its vectors (3 and 15 entries)
// FUNCTION: GAME 0x5ecf90
G_Camera::G_Camera()
{
    Reset();
}

// FUNCTION: GAME 0x5ed000
G_Camera::~G_Camera()
{
}

// PS2's order: the pushed states cleared before and after the values, the camera the profile's where PS2 takes 1
// FUNCTION: GAME 0x5ed040
void G_Camera::Reset()
{
    camera = NULL;
    player = NULL;
    car = NULL;
    link = NULL;
    mode = mafiaLoadSave.GetSettings().camera;
    next_mode = mode;
    frozen = false;
    unknown_21 = false;
    inside_view = false;
    unknown_24 = 5.0f;
    tilt = 0.5f;
    look_around_want = 0.0f;
    look_around = 0.0f;
    swing = false;
    swing_frame = NULL;
    push_pop.clear();
    recoil = 0.0f;
    sniper_fov = 0.2f;
    params = cameraParams[0].values;
    free_look = false;
    push_pop.clear();
    needLookFromEyes = 0.0f;
}

// FUNCTION: GAME 0x5ed120
void G_Camera::GameDone()
{
    while (push_pop.size())
        PopMode(false);
}

// FUNCTION: GAME 0x5ed150
void G_Camera::SetCamera(I3D_camera *cam)
{
    End();
    camera = cam;
    Begin();
}

// FUNCTION: GAME 0x5ed170
void G_Camera::SetPlayer(C_human *human)
{
    End();
    player = human;
    Begin();
}

// PS2's order; on foot the profile's camera where PS2's takes CAMERA_P_BEHIND
// FUNCTION: GAME 0x5ed190
void G_Camera::SetCar(C_car *c)
{
    End();
    car = c;
    if (car)
        mode = mafiaLoadSave.GetSettings().car_camera;
    else
    {
        mode = mafiaLoadSave.GetSettings().camera;
        free_look = false;
    }
    Begin();
    mode_changed = true;
}

// The profile's camera where PS2's takes CAMERA_P_BEHIND
// FUNCTION: GAME 0x5ed1e0
void G_Camera::Link(I3D_frame *frm)
{
    link = frm;
    if (link)
        SetMode(CAMERA_C_RAILWAY_IN, true);
    else
        SetMode(mafiaLoadSave.GetSettings().camera, true);
}

// FUNCTION: GAME 0x5ed210
void G_Camera::SetSwing(bool on, float amount, I3D_frame *frm)
{
    swing = on;
    swing_amount = amount;
    swing_frame = frm;
    if (!swing && swing_frame)
    {
        act_mission->GetScene()->backdrop_sector->SetDir1(S_vector(0.0f, 0.0f, 1.0f), S_vector(0.0f, 1.0f, 0.0f));
        act_mission->GetScene()->backdrop_sector->Update();
        swing_frame->SetDir1(S_vector(0.0f, 0.0f, 1.0f), S_vector(0.0f, 1.0f, 0.0f));
        swing_frame->Update();
    }
}

// The PC's own: PS2's sets other angles, and none for a mission it looks the name of up
// FUNCTION: GAME 0x5ed330
void G_Camera::LookAround(int where)
{
    switch (where)
    {
    // From behind on the right the camera turns the short way, through the back
    case LOOK_LEFT:
        if (look_around > 0.5f)
            look_around -= 2.0f;
        look_around_want = -0.5f;
        break;
    case LOOK_AHEAD:
        look_around_want = 0.0f;
        break;
    case LOOK_RIGHT:
        if (look_around < -0.5f)
            look_around += 2.0f;
        look_around_want = 0.5f;
        break;
    // Behind, on the side the camera is turned to already
    case LOOK_BEHIND:
        if (look_around > 0.0f)
            look_around_want = 1.0f;
        else
            look_around_want = -1.0f;
        break;
    }
}

// FUNCTION: GAME 0x5ed3e0
bool G_Camera::LookFromEyes()
{
    return needLookFromEyes > 0.0f;
}

// PS2's without its test of a lock (0xa5) at the start and the car camera it sets again after Begin, for the car of
// the mission's player in a state of its own
// FUNCTION: GAME 0x5ed400
void G_Camera::SetMode(uint m, bool begin)
{
    if (m == CAMERA_NEXT && !next_mode)
        return;
    if (begin)
        End();
    if (m == CAMERA_NEXT)
        m = next_mode;
    if (m >= CAMERA_C_FIRST && m < CAMERA_C_END)
        mafiaLoadSave.GetSettings().car_camera = m;
    if (m >= CAMERA_P_FIRST && m < CAMERA_P_END)
        mafiaLoadSave.GetSettings().camera = m;
    mode = m;
    if (begin)
        Begin();
}

// Off, the profile's car camera as it is, where PS2's keeps it within the car cameras first
// FUNCTION: GAME 0x5ed460
void G_Camera::LezeDoToyoty(bool on)
{
    if (on)
    {
        if (mode != CAMERA_C_BEHIND_HELLBOY)
        {
            End();
            mode = CAMERA_C_BEHIND_HELLBOY;
            Begin();
            mode_changed = true;
        }
    }
    else if (mode != mafiaLoadSave.GetSettings().car_camera)
    {
        End();
        mode = mafiaLoadSave.GetSettings().car_camera;
        Begin();
        mode_changed = true;
    }
}

// The mouse camera stores its sine at 0x5f1893 and constructs the offset at 0x5f18d0.
// Read all three rounded components before adding them to the direction.
static inline S_vector &AddCameraOffset(S_vector &dir, const volatile S_vector &offset)
{
    dir.x += offset.x;
    dir.y += offset.y;
    dir.z += offset.z;
    return dir;
}

// The camera's frame, by its mode (the cameras' numbers, S_camera_params::id): PS2's cases in PS2's order. The car
// cameras and the on-foot ones each have a switch of their own; every case ends in the tail that clears mode_changed,
// which VC6 copies into the cases that end in a call. The S_vector constructors nested in the operators go out of line
// (0x402a30) once the inline budget runs out, from the car cameras on.
// FUNCTION: GAME 0x5ed4c0
void G_Camera::Tick(uint time)
{
    // Keep the vector constructors used for the position filter and side offsets out of line.
    VC6_LIMIT_INLINING(4);
    // The cases' shared vectors (PS2 keeps them at fixed places of its frame too): dir for the car cameras and on-foot
    // CAMERA_P_BEHIND and CAMERA_P_MOUSE, look for the car cameras' offset and the on-foot cameras' direction
    S_vector dir;
    S_vector look;
    // The camera entry's values, read from the start
    float *p = params;
    if (!camera)
        return;
    if (time > MAX_TICK_TIME)
        time = MAX_TICK_TIME;
    float dt = time / 1000.0f;
    // Two tests: one `if` fewer renumbers the blocks the statics' names carry (cameraDirUpDown's)
    if (mode == CAMERA_MENU && !frozen)
        return;
    if (frozen)
        return;
    if (!player)
        return;
    naklon += dt * 0.3f;
    if (naklon > 2.0f)
        naklon -= 2.0f;
    switch (mode)
    {
    // "C LookTo": at the frame SetLookTo gave
    case CAMERA_C_LOOK_TO:
        {
            I3D_frame *frm = look_to;
            if (!frm)
                return;
            if (!camera)
                return;
            camera->SetDir(frm->GetWorldPos() - camera->GetPos(), 0.0f);
            camera->Update();
        }
        return;
    // Round the player, a turn in about 31 seconds
    case CAMERA_ROUND:
        {
            static float rot = 0.0f;
            rot += time * 0.0002f;
            if (rot > 2 * PI)
                rot -= 2 * PI;
            (S_vector &)up = S_vector(0.0f, 1.0f, 0.0f);
            S_vector d;
            d.y = 0.0f;
            d.x = (float)sin(rot);
            d.z = (float)cos(rot);
            WantPos(player->GetPos() + S_vector(0.0f, 2.0f, 0.0f), player->GetPos() + S_vector(0.0f, 2.0f, 0.0f) - d, d,
                dt);
        }
        return;
    // The player's death: the camera stays where it was and turns to the killer's neck
    case CAMERA_DEATH:
        {
            if (!camera)
                return;
            if (!player)
                return;
            interpInDeath += dt;
            C_actor *killer = player->GetKiller();
            if (interpInDeath >= 0.0f && killer && killer->GetFrame())
            {
                S_vector target;
                // STRING: GAME 0x632640
                I3D_frame *frm = killer->GetFrame()->FindChildFrame("neck", ENUMF_ALL);
                if (frm)
                    target = frm->GetWorldPos();
                else
                    target = killer->GetFrame()->GetWorldPos() + S_vector(0.0f, 1.5f, 0.0f);
                if (interpInDeath < 1.0f)
                    target = destInDeath * (1.0f - interpInDeath) + target * interpInDeath;
                camera->SetPos(cameraInDeath);
                camera->SetDir(target - cameraInDeath, 0.0f);
                camera->Update();
                return;
            }
            I3D_frame *frm = player->GetFrame()->FindChildFrame("neck", ENUMF_ALL);
            if (!frm)
                return;
            camera->SetPos(cameraInDeath);
            camera->SetDir(frm->GetWorldPos() - cameraInDeath, 0.0f);
            camera->Update();
            destInDeath = cameraInDeath + camera->GetWorldDir();
        }
        return;
    case CAMERA_C_LOCK:
        return;
    }
    // Into the player's eyes while the camera comes close to his head
    if (flags & CAMPF_EYES)
    {
        needLookFromEyes -= dt;
        if (needLookFromEyes < 0.0f)
            needLookFromEyes = 0.0f;
        if (player && camera)
        {
            if ((player->GetPos() + S_vector(0.0f, EYE_HEIGHT - poklesVDrepu, 0.0f) - camBehindPos).Magnitude2() < 1.0f)
                needLookFromEyes = 0.25f;
        }
        if (needLookFromEyes > 0.0f)
        {
            if (faktorVOcich < 1.0f)
            {
                faktorVOcich += time * 0.002f;
                if (faktorVOcich > 1.0f)
                    faktorVOcich = 1.0f;
            }
        }
        else if (faktorVOcich > 0.0f)
        {
            faktorVOcich -= time * 0.002f;
            if (faktorVOcich < 0.0f)
                faktorVOcich = 0.0f;
        }
    }
    // LookAround's turn
    if (look_around_want != look_around)
    {
        if (look_around_want > look_around)
        {
            look_around += time * 0.008;
            if (look_around > look_around_want)
                look_around = look_around_want;
        }
        else
        {
            look_around -= time * 0.008;
            if (look_around < look_around_want)
                look_around = look_around_want;
        }
    }
    if (car)
    {
        if (frozen)
            return;
        if (car->IsVehicleUnstable())
        {
            if (faktorStability > 0.0f)
            {
                faktorStability -= time * 0.01f;
                if (faktorStability < 0.0f)
                    faktorStability = 0.0f;
            }
        }
        else if (faktorStability < 1.0f)
        {
            faktorStability += time * 0.003f;
            if (faktorStability > 1.0f)
                faktorStability = 1.0f;
        }
        if (mode_changed)
            faktorStability = 0.0f;
        switch (mode)
        {
        // "C Beh. Hellboy", "C Behind Emeth", "C Behind3": behind the car, turned by LookAround. The y of the
        // direction and the position and direction are filtered with the car's speed; WantPosCar puts the camera at
        // the point it looks at minus look.
        case CAMERA_C_BEHIND_HELLBOY:
        case CAMERA_C_BEHIND_EMETH:
        case CAMERA_C_BEHIND3:
            {
                static float oldDirY;
                float speed = car->GetSpeed() / 15.0f;
                float k = dt * 40.0f;
                // Two statements: VC6 multiplies a flat chain of the five factors by faktorStability first
                float f = k * p[CAMV_DIR_FILTER] * speed * speed;
                f *= faktorStability;
                if (f > 1.0f)
                    f = 1.0f;
                if (mode_changed)
                {
                    f = 1.0f;
                    oldDirY = 0.0f;
                }
                dir = car->GetDir() * (p[CAMV_C_HEADING] * 10.0f);
                if (!mode_changed && car->GetSpeed() > 0.001f)
                    dir += car->GetVelocity() * (p[CAMV_C_VELOCITY] * 10.0f) / car->GetSpeed();
                // At 0x5edfa4 the filter rounds 1 - f before multiplying the previous height.
                dir.y *= f;
                dir.y += (1.0f - f) * oldDirY;
                dir.y *= faktorStability;
                oldDirY = dir.y;
                dir.NormalizeZXY();
                float c = (float)cos(look_around * PI);
                float s = (float)sin(look_around * PI);
                dir *= p[CAMV_C_ALONG] * 20.0f;
                dir -= S_vector(0.0f, p[CAMV_C_DOWN] * 10.0f, 0.0f);
                S_vector pos;
                pos = -dir + S_vector(0.0f, p[CAMV_C_HEIGHT] * 10.0f, 0.0f);
                dir *= f;
                pos *= k * p[CAMV_POS_FILTER];
                dir += oldDir * (1.0f - f);
                pos += oldPos * (1.0f - k * p[CAMV_POS_FILTER]);
                oldPos = pos;
                oldDir = dir;
                dir.NormalizeZXY();
                dir *= p[CAMV_C_DISTANCE] * 10.0f;
                S_vector side(car->GetDir().z, 0.0f, -car->GetDir().x);
                side.Normalize();
                if (c >= 0.0f)
                {
                    look = dir * (1.0f - fabs(s));
                    look += side * p[CAMV_C_SIDE] * 10.0f * s;
                }
                else
                {
                    look = car->GetDir() * p[CAMV_C_SIDE] * 10.0f * (fabs(s) - 1.0f);
                    look += side * p[CAMV_C_SIDE] * 10.0f * s;
                }
                float max_y = -(car->GetVehicleSize(false).y - p[CAMV_C_HEIGHT] * 10.0f);
                if (look.y > max_y)
                    look.y = max_y;
                WantPosCar(car->GetVehiclePos() + S_vector(0.0f, p[CAMV_C_HEIGHT] * 10.0f, 0.0f), look);
            }
            break;
        // Only the heights of the direction and the position are filtered; the camera turns round the car with
        // LookAround
        case CAMERA_C_AROUND:
            {
                static float oldDirY;
                float speed = car->GetSpeed() / 15.0f;
                float t = dt * 40.0f;
                // Grouped: VC6 multiplies a flat chain of the factors by faktorStability first
                float k = (t * p[CAMV_DIR_FILTER] * speed * speed) * faktorStability;
                if (k > 1.0f)
                    k = 1.0f;
                if (mode_changed)
                {
                    k = 1.0f;
                    oldDirY = 0.0f;
                }
                dir = car->GetDir() * (p[CAMV_C_HEADING] * 10.0f);
                oldDirY = dir.y;
                dir.NormalizeSavedZXY();
                float angle = look_around * PI;
                float c = (float)cos(angle);
                float s = (float)sin(angle);
                S_vector perp(dir.z, 0.0f, -dir.x);
                dir *= c;
                dir += perp * s;
                dir *= p[CAMV_C_ALONG] * 20.0f;
                dir -= S_vector(0.0f, p[CAMV_C_DOWN] * 10.0f, 0.0f);
                S_vector pos;
                pos = -dir + S_vector(0.0f, p[CAMV_C_HEIGHT] * 10.0f, 0.0f);
                dir.y *= k;
                pos.y = (pos.y * t) * p[CAMV_POS_FILTER];
                dir.y += (1.0f - k) * oldDir.y;
                pos.y += (1.0f - t * p[CAMV_POS_FILTER]) * oldPos.y;
                oldDir = dir;
                oldPos = pos;
                dir.NormalizeZXY();
                dir *= p[CAMV_C_DISTANCE] * 10.0f;
                const S_vector &heading = car->GetDir();
                S_vector side(heading.z, 0.0f, -heading.x);
                side.Normalize();
                look = dir * (1.0f - fabs(s));
                look += p[CAMV_C_SIDE] * side * 10.0f * s;
                WantPosCar(car->world_pos + S_vector(0.0f, p[CAMV_C_HEIGHT] * 10.0f, 0.0f), look);
            }
            break;
        // As the three before, the direction turned towards the velocity at speed (forward or backward by velocity_angle)
        case CAMERA_C_BEHIND_HELLBOY_VELOCITY:
            {
                static float oldDirY;
                float s = car->GetSpeed() / 15.0f;
                float t = dt * 40.0f;
                float k = t * p[CAMV_DIR_FILTER] * s * s;
                k *= faktorStability;
                if (k > 1.0f)
                    k = 1.0f;
                if (mode_changed)
                {
                    k = 1.0f;
                    oldDirY = 0.0f;
                }
                dir = car->GetDir() * (p[CAMV_C_HEADING] * 10.0f);
                if (!mode_changed && car->GetSpeed() > 0.001f)
                    dir += car->GetVelocity() * (p[CAMV_C_VELOCITY] * 10.0f) / car->GetSpeed();
                // Three statements, as PS2's three stores
                dir.y *= k;
                dir.y += oldDirY * (1.0f - k);
                dir.y *= faktorStability;
                oldDirY = dir.y;
                dir.NormalizeZXY();
                if (s > 1.0f)
                    s = 1.0f;
                dir *= s;
                dir += car->GetDir() * (car->GetSpeed() > 0.4f ? (car->GetVelocityAngle() < PI / 2 ? 1 : -1) : 0.0f) *
                    (1.0f - s);
                dir.NormalizeZXY();
                float c = (float)cos(look_around * PI);
                float sn = (float)sin(look_around * PI);
                // PS2 computes it here and never reads it; VC6 drops it
                S_vector right0(dir.z, 0.0f, -dir.x);
                dir *= p[CAMV_C_ALONG] * 20.0f;
                dir -= S_vector(0.0f, p[CAMV_C_DOWN] * 10.0f, 0.0f);
                S_vector pos;
                pos = S_vector(0.0f, p[CAMV_C_HEIGHT] * 10.0f, 0.0f) + (-dir);
                dir *= k;
                pos *= t * p[CAMV_POS_FILTER];
                dir += oldDir * (1.0f - k);
                pos += oldPos * (1.0f - t * p[CAMV_POS_FILTER]);
                oldPos = pos;
                oldDir = dir;
                dir.NormalizeZXY();
                dir *= p[CAMV_C_DISTANCE] * 10.0f;
                S_vector right(car->GetDir().z, 0.0f, -car->GetDir().x);
                right.Normalize();
                if (c >= 0.0f)
                {
                    look = dir * (1.0f - fabs(sn));
                    look += right * p[CAMV_C_SIDE] * 10.0f * sn;
                }
                else
                {
                    look = car->GetDir() * p[CAMV_C_SIDE] * 10.0f * (fabs(sn) - 1.0f);
                    look += right * p[CAMV_C_SIDE] * 10.0f * sn;
                }
                float max_y = -(car->GetVehicleSize(false).y - p[CAMV_C_HEIGHT] * 10.0f);
                if (look.y > max_y)
                    look.y = max_y;
                WantPosCar(car->GetVehiclePos() + S_vector(0.0f, p[CAMV_C_HEIGHT] * 10.0f, 0.0f), look);
            }
            break;
        // "C Chase" (PS2's is another camera, with C_Vehicle::GetWheelCamPos; the PC's has C Over's code)
        case CAMERA_C_CHASE:
            dir = S_vector(sin(look_around * PI), 0.0f, cos(look_around * PI));
            camera->SetDir(dir, 0.0f);
            camera->Update();
            break;
        // "C In": at the driver's head, tilted by the wheels' vectors (filtered)
        case CAMERA_C_IN:
            {
                dir = S_vector(sin(look_around * PI), -0.03f, cos(look_around * PI));
                S_vector sum(car->GetWheels()[0]->tyre_force);
                for (int i = car->GetNumWheels() - 1; i > 0; i--)
                    sum += car->GetWheels()[i]->tyre_force;
                sum = sum.RotateByMatrix(car->GetInvModelMatrix(false));
                sum *= 3e-6f;
                // PS2's names and order: oldSpeed (guard init$2496) first, oldS (init$2499) second
                static S_vector oldSpeed;
                static S_vector oldS;
                sum *= 0.1f;
                sum += oldS * 0.9f;
                sum.y = 1.0f;
                dir.y += sum.z;
                camera->SetDir1(dir, sum);
                oldS = sum;
                sum.x = 0.0f;
                sum.y = 0.0f;
                camera->SetPos(car->GetHeadPos() - sum);
                camera->Update();
                oldSpeed = car->GetVelocity();
            }
            break;
        // "C Over" (PS2's goes on with g_collision::TestSphereB and SetMode(-1, true); the PC's doesn't)
        case CAMERA_C_OVER:
            dir = S_vector(sin(look_around * PI), 0.0f, cos(look_around * PI));
            camera->SetDir(dir, 0.0f);
            camera->Update();
            break;
        // 50 above the car, looking down
        case CAMERA_C_ABOVE:
            camera->SetPos(car->GetPos() + S_vector(0.0f, 50.0f, 0.0f));
            camera->SetDir1(S_vector(0.0f, -1.0f, 0.0f), car->GetDir());
            camera->Update();
            break;
        // "C Racing": from the race camera whose range of gates holds the car's last one (PS2 also ticks an
        // S_auto_hide_machine when it switches cameras; the PC doesn't)
        case CAMERA_C_RACING:
            {
                if (!race_cameras.size())
                    return;
                if (!activeRaceCam)
                    activeRaceCam = race_cameras[0];
                if (!CRacing)
                    return;
                int gate = -1;
                for (uint i = 0; i < CRacing->num_opponents; i++)
                {
                    if (CRacing->opponents[i]->car == car)
                    {
                        gate = CRacing->opponents[i]->gate->number;
                        break;
                    }
                }
                if (gate <= activeRaceCam->gate_from || gate > activeRaceCam->gate_to)
                {
                    for (uint j = 0; j < race_cameras.size(); j++)
                    {
                        if (gate > race_cameras[j]->gate_from && gate <= race_cameras[j]->gate_to)
                        {
                            activeRaceCam = race_cameras[j];
                            break;
                        }
                    }
                }
                S_vector pos = activeRaceCam->frame->GetWorldPos();
                S_vector d = car->GetPos() - pos;
                camera->SetPos(pos);
                camera->SetDir(d, 0.0f);
                camera->Update();
            }
            break;
        }
    }
    else
    {
        // The function's start tested it already
        if (!player)
            return;
        // The camera drops while the player crouches
        if (player->crouching)
        {
            poklesVDrepu += dt * 2.3f;
            if (poklesVDrepu > 0.7f)
                poklesVDrepu = 0.7f;
        }
        else
        {
            poklesVDrepu -= dt * 2.8f;
            if (poklesVDrepu < 0.0f)
                poklesVDrepu = 0.0f;
        }
        switch (mode)
        {
        // "C Dialog": beside the dialog's two humans, on the side dialogSide picks
        case CAMERA_C_DIALOG:
            {
                if (!camera)
                    break;
                if (!dialogLookFrom)
                    break;
                if (!dialogLookTo)
                    break;
                S_vector from = dialogLookFrom->GetPos() + S_vector(0.0f, 1.7f, 0.0f);
                S_vector to = dialogLookTo->GetPos() + S_vector(0.0f, 1.7f, 0.0f);
                S_vector axis;
                axis = to - from;
                axis.Normalize();
                S_vector side;
                side = S_vector(axis.z, 0.0f, -axis.x);
                side.Normalize();
                S_vector target = from * 0.7f + to * 0.3f;
                target = target * 0.5f + 0.5f * (from + axis * 0.5f);
                S_vector pos = from - axis * 0.3f + side * 0.5f * dialogSide + S_vector(0.0f, 0.3f, 0.0f);
                S_vector d;
                d = pos - target;
                camera->SetPos(pos);
                camera->SetDir(-d, 0.0f);
                camera->Update();
            }
            break;
        // "CP Sniper": along the player's direction tilted by tilt, swaying less while he crouches
        case CAMERA_CP_SNIPER:
            {
                static float kl = 0.0f;
                static float kl2 = 0.0f;
                kl += dt * 2.5f;
                kl2 += dt * 3.0f;
                if (kl > 2 * PI)
                    kl -= 2 * PI;
                if (kl2 > 2 * PI)
                    kl2 -= 2 * PI;
                look = player->GetDir();
                S_vector pos;
                pos = player->GetPos() + S_vector(0.0f, EYE_HEIGHT - poklesVDrepu, 0.0f);
                // Scale the sway for crouching before applying recoil (0x5f09e1).
                float amp = (float)(0.0015f * (1.0 - poklesVDrepu * 0.5)) * (1.0f + recoil * 2.0f);
                look.x += look.z * amp * (float)sin(kl2);
                look.z += look.x * amp * (float)sin(kl2);
                look *= (float)sin(tilt * PI);
                look.y = (float)cos(tilt * PI);
                look.y += amp * (float)sin(kl) * 2.0f;
                if (swing)
                {
                    float roll = (float)sin(naklon * PI) * swing_amount;
                    camera->SetPos(pos);
                    camera->SetDir1(look, S_vector(0.0f, 1.0f, roll));
                    camera->Update();
                    if (swing_frame)
                    {
                        act_mission->GetScene()->backdrop_sector->SetDir1(S_vector(0.0f, -roll, 1.0f),
                            S_vector(0.0f, 1.0f, roll));
                        act_mission->GetScene()->backdrop_sector->Update();
                        swing_frame->SetDir1(S_vector(0.0f, -roll, 1.0f), S_vector(0.0f, 1.0f, roll));
                        swing_frame->Update();
                    }
                }
                else
                {
                    camera->SetPos(pos);
                    camera->SetDir(look, 0.0f);
                    camera->Update();
                }
            }
            break;
        // "P In": from the player's neck, or above his position without one; then as the sniper camera without the
        // sway
        case CAMERA_P_IN:
            {
                I3D_frame *frm = player->frame->FindChildFrame("neck", ENUMF_ALL);
                if (!frm)
                    look = player->GetDir();
                else
                    look = frm->GetWorldDirYZX();
                S_vector pos;
                if (!frm)
                    pos = player->GetPos() + S_vector(0.0f, 1.75f, 0.0f);
                else
                    pos = frm->GetWorldPos() + S_vector(0.0f, 0.2f, 0.0f);
                look *= (float)sin(tilt * PI);
                look.y = (float)cos(tilt * PI);
                if (swing)
                {
                    float roll = (float)sin(naklon * PI) * swing_amount;
                    camera->SetPos(pos);
                    camera->SetDir1(look, S_vector(0.0f, 1.0f, roll));
                    camera->Update();
                    if (swing_frame)
                    {
                        act_mission->GetScene()->backdrop_sector->SetDir1(S_vector(0.0f, -roll, 1.0f),
                            S_vector(0.0f, 1.0f, roll));
                        act_mission->GetScene()->backdrop_sector->Update();
                        swing_frame->SetDir1(S_vector(0.0f, -roll, 1.0f), S_vector(0.0f, 1.0f, roll));
                        swing_frame->Update();
                    }
                }
                else
                {
                    camera->SetPos(pos);
                    camera->SetDir(look, 0.0f);
                    camera->Update();
                }
            }
            break;
        // "C RailwayIn": above the frame's position, along the player's direction tilted by tilt
        case CAMERA_C_RAILWAY_IN:
            {
                look = player->GetDir();
                S_vector pos = player->frame->GetPos() + S_vector(0.0f, 1.85f, 0.0f);
                look *= (float)sin(tilt * PI);
                look.y = (float)cos(tilt * PI);
                camera->SetDir(look, 0.0f);
                camera->SetPos(pos);
                camera->Update();
            }
            break;
        // "P Behind" (camera 23): C RailwayIn lower
        case CAMERA_P_BEHIND_TRUCK:
            {
                look = player->GetDir();
                S_vector pos = player->frame->GetPos() + S_vector(0.0f, 1.45f, 0.0f);
                look *= (float)sin(tilt * PI);
                look.y = (float)cos(tilt * PI);
                camera->SetDir(look, 0.0f);
                camera->SetPos(pos);
                camera->Update();
            }
            break;
        // "P Behind": behind and above the player, along his direction tilted by tilt; the eyes' position and
        // direction for the move into the head
        case CAMERA_P_BEHIND:
            {
                (S_vector &)up = S_vector(0.0f, 1.0f, 0.0f);
                float s = (float)sin(tilt * PI);
                float c = (float)cos(tilt * PI);
                dir = player->GetDir();
                S_vector target = dir * (p[CAMV_P_AHEAD] * 10.0f - 5.0f) +
                    S_vector(0.0f, p[CAMV_P_HEIGHT] * 5.0f - poklesVDrepu, 0.0f);
                S_vector behind = target + dir * c * p[CAMV_P_BEHIND] * -5.0f +
                    S_vector(0.0f, s * p[CAMV_P_ABOVE] * 5.0f, 0.0f);
                S_vector d = dir * s;
                d.y = c;
                S_vector eye = behind + d * (p[CAMV_P_ALONG] * 10.0f - 5.0f);
                I3D_frame *neck = player->GetFrame()->FindChildFrame("neck", ENUMF_ALL);
                camInDir = player->GetDir();
                if (!neck)
                    camInPos = player->GetPos() + S_vector(0.0f, EYE_HEIGHT, 0.0f);
                else
                    camInPos = neck->GetWorldPos() + S_vector(0.0f, 0.2f, 0.0f);
                camInDir *= (float)sin(tilt * PI);
                camInDir.y = (float)cos(tilt * PI);
                WantPos(target + player->GetPos(), eye + player->GetPos(), d, dt);
            }
            break;
        // P Behind turned by the mouse: its last FILTERING_SIZE movements averaged with weights that fall with their age
        // turn cameraDirRot and tilt cameraDirUpDown; the player turns with the camera
        case CAMERA_P_MOUSE:
            {
                static float cameraDirRot = 0.0f;
                static float cameraDirUpDown = 0.0f;
                filteringBuffer[filteringLastPos][0] = (float)igraph->Mouse_rx();
                filteringBuffer[filteringLastPos][1] = (float)igraph->Mouse_ry();
                filteringBuffer[filteringLastPos][2] = time / 1000.0f;
                filteringLastPos++;
                if (filteringLastPos >= FILTERING_SIZE)
                    filteringLastPos = 0;
                float sumX = 0.0f, sumY = 0.0f, sumTime = 0.0f, weight = 1.0f, sumWeight = 0.0f;
                int i = filteringLastPos - 1;
                while (i-- != filteringLastPos)
                {
                    if (i < 0)
                        i = FILTERING_SIZE - 1;
                    sumX += weight * filteringBuffer[i][0];
                    sumY += weight * filteringBuffer[i][1];
                    sumTime += filteringBuffer[i][2];
                    sumWeight += weight;
                    weight *= (float)pow(mafiaLoadSave.GetSettings().mouse_filter_base,
                        mafiaLoadSave.GetSettings().mouse_filter_rate * sumTime * 100.0f);
                }
                cameraDirRot += (sumX / sumWeight) * mafiaLoadSave.GetSettings().aiming_sensitivity_x * 0.02f;
                cameraDirUpDown += (sumY / sumWeight) * mafiaLoadSave.GetSettings().aiming_sensitivity_y * 0.007f;
                if (cameraDirRot > 2 * PI)
                    cameraDirRot -= 2 * PI;
                if (cameraDirRot < 0.0f)
                    cameraDirRot += 2 * PI;
                if (cameraDirUpDown > 0.99f)
                    cameraDirUpDown = 0.99f;
                if (cameraDirUpDown < 0.01f)
                    cameraDirUpDown = 0.01f;
                (S_vector &)up = S_vector(0.0f, 1.0f, 0.0f);
                float s = (float)sin(cameraDirUpDown * PI);
                float c = (float)cos(cameraDirUpDown * PI);
                dir = S_vector((float)sin(cameraDirRot), 0.0f, (float)cos(cameraDirRot));
                S_vector side(dir.z, 0.0f, -dir.x);
                dir *= (float)cos(look_around * PI);
                const volatile float turn = (float)sin(look_around * PI);
                S_vector offset = side * (float)turn;
                AddCameraOffset(dir, offset);
                S_vector target;
                target = dir * (p[CAMV_P_AHEAD] * 10.0f - 5.0f) +
                    S_vector(0.0f, p[CAMV_P_HEIGHT] * 5.0f - poklesVDrepu, 0.0f);
                S_vector behind = target + dir * c * p[CAMV_P_BEHIND] * -5.0f +
                    S_vector(0.0f, s * p[CAMV_P_ABOVE] * 5.0f, 0.0f);
                S_vector d = dir * s;
                d.y = c;
                S_vector eye = behind + d * (p[CAMV_P_ALONG] * 10.0f - 5.0f);
                I3D_frame *neck = player->GetFrame()->FindChildFrame("neck", ENUMF_ALL);
                camInDir = S_vector((float)sin(cameraDirRot), 0.0f, (float)cos(cameraDirRot));
                if (!neck)
                    camInPos = player->GetPos() + S_vector(0.0f, EYE_HEIGHT, 0.0f);
                else
                    camInPos = neck->GetWorldPos() + S_vector(0.0f, 0.2f, 0.0f);
                camInDir *= (float)sin(tilt * PI);
                camInDir.y = (float)cos(tilt * PI);
                mode_changed = true;
                WantPos(target + player->GetPos(), eye + player->GetPos(), d, dt);
                // The original inlines I3D_frame::GetDir at this one site (the MAT_VALID test, the out-of-line
                // S_quat::Normalize/SetRot3 calls, and, in the valid branch, the inlined row normalize), while this
                // TU's budget leaves a plain `camera->GetDir()` out of line; the body is written here to get the
                // original's split.
                I3D_frame *camf = camera;
                S_vector cam_dir;
                if (!(camf->m_FrmFlags & FRMFLAGS_MAT_VALID))
                {
                    camf->m_FrmFlags |= FRMFLAGS_MAT_VALID;
                    camf->m_Rot.Normalize();
                    camf->m_LocalMatrix.SetRot3(camf->m_Rot);
                    cam_dir = camf->m_LocalMatrix(2);
                }
                else
                {
                    cam_dir = camf->m_LocalMatrix(2);
                    cam_dir.NormalizeStepwise();
                }
                cam_dir.y = 0.0f;
                cam_dir.Normalize();
                player->dir = cam_dir;
            }
            break;
        }
    }
    mode_changed = false;
}

// Puts the camera at target - look, or where the collision test from target back along look stops short of it, and
// turns it along look, or with free_look lets the player look around (PS2 name; PS2 scales look.y by a third
// argument where the PC keeps look.y at -5 or more). The car cameras of Tick call it last.
// FUNCTION: GAME 0x5f2100
void G_Camera::WantPosCar(const S_vector &target, const S_vector &look)
{
    S_vector dir = look;
    if (dir.y < -5.0f)
        dir *= -5.0f / dir.y;
    // Assigned, not initialized: the original computes it into a temporary and copies it (PS2 the same)
    S_vector pos;
    pos = target - dir;
    gifCollision.TestSphereB(target, -dir, 0.35f, &pos, NULL, COLF_ALL, 0);
    camera->SetPos(pos);
    if (free_look)
    {
        dir.Normalize();
        // Both assigned too: initialized, VC6 builds them in place and the frame shrinks by 8 bytes
        S_vector right;
        right = dir.Cross(car->GetModelUp());
        right.Normalize();
        S_vector up;
        up = right.Cross(dir);
        FreeLookBase(controls.GetValue(CTRL_AIM, 0), controls.GetValue(CTRL_AIM + CTRL_SECONDARY, 0), dir, up, right);
    }
    else
        camera->SetDir(dir, 0.0f);
    camera->Update();
}

// The camera on foot (PS2 name): from pos stepped along look, pushed out of the walls, as an offset from target
// blended with last frame's (oldPos, oldDir, oldDist), then placed at target plus the offset (camBehindPos) blended
// towards camInPos, swung or not, and turned along look (or by the mouse's free look)
// FUNCTION: GAME 0x5f2580
void G_Camera::WantPos(const S_vector &target, const S_vector &pos, const S_vector &look, float time)
{
    S_vector mid = pos + look * 2.0f;
    float dist = 1.0f;
    mid *= 0.5f;
    mid += target * 0.5f;
    S_vector front = pos + look * 0.33f;
    // Unused (PS2 computes it too)
    S_vector delta = front - mid;
    // PC only, as the 1.6 (PS2 1.4): PS2 tests from the head always
    if (look.y < 0.0f)
    {
        S_vector head = player->GetWorldPos() + S_vector(0.0f, 1.6f, 0.0f);
        gifCollision.TestSphereB(head, mid - head, 0.29f, &mid, NULL, DYNCOLLF_UPPER | DYNCOLLF_HUMAN,
            COLF2_SEE_THROUGH);
    }
    gifCollision.TestSphereB(mid, front - mid, 0.29f, &front, NULL, DYNCOLLF_UPPER | DYNCOLLF_HUMAN,
        COLF2_SEE_THROUGH);
    // PS2's also goes back along look (- look * 0.05f), with COLF2_SEE_THROUGH for the last flags, and PS2 tests
    // from the head to camInPos after it
    S_vector cam_pos = front + S_vector(0.0f, 0.1f, 0.0f);
    gifCollision.TestSphereB(front, cam_pos - front, 0.29f, &cam_pos, NULL, COLF_ALL, 0);
    S_vector dir = look;
    cam_pos -= target;
    // Read once, before the test, into a register of its own (edi, look's), PS2 the same (s1): a local
    float *p = params;
    // PS2 also skips it while mafiaIndicators has its 0x20
    if (!mode_changed)
    {
        time *= 40.0f;
        if (time > 1.0f)
            time = 1.0f;
        dir *= p[CAMV_DIR_FILTER] * time;
        cam_pos *= p[CAMV_POS_FILTER] * time;
        dir += oldDir * (1.0f - p[CAMV_DIR_FILTER] * time);
        cam_pos += oldPos * (1.0f - p[CAMV_POS_FILTER] * time);
        // PS2's square (mul.s $f20, $f20, $f20); dist is 1 here, so VC6 folds it to p[CAMV_DIR_FILTER] + oldDist * (1 -
        // p[CAMV_DIR_FILTER])
        dist = dist * dist * p[CAMV_DIR_FILTER] + oldDist * (1.0f - p[CAMV_DIR_FILTER]);
    }
    if (!frozen)
    {
        if (swing)
        {
            // The blend reads the sum's temporary, not camBehindPos (the other branch and PS2 read the global): VC6
            // drops behind. The product's temporary shares the sum's slot only with S_vector's copies compiled first
            // (the math header first, at the file's top)
            S_vector behind = camBehindPos = cam_pos + target;
            S_vector pp = behind * (1.0f - faktorVOcich) + camInPos * faktorVOcich;
            S_vector d = player->GetDir();
            // Direct initialization: with = S_vector(...) the second argument of swing_frame's SetDir1 goes out of line
            S_vector side(d.x, 1.0f, d.z);
            camera->SetPos(pp + side * recoil * 0.2f);
            float roll = swing_amount * (float)sin(naklon * PI);
            camera->SetDir1(dir, S_vector(0.0f, 1.0f, roll));
            camera->Update();
            if (swing_frame)
            {
                act_mission->GetScene()->backdrop_sector->SetDir1(S_vector(0.0f, -roll, 1.0f), S_vector(0.0f, 1.0f, roll));
                act_mission->GetScene()->backdrop_sector->Update();
                swing_frame->SetDir1(S_vector(0.0f, -roll, 1.0f), S_vector(0.0f, 1.0f, roll));
                swing_frame->Update();
            }
        }
        else
        {
            // The operators and SetPos out of line (the budget); side is unused here, but its constructor is a call
            camBehindPos = cam_pos + target;
            S_vector pp = camBehindPos * (1.0f - faktorVOcich) + camInPos * faktorVOcich;
            S_vector d = player->GetDir();
            S_vector side(d.x, 1.0f, d.z);
            camera->SetPos(pp);
            if (free_look)
                FreeLook(controls.GetValue(CTRL_AIM, 0), controls.GetValue(CTRL_AIM + CTRL_SECONDARY, 0));
            else
                camera->SetDir(dir, 0.0f);
            camera->Update();
        }
    }
    oldPos = cam_pos;
    oldDir = dir;
    oldDist = dist;
}

// PS2's cases in PS2's order, two of them (C Over, C In) as PS2's; "C Chase" places the camera between the first two
// wheels where PS2's in-cockpit case does, without PS2's test, and the death camera links the camera to the scene
// without PS2's test for a wall behind it. The railway and truck views share a parent frame. The death camera
// falls through to the scene link after saving its position and direction.
// FUNCTION: GAME 0x5f2ea0
void G_Camera::Begin()
{
    if (!camera)
        return;
    next_mode = 0;
    int i;
    for (i = 0; i < NUM_CAMERAS; i++)
    {
        if (cameraParams[i].id == mode)
        {
            params = cameraParams[i].values;
            flags = cameraParams[i].flags;
            inside_view = (flags & CAMPF_INSIDE_VIEW) != 0;
            next_mode = cameraParams[i].next;
            if (car && car->frame)
            {
                car->frame->SetOn(!(flags & CAMPF_HIDE_CAR));
                car->hidden_by_camera = (flags & CAMPF_HIDE_CAR) != 0;
            }
            if (!(flags & CAMPF_EYES))
            {
                if (player && player->GetType() == ACTOR_PLAYER)
                    ((C_player *)player)->FadeReset();
                needLookFromEyes = 0.0f;
            }
            break;
        }
    }
    if (i >= NUM_CAMERAS)
    {
        if (player && player->GetType() == ACTOR_PLAYER)
            ((C_player *)player)->FadeReset();
        needLookFromEyes = 0.0f;
    }
    switch (mode)
    {
    case CAMERA_C_OVER:
        if (car)
        {
            camera->LinkTo(car->GetFrame(), 0);
            camera->SetPos(car->GetWheelCamPos(0, S_vector(0.5f, 0.0f, -1.0f)));
            camera->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
        }
        break;
    case CAMERA_C_IN:
        if (car)
        {
            camera->LinkTo(car->GetFrame(), 0);
            camera->SetPos(car->GetHeadPos());
            camera->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
        }
        rotInAct = 0.0f;
        break;
    case CAMERA_C_CHASE:
        if (car)
        {
            camera->LinkTo(car->GetFrame(), 0);
            camera->SetPos((car->GetWheelCamPos(0, S_vector(0.0f, 0.0f, 0.0f)) +
                car->GetWheelCamPos(1, S_vector(0.0f, 0.0f, 0.0f))) * 0.5f + S_vector(0.0f, 0.2f, 0.0f));
            camera->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
        }
        break;
    case CAMERA_C_RAILWAY_IN:
    case CAMERA_P_BEHIND_TRUCK:
        camera->LinkTo(link, I3DLINK_UPDMATRIX);
        break;
    case CAMERA_CP_SNIPER:
        mafiaIndicators.RemoveFlags(INDF_CROSSHAIR);
        mafiaIndicators.AddFlags(INDF_SNIPER);
        break;
    case CAMERA_DEATH:
        cameraInDeath = camera->GetWorldPos();
        interpInDeath = -1.0f;
        destInDeath = cameraInDeath + camera->GetWorldDir();
        // fall through
    default:
        camera->LinkTo(act_mission->GetScene()->GetPrimarySector(), I3DLINK_UPDMATRIX);
    }
    camera->Update();
    mode_changed = true;
}

// PS2's without its car's frame test (and an empty loop PS2 has at the start)
// FUNCTION: GAME 0x5f3450
void G_Camera::End()
{
    if (!camera)
        return;
    switch (mode)
    {
    case CAMERA_CP_SNIPER:
        mafiaIndicators.show_flags &= ~INDF_SNIPER;
        mafiaIndicators.show_flags |= INDF_CROSSHAIR;
        break;
    case CAMERA_C_RAILWAY_IN:
        camera->LinkTo(act_mission->GetScene()->GetPrimarySector(), I3DLINK_UPDMATRIX);
        break;
    case CAMERA_P_BEHIND_TRUCK:
        camera->LinkTo(act_mission->GetScene()->GetPrimarySector(), I3DLINK_UPDMATRIX);
        break;
    }
    camera->Update();
    if (car)
    {
        car->GetFrame()->SetOn(true);
        car->SetHiddenByCamera(false);
    }
}

// The free look's angles start again from 0 when it turns on; with behind, the car cameras from "C Chase" on go back
// to "C Beh. Hellboy" (PS2's tests in PS2's order)
// FUNCTION: GAME 0x5f34c0
void G_Camera::EnableFreeLook(bool on, bool behind)
{
    if (!free_look)
    {
        freeLookX = 0.0f;
        freeLookZ = 0.0f;
    }
    free_look = on;
    if (behind && mode > CAMERA_C_BEHIND_HELLBOY && mode < CAMERA_C_END && mode >= CAMERA_C_CHASE)
        SetMode(CAMERA_C_BEHIND_HELLBOY, true);
}

// The mouse's free look (PS2 name): turns the camera by the mouse's movement (PS2's 800 steps of pi / 500 per unit),
// times the profile's sensitivity and inverted with it (PS2 has neither), up and down to just short of straight.
// VC6's choices it hangs on: dy as an if/else (a ?: of the two factors loads the factor first, and keeps dy
// in ebp, this spilled), z's square first under the sqrt (VC6 computes the left term last), and the last two products
// in double (with (float) casts on sin and cos the last one doesn't pop r)
// FUNCTION: GAME 0x5f3520
void G_Camera::FreeLook(float x, float y)
{
    int dx = (int)(mafiaLoadSave.GetSettings().aiming_sensitivity_x * x * 800.0f);
    int dy;
    if (mafiaLoadSave.GetSettings().mouse_inverted)
        dy = (int)(mafiaLoadSave.GetSettings().aiming_sensitivity_y * y * -800.0f);
    else
        dy = (int)(mafiaLoadSave.GetSettings().aiming_sensitivity_y * y * 800.0f);
    if (dx || dy)
    {
        S_vector dir = camera->GetDir();
        S_vector new_dir = dir;
        float r = (float)sqrt(dir.z * dir.z + dir.x * dir.x);
        float a = (float)atan2(-dir.x, dir.z);
        if (dx)
            a -= dx * PI / 500.0f;
        if (dy)
        {
            float b = (float)atan2(dir.y, r);
            b -= dy * PI / 500.0f;
            if (b > PI)
                b -= PI / 2.0f;
            // Just short of straight up and down: the original's constant (1.5676548f) is this product folded (PI *
            // 0.499f folds to it too; PS2 has the literal)
            b = Max(-(PI / 2 * 0.998f), Min(PI / 2 * 0.998f, b));
            new_dir.y = (float)sin(b);
            r = (float)cos(b);
        }
        new_dir.x = r * -sin(a);
        new_dir.z = r * cos(a);
        camera->SetDir(new_dir, 0.0f);
    }
    camera->Update();
}

// Turns the camera from dir by the free look's angles, which x and y (the controls' values) turn first unless a menu
// runs: the yaw kept within 0 to 2 pi, the pitch within +-1.5 (PS2 name; PS2's turns by 3 x and 2 y, without the
// profile's sensitivities and the inverted mouse). up and right are unused, on PS2 too.
// FUNCTION: GAME 0x5f3810
void G_Camera::FreeLookBase(float x, float y, S_vector &dir, S_vector &up, S_vector &right)
{
    if (!(mafiaIndicators.GetShowFlags() & INDF_MENU))
    {
        // PS2's factor order; any order compiles alike. Each branch's update is hoisted above the branch.
        if (x < 0.0f)
        {
            freeLookX -= 3.0f * x * mafiaLoadSave.GetSettings().aiming_sensitivity_x;
            if (freeLookX > 2 * PI)
                freeLookX -= 2 * PI;
        }
        else
        {
            freeLookX -= 3.0f * x * mafiaLoadSave.GetSettings().aiming_sensitivity_x;
            if (freeLookX < 0.0f)
                freeLookX += 2 * PI;
        }
        if (mafiaLoadSave.GetSettings().mouse_inverted)
        {
            if (y > 0.0f)
            {
                freeLookZ += 2.0f * y * mafiaLoadSave.GetSettings().aiming_sensitivity_y;
                if (freeLookZ > 1.5f)
                    freeLookZ = 1.5f;
            }
            else
            {
                freeLookZ += 2.0f * y * mafiaLoadSave.GetSettings().aiming_sensitivity_y;
                if (freeLookZ < -1.5f)
                    freeLookZ = -1.5f;
            }
        }
        else
        {
            if (y < 0.0f)
            {
                freeLookZ -= 2.0f * y * mafiaLoadSave.GetSettings().aiming_sensitivity_y;
                if (freeLookZ > 1.5f)
                    freeLookZ = 1.5f;
            }
            else
            {
                freeLookZ -= 2.0f * y * mafiaLoadSave.GetSettings().aiming_sensitivity_y;
                if (freeLookZ < -1.5f)
                    freeLookZ = -1.5f;
            }
        }
    }
    float yaw = (float)atan2(dir.x, dir.z) - freeLookX;
    float pitch = (float)asin(dir.y) + freeLookZ;
    float sy = (float)sin(yaw);
    float sp = (float)sin(pitch);
    float cy = (float)cos(yaw);
    float cp = (float)cos(pitch);
    // Assigned from temporaries, as in WantPosCar (initialized, the frame is 0xc bytes smaller); PS2 copies them too
    S_vector d, u;
    d = S_vector(sy * cp, sp, cy * cp);
    u = S_vector(-sy * sp, cp, -cy * sp);
    camera->SetDir1(d, u);
    camera->Update();
}

// FUNCTION: GAME 0x5f39f0
void G_Camera::LockAt(const S_vector &pos, const S_vector &dir)
{
    if (mode != CAMERA_C_LOCK)
    {
        PushMode();
        SetMode(CAMERA_C_LOCK, true);
    }
    if (camera)
    {
        camera->SetPos(pos);
        camera->SetDir(dir, 0.0f);
        camera->Update();
    }
}

// PS2's, the vectors declared first and then assigned, as there (initialized, VC6 constructs them in place)
// FUNCTION: GAME 0x5f3a70
void G_Camera::CumNaNe(C_human *from, C_human *to)
{
    if (mode != CAMERA_C_LOCK)
    {
        PushMode();
        SetMode(CAMERA_C_LOCK, true);
    }
    if (!camera)
        return;
    S_vector a, b, mid, pos;
    a = from->GetWorldPos() + S_vector(0.0f, 0.75f, 0.0f);
    b = to->GetWorldPos() + S_vector(0.0f, 0.75f, 0.0f);
    mid = (a + b) * 0.5f;
    // 1.55 up and four times the pair's distance away, beside it on one side, then on the other, then beyond from,
    // else beyond to (untested): the first a sphere from mid reaches without a hit
    pos = S_vector(0.0f, 1.0f, 0.0f).Cross(b - a) * 4.0f + mid + S_vector(0.0f, 1.55f, 0.0f);
    if (gifCollision.TestSphereB(mid, pos - mid, 0.2f, NULL, NULL, DYNCOLLF_HUMAN, 0))
    {
        pos = (b - a).Cross(S_vector(0.0f, 1.0f, 0.0f)) * 4.0f + mid + S_vector(0.0f, 1.55f, 0.0f);
        if (gifCollision.TestSphereB(mid, pos - mid, 0.2f, NULL, NULL, DYNCOLLF_HUMAN, 0))
        {
            pos = (a - b) * 4.0f + mid + S_vector(0.0f, 1.55f, 0.0f);
            if (gifCollision.TestSphereB(mid, pos - mid, 0.2f, NULL, NULL, DYNCOLLF_HUMAN, 0))
                pos = (b - a) * 4.0f + mid + S_vector(0.0f, 1.55f, 0.0f);
        }
    }
    camera->SetPos(pos);
    camera->SetDir(mid - pos, 0.0f);
    mafiaIndicators.SetCameraFOV(camera, PI / 4);
    camera->Update();
}

// FUNCTION: GAME 0x5f3fd0
void G_Camera::Unlock(bool clear)
{
    if (mode == CAMERA_C_LOCK)
        PopMode(clear);
}

// PS2's push_back, which VC6 inlines here whole
// FUNCTION: GAME 0x5f3ff0
void G_Camera::PushMode()
{
    if (!camera)
        return;
    G_CameraPushPop pp;
    pp.mode = mode;
    pp.fov = camera->GetFOV();
    camera->GetRange(pp.ncp, pp.fcp);
    push_pop.push_back(pp);
}

// FUNCTION: GAME 0x5f4220
void G_Camera::PopMode(bool clear)
{
    if (!push_pop.size())
        return;
    SetMode(push_pop.back().mode, true);
    if (camera)
    {
        camera->SetFOV(push_pop.back().fov);
        camera->SetRange(push_pop.back().ncp, push_pop.back().fcp);
        camera->Update();
    }
    if (clear)
        mode_changed = false;
    push_pop.pop_back();
}

// The side is the side of whichever of the two humans DialogStart listed first, 1 for side 1, turned round for to's
// FUNCTION: GAME 0x5f42e0
void G_Camera::DialogLook(C_human *from, C_human *to)
{
    if (mode == CAMERA_C_RAILWAY_IN)
        return;
    dialogLookFrom = from;
    dialogLookTo = to;
    G_CameraDialog *d_to = NULL, *d_from = NULL;
    for (G_CameraDialog *d = humansInDialog.begin(); d < humansInDialog.end(); d++)
    {
        if (d->human == from)
            d_from = d;
        if (d->human == to)
            d_to = d;
    }
    if (d_from < d_to)
    {
        if (d_from && d_from->side > 1)
            dialogSide = -1.0f;
        else
            dialogSide = 1.0f;
    }
    else if (d_to && d_to->side > 1)
        dialogSide = 1.0f;
    else
        dialogSide = -1.0f;
}

// PS2's without its reserve of 8 for an empty list
// FUNCTION: GAME 0x5f4370
void G_Camera::DialogStart(C_human **humans, uint count)
{
    if (mode == CAMERA_C_RAILWAY_IN)
        return;
    PushMode();
    SetMode(CAMERA_C_DIALOG, true);
    dialogLookFrom = NULL;
    dialogLookTo = NULL;
    bool first = true;
    humansInDialog.clear();
    for (uint i = 0; i < count; i++)
    {
        G_CameraDialog d;
        d.human = humans[i];
        d.unknown_4 = S_vector(0.0f, 0.0f, 0.0f);
        d.side = first ? 1 : 2;
        humansInDialog.push_back(d);
        first = !first;
    }
}

// PS2's clears the list too
// FUNCTION: GAME 0x5f4650
void G_Camera::DialogStop()
{
    if (mode == CAMERA_C_RAILWAY_IN)
        return;
    camera->Update();
    PopMode(false);
    dialogLookFrom = NULL;
    dialogLookTo = NULL;
}

// FUNCTION: GAME 0x5f4690
bool G_Camera::IsInDialog()
{
    return mode == CAMERA_C_DIALOG;
}

// FUNCTION: GAME 0x5f46a0
void G_Camera::AddRaceCamera(G_RaceCamera *rc)
{
    if (!rc)
        return;
    for (G_RaceCamera **it = race_cameras.begin(); it < race_cameras.end(); it++)
    {
        if (*it == rc)
            return;
    }
    race_cameras.push_back(rc);
}

// FUNCTION: GAME 0x5f4870
void G_Camera::RemoveRaceCamera(G_RaceCamera *rc)
{
    if (activeRaceCam == rc)
        activeRaceCam = NULL;
    for (G_RaceCamera **it = race_cameras.begin(); it < race_cameras.end(); it++)
    {
        if (*it == rc)
        {
            race_cameras.erase(it);
            return;
        }
    }
}

// Each race camera takes the gates of the circuit's race camera nearest to it; the one between the last gate and the
// first shows the gates up to the first (from -1 to 0)
// FUNCTION: GAME 0x5f48d0
void G_Camera::InitRaceCameras()
{
    std::vector<S_circuit_race_cam *> &cams = CRacing->GetCurrentCircuit()->GetRaceCams();
    for (G_RaceCamera **it = race_cameras.begin(); it < race_cameras.end(); it++)
    {
        float best = FLT_MAX;
        for (S_circuit_race_cam **rc = cams.begin(); rc < cams.end(); rc++)
        {
            float dist = ((*it)->frame->GetPos() - (*rc)->node->GetPos()).Magnitude2();
            if (dist < best)
            {
                best = dist;
                if (!(*rc)->gate_from->GetNumber() &&
                    (*rc)->gate_to->GetNumber() == CRacing->GetCurrentCircuit()->GetGates().size() - 1)
                {
                    (*it)->gate_from = -1;
                    (*it)->gate_to = 0;
                }
                else
                {
                    (*it)->gate_from = (*rc)->gate_from->GetNumber();
                    (*it)->gate_to = (*rc)->gate_to->GetNumber();
                }
            }
        }
    }
}

// FUNCTION: GAME 0x5f4a00
void G_Camera::SetLookTo(S_vector pos, I3D_frame *frm)
{
    look_to = frm;
    SetMode(CAMERA_C_LOOK_TO, true);
    if (camera)
    {
        camera->SetPos(pos);
        camera->Update();
    }
}

// FUNCTION: GAME 0x5f4a70
void G_Camera::SetSniperFov(float fov)
{
    sniper_fov = fov;
    if (mode == CAMERA_CP_SNIPER)
    {
        mafiaIndicators.SetCameraFOV(camera, fov);
        camera->Update();
    }
}

// FUNCTION: GAME 0x5f4ab0
void G_Camera::SetSniperMode(bool on)
{
    if (on)
    {
        if (mode != CAMERA_CP_SNIPER)
        {
            PushMode();
            SetMode(CAMERA_CP_SNIPER, true);
        }
    }
    else if (mode == CAMERA_CP_SNIPER)
        PopMode(false);
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x5ece70
// $E37

// SYNTHETIC: GAME 0x5ece80
// $E36

// SYNTHETIC: GAME 0x5ece90
// $E40

// SYNTHETIC: GAME 0x5ecea0
// $E39

// SYNTHETIC: GAME 0x5eceb0
// $E43

// SYNTHETIC: GAME 0x00405ca0
// $E42

// SYNTHETIC: GAME 0x004bd800
// $E42

// SYNTHETIC: GAME 0x5ecec0
// $E42

// SYNTHETIC: GAME 0x5eced0
// $E46

// SYNTHETIC: GAME 0x5ecee0
// $E45

// Calls the vector constructor at 0x5ecf00 and jumps to the atexit helper below.
// SYNTHETIC: GAME 0x5ecef0
// $E51

// SYNTHETIC: GAME 0x5ecf20
// $E50

// SYNTHETIC: GAME 0x5ecf30
// $E49

// SYNTHETIC: GAME 0x0041bb60
// $E54

// SYNTHETIC: GAME 0x005964a0
// $E54

// SYNTHETIC: GAME 0x005d88d0
// $E54

// SYNTHETIC: GAME 0x005dd750
// $E54

// SYNTHETIC: GAME 0x5ecf50
// $E54

// SYNTHETIC: GAME 0x005d88e0
// $E53

// SYNTHETIC: GAME 0x005dd760
// $E53

// SYNTHETIC: GAME 0x5ecf60
// $E53

// SYNTHETIC: GAME 0x5ecf70
// $E57

// SYNTHETIC: GAME 0x5ecf80
// $E56

// Earlier uses of the same compiler names. The CRT entries at slots 150, 178 and 208 call
// or jump to these helpers in Main, g_m_comps and g_m_comps2 before the camera's entries.
// SYNTHETIC: GAME 0x005bcef0
// $E70

// SYNTHETIC: GAME 0x005d89d0
// $E62

// SYNTHETIC: GAME 0x005dd850
// $E62

// SYNTHETIC: GAME 0x5f4b30
// $E70

// SYNTHETIC: GAME 0x5f4b50
// $E69

// The empty helpers Tick registers with atexit for its statics oldS and oldSpeed, in that order (after Tick)
// SYNTHETIC: GAME 0x5f20e0
// $E62

// SYNTHETIC: GAME 0x5f20f0
// $E61
