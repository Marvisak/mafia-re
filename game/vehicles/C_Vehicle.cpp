// The vehicles (PS2 C_Vehicle.cpp, the PC's file at 0x4bd650-0x4d34ac, docs/game-files.md), in PS2's order: the
// constructor, Init and its parts, the destructor (PS2's CloseVehicle inlined), the light projectors, the resets,
// GameInit and GameDone, the tables C_car's loaders fill and CloseSystem frees, InitCar, the controls' setters, the
// forces and collisions, the seats' masses, the doors, the dynamic collisions, the saved state, the frame enumerations'
// callbacks and the SetCallback* setters.

#define GAME_S_VECTOR_LOADED_UP
#define GAME_S_VECTOR_NORMALIZE_YZX
#define GAME_I3D_FRAME_GETDIR_YZX
#include "vehicles/C_Vehicle.h"
#include "vc6_inlining.h"

#include "I3D_cache.h"
#include "IGraph/IGraph.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The frame enumerations' callbacks and helpers (PS2 names, local as PS2's but EnumColSphere, which Init calls and
// which still sits after LoadVehicleState), after LoadVehicleState
static I3DENUMRET __stdcall CbEnumObj(I3D_frame *frm, uint user);
static I3DENUMRET __stdcall CbEnumObj1(I3D_frame *frm, uint user);
static I3DENUMRET __stdcall CbEnumObj6(I3D_frame *frm, uint user);
static I3DENUMRET __stdcall CbEnumBodyColl(I3D_frame *frm, uint user);
static bool IsParent(std::vector<S_COLBODY_HEAD> &heads, S_COLBODY_HEAD *head);
void EnumColSphere(S_COL_POM *pom);
static I3DENUMRET __stdcall CbEnumCollsActiveSphere(I3D_frame *frm, uint user);
static I3DENUMRET __stdcall CbEnumDeform(I3D_frame *frm, uint user);

// GLOBAL: GAME 0x63d9d8
S_COL_RESP C_Vehicle::col_resp;
// GLOBAL: GAME 0x63d9d4
I3D_scene *C_Vehicle::scene;
// GLOBAL: GAME 0x63d9c4
std::vector<S_TYRE> C_Vehicle::v_tyre;
// GLOBAL: GAME 0x63d9b0
std::vector<S_VEH_MATERIAL> C_Vehicle::v_materials;
// GLOBAL: GAME 0x63d8b0
uchar C_Vehicle::s_material_conv_tbl[0x100];
// GLOBAL: GAME 0x63d8a0
std::vector<S_VEH_PARTICLE> C_Vehicle::v_particle;
// GLOBAL: GAME 0x63d890
std::vector<I3D_sector *> C_Vehicle::v_light_sector;
// GLOBAL: GAME 0x63d880
std::vector<I3D_sector *> C_Vehicle::v_sound_sector;

// Sets the members up: the callbacks, the sounds and the lists empty, the lights' and the engine's defaults
// FUNCTION: GAME 0x4bd8f0
C_Vehicle::C_Vehicle()
{
    int i;
    callback_ACI = NULL;
    callback_CC = NULL;
    callback_CC1 = NULL;
    callback_AF = NULL;
    callback_WC = NULL;
    callback_PD = NULL;
    callback_PDW = NULL;
    callback_BG = NULL;
    callback_seat = NULL;
    wake_up = NULL;
    callback_CFB = NULL;
    callback_CFW = NULL;
    callback_DVP = NULL;
    callback_VR = NULL;
    callback_special_coll = NULL;
    has_roof = true;
    wheel_coll_flags = DYNCOLLF_UPPER | DYNCOLLF_HUMAN | DYNCOLLF_VEHICLE | DYNCOLLF_BOTTLE |
        DYNCOLLF_PHTHING;
    body_coll_flags = DYNCOLLF_UPPER;
    wheel_coll_flags2 = 0;
    body_coll_flags2 = 0;
    model_rendered = true;
    control_mode = VEHCONTROL_NORMAL;
    lightness = 1.0f;
    lightness_timer = 0;
    own_body_material = false;
    own_bumps = false;
    blink_on_time = 0.4f;
    blink_off_time = 0.3f;
    blink_timer = 0.0f;
    indicator_steer_min = 0.2f;
    flash_timer = 0.0f;
    flash_period = 0.3f;
    skid_volume = 0.0f;
    gear_snd_index = 0;
    turn_radius = 0.0f;
    inside_view = false;
    inside_sounds = false;
    wheel_list = NULL;
    wheels = NULL;
    frame_name = NULL;
    sounds_enabled = true;
    callback_context = NULL;
    num_slaifs = 50;
    cut_time = 0.028f;
    detail_flags = VEHDETAIL_ALL;
    old_detail_flags = VEHDETAIL_ALL;
    init_flags = 0;
    steering_linearity = 0.5f;
    clutch_linearity = 0.5f;
    for (i = 0; i < 2; i++)
        engine_switch_snd_a[i] = NULL;
    engine_nfs_snd_a = NULL;
    for (i = 0; i < 5; i++)
        engine_snd_1_a[i] = NULL;
    for (i = 0; i < 5; i++)
        engine_snd_2_a[i] = NULL;
    for (i = 0; i < 5; i++)
        engine_snd_reverse_a[i] = NULL;
    idle_snd_a = NULL;
    environment_snd_a = NULL;
    horn_snd_a = NULL;
    siren_snd_a = NULL;
    handbrake_snd_a = NULL;
    for (i = 0; i < 2; i++)
        gear_snd_a[i] = NULL;
    skid_snd_a = NULL;
    unknown_6b4 = NULL;
    wheel_snd_a = NULL;
    tyre_break_snd_a = NULL;
    i = 4;
    while (i--)
    {
        crash_snd_1_a[i] = NULL;
        crash_snd_2_a[i] = NULL;
    }
    door_open_snd_a = NULL;
    door_close_snd_a = NULL;
    puncture_snd_a = NULL;
    for (i = 0; i < 2; i++)
        engine_switch_snd_b[i] = NULL;
    engine_nfs_snd_b = NULL;
    engine_ai_snd_b = NULL;
    for (i = 0; i < 5; i++)
        engine_snd_1_b[i] = NULL;
    for (i = 0; i < 5; i++)
        engine_snd_2_b[i] = NULL;
    for (i = 0; i < 5; i++)
        engine_snd_reverse_b[i] = NULL;
    idle_snd_b = NULL;
    environment_snd_b = NULL;
    horn_snd_b = NULL;
    siren_snd_b = NULL;
    handbrake_snd_b = NULL;
    for (i = 0; i < 2; i++)
        gear_snd_b[i] = NULL;
    skid_snd_b = NULL;
    unknown_998 = NULL;
    wheel_snd_b = NULL;
    tyre_break_snd_b = NULL;
    i = 4;
    while (i--)
    {
        crash_snd_1_b[i] = NULL;
        crash_snd_2_b[i] = NULL;
    }
    door_open_snd_b = NULL;
    door_close_snd_b = NULL;
    puncture_snd_b = NULL;
    model_frame = NULL;
}

// Reads the model's frames: the body, then (each frame taken out of the model once its data is read) the exhausts, the
// special collisions, the head, the body collisions, the doors, the ballast, the seats, the wheels and the centre;
// then the axles and InitRest
// FUNCTION: GAME 0x4bde30
bool C_Vehicle::Init(I3D_frame *frm)
{
    VC6_LIMIT_INLINING(6);
    int i;
    int j;
    char buf[0x80];
    I3D_frame *centre;
    int w;
    model_frame = (I3D_model *)frm;
    if (!model_frame)
        return false;
    model_frame->m_RefCount++;
    if (model_frame->GetType() != FRAME_MODEL)
        return false;
    if (frame_name)
    {
        delete[] frame_name;
        frame_name = NULL;
    }
    frame_name = new char[strlen(model_frame->GetName()) + 2];
    if (!frame_name)
        return false;
    strcpy(frame_name, model_frame->GetName());
    body_frame = NULL;
    // STRING: GAME 0x634b5c
    model_frame->EnumFrames(CbEnumObj1, (uint)&body_frame, ENUMF_VISUAL | ENUMF_DUMMY, "BODY");
    if (!body_frame)
        return false;

    std::vector<I3D_frame *> frames;
    // STRING: GAME 0x634b50
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "EXHAUST*");
    i = frames.size();
    while (i--)
    {
        S_matrix mat = body_frame->GetLocalMatrix();
        S_EXHAUST exhaust;
        exhaust.pos = frames[i]->GetPos() * mat;
        mat._41 = mat._42 = mat._43 = 0.0f;
        exhaust.dir = frames[i]->GetDir() * mat;
        exhausts.push_back(exhaust);
        frames[i]->LinkTo(NULL, 0);
        model_frame->DeleteFrame(frames[i]);
    }
    frames.clear();

    // The special collisions' boxes: both corners of each, in the vehicle
    // STRING: GAME 0x634b44
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "SPECCOLL*");
    for (i = 0; i < frames.size(); i++)
    {
        I3D_bbox bbox = ((I3D_dummy *)frames[i])->bbox;
        special_coll_boxes.push_back(bbox.min * frames[i]->GetLocalMatrix());
        special_coll_boxes.push_back(bbox.max * frames[i]->GetLocalMatrix());
        S_DYN_COLL_SETTINGS settings;
        settings.type = DYNCOLL_OBB;
        settings.on = true;
        special_coll_settings.push_back(settings);
        if (callback_special_coll)
            callback_special_coll(callback_context, frames[i], &special_coll_settings.back(), i);
        frames[i]->LinkTo(NULL, 0);
        model_frame->DeleteFrame(frames[i]);
    }

    // The driver's head
    I3D_frame *head = NULL;
    // STRING: GAME 0x634b3c
    model_frame->EnumFrames(CbEnumObj1, (uint)&head, ENUMF_DUMMY, "HEAD");
    if (head)
    {
        head_pos = head->GetPos() * body_frame->GetLocalMatrix();
        head->LinkTo(NULL, 0);
        model_frame->DeleteFrame(head);
        head = NULL;
    }
    else
    {
        head_pos.x = 0.0f;
        head_pos.y = 0.0f;
        head_pos.z = 0.0f;
    }

    // The body collisions, by their frames' tree
    S_COL_POM pom;
    pom.name_len = strlen(frame_name) + 1;
    pom.root = model_frame;
    pom.heads = &body_colls;
    // STRING: GAME 0x634b30
    model_frame->EnumFrames(CbEnumBodyColl, (uint)&pom, ENUMF_DUMMY | ENUMF_WILDMASK, "BODYCOL*");
    EnumColSphere(&pom);
    inv_model_matrix = model_frame->GetMatrix();
    inv_model_matrix.Invert();
    PrepareBodyColls(&body_colls, &inv_model_matrix, model_frame, strlen(frame_name) + 1, false);

    // The doors, in the order of the numbers in their names
    std::vector<I3D_frame *> doors;
    // STRING: GAME 0x634b28
    model_frame->EnumFrames(CbEnumObj6, (uint)&doors, ENUMF_VISUAL | ENUMF_WILDMASK, "DOOR*");
    int offset = strlen(frame_name) + 5;
    for (i = 0; i < doors.size(); i++)
    {
        if (atoi(doors[i]->GetName() + offset) != i)
        {
            for (j = i + 1; j < doors.size(); j++)
            {
                if (atoi(doors[j]->GetName() + offset) == i)
                {
                    I3D_frame *tmp = doors[j];
                    doors[j] = doors[i];
                    doors[i] = tmp;
                    break;
                }
            }
        }
    }
    for (i = 0; i < doors.size(); i++)
    {
        S_DOOR door;
        memset(&door, 0, sizeof(door));
        door.pos = doors[i]->GetPos() * doors[i]->GetParent()->GetLocalMatrix();
        door.open_speed = 1.45f;
        door.max_angle = 1.25f;
        door.frame = doors[i];
        door.rot = doors[i]->GetRot();
        S_vector dir = door.frame->GetDir();
        if (dir.z < 0.0f)
            door.flags |= DOORF_BACK | DOORF_I;
        // The "I" flag among the frame's properties
        const char *prop = door.frame->GetProperty();
        int k;
        if (strlen(prop))
        {
            k = 0;
            while (prop[k] != '[' && prop[k])
                k++;
            for (;;)
            {
                char marker;
                do
                    marker = prop[++k];
                while (prop[k] != 'I' && marker);
                if (marker != 'I' || prop[k - 1] == ',' || prop[k - 1] == '[')
                    break;
            }
            if (prop[k] == 'I')
                door.flags |= DOORF_I;
        }
        // STRING: GAME 0x634b20
        I3D_frame *window = door.frame->FindChildFrame("WINDOW*", ENUMF_VISUAL | ENUMF_WILDMASK);
        if (window)
        {
            door.window = window;
            door.window_pos = door.window->GetPos();
            door.window_pos_2.x = door.window_pos.x;
            door.window_pos_2.y = door.window_pos.y;
            door.window_pos_2.z = door.window_pos.y - 0.5f;
            door.window_speed = 0.3f;
        }
        door_list.push_back(door);
    }

    // The ballast, which hangs on the body
    std::vector<I3D_frame *> ballast;
    // STRING: GAME 0x634b14
    body_frame->EnumFrames(CbEnumObj6, (uint)&ballast, ENUMF_DUMMY | ENUMF_WILDMASK, "BALLAST*");
    if (ballast.size())
    {
        offset = strlen(frame_name) + 8;
        for (i = 1; i < ballast.size(); i++)
        {
            int key = atoi(ballast[i]->GetName() + offset);
            for (j = 0; j < i; j++)
            {
                if (key < atoi(ballast[j]->GetName() + offset))
                {
                    ballast.insert(ballast.begin() + i, ballast[i]);
                    ballast[i + 1] = ballast.back();
                    ballast.pop_back();
                    break;
                }
            }
        }
        for (i = 0; i < ballast.size(); i++)
        {
            S_BALLAST b;
            memset(&b, 0, sizeof(b));
            S_matrix mat = ballast[i]->GetParent()->GetLocalMatrix();
            b.pos = ballast[i]->GetPos() * mat;
            mat._41 = mat._42 = mat._43 = 0.0f;
            b.dir = ballast[i]->GetDirYZX() * mat;
            ballasts.push_back(b);
            ballast[i]->LinkTo(NULL, 0);
            model_frame->DeleteFrame(ballast[i]);
        }
    }

    // The seats, in the order of the numbers too
    std::vector<I3D_frame *> seat_frames;
    // STRING: GAME 0x634b0c
    model_frame->EnumFrames(CbEnumObj6, (uint)&seat_frames, ENUMF_DUMMY | ENUMF_WILDMASK, "SEAT*");
    if (!(init_flags & VEHINITF_NO_RUNNING_GEAR) && seat_frames.size() < 1)
        return false;
    offset = strlen(frame_name) + 5;
    for (i = 0; i < seat_frames.size(); i++)
    {
        if (atoi(seat_frames[i]->GetName() + offset) != i)
        {
            for (j = i + 1; j < seat_frames.size(); j++)
            {
                if (atoi(seat_frames[j]->GetName() + offset) == i)
                {
                    I3D_frame *tmp = seat_frames[j];
                    seat_frames[j] = seat_frames[i];
                    seat_frames[i] = tmp;
                    break;
                }
            }
        }
    }
    for (i = 0; i < seat_frames.size(); i++)
    {
        S_vehicle_seat seat;
        memset(&seat, 0, sizeof(seat));
        S_matrix mat = seat_frames[i]->GetParent()->GetLocalMatrix();
        seat.pos = seat_frames[i]->GetPos() * mat;
        mat._41 = mat._42 = mat._43 = 0.0f;
        seat.dir = seat_frames[i]->GetDir() * mat;
        seats.push_back(seat);
        if (callback_seat)
            callback_seat(callback_context, seat_frames[i]);
        seat_frames[i]->LinkTo(NULL, 0);
        model_frame->DeleteFrame(seat_frames[i]);
    }
    // Each seat's door, where there is one
    for (i = 0; i < seats.size(); i++)
    {
        if (i < door_list.size())
            seats[i].door = &door_list[i];
    }

    // The wheels: a list of them, then the array of them in pairs, left and right
    model_frame->EnumFrames(CbEnumObj, (uint)&wheel_list, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "WH*");
    if (!(init_flags & VEHINITF_NO_RUNNING_GEAR) && !wheel_list)
        return false;
    i = 0;
    S_wheel *wheel;
    for (wheel = wheel_list; wheel; wheel = wheel->next)
    {
        if (isalpha(wheel->name[strlen(frame_name) + 3]))
        {
            I3D_frame *axle = wheel->frame->GetParent();
            strcpy(buf, frame_name);
            strcat(buf, ".DWHR");
            // Both prefixes have the same length. VC6 reloads it before each comparison.
            volatile int len = strlen(buf);
            const char *axle_name = axle->GetName();
            int right_len = len;
            if (strncmp(axle_name, buf, right_len))
            {
                strcpy(buf, frame_name);
                strcat(buf, ".DWHL");
                if (strncmp(axle->GetName(), buf, len))
                    return false;
            }
            wheel->parent = wheel->frame->GetParent();
            wheel->flags = 0;
            I3D_bvolume bvol = wheel->frame->GetHRBoundVolumeW();
            wheel->radius = fabs(bvol.bbox.max.y - bvol.bbox.min.y) * 0.5;
            wheel->radius_2 = wheel->radius * 0.8f;
            wheel->width = fabs(bvol.bbox.max.x - bvol.bbox.min.x);
            wheel->cam_offset = wheel->frame->GetPos().x;
            i++;
        }
        else
            return false;
    }
    if (!(init_flags & VEHINITF_NO_RUNNING_GEAR) && (i < 4 || i % 2))
        return false;
    num_wheels = i;
    num_axles = i / 2;
    wheels = new S_wheel *[i];
    if (!(init_flags & VEHINITF_NO_RUNNING_GEAR) && !wheels)
        return false;
    offset = strlen(frame_name) + 3;
    w = 0;
    j = 0;
    while (w < num_wheels)
    {
        for (wheel = wheel_list; wheel; wheel = wheel->next)
        {
            if (atoi(wheel->name + offset + 1) == j && (wheel->name[offset] == 'L' || wheel->name[offset] == 'l'))
                break;
        }
        wheels[w++] = wheel;
        for (wheel = wheel_list; wheel; wheel = wheel->next)
        {
            if (atoi(wheel->name + offset + 1) == j && (wheel->name[offset] == 'R' || wheel->name[offset] == 'r'))
                break;
        }
        wheels[w++] = wheel;
        j++;
    }
    InitAxis();
    UpdateAxis();

    // The centre of the vehicle
    centre = NULL;
    // STRING: GAME 0x634b04
    model_frame->EnumFrames(CbEnumObj1, (uint)&centre, ENUMF_DUMMY, "CENTRE");
    if (!centre)
        return false;
    centre_coll_settings.type = DYNCOLL_OBB;
    centre_coll_settings.on = true;
    // The PC code uses the wheel count to index SPECCOLL, even for the centre callback.
    // Avoid reading past a short list on other builds.
    if (callback_special_coll)
    {
#if defined(_MSC_VER) && _MSC_VER == 1200
        I3D_frame *special = frames[i];
#else
        I3D_frame *special = i < frames.size() ? frames[i] : NULL;
#endif
        callback_special_coll(callback_context, special, &centre_coll_settings, -1);
    }
    I3D_bbox bbox = ((I3D_dummy *)centre)->bbox;
    box_min = bbox.min * centre->GetLocalMatrix();
    box_max = bbox.max * centre->GetLocalMatrix();
    box_min = box_min * body_frame->GetLocalMatrix();
    box_max = box_max * body_frame->GetLocalMatrix();
    centre->LinkTo(NULL, 0);
    model_frame->DeleteFrame(centre);
    model_frame->Update();
    bbox = model_frame->GetHRBoundVolume().bbox;
    vehicle_size_2.x = bbox.max.x - bbox.min.x;
    vehicle_size_2.y = bbox.max.y - bbox.min.y;
    vehicle_size_2.z = bbox.max.z - bbox.min.z;
    vehicle_size = model_frame->GetWorldScale() * vehicle_size_2;
    pivot_pos_2 = -bbox.min;
    pivot_pos = model_frame->GetWorldScale() * pivot_pos_2;
    if (InitRest())
        return true;
    return false;
}

// The rest of PS2's Init (PC only, the name is ours): the model's directions, the steering wheel, the motor's smoke,
// the strips, the wheels, the deform zones and the doors', then the lights and the car's parameters, which go to
// InitCar
// FUNCTION: GAME 0x4bfa50
bool C_Vehicle::InitRest()
{
    model_pos = model_frame->GetPos();
    S_quat rot = model_frame->GetRot();
    S_matrix rot_matrix;
    rot_matrix = rot.RotationMatrix();
    model_dir = S_vector(0.0f, 0.0f, 1.0f);
    model_right = S_vector(1.0f, 0.0f, 0.0f);
    model_up = S_vector(0.0f, 1.0f, 0.0f);
    model_dir = model_dir * rot_matrix;
    model_right = model_right * rot_matrix;
    model_up = model_up * rot_matrix;
    steering_wheel = NULL;
    // STRING: GAME 0x634bc8
    model_frame->EnumFrames(CbEnumObj1, (uint)&steering_wheel, ENUMF_VISUAL, "SWHEEL");
    if (steering_wheel)
        steering_wheel_dir = steering_wheel->GetDir();
    I3D_frame *smoke = NULL;
    // STRING: GAME 0x634bbc
    model_frame->EnumFrames(CbEnumObj1, (uint)&smoke, ENUMF_DUMMY, "SMOKE_MOTOR");
    if (smoke)
    {
        smoke_pos = smoke->GetPos() * body_frame->GetLocalMatrix();
        smoke->LinkTo(NULL, 0);
        model_frame->DeleteFrame(smoke);
    }
    else
        smoke_pos = S_vector(0.0f, 0.0f, 0.0f);
    uint i;
    S_STRIP strip;
    I3D_bbox bbox;
    std::vector<I3D_frame *> frames;
    // STRING: GAME 0x634bb4
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "STRIPL*");
    for (i = 0; i < frames.size(); i++)
    {
        memset(&strip, 0, sizeof(strip));
        strip.frame = frames[i];
        strips_l.push_back(strip);
    }
    frames.clear();
    // STRING: GAME 0x634ba8
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "STRIPML*");
    for (i = 0; i < frames.size(); i++)
    {
        memset(&strip, 0, sizeof(strip));
        strip.frame = frames[i];
        strip.kind = STRIPKIND_MIDDLE;
        bbox = strip.frame->GetHRBoundVolume().bbox;
        strip.length = bbox.max.z - bbox.min.z;
        strip.number = atoi(strip.frame->GetName() + strlen(frame_name) + 8) * 2;
        strips_l.push_back(strip);
    }
    frames.clear();
    // STRING: GAME 0x634b9c
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "STRIPFL*");
    for (i = 0; i < frames.size(); i++)
    {
        memset(&strip, 0, sizeof(strip));
        strip.frame = frames[i];
        strip.kind = STRIPKIND_FRONT;
        bbox = strip.frame->GetHRBoundVolume().bbox;
        strip.length = bbox.max.z - bbox.min.z;
        strip.number = atoi(strip.frame->GetName() + strlen(frame_name) + 8) * 2;
        strips_l.push_back(strip);
    }
    frames.clear();
    // STRING: GAME 0x634b90
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "STRIPBL*");
    for (i = 0; i < frames.size(); i++)
    {
        memset(&strip, 0, sizeof(strip));
        strip.frame = frames[i];
        strip.kind = STRIPKIND_BACK;
        bbox = strip.frame->GetHRBoundVolume().bbox;
        strip.length = bbox.max.z - bbox.min.z;
        strip.number = atoi(strip.frame->GetName() + strlen(frame_name) + 8) * 2;
        strips_l.push_back(strip);
    }
    frames.clear();
    // STRING: GAME 0x634b88
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "STRIPR*");
    for (i = 0; i < frames.size(); i++)
    {
        memset(&strip, 0, sizeof(strip));
        strip.frame = frames[i];
        strips_r.push_back(strip);
    }
    frames.clear();
    // STRING: GAME 0x634b7c
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "STRIPMR*");
    for (i = 0; i < frames.size(); i++)
    {
        memset(&strip, 0, sizeof(strip));
        strip.frame = frames[i];
        strip.kind = STRIPKIND_MIDDLE;
        bbox = strip.frame->GetHRBoundVolume().bbox;
        strip.length = bbox.max.z - bbox.min.z;
        strip.number = atoi(strip.frame->GetName() + strlen(frame_name) + 8) * 2 + 1;
        strips_r.push_back(strip);
    }
    frames.clear();
    // STRING: GAME 0x634b70
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "STRIPFR*");
    for (i = 0; i < frames.size(); i++)
    {
        memset(&strip, 0, sizeof(strip));
        strip.frame = frames[i];
        strip.kind = STRIPKIND_FRONT;
        bbox = strip.frame->GetHRBoundVolume().bbox;
        strip.length = bbox.max.z - bbox.min.z;
        strip.number = atoi(strip.frame->GetName() + strlen(frame_name) + 8) * 2 + 1;
        strips_r.push_back(strip);
    }
    frames.clear();
    // STRING: GAME 0x634b64
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "STRIPBR*");
    for (i = 0; i < frames.size(); i++)
    {
        memset(&strip, 0, sizeof(strip));
        strip.frame = frames[i];
        strip.kind = STRIPKIND_BACK;
        bbox = strip.frame->GetHRBoundVolume().bbox;
        strip.length = bbox.max.z - bbox.min.z;
        strip.number = atoi(strip.frame->GetName() + strlen(frame_name) + 8) * 2 + 1;
        strips_r.push_back(strip);
    }
    frames.clear();
    for (int w = 0; w < num_wheels; w++)
    {
        wheels[w]->pos = wheels[w]->parent->GetPos();
        wheels[w]->compression = 0;
        wheels[w]->ground_velocity.Zero();
        wheels[w]->roll_dir.Zero();
        wheels[w]->roll_angle = 0;
    }
    auto_gearing = true;
    model_frame->EnumFrames(CbEnumDeform, (uint)&deform_zones, ENUMF_VISUAL | ENUMF_WILDMASK, "*");
    PrepareDeformZone();
    for (int s = seats.size(); s--;)
    {
        S_DOOR *door = seats[s].door;
        if (door && door->window)
        {
            for (int z = deform_zones.size(); z--;)
            {
                if (deform_zones[z].frame == door->window)
                {
                    door->window_zone = z;
                    break;
                }
            }
        }
    }
    InitLights();
    S_CARINIT init;
    memset(&init, 0, sizeof(init));
    init.mass = 1400.0f;
    init.engine_power = 130.0f;
    init.power_pct = 80.0f;
    init.power_rotations = 4200.0f;
    init.max_rotations = 4600.0f;
    init.min_rotations = 550.0f;
    init.moment_peak = 240.0f;
    init.moment_at_idle = 80.0f;
    init.moment_at_max = 160.0f;
    init.peak_start_rotations = 2800.0f;
    init.peak_end_rotations = 3200.0f;
    init.engine_braking = 100.0f;
    init.engine_inertia = 0.24f;
    init.clutch_moment = 340.0f;
    init.clutch_disengage_time = 0.25f;
    init.clutch_engage_time = 0.6f;
    init.clutch_slip_rotations = 550.0f;
    init.clutch_bite_rotations = 550.0f;
    init.clutch_full_rotations = 2800.0f;
    init.num_gears = 4.0f;
    init.gear_ratios[0] = 14.0f;
    init.gear_ratios[1] = 14.0f;
    init.gear_ratios[2] = 9.8f;
    init.gear_ratios[3] = 6.5f;
    init.gear_ratios[4] = 4.5f;
    init.upshift_rotations_pct[1] = 75.0f;
    init.upshift_rotations_pct[2] = 75.8f;
    init.upshift_rotations_pct[3] = 80.2f;
    init.downshift_rotations_pct[2] = 20.5f;
    init.downshift_rotations_pct[3] = 20.9f;
    init.downshift_rotations_pct[4] = 20.5f;
    init.drag_coef = 0.6f;
    init.drag_area = 1.63f;
    init.downforce_front_coef = 1.2f;
    init.downforce_front_area = 1.4f;
    init.downforce_rear_coef = 1.2f;
    init.downforce_rear_area = 1.4f;
    init.steer_max_slow = 40.0f;
    init.steer_max_fast = 30.0f;
    init.steer_diff_max = 10.0f;
    init.steer_speed_slow = 60.0f;
    init.steer_back_speed_slow = 100.0f;
    init.steer_speed_fast = 60.0f;
    init.steer_back_speed_fast = 100.0f;
    init.center_of_mass_frac_x = 0.5f;
    init.center_of_mass_frac_y = 0.2f;
    init.center_of_mass_frac_z = 0.5f;
    init.tank_size = 50.0f;
    init.fuel_consumption = 17.5f;
    init.traction_control_gear = 20;
    init.antilock = false;
    init.stability_control = false;
    init.fixed_steering = false;
    init.strip_speed = 1.0f;
    init.has_roof = true;
    init.exhaust_particle = 0;
    init.max_speed = 35.0f;
    init.exhaust_speed_min = 0.2f;
    init.exhaust_speed_max = 1.4f;
    init.unknown_610 = 0.0f;
    init.unknown_614 = 3.0f;
    init.unknown_618 = -4.0f;
    init.unknown_61c = 2.0f;
    for (int axle = 0; axle < num_axles; axle++)
    {
        init.spring_stiffness[axle] = 50.0f;
        init.spring_length[axle] = 0.2f;
        init.damping_extend[axle] = 800.0f;
        init.damping_compress[axle] = 2000.0f;
        init.tyre_id[axle] = 0;
        init.grip_max[axle] = 12.0f;
        init.slip_angle[axle] = 9.0f;
        init.skid_factor[axle] = 0.9f;
        init.spin_speed[axle] = 40.0f;
        init.grip_long_min[axle] = 0.8f;
        init.grip_long_max[axle] = 1.5f;
        init.grip_lat_min[axle] = 0.8f;
        init.grip_lat_max[axle] = 1.5f;
        init.rolling_friction[axle] = 0.02f;
        init.flat_grip_max[axle] = 12.0f;
        init.flat_slip_angle[axle] = 9.0f;
        init.flat_skid_factor[axle] = 0.9f;
        init.flat_spin_speed[axle] = 30.0f;
        init.flat_grip_long_min[axle] = 0.45f;
        init.flat_grip_long_max[axle] = 1.1f;
        init.flat_grip_lat_min[axle] = 0.45f;
        init.flat_grip_lat_max[axle] = 1.1f;
        init.flat_rolling_friction[axle] = 0.1f;
        init.steer_pct[axle] = 100.0f;
        if (axle == 1)
            init.axle_drive[1] = true;
        else if (axle == 0)
            init.axle_steered[0] = true;
        if (axle == num_axles - 1)
            init.axle_handbrake[axle] = true;
        if (axle < 1)
        {
            init.brake_pct_left[axle] = 100.0f;
            init.brake_pct_right[axle] = 100.0f;
        }
        else
        {
            init.brake_pct_left[axle] = 80.0f;
            init.brake_pct_right[axle] = 80.0f;
        }
        init.skid_angle[axle] = 20.0f;
        init.skid_snd_angle_min[axle] = 6.0f;
        init.skid_snd_angle_max[axle] = 17.0f;
    }
    init.own_bumps = true;
    init.bump_flat_max = 20.0f;
    init.bump_flat_min = 10.0f;
    init.bump_len_max = 2.0f;
    init.bump_len_min = 1.0f;
    init.bump_height_max = 0.02f;
    init.gravity = 10.0f;
    init.inertia_y = 2200.0f;
    init.inertia_z = 1300.0f;
    init.inertia_x = 2200.0f;
    init.brake_ramp_time = 1.0f;
    init.brake_force = 6.0f;
    init.handbrake_force = 30.0f;
    init.handbrake_ramp_time = 0.7f;
    init.own_body_material = true;
    init.body_friction = 0.32f;
    init.body_bounce = 1.0f;
    init.motor_full_speed = 140.0f;
    init.motor_min_speed = 20.0f;
    init.motor_max_energy = 100.0f;
    init.motor_absorb_pct = 85.0f;
    init.motor_min_power_factor = 0.5f;
    init.smoke_energy = 60.0f;
    init.heavy_smoke_energy = 30.0f;
    init.smoke_max_speed = 35.0f;
    init.smoke_particle = 0.0f;
    init.gearbox_full_speed = 100.0f;
    init.gearbox_min_speed = 20.0f;
    init.gearbox_max_energy = 100.0f;
    init.gearbox_absorb_pct = 75.0f;
    init.wheel_full_speed = 100.0f;
    init.wheel_min_speed = 30.0f;
    init.wheel_max_energy = 100.0f;
    init.wheel_absorb_pct = 50.0f;
    init.wheel_bend_angle_max = 15.0f;
    init.wheel_bend_energy = 60.0f;
    init.body_full_speed = 70.0f;
    init.body_min_speed = 10.0f;
    init.body_absorb_pct = 30.0f;
    init.body_max_deform_x = 30.0f;
    init.body_max_deform_y = 30.0f;
    init.body_max_deform_z = 30.0f;
    init.bumper_full_speed = 100.0f;
    init.bumper_min_speed = 10.0f;
    init.bumper_max_energy = 100.0f;
    init.bumper_absorb_pct = 30.0f;
    init.bumper_max_deform_x = 10.0f;
    init.bumper_max_deform_y = 10.0f;
    init.bumper_max_deform_z = 30.0f;
    init.glass_full_speed = 30.0f;
    init.glass_min_speed = 10.0f;
    init.glass_max_energy = 100.0f;
    init.glass_absorb_pct = 0.0f;
    init.glass_max_deform_x = 5.0f;
    init.glass_max_deform_y = 5.0f;
    init.glass_max_deform_z = 5.0f;
    init.glass_break_energy = 80.0f;
    strcpy(init.glass_texture, "2ft19r.bmp");
    strcpy(init.glass_alpha_texture, "2ft19r+.bmp");
    init.light_full_speed = 50.0f;
    init.light_min_speed = 10.0f;
    init.light_max_energy = 100.0f;
    init.light_break_energy = 80.0f;
    init.light_absorb_pct = 20.0f;
    init.light_max_deform_x = 5.0f;
    init.light_max_deform_y = 5.0f;
    init.light_max_deform_z = 5.0f;
    init.spz_full_speed = 50.0f;
    init.spz_min_speed = 10.0f;
    init.spz_max_energy = 100.0f;
    init.spz_absorb_pct = 20.0f;
    init.spz_max_deform_x = 5.0f;
    init.spz_max_deform_y = 5.0f;
    init.spz_max_deform_z = 5.0f;
    init.mirror_full_speed = 50.0f;
    init.mirror_min_speed = 10.0f;
    init.mirror_max_energy = 100.0f;
    init.mirror_absorb_pct = 20.0f;
    init.mirror_max_deform_x = 5.0f;
    init.mirror_max_deform_y = 5.0f;
    init.mirror_max_deform_z = 5.0f;
    init.wing_full_speed = 50.0f;
    init.wing_min_speed = 10.0f;
    init.wing_max_energy = 100.0f;
    init.wing_absorb_pct = 20.0f;
    init.wing_max_deform_x = 10.0f;
    init.wing_max_deform_y = 5.0f;
    init.wing_max_deform_z = 10.0f;
    init.door_full_speed = 50.0f;
    init.door_min_speed = 10.0f;
    init.door_max_energy = 100.0f;
    init.door_absorb_pct = 20.0f;
    init.door_max_deform_x = 10.0f;
    init.door_max_deform_y = 5.0f;
    init.door_max_deform_z = 5.0f;
    init.roof_full_speed = 50.0f;
    init.roof_min_speed = 10.0f;
    init.roof_max_energy = 100.0f;
    init.roof_absorb_pct = 20.0f;
    init.roof_max_deform_x = 10.0f;
    init.roof_max_deform_y = 5.0f;
    init.roof_max_deform_z = 5.0f;
    init.skid_spin_speed = 5.0f;
    init.skid_spin_range = 10.0f;
    init.skid_volume_rate = 2.5f;
    init.load_moment_min_pct = 0.0f;
    init.load_moment_max_pct = 20.0f;
    return InitCar(&init, 0);
}

