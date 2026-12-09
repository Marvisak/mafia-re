// The vehicles (PS2 C_Vehicle.cpp, the PC's file at 0x4bd650-0x4d34ac, docs/game-files.md), in PS2's order: the
// tables' statics, the constructor, Init and its parts (the rest of Init, PC only, then the axles and the lights), the
// destructor (PS2's CloseVehicle inlined), the light projectors, the resets, GameInit and GameDone, the tables C_car's
// loaders fill and CloseSystem frees (each table's Set before its Close), InitCar, the controls' setters, the external
// forces and collisions, the seats' masses, the recordings' packed positions, the doors, the dynamic collisions, the
// projector lights' and sounds' sectors, CalmVehicle, the saved state, the frame enumerations' callbacks and the
// SetCallback* setters.

#include "vehicles/C_Vehicle.h"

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
// Compiler-generated destructor guard for static vectors in this file (tests and sets a bit each,
// as our PDB names it).
// GLOBAL: GAME 0x63d9c0
// $S28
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
    unknown_304 = 0;
    wake_up = NULL;
    callback_CFB = NULL;
    callback_CFW = NULL;
    callback_DVP = NULL;
    callback_VR = NULL;
    unknown_31c = 0;
    unknown_98 = true;
    wheel_coll_flags = DYNCOLLF_UPPER | DYNCOLLF_UNKNOWN_100 | DYNCOLLF_UNKNOWN_200 | DYNCOLLF_UNKNOWN_400 |
        DYNCOLLF_UNKNOWN_800;
    body_coll_flags = DYNCOLLF_UPPER;
    wheel_coll_flags2 = 0;
    body_coll_flags2 = 0;
    unknown_2e0 = true;
    control_mode = 0;
    unknown_b0 = 1.0f;
    unknown_b4 = 0;
    unknown_13c = false;
    unknown_13d = false;
    blink_on_time = 0.4f;
    blink_off_time = 0.3f;
    blink_timer = 0.0f;
    indicator_steer_min = 0.2f;
    flash_timer = 0.0f;
    flash_period = 0.3f;
    unknown_194 = 0.0f;
    unknown_200 = 0;
    unknown_350 = 0.0f;
    inside_view = false;
    inside_sounds = false;
    wheel_list = NULL;
    wheels = NULL;
    frame_name = NULL;
    sounds_enabled = true;
    callback_context = NULL;
    num_slaifs = 0x32;
    cut_time = 0.028f;
    detail_flags = 0xdfff;
    old_detail_flags = 0xdfff;
    unknown_c70 = 0;
    steering_linearity = 0.5f;
    unknown_19c = 0.5f;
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
    unknown_938 = NULL;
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
    int i;
    int j;
    char buf[0x74];
    I3D_frame *centre;
    int w;
    model_frame = frm;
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
    while (i)
    {
        i--;
        S_matrix mat = body_frame->GetLocalMatrix();
        S_EXHAUST exhaust;
        exhaust.pos = frames[i]->GetPos() * mat;
        mat._41 = mat._42 = mat._43 = 0.0f;
        exhaust.dir = frames[i]->GetDir() * mat;
        exhausts.push_back(exhaust);
        frames[i]->LinkTo(NULL, 0);
        ((I3D_model *)model_frame)->DeleteFrame(frames[i]);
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
        settings.type = DYNCOLL_UNKNOWN_40;
        settings.on = true;
        special_coll_settings.push_back(settings);
        if (unknown_31c)
            unknown_31c(callback_context, frames[i], &special_coll_settings.back(), i);
        frames[i]->LinkTo(NULL, 0);
        ((I3D_model *)model_frame)->DeleteFrame(frames[i]);
    }

    // The driver's head
    I3D_frame *head = NULL;
    // STRING: GAME 0x634b3c
    model_frame->EnumFrames(CbEnumObj1, (uint)&head, ENUMF_DUMMY, "HEAD");
    if (head)
    {
        head_pos = head->GetPos() * body_frame->GetLocalMatrix();
        head->LinkTo(NULL, 0);
        ((I3D_model *)model_frame)->DeleteFrame(head);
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
    PrepareBodyColls(&body_colls, &inv_model_matrix, (I3D_model *)model_frame, strlen(frame_name) + 1, false);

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
                    I3D_frame *tmp = doors[i];
                    doors[i] = doors[j];
                    doors[j] = tmp;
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
            door.flags |= 0xc;
        // The "I" flag among the frame's properties
        const char *prop = door.frame->GetProperty();
        int k;
        if (strlen(prop))
        {
            k = 0;
            char c = prop[0];
            while (c != '[' && c)
                c = prop[++k];
            for (;;)
            {
                do
                    c = prop[++k];
                while (c != 'I' && c);
                if (prop[k] != 'I')
                    break;
                if (prop[k - 1] == ',' || prop[k - 1] == '[')
                    break;
            }
            if (prop[k] == 'I')
                door.flags |= 4;
        }
        // STRING: GAME 0x634b20
        door.window = door.frame->FindChildFrame("WINDOW*", ENUMF_VISUAL | ENUMF_WILDMASK);
        if (door.window)
        {
            door.window_pos = door.window->GetPos();
            door.window_pos_2.x = door.window_pos.x;
            door.window_pos_2.y = door.window_pos.y;
            door.window_pos_2.z = door.window_pos.y - 0.5f;
            door.unknown_50 = 0.3f;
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
            b.dir = ballast[i]->GetDir() * mat;
            ballasts.push_back(b);
            ballast[i]->LinkTo(NULL, 0);
            ((I3D_model *)model_frame)->DeleteFrame(ballast[i]);
        }
    }

    // The seats, in the order of the numbers too
    std::vector<I3D_frame *> seat_frames;
    // STRING: GAME 0x634b0c
    model_frame->EnumFrames(CbEnumObj6, (uint)&seat_frames, ENUMF_DUMMY | ENUMF_WILDMASK, "SEAT*");
    if (!(unknown_c70 & 2) && seat_frames.size() < 1)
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
                    I3D_frame *tmp = seat_frames[i];
                    seat_frames[i] = seat_frames[j];
                    seat_frames[j] = tmp;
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
        if (unknown_304)
            unknown_304(callback_context, seat_frames[i]);
        seat_frames[i]->LinkTo(NULL, 0);
        ((I3D_model *)model_frame)->DeleteFrame(seat_frames[i]);
    }
    // Each seat's door, where there is one
    for (i = 0; i < seats.size(); i++)
    {
        if (i < door_list.size())
            seats[i].door = &door_list[i];
    }

    // The wheels: a list of them, then the array of them in pairs, left and right
    model_frame->EnumFrames(CbEnumObj, (uint)&wheel_list, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "WH*");
    if (!(unknown_c70 & 2) && !wheel_list)
        return false;
    i = 0;
    S_wheel *wheel;
    for (wheel = wheel_list; wheel; wheel = wheel->next)
    {
        if (!isalpha(wheel->name[strlen(frame_name) + 3]))
            return false;
        I3D_frame *axle = wheel->frame->GetParent();
        strcpy(buf, frame_name);
        strcat(buf, ".DWHR");
        int len = strlen(buf);
        if (strncmp(axle->GetName(), buf, len))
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
    if (!(unknown_c70 & 2) && (i < 4 || (i % 2)))
        goto centre_failed;
    num_wheels = i;
    num_axles = i / 2;
    wheels = new S_wheel *[i];
    if (!(unknown_c70 & 2) && !wheels)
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
    {
    centre_failed:
        return false;
    }
    centre_coll_settings.type = DYNCOLL_UNKNOWN_40;
    centre_coll_settings.on = true;
    if (unknown_31c)
        unknown_31c(callback_context, *(I3D_frame **)((char *)frames.begin() + i), &centre_coll_settings, -1);
    I3D_bbox bbox = ((I3D_dummy *)centre)->bbox;
    unknown_364 = bbox.min * centre->GetLocalMatrix();
    unknown_370 = bbox.max * centre->GetLocalMatrix();
    unknown_364 = unknown_364 * body_frame->GetLocalMatrix();
    unknown_370 = unknown_370 * body_frame->GetLocalMatrix();
    centre->LinkTo(NULL, 0);
    ((I3D_model *)model_frame)->DeleteFrame(centre);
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
    unknown_c3c = S_vector(0.0f, 0.0f, 1.0f);
    unknown_c48 = S_vector(1.0f, 0.0f, 0.0f);
    up = S_vector(0.0f, 1.0f, 0.0f);
    unknown_c3c = unknown_c3c * rot_matrix;
    unknown_c48 = unknown_c48 * rot_matrix;
    up = up * rot_matrix;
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
        ((I3D_model *)model_frame)->DeleteFrame(smoke);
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
        wheels[w]->unknown_94 = 0;
        wheels[w]->unknown_4c.Zero();
        wheels[w]->unknown_58.Zero();
        wheels[w]->unknown_114 = 0;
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
    init.unknown_0[0] = 1400.0f;
    init.unknown_0[1] = 130.0f;
    init.unknown_0[2] = 80.0f;
    init.unknown_c = 4200.0f;
    init.unknown_10 = 4600.0f;
    init.unknown_14 = 550.0f;
    init.unknown_18 = 240.0f;
    init.unknown_1c = 80.0f;
    init.unknown_20 = 160.0f;
    init.unknown_24 = 2800.0f;
    init.unknown_28 = 3200.0f;
    init.unknown_2c = 100.0f;
    init.unknown_30 = 0.24f;
    init.unknown_34 = 340.0f;
    init.unknown_38 = 0.25f;
    init.unknown_3c = 0.6f;
    init.unknown_40 = 550.0f;
    init.unknown_44 = 550.0f;
    init.unknown_48 = 2800.0f;
    init.unknown_4c = 4.0f;
    init.unknown_50 = 14.0f;
    init.unknown_54[0] = 14.0f;
    init.unknown_54[1] = 9.8f;
    init.unknown_54[2] = 6.5f;
    init.unknown_54[3] = 4.5f;
    init.unknown_80[0] = 75.0f;
    init.unknown_80[1] = 75.8f;
    init.unknown_80[2] = 80.2f;
    init.unknown_ac[1] = 20.5f;
    init.unknown_ac[2] = 20.9f;
    init.unknown_ac[3] = 20.5f;
    init.unknown_d4 = 0.6f;
    init.unknown_d8 = 1.63f;
    init.unknown_dc = 1.2f;
    init.unknown_e0 = 1.4f;
    init.unknown_e4 = 1.2f;
    init.unknown_e8 = 1.4f;
    init.unknown_ec = 40.0f;
    init.unknown_f0 = 30.0f;
    init.unknown_f4 = 10.0f;
    init.unknown_f8 = 60.0f;
    init.unknown_fc = 100.0f;
    init.unknown_100 = 60.0f;
    init.unknown_104 = 100.0f;
    init.unknown_108 = 0.5f;
    init.unknown_10c = 0.2f;
    init.unknown_110 = 0.5f;
    init.unknown_118 = 50.0f;
    init.unknown_11c = 17.5f;
    init.unknown_5f0 = 20;
    init.unknown_5f4 = false;
    init.unknown_5f5 = false;
    init.unknown_5f6 = false;
    init.unknown_5f8 = 1.0f;
    init.unknown_5fc = true;
    init.unknown_600 = 0;
    init.unknown_604 = 35.0f;
    init.unknown_608 = 0.2f;
    init.unknown_60c = 1.4f;
    init.unknown_610 = 0.0f;
    init.unknown_614 = 3.0f;
    init.unknown_618 = -4.0f;
    init.unknown_61c = 2.0f;
    for (int axle = 0; axle < num_axles; axle++)
    {
        init.unknown_120[axle] = 50.0f;
        init.unknown_148[axle] = 0.2f;
        init.unknown_170[axle] = 800.0f;
        init.unknown_198[axle] = 2000.0f;
        init.unknown_1c0[axle] = 0;
        init.unknown_1e8[axle] = 12.0f;
        init.unknown_210[axle] = 9.0f;
        init.unknown_238[axle] = 0.9f;
        init.unknown_260[axle] = 40.0f;
        init.unknown_288[axle] = 0.8f;
        init.unknown_2b0[axle] = 1.5f;
        init.unknown_2d8[axle] = 0.8f;
        init.unknown_300[axle] = 1.5f;
        init.unknown_328[axle] = 0.02f;
        init.unknown_350[axle] = 12.0f;
        init.unknown_378[axle] = 9.0f;
        init.unknown_3a0[axle] = 0.9f;
        init.unknown_3c8[axle] = 30.0f;
        init.unknown_3f0[axle] = 0.45f;
        init.unknown_418[axle] = 1.1f;
        init.unknown_440[axle] = 0.45f;
        init.unknown_468[axle] = 1.1f;
        init.unknown_490[axle] = 0.1f;
        init.unknown_4b8[axle] = 100.0f;
        if (axle == 1)
            init.unknown_4e0[1] = true;
        else if (axle == 0)
            init.unknown_4ea[0] = true;
        if (axle == num_axles - 1)
            init.unknown_4f4[axle] = true;
        if (axle < 1)
        {
            init.unknown_500[axle] = 100.0f;
            init.unknown_528[axle] = 100.0f;
        }
        else
        {
            init.unknown_500[axle] = 80.0f;
            init.unknown_528[axle] = 80.0f;
        }
        init.unknown_550[axle] = 20.0f;
        init.unknown_578[axle] = 6.0f;
        init.unknown_5a0[axle] = 17.0f;
    }
    init.unknown_620 = true;
    init.unknown_624 = 20.0f;
    init.unknown_628 = 10.0f;
    init.unknown_62c = 2.0f;
    init.unknown_630 = 1.0f;
    init.unknown_634 = 0.02f;
    init.unknown_114 = 10.0f;
    init.unknown_5c8 = 2200.0f;
    init.unknown_5cc = 1300.0f;
    init.unknown_5d0 = 2200.0f;
    init.unknown_5d8 = 1.0f;
    init.unknown_5d4 = 6.0f;
    init.unknown_5dc = 30.0f;
    init.unknown_5e0 = 0.7f;
    init.unknown_5e4 = true;
    init.unknown_5e8 = 0.32f;
    init.unknown_5ec = 1.0f;
    init.unknown_638 = 140.0f;
    init.unknown_63c = 20.0f;
    init.unknown_640 = 100.0f;
    init.unknown_644 = 85.0f;
    init.unknown_648 = 0.5f;
    init.unknown_64c = 60.0f;
    init.unknown_650 = 30.0f;
    init.unknown_654 = 35.0f;
    init.unknown_658 = 0.0f;
    init.unknown_660 = 100.0f;
    init.unknown_664 = 20.0f;
    init.unknown_668 = 100.0f;
    init.unknown_66c = 75.0f;
    init.unknown_670 = 100.0f;
    init.unknown_674 = 30.0f;
    init.unknown_678 = 100.0f;
    init.unknown_67c = 50.0f;
    init.unknown_680 = 15.0f;
    init.unknown_684 = 60.0f;
    init.unknown_688 = 70.0f;
    init.unknown_68c = 10.0f;
    init.unknown_690 = 30.0f;
    init.unknown_694 = 30.0f;
    init.unknown_698 = 30.0f;
    init.unknown_69c = 30.0f;
    init.unknown_6a0 = 100.0f;
    init.unknown_6a4 = 10.0f;
    init.unknown_6a8 = 100.0f;
    init.unknown_6ac = 30.0f;
    init.unknown_6b0 = 10.0f;
    init.unknown_6b4 = 10.0f;
    init.unknown_6b8 = 30.0f;
    init.unknown_6bc = 30.0f;
    init.unknown_6c0 = 10.0f;
    init.unknown_6c4 = 100.0f;
    init.unknown_6c8 = 0.0f;
    init.unknown_6cc = 5.0f;
    init.unknown_6d0 = 5.0f;
    init.unknown_6d4 = 5.0f;
    init.unknown_6d8 = 80.0f;
    strcpy(init.unknown_6dc, "2ft19r.bmp");
    strcpy(init.unknown_6ec, "2ft19r+.bmp");
    init.unknown_6fc = 50.0f;
    init.unknown_700 = 10.0f;
    init.unknown_704 = 100.0f;
    init.unknown_708 = 80.0f;
    init.unknown_70c = 20.0f;
    init.unknown_710 = 5.0f;
    init.unknown_714 = 5.0f;
    init.unknown_718 = 5.0f;
    init.unknown_71c = 50.0f;
    init.unknown_720 = 10.0f;
    init.unknown_724 = 100.0f;
    init.unknown_728 = 20.0f;
    init.unknown_72c = 5.0f;
    init.unknown_730 = 5.0f;
    init.unknown_734 = 5.0f;
    init.unknown_738 = 50.0f;
    init.unknown_73c = 10.0f;
    init.unknown_740 = 100.0f;
    init.unknown_744 = 20.0f;
    init.unknown_748 = 5.0f;
    init.unknown_74c = 5.0f;
    init.unknown_750 = 5.0f;
    init.unknown_754 = 50.0f;
    init.unknown_758 = 10.0f;
    init.unknown_75c = 100.0f;
    init.unknown_760 = 20.0f;
    init.unknown_764 = 10.0f;
    init.unknown_768 = 5.0f;
    init.unknown_76c = 10.0f;
    init.unknown_770 = 50.0f;
    init.unknown_774 = 10.0f;
    init.unknown_778 = 100.0f;
    init.unknown_77c = 20.0f;
    init.unknown_780 = 10.0f;
    init.unknown_784 = 5.0f;
    init.unknown_788 = 5.0f;
    init.unknown_78c = 50.0f;
    init.unknown_790 = 10.0f;
    init.unknown_794 = 100.0f;
    init.unknown_798 = 20.0f;
    init.unknown_79c = 10.0f;
    init.unknown_7a0 = 5.0f;
    init.unknown_7a4 = 5.0f;
    init.unknown_7a8 = 5.0f;
    init.unknown_7ac = 10.0f;
    init.unknown_7b0 = 2.5f;
    init.unknown_7b4 = 0.0f;
    init.unknown_7b8 = 20.0f;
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
    while (i)
    {
        i--;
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
    while (i)
    {
        i--;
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
        l.type = LIGHTTYPE_REVERSE;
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
        inv.Inverse(S_matrix(mat));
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
        inv.Inverse(S_matrix(mat));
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
        inv.Inverse(S_matrix(mat));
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
        l.type = LIGHTTYPE_BACK;
        lamps.push_back(l);
    }
    frames.clear();
    int k;
    for (k = lamps.size(); k--;)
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
        if (deform_zones_orig[i].unknown_8)
            deform_zones_orig[i].unknown_8->Release();
    }
    i = deform_zones.size();
    while (i--)
    {
        if (deform_zones[i].unknown_8)
            deform_zones[i].unknown_8->Release();
    }
    I3D_frame *frm = model_frame;
    if (frm)
    {
        delete (C_actor **)frm->GetData();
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
// property, separated by commas: the projector, a light along unknown_c3c, the three textures and the frame go to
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
                    char buf1[0x20];
                    char buf2[0x20];
                    char buf3[0x20];
                    strncpy(buf1, name1, len1);
                    buf1[len1] = 0;
                    strncpy(buf2, name2, len2);
                    buf2[len2] = 0;
                    strncpy(buf3, name3, len3);
                    buf3[len3] = 0;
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
                        if (igraph->CreateITexture(buf1, "", 0, &tex1))
                            proj->Release();
                        else
                        {
                            if (igraph->CreateITexture(buf2, "", 0, &tex2))
                            {
                                proj->Release();
                                tex1->Release();
                                return NULL;
                            }
                            if (igraph->CreateITexture(buf3, "", 0, &tex3))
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
                                l->SetDir(unknown_c3c, 0.0f);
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
// (flags 2: the tracks off, 1: the frames unlinked and the lights too), and the sounds silenced
// FUNCTION: GAME 0x4c31e0
void C_Vehicle::Deactivate(uint flags)
{
    int i, j;
    if (flags & 2)
    {
        for (i = 0; i < num_wheels; i++)
        {
            for (j = wheels[i]->slaifs.size(); j--;)
            {
                wheels[i]->slaifs[j].unknown_10 = false;
                wheels[i]->slaifs[j].model_1->SetOn(false);
            }
        }
    }
    if (flags & 1)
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
    angular_velocity *= unknown_da8;
    velocity *= unknown_da8;
    for (j = lamps.size(); j--;)
    {
        if (lamps[j].projector && !(lamps[j].flags & 0x80000000))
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
    int i, j;
    model_frame->Update();
    model_matrix = inv_model_matrix = model_frame->GetMatrix();
    inv_model_matrix.Inverse(S_matrix(inv_model_matrix));
    unknown_d68 = model_matrix;
    unknown_da8 = inv_model_matrix;
    unknown_d68(3).Zero();
    unknown_da8(3).Zero();
    unknown_c48 = model_matrix(0);
    up = model_matrix(1);
    unknown_c3c = model_matrix(2);
    model_pos = model_frame->GetWorldPos();
    world_pos = center_of_mass * model_matrix;
    unknown_ac = model_frame->GetParent();
    scene->SetFrameSectorPos(model_frame, world_pos);
    angular_velocity *= unknown_d68;
    velocity *= unknown_d68;
    for (i = 0; i < num_wheels; i++)
    {
        S_wheel *w = wheels[i];
        const S_vector &p = w->frame->GetWorldPos();
        float f = -w->radius;
        w->world_pos = p;
        w->unknown_28 = w->world_pos + up * f;
        for (j = w->slaifs.size(); j--;)
        {
            w->slaifs[j].model_1->LinkTo(scene->GetPrimarySector(), 0);
            w->slaifs[j].model_2->LinkTo(scene->GetPrimarySector(), 0);
        }
        w->flags &= 0xeeffff67;
        w->unknown_124 = 0;
    }
    unknown_154 = false;
    clutch_value = 1.0f;
    unknown_5e4 = 1.0f;
    unknown_1dc = 0;
    unknown_394 = false;
    power_forward = 0.0f;
    power_reverse = 0.0f;
    horn = false;
    siren = false;
    unknown_464 = 0;
    for (j = lamps.size(); j--;)
    {
        if (lamps[j].projector && !(lamps[j].flags & 0x80000000))
        {
            lamps[j].projector->LinkTo(unknown_ac, 0);
            if (lamps[j].projector_light)
                lamps[j].projector_light->LinkTo(unknown_ac, 0);
        }
    }
    for (j = light_projectors.size(); j--;)
    {
        light_projectors[j].projector->LinkTo(unknown_ac, 0);
        if (light_projectors[j].light)
            light_projectors[j].light->LinkTo(unknown_ac, 0);
    }
    UpdateRotationWheels(1.0f);
    SetDynamicCollsOn(true, true);
    wake_request = true;
    brake_value = 0.0f;
    power_reverse = 0.0f;
    power_forward = 0.0f;
}

// Puts the vehicle back at its model's place, moving forward at speed (the engine on for a speed above 0): the
// wheels' frames at their rest, the matrices and axes, the controls and the wheels' state cleared, and with repair
// the damage and the deformations taken away
// FUNCTION: GAME 0x4c3860
void C_Vehicle::Reset(float speed, bool repair)
{
    int i, j;
    model_frame->Update();
    for (i = 0; i < num_wheels; i++)
    {
        S_wheel *w = wheels[i];
        if (w->flags & WHEELF_UNKNOWN_1)
        {
            S_quat q;
            q.Make(S_vector(0.0f, 1.0f, 0.0f), 0.0f);
            w->parent->SetRot(q);
        }
        w->parent->SetPos(w->pos);
        w->parent->Update();
    }
    model_matrix = inv_model_matrix = model_frame->GetMatrix();
    inv_model_matrix.Inverse(S_matrix(inv_model_matrix));
    unknown_d68 = model_matrix;
    unknown_da8 = inv_model_matrix;
    unknown_d68(3).Zero();
    unknown_da8(3).Zero();
    unknown_c48 = model_matrix(0);
    up = model_matrix(1);
    unknown_c3c = model_matrix(2);
    model_pos = model_frame->GetWorldPos();
    world_pos = center_of_mass * model_matrix;
    unknown_ac = model_frame->GetParent();
    scene->SetFrameSectorPos(model_frame, world_pos);
    unknown_394 = false;
    angular_velocity.Zero();
    velocity.Zero();
    velocity_dir = velocity;
    unknown_194 = 0.0f;
    vehicle_flags = VEHF_UNKNOWN_1;
    unknown_3b8 = 0.0f;
    wake_request = false;
    this->speed = 0.0f;
    rotations = 0.0f;
    unknown_54c = 0;
    if (speed != 0.0f)
    {
        velocity = unknown_c3c * speed;
        velocity_dir = velocity;
        velocity_dir.Normalize();
        this->speed = speed;
        SetEngineOn(true, true);
    }
    else
        SetEngineOn(false, true);
    unknown_4a0 = 0.0f;
    gear = 1;
    wanted_gear = 1;
    unknown_434 = 0.0f;
    unknown_3cc = 0.0f;
    unknown_5dc = 1.0f;
    steer = 0.0f;
    brake_value = 0.0f;
    unknown_5f0 = false;
    unknown_540 = 0.0f;
    unknown_544 = 0.0f;
    steer_target = 0.0f;
    horn = false;
    siren = false;
    unknown_494 = 0.0f;
    unknown_634 = 0.0f;
    for (i = num_wheels; i--;)
    {
        S_wheel *w = wheels[i];
        w->world_pos = w->frame->GetWorldPos();
        w->flags &= ~0xf8;
        if (repair)
        {
            unknown_14 = 30000;
            w->flags &= ~(WHEELF_DROPPED_OUT | WHEELF_PUNCTURED);
            w->frame->SetOn(true);
        }
        w->unknown_16c = 0;
        w->unknown_94 = 0;
        w->flags &= ~WHEELF_UNKNOWN_10000000;
        w->unknown_4c.Zero();
        w->unknown_58.Zero();
        w->unknown_114 = 0;
        w->material = 0;
        w->unknown_1b8.Zero();
        w->unknown_1c8 = 1000.0f;
        w->unknown_124 = 0;
        w->unknown_1cc = 0;
        w->unknown_90 = 0;
    }
    unknown_5e8 &= ~0x1f;
    clutch_value = 1.0f;
    unknown_5e4 = 1.0f;
    unknown_464 = 0;
    unknown_1dc = 0;
    velocity_angle = 0.0f;
    if (repair)
    {
        InitDamage();
        InitDeform(false);
    }
    unknown_154 = false;
    for (j = lamps.size(); j--;)
    {
        if (lamps[j].projector && !(lamps[j].flags & 0x80000000))
        {
            lamps[j].projector->LinkTo(unknown_ac, 0);
            if (lamps[j].projector_light)
                lamps[j].projector_light->LinkTo(unknown_ac, 0);
        }
    }
    for (j = light_projectors.size(); j--;)
    {
        light_projectors[j].projector->LinkTo(unknown_ac, 0);
        if (light_projectors[j].light)
            light_projectors[j].light->LinkTo(unknown_ac, 0);
    }
    UpdateRotationWheels(1.0f);
    SetDynamicCollsOn(true, true);
    unknown_1fa8 = false;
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
        unknown_99 = true;
    else
        unknown_99 = false;
    clutch_value = 1.0f;
    unknown_5e4 = 1.0f;
    lock_count = 0;
    unknown_bc = false;
    lights = 0;
    old_lights = lights;
    unknown_5e8 = 0x20;
    model_frame->Update();
    model_matrix = model_frame->GetMatrix();
    inv_model_matrix = model_matrix;
    inv_model_matrix.Inverse(S_matrix(inv_model_matrix));
    unknown_d68 = model_matrix;
    unknown_da8 = inv_model_matrix;
    unknown_d68(3).Zero();
    unknown_da8(3).Zero();
    unknown_c48 = model_matrix(0);
    up = model_matrix(1);
    unknown_c3c = model_matrix(2);
    model_pos = model_frame->GetWorldPos();
    world_pos = center_of_mass * model_matrix;
    scene->SetFrameSectorPos(model_frame, world_pos);
    float radius = 0.0f;
    unknown_350 = 0.0f;
    unknown_ac = (I3D_sector *)model_frame->GetParent();

    // The body's collision, a box with the sphere around it
    S_vector box[8];
    box[0] = unknown_364;
    box[1] = unknown_370;
    box[2].x = unknown_364.x;
    box[2].y = unknown_364.y;
    box[2].z = unknown_370.z;
    box[3].x = unknown_364.x;
    box[3].y = unknown_370.y;
    box[3].z = unknown_364.z;
    box[4].x = unknown_364.x;
    box[4].y = unknown_370.y;
    box[4].z = unknown_370.z;
    box[5].x = unknown_370.x;
    box[5].y = unknown_364.y;
    box[5].z = unknown_364.z;
    box[6].x = unknown_370.x;
    box[6].y = unknown_364.y;
    box[6].z = unknown_370.z;
    box[7].x = unknown_370.x;
    box[7].y = unknown_370.y;
    box[7].z = unknown_364.z;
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
    dyn_coll.bbox.min = S_vector(unknown_364.x + 0.1f, unknown_364.y + 0.1f, unknown_364.z + 0.1f);
    dyn_coll.bbox.max = S_vector(unknown_370.x - 0.1f, unknown_370.y - 0.1f, unknown_370.z - 0.1f);
    model_matrix = model_frame->GetMatrix();
    dyn_coll.matrix = &model_matrix;
    inv_model_matrix = model_matrix;
    inv_model_matrix.Inverse(S_matrix(inv_model_matrix));
    dyn_coll.inv_matrix = &inv_model_matrix;
    dyn_coll.owner = (C_actor *)callback_context;
    dyn_coll.frame = model_frame;
    dyn_coll.flags = DYNCOLLF_UNKNOWN_200 | DYNCOLLF_LOWER;

    // The same with the box's bottom lowered, the vehicle's second one
    unknown_364.y -= 0.5f;
    box[0] = unknown_364;
    box[1] = unknown_370;
    box[2].x = unknown_364.x;
    box[2].y = unknown_364.y;
    box[2].z = unknown_370.z;
    box[3].x = unknown_364.x;
    box[3].y = unknown_370.y;
    box[3].z = unknown_364.z;
    box[4].x = unknown_364.x;
    box[4].y = unknown_370.y;
    box[4].z = unknown_370.z;
    box[5].x = unknown_370.x;
    box[5].y = unknown_364.y;
    box[5].z = unknown_364.z;
    box[6].x = unknown_370.x;
    box[6].y = unknown_364.y;
    box[6].z = unknown_370.z;
    box[7].x = unknown_370.x;
    box[7].y = unknown_370.y;
    box[7].z = unknown_364.z;
    radius = 0.0f;
    for (i = 8; i--;)
    {
        const S_vector &v = box[i];
        if (v.Magnitude() > radius)
            radius = v.Magnitude();
    }
    radius += 0.1f;
    memset(&unknown_274, 0, sizeof(unknown_274));
    unknown_274.type = centre_coll_settings.type;
    ((I3D_bsphere &)unknown_274.bsphere).pos = model_frame->GetWorldPos();
    ((I3D_bsphere &)unknown_274.bsphere).radius = radius;
    unknown_274.bbox.min = unknown_364;
    unknown_274.bbox.max = unknown_370;
    unknown_274.matrix = &model_matrix;
    unknown_274.inv_matrix = &inv_model_matrix;
    unknown_274.owner = (C_actor *)callback_context;
    unknown_274.frame = model_frame;
    unknown_274.flags = DYNCOLLF_UNKNOWN_200 | DYNCOLLF_UPPER;
    unknown_364.y += 0.5f;

    // One more collision for each box the vehicle carries, and a pointer to each
    for (i = 0; i < special_coll_boxes.size() / 2; i++)
    {
        tDynamicCollObject coll;
        radius = 0.0f;
        box[0] = special_coll_boxes[i * 2];
        box[1] = special_coll_boxes[i * 2 + 1];
        box[2].x = special_coll_boxes[i * 2].x;
        box[2].y = special_coll_boxes[i * 2].y;
        box[2].z = special_coll_boxes[i * 2 + 1].z;
        box[3].x = special_coll_boxes[i * 2].x;
        box[3].y = special_coll_boxes[i * 2 + 1].y;
        box[3].z = special_coll_boxes[i * 2].z;
        box[4].x = special_coll_boxes[i * 2].x;
        box[4].y = special_coll_boxes[i * 2 + 1].y;
        box[4].z = special_coll_boxes[i * 2 + 1].z;
        box[5].x = special_coll_boxes[i * 2 + 1].x;
        box[5].y = special_coll_boxes[i * 2].y;
        box[5].z = special_coll_boxes[i * 2].z;
        box[6].x = special_coll_boxes[i * 2 + 1].x;
        box[6].y = special_coll_boxes[i * 2].y;
        box[6].z = special_coll_boxes[i * 2 + 1].z;
        box[7].x = special_coll_boxes[i * 2 + 1].x;
        box[7].y = special_coll_boxes[i * 2 + 1].y;
        box[7].z = special_coll_boxes[i * 2].z;
        for (j = 8; j--;)
        {
            const S_vector &v = box[j];
            if (v.Magnitude() > radius)
                radius = v.Magnitude();
        }
        radius += 0.1f;
        memset(&coll, 0, sizeof(coll));
        coll.type = special_coll_settings[i].type;
        ((I3D_bsphere &)coll.bsphere).pos = model_frame->GetWorldPos();
        ((I3D_bsphere &)coll.bsphere).radius = radius;
        coll.bbox.min = special_coll_boxes[i * 2];
        coll.bbox.max = special_coll_boxes[i * 2 + 1];
        coll.matrix = &model_matrix;
        coll.inv_matrix = &inv_model_matrix;
        coll.owner = (C_actor *)callback_context;
        coll.frame = model_frame;
        coll.flags = DYNCOLLF_UNKNOWN_200 | DYNCOLLF_LOWER;
        special_colls.push_back(coll);
    }
    for (i = 0; i < special_colls.size(); i++)
        special_coll_ptrs.push_back(&special_colls[i]);

    // The state it starts in
    has_driver = false;
    unknown_f8 = 0;
    force_sum.Zero();
    torque_sum.Zero();
    special_dynamic_colls = false;
    dynamic_colls_on = false;
    unknown_1fac = false;
    SetDynamicCollsOn(true, true);
    unknown_394 = false;
    for (i = 0; i < 10; i++)
        unknown_c78[i] = 0;
    angular_velocity.Zero();
    velocity.Zero();
    velocity_dir = velocity;
    unknown_194 = 0.0f;
    vehicle_flags = 1;
    unknown_3b8 = 0.0f;
    unknown_b4 = 0;
    unknown_464 = 0;
    unknown_1dc = 0;
    unknown_b0 = 1.0f;
    wake_request = false;
    odometer = 0.0f;
    speed = 0.0f;
    unknown_5a0 = 0.0f;
    unknown_5a4 = 0;
    unknown_5a8 = 0;
    rotations = 0.0f;
    unknown_54c = 0;
    velocity.Zero();
    angular_velocity.Zero();
    engine_on = false;
    unknown_638 = false;
    unknown_4a0 = 0.0f;
    unknown_434 = 0.0f;
    unknown_3cc = 0.0f;
    unknown_5dc = 1.0f;
    gear = 1;
    wanted_gear = 1;
    speed_limit = 1000.0f;
    brake_value = 0.0f;
    unknown_5f0 = false;
    unknown_540 = 0.0f;
    unknown_544 = 0.0f;
    steer_target = 0.0f;
    horn = false;
    siren = false;
    unknown_494 = 0.0f;
    power_forward = 0.0f;
    power_reverse = 0.0f;
    analog_steer = false;
    analog_power = false;
    analog_brake = false;
    analog_clutch = false;
    tank_fuel = 0.0f;
    unknown_634 = 0.0f;
    steer = 0.0f;
    unknown_14 = 30000;
    unknown_1a8 = 0;
    unknown_3bc = 0.0f;
    unknown_3c0 = 0;
    time_step = 0.0f;
    unknown_5b4 = 0.0f;
    unknown_4c.Zero();
    unknown_58.Zero();
    // The axles' centers, the middle of the front pair of wheels and of the rear one
    if (num_wheels > 1)
    {
        unknown_4c = wheels[0]->pos + (wheels[1]->pos - wheels[0]->pos) * 0.5f;
        unknown_58 = wheels[num_wheels - 2]->pos + (wheels[num_wheels - 1]->pos - wheels[num_wheels - 2]->pos) * 0.5f;
    }

    // The wheels' state at the start
    for (i = num_wheels; i--;)
    {
        S_wheel *w = wheels[i];
        w->world_pos = w->frame->GetWorldPos();
        w->unknown_16c = 0;
        w->flags &= ~WHEELF_UNKNOWN_10;
        w->flags &= ~WHEELF_UNKNOWN_80;
        w->flags &= ~WHEELF_COLLISION;
        w->flags &= ~WHEELF_UNKNOWN_40;
        w->flags &= ~WHEELF_UNKNOWN_20;
        w->flags &= ~WHEELF_PUNCTURED;
        w->flags &= ~WHEELF_DROPPED_OUT;
        w->flags &= ~WHEELF_UNKNOWN_10000000;
        w->flags &= ~WHEELF_UNKNOWN_1000000;
        w->unknown_94 = 0.0f;
        w->unknown_4c.Zero();
        w->unknown_58.Zero();
        w->unknown_114 = 0.0f;
        w->material = 0;
        w->unknown_1b8.Zero();
        w->unknown_1c8 = 1000.0f;
        w->unknown_124 = 0;
        w->frame->SetOn(true);
        w->unknown_1cc = 0.0f;
        w->surface = 0;
        w->unknown_90 = 0.0f;
        w->unknown_c8 = 0.0f;
        w->unknown_64.Zero();
        w->unknown_70.Zero();
        w->unknown_cc = 0.7f;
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
    if (!(unknown_c70 & 1))
    {
        for (i = num_wheels; i--;)
        {
            const char *prop = wheels[i]->parent->GetProperty();
            uint len = strlen(prop);
            if (len > 2)
            {
                uint n;
                for (n = 0; prop[n] != '[' && n < len; n++)
                    ;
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
                        slaif.unknown_12 = false;
                        slaif.unknown_10 = false;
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
    unknown_154 = false;
    velocity_angle = 0.0f;
    InitSounds(&init);
    AddSoundsToSectors();
    InitDeformGlassTexture(init.unknown_6dc, init.unknown_6ec);
    InitDamage();
    InitDeform(true);
    ClearBodyCollAddTrack(&body_colls);
    unknown_48 = true;
    unknown_1fa8 = false;
    special_dynamic_colls = false;
    AddProjectorLightsToSectors();
    unknown_40 = 0.0f;
    unknown_44 = 1.0f;
    unknown_3c = false;
    unknown_30.Zero();
    unknown_5cc = -1.0f;
    unknown_2c = 1.0f;
    unknown_28 = false;
    unknown_140 = 0;
    unknown_148 = 0.0f;
    unknown_144 = 0.0f;
    unknown_150 = 0;
    unknown_200 = 0;
    auto_gearing = true;
    unknown_554 = 0.0f;
    steer_max = 0.0f;
    unknown_1fa9 = false;
    strip_u_l = 0.0f;
    strip_u_r = 0.0f;
    start_timer = 0.0f;
    UpdateAxis();
    unknown_4 = 0;
    unknown_8 = model_pos;
}

// Ends the vehicle's life in a mission: the dynamic collisions off, the sounds released, the wheels' frames back at
// their rest and their tracks released, the deformations and the lights cleared, the sounds and projector lights taken
// from the sectors
// FUNCTION: GAME 0x4c55a0
void C_Vehicle::GameDone()
{
    int i, j;
    SetDynamicCollsOn(false, false);
    special_colls.clear();
    special_coll_ptrs.clear();
    ReleaseSounds();
    for (S_wheel *w = wheel_list; w; w = w->next)
    {
        if (w->flags & WHEELF_UNKNOWN_1)
        {
            S_quat q;
            q.Make(S_vector(0.0f, 1.0f, 0.0f), 0.0f);
            w->parent->SetRot(q);
            w->parent->Update();
        }
        w->frame->SetOn(true);
    }
    for (i = 0; i < num_wheels; i++)
    {
        SlaifEnd(i);
        wheels[i]->parent->SetPos(wheels[i]->pos);
        wheels[i]->parent->Update();
        for (j = wheels[i]->slaifs.size(); j--;)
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

// The surfaces from the last tyre, through a local: the global's element read again for the delete is read from memory
// twice. PS2 has the test too (C_car::LoadTyres reads its local vector's element twice).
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

// FUNCTION: GAME 0x4c60a0
bool C_Vehicle::InitCar(S_CARINIT *init, uint flags)
{
    uchar force = flags & 1;
    int i, j, k;

    unknown_2c4 = S_vector(init->unknown_610, init->unknown_614, init->unknown_618);
    unknown_2d0 = init->unknown_61c;
    unknown_98 = init->unknown_5fc;
    unknown_13c = init->unknown_5e4;
    if (init->unknown_5e8 < 0)
    {
        if (!force)
            return false;
        init->unknown_5e8 = unknown_38c;
    }
    else
        unknown_38c = init->unknown_5e8;
    if (init->unknown_5ec < 1.0f)
    {
        if (!force)
            return false;
        init->unknown_5ec = unknown_390;
    }
    else
        unknown_390 = init->unknown_5ec;
    unknown_224 = init->unknown_5f0;
    unknown_228 = init->unknown_5f4;
    unknown_229 = init->unknown_5f5;
    if (init->unknown_5f6)
        control_mode = 2;
    else
        control_mode = 0;
    unknown_18 = init->unknown_5f8;
    if (init->unknown_600 < 0)
    {
        if (!force)
            return false;
        init->unknown_600 = unknown_460;
    }
    else
        unknown_460 = init->unknown_600;
    if (init->unknown_604 < 0)
    {
        if (!force)
            return false;
        init->unknown_604 = max_speed * 3.6f;
    }
    else
        max_speed = init->unknown_604 * 0.2777778f;
    if (init->unknown_608 < 0)
    {
        if (!force)
            return false;
        init->unknown_608 = unknown_46c;
    }
    else
        unknown_46c = init->unknown_608;
    if (init->unknown_60c < init->unknown_608)
    {
        if (!force)
            return false;
        init->unknown_60c = unknown_470;
    }
    else
        unknown_470 = init->unknown_60c;
    if (init->unknown_5c8 <= 0)
    {
        if (!force)
            return false;
        init->unknown_5c8 = 1.0f / empty_inv_inertia.y;
    }
    else
        empty_inv_inertia.y = 1.0f / init->unknown_5c8;
    if (init->unknown_5cc <= 0)
    {
        if (!force)
            return false;
        init->unknown_5cc = 1.0f / empty_inv_inertia.z;
    }
    else
        empty_inv_inertia.z = 1.0f / init->unknown_5cc;
    if (init->unknown_5d0 <= 0)
    {
        if (!force)
            return false;
        init->unknown_5d0 = 1.0f / empty_inv_inertia.x;
    }
    else
        empty_inv_inertia.x = 1.0f / init->unknown_5d0;
    inv_inertia = empty_inv_inertia;
    if (!(init->unknown_110 < 0 || init->unknown_110 > 1.001f))
        unknown_604 = init->unknown_110;
    else
    {
        if (!force)
            return false;
        init->unknown_110 = unknown_604;
    }
    if (unknown_604 > 1.0f)
        unknown_604 = 1.0f;
    if (!(init->unknown_10c < 0 || init->unknown_10c > 1.001f))
        unknown_600 = init->unknown_10c;
    else
    {
        if (!force)
            return false;
        init->unknown_10c = unknown_600;
    }
    if (unknown_600 > 1.0f)
        unknown_600 = 1.0f;
    if (!(init->unknown_108 < 0 || init->unknown_108 > 1.001f))
        unknown_5fc = init->unknown_108;
    else
    {
        if (!force)
            return false;
        init->unknown_108 = unknown_5fc;
    }
    if (unknown_5fc > 1.0f)
        unknown_5fc = 1.0f;
    empty_center_of_mass.x = (unknown_370.x - unknown_364.x) * unknown_5fc + unknown_364.x;
    empty_center_of_mass.y = (unknown_370.y - unknown_364.y) * unknown_600 + unknown_364.y;
    empty_center_of_mass.z = (unknown_370.z - unknown_364.z) * unknown_604 + unknown_364.z;
    center_of_mass = empty_center_of_mass;
    if (init->unknown_114 <= 0)
    {
        if (!force)
            return false;
        init->unknown_114 = gravity;
    }
    else
        gravity = init->unknown_114;
    if (init->unknown_0[0] <= 0)
    {
        if (!force)
            return false;
        init->unknown_0[0] = empty_mass;
    }
    else
        empty_mass = init->unknown_0[0];
    mass = empty_mass;
    weight_force = S_vector(0.0f, -mass * gravity, 0.0f);
    if (init->unknown_5d8 <= 0)
    {
        if (!force)
            return false;
        init->unknown_5d8 = unknown_3c8;
    }
    else
        unknown_3c8 = init->unknown_5d8;
    if (init->unknown_5d4 < 0)
    {
        if (!force)
            return false;
        init->unknown_5d4 = unknown_3c4 * 0.001f;
    }
    else
        unknown_3c4 = init->unknown_5d4 * 1000.0f;
    if (init->unknown_5e0 <= 0)
    {
        if (!force)
            return false;
        init->unknown_5e0 = unknown_3b4;
    }
    else
        unknown_3b4 = init->unknown_5e0;
    if (init->unknown_5dc < 0)
    {
        if (!force)
            return false;
        init->unknown_5dc = unknown_3b0 * 0.001f;
    }
    else
        unknown_3b0 = init->unknown_5dc * 1000.0f;
    unknown_5b0 = 0.0001f;
    unknown_5ac = 0.01f;
    for (i = 0; i < num_axles; i++)
    {
        for (j = 2 * i; j < 2 * i + 2; j++)
        {
            if (init->unknown_120[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_120[i] = wheels[j]->unknown_88 * 0.001f;
            }
            else
                wheels[j]->unknown_88 = init->unknown_120[i] * 1000.0f;
            if (init->unknown_148[i] <= 0.009f)
            {
                if (!force)
                    return false;
                init->unknown_148[i] = wheels[j]->unknown_8c;
            }
            else
                wheels[j]->unknown_8c = init->unknown_148[i];
            if (init->unknown_170[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_170[i] = wheels[j]->unknown_98;
            }
            else
                wheels[j]->unknown_98 = init->unknown_170[i];
            if (init->unknown_198[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_198[i] = wheels[j]->unknown_9c;
            }
            else
                wheels[j]->unknown_9c = init->unknown_198[i];

            if (init->unknown_1c0[i] < 0)
            {
                if (!force)
                    return false;
                init->unknown_1c0[i] = 0;
            }
            else
                wheels[j]->unknown_a8 = init->unknown_1c0[i];
            for (k = C_Vehicle::v_tyre.size(); k--;)
                if (wheels[j]->unknown_a8 == C_Vehicle::v_tyre[k].id)
                    break;
            wheels[j]->tyre = k;
            if (k < 0)
                wheels[j]->unknown_a8 = -1;
            wheels[j]->material = 0;

            if (init->unknown_1e8[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_1e8[i] = wheels[j]->unknown_b8 * 0.001f;
            }
            else
                wheels[j]->unknown_b8 = init->unknown_1e8[i] * 1000.0f;
            if (init->unknown_210[i] < 1.0f)
            {
                if (!force)
                    return false;
                init->unknown_210[i] = wheels[j]->unknown_bc * 57.295776f;
            }
            else
                wheels[j]->unknown_bc = init->unknown_210[i] * 0.017453292f;
            if (init->unknown_238[i] < 0)
            {
                if (!force)
                    return false;
                init->unknown_238[i] = wheels[j]->unknown_c0;
            }
            else
                wheels[j]->unknown_c0 = init->unknown_238[i];
            if (init->unknown_260[i] < 0)
            {
                if (!force)
                    return false;
                init->unknown_260[i] = wheels[j]->unknown_c4 * 3.6f;
            }
            else
                wheels[j]->unknown_c4 = init->unknown_260[i] * 0.2777778f;
            if (init->unknown_2b0[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_2b0[i] = wheels[j]->unknown_d4;
            }
            else
                wheels[j]->unknown_d4 = init->unknown_2b0[i];
            if (init->unknown_288[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_288[i] = wheels[j]->unknown_d4 - wheels[j]->unknown_d0;
            }
            else
                wheels[j]->unknown_d0 = wheels[j]->unknown_d4 - init->unknown_288[i];
            if (init->unknown_300[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_300[i] = wheels[j]->unknown_dc;
            }
            else
                wheels[j]->unknown_dc = init->unknown_300[i];
            if (init->unknown_2d8[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_2d8[i] = wheels[j]->unknown_dc - wheels[j]->unknown_d8;
            }
            else
                wheels[j]->unknown_d8 = wheels[j]->unknown_dc - init->unknown_2d8[i];
            if (init->unknown_328[i] < 0)
            {
                if (!force)
                    return false;
                init->unknown_328[i] = wheels[j]->unknown_e0;
            }
            else
                wheels[j]->unknown_e0 = init->unknown_328[i];
            if (init->unknown_350[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_350[i] = wheels[j]->unknown_e4 * 0.001f;
            }
            else
                wheels[j]->unknown_e4 = init->unknown_350[i] * 1000.0f;
            if (init->unknown_378[i] < 1.0f)
            {
                if (!force)
                    return false;
                init->unknown_378[i] = wheels[j]->unknown_e8 * 57.295776f;
            }
            else
                wheels[j]->unknown_e8 = init->unknown_378[i] * 0.017453292f;
            if (init->unknown_3a0[i] < 0)
            {
                if (!force)
                    return false;
                init->unknown_3a0[i] = wheels[j]->unknown_ec;
            }
            else
                wheels[j]->unknown_ec = init->unknown_3a0[i];
            if (init->unknown_3c8[i] < 0)
            {
                if (!force)
                    return false;
                init->unknown_3c8[i] = wheels[j]->unknown_f0 * 3.6f;
            }
            else
                wheels[j]->unknown_f0 = init->unknown_3c8[i] * 0.2777778f;
            if (init->unknown_418[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_418[i] = wheels[j]->unknown_f8;
            }
            else
                wheels[j]->unknown_f8 = init->unknown_418[i];
            if (init->unknown_3f0[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_3f0[i] = wheels[j]->unknown_f8 - wheels[j]->unknown_f4;
            }
            else
                wheels[j]->unknown_f4 = wheels[j]->unknown_f8 - init->unknown_3f0[i];
            if (init->unknown_468[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_468[i] = wheels[j]->unknown_100;
            }
            else
                wheels[j]->unknown_100 = init->unknown_468[i];
            if (init->unknown_440[i] <= 0)
            {
                if (!force)
                    return false;
                init->unknown_440[i] = wheels[j]->unknown_100 - wheels[j]->unknown_fc;
            }
            else
                wheels[j]->unknown_fc = wheels[j]->unknown_100 - init->unknown_440[i];
            if (init->unknown_490[i] < 0)
            {
                if (!force)
                    return false;
                init->unknown_490[i] = wheels[j]->unknown_104;
            }
            else
                wheels[j]->unknown_104 = init->unknown_490[i];
            if (!(init->unknown_4b8[i] < 0 || init->unknown_4b8[i] > 100.0f))
                wheels[j]->unknown_11c = init->unknown_4b8[i] * 0.01f;
            else
            {
                if (!force)
                    return false;
                init->unknown_4b8[i] = wheels[j]->unknown_11c * 100.0f;
            }
            if (init->unknown_4e0[i])
                wheels[j]->flags |= WHEELF_DRIVE;
            else
                wheels[j]->flags &= ~WHEELF_DRIVE;
            if (init->unknown_4ea[i])
                wheels[j]->flags |= WHEELF_UNKNOWN_1;
            else
                wheels[j]->flags &= ~WHEELF_UNKNOWN_1;
            if (init->unknown_4f4[i])
                wheels[j]->flags |= WHEELF_UNKNOWN_4;
            else
                wheels[j]->flags &= ~WHEELF_UNKNOWN_4;
            wheels[j]->flags &= ~WHEELF_UNKNOWN_200;
            for (k = strips_l.size(); k--;)
                if ((strips_l[k].kind & 1) && strips_l[k].number == j)
                {
                    wheels[j]->flags |= WHEELF_UNKNOWN_200;
                    break;
                }
            if (k < 0)
                for (k = strips_r.size(); k--;)
                    if ((strips_r[k].kind & 1) && strips_r[k].number == j)
                    {
                        wheels[j]->flags |= WHEELF_UNKNOWN_200;
                        break;
                    }
            if (j % 2)
                if (init->unknown_528[i] < 0)
                {
                    if (!force)
                        return false;
                    init->unknown_528[i] = this->init.unknown_528[i];
                }
                else
                    wheels[j]->unknown_118 = init->unknown_528[i] * unknown_3c4 * 0.01f;
            else
                if (init->unknown_500[i] < 0)
                {
                    if (!force)
                        return false;
                    init->unknown_500[i] = this->init.unknown_500[i];
                }
                else
                    wheels[j]->unknown_118 = init->unknown_500[i] * unknown_3c4 * 0.01f;
            if (!(init->unknown_550[i] < 1.0f || init->unknown_550[i] > 90.0f))
                wheels[j]->unknown_170 = init->unknown_550[i] * 0.017453292f;
            else
            {
                if (!force)
                    return false;
                init->unknown_550[i] = wheels[j]->unknown_170 * 57.295776f;
            }
            if (init->unknown_578[i] > init->unknown_5a0[i])
                return false;
            if (!(init->unknown_578[i] < 1.0f || init->unknown_578[i] > 90.0f))
                wheels[j]->unknown_174 = init->unknown_578[i] * 0.017453292f;
            else
            {
                if (!force)
                    return false;
                init->unknown_578[i] = wheels[j]->unknown_174 * 57.295776f;
            }
            if (!(init->unknown_5a0[i] < 1.0f || init->unknown_5a0[i] > 90.0f))
                wheels[j]->unknown_178 = init->unknown_5a0[i] * 0.017453292f;
            else
            {
                if (!force)
                    return false;
                init->unknown_5a0[i] = wheels[j]->unknown_178 * 57.295776f;
            }
            if (wheels[j]->flags & WHEELF_DRIVE)
            {
                float circumference = wheels[j]->radius * 6.283185f;
                if (circumference > unknown_5ac)
                {
                    unknown_5ac = circumference;
                    unknown_5b0 = wheels[j]->radius;
                }
            }
            wheels[j]->unknown_1a8 = init->unknown_624;
            wheels[j]->unknown_1a4 = init->unknown_628;
            wheels[j]->unknown_1b0 = init->unknown_62c;
            wheels[j]->unknown_1ac = init->unknown_630;
            wheels[j]->unknown_1b4 = init->unknown_634;
        }
    }
    unknown_13d = init->unknown_620;
    forward_force_max = 0;
    for (i = 0; i < num_wheels; i++)
        forward_force_max += wheels[i]->unknown_118;
    unknown_42c = 0;
    for (i = 0; i < num_wheels; i++)
        if (wheels[i]->flags & WHEELF_DRIVE)
            unknown_42c += 1.0f;
    if (!(unknown_c70 & 2) && unknown_42c == 0)
        return false;
    // the angles: the init's are in degrees, the members' in radians
    if (init->unknown_ec <= 0.0f || init->unknown_ec > 50.0f)
    {
        if (!force)
            return false;
        init->unknown_ec = unknown_608 * 57.295776f;
    }
    else
        unknown_608 = init->unknown_ec * 0.017453292f;
    if (init->unknown_f0 <= 0.0f || init->unknown_f0 > 50.0f)
    {
        if (!force)
            return false;
        init->unknown_f0 = unknown_60c * 57.295776f;
    }
    else
        unknown_60c = init->unknown_f0 * 0.017453292f;
    if (init->unknown_f4 < 0.0f || init->unknown_f4 > 50.0f || init->unknown_f4 > init->unknown_ec)
    {
        if (!force)
            return false;
        init->unknown_f4 = unknown_62c * 57.295776f;
    }
    else
        unknown_62c = init->unknown_f4 * 0.017453292f;
    if (init->unknown_f8 <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_f8 = unknown_614 * 57.295776f;
    }
    else
        unknown_614 = init->unknown_f8 * 0.017453292f;
    if (init->unknown_fc <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_fc = unknown_618 * 57.295776f;
    }
    else
        unknown_618 = init->unknown_fc * 0.017453292f;
    if (init->unknown_100 <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_100 = unknown_61c * 57.295776f;
    }
    else
        unknown_61c = init->unknown_100 * 0.017453292f;
    if (init->unknown_104 <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_104 = unknown_620 * 57.295776f;
    }
    else
        unknown_620 = init->unknown_104 * 0.017453292f;
    if (init->unknown_d4 < 0.029f || init->unknown_d4 > 1.331f)
    {
        if (!force)
            return false;
        init->unknown_d4 = unknown_538;
    }
    else
        unknown_538 = init->unknown_d4;
    if (init->unknown_d8 < 0.0f)
    {
        if (!force)
            return false;
        init->unknown_d8 = unknown_53c;
    }
    else
        unknown_53c = init->unknown_d8;
    if (init->unknown_dc < 0.029f || init->unknown_dc > 1.331f)
    {
        if (!force)
            return false;
        init->unknown_dc = unknown_3d0;
    }
    else
        unknown_3d0 = init->unknown_dc;
    if (init->unknown_e0 < 0.0f)
    {
        if (!force)
            return false;
        init->unknown_e0 = unknown_3d4;
    }
    else
        unknown_3d4 = init->unknown_e0;
    if (init->unknown_e4 < 0.029f || init->unknown_e4 > 1.331f)
    {
        if (!force)
            return false;
        init->unknown_e4 = unknown_3d8;
    }
    else
        unknown_3d8 = init->unknown_e4;
    if (init->unknown_e8 < 0.0f)
    {
        if (!force)
            return false;
        init->unknown_e8 = unknown_3dc;
    }
    else
        unknown_3dc = init->unknown_e8;
    unknown_3e0.x = empty_center_of_mass.x;
    unknown_3e0.y = empty_center_of_mass.y;
    unknown_3e0.z = unknown_370.z;
    unknown_3ec.x = empty_center_of_mass.x;
    unknown_3ec.y = empty_center_of_mass.y;
    unknown_3ec.z = unknown_364.z;
    // the engine's revolutions: the init's are a minute's, the members' a second's
    if (init->unknown_c < 0.0f)
    {
        if (!force)
            return false;
        init->unknown_c = unknown_564 * 60.0f;
    }
    else
        unknown_564 = init->unknown_c * (1.0f / 60.0f);
    if (init->unknown_10 <= init->unknown_c)
    {
        if (!force)
            return false;
        init->unknown_10 = max_rotations * 60.0f;
    }
    else
        max_rotations = init->unknown_10 * (1.0f / 60.0f);
    if (init->unknown_14 <= 0.0f || init->unknown_14 > init->unknown_c)
    {
        if (!force)
            return false;
        init->unknown_14 = min_rotations * 60.0f;
    }
    else
        min_rotations = init->unknown_14 * (1.0f / 60.0f);
    unknown_558 = min_rotations * 0.5f;
    if (init->unknown_34 < 0.0f)
    {
        if (!force)
            return false;
    }
    else
        unknown_5d0 = init->unknown_34;
    if (init->unknown_38 < 0.0f)
    {
        if (!force)
            return false;
        init->unknown_38 = 1.0f / unknown_5d8;
    }
    else
        unknown_5d8 = 1.0f / init->unknown_38;
    if (init->unknown_3c < 0.0f)
    {
        if (!force)
            return false;
        init->unknown_3c = 1.0f / unknown_5d4;
    }
    else
        unknown_5d4 = 1.0f / init->unknown_3c;
    if (init->unknown_40 < 0.0f || init->unknown_40 > init->unknown_48)
    {
        if (!force)
            return false;
        init->unknown_40 = unknown_5c0 * 60.0f;
    }
    else
        unknown_5c0 = init->unknown_40 * (1.0f / 60.0f);
    if (init->unknown_44 > init->unknown_48)
    {
        if (!force)
            return false;
        init->unknown_44 = unknown_5c4 * 60.0f;
    }
    else
        unknown_5c4 = init->unknown_44 * (1.0f / 60.0f);
    if (init->unknown_48 > init->unknown_c)
    {
        if (!force)
            return false;
        init->unknown_48 = unknown_5c8 * 60.0f;
    }
    else
        unknown_5c8 = init->unknown_48 * (1.0f / 60.0f);
    // the gears: their number, the reverse's ratio, then the others'
    if (init->unknown_4c < 1.0f || init->unknown_4c > 10.0f)
    {
        if (!force)
            return false;
        init->unknown_4c = (float)num_gears;
    }
    else
        num_gears = (int)init->unknown_4c;
    for (i = 2; i < 12; i++)
    {
        if (init->unknown_54[i - 2] < 0.0f)
        {
            if (!force)
                return false;
            init->unknown_54[i - 2] = gear_ratios[i - 1];
        }
        else
            gear_ratios[i - 1] = init->unknown_54[i - 2];
    }
    if (init->unknown_50 < 0.0f)
    {
        if (!force)
            return false;
        init->unknown_50 = reverse_gear_ratio;
    }
    else
        reverse_gear_ratio = init->unknown_50;
    gear_ratios[0] = gear_ratios[1];
    unknown_388 = unknown_5ac / gear_ratios[num_gears] * max_rotations;
    // the torque curve's points, in percents between the idle's and the highest revolutions
    for (i = 2; i < 12; i++)
    {
        if (init->unknown_80[i - 2] < 0.0f || init->unknown_80[i - 2] > 100.0001f)
        {
            if (!force)
                return false;
            init->unknown_80[i - 2] = this->init.unknown_80[i - 2];
        }
        else
            unknown_4d8[i - 2] = (max_rotations - min_rotations) * (init->unknown_80[i - 2] * 0.01f) + min_rotations;
        if (unknown_4d8[i - 2] > max_rotations)
            unknown_4d8[i - 2] = max_rotations;
        if (init->unknown_ac[i - 2] < 0.0f || init->unknown_ac[i - 2] > 100.0001f)
        {
            if (!force)
                return false;
            init->unknown_ac[i - 2] = this->init.unknown_ac[i - 2];
        }
        else
            unknown_508[i - 2] = (max_rotations - min_rotations) * (init->unknown_ac[i - 2] * 0.01f) + min_rotations;
        if (unknown_508[i - 2] < min_rotations)
            unknown_508[i - 2] = min_rotations;
    }
    unknown_508[0] = 0.0f;
    if (init->unknown_0[1] <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_0[1] = unknown_530 * 0.001f;
    }
    else
        unknown_530 = init->unknown_0[1] * 1000.0f;
    if (init->unknown_0[2] <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_0[2] = unknown_3ac * 100.0f;
    }
    else
        unknown_3ac = init->unknown_0[2] * 0.01f;
    unknown_530 = unknown_3ac * unknown_530;
    unknown_48c = init->unknown_c * (1.0f / 60.0f);
    unknown_47c = unknown_530 / (unknown_48c * 6.283185f);
    if (init->unknown_24 <= init->unknown_14 || init->unknown_24 > init->unknown_28)
    {
        if (!force)
            return false;
        init->unknown_24 = unknown_484 * 60.0;
    }
    else
        unknown_484 = init->unknown_24 * (1.0f / 60.0f);
    if (init->unknown_28 < init->unknown_24 || init->unknown_28 >= init->unknown_c)
    {
        if (!force)
            return false;
        init->unknown_28 = unknown_488 * 60.0;
    }
    else
        unknown_488 = init->unknown_28 * (1.0f / 60.0f);
    if (init->unknown_18 <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_18 = unknown_478;
    }
    else
        unknown_478 = init->unknown_18;
    if (init->unknown_1c <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_1c = unknown_474;
    }
    else
        unknown_474 = init->unknown_1c;
    if (init->unknown_20 <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_20 = unknown_480;
    }
    else
        unknown_480 = init->unknown_20;
    if (init->unknown_2c <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_2c = unknown_5bc;
    }
    else
        unknown_5bc = init->unknown_2c;
    unknown_24 = min_rotations / max_rotations * unknown_5bc / (min_rotations / max_rotations * unknown_5bc + unknown_474);
    if (init->unknown_30 <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_30 = unknown_41c;
    }
    else
        unknown_41c = init->unknown_30;
    // the tank's size
    if (init->unknown_118 < 1.0f)
    {
        if (!force)
            return false;
        init->unknown_118 = tank_size;
    }
    else
        tank_size = init->unknown_118;
    if (init->unknown_11c <= 0.0f)
    {
        if (!force)
            return false;
        init->unknown_11c = this->init.unknown_11c;
    }
    else
    {
        unknown_498 = (init->unknown_10 * (1.0f / 60.0f)) * 0.41666667f;
        unknown_498 /= gear_ratios[num_gears];
        unknown_498 = 100000.0f / (unknown_498 * unknown_5ac);
        unknown_498 = init->unknown_11c / unknown_498 * 1.7f;
    }
    // the speed limits, in km/h in the init and m/s in the members
    if (init->unknown_7a8 > init->unknown_7ac)
    {
        if (!force)
            return false;
        init->unknown_7a8 = this->init.unknown_7a8 * 3.6f;
        init->unknown_7ac = this->init.unknown_7ac * 3.6f;
    }
    unknown_188 = init->unknown_7a8 * (1.0f / 3.6f);
    unknown_18c = init->unknown_7ac * (1.0f / 3.6f);
    unknown_190 = init->unknown_7b0;
    unknown_63c = init->unknown_7b4 * unknown_5bc * -0.01f;
    unknown_640 = init->unknown_7b8 * unknown_478 * 0.01f;
    unknown_644 = init->unknown_7bc;
    unknown_648 = init->unknown_7c0;
    i = 4;
    while (i--)
    {
        unknown_918[i] = mass * (init->unknown_c50[i] * (1.0f / 3.6f));
        unknown_928[i] = init->unknown_c60[i];
        unknown_c0c[i] = mass * (init->unknown_1110[i] * (1.0f / 3.6f));
        unknown_c1c[i] = init->unknown_1120[i];
    }
    if (strlen(init->unknown_8e4))
    {
        if (init->unknown_c34 < 0.0f || init->unknown_c34 > 100.001f)
        {
            if (!force)
                return false;
            init->unknown_c34 = this->init.unknown_c34;
        }
        else
            unknown_8dc = (max_rotations - min_rotations) * (init->unknown_c34 * 0.01f) + min_rotations;
        if (unknown_8dc > max_rotations)
            unknown_8dc = max_rotations;
        unknown_8e0 = init->unknown_14 * (1.0f / 60.0f);
        if (init->unknown_c38 < 0.0f || init->unknown_c38 > 1.001f)
        {
            if (!force)
                return false;
            init->unknown_c38 = unknown_8e4;
        }
        else
            unknown_8e4 = init->unknown_c38;
        if (unknown_8e4 > 1.0f)
            unknown_8e4 = 1.0f;
    }
    if (strlen(init->unknown_d94))
    {
        if (init->unknown_10f4 < 0.0f || init->unknown_10f4 > 100.001f)
        {
            if (!force)
                return false;
            init->unknown_10f4 = this->init.unknown_10f4;
        }
        else
            unknown_bd0 = (max_rotations - min_rotations) * (init->unknown_10f4 * 0.01f) + min_rotations;
        if (unknown_bd0 > max_rotations)
            unknown_bd0 = max_rotations;
        unknown_bd4 = init->unknown_14 * (1.0f / 60.0f);
        if (init->unknown_10f8 < 0.0f || init->unknown_10f8 > 1.001f)
        {
            if (!force)
                return false;
            init->unknown_10f8 = unknown_bd8;
        }
        else
            unknown_bd8 = init->unknown_10f8;
        if (unknown_bd8 > 1.0f)
            unknown_bd8 = 1.0f;
    }
    if (strlen(init->unknown_8f4))
    {
        if (init->unknown_c3c < 0.5f || init->unknown_c3c >= init->unknown_c40)
        {
            if (!force)
                return false;
            init->unknown_c3c = unknown_8e8;
        }
        unknown_8e8 = init->unknown_c3c;
        if (init->unknown_c40 > 2.01f || unknown_8e8 > init->unknown_c40)
        {
            if (!force)
                return false;
            init->unknown_c40 = unknown_8ec;
        }
        else
            unknown_8ec = init->unknown_c40;
        if (unknown_8ec > 2.0f)
            unknown_8ec = 2.0f;
        if (init->unknown_c44 < 0.0f || init->unknown_c44 > 100.001f)
        {
            if (!force)
                return false;
            init->unknown_c44 = this->init.unknown_c44;
        }
        else
            unknown_8f0 = unknown_388 * (init->unknown_c44 * 0.01f);
        if (unknown_8f0 > unknown_388)
            unknown_8f0 = unknown_388;
        unknown_8f4 = unknown_388;
        if (init->unknown_c48 < 0.0f || init->unknown_c48 > 100.001f)
        {
            if (!force)
                return false;
            init->unknown_c48 = this->init.unknown_c48;
        }
        else
            unknown_8f8 = unknown_388 * (init->unknown_c48 * 0.01f);
        if (unknown_8f8 > unknown_388)
            unknown_8f8 = unknown_388;
        if (init->unknown_c4c < 0.0f || init->unknown_c4c > 1.001f)
        {
            if (!force)
                return false;
            init->unknown_c4c = unknown_8fc;
        }
        else
            unknown_8fc = init->unknown_c4c;
        if (unknown_8fc > 1.0f)
            unknown_8fc = 1.0f;
    }
    if (strlen(init->unknown_da4))
    {
        if (init->unknown_10fc < 0.5f || init->unknown_10fc >= init->unknown_1100)
        {
            if (!force)
                return false;
            init->unknown_10fc = unknown_bdc;
        }
        unknown_bdc = init->unknown_10fc;
        if (init->unknown_1100 > 2.01f || unknown_bdc > init->unknown_1100)
        {
            if (!force)
                return false;
            init->unknown_1100 = unknown_be0;
        }
        else
            unknown_be0 = init->unknown_1100;
        if (unknown_be0 > 2.0f)
            unknown_be0 = 2.0f;
        if (init->unknown_1104 < 0.0f || init->unknown_1104 > 100.001f)
        {
            if (!force)
                return false;
            init->unknown_1104 = this->init.unknown_1104;
        }
        else
            unknown_be4 = unknown_388 * (init->unknown_1104 * 0.01f);
        if (unknown_be4 > unknown_388)
            unknown_be4 = unknown_388;
        unknown_be8 = unknown_388;
        if (init->unknown_1108 < 0.0f || init->unknown_1108 > 100.001f)
        {
            if (!force)
                return false;
            init->unknown_1108 = this->init.unknown_1108;
        }
        else
            unknown_bec = unknown_388 * (init->unknown_1108 * 0.01f);
        if (unknown_bec > unknown_388)
            unknown_bec = unknown_388;
        if (init->unknown_110c < 0.0f || init->unknown_110c > 1.001f)
        {
            if (!force)
                return false;
            init->unknown_110c = unknown_bf0;
        }
        else
            unknown_bf0 = init->unknown_110c;
        if (unknown_bf0 > 1.0f)
            unknown_bf0 = 1.0f;
    }
    unknown_900 = 0.55f;
    unknown_904 = 1.3f;
    unknown_908 = unknown_388 * 0.01f;
    unknown_90c = unknown_388 * 0.6f;
    unknown_910 = unknown_388 * 0.3f;
    unknown_914 = 1.0f;
    unknown_bf4 = 0.55f;
    unknown_bf8 = 1.4f;
    unknown_bfc = unknown_388 * 0.01f;
    unknown_c00 = unknown_388 * 0.6f;
    unknown_c04 = unknown_388 * 0.3f;
    unknown_c08 = 1.0f;
    if (strlen(init->unknown_c94))
    {
        if (init->unknown_ef4 < 0.5f || init->unknown_ef4 >= init->unknown_ef8)
        {
            if (!force)
                return false;
            init->unknown_ef4 = unknown_9d0;
        }
        unknown_9d0 = init->unknown_ef4;
        if (init->unknown_ef8 > 2.01f || unknown_9d0 > init->unknown_ef8)
        {
            if (!force)
                return false;
            init->unknown_ef8 = unknown_9d4;
        }
        else
            unknown_9d4 = init->unknown_ef8;
        if (unknown_9d4 > 2.0f)
            unknown_9d4 = 2.0f;
        if (init->unknown_efc < 0.0f || init->unknown_efc > 100.001f)
        {
            if (!force)
                return false;
            init->unknown_efc = this->init.unknown_efc;
        }
        else
            unknown_9d8 = (max_rotations - min_rotations) * (init->unknown_efc * 0.01f) + min_rotations;
        if (unknown_9d8 > max_rotations)
            unknown_9d8 = max_rotations;
        if (init->unknown_f00 < 0.0f || init->unknown_f00 > 1.001f)
        {
            if (!force)
                return false;
            init->unknown_f00 = unknown_9dc;
        }
        else
            unknown_9dc = init->unknown_f00;
        if (unknown_9dc > 1.0f)
            unknown_9dc = 1.0f;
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
                curves_a[0].rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_a[0].rev_a_min[i] * 0.01f) +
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
                curves_a[0].rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_a[0].rev_a_max[i] * 0.01f) +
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
                curves_a[0].rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_a[0].rev_b_min[i] * 0.01f) +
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
                curves_a[0].rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_a[0].rev_b_max[i] * 0.01f) +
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
                curves_b[0].rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_b[0].rev_a_min[i] * 0.01f) +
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
                curves_b[0].rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_b[0].rev_a_max[i] * 0.01f) +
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
                curves_b[0].rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_b[0].rev_b_min[i] * 0.01f) +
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
                curves_b[0].rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_b[0].rev_b_max[i] * 0.01f) +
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
                curves_a[1].rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_a[1].rev_a_min[i] * 0.01f) +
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
                curves_a[1].rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_a[1].rev_a_max[i] * 0.01f) +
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
                curves_a[1].rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_a[1].rev_b_min[i] * 0.01f) +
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
                curves_a[1].rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_a[1].rev_b_max[i] * 0.01f) +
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
                curves_b[1].rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_b[1].rev_a_min[i] * 0.01f) +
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
                curves_b[1].rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_b[1].rev_a_max[i] * 0.01f) +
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
                curves_b[1].rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_b[1].rev_b_min[i] * 0.01f) +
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
                curves_b[1].rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_b[1].rev_b_max[i] * 0.01f) +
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
                curves_a2.rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_a2.rev_a_min[i] * 0.01f) +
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
                curves_a2.rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_a2.rev_a_max[i] * 0.01f) +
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
                curves_a2.rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_a2.rev_b_min[i] * 0.01f) +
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
                curves_a2.rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_a2.rev_b_max[i] * 0.01f) +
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
                curves_b2.rev_a_min[i] = (max_rotations - min_rotations) * (init->curves_b2.rev_a_min[i] * 0.01f) +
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
                curves_b2.rev_a_max[i] = (max_rotations - min_rotations) * (init->curves_b2.rev_a_max[i] * 0.01f) +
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
                curves_b2.rev_b_min[i] = (max_rotations - min_rotations) * (init->curves_b2.rev_b_min[i] * 0.01f) +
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
                curves_b2.rev_b_max[i] = (max_rotations - min_rotations) * (init->curves_b2.rev_b_max[i] * 0.01f) +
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
    unknown_1c0 = (init->unknown_638 * (1.0f / 3.6f)) * mass;
    unknown_1c4 = (init->unknown_63c * (1.0f / 3.6f)) * mass;
    unknown_1b8 = init->unknown_640;
    unknown_1bc = init->unknown_644;
    unknown_1ac = init->unknown_648;
    unknown_1c8 = init->unknown_64c;
    unknown_1cc = init->unknown_650;
    unknown_1d0 = init->unknown_654 * (1.0f / 3.6f);
    unknown_1d4 = init->unknown_658;
    unknown_1d8 = init->unknown_65c;
    unknown_1f8 = (init->unknown_660 * (1.0f / 3.6f)) * mass;
    unknown_1fc = (init->unknown_664 * (1.0f / 3.6f)) * mass;
    unknown_1f0 = init->unknown_668;
    unknown_1f4 = init->unknown_66c;
    for (i = 0; i < num_wheels; i++)
    {
        wheels[i]->unknown_184 = init->unknown_680 * (PI / 180.0f);
        wheels[i]->unknown_190 = init->unknown_678;
        wheels[i]->unknown_1a0 = init->unknown_684;
        wheels[i]->unknown_198 = (init->unknown_670 * (1.0f / 3.6f)) * mass;
        wheels[i]->unknown_19c = (init->unknown_674 * (1.0f / 3.6f)) * mass;
        wheels[i]->unknown_194 = init->unknown_67c;
    }
    unknown_c4 = (init->unknown_6fc * (1.0f / 3.6f)) * mass;
    unknown_c8 = (init->unknown_700 * (1.0f / 3.6f)) * mass;
    unknown_cc = init->unknown_704;
    unknown_d0 = init->unknown_708;
    unknown_d4 = init->unknown_70c;
    for (i = 0; i < deform_zones.size(); i++)
    {
        if (deform_zones_orig.size() > i)
        {
            switch (deform_zones[i].type)
            {
            case 1:
                deform_zones[i].unknown_10 = deform_zones_orig.begin()[i].unknown_10 =
                    (init->unknown_688 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_14 = deform_zones_orig.begin()[i].unknown_14 =
                    (init->unknown_68c * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_18 = deform_zones_orig.begin()[i].unknown_18 = 100.0f;
                deform_zones[i].unknown_24 = deform_zones_orig.begin()[i].unknown_24 = init->unknown_690;
                deform_zones[i].unknown_28 = deform_zones_orig.begin()[i].unknown_28 = init->unknown_694 * 0.01f;
                deform_zones[i].unknown_2c = deform_zones_orig.begin()[i].unknown_2c = init->unknown_698 * 0.01f;
                deform_zones[i].unknown_30 = deform_zones_orig.begin()[i].unknown_30 = init->unknown_69c * 0.01f;
                break;
            case 2:
                deform_zones[i].unknown_10 = deform_zones_orig.begin()[i].unknown_10 =
                    (init->unknown_6a0 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_14 = deform_zones_orig.begin()[i].unknown_14 =
                    (init->unknown_6a4 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_18 = deform_zones_orig.begin()[i].unknown_18 = init->unknown_6a8;
                deform_zones[i].unknown_24 = deform_zones_orig.begin()[i].unknown_24 = init->unknown_6ac;
                deform_zones[i].unknown_28 = deform_zones_orig.begin()[i].unknown_28 = init->unknown_6b0 * 0.01f;
                deform_zones[i].unknown_2c = deform_zones_orig.begin()[i].unknown_2c = init->unknown_6b4 * 0.01f;
                deform_zones[i].unknown_30 = deform_zones_orig.begin()[i].unknown_30 = init->unknown_6b8 * 0.01f;
                break;
            case 3:
                deform_zones[i].unknown_10 = deform_zones_orig.begin()[i].unknown_10 =
                    (init->unknown_6bc * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_14 = deform_zones_orig.begin()[i].unknown_14 =
                    (init->unknown_6c0 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_18 = deform_zones_orig.begin()[i].unknown_18 = init->unknown_6c4;
                deform_zones[i].unknown_24 = deform_zones_orig.begin()[i].unknown_24 = init->unknown_6c8;
                deform_zones[i].unknown_28 = deform_zones_orig.begin()[i].unknown_28 = init->unknown_6cc * 0.01f;
                deform_zones[i].unknown_2c = deform_zones_orig.begin()[i].unknown_2c = init->unknown_6d0 * 0.01f;
                deform_zones[i].unknown_30 = deform_zones_orig.begin()[i].unknown_30 = init->unknown_6d4 * 0.01f;
                deform_zones[i].unknown_1c = deform_zones_orig.begin()[i].unknown_1c = init->unknown_6d8;
                break;
            case 5:
                deform_zones[i].unknown_10 = deform_zones_orig.begin()[i].unknown_10 =
                    (init->unknown_6fc * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_14 = deform_zones_orig.begin()[i].unknown_14 =
                    (init->unknown_700 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_18 = deform_zones_orig.begin()[i].unknown_18 = init->unknown_704;
                deform_zones[i].unknown_24 = deform_zones_orig.begin()[i].unknown_24 = init->unknown_70c;
                deform_zones[i].unknown_28 = deform_zones_orig.begin()[i].unknown_28 = init->unknown_710 * 0.01f;
                deform_zones[i].unknown_2c = deform_zones_orig.begin()[i].unknown_2c = init->unknown_714 * 0.01f;
                deform_zones[i].unknown_30 = deform_zones_orig.begin()[i].unknown_30 = init->unknown_718 * 0.01f;
                deform_zones[i].unknown_1c = deform_zones_orig.begin()[i].unknown_1c = init->unknown_708;
                break;
            case 7:
                deform_zones[i].unknown_10 = deform_zones_orig.begin()[i].unknown_10 =
                    (init->unknown_71c * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_14 = deform_zones_orig.begin()[i].unknown_14 =
                    (init->unknown_720 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_18 = deform_zones_orig.begin()[i].unknown_18 = init->unknown_724;
                deform_zones[i].unknown_24 = deform_zones_orig.begin()[i].unknown_24 = init->unknown_728;
                deform_zones[i].unknown_28 = deform_zones_orig.begin()[i].unknown_28 = init->unknown_72c * 0.01f;
                deform_zones[i].unknown_2c = deform_zones_orig.begin()[i].unknown_2c = init->unknown_730 * 0.01f;
                deform_zones[i].unknown_30 = deform_zones_orig.begin()[i].unknown_30 = init->unknown_734 * 0.01f;
                break;
            case 4:
                deform_zones[i].unknown_10 = deform_zones_orig.begin()[i].unknown_10 =
                    (init->unknown_738 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_14 = deform_zones_orig.begin()[i].unknown_14 =
                    (init->unknown_73c * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_18 = deform_zones_orig.begin()[i].unknown_18 = init->unknown_740;
                deform_zones[i].unknown_24 = deform_zones_orig.begin()[i].unknown_24 = init->unknown_744;
                deform_zones[i].unknown_28 = deform_zones_orig.begin()[i].unknown_28 = init->unknown_748 * 0.01f;
                deform_zones[i].unknown_2c = deform_zones_orig.begin()[i].unknown_2c = init->unknown_74c * 0.01f;
                deform_zones[i].unknown_30 = deform_zones_orig.begin()[i].unknown_30 = init->unknown_750 * 0.01f;
                break;
            case 6:
                deform_zones[i].unknown_10 = deform_zones_orig.begin()[i].unknown_10 =
                    (init->unknown_754 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_14 = deform_zones_orig.begin()[i].unknown_14 =
                    (init->unknown_758 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_18 = deform_zones_orig.begin()[i].unknown_18 = init->unknown_75c;
                deform_zones[i].unknown_24 = deform_zones_orig.begin()[i].unknown_24 = init->unknown_760;
                deform_zones[i].unknown_28 = deform_zones_orig.begin()[i].unknown_28 = init->unknown_764 * 0.01f;
                deform_zones[i].unknown_2c = deform_zones_orig.begin()[i].unknown_2c = init->unknown_768 * 0.01f;
                deform_zones[i].unknown_30 = deform_zones_orig.begin()[i].unknown_30 = init->unknown_76c * 0.01f;
                break;
            case 8:
                deform_zones[i].unknown_10 = deform_zones_orig.begin()[i].unknown_10 =
                    (init->unknown_770 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_14 = deform_zones_orig.begin()[i].unknown_14 =
                    (init->unknown_774 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_18 = deform_zones_orig.begin()[i].unknown_18 = init->unknown_778;
                deform_zones[i].unknown_24 = deform_zones_orig.begin()[i].unknown_24 = init->unknown_77c;
                deform_zones[i].unknown_28 = deform_zones_orig.begin()[i].unknown_28 = init->unknown_780 * 0.01f;
                deform_zones[i].unknown_2c = deform_zones_orig.begin()[i].unknown_2c = init->unknown_784 * 0.01f;
                deform_zones[i].unknown_30 = deform_zones_orig.begin()[i].unknown_30 = init->unknown_788 * 0.01f;
                break;
            case 9:
                deform_zones[i].unknown_10 = deform_zones_orig.begin()[i].unknown_10 =
                    (init->unknown_78c * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_14 = deform_zones_orig.begin()[i].unknown_14 =
                    (init->unknown_790 * (1.0f / 3.6f)) * mass;
                deform_zones[i].unknown_18 = deform_zones_orig.begin()[i].unknown_18 = init->unknown_794;
                deform_zones[i].unknown_24 = deform_zones_orig.begin()[i].unknown_24 = init->unknown_798;
                deform_zones[i].unknown_28 = deform_zones_orig.begin()[i].unknown_28 = init->unknown_79c * 0.01f;
                deform_zones[i].unknown_2c = deform_zones_orig.begin()[i].unknown_2c = init->unknown_7a0 * 0.01f;
                deform_zones[i].unknown_30 = deform_zones_orig.begin()[i].unknown_30 = init->unknown_7a4 * 0.01f;
                break;
            }
        }
    }
    unknown_354 = 1.0f;
    if (num_wheels > 2)
    {
        I3D_frame *front = wheels[0]->parent;
        I3D_frame *rear = wheels[num_wheels - 2]->parent;
        S_vector delta = front->GetPos() - rear->GetPos();
        S_vector scale = front->GetParent()->GetWorldScale();
        float v = delta.z * scale.z;
        if (wheels[0]->flags & 1)
        {
            unknown_354 = (float)sqrt((v / cos(PI - (unknown_608 + PI / 2.0f))) * (v / cos(PI - (unknown_608 + PI /
                                                                                                 2.0f))) - v * v);
            if (wheels[num_wheels - 1]->flags & 1)
                unknown_354 *= 0.5f;
        }
        else if (wheels[num_wheels - 1]->flags & 1)
        {
            unknown_354 = (float)sqrt((v / cos(PI - (unknown_608 + PI / 2.0f))) * (v / cos(PI - (unknown_608 + PI /
                                                                                                 2.0f))) - v * v);
            if (wheels[0]->flags & 1)
                unknown_354 *= 0.5f;
        }
        else
            unknown_350 = 100000000.0f;
        unknown_354 *= 1.1f;
    }
    this->init = *init;
    if (flags & 2)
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
        if (control_mode == 1 && new_gear < 0)
            return false;
        if (detail_flags & VEHDETAIL_DAMAGE && unknown_1ec > 0.0f || !(detail_flags & VEHDETAIL_DAMAGE))
        {
            if (new_gear != -1)
            {
                if (gear_ratios[new_gear] / gear_ratios[gear] * rotations > max_rotations)
                    return false;
            }
            unknown_494 = 0.0f;
            if (unknown_5e8 & 0x20)
                unknown_5e8 = (unknown_5e8 & ~1) | 2;
            wanted_gear = new_gear;
        }
    }
    return true;
}

// Sets the throttle, 0 to 1 (-1 to 1 in mode 1), the reverse gear's as the brake (PS2 name)
// FUNCTION: GAME 0x4cb130
bool C_Vehicle::SetPower(float power, bool forward)
{
    if (control_mode == 0 || control_mode == 2)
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
                unknown_3cc += time_step;
                if (unknown_3cc > unknown_3c8)
                    unknown_3cc = unknown_3c8;
                brake_value = unknown_3cc / unknown_3c8 * power;
            }
            vehicle_flags &= ~VEHF_UNKNOWN_1000000;
        }
    }
    else if (control_mode == 1)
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
    if (control_mode == 1)
        return false;
    if (!auto_gearing)
    {
        if (analog_brake)
            brake_value = brake;
        else
        {
            unknown_3cc += time_step;
            if (unknown_3cc > unknown_3c8)
                unknown_3cc = unknown_3c8;
            brake_value = unknown_3cc / unknown_3c8 * brake;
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
            unknown_3cc += time_step;
            if (unknown_3cc > unknown_3c8)
                unknown_3cc = unknown_3c8;
            brake_value = unknown_3cc / unknown_3c8 * brake;
        }
        if (brake > 0.0f)
        {
            power_reverse = 0.0f;
            power_forward = 0.0f;
        }
        vehicle_flags &= ~VEHF_UNKNOWN_1000000;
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
        clutch_value = ((1.0f - clutch) * unknown_19c + clutch) * clutch;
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
        unknown_5f0 = false;
        if (on)
        {
            engine_on = true;
            unknown_638 = true;
            start_timer = 0.0f;
        }
        else
        {
            engine_on = false;
            unknown_638 = false;
        }
    }
    else if (on != engine_on)
    {
        if (detail_flags & VEHDETAIL_DAMAGE)
        {
            if (!on || tank_fuel > 0.02f && unknown_1b4 > 0.0f)
            {
                EngineSnd(on);
                if (!engine_on)
                {
                    power_forward = 0.0f;
                    power_reverse = 0.0f;
                    unknown_5f0 = false;
                }
                return true;
            }
        }
        else
        {
            if (!on || tank_fuel > 0.02f)
            {
                EngineSnd(on);
                if (!engine_on)
                {
                    power_forward = 0.0f;
                    power_reverse = 0.0f;
                    unknown_5f0 = false;
                }
                return true;
            }
        }
        if (sounds_enabled)
            EngineSndNFS();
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
        unknown_3b8 += time_step;
        if (unknown_3b8 > unknown_3b4)
            unknown_3b8 = unknown_3b4;
        unknown_434 = unknown_3b8 / unknown_3b4 * unknown_3b0;
        return true;
    }
    unknown_434 = 0.0f;
    unknown_3b8 = 0.0f;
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
void C_Vehicle::ExternalImpuls(const S_vector &impuls, const S_vector &pos, uint flags, const S_vector &unknown)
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
        t *= unknown;
        t *= b;
        angular_velocity -= t;
    }
    wake_request = true;
    if (wake_up)
        wake_up(callback_context);
}

// Pushes the car at a point with a force: it adds to the forces' sums
// FUNCTION: GAME 0x4cbbd0
void C_Vehicle::ExternalForce(const S_vector &force, const S_vector &pos, uint flags, const S_vector &unknown)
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
        t *= unknown;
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
void C_Vehicle::DoCollision(const void *other, float unknown, const S_vector &pos, const S_vector &normal,
                            const S_vector &move, float unknown2)
{
    S_vector r = pos - world_pos;
    S_vector impuls = normal * unknown;
    velocity += impuls * (1.0f / mass);
    S_vector d;
    d = r.Cross(impuls);
    d *= unknown_da8;
    d *= inv_inertia;
    d *= unknown_d68;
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
        d *= unknown_da8;
        d *= inv_inertia;
        d *= unknown_d68;
        float denom = d.Cross(r).Dot(n);
        float inv_mass = 1.0f / mass;
        denom += inv_mass;
        if (fabs(denom) < 1e-6f)
            denom = 1e-6f;
        S_vector f = S_vector(n * (bounce / denom));
        velocity += f * inv_mass;
        d = r.Cross(f);
        d *= unknown_da8;
        d *= inv_inertia;
        d *= unknown_d68;
        angular_velocity -= d;
    }
    wake_request = true;
}

// The point's velocity and the response of a push along dir (PS2 name)
// FUNCTION: GAME 0x4cc4b0
void C_Vehicle::GetRVelMassJ(const S_vector &pos, const S_vector &dir, S_vector *rvel, S_vector *unknown, float *mass,
                             S_vector *unknown2)
{
    *rvel = pos - world_pos;
    *unknown = velocity;
    *unknown -= angular_velocity.Cross(*rvel);
    *mass = this->mass;
    *unknown2 = rvel->Cross(dir);
    *unknown2 *= unknown_da8;
    *unknown2 *= inv_inertia;
    *unknown2 *= unknown_d68;
}

// FUNCTION: GAME 0x4cc620
const S_vector &C_Vehicle::GetHeadPos()
{
    return head_pos;
}

// Engine moment at a rotation speed and gear
// FUNCTION: GAME 0x4cc630
bool C_Vehicle::_GetMaxMomentByRot(float rot, float *moment, int gear, bool unknown)
{
    if (gear < -1 || gear > num_gears || rot + 0.001f < init.unknown_14 || rot - 0.001f > init.unknown_10)
        return false;
    rot *= 1.0f / 60.0f;
    float m = ComputeMoment(rot, 1.0f);
    if (unknown)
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

// Sets a seat's mass and works the vehicle's centre of mass and its moments out again
// FUNCTION: GAME 0x4cc6e0
void C_Vehicle::SetSeatMass(int seat, float mass)
{
    int num_seats = seats.size();
    if (seat < num_seats)
    {
        seats[seat].mass = mass;
        ComputeMass(num_seats, ballasts.size());
        wake_request = true;
    }
}

// Packs a position, relative to the vehicle's size, into bits' bits: x and y a third each, z the rest (PS2 name)
// FUNCTION: GAME 0x4cca40
uint C_Vehicle::CodePos(int bits, const S_vector &pos)
{
    S_vector p = pos + pivot_pos_2;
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
    int i = deform_zones.size();
    while (i)
    {
        i--;
        if (CodeIndexDan(i) == code)
            return i;
    }
    return -1;
}

// The position of a part, in the model's space, coded to bits' bits (the name is a placeholder)
// FUNCTION: GAME 0x4ccd20
uint C_Vehicle::unknown_4ccd20(int bits, int index)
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
            parent = parent->m_pParent;
        }
    }
    return CodePos(bits, pos);
}

// Finds the part nearest to a position coded to bits' bits, among those with the id if there is one, and without the
// flag's bit if flag is set; -1 for none (the name is a placeholder)
// FUNCTION: GAME 0x4ccf20
int C_Vehicle::unknown_4ccf20(int bits, uint code, ushort id, bool flag)
{
    S_vector target = DecodePos(bits, code);
    float best = 1000.0f;
    int result = -1;
    if (id > 0)
    {
        if (!flag)
        {
            for (int i = deform_zones.size(); i--;)
            {
                if (deform_zones[i].type == id)
                {
                    S_vector pos;
                    I3D_frame *parent = deform_zones[i].frame->GetParent();
                    if (parent == model_frame)
                        pos = deform_zones[i].frame->GetPos();
                    else
                    {
                        pos = deform_zones[i].frame->GetPos() * parent->GetLocalMatrix();
                        parent = parent->GetParent();
                        while (parent != model_frame)
                        {
                            pos *= parent->GetLocalMatrix();
                            parent = parent->GetParent();
                        }
                    }
                    float dist = (pos - target).Square();
                    if (dist < best)
                    {
                        best = dist;
                        result = i;
                    }
                }
            }
        }
        else
        {
            for (int i = deform_zones.size(); i--;)
            {
                if (deform_zones[i].type == id && !(deform_zones[i].flags & 1))
                {
                    S_vector pos;
                    I3D_frame *parent = deform_zones[i].frame->GetParent();
                    if (parent == model_frame)
                        pos = deform_zones[i].frame->GetPos();
                    else
                    {
                        pos = deform_zones[i].frame->GetPos() * parent->GetLocalMatrix();
                        parent = parent->GetParent();
                        while (parent != model_frame)
                        {
                            pos *= parent->GetLocalMatrix();
                            parent = parent->GetParent();
                        }
                    }
                    float dist = (pos - target).Square();
                    if (dist < best)
                    {
                        best = dist;
                        result = i;
                    }
                }
            }
        }
    }
    else
    {
        if (!flag)
        {
            for (int i = deform_zones.size(); i--;)
            {
                S_vector pos;
                I3D_frame *parent = deform_zones[i].frame->GetParent();
                if (parent == model_frame)
                    pos = deform_zones[i].frame->GetPos();
                else
                {
                    pos = deform_zones[i].frame->GetPos() * parent->GetLocalMatrix();
                    parent = parent->GetParent();
                    while (parent != model_frame)
                    {
                        pos *= parent->GetLocalMatrix();
                        parent = parent->GetParent();
                    }
                }
                float dist = (pos - target).Square();
                if (dist < best)
                {
                    best = dist;
                    result = i;
                }
            }
        }
        else
        {
            for (int i = deform_zones.size(); i--;)
            {
                if (!(deform_zones[i].flags & 1))
                {
                    S_vector pos;
                    I3D_frame *parent = deform_zones[i].frame->GetParent();
                    if (parent == model_frame)
                        pos = deform_zones[i].frame->GetPos();
                    else
                    {
                        pos = deform_zones[i].frame->GetPos() * parent->GetLocalMatrix();
                        parent = parent->GetParent();
                        while (parent != model_frame)
                        {
                            pos *= parent->GetLocalMatrix();
                            parent = parent->m_pParent;
                        }
                    }
                    float dist = (pos - target).Square();
                    if (dist < best)
                    {
                        best = dist;
                        result = i;
                    }
                }
            }
        }
    }
    return result;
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
            if ((lamps[i].type == 1 || lamps[i].type == 2) && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_LIGHT)
    {
        int i = lamps.size();
        while (i--)
        {
            if ((lamps[i].type == 5 || lamps[i].type == 6) && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_UNKNOWN_400000)
    {
        int i = lamps.size();
        while (i--)
        {
            if ((lamps[i].type == 3 || lamps[i].type == 4) && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_MAIN)
    {
        int i = lamps.size();
        while (i--)
        {
            if ((lamps[i].type == 7) && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_UNKNOWN_1000000)
    {
        int i = lamps.size();
        while (i--)
        {
            if ((lamps[i].type == 8) && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
    if (projector & VLIGHT_PROJECTOR_UNKNOWN_2000000)
    {
        int i = lamps.size();
        while (i--)
        {
            if ((lamps[i].type == 9) && lamps[i].projector)
                lamps[i].projector->SetScale(size);
        }
    }
}

// Opens a door so far; at once where unknown is set, else it is left to the doors' tick
// FUNCTION: GAME 0x4cda20
void C_Vehicle::OpenDoor(int door, float open, bool unknown)
{
    if (!seats[door].door)
        return;
    seats[door].door->target_angle = open * seats[door].door->max_angle;
    seats[door].door->flags |= 2;
    if (unknown)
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
void C_Vehicle::SetDynamicCollsOn(bool on, bool unknown)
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
    if (unknown != unknown_1fac)
    {
        unknown_1fac = unknown;
        if (unknown)
        {
            ((I3D_bsphere &)unknown_274.bsphere).pos = model_pos;
            gifCollision.DynInsert(&unknown_274);
            gifCollision.DynUpdate(&unknown_274);
        }
        else
            gifCollision.DynErase(&unknown_274);
    }
}

// Takes the vehicle's matrices, its position, axes, velocity's direction and speed from its model's frame
// FUNCTION: GAME 0x4cde90
void C_Vehicle::UpdateImportantVariables()
{
    const S_matrix &m = model_frame->GetMatrix();
    model_matrix = m;
    inv_model_matrix = m;
    S_matrix *inv = &inv_model_matrix;
    inv->Inverse(S_matrix(*inv));
    unknown_d68 = model_matrix;
    unknown_d68(3).Zero();
    unknown_da8 = inv_model_matrix;
    unknown_da8(3).Zero();
    model_pos = model_frame->GetWorldPos();
    world_pos = center_of_mass * model_matrix;
    unknown_c48 = model_matrix(0);
    up = model_matrix(1);
    unknown_c3c = model_matrix(2);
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
        (*heads)[i].unknown_3c.Zero();
        int j = (*heads)[i].emitors.size();
        while (j--)
            (*heads)[i].emitors[j].unknown_1c.Zero();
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

// Runs the vehicle's physics for up to time milliseconds on its own, with only VEHF_UNKNOWN_1 in its flags and
// VEHDETAIL_AXLES and VEHDETAIL_UNKNOWN_800 in its details, until it comes to rest (VEHF_UNKNOWN_2): the vehicle
// settles. True if it did
// FUNCTION: GAME 0x4ce960
bool C_Vehicle::CalmVehicle(uint time)
{
    bool calm = false;
    int old_details = detail_flags;
    detail_flags = VEHDETAIL_UNKNOWN_800 | VEHDETAIL_AXLES;
    uint old_flags = vehicle_flags;
    wake_request = true;
    vehicle_flags = VEHF_UNKNOWN_1;
    uint start = timeGetTime();
    while (timeGetTime() - start < time)
    {
        Tick(0x53);
        if (vehicle_flags & VEHF_UNKNOWN_2)
        {
            calm = true;
            break;
        }
        if (velocity.y > 1.0f)
            velocity.Zero();
    }
    vehicle_flags = old_flags;
    Update(0x53);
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
    uint doors_size = 12 * lamps.size();
    uint zones_size = 18 * deform_zones.size();
    uint z, v;
    I3D_mesh_level *a, *b;
    I3D_vertex *va, *vb;
    for (z = deform_zones.size(); z--;)
    {
        uint count;
        count = 0;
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
    return sizeof(S_VEHICLE_STATE) + doors_size + zones_size + 18 * seats.size() + 100 * num_wheels;
}

// Writes the vehicle's saved state into buf, GetVehicleStateSize's bytes
// FUNCTION: GAME 0x4cee00
bool C_Vehicle::SaveVehicleState(void *buf)
{
    S_VEHICLE_STATE *state = (S_VEHICLE_STATE *)buf;
    int i, z;
    uint v;
    uint *code;
    I3D_mesh_level *a, *b;
    I3D_vertex *va, *vb;
    state->version = 9;
    state->size = GetVehicleStateSize();
    state->pos = model_pos;
    state->rot = model_frame->GetRot();
    state->velocity = velocity;
    state->angular_velocity = angular_velocity;
    state->unknown_bc = unknown_bc;
    state->lock_count = lock_count;
    state->unknown_f8 = unknown_f8;
    state->lights = lights;
    state->old_lights = old_lights;
    state->blink_on_time = blink_on_time;
    state->blink_off_time = blink_off_time;
    state->blink_timer = blink_timer;
    state->indicator_steer_min = indicator_steer_min;
    state->flash_period = flash_period;
    state->flash_timer = flash_timer;
    state->unknown_140 = unknown_140;
    state->unknown_144 = unknown_144;
    state->unknown_148 = unknown_148;
    state->unknown_150 = unknown_150;
    state->steering_linearity = steering_linearity;
    state->unknown_19c = unknown_19c;
    state->unknown_1a0 = unknown_1a0;
    state->vehicle_flags = vehicle_flags;
    state->unknown_1a8 = unknown_1a8;
    state->unknown_1b0 = unknown_1b0;
    state->unknown_1b4 = unknown_1b4;
    state->unknown_1ec = unknown_1ec;
    state->unknown_224 = unknown_224;
    state->unknown_228 = unknown_228;
    state->has_driver = has_driver;
    state->unknown_2e0 = unknown_2e0;
    state->unknown_350 = unknown_350;
    state->unknown_354 = unknown_354;
    state->unknown_3bc = unknown_3bc;
    state->unknown_3c0 = unknown_3c0;
    state->unknown_3cc = unknown_3cc;
    state->center_of_mass = center_of_mass;
    state->sounds_enabled = sounds_enabled;
    state->unknown_434 = unknown_434;
    state->inv_inertia = inv_inertia;
    state->inside_view = inside_view;
    state->inside_sounds = inside_sounds;
    state->unknown_494 = unknown_494;
    state->unknown_4a0 = unknown_4a0;
    state->speed_limit = speed_limit;
    state->analog_steer = analog_steer;
    state->analog_power = analog_power;
    state->analog_brake = analog_brake;
    state->analog_clutch = analog_clutch;
    state->time_step = time_step;
    state->auto_gearing = auto_gearing;
    state->unknown_540 = unknown_540;
    state->unknown_544 = unknown_544;
    state->rotations = rotations;
    state->unknown_550 = unknown_550;
    state->unknown_554 = unknown_554;
    state->gear = gear;
    state->wanted_gear = wanted_gear;
    state->unknown_5b4 = unknown_5b4;
    state->brake_value = brake_value;
    state->unknown_5dc = unknown_5dc;
    state->unknown_5e4 = unknown_5e4;
    state->clutch_value = clutch_value;
    state->unknown_5e8 = unknown_5e8;
    state->unknown_5f0 = unknown_5f0;
    state->mass = mass;
    state->steer_max = steer_max;
    state->steer_target = steer_target;
    state->steer = steer;
    state->unknown_634 = unknown_634;
    state->unknown_638 = unknown_638;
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
    state->unknown_1fa8 = unknown_1fa8;
    state->unknown_1fa9 = unknown_1fa9;
    state->special_dynamic_colls = special_dynamic_colls;
    state->dynamic_colls_off = !dynamic_colls_on;
    state->num_doors = lamps.size();
    uint doors_size = 12 * state->num_doors;
    S_VEHICLE_STATE_DOOR *doors = (S_VEHICLE_STATE_DOOR *)(state + 1);
    for (i = state->num_doors; i--;)
    {
        I3D_frame *frame = lamps[i].frame;
        doors[i].code = CodePos(0x20, frame->GetWorldPos() * inv_model_matrix);
        doors[i].flags = lamps[i].flags;
        doors[i].health = lamps[i].health;
    }
    state->num_zones = deform_zones.size();
    uint zones_size = 18 * state->num_zones;
    S_VEHICLE_STATE_ZONE *zone = (S_VEHICLE_STATE_ZONE *)((uchar *)(state + 1) + doors_size);
    for (z = 0; z < (int)state->num_zones; z++)
    {
        zone->code = CodeIndexDan(z);
        zone->flags = deform_zones[z].flags;
        zone->unknown_20 = deform_zones[z].unknown_20;
        zone->num_lod0 = 0;
        zone->num_lod1 = 0;
        a = deform_zones_orig[z].mesh->GetLOD(0);
        b = deform_zones[z].mesh->GetLOD(0);
        va = a->LockVertices(0);
        vb = b->LockVertices(0);
        for (v = b->num_vertices; v--;)
        {
            S_vector d = vb[v].pos - va[v].pos;
            if (d.x * d.x + d.y * d.y + d.z * d.z > 0.0001f)
                zone->num_lod0++;
        }
        zones_size += zone->num_lod0 * 4;
        code = (uint *)(zone + 1) + zone->num_lod0;
        for (v = b->num_vertices; v--;)
        {
            S_vector d = vb[v].pos - va[v].pos;
            if (d.x * d.x + d.y * d.y + d.z * d.z > 0.0001f)
            {
                uint c = v << 6;
                *--code = c;
                c = (c | ((int)((vb[v].pos.x - va[v].pos.x) * 50.0f) & 0x3f)) << 6;
                *code = c;
                c = (c | ((int)((vb[v].pos.y - va[v].pos.y) * 50.0f) & 0x3f)) << 6;
                *code = c;
                *code = c | ((int)((vb[v].pos.z - va[v].pos.z) * 50.0f) & 0x3f);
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
        for (v = b->num_vertices; v--;)
        {
            S_vector d = vb[v].pos - va[v].pos;
            if (d.x * d.x + d.y * d.y + d.z * d.z > 0.0001f)
                zone->num_lod1++;
        }
        zones_size += zone->num_lod1 * 4;
        code = (uint *)(zone + 1) + zone->num_lod0 + zone->num_lod1;
        for (v = b->num_vertices; v--;)
        {
            S_vector d = vb[v].pos - va[v].pos;
            if (d.x * d.x + d.y * d.y + d.z * d.z > 0.0001f)
            {
                uint c = v << 6;
                *--code = c;
                c = (c | ((int)((vb[v].pos.x - va[v].pos.x) * 50.0f) & 0x3f)) << 6;
                *code = c;
                c = (c | ((int)((vb[v].pos.y - va[v].pos.y) * 50.0f) & 0x3f)) << 6;
                *code = c;
                *code = c | ((int)((vb[v].pos.z - va[v].pos.z) * 50.0f) & 0x3f);
            }
        }
        a->UnlockVertices();
        b->UnlockVertices();
        }
        zone = (S_VEHICLE_STATE_ZONE *)((uint *)(zone + 1) + zone->num_lod1 + zone->num_lod0);
    }
    int num_seats = seats.size();
    S_VEHICLE_STATE_SEAT *seat_out = (S_VEHICLE_STATE_SEAT *)((uchar *)(state + 1) + doors_size + zones_size);
    uint seats_size = 18 * num_seats;
    state->num_seats = num_seats;
    for (i = num_seats; i--;)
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
    S_VEHICLE_STATE_WHEEL *wheel_out = (S_VEHICLE_STATE_WHEEL *)((uchar *)(state + 1) + doors_size + zones_size +
                                                                 seats_size);
    for (i = state->num_wheels; i--;)
    {
        wheel_out[i].unknown_34 = wheels[i]->unknown_34;
        wheel_out[i].unknown_40 = wheels[i]->unknown_40;
        wheel_out[i].unknown_4c = wheels[i]->unknown_4c;
        wheel_out[i].unknown_58 = wheels[i]->unknown_58;
        wheel_out[i].unknown_7c = wheels[i]->unknown_7c;
        wheel_out[i].unknown_94 = wheels[i]->unknown_94;
        wheel_out[i].unknown_a0 = wheels[i]->unknown_a0;
        wheel_out[i].unknown_a4 = wheels[i]->unknown_a4;
        wheel_out[i].surface = wheels[i]->surface;
        wheel_out[i].material = wheels[i]->material;
        wheel_out[i].unknown_108 = wheels[i]->unknown_108;
        wheel_out[i].unknown_114 = wheels[i]->unknown_114;
        wheel_out[i].unknown_188 = wheels[i]->unknown_188;
        wheel_out[i].unknown_18c = wheels[i]->unknown_18c;
        wheel_out[i].flags = wheels[i]->flags & ~0x10;
    }
    return true;
}

// Reads back what SaveVehicleState wrote: the placement and the motion, the state by value, then the doors', the
// deform zones', the seats' and the wheels' records, each with a count in the header (PS2 name)
// FUNCTION: GAME 0x4cfab0
bool C_Vehicle::LoadVehicleState(void *buf)
{
    S_VEHICLE_STATE *s = (S_VEHICLE_STATE *)buf;
    if (s->version != VEHICLE_STATE_VERSION)
        return false;
    Deactivate(1);
    model_frame->SetPos(s->pos);
    model_frame->SetRot(s->rot);
    model_frame->Update();
    S_matrix m = model_frame->GetMatrix();
    // Upside down: the axes are made again from the direction and the up vector
    if (m(1).AngleTo(S_vector(0.0f, -1.0f, 0.0f)) < 0.52f)
    {
        unknown_c3c = m(2);
        up = -m(1);
        unknown_c48 = up.Cross(unknown_c3c);
        unknown_c3c = unknown_c48.Cross(up);
        up.Normalize();
        unknown_c3c.Normalize();
        model_frame->SetDir1(unknown_c3c, up);
        model_frame->Update();
    }
    Reset1();
    velocity = s->velocity;
    speed = velocity.Magnitude();
    velocity_dir = velocity;
    velocity_dir.Normalize();
    angular_velocity = s->angular_velocity;
    unknown_bc = s->unknown_bc;
    lock_count = s->lock_count;
    unknown_f8 = s->unknown_f8;
    lights = s->lights;
    old_lights = s->old_lights;
    blink_on_time = s->blink_on_time;
    blink_off_time = s->blink_off_time;
    blink_timer = s->blink_timer;
    indicator_steer_min = s->indicator_steer_min;
    flash_period = s->flash_period;
    flash_timer = s->flash_timer;
    unknown_140 = s->unknown_140;
    unknown_144 = s->unknown_144;
    unknown_148 = s->unknown_148;
    unknown_150 = s->unknown_150;
    steering_linearity = s->steering_linearity;
    unknown_19c = s->unknown_19c;
    unknown_1a0 = s->unknown_1a0;
    vehicle_flags = s->vehicle_flags;
    unknown_1a8 = s->unknown_1a8;
    unknown_1b0 = s->unknown_1b0;
    unknown_1b4 = s->unknown_1b4;
    unknown_1ec = s->unknown_1ec;
    unknown_224 = s->unknown_224;
    unknown_228 = s->unknown_228;
    has_driver = s->has_driver;
    unknown_2e0 = s->unknown_2e0;
    unknown_350 = s->unknown_350;
    unknown_354 = s->unknown_354;
    unknown_3bc = s->unknown_3bc;
    unknown_3c0 = s->unknown_3c0;
    unknown_3cc = s->unknown_3cc;
    center_of_mass = s->center_of_mass;
    sounds_enabled = s->sounds_enabled;
    unknown_434 = s->unknown_434;
    inv_inertia = s->inv_inertia;
    inside_view = s->inside_view;
    inside_sounds = s->inside_sounds;
    unknown_494 = s->unknown_494;
    unknown_4a0 = s->unknown_4a0;
    speed_limit = s->speed_limit;
    analog_steer = s->analog_steer;
    analog_power = s->analog_power;
    analog_brake = s->analog_brake;
    analog_clutch = s->analog_clutch;
    time_step = s->time_step;
    auto_gearing = s->auto_gearing;
    unknown_540 = s->unknown_540;
    unknown_544 = s->unknown_544;
    rotations = s->rotations;
    unknown_550 = s->unknown_550;
    unknown_554 = s->unknown_554;
    gear = s->gear;
    wanted_gear = s->wanted_gear;
    unknown_5b4 = s->unknown_5b4;
    brake_value = s->brake_value;
    unknown_5dc = s->unknown_5dc;
    clutch_value = s->clutch_value;
    unknown_5e4 = s->unknown_5e4;
    unknown_5e8 = s->unknown_5e8;
    unknown_5f0 = s->unknown_5f0;
    mass = s->mass;
    steer_max = s->steer_max;
    steer_target = s->steer_target;
    steer = s->steer;
    unknown_634 = s->unknown_634;
    unknown_638 = s->unknown_638;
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
    unknown_1fa8 = s->unknown_1fa8;
    unknown_1fa9 = s->unknown_1fa9;
    special_dynamic_colls = s->special_dynamic_colls;
    SetDynamicCollsOn(!s->dynamic_colls_off, unknown_1fac);

    int i;
    I3D_mesh_level *orig_level, *level;
    I3D_vertex *orig_verts, *verts;
    int doors_size = s->num_doors * sizeof(S_VEHICLE_STATE_DOOR);
    S_VEHICLE_STATE_DOOR *door = (S_VEHICLE_STATE_DOOR *)(s + 1);
    for (i = 0; i < s->num_doors; i++)
    {
        S_vector pos = DecodePos(0x20, door[i].code);
        uint best = lamps.size();
        float best_dist = 1e11f;
        for (int j = lamps.size(); j--;)
        {
            float dist = (lamps[j].frame->GetWorldPos() * inv_model_matrix - pos).Square();
            if (dist < best_dist)
            {
                best_dist = dist;
                best = i;
            }
        }
        if (best < lamps.size())
        {
            lamps[best].flags = door[i].flags;
            lamps[best].health = door[i].health;
        }
    }

    int num_zones = s->num_zones;
    uchar *zp = (uchar *)(s + 1) + doors_size;
    int zones_size = num_zones * 0x12;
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
            if (deform_zones[i].type == 3)
                DeformGlass(i, S_vector(0.0f, 1.0f, 0.0f));
            if ((deform_zones[zone].flags & 1) && deform_zones[i].type != 1)
                deform_zones[zone].frame->SetOn(false);
            deform_zones[zone].unknown_20 = z->unknown_20;
            uint *delta = (uint *)(zp + 0x12);
            {
                int n = z->num_lod0;
                orig_level = deform_zones_orig[i].mesh->GetLOD(0);
                level = deform_zones[i].mesh->GetLOD(0);
                orig_verts = orig_level->LockVertices(0);
                verts = level->LockVertices(0);
                while (n--)
                {
                    uint idx = delta[n] >> 18;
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
                int n = z->num_lod1;
                orig_level = deform_zones_orig[i].mesh->GetLOD(1);
                level = deform_zones[i].mesh->GetLOD(1);
                orig_verts = orig_level->LockVertices(0);
                verts = level->LockVertices(0);
                while (n--)
                {
                    uint idx = delta1[n] >> 18;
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
        zp += 0x12 + (z->num_lod0 + z->num_lod1) * 4;
    }

    int seats_size = s->num_seats * sizeof(S_VEHICLE_STATE_SEAT);
    S_VEHICLE_STATE_SEAT *seat_rec = (S_VEHICLE_STATE_SEAT *)((uchar *)(s + 1) + zones_size + doors_size);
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
                                                                 doors_size);
    for (i = s->num_wheels; i--;)
    {
        if (i < num_wheels)
        {
            wheels[i]->unknown_34 = wheel_rec[i].unknown_34;
            wheels[i]->unknown_40 = wheel_rec[i].unknown_40;
            wheels[i]->unknown_4c = wheel_rec[i].unknown_4c;
            wheels[i]->unknown_58 = wheel_rec[i].unknown_58;
            wheels[i]->unknown_7c = wheel_rec[i].unknown_7c;
            wheels[i]->unknown_94 = wheel_rec[i].unknown_94;
            wheels[i]->unknown_a0 = wheel_rec[i].unknown_a0;
            wheels[i]->unknown_a4 = wheel_rec[i].unknown_a4;
            wheels[i]->surface = wheel_rec[i].surface;
            wheels[i]->material = wheel_rec[i].material;
            wheels[i]->unknown_108 = wheel_rec[i].unknown_108;
            wheels[i]->unknown_114 = wheel_rec[i].unknown_114;
            wheels[i]->unknown_188 = wheel_rec[i].unknown_188;
            wheels[i]->unknown_18c = wheel_rec[i].unknown_18c;
            wheels[i]->flags = wheel_rec[i].flags;
            wheels[i]->unknown_90 = wheels[i]->unknown_94 * wheels[i]->unknown_88;
            wheels[i]->parent->SetPos(wheels[i]->pos.x, wheels[i]->pos.y - wheels[i]->unknown_94, wheels[i]->pos.z);
            wheels[i]->parent->Update();
            wheels[i]->world_pos = wheels[i]->frame->GetWorldPos();
            wheels[i]->unknown_28 = wheels[i]->world_pos - up * wheels[i]->radius;
            if (wheels[i]->flags & 0x40000000)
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
    memset(node, 0, 4);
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
    head.unknown_58 = frm->GetName()[pom->name_len + 7] == 'B';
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
            (*heads)[i].bbox.max += (*heads)[i].pos;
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
    S_DEFORM_ZONE zone;
    memset(&zone, 0, sizeof(S_DEFORM_ZONE));
    zone.frame = frm;
    const char *prop = frm->GetProperty();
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
                    if (zone.mesh)
                    {
                        ((I3D_object *)zone.frame)->SetMesh(zone.mesh, false);
                        zone.mesh->Release();
                    }
                    zones->push_back(zone);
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

// SYNTHETIC: GAME 0x4bd8a0
// $E49

// SYNTHETIC: GAME 0x4bd8b0
// $E48

// SYNTHETIC: GAME 0x4d3480
// $E58

// SYNTHETIC: GAME 0x4d34a0
// $E57