// Finds the axles' frames (AXIS<type><number>: '0' the middle, 'L' and 'R' the sides) and their places, and marks the
// ones that are alone on their side
// FUNCTION: GAME 0x4c0f70
void C_Vehicle::InitAxis()
{
    std::vector<I3D_frame *> frames;
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "AXIS*");
    int base = strlen(frame_name) + 6;
    int i = frames.size();
    while (i--)
    {
        const char *name = frames[i]->GetName();
        if (atoi(name + base) < num_axles && name[base - 1] == '0')
        {
            S_AXLE axle;
            memset(&axle, 0, sizeof(axle));
            axle.pos.Zero();
            const char *prop = frames[i]->GetProperty();
            uint len = strlen(prop);
            if (len > 2)
            {
                uint n = 0;
                while (prop[n] != '[' && n < len)
                    n++;
                if (n < len)
                {
                    sscanf(prop + n + 1, " %f %f %f", &axle.pos.x, &axle.pos.y, &axle.pos.z);
                    axle.pos *= 0.01f;
                }
            }
            axle.frame = frames[i];
            axle.index = atoi(name + base);
            axle.single = true;
            middle_axles.push_back(axle);
            frames.erase(frames.begin() + i);
        }
    }
    int left_count[20];
    int right_count[20];
    memset(left_count, 0, sizeof(left_count));
    memset(right_count, 0, sizeof(right_count));
    base = strlen(frame_name) + 6;
    i = frames.size();
    while (i--)
    {
        const char *name = frames[i]->GetName();
        S_AXLE axle;
        axle.single = false;
        axle.pos.Zero();
        const char *prop = frames[i]->GetProperty();
        uint len = strlen(prop);
        if (len > 2)
        {
            uint n = 0;
            while (prop[n] != '[' && n < len)
                n++;
            if (n < len)
            {
                sscanf(prop + n + 1, " %f %f %f", &axle.pos.x, &axle.pos.y, &axle.pos.z);
                axle.pos *= 0.01f;
            }
        }
        if (atoi(name + base) < num_axles && name[base - 1] == 'L')
        {
            axle.frame = frames[i];
            axle.index = atoi(name + base);
            axle.left = true;
            side_axles.push_back(axle);
            frames.erase(frames.begin() + i);
            left_count[axle.index]++;
        }
        else if (atoi(name + base) < num_axles && name[base - 1] == 'R')
        {
            axle.frame = frames[i];
            axle.index = atoi(name + base);
            axle.pos.x = -axle.pos.x;
            axle.left = false;
            side_axles.push_back(axle);
            frames.erase(frames.begin() + i);
            right_count[axle.index]++;
        }
    }
    i = side_axles.size();
    while (i)
    {
        S_AXLE &a = side_axles[--i];
        if (a.left)
        {
            if (left_count[a.index] == 1)
                a.single = true;
        }
        else if (right_count[a.index] == 1)
            a.single = true;
    }
}

// Finds the lights' frames of the model (LIGHTRE*, LIGHTIN*, LIGHTBI*, LIGHTLI*, LIGHTBR*, LIGHTBA*, which it takes
// the side of by the frame's place in the vehicle where there are two) and makes a projector and a light for each, off
// until the lights go on, then ties each light to the deform zone it is in, and the pairs of the PROJECTOR* frames'
// LIGHT* children to their special projector (PS2's InitSpecialLightProjectors, inlined)
// FUNCTION: GAME 0x4c1420
void C_Vehicle::InitLights()
{
    std::vector<I3D_frame *> frames;
    // STRING: GAME 0x634c24
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "LIGHTRE*");
    uint i;
    for (i = 0; i < frames.size(); i++)
    {
        S_LIGHT l;
        memset(&l, 0, sizeof(l));
        l.frame = frames[i];
        // STRING: GAME 0x634c18
        l.billboard = l.frame->FindChildFrame("BILLBOARD*", ENUMF_ALL | ENUMF_WILDMASK);
        if (l.billboard)
            l.billboard->SetOn(false);
        l.projector = CreateLightProjector(l.frame, &l.projector_light);
        if (l.projector)
            l.projector->SetOn(false);
        l.type = LIGHTTYPE_REAR;
        lamps.push_back(l);
    }
    frames.clear();
    // STRING: GAME 0x634c0c
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "LIGHTIN*");
    for (i = 0; i < frames.size(); i++)
    {
        S_LIGHT l;
        memset(&l, 0, sizeof(l));
        l.frame = frames[i];
        l.billboard = l.frame->FindChildFrame("BILLBOARD*", ENUMF_ALL | ENUMF_WILDMASK);
        if (l.billboard)
            l.billboard->SetOn(false);
        l.projector = CreateLightProjector(l.frame, &l.projector_light);
        if (l.projector)
            l.projector->SetOn(false);
        const S_matrix &mat = model_frame->GetMatrix();
        S_matrix inv = mat;
        inv.Invert();
        if ((l.frame->GetWorldPos() * inv).x > 0.0f)
            l.type = LIGHTTYPE_INDICATOR_R;
        else
            l.type = LIGHTTYPE_INDICATOR_L;
        lamps.push_back(l);
    }
    frames.clear();
    // STRING: GAME 0x634c00
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "LIGHTBI*");
    for (i = 0; i < frames.size(); i++)
    {
        S_LIGHT l;
        memset(&l, 0, sizeof(l));
        l.frame = frames[i];
        l.billboard = l.frame->FindChildFrame("BILLBOARD*", ENUMF_ALL | ENUMF_WILDMASK);
        if (l.billboard)
            l.billboard->SetOn(false);
        l.projector = CreateLightProjector(l.frame, &l.projector_light);
        if (l.projector)
            l.projector->SetOn(false);
        const S_matrix &mat = model_frame->GetMatrix();
        S_matrix inv = mat;
        inv.Invert();
        if ((l.frame->GetWorldPos() * inv).x > 0.0f)
            l.type = LIGHTTYPE_BACK_INDICATOR_R;
        else
            l.type = LIGHTTYPE_BACK_INDICATOR_L;
        lamps.push_back(l);
    }
    frames.clear();
    // STRING: GAME 0x634bf4
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "LIGHTLI*");
    for (i = 0; i < frames.size(); i++)
    {
        S_LIGHT l;
        memset(&l, 0, sizeof(l));
        l.frame = frames[i];
        l.billboard = l.frame->FindChildFrame("BILLBOARD*", ENUMF_ALL | ENUMF_WILDMASK);
        if (l.billboard)
            l.billboard->SetOn(false);
        l.projector = CreateLightProjector(l.frame, &l.projector_light);
        if (l.projector)
            l.projector->SetOn(false);
        const S_matrix &mat = model_frame->GetMatrix();
        S_matrix inv = mat;
        inv.Invert();
        if ((l.frame->GetWorldPos() * inv).x > 0.0f)
            l.type = LIGHTTYPE_LIGHT_R;
        else
            l.type = LIGHTTYPE_LIGHT_L;
        lamps.push_back(l);
    }
    frames.clear();
    // STRING: GAME 0x634be8
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "LIGHTBR*");
    for (i = 0; i < frames.size(); i++)
    {
        S_LIGHT l;
        memset(&l, 0, sizeof(l));
        l.frame = frames[i];
        l.billboard = l.frame->FindChildFrame("BILLBOARD*", ENUMF_ALL | ENUMF_WILDMASK);
        if (l.billboard)
            l.billboard->SetOn(false);
        l.projector = CreateLightProjector(l.frame, &l.projector_light);
        if (l.projector)
            l.projector->SetOn(false);
        l.type = LIGHTTYPE_BRAKE;
        lamps.push_back(l);
    }
    frames.clear();
    // STRING: GAME 0x634bdc
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "LIGHTBA*");
    for (i = 0; i < frames.size(); i++)
    {
        S_LIGHT l;
        memset(&l, 0, sizeof(l));
        l.frame = frames[i];
        l.billboard = l.frame->FindChildFrame("BILLBOARD*", ENUMF_ALL | ENUMF_WILDMASK);
        if (l.billboard)
            l.billboard->SetOn(false);
        l.projector = CreateLightProjector(l.frame, &l.projector_light);
        if (l.projector)
            l.projector->SetOn(false);
        l.type = LIGHTTYPE_REVERSE;
        lamps.push_back(l);
    }
    frames.clear();
    for (int k = lamps.size(); k--;)
    {
        lamps[k].deform_zone = -1;
        int j;
        for (j = deform_zones.size(); j--;)
        {
            if (lamps[k].frame == deform_zones[j].frame && deform_zones[j].type == DEFZONE_LIGHT)
            {
                lamps[k].deform_zone = j;
                break;
            }
        }
        if (j < 0)
        {
            I3D_frame *parent = lamps[k].frame->GetParent();
            while (parent != model_frame)
            {
                for (j = deform_zones.size(); j--;)
                {
                    if (parent == deform_zones[j].frame)
                    {
                        lamps[k].deform_zone = j;
                        break;
                    }
                }
                if (j >= 0)
                    break;
                parent = parent->GetParent();
            }
        }
    }
    // STRING: GAME 0x634bd0
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_DUMMY | ENUMF_WILDMASK, "PROJECTOR*");
    for (i = 0; i < frames.size(); i++)
    {
        std::vector<I3D_frame *> pair;
        frames[i]->EnumFrames(CbEnumObj6, (uint)&pair, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "LIGHT*");
        if (pair.size() != 2)
            continue;
        int a;
        for (a = lamps.size(); a--;)
        {
            if (pair[0] == lamps[a].frame && !lamps[a].projector)
                break;
        }
        if (a < 0)
            continue;
        int b;
        for (b = lamps.size(); b--;)
        {
            if (pair[1] == lamps[b].frame && !lamps[b].projector)
                break;
        }
        if (b < 0 || a == b)
            continue;
        lamps[a].projector = CreateSpecialLightProjector(frames[i], &lamps[a].projector_light);
        lamps[b].projector = lamps[a].projector;
        lamps[b].projector_light = lamps[a].projector_light;
        if (lamps[a].projector)
        {
            lamps[a].flags |= LIGHTF_SPECIAL_PROJECTOR;
            lamps[b].flags |= LIGHTF_SPECIAL_PROJECTOR;
            lamps[a].projector_index = light_projectors.size() - 1;
            lamps[b].projector_index = lamps[a].projector_index;
        }
    }
    frames.clear();
}

// Frees what Init made (PS2's CloseVehicle with the lights', the projectors' and the doors' releases)
// FUNCTION: GAME 0x4c1ec0
C_Vehicle::~C_Vehicle()
{
    int i;
    if (frame_name)
        delete[] frame_name;
    while (wheel_list)
    {
        S_wheel *node = wheel_list;
        wheel_list = node->next;
        if (node->name)
            delete[] node->name;
        delete node;
    }
    if (wheels)
        delete[] wheels;
    i = lamps.size();
    while (i--)
    {
        if (lamps[i].projector && !(lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR))
        {
            lamps[i].projector->LinkTo(NULL, 0);
            lamps[i].projector->Release();
            if (lamps[i].projector_light)
            {
                lamps[i].projector_light->LinkTo(NULL, 0);
                lamps[i].projector_light->Release();
            }
        }
    }
    lamps.clear();
    v_light_sector.clear();
    i = light_projectors.size();
    while (i--)
    {
        light_projectors[i].projector->LinkTo(NULL, 0);
        light_projectors[i].projector->Release();
        light_projectors[i].texture_2->Release();
        light_projectors[i].texture_3->Release();
        light_projectors[i].texture_1->Release();
        if (light_projectors[i].light)
        {
            light_projectors[i].light->LinkTo(NULL, 0);
            light_projectors[i].light->Release();
        }
    }
    light_projectors.clear();
    i = deform_zones_orig.size();
    while (i--)
    {
        if (deform_zones_orig[i].mesh)
            deform_zones_orig[i].mesh->Release();
        if (deform_zones_orig[i].material)
            deform_zones_orig[i].material->Release();
    }
    i = deform_zones.size();
    while (i--)
    {
        if (deform_zones[i].material)
            deform_zones[i].material->Release();
    }
    I3D_frame *frm = model_frame;
    if (frm)
    {
        delete (void *)frm->GetData();
        frm->m_UserData = 0;
        model_frame->Release();
    }
}

// PC only (PS2's is empty). Makes the projector and the light of a headlight frame, from the texture whose name is
// between the [] of the frame's property, and puts the light in *light. The projector is off and unlinked, InitLights
// switches them on with the lights; NULL where the property has no name or the driver no projector.
// FUNCTION: GAME 0x4c2440
I3D_projector *C_Vehicle::CreateLightProjector(I3D_frame *frm, I3D_light **light)
{
    const char *prop = frm->GetProperty();
    uint len = strlen(prop);
    if (len > 2)
    {
        uint n = 0;
        while (prop[n] != '[' && n < len)
            n++;
        if (n < len)
        {
            char name[0x80];
            strcpy(name, prop + n + 1);
            uint e = strlen(name);
            while (name[e] != ']' && e)
                e--;
            if (e)
            {
                name[e] = 0;
                I3D_projector *proj = (I3D_projector *)driver->CreateVisual(I3D_VISUAL_PROJECTOR);
                if (proj)
                {
                    proj->SetPos(frm->GetWorldPos());
                    proj->SetDir(frm->GetWorldDir(), 0.0f);
                    proj->SetScale(S_vector(8.0f, 5.0f, 20.0f));
                    proj->SetColor(S_vector(0.5f, 0.5f, 0.5f));
                    proj->SetMode(PROJECTOR_MODE_ADD_FADE);
                    proj->LinkTo(NULL, 0);
                    ITexture *texture;
                    if (!igraph->CreateITexture(name, "", 0, &texture))
                    {
                        proj->SetTexture(texture);
                        texture->Release();
                    }
                    proj->SetOrthogonal(false);
                    proj->SetOn(false);
                    proj->Update();
                    I3D_light *l = (I3D_light *)driver->CreateFrame(FRAME_LIGHT);
                    *light = l;
                    if (l)
                    {
                        l->SetPos(frm->GetWorldPos());
                        l->SetDir(frm->GetWorldDir(), 0.0f);
                        l->SetLightType(I3DLIGHT_SPOT);
                        l->SetMode(I3DLIGHTMODE_VERTEX | I3DLIGHTMODE_DYNAMIC_LM);
                        l->SetDiffusePower(2.0f);
                        l->SetRange(25.0f, 60.0f);
                        l->SetCone(0.52f, 1.22f);
                        l->SetDiffuse(S_vector(0.769f, 0.675f, 0.541f));
                        l->LinkTo(NULL, 0);
                        l->SetOn(false);
                        l->Update();
                    }
                    return proj;
                }
            }
        }
    }
    return NULL;
}

// PC only (PS2's is empty). The same for a headlight with three textures, the names between the [] of the frame's
// property, separated by commas: the projector, a light along the vehicle's z axis, the three textures and the frame go to
// the vector of the projectors' parts (PS2 S_LPROJECTOR) and the projector is returned; NULL where the property
// doesn't have them or a texture doesn't load.
// FUNCTION: GAME 0x4c29f0
I3D_projector *C_Vehicle::CreateSpecialLightProjector(I3D_frame *frm, I3D_light **light)
{
    const char *prop = frm->GetProperty();
    uint len = strlen(prop);
    if (len <= 2)
        return NULL;
    uint n = 0;
    while (prop[n] != '[' && n < len)
        n++;
    if (n < len)
    {
        n++;
        uint start1 = n;
        const char *name1 = prop + n;
        while (prop[n] != ',' && n < len)
            n++;
        if (n < len)
        {
            uint len1 = n - start1;
            n++;
            uint start2 = n;
            const char *name2 = prop + n;
            while (prop[n] != ',' && n < len)
                n++;
            if (n < len)
            {
                uint len2 = n - start2;
                n++;
                uint start3 = n;
                const char *name3 = prop + n;
                while (prop[n] != ']' && n < len)
                    n++;
                if (n < len)
                {
                    uint len3 = n - start3;
                    char texture_names[3][0x20];
                    strncpy(texture_names[0], name1, len1);
                    texture_names[0][len1] = 0;
                    strncpy(texture_names[1], name2, len2);
                    texture_names[1][len2] = 0;
                    strncpy(texture_names[2], name3, len3);
                    texture_names[2][len3] = 0;
                    I3D_projector *proj = (I3D_projector *)driver->CreateVisual(I3D_VISUAL_PROJECTOR);
                    if (proj)
                    {
                        proj->SetPos(frm->GetWorldPos());
                        proj->SetDir(frm->GetWorldDir(), 0.0f);
                        proj->SetScale(S_vector(8.0f, 5.0f, 20.0f));
                        proj->SetColor(S_vector(0.5f, 0.5f, 0.5f));
                        proj->SetMode(PROJECTOR_MODE_ADD_FADE);
                        proj->LinkTo(NULL, 0);
                        ITexture *tex1;
                        ITexture *tex2;
                        ITexture *tex3;
                        if (igraph->CreateITexture(texture_names[0], "", 0, &tex1))
                            proj->Release();
                        else
                        {
                            if (igraph->CreateITexture(texture_names[1], "", 0, &tex2))
                            {
                                proj->Release();
                                tex1->Release();
                                return NULL;
                            }
                            if (igraph->CreateITexture(texture_names[2], "", 0, &tex3))
                            {
                                proj->Release();
                                tex1->Release();
                                tex2->Release();
                                return NULL;
                            }
                            proj->SetOrthogonal(false);
                            proj->SetOn(false);
                            proj->Update();
                            I3D_light *l = (I3D_light *)driver->CreateFrame(FRAME_LIGHT);
                            *light = l;
                            if (l)
                            {
                                l->SetPos(frm->GetWorldPos());
                                l->SetDir(model_dir, 0.0f);
                                l->SetLightType(I3DLIGHT_SPOT);
                                l->SetMode(I3DLIGHTMODE_VERTEX | I3DLIGHTMODE_DYNAMIC_LM);
                                l->SetDiffusePower(2.0f);
                                l->SetRange(25.0f, 60.0f);
                                l->SetCone(0.52f, 1.22f);
                                l->SetDiffuse(S_vector(0.769f, 0.675f, 0.541f));
                                l->LinkTo(NULL, 0);
                                l->SetOn(false);
                                l->Update();
                            }
                            S_LPROJECTOR p;
                            memset(&p, 0, sizeof(p));
                            p.frame = frm;
                            p.projector = proj;
                            p.light = l;
                            p.texture_1 = tex1;
                            p.texture_2 = tex2;
                            p.texture_3 = tex3;
                            light_projectors.push_back(p);
                            return proj;
                        }
                    }
                }
            }
        }
    }
    return NULL;
}

// Takes the vehicle's effects away: the wheels' tracks off, their frames unlinked, the lights unlinked from the sector
// (VEHDEACT_*), and the sounds silenced
// FUNCTION: GAME 0x4c31e0
void C_Vehicle::Deactivate(uint flags)
{
    int i, j;
    if (flags & VEHDEACT_SLAIFS_OFF)
    {
        for (i = 0; i < num_wheels; i++)
        {
            for (j = wheels[i]->slaifs.size(); j--;)
            {
                wheels[i]->slaifs[j].laying = false;
                wheels[i]->slaifs[j].model_1->SetOn(false);
            }
        }
    }
    if (flags & VEHDEACT_UNLINK)
    {
        for (i = 0; i < num_wheels; i++)
        {
            SlaifEnd(i);
            for (j = wheels[i]->slaifs.size(); j--;)
            {
                wheels[i]->slaifs[j].model_1->LinkTo(NULL, 0);
                wheels[i]->slaifs[j].model_2->LinkTo(NULL, 0);
            }
        }
    }
    angular_velocity *= inv_model_rot_matrix;
    velocity *= inv_model_rot_matrix;
    for (j = lamps.size(); j--;)
    {
        if (lamps[j].projector && !(lamps[j].flags & LIGHTF_SPECIAL_PROJECTOR))
        {
            lamps[j].projector->LinkTo(NULL, 0);
            if (lamps[j].projector_light)
                lamps[j].projector_light->LinkTo(NULL, 0);
        }
    }
    for (j = light_projectors.size(); j--;)
    {
        light_projectors[j].projector->LinkTo(NULL, 0);
        if (light_projectors[j].light)
            light_projectors[j].light->LinkTo(NULL, 0);
    }
    SetDynamicCollsOn(false, false);
    SoundOff();
}

// Puts the vehicle back to the model's frame: the matrices and axes from its world matrix, the velocities turned
// into the vehicle's space, the wheels at their rest places, and the lights linked to the sector
// FUNCTION: GAME 0x4c3420
void C_Vehicle::Reset1()
{
    int j;
    model_frame->Update();
    inv_model_matrix = model_matrix = model_frame->GetMatrix();
    inv_model_matrix.Invert();
    model_rot_matrix = model_matrix;
    inv_model_rot_matrix = inv_model_matrix;
    model_rot_matrix(3).Zero();
    inv_model_rot_matrix(3).Zero();
    model_right = model_matrix(0);
    model_up = model_matrix(1);
    model_dir = model_matrix(2);
    model_pos = model_frame->GetWorldPos();
    world_pos = center_of_mass * model_matrix;
    model_sector = model_frame->GetParent();
    scene->SetFrameSectorPos(model_frame, world_pos);
    angular_velocity *= model_rot_matrix;
    velocity *= model_rot_matrix;
    for (int i = 0; i < num_wheels; i++)
    {
        S_wheel *w = wheels[i];
        const S_vector &p = w->frame->GetWorldPos();
        float f = -w->radius;
        w->world_pos = p;
        w->contact_pos = w->world_pos + model_up * f;
        for (j = w->slaifs.size(); j--;)
        {
            w->slaifs[j].model_1->LinkTo(scene->GetPrimarySector(), 0);
            w->slaifs[j].model_2->LinkTo(scene->GetPrimarySector(), 0);
        }
        w->flags &= ~(WHEELF_DAMAGED | WHEELF_RECORDED_SKID | WHEELF_SPINNING | WHEELF_SKIDDING |
            WHEELF_COLLISION);
        w->ground_coll = 0;
    }
    handbrake_snd_played = false;
    clutch_value = 1.0f;
    clutch_smoothed = 1.0f;
    smoke_timer = 0;
    drive_wheel_grounded = false;
    power_forward = 0.0f;
    power_reverse = 0.0f;
    horn = false;
    siren = false;
    exhaust_timer = 0;
    for (j = lamps.size(); j--;)
    {
        if (lamps[j].projector && !(lamps[j].flags & LIGHTF_SPECIAL_PROJECTOR))
        {
            lamps[j].projector->LinkTo(model_sector, 0);
            if (lamps[j].projector_light)
                lamps[j].projector_light->LinkTo(model_sector, 0);
        }
    }
    for (j = light_projectors.size(); j--;)
    {
        light_projectors[j].projector->LinkTo(model_sector, 0);
        if (light_projectors[j].light)
            light_projectors[j].light->LinkTo(model_sector, 0);
    }
    UpdateRotationWheels(1.0f);
    SetDynamicCollsOn(true, true);
    wake_request = true;
    brake_value = 0.0f;
    power_reverse = 0.0f;
    power_forward = 0.0f;
}

// Puts the vehicle back at its model's place, moving forward at start_speed (the engine on for a speed above 0): the
// wheels' frames at their rest, the matrices and axes, the controls and the wheels' state cleared, and with repair
// the damage and the deformations taken away
// FUNCTION: GAME 0x4c3860
void C_Vehicle::Reset(float start_speed, bool repair)
{
    int i, j;
    model_frame->Update();
    for (i = 0; i < num_wheels; i++)
    {
        S_wheel *w = wheels[i];
        if (w->flags & WHEELF_STEERED)
        {
            S_quat q;
            q.Make(S_vector(0.0f, 1.0f, 0.0f), 0.0f);
            w->parent->SetRot(q);
        }
        w->parent->SetPos(w->pos);
        w->parent->Update();
    }
    model_matrix = model_frame->GetMatrix();
    inv_model_matrix = model_matrix;
    // The original's Inverse argument temp is copied from inv_model_matrix (0x4c39a5); a named reference stops
    // VC6 forwarding the GetMatrix source pointer, as Invert()'s S_matrix(*this) lets it.
    S_matrix &im = inv_model_matrix;
    im.Inverse(S_matrix(im));
    model_rot_matrix = model_matrix;
    inv_model_rot_matrix = inv_model_matrix;
    model_rot_matrix(3).Zero();
    inv_model_rot_matrix(3).Zero();
    model_right = model_matrix(0);
    model_up = model_matrix(1);
    model_dir = model_matrix(2);
    model_pos = model_frame->GetWorldPos();
    world_pos = center_of_mass * model_matrix;
    model_sector = model_frame->GetParent();
    scene->SetFrameSectorPos(model_frame, world_pos);
    drive_wheel_grounded = false;
    angular_velocity.Zero();
    velocity.Zero();
    velocity_dir = velocity;
    skid_volume = 0.0f;
    vehicle_flags = VEHF_AWAKE;
    handbrake_timer = 0.0f;
    wake_request = false;
    speed = 0.0f;
    rotations = 0.0f;
    prev_rotations = 0;
    if (start_speed != 0.0f)
    {
        velocity = model_dir * start_speed;
        velocity_dir = velocity;
        velocity_dir.Normalize();
        speed = start_speed;
        SetEngineOn(true, true);
    }
    else
        SetEngineOn(false, true);
    engine_load = 0.0f;
    gear = 1;
    wanted_gear = 1;
    handbrake_value = 0.0f;
    brake_timer = 0.0f;
    clutch_engagement = 1.0f;
    steer = 0.0f;
    brake_value = 0.0f;
    engine_stalled = false;
    power_forward_applied = 0.0f;
    power_reverse_applied = 0.0f;
    steer_target = 0.0f;
    horn = false;
    siren = false;
    reverse_timer = 0.0f;
    steer_diff = 0.0f;
    for (i = num_wheels; i--;)
    {
        S_wheel *w = wheels[i];
        w->world_pos = w->frame->GetWorldPos();
        w->flags &= ~(WHEELF_SPINNING | WHEELF_BOTTOMED | WHEELF_LOCKED | WHEELF_SKIDDING | WHEELF_COLLISION);
        if (repair)
        {
            puncture_timer = 30000;
            w->flags &= ~(WHEELF_DROPPED_OUT | WHEELF_PUNCTURED);
            w->frame->SetOn(true);
        }
        w->next_slaif = 0;
        w->compression = 0;
        w->flags &= ~WHEELF_DAMAGED;
        w->ground_velocity.Zero();
        w->roll_dir.Zero();
        w->roll_angle = 0;
        w->material = 0;
        w->bump.Zero();
        w->bump_distance = 1000.0f;
        w->ground_coll = 0;
        w->particle_timer = 0;
        w->spring_force = 0;
    }
    gear_flags &= ~(GEARF_ENGAGING | GEARF_DISENGAGING | GEARF_SLIPPING | GEARF_SLIP_HOLD | GEARF_IDLE);
    clutch_value = 1.0f;
    clutch_smoothed = 1.0f;
    exhaust_timer = 0;
    smoke_timer = 0;
    velocity_angle = 0.0f;
    if (repair)
    {
        InitDamage();
        InitDeform(false);
    }
    handbrake_snd_played = false;
    for (j = lamps.size(); j--;)
    {
        if (lamps[j].projector && !(lamps[j].flags & LIGHTF_SPECIAL_PROJECTOR))
        {
            lamps[j].projector->LinkTo(model_sector, 0);
            if (lamps[j].projector_light)
                lamps[j].projector_light->LinkTo(model_sector, 0);
        }
    }
    for (j = light_projectors.size(); j--;)
    {
        light_projectors[j].projector->LinkTo(model_sector, 0);
        if (light_projectors[j].light)
            light_projectors[j].light->LinkTo(model_sector, 0);
    }
    UpdateRotationWheels(1.0f);
    SetDynamicCollsOn(true, true);
    motor_cut = false;
    wake_request = true;
    brake_value = 0.0f;
    power_reverse = 0.0f;
    power_forward = 0.0f;
}

// Readies the vehicle at the start of a mission: the model's matrices, the body's two dynamic collisions and one for
// each of the boxes it carries, the state a vehicle starts in, the wheels' skid mark models and their sizes, the seats,
// the sounds, the damage and the deformation, the projector lights and the axles
// FUNCTION: GAME 0x4c3fd0
void C_Vehicle::GameInit()
{
    int i, j;
    if (strips_l.size() || strips_r.size())
        has_strips = true;
    else
        has_strips = false;
    clutch_value = 1.0f;
    clutch_smoothed = 1.0f;
    lock_count = 0;
    handbrake_lock = false;
    lights = 0;
    old_lights = lights;
    gear_flags = GEARF_CLUTCH_ON;
    model_frame->Update();
    model_matrix = model_frame->GetMatrix();
    inv_model_matrix = model_matrix;
    inv_model_matrix.Invert();
    model_rot_matrix = model_matrix;
    inv_model_rot_matrix = inv_model_matrix;
    model_rot_matrix(3).Zero();
    inv_model_rot_matrix(3).Zero();
    model_right = model_matrix(0);
    model_up = model_matrix(1);
    model_dir = model_matrix(2);
    model_pos = model_frame->GetWorldPos();
    world_pos = center_of_mass * model_matrix;
    scene->SetFrameSectorPos(model_frame, world_pos);
    float radius = 0.0f;
    model_sector = model_frame->GetParent();
    turn_radius = 0.0f;

    // The body's collision, a box with the sphere around it
    S_vector box[8];
    box[0] = box_min;
    box[1] = box_max;
    box[2].x = box_min.x;
    box[2].y = box_min.y;
    box[2].z = box_max.z;
    box[3].x = box_min.x;
    box[3].y = box_max.y;
    box[3].z = box_min.z;
    box[4].x = box_min.x;
    box[4].y = box_max.y;
    box[4].z = box_max.z;
    box[5].x = box_max.x;
    box[5].y = box_min.y;
    box[5].z = box_min.z;
    box[6].x = box_max.x;
    box[6].y = box_min.y;
    box[6].z = box_max.z;
    box[7].x = box_max.x;
    box[7].y = box_max.y;
    box[7].z = box_min.z;
    for (i = 8; i--;)
    {
        const S_vector &v = box[i];
        if (v.Magnitude() > radius)
            radius = v.Magnitude();
    }
    radius += 0.1f;
    memset(&dyn_coll, 0, sizeof(dyn_coll));
    dyn_coll.type = centre_coll_settings.type;
    ((I3D_bsphere &)dyn_coll.bsphere).pos = model_frame->GetWorldPos();
    ((I3D_bsphere &)dyn_coll.bsphere).radius = radius;
    dyn_coll.bbox.min = box_min + S_vector(0.1f, 0.1f, 0.1f);
    const float &max_x = box_max.x;
    const float &max_y = box_max.y;
    const float &max_z = box_max.z;
    dyn_coll.bbox.max = S_vector(max_x - 0.1f, max_y - 0.1f, max_z - 0.1f);
    model_matrix = model_frame->GetMatrix();
    dyn_coll.matrix = &model_matrix;
    inv_model_matrix = model_matrix;
    inv_model_matrix.Invert();
    dyn_coll.inv_matrix = &inv_model_matrix;
    dyn_coll.owner = (C_actor *)callback_context;
    dyn_coll.frame = model_frame;
    dyn_coll.flags = DYNCOLLF_VEHICLE | DYNCOLLF_LOWER;

    // The same with the box's bottom lowered, the vehicle's second one
    box_min.y -= 0.5f;
    box[0] = box_min;
    box[1] = box_max;
    box[2].x = box_min.x;
    box[2].y = box_min.y;
    box[2].z = box_max.z;
    box[3].x = box_min.x;
    box[3].y = box_max.y;
    box[3].z = box_min.z;
    box[4].x = box_min.x;
    box[4].y = box_max.y;
    box[4].z = box_max.z;
    box[5].x = box_max.x;
    box[5].y = box_min.y;
    box[5].z = box_min.z;
    box[6].x = box_max.x;
    box[6].y = box_min.y;
    box[6].z = box_max.z;
    box[7].x = box_max.x;
    box[7].y = box_max.y;
    box[7].z = box_min.z;
    radius = 0.0f;
    for (i = 8; i--;)
    {
        const S_vector &v = box[i];
        if (v.Magnitude() > radius)
            radius = v.Magnitude();
    }
    radius += 0.1f;
    memset(&upper_coll, 0, sizeof(upper_coll));
    upper_coll.type = centre_coll_settings.type;
    ((I3D_bsphere &)upper_coll.bsphere).pos = model_frame->GetWorldPos();
    ((I3D_bsphere &)upper_coll.bsphere).radius = radius;
    upper_coll.bbox.min = box_min;
    upper_coll.bbox.max = box_max;
    upper_coll.matrix = &model_matrix;
    upper_coll.inv_matrix = &inv_model_matrix;
    upper_coll.owner = (C_actor *)callback_context;
    upper_coll.frame = model_frame;
    upper_coll.flags = DYNCOLLF_VEHICLE | DYNCOLLF_UPPER;
    box_min.y += 0.5f;

    // One more collision for each box the vehicle carries, and a pointer to each
    // Each settings record consumes two consecutive corners, minimum then maximum.
    int corner_pair = 0;
    for (i = 0; i < special_coll_boxes.size() / 2; corner_pair += 2, i++)
    {
        tDynamicCollObject coll;
        radius = 0.0f;
        box[0] = special_coll_boxes[corner_pair];
        box[1] = special_coll_boxes[corner_pair + 1];
        box[2].x = special_coll_boxes[corner_pair].x;
        box[2].y = special_coll_boxes[corner_pair].y;
        box[2].z = special_coll_boxes[corner_pair + 1].z;
        box[3].x = special_coll_boxes[corner_pair].x;
        box[3].y = special_coll_boxes[corner_pair + 1].y;
        box[3].z = special_coll_boxes[corner_pair].z;
        box[4].x = special_coll_boxes[corner_pair].x;
        box[4].y = special_coll_boxes[corner_pair + 1].y;
        box[4].z = special_coll_boxes[corner_pair + 1].z;
        box[5].x = special_coll_boxes[corner_pair + 1].x;
        box[5].y = special_coll_boxes[corner_pair].y;
        box[5].z = special_coll_boxes[corner_pair].z;
        box[6].x = special_coll_boxes[corner_pair + 1].x;
        box[6].y = special_coll_boxes[corner_pair].y;
        box[6].z = special_coll_boxes[corner_pair + 1].z;
        box[7].x = special_coll_boxes[corner_pair + 1].x;
        box[7].y = special_coll_boxes[corner_pair + 1].y;
        box[7].z = special_coll_boxes[corner_pair].z;
        for (j = 8; j--;)
            if (box[j].Magnitude() > radius)
                radius = box[j].Magnitude();
        radius += 0.1f;
        memset(&coll, 0, sizeof(coll));
        coll.type = special_coll_settings[i].type;
        ((I3D_bsphere &)coll.bsphere).pos = model_frame->GetWorldPos();
        ((I3D_bsphere &)coll.bsphere).radius = radius;
        coll.bbox.min = special_coll_boxes[corner_pair];
        coll.bbox.max = special_coll_boxes[corner_pair + 1];
        coll.matrix = &model_matrix;
        coll.inv_matrix = &inv_model_matrix;
        coll.owner = (C_actor *)callback_context;
        coll.frame = model_frame;
        coll.flags = DYNCOLLF_VEHICLE | DYNCOLLF_LOWER;
        special_colls.push_back(coll);
    }
    for (i = 0; i < special_colls.size(); i++)
        special_coll_ptrs.push_back(&special_colls[i]);

    // The state it starts in
    has_driver = false;
    damage_flags = 0;
    force_sum.Zero();
    torque_sum.Zero();
    special_dynamic_colls = false;
    dynamic_colls_on = false;
    upper_coll_on = false;
    SetDynamicCollsOn(true, true);
    drive_wheel_grounded = false;
    for (i = 0; i < 10; i++)
        unknown_c78[i] = 0;
    angular_velocity.Zero();
    velocity.Zero();
    velocity_dir = velocity;
    skid_volume = 0.0f;
    vehicle_flags = VEHF_AWAKE;
    handbrake_timer = 0.0f;
    lightness_timer = 0;
    exhaust_timer = 0;
    smoke_timer = 0;
    lightness = 1.0f;
    wake_request = false;
    odometer = 0.0f;
    speed = 0.0f;
    prev_speed = 0.0f;
    roll_speed = 0;
    prev_roll_speed = 0;
    rotations = 0.0f;
    prev_rotations = 0;
    velocity.Zero();
    angular_velocity.Zero();
    engine_on = false;
    engine_starting = false;
    engine_load = 0.0f;
    handbrake_value = 0.0f;
    brake_timer = 0.0f;
    clutch_engagement = 1.0f;
    gear = 1;
    wanted_gear = 1;
    speed_limit = 1000.0f;
    brake_value = 0.0f;
    engine_stalled = false;
    power_forward_applied = 0.0f;
    power_reverse_applied = 0.0f;
    steer_target = 0.0f;
    horn = false;
    siren = false;
    reverse_timer = 0.0f;
    power_forward = 0.0f;
    power_reverse = 0.0f;
    analog_steer = false;
    analog_power = false;
    analog_brake = false;
    analog_clutch = false;
    tank_fuel = 0.0f;
    steer_diff = 0.0f;
    steer = 0.0f;
    puncture_timer = 30000;
    rest_timer = 0;
    prev_power_forward = 0.0f;
    prev_power_reverse = 0;
    time_step = 0.0f;
    step_distance = 0.0f;
    front_axle_pos.Zero();
    rear_axle_pos.Zero();
    // The axles' centers, the middle of the front pair of wheels and of the rear one
    if (num_wheels > 1)
    {
        front_axle_pos = wheels[0]->pos + (wheels[1]->pos - wheels[0]->pos) * 0.5f;
        rear_axle_pos = wheels[num_wheels - 2]->pos + (wheels[num_wheels - 1]->pos - wheels[num_wheels - 2]->pos) * 0.5f;
    }

    // The wheels' state at the start
    for (i = num_wheels; i--;)
    {
        S_wheel *w = wheels[i];
        w->world_pos = w->frame->GetWorldPos();
        w->next_slaif = 0;
        w->flags &= ~(WHEELF_SKIDDING | WHEELF_SPINNING | WHEELF_COLLISION | WHEELF_BOTTOMED | WHEELF_LOCKED |
            WHEELF_PUNCTURED | WHEELF_DROPPED_OUT | WHEELF_DAMAGED | WHEELF_RECORDED_SKID);
        w->compression = 0.0f;
        w->ground_velocity.Zero();
        w->roll_dir.Zero();
        w->roll_angle = 0.0f;
        I3D_frame *wheel_frame = w->frame;
        w->material = 0;
        w->bump.Zero();
        w->bump_distance = 1000.0f;
        w->ground_coll = 0;
        wheel_frame->SetOn(true);
        w->particle_timer = 0.0f;
        w->surface = 0;
        w->spring_force = 0.0f;
        w->spin = 0.0f;
        w->roll_travel.Zero();
        w->rest_travel.Zero();
        w->spin_rate = 0.7f;
        if (w->tyre > 0)
        {
            int n;
            for (n = v_tyre[w->tyre].surfaces->size(); n--;)
            {
                if ((*v_tyre[w->tyre].surfaces)[n].material == w->material)
                    break;
            }
            w->surface = n;
        }
    }

    // The skid mark models of the wheels, a pair of them for each of num_slaifs, and the sizes the wheels' frames name
    if (!(init_flags & VEHINITF_NO_SLAIFS))
    {
        for (i = num_wheels; i--;)
        {
            const char *prop = wheels[i]->parent->GetProperty();
            const uint len = strlen(prop);
            if (len > 2)
            {
                uint n = 0;
                while (prop[n] != '[' && n < len)
                    n++;
                if (n < len)
                {
                    // STRING: GAME 0x634c50
                    sscanf(prop + n + 1, "%f", &wheels[i]->width);
                    wheels[i]->width *= 0.01f;
                }
            }
            for (j = 0; j < num_slaifs; j++)
            {
                I3D_model *m1 = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                I3D_model *m2 = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
                if (m1 && m2)
                {
                    // STRING: GAME 0x634c40
                    LS3D_RESULT r1 = model_cache.Open(m1, "shlaif01.i3d", 0, NULL, NULL, NULL);
                    // STRING: GAME 0x634c30
                    LS3D_RESULT r2 = model_cache.Open(m2, "shlaif02.i3d", 0, NULL, NULL, NULL);
                    if (r1 == I3D_OK && r2 == I3D_OK)
                    {
                        S_SLAIF slaif;
                        slaif.model_1 = m1;
                        slaif.model_2 = m2;
                        slaif.model_1->LinkTo(scene->GetPrimarySector(), 0);
                        slaif.visual_1 = slaif.model_1->GetChild(0);
                        slaif.model_1->SetOn(false);
                        slaif.model_1->Update();
                        slaif.model_2->LinkTo(scene->GetPrimarySector(), 0);
                        slaif.visual_2 = slaif.model_2->GetChild(0);
                        slaif.model_2->SetOn(false);
                        slaif.model_2->Update();
                        slaif.join_on = false;
                        slaif.laying = false;
                        wheels[i]->slaifs.push_back(slaif);
                    }
                    else
                    {
                        m1->Release();
                        m2->Release();
                        i = 0;
                        j = num_slaifs;
                    }
                }
                else
                {
                    if (m1)
                        m1->Release();
                    if (m2)
                        m2->Release();
                }
            }
        }
    }

    for (i = seats.size(); i--;)
        seats[i].mass = 0.0f;
    SetSeatMass(0, 0.0f);
    handbrake_snd_played = false;
    velocity_angle = 0.0f;
    InitSounds(&init);
    AddSoundsToSectors();
    InitDeformGlassTexture(init.glass_texture, init.glass_alpha_texture);
    InitDamage();
    InitDeform(true);
    ClearBodyCollAddTrack(&body_colls);
    body_hit = true;
    motor_cut = false;
    special_dynamic_colls = false;
    AddProjectorLightsToSectors();
    grip_bonus = 0.0f;
    power_boost = 1.0f;
    steer_to_point = false;
    steer_point.Zero();
    slip_engagement = -1.0f;
    bump_factor = 1.0f;
    on_bridge = false;
    unknown_140 = 0;
    brake_force_max = 0.0f;
    side_force_max = 0.0f;
    unknown_150 = 0;
    gear_snd_index = 0;
    auto_gearing = true;
    wheel_grip_moment = 0.0f;
    steer_max = 0.0f;
    motor_cut_engine_on = false;
    strip_u_l = 0.0f;
    strip_u_r = 0.0f;
    start_timer = 0.0f;
    UpdateAxis();
    still_timer = 0;
    still_pos = model_pos;
}

// Ends the vehicle's life in a mission: the dynamic collisions off, the sounds released, the wheels' frames back at
// their rest and their tracks released, the deformations and the lights cleared, the sounds and projector lights taken
// from the sectors
// FUNCTION: GAME 0x4c55a0
void C_Vehicle::GameDone()
{
    SetDynamicCollsOn(false, false);
    special_colls.clear();
    special_coll_ptrs.clear();
    ReleaseSounds();
    for (S_wheel *w = wheel_list; w; w = w->next)
    {
        if (w->flags & WHEELF_STEERED)
        {
            S_quat q;
            q.Make(S_vector(0.0f, 1.0f, 0.0f), 0.0f);
            w->parent->SetRot(q);
            w->parent->Update();
        }
        w->frame->SetOn(true);
    }
    for (int i = 0; i < num_wheels; i++)
    {
        SlaifEnd(i);
        wheels[i]->parent->SetPos(wheels[i]->pos);
        wheels[i]->parent->Update();
        for (int j = wheels[i]->slaifs.size(); j--;)
        {
            wheels[i]->slaifs[j].model_1->Release();
            wheels[i]->slaifs[j].model_2->Release();
        }
        wheels[i]->slaifs.clear();
    }
    InitDeform(false);
    lights = 0;
    DoLights(0.1f);
    DeleteSoundsFromSectors();
    DeleteProjectorLightsFromSectors();
}

// The user tyre first, then a copy of each, as PS2's
// FUNCTION: GAME 0x4c5820
bool C_Vehicle::SetTyres(const std::vector<S_TYRE> *tyres)
{
    CloseTyres();
    S_TYRE t;
    memset(&t, 0, sizeof(t));
    t.id = 0;
    // STRING: GAME 0x634c54
    strcpy(t.name, "user");
    v_tyre.push_back(t);
    for (uint i = 0; i < tyres->size(); i++)
    {
        v_tyre.push_back((*tyres)[i]);
        v_tyre[v_tyre.size() - 1].surfaces = new std::vector<S_SRFC>;
        for (uint j = 0; j < (*tyres)[i].surfaces->size(); j++)
            v_tyre[v_tyre.size() - 1].surfaces->push_back((*(*tyres)[i].surfaces)[j]);
    }
    return true;
}

// The surfaces of each tyre, from the last one, through a local (the original reads the element once)
// FUNCTION: GAME 0x4c5b80
void C_Vehicle::CloseTyres()
{
    for (int i = v_tyre.size(); i--;)
    {
        std::vector<S_SRFC> *s = v_tyre[i].surfaces;
        if (s)
            delete s;
    }
    v_tyre.clear();
}

// FUNCTION: GAME 0x4c5c10
bool C_Vehicle::SetVehicleMaterials(const std::vector<S_VEH_MATERIAL> *materials)
{
    CloseVehicleMaterials();
    int i = 0xff;
    while (i--)
        s_material_conv_tbl[i] = 0;
    for (uint j = 0; j < materials->size(); j++)
    {
        v_materials.push_back((*materials)[j]);
        s_material_conv_tbl[(*materials)[j].id] = j;
    }
    return true;
}

// FUNCTION: GAME 0x4c5c80
void C_Vehicle::CloseVehicleMaterials()
{
    v_materials.clear();
}

// FUNCTION: GAME 0x4c5cc0
bool C_Vehicle::SetParticles(const std::vector<S_VEH_PARTICLE> *particles)
{
    CloseParticles();
    for (uint i = 0; i < particles->size(); i++)
        v_particle.push_back((*particles)[i]);
    return true;
}

// FUNCTION: GAME 0x4c5f80
void C_Vehicle::CloseParticles()
{
    for (int i = v_particle.size(); i--;)
    {
        if (v_particle[i].emitor)
        {
            v_particle[i].emitor->LinkTo(NULL, 0);
            v_particle[i].emitor->Release();
        }
    }
    v_particle.clear();
}

// PS2's without its test of the wheel's number
// FUNCTION: GAME 0x4c6010
S_vector C_Vehicle::GetWheelCamPos(int wheel, const S_vector &offset)
{
    S_vector pos = offset;
    if (!(wheel % 2))
    {
        pos.x = -pos.x;
        pos.x -= wheels[wheel]->cam_offset;
    }
    else
        pos.x += wheels[wheel]->cam_offset;
    pos += wheels[wheel]->pos;
    return pos;
}

// Takes the car's parameters over, converted (km/h, degrees, percent and revolutions per minute to metres per second,
// radians, fractions and revolutions per second). A value out of range fails the call, or with INITCARF_FORCE is
// replaced in the init by the vehicle's own (PS2 name)
// FUNCTION: GAME 0x4c60a0
bool C_Vehicle::InitCar(S_CARINIT *init, uint flags)
{
    bool force = flags & INITCARF_FORCE;
    int i, k;

    unknown_2c4 = S_vector(init->unknown_610, init->unknown_614, init->unknown_618);
    unknown_2d0 = init->unknown_61c;
    has_roof = init->has_roof;
    own_body_material = init->own_body_material;
    if (init->body_friction < 0)
    {
        if (!force)
            return false;
        init->body_friction = body_friction;
    }
    else
        body_friction = init->body_friction;
    if (init->body_bounce < 1.0f)
    {
        if (!force)
            return false;
        init->body_bounce = body_bounce;
    }
    else
        body_bounce = init->body_bounce;
    traction_control_gear = init->traction_control_gear;
    antilock = init->antilock;
    stability_control = init->stability_control;
    if (init->fixed_steering)
        control_mode = VEHCONTROL_FIXED_STEERING;
    else
        control_mode = VEHCONTROL_NORMAL;
    strip_speed = init->strip_speed;
    if (init->exhaust_particle < 0)
    {
        if (!force)
            return false;
        init->exhaust_particle = exhaust_particle;
    }
    else
        exhaust_particle = init->exhaust_particle;
    if (init->max_speed < 0)
    {
        if (!force)
            return false;
        init->max_speed = max_speed * 3.6f;
    }
    else
        max_speed = init->max_speed / 3.6f;
    if (init->exhaust_speed_min < 0)
    {
        if (!force)
            return false;
        init->exhaust_speed_min = exhaust_speed_min;
    }
    else
        exhaust_speed_min = init->exhaust_speed_min;
    if (init->exhaust_speed_max < init->exhaust_speed_min)
    {
        if (!force)
            return false;
        init->exhaust_speed_max = exhaust_speed_max;
    }
    else
        exhaust_speed_max = init->exhaust_speed_max;
    if (init->inertia_y <= 0)
    {
        if (!force)
            return false;
        init->inertia_y = 1.0f / empty_inv_inertia.y;
    }
    else
        empty_inv_inertia.y = 1.0f / init->inertia_y;
    if (init->inertia_z <= 0)
    {
        if (!force)
            return false;
        init->inertia_z = 1.0f / empty_inv_inertia.z;
    }
    else
        empty_inv_inertia.z = 1.0f / init->inertia_z;
    if (init->inertia_x <= 0)
    {
        if (!force)
            return false;
        init->inertia_x = 1.0f / empty_inv_inertia.x;
    }
    else
        empty_inv_inertia.x = 1.0f / init->inertia_x;
    inv_inertia = empty_inv_inertia;
    if (!(init->center_of_mass_frac_z < 0 || init->center_of_mass_frac_z > 1.001f))
        center_of_mass_frac_z = init->center_of_mass_frac_z;
    else
    {
        if (!force)
            return false;
        init->center_of_mass_frac_z = center_of_mass_frac_z;
    }
    if (center_of_mass_frac_z > 1.0f)
        center_of_mass_frac_z = 1.0f;
    if (!(init->center_of_mass_frac_y < 0 || init->center_of_mass_frac_y > 1.001f))
        center_of_mass_frac_y = init->center_of_mass_frac_y;
    else
    {
        if (!force)
            return false;
        init->center_of_mass_frac_y = center_of_mass_frac_y;
    }
    if (center_of_mass_frac_y > 1.0f)
        center_of_mass_frac_y = 1.0f;
    if (!(init->center_of_mass_frac_x < 0 || init->center_of_mass_frac_x > 1.001f))
        center_of_mass_frac_x = init->center_of_mass_frac_x;
    else
    {
        if (!force)
            return false;
        init->center_of_mass_frac_x = center_of_mass_frac_x;
    }
    if (center_of_mass_frac_x > 1.0f)
        center_of_mass_frac_x = 1.0f;
    empty_center_of_mass.x = (box_max.x - box_min.x) * center_of_mass_frac_x + box_min.x;
    empty_center_of_mass.y = (box_max.y - box_min.y) * center_of_mass_frac_y + box_min.y;
    empty_center_of_mass.z = (box_max.z - box_min.z) * center_of_mass_frac_z + box_min.z;
    center_of_mass = empty_center_of_mass;
    if (init->gravity <= 0)
    {
        if (!force)
            return false;
        init->gravity = gravity;
    }
    else
        gravity = init->gravity;
    if (init->mass <= 0)
    {
        if (!force)
            return false;
        init->mass = empty_mass;
    }
    else
        empty_mass = init->mass;
    mass = empty_mass;
    weight_force = S_vector(0.0f, -mass * gravity, 0.0f);
    if (init->brake_ramp_time <= 0)
    {
        if (!force)
            return false;
        init->brake_ramp_time = brake_ramp_time;
    }
    else
        brake_ramp_time = init->brake_ramp_time;
    if (init->brake_force < 0)
    {
        if (!force)
            return false;
        init->brake_force = brake_force * .001f;
    }
    else
        brake_force = init->brake_force * 1000.0f;
    if (init->handbrake_ramp_time <= 0)
    {
        if (!force)
            return false;
        init->handbrake_ramp_time = handbrake_ramp_time;
    }
    else
        handbrake_ramp_time = init->handbrake_ramp_time;
    if (init->handbrake_force < 0)
    {
        if (!force)
            return false;
        init->handbrake_force = handbrake_force * .001f;
    }
    else
        handbrake_force = init->handbrake_force * 1000.0f;
    drive_wheel_radius = 0.0001f;
    drive_wheel_circumference = 0.01f;
    for (i = 0; i < num_axles; i++)
    {
        for (int j = 2 * i; j < 2 * i + 2; j++)
        {
            if (init->spring_stiffness[i] <= 0)
            {
                if (!force)
                    return false;
                init->spring_stiffness[i] = wheels[j]->spring_stiffness * .001f;
            }
            else
                wheels[j]->spring_stiffness = init->spring_stiffness[i] * 1000.0f;
            if (init->spring_length[i] <= 0.009f)
            {
                if (!force)
                    return false;
                init->spring_length[i] = wheels[j]->spring_length;
            }
            else
                wheels[j]->spring_length = init->spring_length[i];
            if (init->damping_extend[i] <= 0)
            {
                if (!force)
                    return false;
                init->damping_extend[i] = wheels[j]->damping_extend;
            }
            else
                wheels[j]->damping_extend = init->damping_extend[i];
            if (init->damping_compress[i] <= 0)
            {
                if (!force)
                    return false;
                init->damping_compress[i] = wheels[j]->damping_compress;
            }
            else
                wheels[j]->damping_compress = init->damping_compress[i];

            if (init->tyre_id[i] < 0)
            {
                if (!force)
                    return false;
                init->tyre_id[i] = 0;
            }
            else
                wheels[j]->tyre_id = init->tyre_id[i];
            for (k = C_Vehicle::v_tyre.size(); k--;)
                if (wheels[j]->tyre_id == C_Vehicle::v_tyre[k].id)
                    break;
            wheels[j]->tyre = k;
            if (k < 0)
                wheels[j]->tyre_id = -1;
            wheels[j]->material = 0;

            if (init->grip_max[i] <= 0)
            {
                if (!force)
                    return false;
                init->grip_max[i] = wheels[j]->grip_max * .001f;
            }
            else
                wheels[j]->grip_max = init->grip_max[i] * 1000.0f;
            if (init->slip_angle[i] < 1.0f)
            {
                if (!force)
                    return false;
                init->slip_angle[i] = wheels[j]->slip_angle * (180.0f / PI);
            }
            else
                wheels[j]->slip_angle = init->slip_angle[i] * (PI / 180.0f);
            if (init->skid_factor[i] < 0)
            {
                if (!force)
                    return false;
                init->skid_factor[i] = wheels[j]->skid_factor;
            }
            else
                wheels[j]->skid_factor = init->skid_factor[i];
            if (init->spin_speed[i] < 0)
            {
                if (!force)
                    return false;
                init->spin_speed[i] = wheels[j]->spin_speed * 3.6f;
            }
            else
                wheels[j]->spin_speed = init->spin_speed[i] / 3.6f;
            if (init->grip_long_max[i] <= 0)
            {
                if (!force)
                    return false;
                init->grip_long_max[i] = wheels[j]->grip_long_max;
            }
            else
                wheels[j]->grip_long_max = init->grip_long_max[i];
            if (init->grip_long_min[i] <= 0)
            {
                if (!force)
                    return false;
                init->grip_long_min[i] = wheels[j]->grip_long_max - wheels[j]->grip_long_range;
            }
            else
                wheels[j]->grip_long_range = wheels[j]->grip_long_max - init->grip_long_min[i];
            if (init->grip_lat_max[i] <= 0)
            {
                if (!force)
                    return false;
                init->grip_lat_max[i] = wheels[j]->grip_lat_max;
            }
            else
                wheels[j]->grip_lat_max = init->grip_lat_max[i];
            if (init->grip_lat_min[i] <= 0)
            {
                if (!force)
                    return false;
                init->grip_lat_min[i] = wheels[j]->grip_lat_max - wheels[j]->grip_lat_range;
            }
            else
                wheels[j]->grip_lat_range = wheels[j]->grip_lat_max - init->grip_lat_min[i];
            if (init->rolling_friction[i] < 0)
            {
                if (!force)
                    return false;
                init->rolling_friction[i] = wheels[j]->rolling_friction;
            }
            else
                wheels[j]->rolling_friction = init->rolling_friction[i];
            if (init->flat_grip_max[i] <= 0)
            {
                if (!force)
                    return false;
                init->flat_grip_max[i] = wheels[j]->flat_grip_max * .001f;
            }
            else
                wheels[j]->flat_grip_max = init->flat_grip_max[i] * 1000.0f;
            if (init->flat_slip_angle[i] < 1.0f)
            {
                if (!force)
                    return false;
                init->flat_slip_angle[i] = wheels[j]->flat_slip_angle * (180.0f / PI);
            }
            else
                wheels[j]->flat_slip_angle = init->flat_slip_angle[i] * (PI / 180.0f);
            if (init->flat_skid_factor[i] < 0)
            {
                if (!force)
                    return false;
                init->flat_skid_factor[i] = wheels[j]->flat_skid_factor;
            }
            else
                wheels[j]->flat_skid_factor = init->flat_skid_factor[i];
            if (init->flat_spin_speed[i] < 0)
            {
                if (!force)
                    return false;
                init->flat_spin_speed[i] = wheels[j]->flat_spin_speed * 3.6f;
            }
            else
                wheels[j]->flat_spin_speed = init->flat_spin_speed[i] / 3.6f;
            if (init->flat_grip_long_max[i] <= 0)
            {
                if (!force)
                    return false;
                init->flat_grip_long_max[i] = wheels[j]->flat_grip_long_max;
            }
            else
                wheels[j]->flat_grip_long_max = init->flat_grip_long_max[i];
            if (init->flat_grip_long_min[i] <= 0)
            {
                if (!force)
                    return false;
                init->flat_grip_long_min[i] = wheels[j]->flat_grip_long_max - wheels[j]->flat_grip_long_range;
            }
            else
                wheels[j]->flat_grip_long_range = wheels[j]->flat_grip_long_max - init->flat_grip_long_min[i];
            if (init->flat_grip_lat_max[i] <= 0)
            {
                if (!force)
                    return false;
                init->flat_grip_lat_max[i] = wheels[j]->flat_grip_lat_max;
            }
            else
                wheels[j]->flat_grip_lat_max = init->flat_grip_lat_max[i];
            if (init->flat_grip_lat_min[i] <= 0)
            {
                if (!force)
                    return false;
                init->flat_grip_lat_min[i] = wheels[j]->flat_grip_lat_max - wheels[j]->flat_grip_lat_range;
            }
            else
                wheels[j]->flat_grip_lat_range = wheels[j]->flat_grip_lat_max - init->flat_grip_lat_min[i];
            if (init->flat_rolling_friction[i] < 0)
            {
                if (!force)
                    return false;
                init->flat_rolling_friction[i] = wheels[j]->flat_rolling_friction;
            }
            else
                wheels[j]->flat_rolling_friction = init->flat_rolling_friction[i];
            if (!(init->steer_pct[i] < 0 || init->steer_pct[i] > 100.0f))
                wheels[j]->steer_ratio = init->steer_pct[i] / 100.0f;
            else
            {
                if (!force)
                    return false;
                init->steer_pct[i] = wheels[j]->steer_ratio * 100.0f;
            }
            if (init->axle_drive[i])
                wheels[j]->flags |= WHEELF_DRIVE;
            else
                wheels[j]->flags &= ~WHEELF_DRIVE;
            if (init->axle_steered[i])
                wheels[j]->flags |= WHEELF_STEERED;
            else
                wheels[j]->flags &= ~WHEELF_STEERED;
            if (init->axle_handbrake[i])
                wheels[j]->flags |= WHEELF_HANDBRAKE;
            else
                wheels[j]->flags &= ~WHEELF_HANDBRAKE;
            wheels[j]->flags &= ~WHEELF_STRIP;
            for (k = strips_l.size(); k--;)
                if ((strips_l[k].kind & STRIPF_DYNAMIC) && strips_l[k].number == j)
                {
                    wheels[j]->flags |= WHEELF_STRIP;
                    break;
                }
            if (k < 0)
                for (k = strips_r.size(); k--;)
                    if ((strips_r[k].kind & STRIPF_DYNAMIC) && strips_r[k].number == j)
                    {
                        wheels[j]->flags |= WHEELF_STRIP;
                        break;
                    }
            if (j % 2)
            {
                if (init->brake_pct_right[i] < 0)
                {
                    if (!force)
                        return false;
                    init->brake_pct_right[i] = this->init.brake_pct_right[i];
                }
                else
                    wheels[j]->brake_force = init->brake_pct_right[i] * brake_force / 100.0f;
            }
            else
            {
                if (init->brake_pct_left[i] < 0)
                {
                    if (!force)
                        return false;
                    init->brake_pct_left[i] = this->init.brake_pct_left[i];
                }
                else
                    wheels[j]->brake_force = init->brake_pct_left[i] * brake_force / 100.0f;
            }
            if (!(init->skid_angle[i] < 1.0f || init->skid_angle[i] > 90.0f))
                wheels[j]->skid_angle = init->skid_angle[i] * (PI / 180.0f);
            else
            {
                if (!force)
                    return false;
                init->skid_angle[i] = wheels[j]->skid_angle * (180.0f / PI);
            }
            if (init->skid_snd_angle_min[i] > init->skid_snd_angle_max[i])
                return false;
            if (!(init->skid_snd_angle_min[i] < 1.0f || init->skid_snd_angle_min[i] > 90.0f))
                wheels[j]->skid_snd_angle_min = init->skid_snd_angle_min[i] * (PI / 180.0f);
            else
            {
                if (!force)
                    return false;
                init->skid_snd_angle_min[i] = wheels[j]->skid_snd_angle_min * (180.0f / PI);
            }
            if (!(init->skid_snd_angle_max[i] < 1.0f || init->skid_snd_angle_max[i] > 90.0f))
                wheels[j]->skid_snd_angle_max = init->skid_snd_angle_max[i] * (PI / 180.0f);
            else
            {
                if (!force)
                    return false;
                init->skid_snd_angle_max[i] = wheels[j]->skid_snd_angle_max * (180.0f / PI);
            }
            if (wheels[j]->flags & WHEELF_DRIVE)
            {
                float circumference = wheels[j]->radius * 6.283185f; // not 2.0f * PI: that is one bit more
                if (circumference > drive_wheel_circumference)
                {
                    drive_wheel_circumference = circumference;
                    drive_wheel_radius = wheels[j]->radius;
                }
            }
            wheels[j]->bump_flat_max = init->bump_flat_max;
            wheels[j]->bump_flat_min = init->bump_flat_min;
            wheels[j]->bump_len_max = init->bump_len_max;
            wheels[j]->bump_len_min = init->bump_len_min;
            wheels[j]->bump_height_max = init->bump_height_max;
        }
    }
    own_bumps = init->own_bumps;
    forward_force_max = 0;
    for (i = 0; i < num_wheels; i++)
        forward_force_max += wheels[i]->brake_force;
    num_drive_wheels = 0;
    for (i = 0; i < num_wheels; i++)
        if (wheels[i]->flags & WHEELF_DRIVE)
            num_drive_wheels += 1.0f;
    if (!(init_flags & VEHINITF_NO_RUNNING_GEAR) && num_drive_wheels == 0)
        return false;
    // the angles: the init's are in degrees, the members' in radians
    if (init->steer_max_slow <= 0.0f || init->steer_max_slow > 50.0f)
    {
        if (!force)
            return false;
        init->steer_max_slow = steer_max_slow * (180.0f / PI);
    }
    else
        steer_max_slow = init->steer_max_slow * (PI / 180.0f);
    if (init->steer_max_fast <= 0.0f || init->steer_max_fast > 50.0f)
    {
        if (!force)
            return false;
        init->steer_max_fast = steer_max_fast * (180.0f / PI);
    }
    else
        steer_max_fast = init->steer_max_fast * (PI / 180.0f);
    if (init->steer_diff_max < 0.0f || init->steer_diff_max > 50.0f || init->steer_diff_max > init->steer_max_slow)
    {
        if (!force)
            return false;
        init->steer_diff_max = steer_diff_max * (180.0f / PI);
    }
    else
        steer_diff_max = init->steer_diff_max * (PI / 180.0f);
    if (init->steer_speed_slow <= 0.0f)
    {
        if (!force)
            return false;
        init->steer_speed_slow = steer_speed_slow * (180.0f / PI);
    }
    else
        steer_speed_slow = init->steer_speed_slow * (PI / 180.0f);
    if (init->steer_back_speed_slow <= 0.0f)
    {
        if (!force)
            return false;
        init->steer_back_speed_slow = steer_back_speed_slow * (180.0f / PI);
    }
    else
        steer_back_speed_slow = init->steer_back_speed_slow * (PI / 180.0f);
    if (init->steer_speed_fast <= 0.0f)
    {
        if (!force)
            return false;
        init->steer_speed_fast = steer_speed_fast * (180.0f / PI);
    }
    else
        steer_speed_fast = init->steer_speed_fast * (PI / 180.0f);
    if (init->steer_back_speed_fast <= 0.0f)
    {
        if (!force)
            return false;
        init->steer_back_speed_fast = steer_back_speed_fast * (180.0f / PI);
    }
    else
        steer_back_speed_fast = init->steer_back_speed_fast * (PI / 180.0f);
    if (init->drag_coef < 0.029f || init->drag_coef > 1.331f)
    {
        if (!force)
            return false;
        init->drag_coef = drag_coef;
    }
    else
        drag_coef = init->drag_coef;
    if (init->drag_area < 0.0f)
    {
        if (!force)
            return false;
        init->drag_area = drag_area;
    }
    else
        drag_area = init->drag_area;
    if (init->downforce_front_coef < 0.029f || init->downforce_front_coef > 1.331f)
    {
        if (!force)
            return false;
        init->downforce_front_coef = downforce_front_coef;
    }
    else
        downforce_front_coef = init->downforce_front_coef;
    if (init->downforce_front_area < 0.0f)
    {
        if (!force)
            return false;
        init->downforce_front_area = downforce_front_area;
    }
    else
        downforce_front_area = init->downforce_front_area;
    if (init->downforce_rear_coef < 0.029f || init->downforce_rear_coef > 1.331f)
    {
        if (!force)
            return false;
        init->downforce_rear_coef = downforce_rear_coef;
    }
    else
        downforce_rear_coef = init->downforce_rear_coef;
    if (init->downforce_rear_area < 0.0f)
    {
        if (!force)
            return false;
        init->downforce_rear_area = downforce_rear_area;
    }
    else
        downforce_rear_area = init->downforce_rear_area;
    downforce_front_pos.x = empty_center_of_mass.x;
    downforce_front_pos.y = empty_center_of_mass.y;
    downforce_front_pos.z = box_max.z;
    downforce_rear_pos.x = empty_center_of_mass.x;
    downforce_rear_pos.y = empty_center_of_mass.y;
    downforce_rear_pos.z = box_min.z;
    // the engine's revolutions: the init's are a minute's, the members' a second's
    if (init->power_rotations < 0.0f)
    {
        if (!force)
            return false;
        init->power_rotations = power_rotations_init * 60.0f;
    }
    else
        power_rotations_init = init->power_rotations / 60.0f;
    if (init->max_rotations <= init->power_rotations)
    {
        if (!force)
            return false;
        init->max_rotations = max_rotations * 60.0f;
    }
    else
        max_rotations = init->max_rotations / 60.0f;
    if (init->min_rotations <= 0.0f || init->min_rotations > init->power_rotations)
    {
        if (!force)
            return false;
        init->min_rotations = min_rotations * 60.0f;
    }
    else
        min_rotations = init->min_rotations / 60.0f;
    unknown_558 = min_rotations * 0.5f;
    if (init->clutch_moment < 0.0f)
    {
        if (!force)
            return false;
    }
    else
        clutch_moment = init->clutch_moment;
    if (init->clutch_disengage_time < 0.0f)
    {
        if (!force)
            return false;
        init->clutch_disengage_time = 1.0f / clutch_disengage_rate;
    }
    else
        clutch_disengage_rate = 1.0f / init->clutch_disengage_time;
    if (init->clutch_engage_time < 0.0f)
    {
        if (!force)
            return false;
        init->clutch_engage_time = 1.0f / clutch_engage_rate;
    }
    else
        clutch_engage_rate = 1.0f / init->clutch_engage_time;
    if (init->clutch_slip_rotations < 0.0f || init->clutch_slip_rotations > init->clutch_full_rotations)
    {
        if (!force)
            return false;
        init->clutch_slip_rotations = clutch_slip_rotations * 60.0f;
    }
    else
        clutch_slip_rotations = init->clutch_slip_rotations / 60.0f;
    if (init->clutch_bite_rotations > init->clutch_full_rotations)
    {
        if (!force)
            return false;
        init->clutch_bite_rotations = clutch_bite_rotations * 60.0f;
    }
    else
        clutch_bite_rotations = init->clutch_bite_rotations / 60.0f;
    if (init->clutch_full_rotations > init->power_rotations)
    {
        if (!force)
            return false;
        init->clutch_full_rotations = clutch_full_rotations * 60.0f;
    }
    else
        clutch_full_rotations = init->clutch_full_rotations / 60.0f;
    // the gears: their number, the reverse's ratio, then the others'
    if (init->num_gears < 1.0f || init->num_gears > 10.0f)
    {
        if (!force)
            return false;
        init->num_gears = (float)num_gears;
    }
    else
        num_gears = (int)init->num_gears;
    // the gears 1 to 10, the loops counting from 2 for gear i - 1 (counting from 1 changes the code)
    for (i = 2; i < 12; i++)
    {
        if (init->gear_ratios[i - 1] < 0.0f)
        {
            if (!force)
                return false;
            init->gear_ratios[i - 1] = gear_ratios[i - 1];
        }
        else
            gear_ratios[i - 1] = init->gear_ratios[i - 1];
    }
    if (init->gear_ratios[0] < 0.0f)
    {
        if (!force)
            return false;
        init->gear_ratios[0] = reverse_gear_ratio;
    }
    else
        reverse_gear_ratio = init->gear_ratios[0];
    gear_ratios[0] = gear_ratios[1];
    top_gear_speed = drive_wheel_circumference / gear_ratios[num_gears] * max_rotations;
    // the gears' shift points, in percents between the idle's and the highest revolutions
    for (i = 2; i < 12; i++)
    {
        if (init->upshift_rotations_pct[i - 1] < 0.0f || init->upshift_rotations_pct[i - 1] > 100.0001f)
        {
            if (!force)
                return false;
            init->upshift_rotations_pct[i - 1] = this->init.upshift_rotations_pct[i - 1];
        }
        else
            upshift_rotations[i - 1] = (max_rotations - min_rotations) * (init->upshift_rotations_pct[i - 1] / 100.0f) +
                                       min_rotations;
        if (upshift_rotations[i - 1] > max_rotations)
            upshift_rotations[i - 1] = max_rotations;
        if (init->downshift_rotations_pct[i - 1] < 0.0f || init->downshift_rotations_pct[i - 1] > 100.0001f)
        {
            if (!force)
                return false;
            init->downshift_rotations_pct[i - 1] = this->init.downshift_rotations_pct[i - 1];
        }
        else
            downshift_rotations[i - 1] =
                (max_rotations - min_rotations) * (init->downshift_rotations_pct[i - 1] / 100.0f) + min_rotations;
        if (downshift_rotations[i - 1] < min_rotations)
            downshift_rotations[i - 1] = min_rotations;
    }
    downshift_rotations[1] = 0.0f;
    if (init->engine_power <= 0.0f)
    {
        if (!force)
            return false;
        init->engine_power = engine_power * .001f;
    }
    else
        engine_power = init->engine_power * 1000.0f;
    if (init->power_pct <= 0.0f)
    {
        if (!force)
            return false;
        init->power_pct = power_efficiency * 100.0f;
    }
    else
        power_efficiency = init->power_pct / 100.0f;
    engine_power = power_efficiency * engine_power;
    power_rotations = init->power_rotations / 60.0f;
    moment_at_power = engine_power / (power_rotations * 6.283185f);
    if (init->peak_start_rotations <= init->min_rotations || init->peak_start_rotations > init->peak_end_rotations)
    {
        if (!force)
            return false;
        init->peak_start_rotations = peak_start_rotations * 60.0; // a double, here and below: the original's
    }
    else
        peak_start_rotations = init->peak_start_rotations / 60.0f;
    if (init->peak_end_rotations < init->peak_start_rotations || init->peak_end_rotations >= init->power_rotations)
    {
        if (!force)
            return false;
        init->peak_end_rotations = peak_end_rotations * 60.0;
    }
    else
        peak_end_rotations = init->peak_end_rotations / 60.0f;
    if (init->moment_peak <= 0.0f)
    {
        if (!force)
            return false;
        init->moment_peak = moment_peak;
    }
    else
        moment_peak = init->moment_peak;
    if (init->moment_at_idle <= 0.0f)
    {
        if (!force)
            return false;
        init->moment_at_idle = moment_at_idle;
    }
    else
        moment_at_idle = init->moment_at_idle;
    if (init->moment_at_max <= 0.0f)
    {
        if (!force)
            return false;
        init->moment_at_max = moment_at_max;
    }
    else
        moment_at_max = init->moment_at_max;
    if (init->engine_braking <= 0.0f)
    {
        if (!force)
            return false;
        init->engine_braking = engine_braking;
    }
    else
        engine_braking = init->engine_braking;
    idle_throttle = min_rotations / max_rotations * engine_braking / (min_rotations / max_rotations * engine_braking + moment_at_idle);
    if (init->engine_inertia <= 0.0f)
    {
        if (!force)
            return false;
        init->engine_inertia = engine_inertia;
    }
    else
        engine_inertia = init->engine_inertia;
    // the tank's size
    if (init->tank_size < 1.0f)
    {
        if (!force)
            return false;
        init->tank_size = tank_size;
    }
    else
        tank_size = init->tank_size;
    if (init->fuel_consumption <= 0.0f)
    {
        if (!force)
            return false;
        init->fuel_consumption = this->init.fuel_consumption;
    }
    else
    {
        fuel_use_rate = (init->max_rotations / 60.0f) * 0.41666667f;
        fuel_use_rate /= gear_ratios[num_gears];
        fuel_use_rate = 100000.0f / (fuel_use_rate * drive_wheel_circumference);
        fuel_use_rate = init->fuel_consumption / fuel_use_rate * 1.7f;
    }
    // the speed limits, in km/h in the init and m/s in the members
    if (init->skid_spin_speed > init->skid_spin_range)
    {
        if (!force)
            return false;
        init->skid_spin_speed = this->init.skid_spin_speed * 3.6f;
        init->skid_spin_range = this->init.skid_spin_range * 3.6f;
    }
    skid_spin_speed = init->skid_spin_speed / 3.6f;
    skid_spin_range = init->skid_spin_range / 3.6f;
    skid_volume_rate = init->skid_volume_rate;
    load_moment_min = init->load_moment_min_pct * engine_braking * -0.01f;
    load_moment_max = init->load_moment_max_pct * moment_peak / 100.0f;
    load_rise_rate = init->load_rise_rate;
    load_fall_rate = init->load_fall_rate;
    i = 4;
    while (i--)
    {
        crash_forces_a[i] = mass * (init->crash_speeds_a[i] / 3.6f);
        crash_airborne_a[i] = init->crash_airborne_a[i];
        crash_forces_b[i] = mass * (init->crash_speeds_b[i] / 3.6f);
        crash_airborne_b[i] = init->crash_airborne_b[i];
    }
    if (strlen(init->idle_name_a))
    {
        if (init->idle_rotations_max_pct_a < 0.0f || init->idle_rotations_max_pct_a > 100.001f)
        {
            if (!force)
                return false;
            init->idle_rotations_max_pct_a = this->init.idle_rotations_max_pct_a;
        }
        else
            idle_rotations_max_a = (max_rotations - min_rotations) * (init->idle_rotations_max_pct_a / 100.0f) + min_rotations;
        if (idle_rotations_max_a > max_rotations)
            idle_rotations_max_a = max_rotations;
        idle_rotations_min_a = init->min_rotations / 60.0f;
        if (init->idle_volume_a < 0.0f || init->idle_volume_a > 1.001f)
        {
            if (!force)
                return false;
            init->idle_volume_a = idle_volume_a;
        }
        else
            idle_volume_a = init->idle_volume_a;
        if (idle_volume_a > 1.0f)
            idle_volume_a = 1.0f;
    }
    if (strlen(init->idle_name_b))
    {
        if (init->idle_rotations_max_pct_b < 0.0f || init->idle_rotations_max_pct_b > 100.001f)
        {
            if (!force)
                return false;
            init->idle_rotations_max_pct_b = this->init.idle_rotations_max_pct_b;
        }
        else
            idle_rotations_max_b = (max_rotations - min_rotations) * (init->idle_rotations_max_pct_b / 100.0f) + min_rotations;
        if (idle_rotations_max_b > max_rotations)
            idle_rotations_max_b = max_rotations;
        idle_rotations_min_b = init->min_rotations / 60.0f;
        if (init->idle_volume_b < 0.0f || init->idle_volume_b > 1.001f)
        {
            if (!force)
                return false;
            init->idle_volume_b = idle_volume_b;
        }
        else
            idle_volume_b = init->idle_volume_b;
        if (idle_volume_b > 1.0f)
            idle_volume_b = 1.0f;
    }
    if (strlen(init->environment_name_a))
    {
        if (init->environment_pitch_min_a < 0.5f || init->environment_pitch_min_a >= init->environment_pitch_max_a)
        {
            if (!force)
                return false;
            init->environment_pitch_min_a = environment_pitch_min_a;
        }
        environment_pitch_min_a = init->environment_pitch_min_a;
        if (init->environment_pitch_max_a > 2.01f || environment_pitch_min_a > init->environment_pitch_max_a)
        {
            if (!force)
                return false;
            init->environment_pitch_max_a = environment_pitch_max_a;
        }
        else
            environment_pitch_max_a = init->environment_pitch_max_a;
        if (environment_pitch_max_a > 2.0f)
            environment_pitch_max_a = 2.0f;
        if (init->environment_speed_min_pct_a < 0.0f || init->environment_speed_min_pct_a > 100.001f)
        {
            if (!force)
                return false;
            init->environment_speed_min_pct_a = this->init.environment_speed_min_pct_a;
        }
        else
            environment_speed_min_a = top_gear_speed * (init->environment_speed_min_pct_a / 100.0f);
        if (environment_speed_min_a > top_gear_speed)
            environment_speed_min_a = top_gear_speed;
        environment_speed_max_a = top_gear_speed;
        if (init->environment_speed_full_pct_a < 0.0f || init->environment_speed_full_pct_a > 100.001f)
        {
            if (!force)
                return false;
            init->environment_speed_full_pct_a = this->init.environment_speed_full_pct_a;
        }
        else
            environment_speed_full_a = top_gear_speed * (init->environment_speed_full_pct_a / 100.0f);
        if (environment_speed_full_a > top_gear_speed)
            environment_speed_full_a = top_gear_speed;
        if (init->environment_volume_a < 0.0f || init->environment_volume_a > 1.001f)
        {
            if (!force)
                return false;
            init->environment_volume_a = environment_volume_a;
        }
        else
            environment_volume_a = init->environment_volume_a;
        if (environment_volume_a > 1.0f)
            environment_volume_a = 1.0f;
    }
    if (strlen(init->environment_name_b))
    {
        if (init->environment_pitch_min_b < 0.5f || init->environment_pitch_min_b >= init->environment_pitch_max_b)
        {
            if (!force)
                return false;
            init->environment_pitch_min_b = environment_pitch_min_b;
        }
        environment_pitch_min_b = init->environment_pitch_min_b;
        if (init->environment_pitch_max_b > 2.01f || environment_pitch_min_b > init->environment_pitch_max_b)
        {
            if (!force)
                return false;
            init->environment_pitch_max_b = environment_pitch_max_b;
        }
        else
            environment_pitch_max_b = init->environment_pitch_max_b;
        if (environment_pitch_max_b > 2.0f)
            environment_pitch_max_b = 2.0f;
        if (init->environment_speed_min_pct_b < 0.0f || init->environment_speed_min_pct_b > 100.001f)
        {
            if (!force)
                return false;
            init->environment_speed_min_pct_b = this->init.environment_speed_min_pct_b;
        }
        else
            environment_speed_min_b = top_gear_speed * (init->environment_speed_min_pct_b / 100.0f);
        if (environment_speed_min_b > top_gear_speed)
            environment_speed_min_b = top_gear_speed;
        environment_speed_max_b = top_gear_speed;
        if (init->environment_speed_full_pct_b < 0.0f || init->environment_speed_full_pct_b > 100.001f)
        {
            if (!force)
                return false;
            init->environment_speed_full_pct_b = this->init.environment_speed_full_pct_b;
        }
        else
            environment_speed_full_b = top_gear_speed * (init->environment_speed_full_pct_b / 100.0f);
        if (environment_speed_full_b > top_gear_speed)
            environment_speed_full_b = top_gear_speed;
        if (init->environment_volume_b < 0.0f || init->environment_volume_b > 1.001f)
        {
            if (!force)
                return false;
            init->environment_volume_b = environment_volume_b;
        }
        else
            environment_volume_b = init->environment_volume_b;
        if (environment_volume_b > 1.0f)
            environment_volume_b = 1.0f;
    }
    puncture_pitch_min_a = 0.55f;
    puncture_pitch_max_a = 1.3f;
    puncture_speed_min_a = top_gear_speed / 100.0f;
    puncture_speed_max_a = top_gear_speed * 0.6f;
    puncture_speed_full_a = top_gear_speed * 0.3f;
    puncture_volume_a = 1.0f;
    puncture_pitch_min_b = 0.55f;
    puncture_pitch_max_b = 1.4f;
    puncture_speed_min_b = top_gear_speed / 100.0f;
    puncture_speed_max_b = top_gear_speed * 0.6f;
    puncture_speed_full_b = top_gear_speed * 0.3f;
    puncture_volume_b = 1.0f;
    if (strlen(init->engine_ai_name_b))
    {
        if (init->engine_ai_pitch_min_b < 0.5f || init->engine_ai_pitch_min_b >= init->engine_ai_pitch_max_b)
        {
            if (!force)
                return false;
            init->engine_ai_pitch_min_b = engine_ai_pitch_min_b;
        }
        engine_ai_pitch_min_b = init->engine_ai_pitch_min_b;
        if (init->engine_ai_pitch_max_b > 2.01f || engine_ai_pitch_min_b > init->engine_ai_pitch_max_b)
        {
            if (!force)
                return false;
            init->engine_ai_pitch_max_b = engine_ai_pitch_max_b;
        }
        else
            engine_ai_pitch_max_b = init->engine_ai_pitch_max_b;
        if (engine_ai_pitch_max_b > 2.0f)
            engine_ai_pitch_max_b = 2.0f;
        if (init->engine_ai_rotations_full_pct_b < 0.0f || init->engine_ai_rotations_full_pct_b > 100.001f)
        {
            if (!force)
                return false;
            init->engine_ai_rotations_full_pct_b = this->init.engine_ai_rotations_full_pct_b;
        }
        else
            engine_ai_rotations_full_b = (max_rotations - min_rotations) * (init->engine_ai_rotations_full_pct_b / 100.0f) + min_rotations;
        if (engine_ai_rotations_full_b > max_rotations)
            engine_ai_rotations_full_b = max_rotations;
        if (init->engine_ai_volume_b < 0.0f || init->engine_ai_volume_b > 1.001f)
        {
            if (!force)
                return false;
            init->engine_ai_volume_b = engine_ai_volume_b;
        }
        else
            engine_ai_volume_b = init->engine_ai_volume_b;
        if (engine_ai_volume_b > 1.0f)
            engine_ai_volume_b = 1.0f;
    }
    for (i = 0; i < 5; i++)
    {
        if (strlen(init->curve_names_a[0][i]) != 0)
        {
            if (init->curves_a[0].pitch_min[i] < 0.5f ||
                init->curves_a[0].pitch_min[i] >= init->curves_a[0].pitch_max[i])
            {
                if (!force)
                    return false;
                init->curves_a[0].pitch_min[i] = curves_a[0].pitch_min[i];
            }
            curves_a[0].pitch_min[i] = init->curves_a[0].pitch_min[i];
            if (init->curves_a[0].pitch_max[i] > 2.01f || curves_a[0].pitch_min[i] > init->curves_a[0].pitch_max[i])
            {
                if (!force)
                    return false;
                init->curves_a[0].pitch_max[i] = curves_a[0].pitch_max[i];
            }
            else
                curves_a[0].pitch_max[i] = init->curves_a[0].pitch_max[i];
            if (curves_a[0].pitch_max[i] > 2.0f)
                curves_a[0].pitch_max[i] = 2.0f;
            if (init->curves_a[0].rev_a_min[i] < 0.0f || init->curves_a[0].rev_a_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a[0].rev_a_min[i] = this->init.curves_a[0].rev_a_min[i];
            }
            else
                curves_a[0].rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_a[0].rev_a_min[i] / 100.0f) +
                    min_rotations;
            if (curves_a[0].rev_a_min[i] > max_rotations)
                curves_a[0].rev_a_min[i] = max_rotations;
            if (init->curves_a[0].rev_a_max[i] < init->curves_a[0].rev_a_min[i] ||
                init->curves_a[0].rev_a_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a[0].rev_a_max[i] = this->init.curves_a[0].rev_a_max[i];
            }
            else
                curves_a[0].rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_a[0].rev_a_max[i] / 100.0f) +
                    min_rotations;
            if (curves_a[0].rev_a_max[i] > max_rotations)
                curves_a[0].rev_a_max[i] = max_rotations;
            if (init->curves_a[0].rev_b_min[i] < 0.0f || init->curves_a[0].rev_b_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a[0].rev_b_min[i] = this->init.curves_a[0].rev_b_min[i];
            }
            else
                curves_a[0].rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_a[0].rev_b_min[i] / 100.0f) +
                    min_rotations;
            if (curves_a[0].rev_b_min[i] > max_rotations)
                curves_a[0].rev_b_min[i] = max_rotations;
            if (init->curves_a[0].rev_b_max[i] < init->curves_a[0].rev_b_min[i] ||
                init->curves_a[0].rev_b_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a[0].rev_b_max[i] = this->init.curves_a[0].rev_b_max[i];
            }
            else
                curves_a[0].rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_a[0].rev_b_max[i] / 100.0f) +
                    min_rotations;
            if (curves_a[0].rev_b_max[i] > max_rotations)
                curves_a[0].rev_b_max[i] = max_rotations;
            if (init->curves_a[0].vol_min[i] < 0.0f || init->curves_a[0].vol_min[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_a[0].vol_min[i] = curves_a[0].vol_min[i];
            }
            else
                curves_a[0].vol_min[i] = init->curves_a[0].vol_min[i];
            if (curves_a[0].vol_min[i] > 1.0f)
                curves_a[0].vol_min[i] = 1.0f;
            if (init->curves_a[0].vol_max[i] < 0.0f || init->curves_a[0].vol_max[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_a[0].vol_max[i] = curves_a[0].vol_max[i];
            }
            else
                curves_a[0].vol_max[i] = init->curves_a[0].vol_max[i];
            if (curves_a[0].vol_max[i] > 1.0f)
                curves_a[0].vol_max[i] = 1.0f;
            curves_a[0].flag[i] = init->curves_a[0].flag[i];
        }
        if (strlen(init->curve_names_b[0][i]) != 0)
        {
            if (init->curves_b[0].pitch_min[i] < 0.5f ||
                init->curves_b[0].pitch_min[i] >= init->curves_b[0].pitch_max[i])
            {
                if (!force)
                    return false;
                init->curves_b[0].pitch_min[i] = curves_b[0].pitch_min[i];
            }
            else
                curves_b[0].pitch_min[i] = init->curves_b[0].pitch_min[i];
            if (init->curves_b[0].pitch_max[i] > 2.01f || init->curves_b[0].pitch_max[i] < curves_b[0].pitch_min[i])
            {
                if (!force)
                    return false;
                init->curves_b[0].pitch_max[i] = curves_b[0].pitch_max[i];
            }
            else
                curves_b[0].pitch_max[i] = init->curves_b[0].pitch_max[i];
            if (curves_b[0].pitch_max[i] > 2.0f)
                curves_b[0].pitch_max[i] = 2.0f;
            if (init->curves_b[0].rev_a_min[i] < 0.0f || init->curves_b[0].rev_a_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b[0].rev_a_min[i] = this->init.curves_b[0].rev_a_min[i];
            }
            else
                curves_b[0].rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_b[0].rev_a_min[i] / 100.0f) +
                    min_rotations;
            if (curves_b[0].rev_a_min[i] > max_rotations)
                curves_b[0].rev_a_min[i] = max_rotations;
            if (init->curves_b[0].rev_a_max[i] < init->curves_b[0].rev_a_min[i] ||
                init->curves_b[0].rev_a_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b[0].rev_a_max[i] = this->init.curves_b[0].rev_a_max[i];
            }
            else
                curves_b[0].rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_b[0].rev_a_max[i] / 100.0f) +
                    min_rotations;
            if (curves_b[0].rev_a_max[i] > max_rotations)
                curves_b[0].rev_a_max[i] = max_rotations;
            if (init->curves_b[0].rev_b_min[i] < 0.0f || init->curves_b[0].rev_b_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b[0].rev_b_min[i] = this->init.curves_b[0].rev_b_min[i];
            }
            else
                curves_b[0].rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_b[0].rev_b_min[i] / 100.0f) +
                    min_rotations;
            if (curves_b[0].rev_b_min[i] > max_rotations)
                curves_b[0].rev_b_min[i] = max_rotations;
            if (init->curves_b[0].rev_b_max[i] < init->curves_b[0].rev_b_min[i] ||
                init->curves_b[0].rev_b_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b[0].rev_b_max[i] = this->init.curves_b[0].rev_b_max[i];
            }
            else
                curves_b[0].rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_b[0].rev_b_max[i] / 100.0f) +
                    min_rotations;
            if (curves_b[0].rev_b_max[i] > max_rotations)
                curves_b[0].rev_b_max[i] = max_rotations;
            if (init->curves_b[0].vol_min[i] < 0.0f || init->curves_b[0].vol_min[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_b[0].vol_min[i] = curves_b[0].vol_min[i];
            }
            else
                curves_b[0].vol_min[i] = init->curves_b[0].vol_min[i];
            if (curves_b[0].vol_min[i] > 1.0f)
                curves_b[0].vol_min[i] = 1.0f;
            if (init->curves_b[0].vol_max[i] < 0.0f || init->curves_b[0].vol_max[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_b[0].vol_max[i] = curves_b[0].vol_max[i];
            }
            else
                curves_b[0].vol_max[i] = init->curves_b[0].vol_max[i];
            if (curves_b[0].vol_max[i] > 1.0f)
                curves_b[0].vol_max[i] = 1.0f;
            curves_b[0].flag[i] = init->curves_b[0].flag[i];
        }
    }
    for (i = 0; i < 5; i++)
    {
        if (strlen(init->curve_names_a[1][i]) != 0)
        {
            if (init->curves_a[1].pitch_min[i] < 0.5f ||
                init->curves_a[1].pitch_min[i] >= init->curves_a[1].pitch_max[i])
            {
                if (!force)
                    return false;
                init->curves_a[1].pitch_min[i] = curves_a[1].pitch_min[i];
            }
            curves_a[1].pitch_min[i] = init->curves_a[1].pitch_min[i];
            if (init->curves_a[1].pitch_max[i] > 2.01f || curves_a[1].pitch_min[i] > init->curves_a[1].pitch_max[i])
            {
                if (!force)
                    return false;
                init->curves_a[1].pitch_max[i] = curves_a[1].pitch_max[i];
            }
            else
                curves_a[1].pitch_max[i] = init->curves_a[1].pitch_max[i];
            if (curves_a[1].pitch_max[i] > 2.0f)
                curves_a[1].pitch_max[i] = 2.0f;
            if (init->curves_a[1].rev_a_min[i] < 0.0f || init->curves_a[1].rev_a_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a[1].rev_a_min[i] = this->init.curves_a[1].rev_a_min[i];
            }
            else
                curves_a[1].rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_a[1].rev_a_min[i] / 100.0f) +
                    min_rotations;
            if (curves_a[1].rev_a_min[i] > max_rotations)
                curves_a[1].rev_a_min[i] = max_rotations;
            if (init->curves_a[1].rev_a_max[i] < init->curves_a[1].rev_a_min[i] ||
                init->curves_a[1].rev_a_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a[1].rev_a_max[i] = this->init.curves_a[1].rev_a_max[i];
            }
            else
                curves_a[1].rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_a[1].rev_a_max[i] / 100.0f) +
                    min_rotations;
            if (curves_a[1].rev_a_max[i] > max_rotations)
                curves_a[1].rev_a_max[i] = max_rotations;
            if (init->curves_a[1].rev_b_min[i] < 0.0f || init->curves_a[1].rev_b_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a[1].rev_b_min[i] = this->init.curves_a[1].rev_b_min[i];
            }
            else
                curves_a[1].rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_a[1].rev_b_min[i] / 100.0f) +
                    min_rotations;
            if (curves_a[1].rev_b_min[i] > max_rotations)
                curves_a[1].rev_b_min[i] = max_rotations;
            if (init->curves_a[1].rev_b_max[i] < init->curves_a[1].rev_b_min[i] ||
                init->curves_a[1].rev_b_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a[1].rev_b_max[i] = this->init.curves_a[1].rev_b_max[i];
            }
            else
                curves_a[1].rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_a[1].rev_b_max[i] / 100.0f) +
                    min_rotations;
            if (curves_a[1].rev_b_max[i] > max_rotations)
                curves_a[1].rev_b_max[i] = max_rotations;
            if (init->curves_a[1].vol_min[i] < 0.0f || init->curves_a[1].vol_min[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_a[1].vol_min[i] = curves_a[1].vol_min[i];
            }
            else
                curves_a[1].vol_min[i] = init->curves_a[1].vol_min[i];
            if (curves_a[1].vol_min[i] > 1.0f)
                curves_a[1].vol_min[i] = 1.0f;
            if (init->curves_a[1].vol_max[i] < 0.0f || init->curves_a[1].vol_max[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_a[1].vol_max[i] = curves_a[1].vol_max[i];
            }
            else
                curves_a[1].vol_max[i] = init->curves_a[1].vol_max[i];
            if (curves_a[1].vol_max[i] > 1.0f)
                curves_a[1].vol_max[i] = 1.0f;
            curves_a[1].flag[i] = init->curves_a[1].flag[i];
        }
        if (strlen(init->curve_names_b[1][i]) != 0)
        {
            if (init->curves_b[1].pitch_min[i] < 0.5f ||
                init->curves_b[1].pitch_min[i] >= init->curves_b[1].pitch_max[i])
            {
                if (!force)
                    return false;
                init->curves_b[1].pitch_min[i] = curves_b[1].pitch_min[i];
            }
            else
                curves_b[1].pitch_min[i] = init->curves_b[1].pitch_min[i];
            if (init->curves_b[1].pitch_max[i] > 2.01f || init->curves_b[1].pitch_max[i] < curves_b[1].pitch_min[i])
            {
                if (!force)
                    return false;
                init->curves_b[1].pitch_max[i] = curves_b[1].pitch_max[i];
            }
            else
                curves_b[1].pitch_max[i] = init->curves_b[1].pitch_max[i];
            if (curves_b[1].pitch_max[i] > 2.0f)
                curves_b[1].pitch_max[i] = 2.0f;
            if (init->curves_b[1].rev_a_min[i] < 0.0f || init->curves_b[1].rev_a_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b[1].rev_a_min[i] = this->init.curves_b[1].rev_a_min[i];
            }
            else
                curves_b[1].rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_b[1].rev_a_min[i] / 100.0f) +
                    min_rotations;
            if (curves_b[1].rev_a_min[i] > max_rotations)
                curves_b[1].rev_a_min[i] = max_rotations;
            if (init->curves_b[1].rev_a_max[i] < init->curves_b[1].rev_a_min[i] ||
                init->curves_b[1].rev_a_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b[1].rev_a_max[i] = this->init.curves_b[1].rev_a_max[i];
            }
            else
                curves_b[1].rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_b[1].rev_a_max[i] / 100.0f) +
                    min_rotations;
            if (curves_b[1].rev_a_max[i] > max_rotations)
                curves_b[1].rev_a_max[i] = max_rotations;
            if (init->curves_b[1].rev_b_min[i] < 0.0f || init->curves_b[1].rev_b_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b[1].rev_b_min[i] = this->init.curves_b[1].rev_b_min[i];
            }
            else
                curves_b[1].rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_b[1].rev_b_min[i] / 100.0f) +
                    min_rotations;
            if (curves_b[1].rev_b_min[i] > max_rotations)
                curves_b[1].rev_b_min[i] = max_rotations;
            if (init->curves_b[1].rev_b_max[i] < init->curves_b[1].rev_b_min[i] ||
                init->curves_b[1].rev_b_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b[1].rev_b_max[i] = this->init.curves_b[1].rev_b_max[i];
            }
            else
                curves_b[1].rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_b[1].rev_b_max[i] / 100.0f) +
                    min_rotations;
            if (curves_b[1].rev_b_max[i] > max_rotations)
                curves_b[1].rev_b_max[i] = max_rotations;
            if (init->curves_b[1].vol_min[i] < 0.0f || init->curves_b[1].vol_min[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_b[1].vol_min[i] = curves_b[1].vol_min[i];
            }
            else
                curves_b[1].vol_min[i] = init->curves_b[1].vol_min[i];
            if (curves_b[1].vol_min[i] > 1.0f)
                curves_b[1].vol_min[i] = 1.0f;
            if (init->curves_b[1].vol_max[i] < 0.0f || init->curves_b[1].vol_max[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_b[1].vol_max[i] = curves_b[1].vol_max[i];
            }
            else
                curves_b[1].vol_max[i] = init->curves_b[1].vol_max[i];
            if (curves_b[1].vol_max[i] > 1.0f)
                curves_b[1].vol_max[i] = 1.0f;
            curves_b[1].flag[i] = init->curves_b[1].flag[i];
        }
    }
    for (i = 0; i < 5; i++)
    {
        if (strlen(init->curve_names_a[2][i]) != 0)
        {
            if (init->curves_a2.pitch_min[i] < 0.5f || init->curves_a2.pitch_min[i] >= init->curves_a2.pitch_max[i])
            {
                if (!force)
                    return false;
                init->curves_a2.pitch_min[i] = curves_a2.pitch_min[i];
            }
            curves_a2.pitch_min[i] = init->curves_a2.pitch_min[i];
            if (init->curves_a2.pitch_max[i] > 2.01f || curves_a2.pitch_min[i] > init->curves_a2.pitch_max[i])
            {
                if (!force)
                    return false;
                init->curves_a2.pitch_max[i] = curves_a2.pitch_max[i];
            }
            else
                curves_a2.pitch_max[i] = init->curves_a2.pitch_max[i];
            if (curves_a2.pitch_max[i] > 2.0f)
                curves_a2.pitch_max[i] = 2.0f;
            if (init->curves_a2.rev_a_min[i] < 0.0f || init->curves_a2.rev_a_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a2.rev_a_min[i] = this->init.curves_a2.rev_a_min[i];
            }
            else
                curves_a2.rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_a2.rev_a_min[i] / 100.0f) +
                    min_rotations;
            if (curves_a2.rev_a_min[i] > max_rotations)
                curves_a2.rev_a_min[i] = max_rotations;
            if (init->curves_a2.rev_a_max[i] < init->curves_a2.rev_a_min[i] || init->curves_a2.rev_a_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a2.rev_a_max[i] = this->init.curves_a2.rev_a_max[i];
            }
            else
                curves_a2.rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_a2.rev_a_max[i] / 100.0f) +
                    min_rotations;
            if (curves_a2.rev_a_max[i] > max_rotations)
                curves_a2.rev_a_max[i] = max_rotations;
            if (init->curves_a2.rev_b_min[i] < 0.0f || init->curves_a2.rev_b_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a2.rev_b_min[i] = this->init.curves_a2.rev_b_min[i];
            }
            else
                curves_a2.rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_a2.rev_b_min[i] / 100.0f) +
                    min_rotations;
            if (curves_a2.rev_b_min[i] > max_rotations)
                curves_a2.rev_b_min[i] = max_rotations;
            if (init->curves_a2.rev_b_max[i] < init->curves_a2.rev_b_min[i] || init->curves_a2.rev_b_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_a2.rev_b_max[i] = this->init.curves_a2.rev_b_max[i];
            }
            else
                curves_a2.rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_a2.rev_b_max[i] / 100.0f) +
                    min_rotations;
            if (curves_a2.rev_b_max[i] > max_rotations)
                curves_a2.rev_b_max[i] = max_rotations;
            if (init->curves_a2.vol_min[i] < 0.0f || init->curves_a2.vol_min[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_a2.vol_min[i] = curves_a2.vol_min[i];
            }
            else
                curves_a2.vol_min[i] = init->curves_a2.vol_min[i];
            if (curves_a2.vol_min[i] > 1.0f)
                curves_a2.vol_min[i] = 1.0f;
            if (init->curves_a2.vol_max[i] < 0.0f || init->curves_a2.vol_max[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_a2.vol_max[i] = curves_a2.vol_max[i];
            }
            else
                curves_a2.vol_max[i] = init->curves_a2.vol_max[i];
            if (curves_a2.vol_max[i] > 1.0f)
                curves_a2.vol_max[i] = 1.0f;
        }
        if (strlen(init->curve_names_b[2][i]) != 0)
        {
            if (init->curves_b2.pitch_min[i] < 0.5f || init->curves_b2.pitch_min[i] >= init->curves_b2.pitch_max[i])
            {
                if (!force)
                    return false;
                init->curves_b2.pitch_min[i] = curves_b2.pitch_min[i];
            }
            else
                curves_b2.pitch_min[i] = init->curves_b2.pitch_min[i];
            if (init->curves_b2.pitch_max[i] > 2.01f || init->curves_b2.pitch_max[i] < curves_b2.pitch_min[i])
            {
                if (!force)
                    return false;
                init->curves_b2.pitch_max[i] = curves_b2.pitch_max[i];
            }
            else
                curves_b2.pitch_max[i] = init->curves_b2.pitch_max[i];
            if (curves_b2.pitch_max[i] > 2.0f)
                curves_b2.pitch_max[i] = 2.0f;
            if (init->curves_b2.rev_a_min[i] < 0.0f || init->curves_b2.rev_a_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b2.rev_a_min[i] = this->init.curves_b2.rev_a_min[i];
            }
            else
                curves_b2.rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_b2.rev_a_min[i] / 100.0f) +
                    min_rotations;
            if (curves_b2.rev_a_min[i] > max_rotations)
                curves_b2.rev_a_min[i] = max_rotations;
            if (init->curves_b2.rev_a_max[i] < init->curves_b2.rev_a_min[i] || init->curves_b2.rev_a_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b2.rev_a_max[i] = this->init.curves_b2.rev_a_max[i];
            }
            else
                curves_b2.rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_b2.rev_a_max[i] / 100.0f) +
                    min_rotations;
            if (curves_b2.rev_a_max[i] > max_rotations)
                curves_b2.rev_a_max[i] = max_rotations;
            if (init->curves_b2.rev_b_min[i] < 0.0f || init->curves_b2.rev_b_min[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b2.rev_b_min[i] = this->init.curves_b2.rev_b_min[i];
            }
            else
                curves_b2.rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_b2.rev_b_min[i] / 100.0f) +
                    min_rotations;
            if (curves_b2.rev_b_min[i] > max_rotations)
                curves_b2.rev_b_min[i] = max_rotations;
            if (init->curves_b2.rev_b_max[i] < init->curves_b2.rev_b_min[i] || init->curves_b2.rev_b_max[i] > 100.001f)
            {
                if (!force)
                    return false;
                init->curves_b2.rev_b_max[i] = this->init.curves_b2.rev_b_max[i];
            }
            else
                curves_b2.rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_b2.rev_b_max[i] / 100.0f) +
                    min_rotations;
            if (curves_b2.rev_b_max[i] > max_rotations)
                curves_b2.rev_b_max[i] = max_rotations;
            if (init->curves_b2.vol_min[i] < 0.0f || init->curves_b2.vol_min[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_b2.vol_min[i] = curves_b2.vol_min[i];
            }
            else
                curves_b2.vol_min[i] = init->curves_b2.vol_min[i];
            if (curves_b2.vol_min[i] > 1.0f)
                curves_b2.vol_min[i] = 1.0f;
            if (init->curves_b2.vol_max[i] < 0.0f || init->curves_b2.vol_max[i] > 1.001f)
            {
                if (!force)
                    return false;
                init->curves_b2.vol_max[i] = curves_b2.vol_max[i];
            }
            else
                curves_b2.vol_max[i] = init->curves_b2.vol_max[i];
            if (curves_b2.vol_max[i] > 1.0f)
                curves_b2.vol_max[i] = 1.0f;
        }
    }
    motor_full_force = (init->motor_full_speed / 3.6f) * mass;
    motor_min_force = (init->motor_min_speed / 3.6f) * mass;
    motor_max_energy = init->motor_max_energy;
    motor_absorb_pct = init->motor_absorb_pct;
    motor_min_power_factor = init->motor_min_power_factor;
    smoke_energy = init->smoke_energy;
    heavy_smoke_energy = init->heavy_smoke_energy;
    smoke_max_speed = init->smoke_max_speed / 3.6f;
    smoke_particle = init->smoke_particle;
    heavy_smoke_particle = init->heavy_smoke_particle;
    gearbox_full_force = (init->gearbox_full_speed / 3.6f) * mass;
    gearbox_min_force = (init->gearbox_min_speed / 3.6f) * mass;
    gearbox_max_energy = init->gearbox_max_energy;
    gearbox_absorb_pct = init->gearbox_absorb_pct;
    for (i = 0; i < num_wheels; i++)
    {
        wheels[i]->bend_angle_max = init->wheel_bend_angle_max * (PI / 180.0f);
        wheels[i]->max_energy = init->wheel_max_energy;
        wheels[i]->bend_energy = init->wheel_bend_energy;
        wheels[i]->full_force = (init->wheel_full_speed / 3.6f) * mass;
        wheels[i]->min_force = (init->wheel_min_speed / 3.6f) * mass;
        wheels[i]->absorb_pct = init->wheel_absorb_pct;
    }
    lamp_full_force = (init->light_full_speed / 3.6f) * mass;
    lamp_min_force = (init->light_min_speed / 3.6f) * mass;
    lamp_max_energy = init->light_max_energy;
    lamp_break_energy = init->light_break_energy;
    lamp_absorb_pct = init->light_absorb_pct;
    for (i = 0; i < deform_zones.size(); i++)
    {
        // the original's copy is reached through begin()[i]: operator[] and references change the code
        if (deform_zones_orig.size() > i)
        {
            switch (deform_zones[i].type)
            {
            case DEFZONE_BODY:
                deform_zones[i].full_force = deform_zones_orig.begin()[i].full_force =
                    (init->body_full_speed / 3.6f) * mass;
                deform_zones[i].min_force = deform_zones_orig.begin()[i].min_force =
                    (init->body_min_speed / 3.6f) * mass;
                deform_zones[i].max_energy = deform_zones_orig.begin()[i].max_energy = 100.0f;
                deform_zones[i].absorb_pct = deform_zones_orig.begin()[i].absorb_pct = init->body_absorb_pct;
                deform_zones[i].max_deform_x = deform_zones_orig.begin()[i].max_deform_x = init->body_max_deform_x / 100.0f;
                deform_zones[i].max_deform_y = deform_zones_orig.begin()[i].max_deform_y = init->body_max_deform_y / 100.0f;
                deform_zones[i].max_deform_z = deform_zones_orig.begin()[i].max_deform_z = init->body_max_deform_z / 100.0f;
                break;
            case DEFZONE_BUMPER:
                deform_zones[i].full_force = deform_zones_orig.begin()[i].full_force =
                    (init->bumper_full_speed / 3.6f) * mass;
                deform_zones[i].min_force = deform_zones_orig.begin()[i].min_force =
                    (init->bumper_min_speed / 3.6f) * mass;
                deform_zones[i].max_energy = deform_zones_orig.begin()[i].max_energy = init->bumper_max_energy;
                deform_zones[i].absorb_pct = deform_zones_orig.begin()[i].absorb_pct = init->bumper_absorb_pct;
                deform_zones[i].max_deform_x = deform_zones_orig.begin()[i].max_deform_x = init->bumper_max_deform_x / 100.0f;
                deform_zones[i].max_deform_y = deform_zones_orig.begin()[i].max_deform_y = init->bumper_max_deform_y / 100.0f;
                deform_zones[i].max_deform_z = deform_zones_orig.begin()[i].max_deform_z = init->bumper_max_deform_z / 100.0f;
                break;
            case DEFZONE_GLASS:
                deform_zones[i].full_force = deform_zones_orig.begin()[i].full_force =
                    (init->glass_full_speed / 3.6f) * mass;
                deform_zones[i].min_force = deform_zones_orig.begin()[i].min_force =
                    (init->glass_min_speed / 3.6f) * mass;
                deform_zones[i].max_energy = deform_zones_orig.begin()[i].max_energy = init->glass_max_energy;
                deform_zones[i].absorb_pct = deform_zones_orig.begin()[i].absorb_pct = init->glass_absorb_pct;
                deform_zones[i].max_deform_x = deform_zones_orig.begin()[i].max_deform_x = init->glass_max_deform_x / 100.0f;
                deform_zones[i].max_deform_y = deform_zones_orig.begin()[i].max_deform_y = init->glass_max_deform_y / 100.0f;
                deform_zones[i].max_deform_z = deform_zones_orig.begin()[i].max_deform_z = init->glass_max_deform_z / 100.0f;
                deform_zones[i].break_energy = deform_zones_orig.begin()[i].break_energy = init->glass_break_energy;
                break;
            case DEFZONE_LIGHT:
                deform_zones[i].full_force = deform_zones_orig.begin()[i].full_force =
                    (init->light_full_speed / 3.6f) * mass;
                deform_zones[i].min_force = deform_zones_orig.begin()[i].min_force =
                    (init->light_min_speed / 3.6f) * mass;
                deform_zones[i].max_energy = deform_zones_orig.begin()[i].max_energy = init->light_max_energy;
                deform_zones[i].absorb_pct = deform_zones_orig.begin()[i].absorb_pct = init->light_absorb_pct;
                deform_zones[i].max_deform_x = deform_zones_orig.begin()[i].max_deform_x = init->light_max_deform_x / 100.0f;
                deform_zones[i].max_deform_y = deform_zones_orig.begin()[i].max_deform_y = init->light_max_deform_y / 100.0f;
                deform_zones[i].max_deform_z = deform_zones_orig.begin()[i].max_deform_z = init->light_max_deform_z / 100.0f;
                deform_zones[i].break_energy = deform_zones_orig.begin()[i].break_energy = init->light_break_energy;
                break;
            case DEFZONE_SPZ:
                deform_zones[i].full_force = deform_zones_orig.begin()[i].full_force =
                    (init->spz_full_speed / 3.6f) * mass;
                deform_zones[i].min_force = deform_zones_orig.begin()[i].min_force =
                    (init->spz_min_speed / 3.6f) * mass;
                deform_zones[i].max_energy = deform_zones_orig.begin()[i].max_energy = init->spz_max_energy;
                deform_zones[i].absorb_pct = deform_zones_orig.begin()[i].absorb_pct = init->spz_absorb_pct;
                deform_zones[i].max_deform_x = deform_zones_orig.begin()[i].max_deform_x = init->spz_max_deform_x / 100.0f;
                deform_zones[i].max_deform_y = deform_zones_orig.begin()[i].max_deform_y = init->spz_max_deform_y / 100.0f;
                deform_zones[i].max_deform_z = deform_zones_orig.begin()[i].max_deform_z = init->spz_max_deform_z / 100.0f;
                break;
            case DEFZONE_MIRROR:
                deform_zones[i].full_force = deform_zones_orig.begin()[i].full_force =
                    (init->mirror_full_speed / 3.6f) * mass;
                deform_zones[i].min_force = deform_zones_orig.begin()[i].min_force =
                    (init->mirror_min_speed / 3.6f) * mass;
                deform_zones[i].max_energy = deform_zones_orig.begin()[i].max_energy = init->mirror_max_energy;
                deform_zones[i].absorb_pct = deform_zones_orig.begin()[i].absorb_pct = init->mirror_absorb_pct;
                deform_zones[i].max_deform_x = deform_zones_orig.begin()[i].max_deform_x = init->mirror_max_deform_x / 100.0f;
                deform_zones[i].max_deform_y = deform_zones_orig.begin()[i].max_deform_y = init->mirror_max_deform_y / 100.0f;
                deform_zones[i].max_deform_z = deform_zones_orig.begin()[i].max_deform_z = init->mirror_max_deform_z / 100.0f;
                break;
            case DEFZONE_WING:
                deform_zones[i].full_force = deform_zones_orig.begin()[i].full_force =
                    (init->wing_full_speed / 3.6f) * mass;
                deform_zones[i].min_force = deform_zones_orig.begin()[i].min_force =
                    (init->wing_min_speed / 3.6f) * mass;
                deform_zones[i].max_energy = deform_zones_orig.begin()[i].max_energy = init->wing_max_energy;
                deform_zones[i].absorb_pct = deform_zones_orig.begin()[i].absorb_pct = init->wing_absorb_pct;
                deform_zones[i].max_deform_x = deform_zones_orig.begin()[i].max_deform_x = init->wing_max_deform_x / 100.0f;
                deform_zones[i].max_deform_y = deform_zones_orig.begin()[i].max_deform_y = init->wing_max_deform_y / 100.0f;
                deform_zones[i].max_deform_z = deform_zones_orig.begin()[i].max_deform_z = init->wing_max_deform_z / 100.0f;
                break;
            case DEFZONE_DOOR:
                deform_zones[i].full_force = deform_zones_orig.begin()[i].full_force =
                    (init->door_full_speed / 3.6f) * mass;
                deform_zones[i].min_force = deform_zones_orig.begin()[i].min_force =
                    (init->door_min_speed / 3.6f) * mass;
                deform_zones[i].max_energy = deform_zones_orig.begin()[i].max_energy = init->door_max_energy;
                deform_zones[i].absorb_pct = deform_zones_orig.begin()[i].absorb_pct = init->door_absorb_pct;
                deform_zones[i].max_deform_x = deform_zones_orig.begin()[i].max_deform_x = init->door_max_deform_x / 100.0f;
                deform_zones[i].max_deform_y = deform_zones_orig.begin()[i].max_deform_y = init->door_max_deform_y / 100.0f;
                deform_zones[i].max_deform_z = deform_zones_orig.begin()[i].max_deform_z = init->door_max_deform_z / 100.0f;
                break;
            case DEFZONE_ROOF:
                deform_zones[i].full_force = deform_zones_orig.begin()[i].full_force =
                    (init->roof_full_speed / 3.6f) * mass;
                deform_zones[i].min_force = deform_zones_orig.begin()[i].min_force =
                    (init->roof_min_speed / 3.6f) * mass;
                deform_zones[i].max_energy = deform_zones_orig.begin()[i].max_energy = init->roof_max_energy;
                deform_zones[i].absorb_pct = deform_zones_orig.begin()[i].absorb_pct = init->roof_absorb_pct;
                deform_zones[i].max_deform_x = deform_zones_orig.begin()[i].max_deform_x = init->roof_max_deform_x / 100.0f;
                deform_zones[i].max_deform_y = deform_zones_orig.begin()[i].max_deform_y = init->roof_max_deform_y / 100.0f;
                deform_zones[i].max_deform_z = deform_zones_orig.begin()[i].max_deform_z = init->roof_max_deform_z / 100.0f;
                break;
            }
        }
    }
    min_turn_radius = 1.0f;
    if (num_wheels > 2)
    {
        I3D_frame *front = wheels[0]->parent;
        I3D_frame *rear = wheels[num_wheels - 2]->parent;
        S_vector delta = front->GetPos() - rear->GetPos();
        S_vector scale = front->GetParent()->GetWorldScale();
        float v = delta.z * scale.z;
        if (wheels[0]->flags & WHEELF_STEERED)
        {
            float radius = v / cos(PI - (steer_max_slow + PI / 2.0f));
            min_turn_radius = (float)sqrt(radius * radius - v * v);
            if (wheels[num_wheels - 1]->flags & WHEELF_STEERED)
                min_turn_radius *= 0.5f;
        }
        else if (wheels[num_wheels - 1]->flags & WHEELF_STEERED)
        {
            float radius = v / cos(PI - (steer_max_slow + PI / 2.0f));
            min_turn_radius = (float)sqrt(radius * radius - v * v);
            if (wheels[0]->flags & WHEELF_STEERED) // never true here: the original's slip
                min_turn_radius *= 0.5f;
        }
        else
            turn_radius = 100000000.0f;
        min_turn_radius *= 1.1f;
    }
    this->init = *init;
    if (flags & INITCARF_SOUNDS)
        InitSounds(&this->init);
    return true;
}

// Copies the parameters out (PS2 name)
// FUNCTION: GAME 0x4cb040
bool C_Vehicle::GetInit(S_CARINIT *init)
{
    if (!init)
        return false;
    *init = this->init;
    return true;
}

// Shifts to a gear (-1 is reverse) unless it is out of range or the engine would over-rev (PS2 name)
// FUNCTION: GAME 0x4cb070
bool C_Vehicle::SetGear(int new_gear)
{
    if (new_gear < -1 || new_gear > num_gears)
        return false;
    if (wanted_gear != new_gear)
    {
        if (control_mode == VEHCONTROL_TRACKS && new_gear < 0)
            return false;
        if (detail_flags & VEHDETAIL_DAMAGE && gearbox_energy > 0.0f || !(detail_flags & VEHDETAIL_DAMAGE))
        {
            if (new_gear != -1)
            {
                if (gear_ratios[new_gear] / gear_ratios[gear] * rotations > max_rotations)
                    return false;
            }
            reverse_timer = 0.0f;
            if (gear_flags & GEARF_CLUTCH_ON)
                gear_flags = (gear_flags & ~GEARF_ENGAGING) | GEARF_DISENGAGING;
            wanted_gear = new_gear;
        }
    }
    return true;
}

// Sets the throttle, 0 to 1 (-1 to 1 in mode 1), the reverse gear's as the brake (PS2 name)
// FUNCTION: GAME 0x4cb130
bool C_Vehicle::SetPower(float power, bool forward)
{
    if (control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING)
    {
        if (power < 0.0f || power > 1.0f)
            return false;
        power_reverse = 0.0f;
        if (!auto_gearing)
        {
            power_forward = 0.0f;
            if (engine_on)
                power_forward = power;
        }
        else if (gear >= 0)
        {
            power_forward = 0.0f;
            if (engine_on)
                power_forward = power;
        }
        else
        {
            if (analog_brake)
                brake_value = power;
            else
            {
                brake_timer += time_step;
                if (brake_timer > brake_ramp_time)
                    brake_timer = brake_ramp_time;
                brake_value = brake_timer / brake_ramp_time * power;
            }
            vehicle_flags &= ~VEHF_AUTO_BRAKE;
        }
    }
    else if (control_mode == VEHCONTROL_TRACKS)
    {
        if (power < -1.0f || power > 1.0f)
            return false;
        if (engine_on)
        {
            if (forward)
                power_forward = power;
            else
                power_reverse = power;
        }
        else
        {
            if (forward)
                power_forward = 0.0f;
            else
                power_reverse = 0.0f;
        }
        brake_value = 0.0f;
    }
    return true;
}

// Sets the brake, 0 to 1; in the reverse gear it is the throttle (PS2 name)
// FUNCTION: GAME 0x4cb2d0
bool C_Vehicle::SetBrake(float brake)
{
    if (brake > 1.0f || brake < 0.0f)
        return false;
    if (control_mode == VEHCONTROL_TRACKS)
        return false;
    if (!auto_gearing)
    {
        if (analog_brake)
            brake_value = brake;
        else
        {
            brake_timer += time_step;
            if (brake_timer > brake_ramp_time)
                brake_timer = brake_ramp_time;
            brake_value = brake_timer / brake_ramp_time * brake;
        }
        if (brake > 0.0f)
        {
            power_reverse = 0.0f;
            power_forward = 0.0f;
        }
    }
    else if (gear >= 0)
    {
        if (analog_brake)
            brake_value = brake;
        else
        {
            brake_timer += time_step;
            if (brake_timer > brake_ramp_time)
                brake_timer = brake_ramp_time;
            brake_value = brake_timer / brake_ramp_time * brake;
        }
        if (brake > 0.0f)
        {
            power_reverse = 0.0f;
            power_forward = 0.0f;
        }
        vehicle_flags &= ~VEHF_AUTO_BRAKE;
    }
    else
    {
        power_forward = 0.0f;
        power_reverse = 0.0f;
        if (engine_on)
            power_forward = brake;
    }
    return true;
}

// Sets the clutch, 0 to 1 (PS2 name)
// FUNCTION: GAME 0x4cb460
bool C_Vehicle::SetClutch(float clutch)
{
    if (clutch > 1.0f || clutch < 0.0f)
        return false;
    if (analog_clutch)
        clutch_value = ((1.0f - clutch) * clutch_linearity + clutch) * clutch;
    else
        clutch_value = clutch;
    return true;
}

// Sets the steering, -1 to 1, bent by the linearity with the secondary binding (PS2 name)
// FUNCTION: GAME 0x4cb4d0
bool C_Vehicle::SetSteer(float steer)
{
    if (steer > 1.0f || steer < -1.0f)
        return false;
    float v;
    if (analog_steer)
    {
        if (steer > 0.0f)
            v = ((1.0f - steer) * steering_linearity + steer) * steer;
        else
            v = -((steer - (steer + 1.0f) * steering_linearity) * steer);
    }
    else
        v = steer;
    steer_target = v * steer_max;
    return true;
}

// Sets the steering's linearity, 0 to 1 (PS2 name)
// FUNCTION: GAME 0x4cb570
bool C_Vehicle::SetSteeringLinearity(float linearity)
{
    if (linearity < 0.0f || linearity > 1.0f)
        return false;
    steering_linearity = linearity;
    return true;
}

// Starts or stops the engine, at once or with its sounds (PS2 name)
// FUNCTION: GAME 0x4cb5b0
bool C_Vehicle::SetEngineOn(bool on, bool immediate)
{
    if (immediate)
    {
        start_timer = 5000.0f;
        if (on)
        {
            engine_on = true;
            engine_starting = true;
            engine_stalled = false;
            start_timer = 0.0f;
        }
        else
        {
            engine_on = false;
            engine_starting = false;
            engine_stalled = false;
        }
    }
    else if (on != engine_on)
    {
        if (detail_flags & VEHDETAIL_DAMAGE)
        {
            if (on && tank_fuel > 0.02f && motor_energy > 0.0f || !on)
            {
                EngineSnd(on);
                if (!engine_on)
                {
                    power_forward = 0.0f;
                    power_reverse = 0.0f;
                    engine_stalled = false;
                }
            }
            else if (sounds_enabled)
                EngineSndNFS();
        }
        else
        {
            if (on && tank_fuel > 0.02f || !on)
            {
                EngineSnd(on);
                if (!engine_on)
                {
                    power_forward = 0.0f;
                    power_reverse = 0.0f;
                    engine_stalled = false;
                }
            }
            else if (sounds_enabled)
                EngineSndNFS();
        }
    }
    return true;
}

// Sets the speed limit, rounded up where it is above 0 (PS2 name)
// FUNCTION: GAME 0x4cb6a0
bool C_Vehicle::SetSpeedLimit(float limit)
{
    speed_limit = limit;
    if (limit > 0.0f)
        speed_limit = limit + 0.5f;
    return true;
}

// Fills the tank up to fuel, at most its size (PS2 name)
// FUNCTION: GAME 0x4cb6e0
bool C_Vehicle::SetFuel(float fuel)
{
    if (fuel > tank_size)
        fuel = tank_size;
    tank_fuel = fuel;
    return true;
}

// Pulls the handbrake up over time, or lets it go (PS2 name; PS2's takes a second bool)
// FUNCTION: GAME 0x4cb710
bool C_Vehicle::SetHandbrake(bool on)
{
    if (on)
    {
        handbrake_timer += time_step;
        if (handbrake_timer > handbrake_ramp_time)
            handbrake_timer = handbrake_ramp_time;
        handbrake_value = handbrake_timer / handbrake_ramp_time * handbrake_force;
        return true;
    }
    handbrake_value = 0.0f;
    handbrake_timer = 0.0f;
    return true;
}

// Turns the vehicle's sounds on, or off (PS2 name)
// FUNCTION: GAME 0x4cb780
void C_Vehicle::EnableSounds(bool on)
{
    if (!on && sounds_enabled)
        SoundOff();
    sounds_enabled = on;
}

// Sets the time the engine's ignition cuts for, 5 to 50 ms (PS2 name)
// FUNCTION: GAME 0x4cb7b0
bool C_Vehicle::SetCutTime(int time)
{
    if (time < 5 || time > 50)
        return false;
    cut_time = time * 0.001f;
    return true;
}

// Pushes the car at a point with an impulse: its velocity and, unless flags says otherwise, its angular velocity change
// FUNCTION: GAME 0x4cb7e0
void C_Vehicle::ExternalImpuls(const S_vector &impuls, const S_vector &pos, uint flags, const S_vector &axis_scale)
{
    S_vector r = pos - world_pos;
    if (!(flags & 1))
    {
        velocity += impuls * (1.0f / mass);
        velocity_dir = velocity;
        velocity_dir.Normalize();
    }
    if (!(flags & 2))
    {
        S_matrix m = inv_model_matrix;
        m(0, 0) *= inv_inertia.x;
        m(1, 0) *= inv_inertia.x;
        m(2, 0) *= inv_inertia.x;
        m(0, 1) *= inv_inertia.y;
        m(1, 1) *= inv_inertia.y;
        m(2, 1) *= inv_inertia.y;
        m(0, 2) *= inv_inertia.z;
        m(1, 2) *= inv_inertia.z;
        m(2, 2) *= inv_inertia.z;
        m *= model_matrix;
        S_vector c = r.Cross(impuls);
        S_matrix a = inv_model_matrix;
        S_matrix b = model_matrix;
        b(3).x = b(3).y = b(3).z = 0.0f;
        a(3).x = a(3).y = a(3).z = 0.0f;
        S_vector t = (c * m) * a;
        t *= axis_scale;
        t *= b;
        angular_velocity -= t;
    }
    wake_request = true;
    if (wake_up)
        wake_up(callback_context);
}

// Pushes the car at a point with a force: it adds to the forces' sums
// FUNCTION: GAME 0x4cbbd0
void C_Vehicle::ExternalForce(const S_vector &force, const S_vector &pos, uint flags, const S_vector &axis_scale)
{
    if (!(flags & 1))
        force_sum += force;
    if (!(flags & 2))
    {
        S_matrix a = inv_model_matrix;
        S_matrix b = model_matrix;
        b(3).x = b(3).y = b(3).z = 0.0f;
        a(3).x = a(3).y = a(3).z = 0.0f;
        S_vector t = force.Cross(pos - world_pos) * a;
        t *= axis_scale;
        t *= b;
        torque_sum += t;
    }
    wake_request = true;
    if (wake_up)
        wake_up(callback_context);
}

// Collision with another body: the impulse along the normal changes the velocity and the angular velocity, deforms and
// damages
// FUNCTION: GAME 0x4cbd70
void C_Vehicle::DoCollision(const void *other, float bounce, const S_vector &pos, const S_vector &normal,
                            const S_vector &move, float unused)
{
    S_vector r = pos - world_pos;
    S_vector impuls = normal * bounce;
    velocity += impuls * (1.0f / mass);
    S_vector d;
    d = r.Cross(impuls);
    d *= inv_model_rot_matrix;
    d *= inv_inertia;
    d *= model_rot_matrix;
    angular_velocity -= d;
    S_vector back = -move;
    float force = impuls.Magnitude();
    if (detail_flags & VEHDETAIL_DEFORM)
        Deform(pos, back, 0.45f, force, 0, NULL);
    if (detail_flags & VEHDETAIL_DAMAGE)
    {
        DamageVehicle(force);
        if (callback_WC)
            callback_WC(callback_context, impuls, impuls, pos, 0.45f, velocity, other, NULL, true);
    }
    velocity_dir = velocity;
    velocity_dir.Normalize();
    wake_request = true;
}

// Collision with something that doesn't move: the impulse along the normal changes the velocity and the angular
// velocity
// FUNCTION: GAME 0x4cc140
void C_Vehicle::DoCollisionStatic(const S_vector &pos, const S_vector &normal, const S_vector &move)
{
    S_vector d;
    S_vector r = pos - world_pos;
    S_vector rvel = (velocity - angular_velocity.Cross(r)) - move;
    S_vector n = -normal;
    float approach = rvel.Dot(n);
    if (approach < 0.0f)
    {
        float bounce = approach * -1.1f;
        d = r.Cross(n);
        d *= inv_model_rot_matrix;
        d *= inv_inertia;
        d *= model_rot_matrix;
        float denom = d.Cross(r).Dot(n);
        denom += 1.0f / mass;
        if (fabs(denom) < 1e-6f)
            denom = 1e-6f;
        S_vector f = S_vector(n * (bounce / denom)); // the copy through the temporary is the original's
        velocity += f * (1.0f / mass);
        d = r.Cross(f);
        d *= inv_model_rot_matrix;
        d *= inv_inertia;
        d *= model_rot_matrix;
        angular_velocity -= d;
    }
    wake_request = true;
}

// The point's velocity and the response of a push along dir (PS2 name)
// FUNCTION: GAME 0x4cc4b0
void C_Vehicle::GetRVelMassJ(const S_vector &pos, const S_vector &dir, S_vector *rvel, S_vector *point_vel,
                             float *mass, S_vector *rot_response)
{
    *rvel = pos - world_pos;
    *point_vel = velocity;
    *point_vel -= angular_velocity.Cross(*rvel);
    *mass = this->mass;
    *rot_response = rvel->Cross(dir);
    *rot_response *= inv_model_rot_matrix;
    *rot_response *= inv_inertia;
    *rot_response *= model_rot_matrix;
}

// FUNCTION: GAME 0x4cc620
const S_vector &C_Vehicle::GetHeadPos()
{
    return head_pos;
}

// Engine moment at a rotation speed and gear
// FUNCTION: GAME 0x4cc630
bool C_Vehicle::_GetMaxMomentByRot(float rot, float *moment, int gear, bool with_drag)
{
    if (gear < -1 || gear > num_gears || rot + 0.001f < init.min_rotations || rot - 0.001f > init.max_rotations)
        return false;
    rot /= 60.0f;
    float m = ComputeMoment(rot, 1.0f);
    if (with_drag)
        m += ComputeMoment(rot, 0.0f);
    if (gear)
        m *= gear_ratios[gear];
    *moment = m;
    return true;
}

// Works the vehicle's centre of mass and its moments of inertia out from the seats' and the ballast's masses (PS2
// name; inlined, so the PC has no copy of its own)
inline void C_Vehicle::ComputeMass(int num_seats, int num_ballast)
{
    S_vector center;
    S_vector vec;
    center = seats[0].pos;
    float total = seats[0].mass;
    for (int i = 1; i < num_seats; i++)
    {
        vec = seats[i].pos - center;
        if (seats[i].mass < 0.001f && total < 0.001f)
            vec.Zero();
        else
            vec *= seats[i].mass / (total + seats[i].mass);
        center += vec;
        total += seats[i].mass;
    }
    for (int j = num_ballast; j--;)
    {
        vec = ballasts[j].pos - center;
        if (ballasts[j].mass < 0.001f && total < 0.001f)
            vec.Zero();
        else
            vec *= ballasts[j].mass / (total + ballasts[j].mass);
        center += vec;
        total += ballasts[j].mass;
    }
    vec = center - empty_center_of_mass;
    vec *= total / (total + empty_mass);
    center_of_mass = empty_center_of_mass + vec;
    float inertia = vec.Magnitude();
    inertia = inertia * inertia * total;
    inv_inertia.x = 1.0f / (1.0f / empty_inv_inertia.x + inertia);
    inv_inertia.y = 1.0f / (1.0f / empty_inv_inertia.y + inertia);
    inv_inertia.z = 1.0f / (1.0f / empty_inv_inertia.z + inertia);
}

static inline bool SetPassengerMass(std::vector<S_vehicle_seat> &seats, int index, int count, float mass)
{
    if (index >= count)
        return false;
    seats[index].mass = mass;
    return true;
}

// Sets a seat's mass and works the vehicle's centre of mass and its moments out again
// FUNCTION: GAME 0x4cc6e0
void C_Vehicle::SetSeatMass(int seat, float mass)
{
    int num_seats = seats.size();
    if (SetPassengerMass(seats, seat, num_seats, mass))
    {
        ComputeMass(num_seats, ballasts.size());
        wake_request = true;
    }
}
// SetSeatMass's body ends at its `ret 8` 0x4cca30; the row's window ran on through the aligner's fill
// 0x4cca33-0x4cca3f before CodePos's prologue at 0x4cca40. The marker bounds the row at the body's end
// (boundary carryover from the donor's measured batch; no code change).
// GLOBAL: GAME 0x4cca39
// C_Vehicle_unknown_4cca39

// Packs a position, relative to the vehicle's size, into bits' bits: x and y a third each, z the rest (PS2 name)
// FUNCTION: GAME 0x4cca40
uint C_Vehicle::CodePos(int bits, const S_vector &pos)
{
    S_vector p = pos + pivot_pos_2;
    // nz first and n a copy of it: the original's registers need that order (here and in DecodePos)
    int nz = bits / 3;
    int n = nz;
    nz += bits % 3;
    float mask = (float)((1 << n) - 1);
    uint x = (uint)(p.x / vehicle_size_2.x * mask);
    uint y = (uint)(p.y / vehicle_size_2.y * mask);
    uint z = (uint)((p.z / vehicle_size_2.z) * (float)((1 << nz) - 1));
    return (((x << n) | y) << nz) | z;
}

// Unpacks CodePos's position (PS2 name)
// FUNCTION: GAME 0x4ccaf0
S_vector C_Vehicle::DecodePos(int bits, uint code)
{
    int nz = bits / 3;
    int n = nz;
    nz += bits % 3;
    int mask = (1 << n) - 1;
    int maskz = (1 << nz) - 1;
    S_vector v;
    v.z = (float)(code & maskz) / maskz * vehicle_size_2.z;
    code >>= nz;
    v.y = (float)(code & mask) / (float)mask * vehicle_size_2.y;
    code >>= n;
    v.x = (float)(code & mask) / (float)mask * vehicle_size_2.x;
    v -= pivot_pos_2;
    return v;
}

// The id of a part: its frame's name, after the last dot, taken four bytes at a time and xored (PS2 name)
// FUNCTION: GAME 0x4ccbc0
uint C_Vehicle::CodeIndexDan(int index)
{
    uint code = -1;
    const char *name = deform_zones[index].frame->GetName();
    const char *dot = strrchr(name, '.');
    if (dot)
        name = dot + 1;
    int len = strlen(name);
    if (len)
    {
        if (len < 4)
        {
            code = 0;
            memcpy(&code, name, len);
        }
        else
        {
            memcpy(&code, name, 4);
            len -= 4;
            name += 4;
            while (len > 0)
            {
                int count = Min(len, 4);
                uint part = 0;
                memcpy(&part, name, count);
                code ^= part;
                len -= count;
                name += count;
            }
        }
    }
    return code;
}

// The index of the part whose CodeIndexDan is code, -1 for none (PS2 name)
// FUNCTION: GAME 0x4cccc0
int C_Vehicle::DecodeIndexDan(uint code)
{
    if (code == -1)
        return -1;
    for (int i = deform_zones.size(); i--;)
    {
        if (CodeIndexDan(i) == code)
            return i;
    }
    return -1;
}

// The position of a part, in the model's space, coded to bits' bits (the name is a guess)
// FUNCTION: GAME 0x4ccd20
uint C_Vehicle::CodeZonePos(int bits, int index)
{
    S_vector pos;
    I3D_frame *parent = deform_zones[index].frame->GetParent();
    if (parent == model_frame)
        pos = deform_zones[index].frame->GetPos();
    else
    {
        pos = deform_zones[index].frame->GetPos() * parent->GetLocalMatrix();
        parent = parent->GetParent();
        while (parent != model_frame)
        {
            pos *= parent->GetLocalMatrix();
            parent = parent->m_pParent; // the member, not GetParent(): the original's code
        }
    }
    return CodePos(bits, pos);
}

// Finds the part nearest to a position coded to bits' bits, among those of the DEFZONE_* type if there is one, and
// without the hidden ones if visible_only is set; -1 for none (the name is a guess)
// FUNCTION: GAME 0x4ccf20
int C_Vehicle::FindZoneByPos(int bits, uint code, ushort type, bool visible_only)
{
    S_vector target = DecodePos(bits, code);
    float best = 1000.0f;
    int best_index = -1;
    int i;

    if (type > 0)
    {
        if (!visible_only)
        {
            for (i = deform_zones.size(); i--; )
            {
                if (deform_zones[i].type != type)
                    continue;
                I3D_frame *parent = deform_zones[i].frame->GetParent();
                S_vector p;
                if (parent == model_frame)
                    p = deform_zones[i].frame->GetPos();
                else
                {
#pragma inline_depth(0)
                    parent->UpdateMatrix();
#pragma inline_depth()
                    p = deform_zones[i].frame->GetPos() * parent->m_LocalMatrix;
                    while ((parent = parent->GetParent()) != model_frame)
                        p *= parent->GetLocalMatrix();
                }
                float dx = p.x - target.x;
                float dy = p.y - target.y;
                float dz = p.z - target.z;
                float d = dx * dx + (dy * dy + dz * dz);
                if (d < best)
                {
                    best = d;
                    best_index = i;
                }
            }
        }
        else
        {
            for (i = deform_zones.size(); i--; )
            {
                if (deform_zones[i].type != type)
                    continue;
                if (deform_zones[i].flags & DEFZONEF_HIDDEN)
                    continue;
                I3D_frame *parent = deform_zones[i].frame->GetParent();
                S_vector p;
                if (parent == model_frame)
                    p = deform_zones[i].frame->GetPos();
                else
                {
#pragma inline_depth(0)
                    parent->UpdateMatrix();
#pragma inline_depth()
                    p = deform_zones[i].frame->GetPos() * parent->m_LocalMatrix;
                    while ((parent = parent->GetParent()) != model_frame)
                        p *= parent->GetLocalMatrix();
                }
                float dx = p.x - target.x;
                float dy = p.y - target.y;
                float dz = p.z - target.z;
                float d = dx * dx;
                d += dz * dz;
                d += dy * dy;
                if (d < best)
                {
                    best = d;
                    best_index = i;
                }
            }
        }
    }
    else
    {
        if (!visible_only)
        {
            for (i = deform_zones.size(); i--; )
            {
                I3D_frame *parent = deform_zones[i].frame->GetParent();
                S_vector p;
                if (parent == model_frame)
                    p = deform_zones[i].frame->GetPos();
                else
                {
#pragma inline_depth(0)
                    parent->UpdateMatrix();
#pragma inline_depth()
                    p = deform_zones[i].frame->GetPos() * parent->m_LocalMatrix;
                    while ((parent = parent->GetParent()) != model_frame)
                        p *= parent->GetLocalMatrix();
                }
                float dx = p.x - target.x;
                float dy = p.y - target.y;
                float dz = p.z - target.z;
                float d = dx * dx;
                d += dz * dz;
                d += dy * dy;
                if (d < best)
                {
                    best = d;
                    best_index = i;
                }
            }
        }
        else
        {
            for (i = deform_zones.size(); i--; )
            {
                if (deform_zones[i].flags & DEFZONEF_HIDDEN)
                    continue;
                I3D_frame *parent = deform_zones[i].frame->GetParent();
                S_vector p;
                if (parent == model_frame)
                    p = deform_zones[i].frame->GetPos();
                else
                {
#pragma inline_depth(0)
                    parent->UpdateMatrix();
#pragma inline_depth()
                    p = deform_zones[i].frame->GetPos() * parent->m_LocalMatrix;
                    while ((parent = parent->GetParent()) != model_frame)
                        p *= parent->GetLocalMatrix();
                }
                float dx = p.x - target.x;
                float dy = p.y - target.y;
                float dz = p.z - target.z;
                float d = dx * dx;
                d += dz * dz;
                d += dy * dy;
                if (d < best)
                {
                    best = d;
                    best_index = i;
                }
            }
        }
    }
    return best_index;
}

// The engine's revolutions a minute, 0 while it is off (PS2 name)
// FUNCTION: GAME 0x4cd590
float C_Vehicle::GetRotations()
{
    if (engine_on)
        return rotations * 60.0f;
    return 0.0f;
}

// FUNCTION: GAME 0x4cd5b0
bool C_Vehicle::IsVehicleUnstable()
{
    return vehicle_flags & VEHF_UNSTABLE;
}

// FUNCTION: GAME 0x4cd5c0
const S_vector &C_Vehicle::GetVehicleSize(bool b)
{
    return b ? vehicle_size_2 : vehicle_size;
}

// FUNCTION: GAME 0x4cd5e0
const S_vector &C_Vehicle::GetVehiclePivotPos(bool b)
{
    return b ? pivot_pos_2 : pivot_pos;
}

// Counts the locks up or down, the vehicle locked while there are any (PS2 name)
// FUNCTION: GAME 0x4cd600
void C_Vehicle::LockVehicle(bool lock)
{
    // The count and the flags go through these locals, as the original's eax and edx do
    int count;
    if (lock)
        count = lock_count + 1;
    else
        count = lock_count - 1;
    uint flags = vehicle_flags;
    lock_count = count;
    if (count > 0)
        flags |= VEHF_LOCKED;
    else
        flags &= ~VEHF_LOCKED;
    vehicle_flags = flags;
}

// Sizes the projector lights of the lights' kinds the bits of projector name
// FUNCTION: GAME 0x4cd640
void C_Vehicle::SetProjectorSize(uint projector, const S_vector &size)
{
    if (projector & VLIGHT_PROJECTOR_INDICATOR)
    {
        int i = lamps.size();
        while (i--)
        {
            if ((lamps[i].type == LIGHTTYPE_INDICATOR_L || lamps[i].type == LIGHTTYPE_INDICATOR_R) &&
                lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_LIGHT)
    {
        int i = lamps.size();
        while (i--)
        {
            if ((lamps[i].type == LIGHTTYPE_LIGHT_L || lamps[i].type == LIGHTTYPE_LIGHT_R) && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_BACK_INDICATOR)
    {
        int i = lamps.size();
        while (i--)
        {
            if ((lamps[i].type == LIGHTTYPE_BACK_INDICATOR_L || lamps[i].type == LIGHTTYPE_BACK_INDICATOR_R) &&
                lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_MAIN)
    {
        int i = lamps.size();
        while (i--)
        {
            if (lamps[i].type == LIGHTTYPE_REAR && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_BRAKE)
    {
        int i = lamps.size();
        while (i--)
        {
            if (lamps[i].type == LIGHTTYPE_BRAKE && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_REVERSE)
    {
        int i = lamps.size();
        while (i--)
        {
            if (lamps[i].type == LIGHTTYPE_REVERSE && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
}

// Opens a door so far; at once where at_once is set, else it is left to the doors' tick
// FUNCTION: GAME 0x4cda20
void C_Vehicle::OpenDoor(int door, float open, bool at_once)
{
    if (!seats[door].door)
        return;
    seats[door].door->target_angle = open * seats[door].door->max_angle;
    seats[door].door->flags |= DOORF_MOVING;
    if (at_once)
    {
        seats[door].door->angle = seats[door].door->target_angle;
        bool sounds = sounds_enabled;
        sounds_enabled = false;
        DoDoors(0.000001f);
        sounds_enabled = sounds;
        seats[door].door->frame->Update();
    }
    else if (wake_up)
        wake_up(callback_context);
}

// The door's largest opening
// FUNCTION: GAME 0x4cdac0
void C_Vehicle::SetMaxDoorAngle(int door, float angle)
{
    if (seats[door].door)
        seats[door].door->max_angle = angle;
}

// The door's opening speed; gives the old one, 0 for no door
// FUNCTION: GAME 0x4cdae0
float C_Vehicle::SetSpeedDoorOpen(int door, float speed)
{
    if (seats[door].door)
    {
        float old = seats[door].door->open_speed;
        seats[door].door->open_speed = speed;
        return old;
    }
    return 0.0f;
}

// Swaps the vehicle's own collision for the special ones (a set of them), if they are on
// FUNCTION: GAME 0x4cdb10
bool C_Vehicle::SetSpecialDynamicColls(bool on)
{
    if (special_dynamic_colls == on)
        return true;
    if (!special_colls.size())
        return false;
    if (special_dynamic_colls)
    {
        int i = special_colls.size();
        while (i--)
            gifCollision.DynErase(&special_colls[i]);
    }
    else
        gifCollision.DynErase(&dyn_coll);
    special_dynamic_colls = on;
    if (dynamic_colls_on)
    {
        if (on)
        {
            int i = special_colls.size();
            while (i--)
            {
                ((I3D_bsphere &)special_colls[i].bsphere).pos = model_pos;
                if (special_coll_settings[i].on)
                {
                    gifCollision.DynInsert(&special_colls[i]);
                    gifCollision.DynUpdate(&special_colls[i]);
                }
            }
        }
        else
        {
            ((I3D_bsphere &)dyn_coll.bsphere).pos = model_pos;
            gifCollision.DynInsert(&dyn_coll);
            gifCollision.DynUpdate(&dyn_coll);
        }
    }
    return true;
}

// Puts the vehicle's collisions into the grid or takes them out, those of its own or the special ones;
// the second flag does the same for the other one
// FUNCTION: GAME 0x4cdcc0
void C_Vehicle::SetDynamicCollsOn(bool on, bool upper_on)
{
    if (on != dynamic_colls_on)
    {
        dynamic_colls_on = on;
        if (on)
        {
            if (special_dynamic_colls)
            {
                int i = special_colls.size();
                while (i--)
                {
                    ((I3D_bsphere &)special_colls[i].bsphere).pos = model_pos;
                    if (special_coll_settings[i].on)
                    {
                        gifCollision.DynInsert(&special_colls[i]);
                        gifCollision.DynUpdate(&special_colls[i]);
                    }
                }
            }
            else
            {
                ((I3D_bsphere &)dyn_coll.bsphere).pos = model_pos;
                gifCollision.DynInsert(&dyn_coll);
                gifCollision.DynUpdate(&dyn_coll);
            }
        }
        else
        {
            if (special_dynamic_colls)
            {
                int i = special_colls.size();
                while (i--)
                    gifCollision.DynErase(&special_colls[i]);
            }
            else
                gifCollision.DynErase(&dyn_coll);
        }
    }
    if (upper_on != upper_coll_on)
    {
        upper_coll_on = upper_on;
        if (upper_on)
        {
            ((I3D_bsphere &)upper_coll.bsphere).pos = model_pos;
            gifCollision.DynInsert(&upper_coll);
            gifCollision.DynUpdate(&upper_coll);
        }
        else
            gifCollision.DynErase(&upper_coll);
    }
}

// Takes the vehicle's matrices, its position, axes, velocity's direction and speed from its model's frame
// FUNCTION: GAME 0x4cde90
void C_Vehicle::UpdateImportantVariables()
{
    const S_matrix &m = model_frame->GetMatrix();
    model_matrix = m;
    inv_model_matrix = m;
    inv_model_matrix.Invert();
    model_rot_matrix = model_matrix;
    model_rot_matrix(3).Zero();
    inv_model_rot_matrix = inv_model_matrix;
    inv_model_rot_matrix(3).Zero();
    model_pos = model_frame->GetWorldPos();
    world_pos = center_of_mass * model_matrix;
    model_right = model_matrix(0);
    model_up = model_matrix(1);
    model_dir = model_matrix(2);
    velocity_dir = velocity;
    velocity_dir.Normalize();
    speed = velocity.Magnitude();
}

// Zeroes the two vectors of each body collision and of those under it, the last ones first
// FUNCTION: GAME 0x4ce190
void C_Vehicle::ClearBodyCollAddTrack(std::vector<S_COLBODY_HEAD> *heads)
{
    int i = heads->size();
    while (i--)
    {
        (*heads)[i].add_track.Zero();
        int j = (*heads)[i].emitors.size();
        while (j--)
            (*heads)[i].emitors[j].add_track.Zero();
        if ((*heads)[i].children.size())
            ClearBodyCollAddTrack(&(*heads)[i].children);
    }
}

// Adds the lights the vehicle has to the sectors that its lights are in: those of the lights that aren't
// projectors, then the projectors'
// FUNCTION: GAME 0x4ce290
void C_Vehicle::AddProjectorLightsToSectors()
{
    int i = lamps.size();
    while (i--)
    {
        I3D_light *light = lamps[i].projector_light;
        if (light)
        {
            int j = light_projectors.size();
            while (j--)
            {
                if (light == light_projectors[j].light)
                    break;
            }
            if (j < 0)
            {
                int k = v_light_sector.size();
                while (k--)
                    v_light_sector[k]->AddLight(lamps[i].projector_light);
            }
        }
    }
    i = light_projectors.size();
    while (i--)
    {
        int k = v_light_sector.size();
        while (k--)
            v_light_sector[k]->AddLight(light_projectors[i].light);
    }
}

// Takes them out again, and unlinks the lights
// FUNCTION: GAME 0x4ce3f0
void C_Vehicle::DeleteProjectorLightsFromSectors()
{
    int i = lamps.size();
    while (i--)
    {
        I3D_light *light = lamps[i].projector_light;
        if (light)
        {
            int j = light_projectors.size();
            while (j--)
            {
                if (light == light_projectors[j].light)
                    break;
            }
            if (j < 0)
            {
                int k = v_light_sector.size();
                while (k--)
                    v_light_sector[k]->DeleteLight(lamps[i].projector_light);
            }
            lamps[i].projector_light->LinkTo(NULL, 0);
        }
    }
    i = light_projectors.size();
    while (i--)
    {
        int k = v_light_sector.size();
        while (k--)
            v_light_sector[k]->DeleteLight(light_projectors[i].light);
        light_projectors[i].light->LinkTo(NULL, 0);
    }
}

// Unless it is there already, searched from the last one, as PS2's
// FUNCTION: GAME 0x4ce560
void C_Vehicle::AddSectorForProjectorLights(I3D_sector *sector)
{
    int i = v_light_sector.size();
    while (i--)
    {
        if (v_light_sector[i] == sector)
            break;
    }
    if (i < 0)
        v_light_sector.push_back(sector);
}

// The same for the sounds' sectors, which the scripts' SETTRAFFSECTORSND adds
// FUNCTION: GAME 0x4ce760
void C_Vehicle::AddSectorForSounds(I3D_sector *sector)
{
    int i = v_sound_sector.size();
    while (i--)
    {
        if (v_sound_sector[i] == sector)
            break;
    }
    if (i < 0)
        v_sound_sector.push_back(sector);
}

// Runs the vehicle's physics for up to time milliseconds on its own, with only VEHF_AWAKE in its flags and
// VEHDETAIL_AXLES and VEHDETAIL_WHEEL_RAYS in its details, until it comes to rest (VEHF_AT_REST): the vehicle
// settles. True if it did
// FUNCTION: GAME 0x4ce960
bool C_Vehicle::CalmVehicle(uint time)
{
    bool calm = false;
    int old_details = detail_flags;
    detail_flags = VEHDETAIL_WHEEL_RAYS | VEHDETAIL_AXLES;
    uint old_flags = vehicle_flags;
    wake_request = true;
    vehicle_flags = VEHF_AWAKE;
    uint start = timeGetTime();
    while (timeGetTime() - start < time)
    {
        Tick(83);
        if (vehicle_flags & VEHF_AT_REST)
        {
            calm = true;
            break;
        }
        if (velocity.y > 1.0f)
            velocity.Zero();
    }
    vehicle_flags = old_flags;
    Update(83);
    SetAngularVelocity(S_vector(0.0f, 0.0f, 0.0f));
    SetVelocity(S_vector(0.0f, 0.0f, 0.0f));
    speed = 0.0f;
    detail_flags = old_details;
    return calm;
}

// The size of the vehicle's saved state: the header, the doors, the deform zones with the vertices they changed, the
// seats and the wheels (PS2's GetVehicleStateSize and GetVehicleDamageDeformSize in one)
// FUNCTION: GAME 0x4ceb30
uint C_Vehicle::GetVehicleStateSize()
{
    uint lamps_size = sizeof(S_VEHICLE_STATE_LAMP) * lamps.size();
    uint zones_size = sizeof(S_VEHICLE_STATE_ZONE) * deform_zones.size();
    uint v;
    I3D_mesh_level *a, *b;
    I3D_vertex *va, *vb;
    for (uint z = deform_zones.size(); z--;)
    {
        uint count = 0;
        a = deform_zones_orig[z].mesh->GetLOD(0);
        b = deform_zones[z].mesh->GetLOD(0);
        va = a->LockVertices(0);
        vb = b->LockVertices(0);
        for (v = b->num_vertices; v--;)
        {
            float dx = vb[v].pos.x - va[v].pos.x;
            float dy = vb[v].pos.y - va[v].pos.y;
            float dz = vb[v].pos.z - va[v].pos.z;
            if (dx * dx + dy * dy + dz * dz > 0.0001f)
                count++;
        }
        zones_size += count * 4;
        a->UnlockVertices();
        b->UnlockVertices();
        if (deform_zones_orig[z].mesh->NumLODs() > 1)
        {
            count = 0;
            a = deform_zones_orig[z].mesh->GetLOD(1);
            b = deform_zones[z].mesh->GetLOD(1);
            va = a->LockVertices(0);
            vb = b->LockVertices(0);
            for (v = b->num_vertices; v--;)
            {
                float dx = vb[v].pos.x - va[v].pos.x;
                float dy = vb[v].pos.y - va[v].pos.y;
                float dz = vb[v].pos.z - va[v].pos.z;
                if (dx * dx + dy * dy + dz * dz > 0.0001f)
                    count++;
            }
            zones_size += count * 4;
            a->UnlockVertices();
            b->UnlockVertices();
        }
    }
    return sizeof(S_VEHICLE_STATE) + lamps_size + zones_size + sizeof(S_VEHICLE_STATE_SEAT) * seats.size() +
           sizeof(S_VEHICLE_STATE_WHEEL) * num_wheels;
}

// Writes the vehicle's saved state into buf, GetVehicleStateSize's bytes
// FUNCTION: GAME 0x4cee00
bool C_Vehicle::SaveVehicleState(void *buf)
{
    S_VEHICLE_STATE *state = (S_VEHICLE_STATE *)buf;
    int i;
    I3D_mesh_level *a, *b;
    I3D_vertex *va, *vb;
    state->version = VEHICLE_STATE_VERSION;
    state->size = GetVehicleStateSize();
    state->pos = model_pos;
    state->rot = model_frame->GetRot();
    state->velocity = velocity;
    state->angular_velocity = angular_velocity;
    state->handbrake_lock = handbrake_lock;
    state->lock_count = lock_count;
    state->damage_flags = damage_flags;
    state->lights = lights;
    state->old_lights = old_lights;
    state->blink_on_time = blink_on_time;
    state->blink_off_time = blink_off_time;
    state->blink_timer = blink_timer;
    state->indicator_steer_min = indicator_steer_min;
    state->flash_period = flash_period;
    state->flash_timer = flash_timer;
    state->unknown_140 = unknown_140;
    state->side_force_max = side_force_max;
    state->brake_force_max = brake_force_max;
    state->unknown_150 = unknown_150;
    state->steering_linearity = steering_linearity;
    state->clutch_linearity = clutch_linearity;
    state->unknown_1a0 = unknown_1a0;
    state->vehicle_flags = vehicle_flags;
    state->rest_timer = rest_timer;
    state->motor_power_factor = motor_power_factor;
    state->motor_energy = motor_energy;
    state->gearbox_energy = gearbox_energy;
    state->traction_control_gear = traction_control_gear;
    state->antilock = antilock;
    state->has_driver = has_driver;
    state->model_rendered = model_rendered;
    state->turn_radius = turn_radius;
    state->min_turn_radius = min_turn_radius;
    state->prev_power_forward = prev_power_forward;
    state->prev_power_reverse = prev_power_reverse;
    state->brake_timer = brake_timer;
    state->center_of_mass = center_of_mass;
    state->sounds_enabled = sounds_enabled;
    state->handbrake_value = handbrake_value;
    state->inv_inertia = inv_inertia;
    state->inside_view = inside_view;
    state->inside_sounds = inside_sounds;
    state->reverse_timer = reverse_timer;
    state->engine_load = engine_load;
    state->speed_limit = speed_limit;
    state->analog_steer = analog_steer;
    state->analog_power = analog_power;
    state->analog_brake = analog_brake;
    state->analog_clutch = analog_clutch;
    state->time_step = time_step;
    state->auto_gearing = auto_gearing;
    state->power_forward_applied = power_forward_applied;
    state->power_reverse_applied = power_reverse_applied;
    state->rotations = rotations;
    state->wheelspin = wheelspin;
    state->wheel_grip_moment = wheel_grip_moment;
    state->gear = gear;
    state->wanted_gear = wanted_gear;
    state->step_distance = step_distance;
    state->brake_value = brake_value;
    state->clutch_engagement = clutch_engagement;
    state->clutch_smoothed = clutch_smoothed;
    state->clutch_value = clutch_value;
    state->gear_flags = gear_flags;
    state->engine_stalled = engine_stalled;
    state->mass = mass;
    state->steer_max = steer_max;
    state->steer_target = steer_target;
    state->steer = steer;
    state->steer_diff = steer_diff;
    state->engine_starting = engine_starting;
    state->cut_time = cut_time;
    state->engine_on = engine_on;
    state->tank_fuel = tank_fuel;
    state->wake_request = wake_request;
    state->velocity_angle = velocity_angle;
    state->detail_flags = detail_flags;
    state->old_detail_flags = old_detail_flags;
    state->force_sum = force_sum;
    state->torque_sum = torque_sum;
    state->odometer = odometer;
    state->motor_cut = motor_cut;
    state->motor_cut_engine_on = motor_cut_engine_on;
    state->special_dynamic_colls = special_dynamic_colls;
    state->dynamic_colls_off = !dynamic_colls_on;
    state->num_lamps = lamps.size();
    uint lamps_size = sizeof(S_VEHICLE_STATE_LAMP) * state->num_lamps;
    S_VEHICLE_STATE_LAMP *lamp_out = (S_VEHICLE_STATE_LAMP *)(state + 1);
    for (i = state->num_lamps; i--;)
    {
        I3D_frame *frame = lamps[i].frame;
        lamp_out[i].code = CodePos(32, frame->GetWorldPos() * inv_model_matrix);
        lamp_out[i].flags = lamps[i].flags;
        lamp_out[i].energy = lamps[i].energy;
    }
    state->num_zones = deform_zones.size();
    uint zones_size = sizeof(S_VEHICLE_STATE_ZONE) * state->num_zones;
    S_VEHICLE_STATE_ZONE *zone = (S_VEHICLE_STATE_ZONE *)((uchar *)(state + 1) + lamps_size);
    for (int z = 0; z < (int)state->num_zones; z++)
    {
        zone->code = CodeIndexDan(z);
        zone->flags = deform_zones[z].flags;
        zone->energy = deform_zones[z].energy;
        zone->num_lod0 = 0;
        zone->num_lod1 = 0;
        a = deform_zones_orig[z].mesh->GetLOD(0);
        b = deform_zones[z].mesh->GetLOD(0);
        va = a->LockVertices(0);
        vb = b->LockVertices(0);
        for (i = b->num_vertices; i--;)
        {
            S_vector d = vb[i].pos - va[i].pos;
            if (d.x * d.x + d.y * d.y + d.z * d.z > 0.0001f)
                zone->num_lod0++;
        }
        // Each word holds a 14-bit vertex index followed by three 6-bit displacements.
        // Both passes fill the output backwards. Narrow each scaled delta to a byte before masking.
        const uint count0 = zone->num_lod0;
        zones_size += count0 * sizeof(uint);
        uint v = b->num_vertices;
        if (v)
        {
            uint *code = (uint *)(zone + 1) + count0;
            while (v--)
            {
                S_vector d = vb[v].pos - va[v].pos;
                if (d.x * d.x + d.y * d.y + d.z * d.z > 0.0001f)
                {
                    --code;
                    *code = (uint)v << 6;
                    *code = (*code | ((uchar)(int)((vb[v].pos.x - va[v].pos.x) * 50.0f) & 0x3f)) << 6;
                    *code = (*code | ((uchar)(int)((vb[v].pos.y - va[v].pos.y) * 50.0f) & 0x3f)) << 6;
                    *code |= ((uchar)(int)((vb[v].pos.z - va[v].pos.z) * 50.0f) & 0x3f);
                }
            }
        }
        a->UnlockVertices();
        b->UnlockVertices();
        if (deform_zones_orig[z].mesh->NumLODs() > 1)
        {
            a = deform_zones_orig[z].mesh->GetLOD(1);
            b = deform_zones[z].mesh->GetLOD(1);
            va = a->LockVertices(0);
            vb = b->LockVertices(0);
            for (i = b->num_vertices; i--;)
            {
                S_vector d = vb[i].pos - va[i].pos;
                if (d.x * d.x + d.y * d.y + d.z * d.z > 0.0001f)
                    zone->num_lod1++;
            }
            const uint count1 = zone->num_lod1;
            zones_size += count1 * sizeof(uint);
            // VC6 keeps the start of LOD 1 separate from its end cursor at 0x4cf6e3.
            uint *const &lod1 = (uint *)(zone + 1) + zone->num_lod0;
            i = b->num_vertices;
            if (i)
            {
                uint *code = lod1 + count1;
                while (i--)
                {
                    S_vector d = vb[i].pos - va[i].pos;
                    if (d.x * d.x + d.y * d.y + d.z * d.z > 0.0001f)
                    {
                        --code;
                        *code = (uint)i << 6;
                        *code = (*code | ((uchar)(int)((vb[i].pos.x - va[i].pos.x) * 50.0f) & 0x3f)) << 6;
                        *code = (*code | ((uchar)(int)((vb[i].pos.y - va[i].pos.y) * 50.0f) & 0x3f)) << 6;
                        *code |= ((uchar)(int)((vb[i].pos.z - va[i].pos.z) * 50.0f) & 0x3f);
                    }
                }
            }
            a->UnlockVertices();
            b->UnlockVertices();
        }
        zone = (S_VEHICLE_STATE_ZONE *)((uint *)(zone + 1) + zone->num_lod1 + zone->num_lod0);
    }
    state->num_seats = seats.size();
    S_VEHICLE_STATE_SEAT *seat_out = (S_VEHICLE_STATE_SEAT *)((uchar *)(state + 1) + lamps_size + zones_size);
    const uint seats_size = sizeof(S_VEHICLE_STATE_SEAT) * state->num_seats;
    for (i = state->num_seats; i--;)
    {
        seat_out[i].unknown_1c = seats[i].unknown_1c;
        seat_out[i].mass = seats[i].mass;
        if (seats[i].door)
        {
            seat_out[i].door_angle = seats[i].door->angle;
            seat_out[i].door_target_angle = seats[i].door->target_angle;
            seat_out[i].door_flags = seats[i].door->flags;
        }
    }
    state->num_wheels = num_wheels;
    S_VEHICLE_STATE_WHEEL *wheel_out = (S_VEHICLE_STATE_WHEEL *)((uchar *)(state + 1) + seats_size + zones_size +
                                                                 lamps_size);
    for (i = state->num_wheels; i--;)
    {
        wheel_out[i].support_force = wheels[i]->support_force;
        wheel_out[i].ground_normal = wheels[i]->ground_normal;
        wheel_out[i].ground_velocity = wheels[i]->ground_velocity;
        wheel_out[i].roll_dir = wheels[i]->roll_dir;
        wheel_out[i].tyre_force = wheels[i]->tyre_force;
        wheel_out[i].compression = wheels[i]->compression;
        wheel_out[i].grip_long = wheels[i]->grip_long;
        wheel_out[i].grip_lat = wheels[i]->grip_lat;
        wheel_out[i].surface = wheels[i]->surface;
        wheel_out[i].material = wheels[i]->material;
        wheel_out[i].slip_sin = wheels[i]->slip_sin;
        wheel_out[i].roll_angle = wheels[i]->roll_angle;
        wheel_out[i].bend_angle = wheels[i]->bend_angle;
        wheel_out[i].energy = wheels[i]->energy;
        wheel_out[i].flags = wheels[i]->flags & ~WHEELF_SKIDDING;
    }
    return true;
}

// Reads back what SaveVehicleState wrote: the placement and the motion, the state by value, then the doors', the
// deform zones', the seats' and the wheels' records, each with a count in the header (PS2 name)
// FUNCTION: GAME 0x4cfab0
bool C_Vehicle::LoadVehicleState(void *buf)
{
    uint idx;
    VC6_LIMIT_INLINING(1);
    S_VEHICLE_STATE *s = (S_VEHICLE_STATE *)buf;
    if (s->version != VEHICLE_STATE_VERSION)
        return false;
    Deactivate(VEHDEACT_UNLINK);
    model_frame->SetPos(s->pos);
    model_frame->SetRot(s->rot);
    model_frame->Update();
    S_matrix m = model_frame->GetMatrix();
    // Upside down: the axes are made again from the direction and the up vector
    if (m(1).AngleTo(S_vector(0.0f, -1.0f, 0.0f)) < 0.52f)
    {
        model_dir = m(2);
        model_up = -m(1);
        model_right = model_up.Cross(model_dir);
        model_dir = model_right.Cross(model_up);
        model_up.NormalizeLoadedUp();
        model_dir.Normalize();
        model_frame->SetDir1(model_dir, model_up);
        model_frame->Update();
    }
    Reset1();
    velocity = s->velocity;
    speed = velocity.Magnitude();
    velocity_dir = velocity;
    velocity_dir.Normalize();
    angular_velocity = s->angular_velocity;
    handbrake_lock = s->handbrake_lock;
    lock_count = s->lock_count;
    damage_flags = s->damage_flags;
    lights = s->lights;
    old_lights = s->old_lights;
    blink_on_time = s->blink_on_time;
    blink_off_time = s->blink_off_time;
    blink_timer = s->blink_timer;
    indicator_steer_min = s->indicator_steer_min;
    flash_period = s->flash_period;
    flash_timer = s->flash_timer;
    unknown_140 = s->unknown_140;
    side_force_max = s->side_force_max;
    brake_force_max = s->brake_force_max;
    unknown_150 = s->unknown_150;
    steering_linearity = s->steering_linearity;
    clutch_linearity = s->clutch_linearity;
    unknown_1a0 = s->unknown_1a0;
    vehicle_flags = s->vehicle_flags;
    rest_timer = s->rest_timer;
    motor_power_factor = s->motor_power_factor;
    motor_energy = s->motor_energy;
    gearbox_energy = s->gearbox_energy;
    traction_control_gear = s->traction_control_gear;
    antilock = s->antilock;
    has_driver = s->has_driver;
    model_rendered = s->model_rendered;
    turn_radius = s->turn_radius;
    min_turn_radius = s->min_turn_radius;
    prev_power_forward = s->prev_power_forward;
    prev_power_reverse = s->prev_power_reverse;
    brake_timer = s->brake_timer;
    center_of_mass = s->center_of_mass;
    sounds_enabled = s->sounds_enabled;
    handbrake_value = s->handbrake_value;
    inv_inertia = s->inv_inertia;
    inside_view = s->inside_view;
    inside_sounds = s->inside_sounds;
    reverse_timer = s->reverse_timer;
    engine_load = s->engine_load;
    speed_limit = s->speed_limit;
    analog_steer = s->analog_steer;
    analog_power = s->analog_power;
    analog_brake = s->analog_brake;
    analog_clutch = s->analog_clutch;
    time_step = s->time_step;
    auto_gearing = s->auto_gearing;
    power_forward_applied = s->power_forward_applied;
    power_reverse_applied = s->power_reverse_applied;
    rotations = s->rotations;
    wheelspin = s->wheelspin;
    wheel_grip_moment = s->wheel_grip_moment;
    gear = s->gear;
    wanted_gear = s->wanted_gear;
    step_distance = s->step_distance;
    brake_value = s->brake_value;
    clutch_engagement = s->clutch_engagement;
    clutch_value = s->clutch_value;
    clutch_smoothed = s->clutch_smoothed;
    gear_flags = s->gear_flags;
    engine_stalled = s->engine_stalled;
    mass = s->mass;
    steer_max = s->steer_max;
    steer_target = s->steer_target;
    steer = s->steer;
    steer_diff = s->steer_diff;
    engine_starting = s->engine_starting;
    cut_time = s->cut_time;
    engine_on = s->engine_on;
    tank_fuel = s->tank_fuel;
    wake_request = s->wake_request;
    velocity_angle = s->velocity_angle;
    detail_flags = s->detail_flags;
    old_detail_flags = s->old_detail_flags;
    force_sum = s->force_sum;
    torque_sum = s->torque_sum;
    odometer = s->odometer;
    motor_cut = s->motor_cut;
    motor_cut_engine_on = s->motor_cut_engine_on;
    special_dynamic_colls = s->special_dynamic_colls;
    SetDynamicCollsOn(!s->dynamic_colls_off, upper_coll_on);

    int i;
    I3D_mesh_level *orig_level, *level;
    I3D_vertex *orig_verts, *verts;
    int lamps_size = s->num_lamps * sizeof(S_VEHICLE_STATE_LAMP);
    S_VEHICLE_STATE_LAMP *lamp_rec = (S_VEHICLE_STATE_LAMP *)(s + 1);
    for (i = 0; i < s->num_lamps; i++)
    {
        S_vector pos = DecodePos(32, lamp_rec[i].code);
        uint best = lamps.size();
        float best_dist = 1e11f;
        for (int j = lamps.size(); j--;)
        {
            float dist = (lamps[j].frame->GetWorldPos() * inv_model_matrix - pos).Magnitude2();
            if (dist < best_dist)
            {
                best_dist = dist;
                best = i; // the original's slip: the record's index, not the lamp's j
            }
        }
        if (best < lamps.size())
        {
            lamps[best].flags = lamp_rec[i].flags;
            lamps[best].energy = lamp_rec[i].energy;
        }
    }

    uchar *zp = (uchar *)(s + 1) + lamps_size;
    // The seat records start after the stored zone headers, even when fewer zones are available.
    int zones_size = s->num_zones * sizeof(S_VEHICLE_STATE_ZONE);
    int num_zones = s->num_zones;
    if (num_zones > deform_zones.size())
        num_zones = deform_zones.size();
    for (i = 0; i < num_zones; i++)
    {
        S_VEHICLE_STATE_ZONE *z = (S_VEHICLE_STATE_ZONE *)zp;
        zones_size += (z->num_lod0 + z->num_lod1) * 4;
        int zone = DecodeIndexDan(z->code);
        if (zone >= 0)
        {
            deform_zones[zone].flags = z->flags;
            // The original's slip: some of the block below index the zone by the record's number i, not by zone
            if (deform_zones[i].type == DEFZONE_GLASS)
                DeformGlass(i, S_vector(0.0f, 1.0f, 0.0f));
            if ((deform_zones[zone].flags & DEFZONEF_HIDDEN) && deform_zones[i].type != DEFZONE_BODY)
                deform_zones[zone].frame->SetOn(false);
            deform_zones[zone].energy = z->energy;
            int vertex_count;
            uint *delta = (uint *)(zp + sizeof(S_VEHICLE_STATE_ZONE));
            {
                vertex_count = z->num_lod0;
                orig_level = deform_zones_orig[i].mesh->GetLOD(0);
                level = deform_zones[i].mesh->GetLOD(0);
                orig_verts = orig_level->LockVertices(0);
                verts = level->LockVertices(0);
                for (int n = vertex_count; n--;)
                {
                    idx = delta[n] >> 18;
                    verts[idx].pos.x = orig_verts[idx].pos.x + VEHICLE_STATE_DELTA(delta[n] >> 12) * 0.02f;
                    verts[idx].pos.y = orig_verts[idx].pos.y + VEHICLE_STATE_DELTA(delta[n] >> 6) * 0.02f;
                    verts[idx].pos.z = orig_verts[idx].pos.z + VEHICLE_STATE_DELTA(delta[n]) * 0.02f;
                }
                orig_level->UnlockVertices();
                level->UnlockVertices();
                ((I3D_object *)deform_zones[i].frame)->UpdateVertices(0);
                deform_zones[i].mesh->GetLOD(0)->UpdateBBox();
                deform_zones[i].mesh->UpdateBoundVolume();
            }
            if (deform_zones_orig[i].mesh->NumLODs() > 1)
            {
                uint *delta1 = delta + z->num_lod0;
                vertex_count = z->num_lod1;
                orig_level = deform_zones_orig[i].mesh->GetLOD(1);
                level = deform_zones[i].mesh->GetLOD(1);
                orig_verts = orig_level->LockVertices(0);
                verts = level->LockVertices(0);
                for (int n = vertex_count; n--;)
                {
                    idx = delta1[n] >> 18;
                    verts[idx].pos.x = orig_verts[idx].pos.x + VEHICLE_STATE_DELTA(delta1[n] >> 12) * 0.02f;
                    verts[idx].pos.y = orig_verts[idx].pos.y + VEHICLE_STATE_DELTA(delta1[n] >> 6) * 0.02f;
                    verts[idx].pos.z = orig_verts[idx].pos.z + VEHICLE_STATE_DELTA(delta1[n]) * 0.02f;
                }
                orig_level->UnlockVertices();
                level->UnlockVertices();
                ((I3D_object *)deform_zones[i].frame)->UpdateVertices(1);
                deform_zones[i].mesh->GetLOD(1)->UpdateBBox();
                deform_zones[i].mesh->UpdateBoundVolume();
            }
            deform_zones[i].frame->Update();
        }
        zp += sizeof(S_VEHICLE_STATE_ZONE) + (z->num_lod0 + z->num_lod1) * 4;
    }

    int seats_size = s->num_seats * sizeof(S_VEHICLE_STATE_SEAT);
    S_VEHICLE_STATE_SEAT *seat_rec = (S_VEHICLE_STATE_SEAT *)((uchar *)(s + 1) + zones_size + lamps_size);
    for (i = s->num_seats; i--;)
    {
        if (i < seats.size())
        {
            seats[i].unknown_1c = seat_rec[i].unknown_1c;
            seats[i].mass = seat_rec[i].mass;
            if (seats[i].door)
            {
                seats[i].door->angle = seat_rec[i].door_angle;
                seats[i].door->target_angle = seat_rec[i].door_target_angle;
                seats[i].door->flags = seat_rec[i].door_flags;
            }
        }
    }

    S_VEHICLE_STATE_WHEEL *wheel_rec = (S_VEHICLE_STATE_WHEEL *)((uchar *)(s + 1) + seats_size + zones_size +
                                                                 lamps_size);
    for (i = s->num_wheels; i--;)
    {
        if (i < num_wheels)
        {
            wheels[i]->support_force = wheel_rec[i].support_force;
            wheels[i]->ground_normal = wheel_rec[i].ground_normal;
            wheels[i]->ground_velocity = wheel_rec[i].ground_velocity;
            wheels[i]->roll_dir = wheel_rec[i].roll_dir;
            wheels[i]->tyre_force = wheel_rec[i].tyre_force;
            wheels[i]->compression = wheel_rec[i].compression;
            wheels[i]->grip_long = wheel_rec[i].grip_long;
            wheels[i]->grip_lat = wheel_rec[i].grip_lat;
            wheels[i]->surface = wheel_rec[i].surface;
            wheels[i]->material = wheel_rec[i].material;
            wheels[i]->slip_sin = wheel_rec[i].slip_sin;
            wheels[i]->roll_angle = wheel_rec[i].roll_angle;
            wheels[i]->bend_angle = wheel_rec[i].bend_angle;
            wheels[i]->energy = wheel_rec[i].energy;
            wheels[i]->flags = wheel_rec[i].flags;
            wheels[i]->spring_force = wheels[i]->compression * wheels[i]->spring_stiffness;
            wheels[i]->parent->SetPos(wheels[i]->pos.x, wheels[i]->pos.y - wheels[i]->compression, wheels[i]->pos.z);
            wheels[i]->parent->Update();
            wheels[i]->world_pos = wheels[i]->frame->GetWorldPos();
            const S_vector &up = model_up;
            const S_vector &offset = up * wheels[i]->radius;
            wheels[i]->contact_pos = wheels[i]->world_pos - offset;
            if (wheels[i]->flags & WHEELF_DROPPED_OUT)
                wheels[i]->frame->SetOn(false);
        }
    }
    return true;
}

// Collects the frames' names and frames into InitRest's list (user is the list's head pointer)
// FUNCTION: GAME 0x4d0dd0
static I3DENUMRET __stdcall CbEnumObj(I3D_frame *frm, uint user)
{
    S_wheel *node = new S_wheel;
    if (!node)
        return I3DENUMRET_OK;
    node->name = NULL;
    node->frame = frm;
    node->name = new char[strlen(frm->GetName()) + 1];
    if (node->name)
        strcpy(node->name, frm->GetName());
    node->next = NULL;
    S_wheel **head = (S_wheel **)user;
    if (!*head)
    {
        *head = node;
        return I3DENUMRET_OK;
    }
    S_wheel *last = *head;
    while (last->next)
        last = last->next;
    last->next = node;
    return I3DENUMRET_OK;
}

// Takes the first frame (user points to a frame pointer)
// FUNCTION: GAME 0x4d0ea0 FOLDED
static I3DENUMRET __stdcall CbEnumObj1(I3D_frame *frm, uint user)
{
    *(I3D_frame **)user = frm;
    return I3DENUMRET_OK;
}

// Collects the frames into a vector (user points to it); C_car's identical callback is folded with this
// FUNCTION: GAME 0x4d0eb0 FOLDED
static I3DENUMRET __stdcall CbEnumObj6(I3D_frame *frm, uint user)
{
    ((std::vector<I3D_frame *> *)user)->push_back(frm);
    return I3DENUMRET_OK;
}

// Collects the body collision frames into Init's list: the first under the model's root, the rest into their parent's
// children
// FUNCTION: GAME 0x4d1060
static I3DENUMRET __stdcall CbEnumBodyColl(I3D_frame *frm, uint user)
{
    S_COL_POM *pom = (S_COL_POM *)user;
    std::vector<S_COLBODY_HEAD> &heads = *pom->heads;
    S_COLBODY_HEAD head;
    memset(&head, 0, sizeof(S_COLBODY_HEAD));
    head.frame = frm;
    head.is_box = frm->GetName()[pom->name_len + 7] == 'B';
    I3D_bbox bb = ((I3D_dummy *)frm)->bbox;
    head.radius = fabs(bb.max.y - bb.min.y) * 0.5;
    head.radius *= frm->GetWorldScale().y;
    head.pos = frm->GetPos();
    head.bbox = bb;
    head.bbox.min *= frm->GetWorldScale();
    head.bbox.max *= frm->GetWorldScale();
    if (head.frame->GetParent() == pom->root)
        heads.push_back(head);
    else if (!IsParent(heads, &head))
        heads.push_back(head);
    return I3DENUMRET_OK;
}

// Puts head into the children of the head whose frame is its frame's parent, looking through the list and the heads
// below it
// FUNCTION: GAME 0x4d1360
static bool IsParent(std::vector<S_COLBODY_HEAD> &heads, S_COLBODY_HEAD *head)
{
    I3D_frame *parent = head->frame->GetParent();
    for (uint i = heads.size(); i--;)
    {
        if (parent == heads[i].frame)
        {
            heads[i].children.push_back(*head);
            return true;
        }
        if (IsParent(heads[i].children, head))
            return true;
    }
    return false;
}

// Collects the collision spheres of each head's frame (CbEnumCollsActiveSphere), then of the heads under it
// FUNCTION: GAME 0x4d1490
void EnumColSphere(S_COL_POM *pom)
{
    std::vector<S_COLBODY_HEAD> &heads = *pom->heads;
    S_COL_POM sub;
    sub.name_len = pom->name_len;
    for (uint i = heads.size(); i--;)
    {
        sub.head = &heads[i];
        heads[i].frame->EnumFrames(CbEnumCollsActiveSphere, (uint)&sub, ENUMF_WILDMASK | ENUMF_DUMMY, "*");
        sub.heads = &heads[i].children;
        EnumColSphere(&sub);
    }
}

// Adds a collision sphere to the head for each frame under its frame, except the "BODYCOL" ones
// FUNCTION: GAME 0x4d1520
static I3DENUMRET __stdcall CbEnumCollsActiveSphere(I3D_frame *frm, uint user)
{
    S_COL_POM *pom = (S_COL_POM *)user;
    S_COLBODY_HEAD *head = pom->head;
    S_COLBODY_EMITOR emitor;
    // STRING: GAME 0x634c5c
    if (frm->GetParent() == head->frame && strncmp("BODYCOL", frm->GetName() + pom->name_len, 7))
    {
        I3D_bbox bb = ((I3D_dummy *)frm)->bbox;
        emitor.radius = fabs(bb.max.y - bb.min.y) * 0.5;
        emitor.radius *= frm->GetWorldScale().y;
        emitor.pos = frm->GetPos();
        emitor.frame = frm;
        head->emitors.push_back(emitor);
    }
    return I3DENUMRET_OK;
}

// Takes the body collision frames out of the model (after moving the positions into the vehicle's space), the heads
// and the spheres under them; returns whether one of the heads is a "M" one
// FUNCTION: GAME 0x4d17f0
bool C_Vehicle::PrepareBodyColls(std::vector<S_COLBODY_HEAD> *heads, const S_matrix *to_local, I3D_model *model,
    int name_len, bool in_body)
{
    bool result = false;
    for (uint i = heads->size(); i--;)
    {
        bool body = false;
        if ((*heads)[i].frame->GetName()[name_len + 7] == 'M' || (*heads)[i].frame->GetName()[name_len + 8] == 'M')
        {
            body = true;
            result = true;
        }
        for (uint j = (*heads)[i].emitors.size(); j--;)
        {
            if (!in_body && !body)
            {
                (*heads)[i].emitors[j].pos *= (*heads)[i].frame->GetMatrix();
                (*heads)[i].emitors[j].pos *= *to_local;
                (*heads)[i].emitors[j].frame->LinkTo(NULL, 0);
                model->DeleteFrame((*heads)[i].emitors[j].frame);
                (*heads)[i].emitors[j].frame = NULL;
            }
        }
        bool inner = PrepareBodyColls(&(*heads)[i].children, to_local, model, name_len, body | in_body);
        if (inner)
            result = true;
        if (!in_body && !body && !inner)
        {
            I3D_frame *parent = (*heads)[i].frame->GetParent();
            (*heads)[i].pos *= parent->GetMatrix();
            (*heads)[i].pos *= *to_local;
            S_vector &pp = (*heads)[i].pos;
            (*heads)[i].bbox.max += pp;
            (*heads)[i].bbox.min += (*heads)[i].pos;
            (*heads)[i].frame->LinkTo(NULL, 0);
            model->DeleteFrame((*heads)[i].frame);
            (*heads)[i].frame = NULL;
        }
    }
    return result;
}

// Makes a deform zone of each frame whose property has a "[DEFORM ...]" in it: the zone's type from the name, and a
// copy of the frame's mesh (user is the zones' vector)
// FUNCTION: GAME 0x4d1a80
static I3DENUMRET __stdcall CbEnumDeform(I3D_frame *frm, uint user)
{
    std::vector<S_DEFORM_ZONE> *zones = (std::vector<S_DEFORM_ZONE> *)user;
    // VC6 inlines the last vector::size in insert at 0x4d1da9.
    VC6_LIMIT_INLINING(5);
    S_DEFORM_ZONE zone;
    memset(&zone, 0, sizeof(S_DEFORM_ZONE));
    zone.frame = frm;
    const char *prop = frm->m_pProperty ? frm->m_pProperty : "";
    uint len = strlen(prop);
    if (len > 11)
    {
        uint i = 0;
        while (prop[i] != '[' && i < len)
            i++;
        if (i < len)
        {
            i++;
            int start = i;
            while (prop[i] != ']' && i < len)
                i++;
            if (i < len)
            {
                int n = i - start;
                const char *p = prop + start;
                if (n >= 10)
                {
                    // STRING: GAME 0x634cc8
                    if (n >= 11 && !strncmp(p, "DEFORM BODY", 11))
                        zone.type = DEFZONE_BODY;
                    // STRING: GAME 0x634cb8
                    else if (n >= 13 && !strncmp(p, "DEFORM BUMPER", 13))
                        zone.type = DEFZONE_BUMPER;
                    // STRING: GAME 0x634ca8
                    else if (n >= 12 && !strncmp(p, "DEFORM GLASS", 12))
                        zone.type = DEFZONE_GLASS;
                    // STRING: GAME 0x634c98
                    else if (n >= 12 && !strncmp(p, "DEFORM LIGHT", 12))
                        zone.type = DEFZONE_LIGHT;
                    // STRING: GAME 0x634c8c
                    else if (!strncmp(p, "DEFORM SPZ", 10))
                        zone.type = DEFZONE_SPZ;
                    // STRING: GAME 0x634c7c
                    else if (n >= 13 && !strncmp(p, "DEFORM MIRROR", 13))
                        zone.type = DEFZONE_MIRROR;
                    // STRING: GAME 0x634c70
                    else if (n >= 11 && !strncmp(p, "DEFORM WING", 11))
                        zone.type = DEFZONE_WING;
                    // STRING: GAME 0x634c64
                    else if (n >= 11 && !strncmp(p, "DEFORM DOOR", 11))
                        zone.type = DEFZONE_DOOR;
                    else if (n >= 11 && !strncmp(p, "DEFORM ROOF", 11))
                        zone.type = DEFZONE_ROOF;
                    else if (!zone.type)
                        return I3DENUMRET_OK;
                    zone.mesh = driver->CreateMesh();
                    if (!zone.mesh)
                        return I3DENUMRET_CANCEL;
                    I3D_mesh_object *src = ((I3D_object *)zone.frame)->GetMesh();
                    if (zone.mesh->Duplicate(src))
                        return I3DENUMRET_CANCEL;
                    // The second null check at 0x4d1c96 shares the cancellation path.
                    if (zone.mesh)
                    {
                        ((I3D_object *)zone.frame)->SetMesh(zone.mesh, false);
                        zone.mesh->Release();
                        zones->insert(zones->end(), 1, zone);
                    }
                    else
                    {
                        return I3DENUMRET_CANCEL;
                    }
                }
            }
        }
    }
    return I3DENUMRET_OK;
}

// The callbacks' setters (PS2 names), in PS2's order
// FUNCTION: GAME 0x4d1ed0
void C_Vehicle::SetCallbackACI(VEH_CALLBACK_ACI cb)
{
    callback_ACI = cb;
}

// FUNCTION: GAME 0x4d1ee0
void C_Vehicle::SetCallbackCC(VEH_CALLBACK_CC cb)
{
    callback_CC = cb;
}

// FUNCTION: GAME 0x4d1ef0
void C_Vehicle::SetCallbackCC1(VEH_CALLBACK_CC1 cb)
{
    callback_CC1 = cb;
}

// FUNCTION: GAME 0x4d1f00
void C_Vehicle::SetCallbackAF(VEH_CALLBACK_AF cb)
{
    callback_AF = cb;
}

// FUNCTION: GAME 0x4d1f10
void C_Vehicle::SetCallbackWC(VEH_CALLBACK_WC cb)
{
    callback_WC = cb;
}

// FUNCTION: GAME 0x4d1f20
void C_Vehicle::SetCallbackPD(VEH_CALLBACK_PD cb)
{
    callback_PD = cb;
}

// FUNCTION: GAME 0x4d1f30
void C_Vehicle::SetCallbackPDW(VEH_CALLBACK_PDW cb)
{
    callback_PDW = cb;
}

// FUNCTION: GAME 0x4d1f40
void C_Vehicle::SetCallbackBG(VEH_CALLBACK_BG cb)
{
    callback_BG = cb;
}

// FUNCTION: GAME 0x4d1f50
void C_Vehicle::SetCallbackWU(VEH_CALLBACK_WU cb)
{
    wake_up = cb;
}

// FUNCTION: GAME 0x4d1f60
void C_Vehicle::SetCallbackCFB(VEH_CALLBACK_CFB cb)
{
    callback_CFB = cb;
}

// FUNCTION: GAME 0x4d1f70
void C_Vehicle::SetCallbackCFW(VEH_CALLBACK_CFW cb)
{
    callback_CFW = cb;
}

// FUNCTION: GAME 0x4d1f80
void C_Vehicle::SetCallbackDVP(VEH_CALLBACK_DVP cb)
{
    callback_DVP = cb;
}

// FUNCTION: GAME 0x4d1f90
void C_Vehicle::SetCallbackVR(VEH_CALLBACK_VR cb)
{
    callback_VR = cb;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4bd650
// $E24

// SYNTHETIC: GAME 0x4bd660
// $E23

// SYNTHETIC: GAME 0x4bd6a0
// $E29

// SYNTHETIC: GAME 0x4bd6b0
// $E27

// SYNTHETIC: GAME 0x4bd720
// $E34

// SYNTHETIC: GAME 0x4bd730
// $E33

// SYNTHETIC: GAME 0x4bd7a0
// $E39

// SYNTHETIC: GAME 0x4bd7b0
// $E38

// SYNTHETIC: GAME 0x4bd820
// $E44

// SYNTHETIC: GAME 0x4bd830
// $E43

// SYNTHETIC: GAME 0x4bd880
// $E47

// SYNTHETIC: GAME 0x4bd8a0
// $E49

// SYNTHETIC: GAME 0x4bd8b0
// $E48

// SYNTHETIC: GAME 0x4d3480
// $E60

// SYNTHETIC: GAME 0x4d34a0
// $E59
