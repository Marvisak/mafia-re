// The cars (PS2 C_car.cpp; the PC's file is the one at 0x41bb50-0x42e23c, docs/game-files.md), in PS2's order: the force
// feedback's statics (PC only), the constructor, Init, the seats' places, the tables InitSystem loads, the seats'
// owners, the saved data and the tuning levels, the force feedback effects (PC only), the actor's life (GameInit, AI,
// Update and the cutscenes' replay of its state), the explosion and the resets, the hits and collisions, the vehicle's
// callbacks and the parts that fall off, the saved structure, the accessors, the car encyclopedia's models, the saved
// games and the cutscenes' records (PC only); CbEnumRoof last, C_actor::GetRecordRot's copy (C_actor.cpp) before it.
// Open: Update, IsPossibleColl and the callbacks.

#define GAME_WRECK_CACHE
#define GAME_S_VECTOR_NORMALIZE_STEPWISE
#define GAME_S_VECTOR_COLLISION_ZYX
#define GAME_S_VECTOR_NORMALIZE_YZX
#define GAME_S_VECTOR_MAGNITUDE_STEPWISE
#define GAME_S_VECTOR_ROW_LENGTH
#define GAME_I3D_FRAME_GETDIR_YZX
#include "vehicles/C_car.h"
#include "vc6_inlining.h"
#include "actors/C_animations.h"
#include "actors/C_crash_obj.h"
#include "actors/C_DropOut.h"
#include "actors/C_dyn_object.h"
#include "actors/C_human.h"
#include "actors/C_irenka.h"
#include "actors/C_PhThings.h"
#include "collision/g_colls.h"
#include "g_material.h"
#include "I3D_cache.h"
#include "input/C_ff_manager.h"
#include "mission/C_effects.h"
#include "mission/C_recorder.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "RamCompress.h"
#include "ui/g_indicators.h"
#include "ui/g_loadsave.h"
#include "vehicles/C_trf_c.h"
#include "vehicles/C_Vehicle.h"
#include "vehicles/VE_Debris.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rw_data.h"

// The sounds' priority of the car the player drives (I3D_sound::priority; the name is ours)
#define CAR_SOUND_PRIORITY_PLAYER 0x14
#define CAR_MAX_STEP 83                 // the longest step a tick takes, in ms (the names here are ours)
#define CAR_SEAT_INDEX 0xffff           // GetPlacementFromTCK's seat: the index in the low half,
#define CAR_SEAT_LOCAL 0x80000000       // the flag that keeps the place in the car's frame above

static I3DENUMRET __stdcall CbEnumRoof(I3D_frame *frm, uint user);

// The velocity the force feedback's impacts last saw (PC only, the name is ours): the file's first dynamic
// initializer constructs it
// GLOBAL: GAME 0x63d6a4
static S_vector ff_velocity(0.0f, 0.0f, 0.0f);

// The cars' force feedback effects (PC only, the names are ours): the effects' ids, which InitFFEffects creates in this
// order (the steering wheel's friction and spring, the collisions' square, the road's and the engine's sines), and
// the time since each was last set, in ms
// GLOBAL: GAME 0x6322b8
static int ff_tires = -1;
// GLOBAL: GAME 0x6322bc
static int ff_steering = -1;
// GLOBAL: GAME 0x6322c0
static int ff_impact = -1;
// GLOBAL: GAME 0x6322c4
static int ff_road = -1;
// GLOBAL: GAME 0x6322c8
static int ff_engine = -1;
// GLOBAL: GAME 0x6322cc
static uint ff_tires_time = 5000;
// GLOBAL: GAME 0x6322d0
static uint ff_steering_time = 5000;
// GLOBAL: GAME 0x6322d4
static uint ff_road_time = 5000;
// GLOBAL: GAME 0x6322d8
static uint ff_engine_time = 5000;

// Initialized data, in the order SetForceFeedback stores them
// GLOBAL: GAME 0x6322dc
float C_car::ff_volume = 1.0f;
// GLOBAL: GAME 0x6322e0
float C_car::ff_tire_grip = 1.0f;
// GLOBAL: GAME 0x6322e4
float C_car::ff_collisions = 1.0f;
// GLOBAL: GAME 0x6322e8
float C_car::ff_suspension = 1.0f;
// GLOBAL: GAME 0x6322ec
float C_car::ff_revs = 1.0f;

// The parts that fall off are kept for the car whose AI ran last, which AI points this at (the name is ours): Drop_Out
// adds to them while their recording flag is set
// GLOBAL: GAME 0x63d6b0
S_car_dropouts *car_dropouts;

// What the force feedback's effects were last set to (PC only, the names are ours: .bss follows them, tools/bsshash.py);
// SetOwner clears them for the player's car
// GLOBAL: GAME 0x63d6b4
static float ff_impact_force;
// GLOBAL: GAME 0x63d6b8
static float ff_tire_gain;
// GLOBAL: GAME 0x63d6bc
static float ff_steering_strength;
// GLOBAL: GAME 0x63d6c0
static float ff_steer_offset;

// GLOBAL: GAME 0x63d6c4
bool record_playing;

// A bool parameter's bits, the way I3DFloatAsInt gives a float's (I3d_common.h): the original stores the byte to a slot of its
// own for each call and pushes the whole dword. The name is ours.
inline uint I3DBoolAsInt(const bool &b)
{
    bool t = b;
    return *(uint *)&t;
}

// The cutscene and the menus' cars come without a type of their own: an actor of type ACTOR_CAR whose vehicle calls
// back with the car itself, its tank hit 5 to 9 times (PS2's order)
// FUNCTION: GAME 0x41bb80
C_car::C_car()
{
    type = ACTOR_CAR;
    callback_context = this;
    traffic_car = false;
    lane_change = false;
    memset(model_name, 0, sizeof(model_name));
    record_state = 0;
    record_broken_wheels = 0;
    police_model = false;
    cache_flags = 0;
    tank_hit_count = rand() % 5 + 5;
    temporary = false;
    death_fade_time = 0;
}

// Off the radar first
// FUNCTION: GAME 0x41bcb0
C_car::~C_car()
{
    mafiaIndicators.RadarRemoveCar(this);
}

// Takes the first frame (user points to a frame pointer); the linker folds it with C_Vehicle.cpp's copy
// FUNCTION: GAME 0x4d0ea0 FOLDED
static I3DENUMRET __stdcall CbEnumObj1(I3D_frame *frm, uint user)
{
    *(I3D_frame **)user = frm;
    return I3DENUMRET_OK;
}

// The car from its model: C_actor's and C_Vehicle's Init, the callbacks, the two AI points (the AI00 and AI01 dummies,
// taken out of the model), the seats (SM<n>* or LG<n>* dummies of the vehicle's seats, taken out too) with the places
// their getting-in animations lead to, the model's variant and name (the police's models are marked), and the fuel and
// tank dummies
// FUNCTION: GAME 0x41bd80
bool C_car::Init(I3D_frame *frm)
{
    shadow_frame = 0;
    if (C_actor::Init(frm)) {
        car_energy_params.z = 100.0f;
        car_energy_params.x = 27.7f;
        car_energy_params.y = 3.0f;
        car_absorb_pct = 10.0f;
        car_energy = 100.0f;
        car_energy_taken = false;
        if (C_Vehicle::Init(frm)) {
            SetCallbackACI(Actor_Col_Info);
            SetCallbackCC(Call_Collision);
            SetCallbackCC1(Call_Collision1);
            SetCallbackAF(Actor_Filter);
            SetCallbackWC(Was_Collision);
            SetCallbackPD(Prepare_DropOut);
            SetCallbackPDW(Prepare_DropOut_Wheel);
            SetCallbackBG(Break_Glass);
            SetCallbackWU(NULL);
            SetCallbackCFB(Collision_Filter_Body);
            SetCallbackCFW(Collision_Filter_Wheel);
            SetCallbackDVP(Deform_Vehicle_Part);
            SetCallbackVR(Vehicle_Repair);
            ai_point_front_world.Zero();
            ai_point_back_world.Zero();
            ai_point_front.Zero();
            ai_point_back.Zero();

            // The two marker slots are adjacent (0x41bedd and 0x41bf18). Keeping
            // them together also places the right and front seat flags at +0x12 and +0x13.
            I3D_frame *ai_frames[2];
            ai_frames[0] = ai_frames[1] = NULL;
            // STRING: GAME 0x632340
            model_frame->EnumFrames(CbEnumObj1, (uint)&ai_frames[0], ENUMF_DUMMY, "AI00");
            if ((init_flags & VEHINITF_NO_RUNNING_GEAR) || ai_frames[0]) {
                // STRING: GAME 0x632338
                model_frame->EnumFrames(CbEnumObj1, (uint)&ai_frames[1], ENUMF_DUMMY, "AI01");
                if ((init_flags & VEHINITF_NO_RUNNING_GEAR) || ai_frames[1]) {
                    if (ai_frames[0] && ai_frames[1]) {
                        ai_point_front = ai_frames[0]->GetPos() * body_frame->GetLocalMatrix();
                        ai_point_back = ai_frames[1]->GetPos() * body_frame->GetLocalMatrix();
                        ai_frames[0]->LinkTo(NULL, 0);
                        ((I3D_model *)model_frame)->DeleteFrame(ai_frames[0]);
                        ai_frames[1]->LinkTo(NULL, 0);
                        ((I3D_model *)model_frame)->DeleteFrame(ai_frames[1]);
                    }

                    S_INPOINT seat;
                    char name[0x80];
                    int i;
                    for (i = 0; i < seats.size(); i++) {
                        memset(&seat, 0, sizeof(seat));
                        // STRING: GAME 0x632330
                        sprintf(name, "SM%d*", i);
                        I3D_frame *f = frm->FindChildFrame(name, ENUMF_DUMMY | ENUMF_WILDMASK);
                        if (!f) {
                            // STRING: GAME 0x632328
                            sprintf(name, "LG%d*", i);
                            f = frm->FindChildFrame(name, ENUMF_DUMMY | ENUMF_WILDMASK);
                            seat.small_seat = false;
                        } else
                            seat.small_seat = true;
                        if (f) {
                            seat.occupied = true;
                            seat.pos = f->GetPos() * f->GetParent()->GetLocalMatrix();
                            f->LinkTo(NULL, 0);
                            ((I3D_model *)model_frame)->DeleteFrame(f);
                        } else {
                            seat.occupied = false;
                            seat.pos.x = 0.0f;
                            seat.pos.y = 0.0f;
                            seat.pos.z = 0.0f;
                        }
                        v_seats.push_back(seat);
                    }

                    i = v_seats.size();
                    if (i) {
                        do {
                            i--;
                            bool right, front, big, door_open;
                            if (GetSeatProperty(i, right, front, big, door_open)) {
                                int id = C_human::GetAnimIDForUseCar(right, front, big, door_open, false,
                                    seats.size() && !seats[0].door);
                                GetPlacementFromTCK(i | CAR_SEAT_LOCAL, id, v_seats[i].place_a, v_seats[i].place_b);
                            }
                        } while (i);
                    }

                    char buf[MAX_PATH];
                    strcpy(buf, ((I3D_model *)frm)->GetFileName());
                    color = atoi(buf + strlen(buf) - 5);
                    buf[strlen(buf) - 6] = 0;
                    for (i = strlen(buf); i > 0; i--) {
                        if (buf[i] == '\\')
                            break;
                    }
                    strcpy(model_name, &buf[i + 1]);
                    strupr(model_name);
                    // STRING: GAME 0x632320
                    if (!strcmp(model_name, "POLCAD") ||
                        // STRING: GAME 0x632318
                        !strcmp(model_name, "POLI") ||
                        // STRING: GAME 0x63230c
                        !strcmp(model_name, "POLIMFOR") ||
                        // STRING: GAME 0x632300
                        !strcmp(model_name, "POLIMTUD"))
                        police_model = true;

                    // STRING: GAME 0x6322f8
                    sprintf(name, "FUEL");
                    fuel_pos.x = 0.0f;
                    fuel_pos.y = 0.0f;
                    fuel_pos.z = 0.0f;
                    I3D_frame *fuel = frm->FindChildFrame(name, ENUMF_DUMMY);
                    if (fuel) {
                        fuel_pos = fuel->GetPos();
                        fuel->LinkTo(NULL, 0);
                        ((I3D_model *)model_frame)->DeleteFrame(fuel);
                    }
                    // STRING: GAME 0x6322f0
                    sprintf(name, "TANK");
                    tank_pos.Zero();
                    tank_radius = 0.0f;
                    I3D_frame *tank = frm->FindChildFrame(name, ENUMF_DUMMY);
                    if (tank) {
                        tank_pos = tank->GetPos();
                        I3D_bbox bb = ((I3D_dummy *)tank)->bbox;
                        tank_radius = fabs(bb.max.y - bb.min.y) * 0.5;
                        S_vector scale = tank->GetWorldScale();
                        tank_radius = scale.y * tank_radius;
                        tank->LinkTo(NULL, 0);
                        ((I3D_model *)model_frame)->DeleteFrame(tank);
                    }
                    return true;
                }
            }
        }
    }
    return false;
}

// The place a getting-in animation starts at, relative to the seat: the animation's track (a .tck of the animation's
// name) gives the move and the direction, the seat's place is added and, with no flag in the seat's upper half,
// both are turned into the world by the car's matrix (PS2 name; the seat's flag is ours)
// FUNCTION: GAME 0x41c550
bool C_car::GetPlacementFromTCK(int seat, int anim, S_vector &pos, S_vector &dir)
{
    if (!v_seats[seat & CAR_SEAT_INDEX].occupied)
        return false;
    int i = GetAnimIndex(anim);
    if (i < 0)
        return false;
    char name[0x80];
    strcpy(name, _anim_info_[i].name);
    char *ext = strrchr(name, '.');
    if (ext)
        *ext = 0;
    strcat(name, ".tck");
    C_animations_machine_de_luxe::GetPlacementFromTCK(name, pos, dir);
    pos += v_seats[seat & CAR_SEAT_INDEX].pos;
    if (!(seat & ~CAR_SEAT_INDEX)) {
        pos *= model_matrix;
        S_matrix m = model_matrix;
        m(3).x = m(3).y = m(3).z = 0.0f;
        dir *= m;
    }
    return true;
}

// A place by the seat and its direction (PS2 name and parameters), false for a seat the car hasn't, or with
// only_free (the last parameter) for one that has an owner
// FUNCTION: GAME 0x41c680
bool C_car::GetPlacementFromTCK1(int seat, S_vector &pos, S_vector &dir, bool only_free)
{
    if (seat < 0 || seat >= v_seats.size() || !v_seats[seat].occupied)
        return false;
    if (only_free && v_seats[seat].owner)
        return false;
    pos = v_seats[seat].place_a * model_matrix;
    S_matrix m = model_matrix;
    m(3).x = m(3).y = m(3).z = 0.0f;
    dir = v_seats[seat].place_b * m;
    return true;
}

// The seat whose using objects the object is (PS2 name), -1 for none
// FUNCTION: GAME 0x41c790
int C_car::GetUSindex(const C_using_object::S_using_object *obj)
{
    int i = v_seats.size();
    while (i) {
        i--;
        if (obj == &v_seats[i].using_object || obj == &v_seats[i].using_object_2)
            return i;
    }
    return i - 1;   // always -1, but the original's code computes it
}

// Materials 1 to 4 (asphalt, paving, pavement, concrete), 9, 10 and 38 (rock, rails and brick wall) get the two flags.
// Without the table (InitSystem runs before G_LoadSaveClass::Init loads it) one default material.
// FUNCTION: GAME 0x41c7f0
bool C_car::LoadMaterials()
{
    std::vector<S_VEH_MATERIAL> materials;
    if (numOfMaterials < 1) {
        S_VEH_MATERIAL m;
        memset(&m, 0, sizeof(m));
        m.id = 0;
        m.friction = .35f;
        m.bounce = 1.0f;
        m.bump_flat_max = 100.0f;
        m.bump_flat_min = 100.0f;
        m.bump_len_max = 100.0f;
        m.bump_len_min = 100.0f;
        m.bump_height_max = 0.0f;
        m.wheel_fast_particle = 0;
        m.wheel_particle = 0;
        m.body_particle = 0;
        materials.push_back(m);
    } else {
        for (int i = 0; i < numOfMaterials; i++) {
            S_VEH_MATERIAL m;
            memset(&m, 0, sizeof(m));
            m.id = i;
            m.friction = materialList[i].friction;
            m.bounce = materialList[i].bounce;
            m.bump_flat_max = materialList[i].bump_flat_max;
            m.bump_flat_min = materialList[i].bump_flat_min;
            m.bump_len_max = materialList[i].bump_len_max;
            m.bump_len_min = materialList[i].bump_len_min;
            m.bump_height_max = materialList[i].bump_height_max;
            m.wheel_fast_particle = materialList[i].wheel_fast_particle;
            m.wheel_particle = materialList[i].wheel_particle;
            m.body_particle = materialList[i].body_particle;
            if (m.friction < 0.0f)
                m.friction = 0.0f;
            else if (m.friction > 1.0f)
                m.friction = 1.0f;
            if (m.bounce < 1.0f)
                m.bounce = 1.0f;
            else if (m.bounce > 2.0f)
                m.bounce = 2.0f;
            if (m.bump_flat_min > m.bump_flat_max)
                m.bump_flat_min = m.bump_flat_max;
            if (m.bump_len_min > m.bump_len_max)
                m.bump_len_min = m.bump_len_max;
            if (m.bump_height_max < 0.0f)
                m.bump_height_max = 0.0f;
            else if (m.bump_height_max > .2f)
                m.bump_height_max = .2f;
            if (i > 0 && i < 5 || i == 9 || i == 10 || i == 38) {
                m.has_skid_sound = true;
                m.has_slaifs = true;
            }
            materials.push_back(m);
        }
    }
    C_Vehicle::SetVehicleMaterials(&materials);
    materials.clear();
    return true;
}

// An emitter of each table entry's model, linked to the scene's primary sector with the entry's parameters. An entry
// whose model doesn't load still gets its place, without an emitter. The model cache's Open is inlined, as in the
// original (I3D_cache.h). PP_DIR_RND gets the float converted to an integer, where the emitter takes a float's bits.
// Open: the original gives each float parameter's copy a stack slot of its own (frame 0xc4, ours 0x88), as compiler
// temporaries get, where ours share one; the registers differ with it, and the child and no-children failures share
// their emitter's release with the outer one's in the original.
// FUNCTION: GAME 0x41ca80
bool C_car::LoadParticles()
{
    std::vector<S_VEH_PARTICLE> particles;
    if (numOfGameParticles < 1) {
        S_VEH_PARTICLE p;
        memset(&p, 0, sizeof(p));
        particles.insert(particles.end(), p);
    } else {
        for (uint i = 0; i < numOfGameParticles; i++) {
            S_VEH_PARTICLE p;
            memset(&p, 0, sizeof(p));
            p.emitor = (I3D_emitor *)driver->CreateFrame(FRAME_EMITOR);
            I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
            if (model && p.emitor) {
                if (model_cache.Open(model, gameParticleTable[i].name, 0, NULL, NULL, NULL) == I3D_OK) {
                    if (model->NumChildren()) {
                        I3D_frame *frm = model->GetChild(0);
                        if (frm && frm->GetType() == FRAME_VISUAL) {
                            p.emitor->Duplicate(frm);
                            // STRING: GAME 0x632348
                            p.emitor->SetName("Car_particle");
                            p.emitor->LinkTo(C_Vehicle::scene->GetPrimarySector(), 0);
                            p.emitor->SetScale(S_vector(1.0f, 1.0f, 1.0f));
                            p.emitor->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
                            p.emitor->Update();
                            p.emitor->Reset();
                            p.emitor->SetParam(PP_MAX_PARTICLES, gameParticleTable[i].max_particles);
                            p.emitor->SetParam(PP_FLAGS, gameParticleTable[i].flags);
                            p.emitor->SetParam(PP_EMIT_TIME, gameParticleTable[i].emit_time);
                            p.emitor->SetParam(PP_EMIT_TIME_RND, gameParticleTable[i].emit_time_rnd);
                            p.emitor->SetParam(PP_LIFE_TIME, gameParticleTable[i].life_time);
                            p.emitor->SetParam(PP_LIFE_TIME_RND, gameParticleTable[i].life_time_rnd);
                            p.emitor->SetParam(PP_GROW_1, I3DFloatAsInt(gameParticleTable[i].grow_1));
                            p.emitor->SetParam(PP_GROW_2, I3DFloatAsInt(gameParticleTable[i].grow_2));
                            p.emitor->SetParam(PP_SCALE, I3DFloatAsInt(gameParticleTable[i].scale));
                            p.emitor->SetParam(PP_FADE_IN, I3DFloatAsInt(gameParticleTable[i].fade_in));
                            p.emitor->SetParam(PP_FADE_OUT, I3DFloatAsInt(gameParticleTable[i].fade_out));
                            p.emitor->SetParam(PP_POS_RND, I3DFloatAsInt(gameParticleTable[i].pos_rnd));
                            p.emitor->SetParam(PP_DIR_RND, gameParticleTable[i].dir_rnd);
                            p.emitor->SetParam(PP_VELOCITY_X, I3DFloatAsInt(gameParticleTable[i].velocity[0]));
                            p.emitor->SetParam(PP_VELOCITY_Y, I3DFloatAsInt(gameParticleTable[i].velocity[1]));
                            p.emitor->SetParam(PP_VELOCITY_Z, I3DFloatAsInt(gameParticleTable[i].velocity[2]));
                            p.emitor->SetParam(PP_VELOCITY_WORLD, I3DBoolAsInt(true));
                            p.velocity = S_vector(gameParticleTable[i].velocity[0], gameParticleTable[i].velocity[1],
                                gameParticleTable[i].velocity[2]);
                            p.emitor->SetParam(PP_VELOCITY_END_X, I3DFloatAsInt(gameParticleTable[i].velocity_end[0]));
                            p.emitor->SetParam(PP_VELOCITY_END_Y, I3DFloatAsInt(gameParticleTable[i].velocity_end[1]));
                            p.emitor->SetParam(PP_VELOCITY_END_Z, I3DFloatAsInt(gameParticleTable[i].velocity_end[2]));
                            p.emitor->SetParam(PP_VELOCITY_END_WORLD, I3DBoolAsInt(true));
                            p.velocity_end = S_vector(gameParticleTable[i].velocity_end[0],
                                gameParticleTable[i].velocity_end[1], gameParticleTable[i].velocity_end[2]);
                            p.emitor->SetParam(PP_ROT_SPEED_1, I3DFloatAsInt(gameParticleTable[i].rot_speed_1));
                            p.emitor->SetParam(PP_ROT_SPEED_2, I3DFloatAsInt(gameParticleTable[i].rot_speed_2));
                            p.emitor->SetParam(PP_DIR_TIME, gameParticleTable[i].dir_time);
                            p.emitor->SetParam(PP_DIR_TIME_RND, gameParticleTable[i].dir_time_rnd);
                            p.emitor->SetParam(PP_DIR_TIME_STRAY, I3DFloatAsInt(gameParticleTable[i].dir_time_stray));
                            p.emitor->SetParam(PP_COLOR, (uint)gameParticleTable[i].color);
                            p.emitor->SetParam(PP_COLOR_END, (uint)gameParticleTable[i].color_end);
                            p.emitor->Update();
                            model->Release();
                        } else {
                            model->Release();
                            p.emitor->Release();
                            p.emitor = NULL;
                        }
                    } else {
                        model->Release();
                        p.emitor->Release();
                        p.emitor = NULL;
                    }
                } else {
                    model->Release();
                    p.emitor->Release();
                    p.emitor = NULL;
                }
            } else {
                if (model)
                    model->Release();
                if (p.emitor) {
                    p.emitor->Release();
                    p.emitor = NULL;
                }
            }
            particles.insert(particles.end(), p);
        }
    }
    C_Vehicle::SetParticles(&particles);
    particles.clear();
    return true;
}

// Version 1. Each tyre has its size (skipped), name, id and surfaces, each surface its material and its curves' size;
// C_Vehicle copies the tyres, so the loaded ones are freed again. buffer is never set: each exit deletes it, NULL, and
// each surface's data copies none of it (PS2's memcpy(data, NULL, 0); VC6 leaves the setup's xor esi, esi and xor ecx,
// ecx of the inlined copy).
// FUNCTION: GAME 0x41d480
bool C_car::LoadTyres()
{
    std::vector<S_TYRE> tyres;
    char *buffer = NULL;
    C_Vehicle::SetTyres(&tyres);
    // STRING: GAME 0x632358
    int h = dtaOpen("tables\\tyres.bin", false);
    if (h == DTA_INVALID_HANDLE) {
        delete[] buffer;
        return false;
    }
    int version;
    dtaRead(h, &version, 4);
    if (version != 1) {
        dtaClose(h);
        delete[] buffer;
        return false;
    }
    int num_tyres;
    dtaRead(h, &num_tyres, 4);
    while (num_tyres--) {
        S_TYRE tyre;
        memset(&tyre, 0, sizeof(tyre));
        dtaRead(h, &version, 4);
        dtaRead(h, tyre.name, sizeof(tyre.name));
        dtaRead(h, &tyre.id, 4);
        int num_srfc;
        dtaRead(h, &num_srfc, 4);
        while (num_srfc--) {
            S_SRFC srfc;
            memset(&srfc, 0, sizeof(srfc));
            if (!tyre.surfaces)
                tyre.surfaces = new std::vector<S_SRFC>;
            dtaRead(h, &srfc.material, 4);
            int size;
            dtaRead(h, &size, 4);
            char *data = new char[size];
            if (!data) {
                delete[] buffer;
                return false;
            }
            memcpy(data, buffer, 0);
            dtaRead(h, data, size);
            ConvertTyres((S_TSRFC *)data, &srfc);
            tyre.surfaces->push_back(srfc);
            delete[] data;
        }
        tyres.push_back(tyre);
    }
    dtaClose(h);
    delete[] buffer;
    C_Vehicle::SetTyres(&tyres);
    num_tyres = tyres.size();
    while (num_tyres--) {
        if (tyres[num_tyres].surfaces)
            delete tyres[num_tyres].surfaces;
    }
    tyres.clear();
    return true;
}

// The curves' first values times 1000, their angles in radians, and their ranges
// FUNCTION: GAME 0x41d770
void C_car::ConvertTyres(S_TSRFC *src, S_SRFC *dst)
{
    dst->curve[0].grip_max = src->curve[0].grip_max * 1000.0f;
    dst->curve[0].angle = src->curve[0].angle * 3.14159f / 180.0f;
    dst->curve[0].skid_factor = src->curve[0].skid_factor;
    dst->curve[0].spin_speed = src->curve[0].spin_speed;
    dst->curve[0].grip_long_min = src->curve[0].min_1;
    dst->curve[0].grip_long_max = src->curve[0].max_1;
    dst->curve[0].grip_long_range = dst->curve[0].grip_long_max - dst->curve[0].grip_long_min;
    dst->curve[0].grip_lat_min = src->curve[0].min_2;
    dst->curve[0].grip_lat_max = src->curve[0].max_2;
    dst->curve[0].grip_lat_range = dst->curve[0].grip_lat_max - dst->curve[0].grip_lat_min;
    dst->curve[0].rolling_friction = src->curve[0].rolling_friction;
    dst->curve[1].grip_max = src->curve[1].grip_max * 1000.0f;
    dst->curve[1].angle = src->curve[1].angle * 3.14159f / 180.0f;
    dst->curve[1].skid_factor = src->curve[1].skid_factor;
    dst->curve[1].spin_speed = src->curve[1].spin_speed;
    dst->curve[1].grip_long_min = src->curve[1].min_1;
    dst->curve[1].grip_long_max = src->curve[1].max_1;
    dst->curve[1].grip_long_range = dst->curve[1].grip_long_max - dst->curve[1].grip_long_min;
    dst->curve[1].grip_lat_min = src->curve[1].min_2;
    dst->curve[1].grip_lat_max = src->curve[1].max_2;
    dst->curve[1].grip_lat_range = dst->curve[1].grip_lat_max - dst->curve[1].grip_lat_min;
    dst->curve[1].rolling_friction = src->curve[1].rolling_friction;
}

__forceinline void C_car::SetEngineSoundPriority(uint priority)
{
    I3D_sound **obj;
    int i;
    for (i = 5, obj = engine_snd_1_a; i--; obj++)
        if (*obj != NULL)
            (*obj)->priority = priority;
    for (i = 5, obj = engine_snd_2_a; i--; obj++)
        if (*obj != NULL)
            (*obj)->priority = priority;
    for (i = 5, obj = engine_snd_reverse_a; i--; obj++)
        if (*obj != NULL)
            (*obj)->priority = priority;
    if (idle_snd_a)
        idle_snd_a->priority = priority;
}

// The actor into a seat, NULL to empty it (PS2 name and parameters; the names are ours): false for a seat the car
// hasn't, or for a taken one. The driver's seat makes the car a driven one (the player's gets the sounds' priority
// and the force feedback's effects running), a front seat the pedestrians' get-in action, the first two seats
// the using objects the player can reach the car through
// FUNCTION: GAME 0x41d810
bool C_car::SetOwner(C_actor *act, int seat, float mass)
{
    if (seat < 0 || seat >= v_seats.size() || !v_seats[seat].occupied || (act && v_seats[seat].owner))
        return false;

    // Keep the mass change separate. VC6 then places the passenger exit after
    // both driver paths, starting at 0x41db3f.
    if (act)
        SetSeatMass(seat, mass);
    else
        SetSeatMass(seat, 0.0f);

    if (act) {
        if (seat == 0) {
            has_driver = true;
            if (act == act_mission->GetGame()->GetPlayer()) {
                ff_impact_force = 0;
                ff_tire_gain = 0;
                ff_steering_strength = 0;
                ff_steer_offset = 0;
                driven_by_player = true;
                SetEngineSoundPriority(CAR_SOUND_PRIORITY_PLAYER);
            } else {
                // The NPC branch clears the flag after the last priority store (0x41dabb).
                SetEngineSoundPriority(0);
                driven_by_player = false;
            }
        }
        v_seats[seat].using_object.item.ammo_loaded = USING_ACTION_HIJACK_CAR;
        if (seat < 2 && v_seats.size() > 1 && v_seats[1].occupied)
            act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
    } else {
        if (seat == 0) {
            if (v_seats[0].owner && driven_by_player) {
                ff_manager.Stop(ff_tires);
                ff_manager.Stop(ff_steering);
                ff_manager.Stop(ff_road);
                ff_manager.Stop(ff_impact);
                ff_manager.Stop(ff_engine);
            }
            driven_by_player = false;
            has_driver = false;
            driver_killed = false;
            horn = false;
            v_seats[0].using_object.item.ammo_loaded = USING_ACTION_GET_IN_FRONT;
            SetEngineSoundPriority(0);
        } else {
            if (seat > 1)
                v_seats[seat].using_object.item.ammo_loaded = USING_ACTION_GET_IN_BACK;
            else
                v_seats[seat].using_object.item.ammo_loaded = USING_ACTION_GET_IN_FRONT;
        }
        if (seat < 2 && v_seats.size() > 1 && v_seats[1].occupied && !(seats[0].mass > 0.0f) &&
            !(seats[1].mass > 0.0f) && !enter_protected && (enter_protect & 2)) {
            act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[1].using_object_2);
        }
    }

    v_seats[seat].owner = (C_human *)act;
    SetActState(ACTSTATE_ACTIVE);
    wake_request = true;
    return true;
}


// False for a seat the car hasn't (PS2 name; the bools' meanings aren't known, the last opens the door in
// C_human::Movement)
// FUNCTION: GAME 0x41dc30
bool C_car::GetSeatProperty(int seat, bool &b1, bool &b2, bool &b3, bool &b4)
{
    if (seat < 0 || seat >= v_seats.size() || !v_seats[seat].occupied)
        return false;
    if (seats[seat].pos.x > 0.0f)
        b1 = true;
    else
        b1 = false;
    b3 = !v_seats[seat].small_seat;
    b2 = true;
    b4 = false;
    S_DOOR *door = seats[seat].door;
    if (door) {
        S_vector dir = door->frame->GetDir();
        if (dir.z < 0.0f || (door->flags & DOORF_I))
            b2 = false;
        if (door->angle > 0.0f)
            b4 = true;
    }
    return true;
}

// The human in a seat (PS2 name), NULL for none
// FUNCTION: GAME 0x41dec0
C_human *C_car::GetOwner(int seat)
{
    if (seat >= 0 && seat < v_seats.size() && v_seats[seat].occupied)
        return v_seats[seat].owner;
    return NULL;
}

// PS2 name and parameter
// FUNCTION: GAME 0x41df20
void C_car::SetDriver(bool driver)
{
    has_driver = driver;
}

// Another car's init copied over (InitCar): the actor's data first, then the car's init through GetInit
// FUNCTION: GAME 0x41df30
void C_car::DuplicateFrom(C_actor *act)
{
    S_CARINIT init;
    if (act->GetType() == ACTOR_CAR)
    {
        C_actor::DuplicateFrom(act);
        ((C_car *)act)->GetInit(&init);
        InitCar(&init, 0);
    }
}

// Version 1, the compressed saved structure's size and bytes (PS2's the same, PS2's structure is larger). The
// structure isn't freed again, nor on the failures
// FUNCTION: GAME 0x41df80
bool C_car::SaveData(C_chunk *chunk)
{
    void *data = NULL;
    uint size = 0;
    int version = 1;
    STCars *save = (STCars *)new char[CAR_SAVE_SIZE];
    if (!save)
        return false;
    WriteSaveStruct(save, &init, false);
    if (!Compress(save, CAR_SAVE_SIZE, &data, &size, false))
        return false;
    chunk->Write(&version, sizeof(version));
    chunk->Write(&size, sizeof(size));
    chunk->Write(data, size);
    delete[] data;
    return true;
}

// What SaveData wrote: the version (1), the compressed size and the compressed structure, which goes through the
// init to InitCar
// FUNCTION: GAME 0x41e070
bool C_car::LoadData(C_chunk *chunk)
{
    S_CARINIT car_init;
    void *data = NULL;
    uint size = 0;
    int version;
    chunk->Read(&version, sizeof(version));
    if (version != 1)
        return false;
    chunk->Read(&size, sizeof(size));
    char *buffer = new char[size];
    if (!buffer)
        return false;
    chunk->Read(buffer, size);
    if (!Compress(buffer, size, &data, &size, true))
    {
        delete[] buffer;
        return false;
    }
    delete[] buffer;
    ReadSaveStruct((STCars *)data, &car_init, false);
    delete[] data;
    InitCar(&car_init, 0);
    return true;
}

// Version 1 of tables\vehicles.bin: each car has its size, name and levels, each level its size and saved structure.
// Read the levels of every record matching the model's name, skipping the others. The version and each record's
// size use the same local at 0x41e2df and 0x41e32d. buffer is never set, as in LoadTyres.
// FUNCTION: GAME 0x41e270
bool C_car::LoadLevelTables()
{
    char *buffer = NULL;
    v_levels.clear();
    // STRING: GAME 0x63236c
    int h = dtaOpen("tables\\vehicles.bin", false);
    if (h == DTA_INVALID_HANDLE)
    {
        delete[] buffer;
        return false;
    }
    int version_or_size;
    dtaRead(h, &version_or_size, 4);
    if (version_or_size != 1)
    {
        dtaClose(h);
        delete[] buffer;
        return false;
    }
    int num_cars;
    dtaRead(h, &num_cars, 4);
    while (num_cars--)
    {
        dtaRead(h, &version_or_size, 4);
        char name[32];
        dtaRead(h, name, sizeof(name));
        strupr(name);
        if (strcmp(name, model_name) == 0)
        {
            int num_levels;
            dtaRead(h, &num_levels, 4);
            while (num_levels--)
            {
                int size;
                dtaRead(h, &size, 4);
                char *data = new char[size];
                if (!data)
                {
                    // The PC allocation failure jumps to 0x41e2f9, past dtaClose.
                    // Keep the handle cleanup in builds outside the VC6 match.
#if !defined(_MSC_VER) || _MSC_VER != 1200
                    dtaClose(h);
#endif
                    delete[] buffer;
                    return false;
                }
#if defined(_MSC_VER) && _MSC_VER == 1200
                // The same empty copy as in LoadTyres. VC6 just clears ECX and ESI here.
                memcpy(data, buffer, 0);
#endif
                dtaRead(h, data, size);
                S_CARINIT car_init;
                ReadSaveStruct((STCars *)data, &car_init, false);
                S_CARINIT_CAR level;
                level.init = car_init;
                memcpy(&level.tuning, &car_energy_params, sizeof(level.tuning));
                v_levels.push_back(level);
                delete[] data;
            }
        }
        else
            dtaSeek(h, version_or_size - sizeof(name), SEEK_CUR);
    }
    dtaClose(h);
    delete[] buffer;
    return true;
}

// The car set upright on the ground below it, then reset (PS2 name; the scripts' CAR_REPAIR passes true). A line from
// a metre above the car down 200, else from 1000 down 2000, finds the ground and its normal; the direction is made
// perpendicular to it
// FUNCTION: GAME 0x41e690
void C_car::_RepairPosition(bool repair)
{
    S_vector normal(0.0f, 1.0f, 0.0f);
    S_vector hit = pos;
    S_vector from = world_pos;
    from.y += 1.0f;
    if (!gifCollision.TestLineV(from, S_vector(0.0f, -200.0f, 0.0f), &hit, &normal, COLF_ALL, 0))
    {
        from.y = 1000.0f;
        gifCollision.TestLineV(from, S_vector(0.0f, -2000.0f, 0.0f), &hit, &normal, COLF_ALL, 0);
    }
    dir = normal.Cross(dir).Cross(normal);
    dir.Normalize();
    model_frame->SetDir1(dir, normal);
    model_frame->SetPos(S_vector(hit.x, hit.y + 0.3f, hit.z));
    model_frame->Update();
    C_Vehicle::Deactivate(0);
    Reset(0.0f, repair);
    SetEngineOn(true, true);
}

// FUNCTION: GAME 0x41e9b0
void C_car::SetTrafficCar(bool on)
{
    traffic_car = on;
}

// The number of tuning levels the car has (PS2 name)
// FUNCTION: GAME 0x41e9c0
int C_car::GetLevelsCount()
{
    return v_levels.size();
}

// FUNCTION: GAME 0x41e9f0
int C_car::GetActualLevel()
{
    return actual_level;
}

// The level's init into the vehicle: false for a level the car hasn't, or where InitCar fails
// FUNCTION: GAME 0x41ea00
bool C_car::SetActualLevel(int level)
{
    if (v_levels.size() <= level)
        return false;
    DeleteSoundsFromSectors();
    v_levels[level].init.moment_at_idle = moment_peak - 1.0f;
    if (!InitCar(&v_levels[level].init, INITCARF_SOUNDS))
    {
        AddSoundsToSectors();
        return false;
    }
    AddSoundsToSectors();
    float keep = car_energy;
    S_CARINIT_CAR::S_tuning &t = v_levels[level].tuning;
    memcpy(&car_energy_params, &t, sizeof(t));
    car_energy = keep;
    first_gear_accel = gear_ratios[1] * moment_peak / (mass * drive_wheel_radius);
    actual_level = level;
    return true;
}

// The cars' effects (the ids' names are ours): the friction and the spring of the steering wheel, the collisions',
// the suspension's and the engine's shakes
// FUNCTION: GAME 0x41eb00
void C_car::InitFFEffects()
{
    S_condition condition[2];
    ff_tires = ff_manager.CreateEffect(FF_FRICTION, 0.0f, 0, 1.0f, 10, false);
    memset(condition, 0, sizeof(condition));
    condition[0].neg_coeff = 0.0f;
    condition[0].pos_coeff = 0.0f;
    ff_manager.SetCondition(ff_tires, &condition[0], &condition[1]);
    ff_steering = ff_manager.CreateEffect(FF_SPRING, 0.0f, 0, 1.0f, 300, false);
    memset(condition, 0, sizeof(condition));
    condition[0].neg_coeff = 0.0f;
    condition[0].pos_coeff = 0.0f;
    ff_manager.SetCondition(ff_steering, &condition[0], &condition[1]);
    ff_impact = ff_manager.CreateEffect(FF_SQUARE, PI / 2, 300000, 1.0f, 201, false);
    ff_manager.SetPeriodicForce(ff_impact, 1.0f, 0.0f, 0, 90000);
    ff_manager.SetGain(ff_impact, 0.0f);
    ff_road = ff_manager.CreateEffect(FF_SINE, PI / 2, 0, 1.0f, 200, false);
    ff_manager.SetPeriodicForce(ff_road, 1.0f, 0.0f, 0, 100000);
    ff_manager.SetGain(ff_road, 0.0f);
    ff_engine = ff_manager.CreateEffect(FF_SINE, PI / 2, 0, 1.0f, 0, false);
    ff_manager.SetPeriodicForce(ff_engine, 1.0f, 0.0f, 0, 140000);
    ff_manager.SetGain(ff_engine, 0.0f);
}

// FUNCTION: GAME 0x41eca0
void C_car::DoneFFEffects()
{
    ff_manager.DeleteEffect(ff_tires);
    ff_manager.DeleteEffect(ff_steering);
    ff_manager.DeleteEffect(ff_impact);
    ff_manager.DeleteEffect(ff_road);
    ff_manager.DeleteEffect(ff_engine);
}

// The car taken into the game: the seats' using objects (the front seats' "Get in the front", the others' "back", the
// driver's as the driver) at the seat's side, the tuning level, the lights off, the shadow's box and the counters
// cleared
// FUNCTION: GAME 0x41ed00
void C_car::GameInit()
{
    int i;
    EnableSounds(false);
    C_actor::GameInit();
    actual_level = -1;
    LoadLevelTables();
    shadow_on = false;
    in_water = false;
    driver_killed = false;
    driver_killed_steer = (rand() % 200 - 100) * 0.01f;
    seat_objects = 0;
    for (i = 0; i < v_seats.size(); i++)
    {
        memset(&v_seats[i].using_object, 0, sizeof(C_using_object::S_using_object));
        v_seats[i].using_object.radius_sq = 0.6f;
        v_seats[i].using_object.matrix = &model_matrix;
        v_seats[i].using_object.flags = 0;
        v_seats[i].using_object.frame = NULL;
        v_seats[i].using_object.actor = this;
        v_seats[i].using_object.item.id = GAMEITEM_SPECIAL_ACTION;
        v_seats[i].using_object.item.using_object = &v_seats[i].using_object;
        if (i < 2)
            v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_FRONT;
        else
            v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_BACK;
        if (v_seats[i].occupied)
        {
            v_seats[i].using_object.pos = seats[i].pos;
            if (v_seats[i].using_object.pos.x > 0.0f)
                v_seats[i].using_object.pos.x += GetVehicleSize(false).x - GetVehiclePivotPos(false).x -
                    v_seats[i].using_object.pos.x - 0.05f;
            else
                v_seats[i].using_object.pos.x -= v_seats[i].using_object.pos.x +
                    GetVehiclePivotPos(false).x + 0.05f;
            v_seats[i].using_object.pos.y += 0.5f;
            seat_objects |= 1 << i;
            act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[i].using_object);
            v_seats[i].using_object_2 = v_seats[i].using_object;
            v_seats[i].using_object_2.item.ammo_loaded = USING_ACTION_GET_IN_AS_DRIVER;
            v_seats[i].using_object_2.item.using_object = &v_seats[i].using_object_2;
            if (i == 1)
                act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[1].using_object_2);
        }
        if (i > 1)
            SetMaxDoorAngle(i, 1.54f);
    }
    enter_protect = -1;
    // PS2's second branch tests a flag the PC doesn't have (PS2 0x248d): both take the first level
    if (traffic_car)
        SetActualLevel(0);
    else
        SetActualLevel(0);
    driver_power_coeff = slope_power_coeff = 1.0f;
    first_gear_accel = gear_ratios[1] * moment_peak / (mass * drive_wheel_radius);
    model_pos = pos;
    model_dir = dir;
    // Through a C_Vehicle pointer, as the original's code goes (the members straight give another code)
    C_Vehicle *veh = this;
    veh->SetAnalogSteer(false);
    veh->SetAnalogPower(false);
    veh->SetAnalogBrake(false);
    veh->SetAnalogClutch(false);
    C_Vehicle::GameInit();
    SetFuel(1000.0f);
    SetIndicatorAuto(true);
    SetBrakeLightAuto(true);
    SetReverseLightAuto(true);
    SetLight(false);
    SetLightL(false);
    SetLightR(false);
    SetIndicatorL(false);
    SetIndicatorR(false);
    SetProjectorSize(-1, S_vector(15.0f, 15.0f, 15.0f));
    if (act_mission->GetGame()->IsNightMission())
        SetProjectors(VLIGHT_PROJECTORS);
    else
        SetProjectors(0);
    i = v_seats.size();
    while (i--)
    {
        v_seats[i].owner = NULL;
        v_seats[i].damage = 0;
    }
    shadow_frame = NULL;
    I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    if (model)
    {
        // STRING: GAME 0x632388
        if (model_cache.Open(model, "cars low shadow.I3D", 0, NULL, NULL, NULL) == I3D_OK)
        {
            // STRING: GAME 0x632380
            shadow_frame = model->FindChildFrame("Box01", ENUMF_VISUAL);
            if (shadow_frame)
            {
                shadow_frame->LinkTo(scene->GetPrimarySector(), 0);
                shadow_frame->m_RefCount++;
                shadow_frame->SetOn(false);
                shadow_frame->SetScale(S_vector(vehicle_size.x, 1.0f, vehicle_size.z));
                shadow_frame->Update();
                model->DeleteFrame(shadow_frame);
                model->Release();
            }
            else
                model->Release();
        }
        else
            model->Release();
    }
    hit_front_static = false;
    hit_rear_static = false;
    hit_front = false;
    hit_rear = false;
    destroy_motor = false;
    destroy_motor_braking = false;
    dead = false;
    explosion_pending = false;
    explosion_time = 0;
    locks = 0;
    tank_hits_left = tank_hit_count;
    reset_at_rest = true;
    police_watched = false;
    enter_protected = false;
    illegal_path = false;
    break_motor = false;
    ShadowCarOn(true);
    dropouts.items.clear();
    dropouts.recording = (act_flags & ACTF_CUTSCENE_RECORDED) ? true : false;
    SetShadowsToMe(false);
    DebustizeFrame(model_frame);
    model_frame->Update();
    scene->SetFrameSectorPos(model_frame, model_frame->GetWorldPos() + S_vector(0.0f, 1.0f, 0.0f));
    car_energy = car_energy_params.z;
    prev_pos = pos;
    must_steal = false;
    police_car = false;
    mafia_driven = false;
    show_damage = false;
    record_state = 0;
    record_broken_wheels = 0;
    invisible = false;
    door_lock_time = 0;
    door_locked = false;
    give_way = false;
    axis = 0;
    unbreakable = 0;
    main_lights_manual = false;
    collision_actor = NULL;
    max_cut_time = 1000.0f;
    step_scale = 1.0f;
    show_energy = 3;
    i = seats.size();
    while (i--)
    {
        OpenDoor(i, 0.0f, true);
        SetSpeedDoorOpen(i, 2.0f);
    }
    entry_pos = S_vector(0.0f, -900000.0f, 0.0f);
    shot_forwarded = false;
    replaced_by_wreck = false;
    parking_time = 0;
    explosion_delay = 0;
    maslovka_handled = false;
    cache_flags = 0;
    break_motor_period = 0;
    break_motor_timer = 0;
    break_motor_running = false;
    collision_timer = 1000;
    lane_change = false;
    record_playing = false;
    no_projector_lights = false;
    death_fade_time = 0;
    in_tunnel = false;
    odometer = (uint)(rand() * 150 + 251000);
    mafia_car = false;
    driven_by_player = false;
    quiet_timer = 0;
    hidden_by_camera = false;
    collided = false;
    sounds_on = true;
    EnableSounds(true);
}

// The car's sounds off, the seats' using objects forgotten, the levels, the shadow, the rope and the doors dropped
// FUNCTION: GAME 0x41f5e0
void C_car::GameDone()
{
    int i;
    EnableSounds(false);
    C_Vehicle::GameDone();
    C_actor::GameDone();
    i = v_seats.size();
    while (i--)
    {
        if (v_seats[i].occupied)
        {
            act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[i].using_object);
            if (i == 1)
                act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
        }
    }
    seat_objects = 0;
    v_levels.clear();
    ShadowCarOn(false);
    if (shadow_frame)
    {
        shadow_frame->LinkTo(NULL, 0);
        shadow_frame->Release();
        shadow_frame = NULL;
    }
    i = seats.size();
    while (i--)
    {
        OpenDoor(i, 0.0f, true);
    }
    if (temporary)
    {
        I3D_frame *frm = model_frame;
        delete (void *)frm->GetData();
        frm->m_UserData = 0;
        model_frame->LinkTo(NULL, 0);
        model_frame->Release();
        model_frame = NULL;
        frame = NULL;
    }
    mafiaIndicators.RadarRemoveCar(this);
    if (mafia_car)
        C_traffic_car::MafianVystrik();
}

// The traffic's car brakes and steers away, the broken motor stalls, the doors lock for a while, the locked car stands
// and the dead car's engine goes off; the vehicle's tick, the police told of a wheel off the road
// FUNCTION: GAME 0x41f780
void C_car::AI(uint time)
{
    int i;
    if (traffic_car && give_way)
    {
        if (speed > 0.2f)
        {
            float x = brake_force_max * 0.7f;
            if (x > GetForwardForceMax())
                x = GetForwardForceMax() * 0.7f;
            SetBrake(x / GetForwardForceMax() * 0.4f);
        }
        if (give_way_right)
            SetSteer(0.2f);
        else
            SetSteer(-0.2f);
    }
    if (break_motor)
    {
        break_motor_timer += time;
        if (break_motor_timer > break_motor_period)
        {
            break_motor_timer = 0;
            if (break_motor_running)
                break_motor_period = rand() % 300 + 100;
            else
                break_motor_period = rand() % 200 + 100;
            break_motor_running = !break_motor_running;
        }
        if (!break_motor_running)
        {
            motor_cut = true;
            SetBrake(0.3f);
            if (speed < 1.0f)
                SetEngineOn(false, false);
        }
        else
            motor_cut = false;
    }
    else
        motor_cut = false;
    hit_front_static = false;
    hit_rear_static = false;
    hit_front = false;
    hit_rear = false;
    step_scale = 1.0f;
    if (time > CAR_MAX_STEP)
    {
        step_scale = (float)CAR_MAX_STEP / time;
        time = CAR_MAX_STEP;
    }
    indicator_steer_min = steer_max * 0.9f;
    if (door_lock_time > 0)
    {
        door_lock_time -= time;
        if (!door_locked)
        {
            LockVehicle(true);
            door_locked = true;
        }
    }
    else if (door_locked)
    {
        LockVehicle(false);
        door_locked = false;
    }
    if (locks > 0)
    {
        if (gear >= 0)
            SetPower(0.0f, true);
        else
            SetBrake(0.0f);
    }
    if (destroy_motor)
    {
        if ((!destroy_motor_braking && speed > 4.0f) || (destroy_motor_braking && speed < 1.0f))
            destroy_motor_braking = !destroy_motor_braking;
        if (destroy_motor_braking)
            SetBrake(1.0f);
    }
    if (driver_killed)
    {
        SetSteer(driver_killed_steer);
        SetPower(0.0f, true);
        SetBrake(0.0f);
    }
    if (dead)
        SetEngineOn(false, true);
    C_Vehicle::Tick(time);
    if (police_watched && act_mission->GetGame()->GetShvestky()->GetActive())
    {
        illegal_path = false;
        for (i = num_wheels; i--;)
        {
            if (wheels[i]->material == MAT_SIDEWALK)
                break;
        }
        if (i >= 0)
        {
            act_mission->GetGame()->GetShvestky()->CarIllegalPath(this);
            illegal_path = true;
        }
    }
    dropouts.recording = (act_flags & ACTF_CUTSCENE_RECORDED) ? true : false;
    car_dropouts = &dropouts;
}

// FUNCTION: GAME 0x41fac0
void C_car::Update(uint time)
{
    // section 1: the car stands still while its first seat has no weight
    if (reset_at_rest && v_seats.size() && !(seats[0].mass > 0.0f)) {
        speed = 0.0f;
        velocity.x = 0.0f;
        velocity.y = 0.0f;
        velocity.z = 0.0f;
        angular_velocity.x = 0.0f;
        angular_velocity.y = 0.0f;
        angular_velocity.z = 0.0f;
    }
    if (time > CAR_MAX_STEP)
        time = CAR_MAX_STEP;
    detail_flags &= ~(VEHDETAIL_AXLES | VEHDETAIL_STEERING_WHEEL | VEHDETAIL_ROTATION_WHEELS | VEHDETAIL_DOWNFORCE |
                      VEHDETAIL_SLAIF | VEHDETAIL_LIGHTS | VEHDETAIL_PROJECTORS | VEHDETAIL_PARTICLES |
                      VEHDETAIL_WHEEL_RAYS | VEHDETAIL_PROJECTOR_LIGHTS | VEHDETAIL_DAMAGE | VEHDETAIL_DEFORM);
    // what is near the camera is what is worth working on
    S_vector camera_pos = C_Vehicle::scene->GetActiveCamera()->GetWorldPos();
    const float &dist = (pos - camera_pos).Magnitude2();
    detail_flags |= VEHDETAIL_DOWNFORCE;
    detail_flags |= VEHDETAIL_DAMAGE | VEHDETAIL_DEFORM;
    if (dist < 600.0f)
        detail_flags |= VEHDETAIL_ROTATION_WHEELS;
    if (dist < 2500.0f)
        detail_flags |= VEHDETAIL_AXLES;
    if (dist < 100.0f)
        detail_flags |= VEHDETAIL_STEERING_WHEEL;
    if (dist < 6400.0f)
        detail_flags |= VEHDETAIL_SLAIF;
    if (dist < 10000.0f) {
        detail_flags |= VEHDETAIL_PARTICLES;
        detail_flags |= VEHDETAIL_PROJECTORS;
        if (v_seats.size() && driven_by_player && !no_projector_lights)
            detail_flags |= VEHDETAIL_PROJECTOR_LIGHTS;
    }
    if (dist < 22500.0f)
        detail_flags |= VEHDETAIL_LIGHTS;
    if (rendered && dist < 400.0f)
        detail_flags |= VEHDETAIL_WHEEL_RAYS;
    if (collision_timer < 1000 || give_way)
        detail_flags |= VEHDETAIL_BODY_COLLS_EACH_STEP;
    collision_timer += time;
    if (v_seats.size() && driven_by_player)
        detail_flags |= VEHDETAIL_PLAYER;
    detail_flags |= axis;
    detail_flags &= ~unbreakable;
    if (v_seats.size() && v_seats[0].owner && driven_by_player) {
        // Through a C_Vehicle pointer again, as in GameInit
        C_Vehicle *veh = this;
        veh->SetWheelCollFlags2(0);
        veh->SetBodyCollFlags2(0);
        cut_time = 0.028f;
    } else {
        C_Vehicle *veh = this;
        veh->SetWheelCollFlags2(COLF2_PLAYER_ONLY);
        veh->SetBodyCollFlags2(COLF2_PLAYER_ONLY);
        cut_time = 0.042f;
    }
    if (cut_time > max_cut_time)
        cut_time = max_cut_time;
    float range = 3600.0f;
    if (siren)
        range = 12100.0f;
    if (dist < range && sounds_on &&
        (model_frame->IsOn() || hidden_by_camera))
        EnableSounds(true);
    else
        EnableSounds(false);
    if (!act_mission->GetOptions().game_effects)
        detail_flags &= ~VEHDETAIL_SLAIF;
    if (!act_mission->GetOptions().GetParticles())
        detail_flags &= ~VEHDETAIL_PARTICLES;
    if (act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY))
        detail_flags = ~VEHDETAIL_PROJECTOR_LIGHTS;     // the original assigns, it doesn't clear the one bit
    if (model_frame->IsOn() && !dead)
        ShadowCarOn(true);
    else
        ShadowCarOn(false);
    model_rendered = rendered;
    // section 2: the seats' using objects, where the player can get in
    if (v_seats.size()) {
        if (!(speed > 0.3f) && !enter_protected && IsCarUsable(2)) {
            int i = v_seats.size();
            while (i--) {
                if (v_seats[i].occupied) {
                    uint mask = 1 << i;
                    if (!(seat_objects & mask) && (enter_protect & mask)) {
                        if (!(seats[i].mass > 0.0f)) {
                            if (i < 2)
                                v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_FRONT;
                            else
                                v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_BACK;
                        } else
                            v_seats[i].using_object.item.ammo_loaded = USING_ACTION_HIJACK_CAR;
                        act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[i].using_object);
                        seat_objects |= mask;
                        if (i < 2 && v_seats.size() > 1 && v_seats[1].occupied) {
                            if (!(seats[0].mass > 0.0f) && !(seats[1].mass > 0.0f))
                                act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[1].using_object_2);
                            else
                                act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
                        }
                    } else if ((seat_objects & mask) && !(enter_protect & mask)) {
                        act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[i].using_object);
                        seat_objects &= ~mask;
                        if (i == 1)
                            act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
                    }
                }
            }
        } else {
            int i = v_seats.size();
            while (i--) {
                uint mask = 1 << i;
                if (seat_objects & mask) {
                    act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[i].using_object);
                    if (i == 1)
                        act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
                    seat_objects &= ~mask;
                }
            }
        }
    }
    give_way = false;
    // section 3: the force feedback (PC only)
    if (ff_steering != -1 && v_seats.size() && v_seats[0].owner && driven_by_player) {
        if (analog_steer) {
            ff_steering_time += time;
            ff_tires_time += time;
            ff_road_time += time;
            ff_engine_time += time;
            // the impact: the change of the velocity
            S_vector vel = velocity;
            S_vector accel = vel - ff_velocity;
            ff_velocity = vel;
            float gain = accel.Magnitude() * 0.2f;
            if (gain > 1.0f)
                gain = 1.0f;
            if (gain > 0.4f) {
                if (!ff_manager.GetEffect(ff_impact)->IsPlaying())
                    ff_impact_force = 0.0f;
                gain = ff_volume * ff_collisions * gain;
                if (gain - ff_impact_force > 0.1f) {
                    ff_manager.SetGain(ff_impact, gain);
                    if (!ff_manager.IsWheel(ff_impact)) {
                        accel *= inv_model_rot_matrix;
                        S_vector2 a2, b2;
                        a2 = S_vector2(accel.x, accel.z);
                        b2 = S_vector2(0.0f, 1.0f);
                        float angle = AngleTo2(a2, b2) + PI;
                        if (angle > 6.283185f)
                            angle -= 6.283185f;
                        if (fabs(ff_manager.GetEffect(ff_impact)->direction - angle) > 0.5)
                            ff_manager.SetDirection(ff_impact, angle);
                    } else {
                        if (fabs(ff_manager.GetEffect(ff_impact)->direction - PI / 2.0f) > 0.1f)
                            ff_manager.SetDirection(ff_impact, PI / 2.0f);
                    }
                    ff_manager.Stop(ff_impact);
                    ff_impact_force = gain;
                    if (!ff_manager.GetEffect(ff_impact)->IsPlaying())
                        ff_manager.Start(ff_impact);
                }
            }
            // how much the wheels carry, and what they roll on
            float surface = 0.0f;
            float wheel_force = 0.0f;
            int num = num_wheels;
            if (num) {
                int i = num;
                S_wheel **pw = &wheels[num];
                do {
                    S_wheel *w = *--pw;
                    wheel_force += w->grip_lat_max * w->spring_force;
                    switch (w->material) {
                    case MAT_PAVING:
                    case MAT_GRAVEL:
                        surface += 0.3f;
                        break;
                    case MAT_GRASS:
                        surface += 0.7f;
                        break;
                    case MAT_SAND:
                        surface += 0.4f;
                        break;
                    case MAT_RAILS:
                        surface += 0.2f;
                        break;
                    case MAT_SOIL:
                    case MAT_WOOD_0:
                    case MAT_WOOD_30:
                    case MAT_WOOD_70:
                        surface += 1.0f;
                        break;
                    case MAT_DIRTY_ALLEY:
                        surface += 0.15f;
                        break;
                    }
                } while (--i);
            }
            float roughness = surface / (float)num;
            if (wheel_force < 0.0f)
                wheel_force = 0.0f;
            float load = wheel_force / (mass * gravity * 1.1f);
            if (load > 1.0f)
                load = 1.0f;
            S_condition cond[2];
            memset(cond, 0, sizeof(cond));
            // the tires
            if (ff_tires_time > 230) {
                ff_tires_time = 0;
                float grip = 1.0f - speed / 6.0f;
                if (grip < 0.034f)
                    grip = 0.034f;
                grip = (load * (ff_tire_grip * ff_volume)) * grip;
                if (fabs(ff_tire_gain - grip) > 0.05f || (grip == 0.0f && ff_tire_gain > 0.0f)) {
                    ff_tire_gain = grip;
                    cond[0].offset = 0.0f;
                    cond[0].pos_coeff = cond[0].neg_coeff = grip;
                    cond[0].pos_sat = 1.0f;
                    cond[0].neg_sat = 1.0f;
                    cond[1].offset = 0.0f;
                    cond[1].pos_coeff = cond[1].neg_coeff = 0.0f;
                    cond[1].pos_sat = 1.0f;
                    cond[1].neg_sat = 1.0f;
                    ff_manager.SetCondition(ff_tires, &cond[0], &cond[1]);
                }
                if (!ff_manager.GetEffect(ff_tires)->IsPlaying())
                    ff_manager.Start(ff_tires);
            }
            // the steering
            float steer_angle = model_dir.AngleTo(velocity);
            if (dir.Dot(velocity) < 0.0f)
                steer_angle = PI - steer_angle;
            if (ff_steering_time > 80) {
                ff_steering_time = 0;
                float f = speed * 0.5f;
                if (f > 1.0f)
                    f = 1.0f;
                float force = (load * (ff_tire_grip * ff_volume)) * f;
                float offset = steer_angle / steer_max;
                if (offset > 1.0f)
                    offset = 1.0f;
                float side = model_right.Dot(velocity);
                if (side < 0.0f)
                    offset = -offset;
                if (fabs(ff_steering_strength - force) > 0.05f || (force == 0.0f && ff_steering_strength > 0.0f) ||
                    fabs(ff_steer_offset - offset) > 0.05f) {
                    if (force > 0.1f || ff_steering_strength > 0.1f) {
                        memset(cond, 0, sizeof(cond));
                        cond[0].offset = offset;
                        cond[0].pos_coeff = cond[0].neg_coeff = force;
                        cond[0].pos_sat = cond[0].neg_sat = 1.0f;
                        cond[1].offset = 0.0f;
                        cond[1].pos_coeff = cond[1].neg_coeff = force;
                        cond[1].pos_sat = cond[1].neg_sat = 1.0f;
                        ff_manager.SetCondition(ff_steering, &cond[0], &cond[1]);
                    }
                    ff_steering_strength = force;
                    ff_steer_offset = offset;
                }
                if (!ff_manager.GetEffect(ff_steering)->IsPlaying())
                    ff_manager.Start(ff_steering);
            }
            // the engine
            if (engine_on) {
                if (ff_engine_time > 120) {
                    ff_engine_time = 0;
                    gain = ff_revs * ff_volume * 0.4f;
                    if (fabs(ff_manager.GetEffect(ff_engine)->gain - gain) > 0.04f ||
                        (gain == 0.0f && ff_manager.GetEffect(ff_engine)->gain > 0.0f))
                        ff_manager.SetGain(ff_engine, gain);
                    float period = 140000.0f - rotations / max_rotations * 120000.0f;
                    if (fabs((float)((C_ff_manager::S_periodic_effect *)ff_manager.GetEffect(ff_engine))->period -
                        period) > 10000.0)
                        ff_manager.SetPeriodicForce(ff_engine, 1.0f, 0.0f, 0.0f, (uint)period);
                    if (!ff_manager.GetEffect(ff_engine)->IsPlaying())
                        ff_manager.Start(ff_engine);
                }
            } else if (ff_manager.GetEffect(ff_engine)->IsPlaying())
                ff_manager.Stop(ff_engine);
            // the road
            if (ff_road_time > 300) {
                ff_road_time = 0;
                float bump = (speed - 3.0f) / 21.0f;
                if (bump < 0.0f)
                    bump = 0.0f;
                else if (bump > 1.0f)
                    bump = 1.0f;
                float period = 200000.0f - bump * 140000.0f;
                if (fabs((float)((C_ff_manager::S_periodic_effect *)ff_manager.GetEffect(ff_road))->period - period) >
                    20000.0)
                    ff_manager.SetPeriodicForce(ff_road, 1.0f, 0.0f, 0.0f, (uint)period);
                // Keep the VC6 product order. Applying bump before roughness can change the road gain.
                bump = bump * (roughness * (load * (ff_suspension * ff_volume)));
                if (fabs(ff_manager.GetEffect(ff_road)->gain - bump) > 0.05f ||
                    (bump == 0.0f && ff_manager.GetEffect(ff_road)->gain > 0.0f))
                    ff_manager.SetGain(ff_road, bump);
                if (!ff_manager.GetEffect(ff_road)->IsPlaying())
                    ff_manager.Start(ff_road);
            }
        } else {
            ff_manager.Stop(ff_tires);
            ff_manager.Stop(ff_steering);
            ff_manager.Stop(ff_impact);
            ff_manager.Stop(ff_road);
            ff_manager.Stop(ff_engine);
        }
    }
    // section 4
    if (!net_direct && (act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)))
        UpdateFromRecord(time);
    cache_flags = 0;
    if (net_direct)
        UpdateImportantVariables();
    if (!explosion_pending) {
        if (motor_energy < 0.0001f) {
            if (!dead) {
                explosion_pending = true;
                explosion_delay = rand() % 6000 + 10000;
            }
        }
    }
    if (!dead && explosion_pending && !record_playing) {
        explosion_time += time;
        if (explosion_time > explosion_delay)
            CarExplosion(0);
    }
    slope_power_coeff = 0.0f;
    if (model_dir.y > 0.17f && first_gear_accel < 3.4f) {
        float y = model_dir.y;
        if (y > 0.29f)
            y = 0.29f;
        slope_power_coeff = ((y - 0.17f) / 0.12f) * (3.4f / first_gear_accel - 1.0f) + 1.0f;
    }
    if (driver_power_coeff > slope_power_coeff)
        slope_power_coeff = driver_power_coeff;
    power_boost = slope_power_coeff;
    I3D_frame *sector = model_sector;
    if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)) && !main_lights_manual && !in_tunnel) {
        if (engine_on && (model_frame->IsOn() || hidden_by_camera)) {
            if (act_mission->GetGame()->IsNightMission())
                SetMainLights(true);
            else
                SetMainLights(false);
        } else
            SetMainLights(false);
    }
    if (!engine_on) {
        SetBrake(0.0f);
        SetPower(0.0f, true);
    }
    const int &result = C_Vehicle::Update(time);
    if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY))) {
        if (sector != model_sector) {
            // STRING: GAME 0x63239c
            if (strcmp(model_sector->GetName(), "sector tunelmnh") == 0) {
                if (engine_on)
                    in_tunnel = true;
            } else {
                if (!act_mission->GetGame()->IsNightMission())
                    SetProjectors(0);
                in_tunnel = false;
                main_lights_manual = false;
            }
        }
        if (in_tunnel && !main_lights_manual && (model_frame->IsOn() || hidden_by_camera)) {
            SetMainLights(true);
            SetProjectors(VLIGHT_PROJECTORS);
        }
    }
    if (tank_hits_left < tank_hit_count) {
        float fuel = tank_fuel;
        if (fuel > 2.0f) {
            fuel -= (float)((tank_hit_count - tank_hits_left) * time) * 0.0005f;
            SetFuel(fuel);
        }
    }
    car_energy_taken = false;
    maslovka_handled = false;
    seats_damage = 0.0f;
    // the damage the seats took
    if (v_seats.size()) {
        int i = v_seats.size();
        while (i--) {
            // Keep the unsigned seat index separate from the countdown. VC6
            // forms the damage addresses from the index first at 0x4210de.
            const uint &seat_index = i;
            if (v_seats[seat_index].damage > 0.0f) {
                if (v_seats[seat_index].owner) {
                    v_seats[seat_index].owner->Hit(HIT_IN_CAR, S_vector(0.0f, 0.0f, 0.0f), S_vector(0.0f, 0.0f, 0.0f),
                        S_vector(0.0f, 0.0f, 0.0f), v_seats[seat_index].damage, this, 0, NULL);
                    seats_damage += v_seats[seat_index].damage;
                }
                v_seats[seat_index].damage = 0.0f;
            }
        }
    }
    if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)) && !explosion_pending) {
        if (result == 2)
            SetActState(ACTSTATE_INACTIVE);
        else if (result == 0 && !traffic_car)
            SetActState(ACTSTATE_NONE);
    }
    // section 5: the shadow's frame under the car (PS2's UpdateShadow)
    if (shadow_frame) {
        if (!shadow_frame->IsOn() && !reset_at_rest) {
            shadow_frame->SetPos(S_vector(0.0f, -1000.0f, 0.0f));
            shadow_frame->Update();
        } else {
            S_vector hit_pos;
            S_vector normal;
            S_vector u(0.0f, -10.0f, 0.0f);
            if (gifCollision.TestLineV(world_pos, u, &hit_pos, &normal,
                DYNCOLLF_UPPER | DYNCOLLF_HUMAN | DYNCOLLF_VEHICLE | DYNCOLLF_BOTTLE |
                DYNCOLLF_PHTHING, 0)) {
                u = normal.Cross(model_dir.Cross(normal));
                u.Normalize();
                shadow_frame->SetPos(hit_pos - (pivot_pos.z * u + empty_center_of_mass.z * u) + 0.05f * normal);
                shadow_frame->SetDir1(u, normal);
                shadow_frame->Update();
                C_Vehicle::scene->SetFrameSector(shadow_frame);
                shadow_frame->Update();
            } else {
                shadow_frame->SetPos(S_vector(0.0f, -1000.0f, 0.0f));
                shadow_frame->Update();
            }
        }
    }
    if (!net_direct) {
        dir = model_dir;
        pos = model_pos;
    }
    // section 6: the driver is hurt by what the wheels roll on
    if (v_seats.size() && v_seats[0].owner && !net_direct && num_wheels) {
        bool found = false;
        int i = num_wheels;
        while (i--) {
            if (wheels[i]->material == MAT_DEATH || wheels[i]->material == MAT_WATER_DEATH) {
                found = true;
                break;
            }
        }
        if (found) {
            int j = v_seats.size();
            while (j--) {
                const uint &seat_index = j;
                // VC6 reloads the owner for the hit after checking its type.
                C_human *const &owner = v_seats[seat_index].owner;
                // the original compares the owner pointer with 100 too (PS2 as well)
                if (v_seats[seat_index].owner && (int)v_seats[seat_index].owner > 100 &&
                    (v_seats[seat_index].owner->GetType() == ACTOR_PLAYER ||
                        v_seats[seat_index].owner->GetType() == ACTOR_ENTITY))
                    owner->Hit(HIT_IN_CAR, dir, dir, dir, owner->GetProperty(HUMAN_PROPERTY_ENERGY) + 1.0f, NULL,
                        HIT_PART_BODY, NULL);
            }
        }
    }
    if (reset_at_rest) {
        if (v_seats.size() && !(seats[0].mass > 0.0f)) {
            if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)))
                SetActState(ACTSTATE_INACTIVE);
            speed = 0.0f;
        }
        reset_at_rest = false;
    }
    // section 7: the traffic's cars that are in the car's way
    if (!traffic_car) {
        quiet_timer += time;
        if (horn || siren)
            quiet_timer = 0;
        if (quiet_timer < 3000 && (!driven_by_player || speed > 18.0f) && horn_snd_b) {
            std::vector<C_traffic_car::S_ELEMENT *> elems = C_traffic_car::v_elems;
            int k = elems.size();
            while (k--) {
                C_car *tcar = elems[k]->car;
                if (!tcar->police_car && !tcar->mafia_driven) {
                    S_vector tpos = elems[k]->car->pos;
                    S_vector d = tpos - model_pos;
                    float range = speed / 28.0f;
                    if (range > 1.0f)
                        range = 1.0f;
                    range = range * 2500.0f;
                    if (d.Magnitude2() < range && d.AngleTo(velocity) < 0.5f) {
                        bool behind = true;
                        if (d.Dot(model_right) < 0.0f)
                            behind = false;
                        S_vector tdir = elems[k]->car->dir;
                        if (dir.Dot(tdir) < 0.0f)
                            behind = !behind;
                        C_car *other = elems[k]->car;
                        other->give_way = true;
                        other->give_way_right = behind;
                    }
                }
            }
        }
    }
    prev_pos = pos;
    if (replaced_by_wreck)
        SetActState(ACTSTATE_NONE);
    collided = false;
}

// PC only, Update's (the name is ours). A car a cutscene or a record plays: its speed from the move since the
// last tick, its engine, steering, gear and brake lights from the packed state PlayStep leaves in record_state and
// record_broken_wheels, then the wheels settled on the ground
// FUNCTION: GAME 0x421b00
void C_car::UpdateFromRecord(uint time)
{
    float dt = (float)time * 0.001f;
    if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)))
        velocity = (pos - prev_pos) / dt;
    step_distance = velocity.Magnitude() * dt;
    UpdateImportantVariables();
    float rpm = (float)(ushort)record_state * (1.0f / 65535.0f);
    rpm *= max_rotations;
    rotations = rpm;
    if (rpm < 1.0f)
        engine_on = false;
    else
        engine_on = true;
    record_state >>= CAR_REC_STEER_SHIFT;
    float steer = (float)(char)record_state * (1.0f / 127.0f);
    steer *= steer_max_slow;
    SetSteer(steer);
    record_state >>= CAR_REC_GEAR_SHIFT - CAR_REC_STEER_SHIFT;
    SetGear((record_state & 0xff) - 1);
    int n = num_wheels;
    uchar bits = record_broken_wheels;
    int count = n > CAR_REC_MAX_WHEELS ? CAR_REC_MAX_WHEELS : n;
    for (int i = count; i--; )
    {
        if (bits & (uchar)(1 << (uchar)i))
            wheels[i]->flags |= WHEELF_RECORDED_SKID | WHEELF_SKIDDING;
        else
            wheels[i]->flags &= ~(WHEELF_RECORDED_SKID | WHEELF_SKIDDING);
        wheels[i]->slip_sin = 0.0f;
    }
    S_vector g;
    g = -model_up;
    DoWheelsCollision(dt, g, false);
}

// A car blown up: the lights off, the explosion and its debris, a wreck (the car database's model of the car) put in
// its place with the car's speed, the wheels and deform zones thrown off it, and the car itself taken out of the game.
// A car of a cutscene (net_direct) throws nothing off and takes no impulse; the humans in the seats are thrown into the
// air from the wreck, or from the car where the wreck failed
// FUNCTION: GAME 0x421d60
bool C_car::CarExplosion(uint unused)
{
    int i;
    S_vector pos = world_pos;
    SetIndicatorAuto(false);
    SetBrakeLightAuto(false);
    SetReverseLightAuto(false);
    SetLight(false);
    SetLightL(false);
    SetLightR(false);
    SetIndicatorL(false);
    SetIndicatorR(false);
    SetMainLights(false);
    SetBrakeLight(false);
    SetReverseLight(false);
    S_vector explosion_pos = pos;
    act_mission->GetGame()->NewExplosion(this, explosion_pos, CAR_EXPLOSION_RANGE, CAR_EXPLOSION_POWER, !net_direct,
        true, true, CAR_EXPLOSION_SOUND);
    if (act_mission->GetGame()->IsScoreOn())
        act_mission->GetGame()->ScoreSet(act_mission->GetGame()->GetScore() + 100);
    if (!net_direct)
        ExternalImpuls(S_vector(0.0f, mass, 0.0f), pos, 0, S_vector(1.0f, 1.0f, 1.0f));
    act_mission->GetGame()->GetDebris().GenerateDebris(pos, 30, 0.1f, 0.5f, 10.0f, NULL);
    C_car *wreck = new C_car;
    C_car *car = wreck;
    if (wreck)
    {
        I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
        if (model)
        {
            const char *wreck_name = mafiaCarDatabase.GetWreckageByModel(model_name);
            if (wreck_name && model_cache.OpenWreck(model, wreck_name, 0, NULL, NULL, NULL) == I3D_OK)
            {
                // STRING: GAME 0x6323ac
                model->SetName("aaaaa");
                model->LinkTo(act_mission->GetScene()->primary_sector, 0);
                model->SetPos(model_frame->GetWorldPos());
                model->SetRot(model_frame->GetWorldRot());
                wreck->init_flags = VEHINITF_NO_SLAIFS | VEHINITF_NO_RUNNING_GEAR;
                if (wreck->Init(model))
                {
                    wreck->InitCar(&init, 0);
                    wreck->EnableSounds(false);
                    act_mission->GetGame()->AddTemporaryActor(wreck);
                    wreck->dead = true;
                    wreck->ShadowCarOn(false);
                    ShadowCarOn(false);
                    wreck->SetFuel(0.0f);
                    wreck->SetTemporary(true);
                    wreck->motor_energy = 0.0f;
                    wreck->gearbox_energy = 0.0f;
                    wreck->car_energy = 0.0f;
                    car_energy = 0.0f;
                    motor_energy = 0.0f;
                    gearbox_energy = 0.0f;
                    wreck->SetVelocity(velocity);
                    wreck->SetAngularVelocity(angular_velocity);
                    wreck->reset_at_rest = false;
                    wreck->SetNotSaved(true);
                    if (!net_direct)
                    {
                        const uint &wheel_mask = WHEELF_DROPPED_OUT;
                        i = num_wheels;
                        while (i--)
                        {
                            if (!(wheels[i]->flags & wheel_mask))
                            {
                                S_vector dir = wheels[i]->world_pos - world_pos;
                                dir.Normalize();
                                dir *= 90.0f;
                                dir.y = fabs(dir.y);
                                Prepare_DropOut_Wheel(this, i, S_vector(0.0f, 0.0f, 0.0f), &dir);
                            }
                        }
                        i = deform_zones.size();
                        while (i--)
                        {
                            if (!(deform_zones[i].flags & DEFZONEF_HIDDEN))
                            {
                                I3D_frame *frm = deform_zones[i].frame;
                                S_vector dir = frm->GetWorldPos() - world_pos;
                                dir.Normalize();
                                dir *= 90.0f;
                                dir.y = fabs(dir.y);
                                if (deform_zones[i].type == DEFZONE_GLASS)
                                    DeformGlass(i, dir * 0.1f);
                                else
                                    Prepare_DropOut(this, i, S_vector(0.0f, 0.0f, 0.0f), &dir);
                                deform_zones[i].energy = 0.0f;
                            }
                        }
                    }
                    SetIndicatorAuto(false);
                    SetBrakeLightAuto(false);
                    SetReverseLightAuto(false);
                    SetLight(false);
                    SetLightL(false);
                    SetLightR(false);
                    SetIndicatorL(false);
                    SetIndicatorR(false);
                    SetMainLights(false);
                    SetBrakeLight(false);
                    SetReverseLight(false);
                    sounds_on = false;
                    EnableSounds(false);
                    DeactivateCar(0);
                    ShadowCarOn(false);
                    if (act_mission->GetGame()->GetCamera().GetCar() == this)
                        act_mission->GetGame()->camera.SetCar(wreck);
                    model_frame->SetOn(false);
                    model_frame->Update();
                    model->Release();
                    if (!traffic_car)
                        replaced_by_wreck = true;
                    act_mission->GetGame()->shvestky.AddDoRiciActor(wreck);
                }
                else
                {
                    model->Release();
                    wreck->Release();
                    car = this;
                }
            }
            else
            {
                model->Release();
                wreck->Release();
                car = this;
            }
        }
        else
        {
            wreck->Release();
            car = this;
        }
    }
    else
        car = this;
    i = v_seats.size();
    while (i--)
    {
        C_human *human = v_seats[i].owner;
        if (human && (human->type == ACTOR_PLAYER || human->type == ACTOR_ENTITY))
            human->EineMeineKleineAutoInLuft(car);
    }
    motor_energy = 0.0f;
    dead = true;
    SetEngineOn(false, true);
    explosion_pending = false;
    return true;
}

// The car taken out of the game: the sounds off, the seats' using objects taken from the game's, the shadow off and the
// vehicle deactivated; a car of the traffic loses its projector lights (by day)
// FUNCTION: GAME 0x422ad0
void C_car::DeactivateCar(uint flags)
{
    EnableSounds(false);
    seat_objects = 0;
    int i = v_seats.size();
    while (i--)
    {
        if (v_seats[i].occupied)
        {
            act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[i].using_object);
            if (i == 1)
                act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
        }
    }
    ShadowCarOn(false);
    Deactivate(flags);
    locks = 0;
    if (traffic_car && !act_mission->GetGame()->IsNightMission())
    {
        SetProjectors(0);
    }
}

// PS2 name and parameters, which C_mission::FrmActBuff_IsActiveActor calls with 0 and true: ResetCar's, but only the
// seats not yet usable are offered again, then the doors closed and, with the second parameter, the car repaired in
// the game's data (alive, its tank and motor whole)
// FUNCTION: GAME 0x422be0
void C_car::Reset(float new_speed, bool repair)
{
    if (new_speed == 0.0f)
        reset_at_rest = true;
    else
        reset_at_rest = false;
    C_Vehicle::Reset(new_speed, repair);
    enter_protect = -1;
    enter_protected = false;
    if (speed < 0.3f)
    {
        int i = v_seats.size();
        while (i--)
        {
            if (v_seats[i].occupied)
            {
                uint mask = 1 << i;
                if (!(seat_objects & mask) && (enter_protect & mask))
                {
                    if (seats[i].mass > 0.0f)
                        v_seats[i].using_object.item.ammo_loaded = USING_ACTION_HIJACK_CAR;
                    else if (i < 2)
                        v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_FRONT;
                    else
                        v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_BACK;
                    if (i == 1)
                    {
                        if (!(seats[0].mass > 0.0f) && !(seats[1].mass > 0.0f))
                            act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[1].using_object_2);
                        else
                            act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
                    }
                    act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[i].using_object);
                    seat_objects |= mask;
                }
            }
        }
    }
    EnableSounds(false);
    int door = seats.size();
    while (door--)
    {
        OpenDoor(door, 0.0f, true);
    }
    if (repair)
    {
        car_energy = car_energy_params.z;
        dead = false;
        explosion_pending = false;
        explosion_time = 0;
        driver_killed = false;
        destroy_motor_braking = false;
        tank_hits_left = tank_hit_count;
        break_motor = false;
    }
    if (!dead)
        ShadowCarOn(true);
    if (traffic_car && !act_mission->GetGame()->IsNightMission())
        model_sector = act_mission->GetScene()->GetPrimarySector();
    mafia_car = false;
    SetActState(ACTSTATE_ACTIVE);
    quiet_timer = 0;
    death_fade_time = 0;
    in_water = false;
    door_lock_time = 0;
    door_locked = false;
    lock_count = 1;
    LockVehicle(false);
    collision_actor = NULL;
    dir = model_dir;
    in_tunnel = false;
    replaced_by_wreck = false;
    collided = false;
    hidden_by_camera = false;
    sounds_on = true;
    EnableSounds(true);
}

// The car made ready again: the vehicle reset, a slow car's occupied seats offering their using objects (a seat whose
// weight is above 0 is for hijacking), the shadow back on, a car of the traffic put in the primary sector, the actor
// active and the sounds on
// FUNCTION: GAME 0x422ee0
void C_car::ResetCar()
{
    reset_at_rest = true;
    Reset1();
    enter_protect = -1;
    enter_protected = false;
    if (speed < 0.3f)
    {
        int i = v_seats.size();
        while (i--)
        {
            if (v_seats[i].occupied)
            {
                if (seats[i].mass > 0.0f)
                    v_seats[i].using_object.item.ammo_loaded = USING_ACTION_HIJACK_CAR;
                else if (i < 2)
                    v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_FRONT;
                else
                    v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_BACK;
                act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[i].using_object);
                if (i == 1)
                {
                    if (!(seats[0].mass > 0.0f) && !(seats[1].mass > 0.0f))
                        act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[1].using_object_2);
                    else
                        act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
                }
                seat_objects |= 1 << i;
            }
        }
    }
    if (!dead)
        ShadowCarOn(true);
    if (traffic_car && !act_mission->GetGame()->IsNightMission())
        model_sector = act_mission->GetScene()->GetPrimarySector();
    SetActState(ACTSTATE_ACTIVE);
    death_fade_time = 0;
    collision_actor = NULL;
    dir = model_dir;
    in_tunnel = false;
    collided = false;
    sounds_on = true;
    EnableSounds(true);
}

// The car pos is close enough behind (the answer is the car, NULL if it isn't); with range 0 or less the range is the
// car's speed times 1.8, and the answer is NULL while all its wheels are on the road (on_road)
// FUNCTION: GAME 0x4230e0
C_car *C_car::ChcesMeSejmout(const S_vector &pos, float range)
{
    if (range <= 0.0f)
    {
        if (!(cache_flags & CARCACHE_ON_ROAD))
        {
            on_road = true;
            cache_flags |= CARCACHE_ON_ROAD;
            int i = num_wheels;
            while (i--)
            {
                S_wheel *wheel = wheels[i];
                if ((wheel->flags & WHEELF_COLLISION) && !(wheel->flags & WHEELF_DROPPED_OUT) &&
                    wheel->material != MAT_ASPHALT && wheel->material != MAT_RAILS)
                {
                    on_road = false;
                    break;
                }
            }
        }
        if (on_road)
            return NULL;
    }
    S_vector d1 = pos - GetAIPos(true);
    S_vector d2 = pos - GetAIPos(false);
    if (d1.Magnitude2() > d2.Magnitude2())
        d1 = d2;
    if (fabs(d1.y) > 4.0)
        return NULL;
    float limit = speed * 1.8f;
    if (range > 0.0f)
        limit = range;
    float dist = d1.Magnitude();
    if (dist > limit)
        return NULL;
    float angle;
    if (speed > 1.0f)
        angle = d1.AngleTo(velocity);
    else
        angle = d1.AngleTo(model_dir);
    if (angle > 1.6f)
        return NULL;
    if (sin(angle) * dist < 2.0)
        return this;
    return NULL;
}

// Collects the frames into a vector (user points to it); the same callback as C_Vehicle's, folded with it
// FUNCTION: GAME 0x4d0eb0 FOLDED
static I3DENUMRET __stdcall CbEnumObj6(I3D_frame *frm, uint user)
{
    ((std::vector<I3D_frame *> *)user)->push_back(frm);
    return I3DENUMRET_OK;
}

// FUNCTION: GAME 0x423340
void C_car::SetShadowsToMe(bool on)
{
    std::vector<I3D_frame *> frames;
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "*");
    uint i = frames.size();
    while (i--)
    {
        ((I3D_visual *)frames[i])->SetShadowMode(SHADOW_MODE_0);
    }
}

// FUNCTION: GAME 0x4233e0
void C_car::SetTransparency(float alpha)
{
    std::vector<I3D_frame *> frames;
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "*");
    uint i = frames.size();
    while (i--)
    {
        uint j = deform_zones.size();
        while (j--)
        {
            S_DEFORM_ZONE &zone = deform_zones[j];
            if (zone.frame == frames[i] && (zone.flags & DEFZONEF_HIDDEN))
                goto next;
        }
        j = num_wheels;
        while (j--)
        {
            if (wheels[j]->frame == frames[i] && (wheels[j]->flags & WHEELF_DROPPED_OUT))
                goto next;
        }
        if (((I3D_visual *)frames[i])->GetVisualType() == I3D_VISUAL_OBJECT)
            ((I3D_object *)frames[i])->SetTransparency(alpha);
        if (((I3D_visual *)frames[i])->GetVisualType() == I3D_VISUAL_SINGLEMESH)
            ((I3D_object *)frames[i])->SetTransparency(alpha);
    next:;
    }
}

// FUNCTION: GAME 0x423540
int C_car::GetMaterialID(I3D_frame *frm)
{
    if (!shot_forwarded)
    {
        int i = deform_zones.size();
        while (i--)
        {
            S_DEFORM_ZONE &zone = deform_zones[i];
            if (!(zone.flags & DEFZONEF_HIDDEN) && zone.frame == frm)
            {
                if (zone.type == DEFZONE_GLASS)
                    return MAT_GLASS;
                if (zone.type == DEFZONE_ROOF)
                    return MAT_CARPET;
            }
        }
        i = num_wheels;
        while (i--)
        {
            if (wheels[i]->frame == frm)
                return MAT_METAL_STRUCTURE;
        }
        return MAT_SHEET_METAL;
    }
    return -1;
}

// A hit on the car (PS2 name and parameters; the names are ours). A shot on one of the car's frames goes to the
// actor of the frame, a shot on the car's body hits its deform zones, wheels and tank; a stroke deforms the car, an
// explosion pushes it and a fire burns it. A hit on a traffic car's frame tells the traffic.
// FUNCTION: GAME 0x423600
bool C_car::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act, uint u,
    I3D_frame *volatile frm)
{
    switch (type)
    {
    case HIT_SHOT:
    {
        I3D_frame *fr = frm;
        if (!fr)
        {
            S_vector d(v2.x - v1.x, v2.y - v1.y, v2.z - v1.z);
            I3D_COLLISION col;
            memset(&col, 0, sizeof(col));
            fr = C_Vehicle::scene->TestColHierarchy(d, v1, model_frame, col, 0, NULL, 0, NULL);
            if (!fr)
                break;
        }
        shot_forwarded = false;
        I3D_frame *hit = fr;
        C_actor **p;
        while (true)
        {
            p = GetFrameActor(hit);
            if (p && *p)
                break;
            if (hit->GetType() == FRAME_MODEL)
                break;
            hit = hit->GetParent();
        }
        if (hit != model_frame)
        {
            shot_forwarded = true;
            if (p)
                (*p)->Hit(HIT_SHOT, v1, v2, v3, f, act, u, fr);
            if (!mafia_driven)
                C_traffic_car::DostalJsemRanuKachlou(this, hit);
            else
                C_traffic_car::CoDelasTyCuraku1(this, act, 1000.0f);
            return true;
        }
        S_vector impuls = v1 * f * 2.0f;
        S_vector pos(world_pos.x, v2.y, world_pos.z);
        ExternalImpuls(impuls, pos, 1, S_vector(1.0f, 0.0f, 1.0f));
        if (!(detail_flags & VEHDETAIL_DAMAGE))
            break;
        int i;
        for (i = deform_zones.size(); i--;)
        {
            if (!(deform_zones[i].flags & DEFZONEF_HIDDEN) && deform_zones[i].frame == fr)
            {
                deform_zones[i].energy -= f - (deform_zones[i].absorb_pct * 0.01f) * f;
                damage_flags |= VEHDAMAGEF_PARTS;
                deform_zones[i].flags |= DEFZONEF_DAMAGED;
                if (deform_zones[i].energy < 0.0f)
                    deform_zones[i].energy = 0.0f;
                if (deform_zones[i].type == DEFZONE_GLASS)
                    DeformGlass(i, v1);
                else if (deform_zones[i].energy <= 0.0f)
                {
                    S_vector impulse = v1 * 40.0f;
                    S_vector pv = velocity - angular_velocity.Cross(deform_zones[i].frame->GetWorldPos() - world_pos);
                    Prepare_DropOut(this, i, pv, &impulse);
                }
                break;
            }
        }
        for (i = num_wheels; i--;)
        {
            if (wheels[i]->flags & WHEELF_DROPPED_OUT)
                continue;
            if (wheels[i]->frame == fr || wheels[i]->parent == fr->GetParent() || wheels[i]->frame == fr->GetParent())
            {
                int hits = DetectWheel(i, v2, wheels[i]->frame != fr);
                if (hits & 1)
                {
                    if (!(wheels[i]->flags & WHEELF_PUNCTURED))
                    {
                        wheels[i]->flags |= WHEELF_PUNCTURED;
                        TyreBreakSnd(i);
                    }
                }
                if (hits & 2)
                {
                    wheels[i]->energy -= f - (wheels[i]->absorb_pct * 0.01f) * f;
                    damage_flags |= VEHDAMAGEF_PARTS;
                    wheels[i]->flags |= WHEELF_DAMAGED;
                    if (wheels[i]->energy < 0.0f)
                    {
                        wheels[i]->energy = 0.0f;
                        S_vector pv = velocity - angular_velocity.Cross(wheels[i]->world_pos - world_pos);
                        Prepare_DropOut_Wheel(this, i, pv, NULL);
                    }
                }
            }
        }
        if (tank_hits_left > 0 && tank_radius > 0.0f)
        {
            S_vector tank = tank_pos * model_matrix;
            if (tank.DistanceToLine(v2, v1) < tank_radius)
            {
                if (--tank_hits_left < 1)
                {
                    explosion_pending = true;
                    explosion_delay = rand() % 100;
                }
            }
        }
        wake_request = true;
        SetActState(ACTSTATE_ACTIVE);
        break;
    }
    case HIT_EXPLOSION:
    {
        // Preserve the inline decisions for the two impact cases. The original copies the contact point as a vector.
        VC6_LIMIT_INLINING(2);
        S_vector d = world_pos - v2;
        d.Normalize();
        d *= (const float &)(f * 18.0f);
        S_vector p = world_pos;
        if (d.Dot(model_up) > 0.0f)
            p += model_up * 0.25f;
        else
            p -= model_up * 0.25f;
        if (d.Dot(model_dir) > 0.0f)
            p -= model_dir * 0.6f;
        else
            p += model_dir * 0.6f;
        if (d.Dot(model_right) > 0.0f)
            p -= model_right * 0.4f;
        else
            p += model_right * 0.4f;
        ExternalImpuls(d, p, 0, S_vector(1.0f, 1.0f, 1.0f));
        for (int i = deform_zones.size(); i--;)
        {
            if (!(deform_zones[i].flags & DEFZONEF_HIDDEN) && deform_zones[i].type == DEFZONE_GLASS)
            {
                deform_zones[i].energy -= f - (deform_zones[i].absorb_pct * 0.01f) * f;
                damage_flags |= VEHDAMAGEF_PARTS;
                deform_zones[i].flags |= DEFZONEF_DAMAGED;
                if (deform_zones[i].energy < 0.0f)
                    deform_zones[i].energy = 0.0f;
                S_vector n = v1;    // unused, but the original's code normalizes it
                n.Normalize();
                DeformGlass(i, v1 * (f * 0.05f));
            }
        }
        if (detail_flags & VEHDETAIL_DAMAGE)
        {
            motor_energy -= f - (motor_absorb_pct * 0.01f) * f;
            if (motor_energy < 0.0f)
                motor_energy = 0.0f;
            motor_power_factor = motor_energy / motor_max_energy * (1.0f - motor_min_power_factor) + motor_min_power_factor;
            damage_flags |= VEHDAMAGEF_MOTOR;
            if (motor_energy <= 0.0f)
                engine_stalled = true;
            gearbox_energy -= f - (gearbox_absorb_pct * 0.01f) * f;
            if (gearbox_energy < 0.0f)
                gearbox_energy = 0.0f;
            damage_flags |= VEHDAMAGEF_GEARBOX;
        }
        float len = d.Magnitude() * 10.0f;
        car_energy -= (len - (car_absorb_pct * 0.01f) * len) / car_energy_params.x * car_energy_params.z;
        // A non-negative result shares the stroke's tail. On underflow the flags precede the clamp.
        if (!(car_energy < 0.0f))
            goto energy_taken;
        car_energy_taken = true;
        wake_request = true;
        car_energy = 0.0f;
        SetActState(ACTSTATE_ACTIVE);
        break;
    }
    case HIT_STROKE:
    {
        S_vector n = v1;
        n.Normalize();
        S_vector pos_impuls = v1 * 10.0f;
        Deform(v2, n, 0.37f, f * 350.0f, 1, &pos_impuls);
        S_vector m = v1;
        m.Normalize();
        m *= f * 20.0f;
        S_vector pos;
        pos = v2;
        ExternalImpuls(m, pos, 1, S_vector(1.0f, 0.0f, 1.0f));
        if (!(detail_flags & VEHDETAIL_DAMAGE) || car_energy_taken)
            goto wake;
        {
            float e = mass * 4.0f;
            car_energy -= (e - (car_absorb_pct * 0.01f) * e) / car_energy_params.x * car_energy_params.z;
            if (car_energy < 0.0f)
                car_energy = 0.0f;
        }
    }
    energy_taken:
        car_energy_taken = true;
    wake:
        wake_request = true;
        SetActState(ACTSTATE_ACTIVE);
        break;
    case HIT_FIRE:
        if (!(detail_flags & VEHDETAIL_DAMAGE))
            break;
        motor_energy -= f - (motor_absorb_pct * 0.01f) * f;
        if (motor_energy < 0.1f)
            motor_energy = 0.0f;
        car_energy -= f - (car_absorb_pct * 0.01f) * f;
        if (car_energy < 0.1f)
            car_energy = 0.0f;
        SetActState(ACTSTATE_ACTIVE);
        break;
    }
    if (traffic_car && act)
    {
        C_traffic_car::CoDelasTyCuraku(this, act, 1000.0f);
        C_traffic_car::CoDelasTyCuraku1(this, act, 1000.0f);
    }
    return true;
}

// DetectWheel's answer: 1 where the point is more than 0.7 of the wheel's radius away from its axis (or, without
// local, from its centre), 2 where it is closer than 0.4 of it, else 0
// FUNCTION: GAME 0x424730
int C_car::DetectWheel(int wheel, const S_vector &pos, bool local)
{
    float dist;
    if (local)
    {
        S_matrix m = wheels[wheel]->frame->GetMatrix();
        m.Inverse(S_matrix(m));
        S_vector v = pos * m;
        v.x = 0.0f;
        dist = v.Magnitude();
    }
    else
        dist = (wheels[wheel]->world_pos - pos).Magnitude();
    if (dist > wheels[wheel]->radius * 0.7f)
        return 1;
    if (dist < wheels[wheel]->radius * 0.4f)
        return 2;
    return 0;
}

// Whether the car, moved by its velocity, may run into the actor moving by dir: the part of the move after which the
// car's spheres (the place it changes lanes at, the one it remembers, its two points) meet the sphere of the radius
// around pos, the nearest into dist (2 where none does), each by the inline TestSphereSphere: the first three are
// inlined, the last two call the copy; the vectors by value, PS2's by reference. The parameters' names are ours
// FUNCTION: GAME 0x4248e0
bool C_car::IsPossibleColl(C_actor *act, S_vector pos, S_vector dir, float radius, float &dist, C_actor **coll)
{
    if (coll)
        *coll = this;
    S_vector vel = velocity;
    if (GetForwardForceMax() < 0.0001f)
        return false;
    float margin = speed * 6.0f + 0.1f;
    dist = 2.0f;
    if (lane_change)
    {
        S_vector move(0.0f, 0.0f, 0.0f);
        float t = gifCollision.TestSphereSphere(pos, dir, radius, lane_change_pos, move, 0.9f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
    }
    float len = dir.Magnitude() + margin + 4.0f;
    // The original addresses world_pos once (edi, 0x424b2a) for all three components.
    S_vector &wp = world_pos;
    float dx = wp.x - pos.x;
    float dy = wp.y - pos.y;
    float dz = wp.z - pos.z;
    if (dx * dx + dy * dy + dz * dz > len * len)
    {
        if (dist >= 0.0f)
            return true;
        return false;
    }
    // The original's inlined Normalize sums x*x, y*y, z*z left to right (0x424b73).
    vel.NormalizeStepwise();
    vel *= margin;
    if (entry_pos.y > -100000.0f)
    {
        float t = gifCollision.TestSphereSphere(pos, dir, radius, entry_pos, vel, 1.2f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
    }
    {
        float t = gifCollision.TestSphereSphere(pos, dir, radius, ai_point_front * model_matrix, vel, 0.9f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
        t = gifCollision.TestSphereSphere(pos, dir, radius, world_pos, vel, 0.9f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
        t = gifCollision.TestSphereSphere(pos, dir, radius, ai_point_back * model_matrix, vel, 0.9f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
    }
    if (dist >= 0.0f)
        return true;
    return false;
}

// FUNCTION: GAME 0x425040
bool C_car::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, I3D_frame *frm)
{
    SetActState(ACTSTATE_ACTIVE);
    collided = true;
    switch (act->GetType())
    {
    case ACTOR_DYN_OBJECT:
        DoCollision(act, 1.1f, v1, v2, v3, f);
        break;
    case ACTOR_CAR:
    case ACTOR_RAILWAY:
    case ACTOR_WAGON:
        DoCollision(act, 1.2f, v1, v2, v3, f);
        break;
    case ACTOR_PLAYER:
    case ACTOR_ENTITY:
    {
        S_vector d = v1 - world_pos;
        S_vector pos;
        pos.x = world_pos.x;
        pos.y = d.y + world_pos.y;
        pos.z = world_pos.z;
        ExternalForce(v2 * 500.0f, pos, 1, S_vector(1.0f, 0.0f, 1.0f));
        break;
    }
    }
    return true;
}

// PS2 name: what the physics needs of the other body at a collision: its place from its centre, its velocity, its
// weight and rotation response (the body's own where it has one), the part of the impulse it takes (f2) and whether it
// gives way (b)
// FUNCTION: GAME 0x425190
bool C_car::Actor_Col_Info(const void *other, const S_vector &point, const S_vector &axis, S_vector *rel,
    S_vector *point_vel, float *mass, S_vector *rot_response, float *f2, bool &b)
{
    const g_collision_header *coll = (const g_collision_header *)other;
    const g_collision_header *owned = NULL;
    if (coll->flags & COLLHF_DYNAMIC)
        owned = coll;
    C_actor *act = owned->owner;
    b = false;
    if (act)
    {
        switch (act->GetType())
        {
        case ACTOR_DYN_OBJECT:
            ((C_dyn_object *)act)->GetRVelMassJ(point, axis, rel, point_vel, mass, rot_response);
            *f2 = -1.3f;
            return true;
        case ACTOR_CRASH_OBJ:
        case ACTOR_BOX_NEW:
            ((C_PhThing *)act)->GetRVelMassJ(point, axis, rel, point_vel, mass, rot_response);
            *f2 = -1.3f;
            return true;
        case ACTOR_CAR:
            ((C_car *)act)->GetRVelMassJ(point, axis, rel, point_vel, mass, rot_response);
            *f2 = -1.2f;
            b = true;
            return true;
        case ACTOR_DROP_OUT:
            ((C_PhThing *)act)->GetRVelMassJ(point, axis, rel, point_vel, mass, rot_response);
            *f2 = -1.1f;
            return true;
        case ACTOR_PLAYER:
        case ACTOR_DON_OCAS:
        case ACTOR_PUMPER:
        case ACTOR_ENTITY:
            *rel = S_vector(0.0f, 0.0f, 0.0f);
            *point_vel = S_vector(0.0f, 0.0f, 0.0f);
            *mass = 80.0f;
            rot_response->x = 0.0f;
            rot_response->y = 0.0f;
            rot_response->z = 0.0f;
            *f2 = -1.0f;
            return true;
        case ACTOR_DOG:
            *rel = S_vector(0.0f, 0.0f, 0.0f);
            *point_vel = S_vector(0.0f, 0.0f, 0.0f);
            *mass = 30.0f;
            rot_response->x = 0.0f;
            rot_response->y = 0.0f;
            rot_response->z = 0.0f;
            *f2 = -1.0f;
            return true;
        case ACTOR_DOOR:
        case ACTOR_RAILWAY:
        case ACTOR_AIRPLANE:
        case ACTOR_WAGON:
            break;
        default:
            return false;
        }
    }
    *rel = S_vector(0.0f, 0.0f, 0.0f);
    *point_vel = S_vector(0.0f, 0.0f, 0.0f);
    *mass = 800000.0f;
    rot_response->z = 0.0f;
    rot_response->y = 0.0f;
    rot_response->x = 0.0f;
    *f2 = -1.0f;
    b = true;
    return true;
}

// PS2 name: the car hit the actor of the collision: the actor's own collision, and the police's (the traffic's
// drivers where a car runs into a car of the traffic)
// FUNCTION: GAME 0x425480
void C_car::Call_Collision(const void *context, const void *other, const S_vector &v1, const S_vector &v2,
    const S_vector &v3, float f)
{
    C_car *car = (C_car *)context;
    const g_collision_header *coll = (const g_collision_header *)other;
    const g_collision_header *owned = NULL;
    if (coll->flags & COLLHF_DYNAMIC)
        owned = coll;
    C_actor *act = owned->owner;
    if (!act)
        return;
    float dot = 0.0f;
    switch (act->GetType())
    {
    case ACTOR_PLAYER:
    case ACTOR_DON_OCAS:
    case ACTOR_PUMPER:
    case ACTOR_ENTITY:
        act->Collision(car, v1, car->velocity, v3, f, owned->frame);
        break;
    case ACTOR_CAR:
        if (car->police_watched && act_mission->GetGame()->GetShvestky()->GetActive() || car->driven_by_player)
        {
            dot = (car->velocity - ((C_car *)act)->velocity).Magnitude();
            dot = fabs(dot * cos(car->velocity.AngleTo(v3)));
            if (((C_car *)act)->traffic_car && !car->seats.empty())
            {
                C_traffic_car::CoDelasTyCuraku((C_car *)act, car->GetOwner(0), dot);
                C_traffic_car::CoDelasTyCuraku1((C_car *)act, car, dot);
            }
        }
    default:
        act->Collision(car, v1, v2, v3, f, NULL);
    }
    if (car->police_watched && act_mission->GetGame()->GetShvestky()->GetActive())
    {
        if (dot < 0.0001f)
            dot = car->GetSpeed();
        act_mission->GetGame()->GetShvestky()->CarCollision(car, (uint *)other, dot);
    }
}

// PS2 name: the car hit the actor of the collision, softly (the first collision's, with the collision's normal along
// the car's way where the car is slow); a railway's speed is taken from the car's
// FUNCTION: GAME 0x4256b0
void C_car::Call_Collision1(const void *context, const void *other, const S_vector &v1, const S_vector &v2,
    const S_vector &v3)
{
    C_car *car = (C_car *)context;
    const g_collision_header *coll = (const g_collision_header *)other;
    const g_collision_header *owned = NULL;
    if (coll->flags & COLLHF_DYNAMIC)
        owned = coll;
    C_actor *act = owned->owner;
    if (act)
    {
        S_vector vel;
        switch (act->GetType())
        {
        case ACTOR_PLAYER:
        case ACTOR_DON_OCAS:
        case ACTOR_ENTITY:
        {
            S_vector n = -v2;
            n.Normalize();
            if (car->GetSpeed() < 2.0f)
            {
                if (!(fabs(car->model_dir.x * v3.x + car->model_dir.y * v3.y + car->model_dir.z * v3.z) > 0.7f))
                    return;
            }
            act->Collision(car, v1, v2, n, car->GetMass(), owned->frame);
            break;
        }
        case ACTOR_RAILWAY:
        {
            act->GetActorSpeed(vel);
            vel = car->velocity - vel;
            vel *= cos(car->velocity.AngleTo(v3));
            act->Collision(car, v1, vel, v3, car->GetMass(), owned->frame);
            break;
        }
        }
    }
}

// PS2 name: whether the actor whose collision it is may be run into (a door, a railway's, an aeroplane, a locked car,
// someone on foot where the car is slow)
// FUNCTION: GAME 0x425970
bool C_car::Actor_Filter(const void *context, const void *other, bool &b)
{
    const g_collision_header *coll = (const g_collision_header *)other;
    const g_collision_header *owned = NULL;
    if (coll->flags & COLLHF_DYNAMIC)
        owned = coll;
    C_actor *act = owned->owner;
    if (act)
    {
        int type = act->GetType();
        if (type == ACTOR_DOOR || type == ACTOR_RAILWAY || type == ACTOR_WAGON || type == ACTOR_AIRPLANE)
            return true;
        if (type == ACTOR_CAR)
        {
            if ((bool)(((C_car *)act)->vehicle_flags & VEHF_LOCKED))
                return true;
        }
        else if (type == ACTOR_PLAYER || type == ACTOR_ENTITY || type == ACTOR_DON_OCAS)
        {
            if (((C_car *)context)->GetSpeed() < 4.0f)
                return true;
        }
    }
    return false;
}

// PS2 name: the car was hit (or hit something): debris and flashes where it was hard, the front and the back that took
// it, damage to the people in it, the police told, the car's damage
// FUNCTION: GAME 0x4259e0
void C_car::Was_Collision(const void *context, const S_vector &impulse, const S_vector &v2, const S_vector &point,
    float f, const S_vector &rel_vel, const void *other_actor, const void *other_coll, bool b)
{
    C_car *car = (C_car *)context;
    float power = impulse.Magnitude() / car->GetMass();
    const g_collision_header *coll = (const g_collision_header *)other_coll;
    int material = 0;
    if (coll)
        material = coll->material;
    if (other_actor || C_Vehicle::v_materials[C_Vehicle::s_material_conv_tbl[material]].body_particle < 0)
    {
        int count = 0;
        if (power > 6.0f)
        {
            count = (int)power;
            if (count > 10)
                count = 10;
        }
        act_mission->GetGame()->GetDebris().GenerateDebris(point, count, 0.05f, 0.9f, 6.0f, NULL);
        float len = rel_vel.Magnitude();
        S_FLASH_INIT fi;
        memset(&fi, 0, sizeof(fi));
        fi.pos = &point;
        fi.pos_spread = 0.2f;
        if (power > 5.0f)
        {
            fi.count = (int)power;
            if (fi.count > 15)
                fi.count = 15;
            S_vector w;
            fi.dir_spread = 1.0f;
            w = S_vector(0.0f, 1.0f, 0.0f);
            fi.dir = &w;
            fi.speed_max = 10.0f;
            fi.speed_min = 6.0f;
            fi.time_max = 0.2f;
            fi.time_min = 0.085f;
            act_mission->GetGame()->GetDebris().GenerateFlash(&fi);
        }
        else if (!other_actor && len > 2.0f)
        {
            float t = len / 15.0f;
            if (t > 1.0f)
                t = 1.0f;
            fi.count = (int)(7.0f * t);
            if (fi.count > 7)
                fi.count = 7;
            S_vector w;
            w = -rel_vel;
            w.Normalize();
            w += S_vector(0.0f, 0.5f, 0.0f);
            w.Normalize();
            fi.dir = &w;
            fi.dir_spread = 1.0f;
            fi.drift = &rel_vel;
            fi.speed_max = (fi.speed_min = 4.0f * t + 2.0f) + 3.0f;
            fi.time_min = (1.0f - t) * 0.1f + 0.085f;
            fi.time_max = fi.time_min + 0.075f;
            act_mission->GetGame()->GetDebris().GenerateFlash(&fi);
        }
    }
    float angle = impulse.AngleTo(S_vector(0.0f, 1.0f, 0.0f));
    if (angle > 0.78f && angle < 2.355f)
    {
        angle = impulse.AngleTo(car->model_dir);
        if (angle < 0.78f)
        {
            if (!other_actor)
                car->hit_rear_static = true;
            car->hit_rear = true;
        }
        else if (angle > 2.355f)
        {
            if (!other_actor)
                car->hit_front_static = true;
            car->hit_front = true;
        }
    }
    float dmg = (other_actor ? power - 4.0f : power - 8.3f) * 3.71f;
    float k = 1.0f;
    if (impulse.AngleTo(car->model_up) > 2.7f && !other_actor)
    {
        k = 2.0f;
        if (!car->has_roof)
            dmg = fabs(dmg);
    }
    if (dmg > 0.0f)
    {
        int i = car->seats.size();
        while (i--)
        {
            if (car->GetOwner(i))
            {
                if (!car->has_roof)
                {
                    if (k > 1.0f)
                        dmg = car->GetOwner(i)->GetProperty(HUMAN_PROPERTY_ENERGY) + 1.0f;
                    float d0 = car->v_seats[i].damage;
                    car->v_seats[i].damage = d0 + dmg;
                }
                else
                {
                    float d0 = car->v_seats[i].damage;
                    car->v_seats[i].damage = d0 + dmg;
                }
            }
        }
    }
    if (car->police_watched && act_mission->GetGame()->GetShvestky()->GetActive())
    {
        float m = rel_vel.Magnitude();
        m = fabs(m * cos(rel_vel.AngleTo(impulse)));
        act_mission->GetGame()->GetShvestky()->CarCollision(car, (uint *)other_coll, m);
    }
    float impact = car->GetMass() * power;
    car->collision_timer = 0;
    const S_vector &params = car->car_energy_params;
    if (impact > params.y)
    {
        car->car_energy = car->car_energy - (impact - (car->car_absorb_pct * 0.01f) * impact) / params.x * params.z;
        if (car->car_energy < 0.0f)
            car->car_energy = 0.0f;
        car->car_energy_taken = true;
    }
    if (other_actor)
        car->collision_actor = (C_actor *)other_actor;
    car->damage_flags &= ~1;
}

// PS2 name: a part of the car hit, scratched
// FUNCTION: GAME 0x426290
void C_car::Deform_Vehicle_Part(const void *context, I3D_frame *frm, uint flags, const S_vector &v1,
    const S_vector &v2, bool b)
{
    act_mission->GetGame()->ScratchAdd((C_car *)context, frm, flags, v1, v2);
}

// PS2 name
// FUNCTION: GAME 0x4262c0
void C_car::Vehicle_Repair(const void *context)
{
    C_car *car = (C_car *)context;
    act_mission->GetGame()->ScratchDeleteFromCar(car);
    act_mission->GetGame()->ClearFrameFromFireHole(car->GetFrame());
}

// PS2 name: the sound is the default when none is given (two calls: a `?:` or a default for name changes the code)
// FUNCTION: GAME 0x4262f0
void C_car::Break_Glass(const void *context, int i, const S_vector &pos, const char *name)
{
    C_car *car = (C_car *)context;
    if (!name)
        act_mission->GetGame()->GetGlass().BreakGlass(car->deform_zones[i].frame, &pos, "lustr1.wav", true);
    else
        act_mission->GetGame()->GetGlass().BreakGlass(car->deform_zones[i].frame, &pos, name, true);
}

// PS2 name
// FUNCTION: GAME 0x426330
void C_car::Wake_Up(const void *context)
{
    ((C_car *)context)->SetActState(ACTSTATE_ACTIVE);
}

// The body's line test: what the car does with the surface it touched, and the collision that counts (NULL for none). A
// crash object breaks into pieces, the death material and the water put the car in the water (the player's car fails
// the game, the water's also splashes, sounds and kills the people in it), on the Maslovka's material the car is
// pushed off the surface, a tyre rolling over an irenka's spikes bursts, and a control signal is destroyed by a car
// driving fast enough
// FUNCTION: GAME 0x426340
const void *C_car::Collision_Filter_Body(const void *context, const void *other, const S_vector &point,
    const S_vector &normal)
{
    C_car *car = (C_car *)context;
    const g_collision_header *hdr = (const g_collision_header *)other;
    int material = hdr->material;
    if (material == MAT_CRASH)
    {
        if (car->speed > 0.1f && (hdr->flags & (COLLHF_DYNAMIC | COLLHF_NONFACE)))
        {
            const S_vector &velocity = car->velocity;
            // The original materialises the negated velocity through S_vector's constructor out of line
            // (0x4263a5 call 0x402a30); the pragma keeps that one construction out of line.
#pragma inline_depth(0)
            S_vector dir(-velocity.x, -velocity.y, -velocity.z);
#pragma inline_depth()
            dir.NormalizeStepwise();
            dir *= 3.0f;
            dir += point;
            S_vector vel = velocity;
            CreateCrashModel(hdr->frame, dir, vel, 2.0f);
            return NULL;
        }
        return other;
    }
    if (material == MAT_DEATH)
    {
        car->in_water = true;
        if ((uint)car->GetOwner(0) > 100 && car->GetOwner(0)->GetType() == ACTOR_PLAYER && !car->net_direct)
        {
            C_game *game = act_mission->GetGame();
            game->SetGameFailed(true);
            game->WFall_Player();
        }
        return other;
    }
    if (material == MAT_WATER_DEATH)
    {
        if (!car->in_water)
        {
            car->in_water = true;
            if (act_mission->GetOptions().particles >= OPTION_MEDIUM)
                act_mission->GetEffects()->CreateParticle(PARTICLE_WATER_SPLASH, car->GetWorldPos(),
                    S_vector(0.0f, 0.0f, 1.0f), 0, NULL);
            if ((uint)car->GetOwner(0) > 100 && car->GetOwner(0)->GetType() == ACTOR_PLAYER && !car->net_direct)
            {
                C_game *game = act_mission->GetGame();
                game->SetGameFailed(true);
                game->WFall_Player();
            }
            if (act_mission->GetOptions().game_sounds >= OPTION_MEDIUM)
            {
                S_vector d = act_mission->GetScene()->GetActiveCamera()->GetWorldPos() - point;
                if (d.Magnitude2() < 900.0f)
                {
                    I3D_sound *sound = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
                    if (sound)
                    {
                        sound->SetPos(point);
                        sound_table.ConstructSound(sound, SOUND_WATER_SPLASH);
                        sound->SetOn(true);
                        act_mission->GetGame()->Play3DSound(sound);
                    }
                }
            }
            for (int i = car->seats.size(); i--; )
            {
                if (!car->traffic_car && car->GetOwner(i))
                    car->v_seats[i].damage = car->GetOwner(i)->GetProperty(HUMAN_PROPERTY_ENERGY) + 1.0f;
            }
        }
        return NULL;
    }
    if (material == MAT_MASLOVKA)
    {
        if (!car->maslovka_handled)
        {
            // The original inlines the first Dot and calls S_vector::Dot for the second (0x4267b0); the
            // pragma keeps exactly that second call out of line.
            float depth = car->world_pos.Dot(normal);
#pragma inline_depth(0)
            depth -= point.Dot(normal);
#pragma inline_depth()
            S_vector dir = normal;
            dir.y = 0.0f;
            dir.Normalize();
            float f = (-cos(dir.AngleTo(car->velocity))) * car->speed;
            if (depth > 0.0f)
            {
                f -= depth * 6.0f;
                if (f > 0.0f)
                {
                    dir *= f * car->GetMass();
                    car->ExternalImpuls(dir, car->world_pos, 0, S_vector(1.0f, 1.0f, 1.0f));
                    car->maslovka_handled = true;
                    return NULL;
                }
            }
            else
            {
                dir *= car->GetMass() * (f + 0.5f);
                car->ExternalImpuls(dir, car->world_pos, 0, S_vector(1.0f, 1.0f, 1.0f));
                if (car->collided)
                {
                    S_vector p = normal * -depth;
                    car->GetFrame()->SetPos(car->GetFrame()->GetPos() + p);
                    car->GetFrame()->Update();
                    car->UpdateImportantVariables();
                    car->maslovka_handled = true;
                    return NULL;
                }
            }
        }
        car->maslovka_handled = true;
        return NULL;
    }
    if ((hdr->flags & COLLHF_DYNAMIC) && hdr->owner)
    {
        if (car->invisible)
            return NULL;
        if (hdr->owner->GetType() == ACTOR_IRENKA && car->num_wheels)
        {
            for (int i = car->num_wheels; i--; )
            {
                if (!(car->GetWheel(i)->flags & WHEELF_PUNCTURED) &&
                    ((C_irenka *)hdr->owner)->ZapichameSi(car->GetWheel(i)->contact_pos,
                        car->GetWheel(i)->contact_pos - car->GetWheel(i)->ground_velocity))
                {
                    car->GetWheel(i)->flags |= WHEELF_PUNCTURED;
                    car->TyreBreakSnd(i);
                    return NULL;
                }
            }
        }
        return other;
    }
    if ((hdr->flags & COLLHF_CONTROL_SIGNAL) && !car->seats.empty() && car->GetSpeed() > 6.0f)
    {
        S_vector from = -car->velocity;
        // The control signal sums the squares from Z to X at 0x426be9.
        from.NormalizeZYX();
        from *= 3.0f;
        from += point;
        S_vector vel = car->velocity;
        S_vector pos = point;
        act_mission->GetGame()->DestroyControlSignal((uint *)other, pos, from, vel, car->GetOwner(0));
        return NULL;
    }
    return other;
}

// A wheel's line test: the surface the wheel stands on (the body's filter, Collision_Filter_Body, is another)
// FUNCTION: GAME 0x426d90
const void *C_car::Collision_Filter_Wheel(const void *context, const void *other, int wheel)
{
    C_car *car = (C_car *)context;
    int material = ((const g_collision_header *)other)->material;
    if (material == MAT_WATER_DEATH)
    {
        car->wheels[wheel]->material = MAT_WATER_DEATH;
        return NULL;
    }
    return material != MAT_MASLOVKA ? other : NULL;
}

// A wheel falls off: it becomes a thing of its own, the frame goes
// FUNCTION: GAME 0x426dd0
bool C_car::Prepare_DropOut_Wheel(const void *context, int wheel, const S_vector &v, const S_vector *p)
{
    C_car *car = (C_car *)context;
    S_wheel *w = car->wheels[wheel];
    S_DROPOUT_WHEEL part;
    part.weight = 10.0f;
    part.radius = w->radius;
    part.width = w->width;
    part.velocity = v;
    if (p)
        part.velocity += *p / part.weight;
    part.rolling_friction = w->rolling_friction;
    part.friction = w->grip_long_max;
    if (Drop_Out(car, w->frame, &part, DROPOUT_WHEEL, wheel))
    {
        w->flags |= WHEELF_DROPPED_OUT;
        w->frame->SetOn(false);
        w->frame->Update();
        return true;
    }
    return false;
}

// A deform zone falls off, if it is a kind that does: the glass and the rest stay
// FUNCTION: GAME 0x426ec0
bool C_car::Prepare_DropOut(const void *context, int i, const S_vector &v, const S_vector *p)
{
    C_car *car = (C_car *)context;
    S_DEFORM_ZONE *zone = &car->deform_zones[i];
    S_DROPOUT_BOX box;
    box.velocity = v;
    int kind;
    switch (zone->type)
    {
    case DEFZONE_BUMPER:
        box.weight = 10.0f;
        kind = DROPOUT_BUMPER;
        break;
    case DEFZONE_LIGHT:
        box.weight = 4.0f;
        kind = DROPOUT_LIGHT;
        break;
    case DEFZONE_SPZ:
        box.weight = 2.0f;
        kind = DROPOUT_SPZ;
        break;
    case DEFZONE_MIRROR:
        box.weight = 2.0f;
        kind = DROPOUT_MIRROR;
        break;
    case DEFZONE_WING:
        box.weight = 7.0f;
        kind = DROPOUT_WING;
        break;
    case DEFZONE_DOOR:
        box.weight = 20.0f;
        kind = DROPOUT_DOOR;
        break;
    default:
        return true;
    }
    box.friction = 0.5f;
    box.kind = kind;
    if (p)
        box.velocity += *p * (1.0f / box.weight);
    if (Drop_Out(car, zone->frame, &box, kind, i))
    {
        zone->flags |= DEFZONEF_HIDDEN;
        zone->frame->SetOn(false);
        zone->frame->Update();
        return true;
    }
    return false;
}

// A part of the car (a wheel, i 1, or a deform zone's kind) becomes a thing of its own: a C_DropOut with the box or
// wheel the car's callback made, a temporary actor. While a cutscene is recorded the part is entered in the list the
// recording keeps, with the kind and the wheel's or zone's number (the PC's)
// FUNCTION: GAME 0x427010
bool C_car::Drop_Out(C_car *car, I3D_frame *frm, void *p, int i, int j)
{
    C_DropOut *drop = new C_DropOut;
    if (!drop)
        return false;
    drop->Init(frm);
    switch (i)
    {
    case DROPOUT_WHEEL:
        drop->InitWheel((S_DROPOUT_WHEEL *)p);
        break;
    default:
        S_DROPOUT_BOX *box = (S_DROPOUT_BOX *)p;
        drop->InitBox(box);
        if (box->weight < DROPOUT_LIGHT_WEIGHT)
            drop->SetHitSound(DROPOUT_SOUND_LIGHT);
        else
            drop->SetHitSound(DROPOUT_SOUND_HEAVY);
        drop->SetMaterial(MAT_SHEET_METAL);
        break;
    }
    act_mission->GetGame()->AddTemporaryActor(drop);
    if (car_dropouts && car_dropouts->recording)
    {
        drop->AddToCutscene();
        cutscene.SetActorRecord(drop, true);
        S_car_dropped_part item;
        item.actor = drop;
        int number = i != DROPOUT_WHEEL ? car->CodeZonePos(0x18, j) : j;
        item.part = (i & 0xff) | (number << CAR_PART_INDEX_SHIFT);
        car_dropouts->items.push_back(item);
    }
    return true;
}

// The car's init into the save's struct: the settings by member, the tyres as their index in v_tyre where tyre_indices
// is set, the speed in km/h by the mass (PS2 name; returns nothing: the original leaves eax as the this pointer)
// FUNCTION: GAME 0x4272f0
void C_car::WriteSaveStruct(STCars *save, S_CARINIT *init, bool tyre_indices)
{
    int i;

    save->ai_car = !(detail_flags & VEHDETAIL_PLAYER);
    save->mass = init->mass;
    save->engine_power = init->engine_power;
    save->power_pct = init->power_pct;
    save->power_rotations = init->power_rotations;
    save->max_rotations = init->max_rotations;
    save->min_rotations = init->min_rotations;
    save->moment_peak = init->moment_peak;
    save->moment_at_idle = init->moment_at_idle;
    save->moment_at_max = init->moment_at_max;
    save->peak_start_rotations = init->peak_start_rotations;
    save->peak_end_rotations = init->peak_end_rotations;
    save->engine_braking = init->engine_braking;
    save->engine_inertia = init->engine_inertia;
    save->clutch_moment = init->clutch_moment;
    save->clutch_disengage_time = init->clutch_disengage_time;
    save->clutch_engage_time = init->clutch_engage_time;
    save->clutch_slip_rotations = init->clutch_slip_rotations;
    save->clutch_bite_rotations = init->clutch_bite_rotations;
    save->clutch_full_rotations = init->clutch_full_rotations;
    save->num_gears = init->num_gears;
    for (i = 11; i--; )
    {
        save->gears[i].gear_ratio = init->gear_ratios[i];
        save->gears[i].upshift_rotations_pct = init->upshift_rotations_pct[i];
        save->gears[i].downshift_rotations_pct = init->downshift_rotations_pct[i];
    }
    save->drag_coef = init->drag_coef;
    save->drag_area = init->drag_area;
    save->downforce_front_coef = init->downforce_front_coef;
    save->downforce_front_area = init->downforce_front_area;
    save->downforce_rear_coef = init->downforce_rear_coef;
    save->downforce_rear_area = init->downforce_rear_area;
    save->steer_max_slow = init->steer_max_slow;
    save->steer_max_fast = init->steer_max_fast;
    save->steer_diff_max = init->steer_diff_max;
    save->steer_speed_slow = init->steer_speed_slow;
    save->steer_back_speed_slow = init->steer_back_speed_slow;
    save->steer_speed_fast = init->steer_speed_fast;
    save->steer_back_speed_fast = init->steer_back_speed_fast;
    save->center_of_mass_frac_x = init->center_of_mass_frac_x;
    save->center_of_mass_frac_y = init->center_of_mass_frac_y;
    save->center_of_mass_frac_z = init->center_of_mass_frac_z;
    save->gravity = init->gravity;
    save->fuel_consumption = init->fuel_consumption;
    save->tank_size = init->tank_size;
    for (i = 10; i--; )
    {
        save->wheels[i].spring_stiffness = init->spring_stiffness[i];
        save->wheels[i].spring_length = init->spring_length[i];
        save->wheels[i].damping_extend = init->damping_extend[i];
        save->wheels[i].damping_compress = init->damping_compress[i];
        if (tyre_indices)
        {
            int k;
            for (k = v_tyre.size(); k--;)
                if (init->tyre_id[i] == v_tyre[k].id)
                    break;
            if (k < 0)
                k = 0;
            save->wheels[i].tyre_id = k;
        }
        else
            save->wheels[i].tyre_id = init->tyre_id[i];
        save->wheels[i].grip_max = init->grip_max[i];
        save->wheels[i].slip_angle = init->slip_angle[i];
        save->wheels[i].skid_factor = init->skid_factor[i];
        save->wheels[i].spin_speed = init->spin_speed[i];
        save->wheels[i].grip_long_min = init->grip_long_min[i];
        save->wheels[i].grip_long_max = init->grip_long_max[i];
        save->wheels[i].grip_lat_min = init->grip_lat_min[i];
        save->wheels[i].grip_lat_max = init->grip_lat_max[i];
        save->wheels[i].rolling_friction = init->rolling_friction[i];
        save->wheels[i].flat_grip_max = init->flat_grip_max[i];
        save->wheels[i].flat_slip_angle = init->flat_slip_angle[i];
        save->wheels[i].flat_skid_factor = init->flat_skid_factor[i];
        save->wheels[i].flat_spin_speed = init->flat_spin_speed[i];
        save->wheels[i].flat_grip_long_min = init->flat_grip_long_min[i];
        save->wheels[i].flat_grip_long_max = init->flat_grip_long_max[i];
        save->wheels[i].flat_grip_lat_min = init->flat_grip_lat_min[i];
        save->wheels[i].flat_grip_lat_max = init->flat_grip_lat_max[i];
        save->wheels[i].flat_rolling_friction = init->flat_rolling_friction[i];
        save->wheels[i].steer_pct = init->steer_pct[i];
        save->wheels[i].axle_drive = init->axle_drive[i];
        save->wheels[i].axle_steered = init->axle_steered[i];
        save->wheels[i].axle_handbrake = init->axle_handbrake[i];
        save->wheels[i].brake_pct_left = init->brake_pct_left[i];
        save->wheels[i].brake_pct_right = init->brake_pct_right[i];
        save->wheels[i].skid_angle = init->skid_angle[i];
        save->wheels[i].skid_snd_angle_min = init->skid_snd_angle_min[i];
        save->wheels[i].skid_snd_angle_max = init->skid_snd_angle_max[i];
    }
    save->inertia_y = init->inertia_y;
    save->inertia_z = init->inertia_z;
    save->inertia_x = init->inertia_x;
    save->brake_force = init->brake_force;
    save->brake_ramp_time = init->brake_ramp_time;
    save->handbrake_force = init->handbrake_force;
    save->handbrake_ramp_time = init->handbrake_ramp_time;
    save->own_body_material = init->own_body_material;
    save->body_friction = init->body_friction;
    save->body_bounce = init->body_bounce;
    save->traction_control_gear = init->traction_control_gear;
    save->antilock = init->antilock;
    save->stability_control = init->stability_control;
    save->fixed_steering = init->fixed_steering;
    save->strip_speed = init->strip_speed;
    save->has_roof = init->has_roof;
    save->exhaust_particle = init->exhaust_particle;
    save->max_speed = init->max_speed;
    save->exhaust_speed_min = init->exhaust_speed_min;
    save->exhaust_speed_max = init->exhaust_speed_max;
    save->unknown_607 = init->unknown_610;
    save->unknown_60b = init->unknown_614;
    save->unknown_60f = init->unknown_618;
    save->unknown_613 = init->unknown_61c;
    save->own_bumps = init->own_bumps;
    save->bump_flat_max = init->bump_flat_max;
    save->bump_flat_min = init->bump_flat_min;
    save->bump_len_max = init->bump_len_max;
    save->bump_len_min = init->bump_len_min;
    save->bump_height_max = init->bump_height_max;
    save->motor_full_speed = init->motor_full_speed;
    save->motor_min_speed = init->motor_min_speed;
    save->motor_max_energy = init->motor_max_energy;
    save->motor_absorb_pct = init->motor_absorb_pct;
    save->motor_min_power_factor = init->motor_min_power_factor;
    save->smoke_energy = init->smoke_energy;
    save->heavy_smoke_energy = init->heavy_smoke_energy;
    save->smoke_max_speed = init->smoke_max_speed;
    save->smoke_particle = init->smoke_particle;
    save->heavy_smoke_particle = init->heavy_smoke_particle;
    save->gearbox_full_speed = init->gearbox_full_speed;
    save->gearbox_min_speed = init->gearbox_min_speed;
    save->gearbox_max_energy = init->gearbox_max_energy;
    save->gearbox_absorb_pct = init->gearbox_absorb_pct;
    save->wheel_full_speed = init->wheel_full_speed;
    save->wheel_min_speed = init->wheel_min_speed;
    save->wheel_max_energy = init->wheel_max_energy;
    save->wheel_absorb_pct = init->wheel_absorb_pct;
    save->wheel_bend_angle_max = init->wheel_bend_angle_max;
    save->wheel_bend_energy = init->wheel_bend_energy;
    save->body_full_speed = init->body_full_speed;
    save->body_min_speed = init->body_min_speed;
    save->body_absorb_pct = init->body_absorb_pct;
    save->body_max_deform_x = init->body_max_deform_x;
    save->body_max_deform_y = init->body_max_deform_y;
    save->body_max_deform_z = init->body_max_deform_z;
    save->bumper_full_speed = init->bumper_full_speed;
    save->bumper_min_speed = init->bumper_min_speed;
    save->bumper_max_energy = init->bumper_max_energy;
    save->bumper_absorb_pct = init->bumper_absorb_pct;
    save->bumper_max_deform_x = init->bumper_max_deform_x;
    save->bumper_max_deform_y = init->bumper_max_deform_y;
    save->bumper_max_deform_z = init->bumper_max_deform_z;
    save->glass_full_speed = init->glass_full_speed;
    save->glass_min_speed = init->glass_min_speed;
    save->glass_max_energy = init->glass_max_energy;
    save->glass_absorb_pct = init->glass_absorb_pct;
    save->glass_max_deform_x = init->glass_max_deform_x;
    save->glass_max_deform_y = init->glass_max_deform_y;
    save->glass_max_deform_z = init->glass_max_deform_z;
    save->glass_break_energy = init->glass_break_energy;
    lstrcpy(save->glass_texture, init->glass_texture);
    lstrcpy(save->glass_alpha_texture, init->glass_alpha_texture);
    save->light_full_speed = init->light_full_speed;
    save->light_min_speed = init->light_min_speed;
    save->light_max_energy = init->light_max_energy;
    save->light_break_energy = init->light_break_energy;
    save->light_absorb_pct = init->light_absorb_pct;
    save->light_max_deform_x = init->light_max_deform_x;
    save->light_max_deform_y = init->light_max_deform_y;
    save->light_max_deform_z = init->light_max_deform_z;
    save->spz_full_speed = init->spz_full_speed;
    save->spz_min_speed = init->spz_min_speed;
    save->spz_max_energy = init->spz_max_energy;
    save->spz_absorb_pct = init->spz_absorb_pct;
    save->spz_max_deform_x = init->spz_max_deform_x;
    save->spz_max_deform_y = init->spz_max_deform_y;
    save->spz_max_deform_z = init->spz_max_deform_z;
    save->mirror_full_speed = init->mirror_full_speed;
    save->mirror_min_speed = init->mirror_min_speed;
    save->mirror_max_energy = init->mirror_max_energy;
    save->mirror_absorb_pct = init->mirror_absorb_pct;
    save->mirror_max_deform_x = init->mirror_max_deform_x;
    save->mirror_max_deform_y = init->mirror_max_deform_y;
    save->mirror_max_deform_z = init->mirror_max_deform_z;
    save->wing_full_speed = init->wing_full_speed;
    save->wing_min_speed = init->wing_min_speed;
    save->wing_max_energy = init->wing_max_energy;
    save->wing_absorb_pct = init->wing_absorb_pct;
    save->wing_max_deform_x = init->wing_max_deform_x;
    save->wing_max_deform_y = init->wing_max_deform_y;
    save->wing_max_deform_z = init->wing_max_deform_z;
    save->door_full_speed = init->door_full_speed;
    save->door_min_speed = init->door_min_speed;
    save->door_max_energy = init->door_max_energy;
    save->door_absorb_pct = init->door_absorb_pct;
    save->door_max_deform_x = init->door_max_deform_x;
    save->door_max_deform_y = init->door_max_deform_y;
    save->door_max_deform_z = init->door_max_deform_z;
    save->roof_full_speed = init->roof_full_speed;
    save->roof_min_speed = init->roof_min_speed;
    save->roof_max_energy = init->roof_max_energy;
    save->roof_absorb_pct = init->roof_absorb_pct;
    save->roof_max_deform_x = init->roof_max_deform_x;
    save->roof_max_deform_y = init->roof_max_deform_y;
    save->roof_max_deform_z = init->roof_max_deform_z;
    save->skid_spin_speed = init->skid_spin_speed;
    save->skid_spin_range = init->skid_spin_range;
    save->skid_volume_rate = init->skid_volume_rate;
    save->load_moment_min_pct = init->load_moment_min_pct;
    save->load_moment_max_pct = init->load_moment_max_pct;
    save->load_rise_rate = init->load_rise_rate;
    save->load_fall_rate = init->load_fall_rate;
    lstrcpy(save->engine_switch_names_a[0], init->engine_switch_names_a[0]);
    lstrcpy(save->engine_switch_names_a[1], init->engine_switch_names_a[1]);
    lstrcpy(save->engine_switch_names_a[2], init->engine_switch_names_a[2]);
    lstrcpy(save->snd_a.idle_name, init->idle_name_a);
    lstrcpy(save->snd_a.environment_name, init->environment_name_a);
    lstrcpy(save->snd_a.sound_names[0], init->sound_names_a[0]);
    lstrcpy(save->snd_a.sound_names[1], init->sound_names_a[1]);
    lstrcpy(save->snd_a.sound_names[2], init->sound_names_a[2]);
    lstrcpy(save->snd_a.sound_names[3], init->sound_names_a[3]);
    lstrcpy(save->snd_a.sound_names[4], init->sound_names_a[4]);
    lstrcpy(save->snd_a.sound_names[5], init->sound_names_a[5]);
    lstrcpy(save->snd_a.sound_names[6], init->sound_names_a[6]);
    lstrcpy(save->snd_a.sound_names[7], init->sound_names_a[7]);
    lstrcpy(save->snd_a.sound_names[8], init->sound_names_a[8]);
    lstrcpy(save->snd_a.sound_names[9], init->sound_names_a[9]);
    for (i = 5; i--; )
    {
        lstrcpy(save->snd_a.set0[i].name, init->curve_names_a[0][i]);
        save->snd_a.set0[i].pitch_min = init->curves_a[0].pitch_min[i];
        save->snd_a.set0[i].pitch_max = init->curves_a[0].pitch_max[i];
        save->snd_a.set0[i].rev_a_min = init->curves_a[0].rev_a_min[i];
        save->snd_a.set0[i].rev_a_max = init->curves_a[0].rev_a_max[i];
        save->snd_a.set0[i].rev_b_min = init->curves_a[0].rev_b_min[i];
        save->snd_a.set0[i].rev_b_max = init->curves_a[0].rev_b_max[i];
        save->snd_a.set0[i].vol_min = init->curves_a[0].vol_min[i];
        save->snd_a.set0[i].vol_max = init->curves_a[0].vol_max[i];
        save->snd_a.set0[i].flag = init->curves_a[0].flag[i];
    }
    for (i = 5; i--; )
    {
        lstrcpy(save->snd_a.set1[i].name, init->curve_names_a[1][i]);
        save->snd_a.set1[i].pitch_min = init->curves_a[1].pitch_min[i];
        save->snd_a.set1[i].pitch_max = init->curves_a[1].pitch_max[i];
        save->snd_a.set1[i].rev_a_min = init->curves_a[1].rev_a_min[i];
        save->snd_a.set1[i].rev_a_max = init->curves_a[1].rev_a_max[i];
        save->snd_a.set1[i].rev_b_min = init->curves_a[1].rev_b_min[i];
        save->snd_a.set1[i].rev_b_max = init->curves_a[1].rev_b_max[i];
        save->snd_a.set1[i].vol_min = init->curves_a[1].vol_min[i];
        save->snd_a.set1[i].vol_max = init->curves_a[1].vol_max[i];
        save->snd_a.set1[i].flag = init->curves_a[1].flag[i];
    }
    for (i = 5; i--; )
    {
        lstrcpy(save->snd_a.set2[i].name, init->curve_names_a[2][i]);
        save->snd_a.set2[i].pitch_min = init->curves_a2.pitch_min[i];
        save->snd_a.set2[i].pitch_max = init->curves_a2.pitch_max[i];
        save->snd_a.set2[i].rev_a_min = init->curves_a2.rev_a_min[i];
        save->snd_a.set2[i].rev_a_max = init->curves_a2.rev_a_max[i];
        save->snd_a.set2[i].rev_b_min = init->curves_a2.rev_b_min[i];
        save->snd_a.set2[i].rev_b_max = init->curves_a2.rev_b_max[i];
        save->snd_a.set2[i].vol_min = init->curves_a2.vol_min[i];
        save->snd_a.set2[i].vol_max = init->curves_a2.vol_max[i];
    }
    save->snd_a.idle_rotations_max_pct = init->idle_rotations_max_pct_a;
    save->snd_a.idle_volume = init->idle_volume_a;
    save->snd_a.environment_pitch_min = init->environment_pitch_min_a;
    save->snd_a.environment_pitch_max = init->environment_pitch_max_a;
    save->snd_a.environment_speed_min_pct = init->environment_speed_min_pct_a;
    save->snd_a.environment_speed_full_pct = init->environment_speed_full_pct_a;
    save->snd_a.environment_volume = init->environment_volume_a;
    for (i = 4; i--; )
    {
        lstrcpy(save->snd_a.recs[i].crash_1_names, init->crash_1_names_a[i]);
        lstrcpy(save->snd_a.recs[i].crash_2_names, init->crash_2_names_a[i]);
        save->snd_a.recs[i].crash_speeds = init->crash_speeds_a[i];
        save->snd_a.recs[i].crash_airborne = init->crash_airborne_a[i];
    }
    lstrcpy(save->door_names_a[0], init->door_names_a[0]);
    lstrcpy(save->door_names_a[1], init->door_names_a[1]);
    lstrcpy(save->engine_switch_names_b[0], init->engine_switch_names_b[0]);
    lstrcpy(save->engine_switch_names_b[1], init->engine_switch_names_b[1]);
    lstrcpy(save->engine_switch_names_b[2], init->engine_switch_names_b[2]);
    lstrcpy(save->engine_ai_name_b, init->engine_ai_name_b);
    lstrcpy(save->snd_b.idle_name, init->idle_name_b);
    lstrcpy(save->snd_b.environment_name, init->environment_name_b);
    lstrcpy(save->snd_b.sound_names[0], init->sound_names_b[0]);
    lstrcpy(save->snd_b.sound_names[1], init->sound_names_b[1]);
    lstrcpy(save->snd_b.sound_names[2], init->sound_names_b[2]);
    lstrcpy(save->snd_b.sound_names[3], init->sound_names_b[3]);
    lstrcpy(save->snd_b.sound_names[4], init->sound_names_b[4]);
    lstrcpy(save->snd_b.sound_names[5], init->sound_names_b[5]);
    lstrcpy(save->snd_b.sound_names[6], init->sound_names_b[6]);
    lstrcpy(save->snd_b.sound_names[7], init->sound_names_b[7]);
    lstrcpy(save->snd_b.sound_names[8], init->sound_names_b[8]);
    lstrcpy(save->snd_b.sound_names[9], init->sound_names_b[9]);
    save->engine_ai_pitch_min_b = init->engine_ai_pitch_min_b;
    save->engine_ai_pitch_max_b = init->engine_ai_pitch_max_b;
    save->engine_ai_rotations_full_pct_b = init->engine_ai_rotations_full_pct_b;
    save->engine_ai_volume_b = init->engine_ai_volume_b;
    for (i = 5; i--; )
    {
        lstrcpy(save->snd_b.set0[i].name, init->curve_names_b[0][i]);
        save->snd_b.set0[i].pitch_min = init->curves_b[0].pitch_min[i];
        save->snd_b.set0[i].pitch_max = init->curves_b[0].pitch_max[i];
        save->snd_b.set0[i].rev_a_min = init->curves_b[0].rev_a_min[i];
        save->snd_b.set0[i].rev_a_max = init->curves_b[0].rev_a_max[i];
        save->snd_b.set0[i].rev_b_min = init->curves_b[0].rev_b_min[i];
        save->snd_b.set0[i].rev_b_max = init->curves_b[0].rev_b_max[i];
        save->snd_b.set0[i].vol_min = init->curves_b[0].vol_min[i];
        save->snd_b.set0[i].vol_max = init->curves_b[0].vol_max[i];
        save->snd_b.set0[i].flag = init->curves_b[0].flag[i];
    }
    for (i = 5; i--; )
    {
        lstrcpy(save->snd_b.set1[i].name, init->curve_names_b[1][i]);
        save->snd_b.set1[i].pitch_min = init->curves_b[1].pitch_min[i];
        save->snd_b.set1[i].pitch_max = init->curves_b[1].pitch_max[i];
        save->snd_b.set1[i].rev_a_min = init->curves_b[1].rev_a_min[i];
        save->snd_b.set1[i].rev_a_max = init->curves_b[1].rev_a_max[i];
        save->snd_b.set1[i].rev_b_min = init->curves_b[1].rev_b_min[i];
        save->snd_b.set1[i].rev_b_max = init->curves_b[1].rev_b_max[i];
        save->snd_b.set1[i].vol_min = init->curves_b[1].vol_min[i];
        save->snd_b.set1[i].vol_max = init->curves_b[1].vol_max[i];
        save->snd_b.set1[i].flag = init->curves_b[1].flag[i];
    }
    for (i = 5; i--; )
    {
        lstrcpy(save->snd_b.set2[i].name, init->curve_names_b[2][i]);
        save->snd_b.set2[i].pitch_min = init->curves_b2.pitch_min[i];
        save->snd_b.set2[i].pitch_max = init->curves_b2.pitch_max[i];
        save->snd_b.set2[i].rev_a_min = init->curves_b2.rev_a_min[i];
        save->snd_b.set2[i].rev_a_max = init->curves_b2.rev_a_max[i];
        save->snd_b.set2[i].rev_b_min = init->curves_b2.rev_b_min[i];
        save->snd_b.set2[i].rev_b_max = init->curves_b2.rev_b_max[i];
        save->snd_b.set2[i].vol_min = init->curves_b2.vol_min[i];
        save->snd_b.set2[i].vol_max = init->curves_b2.vol_max[i];
    }
    save->snd_b.idle_rotations_max_pct = init->idle_rotations_max_pct_b;
    save->snd_b.idle_volume = init->idle_volume_b;
    save->snd_b.environment_pitch_min = init->environment_pitch_min_b;
    save->snd_b.environment_pitch_max = init->environment_pitch_max_b;
    save->snd_b.environment_speed_min_pct = init->environment_speed_min_pct_b;
    save->snd_b.environment_speed_full_pct = init->environment_speed_full_pct_b;
    save->snd_b.environment_volume = init->environment_volume_b;
    for (i = 4; i--; )
    {
        lstrcpy(save->snd_b.recs[i].crash_1_names, init->crash_1_names_b[i]);
        lstrcpy(save->snd_b.recs[i].crash_2_names, init->crash_2_names_b[i]);
        save->snd_b.recs[i].crash_speeds = init->crash_speeds_b[i];
        save->snd_b.recs[i].crash_airborne = init->crash_airborne_b[i];
    }
    lstrcpy(save->door_names_b[0], init->door_names_b[0]);
    lstrcpy(save->door_names_b[1], init->door_names_b[1]);
    save->car_max_energy = car_energy_params.z;
    save->car_full_speed = 3.6f / mass * car_energy_params.x;
    save->car_min_speed = 3.6f / mass * car_energy_params.y;
    save->car_absorb_pct = car_absorb_pct;
}

// The save's struct into the car's init, the reverse (tyres by their id in v_tyre, 0 for an index out of range)
// FUNCTION: GAME 0x428380
void C_car::ReadSaveStruct(STCars *save, S_CARINIT *init, bool tyre_indices)
{
    int i;

    init->mass = save->mass;
    init->engine_power = save->engine_power;
    init->power_pct = save->power_pct;
    init->power_rotations = save->power_rotations;
    init->max_rotations = save->max_rotations;
    init->min_rotations = save->min_rotations;
    init->moment_peak = save->moment_peak;
    init->moment_at_idle = save->moment_at_idle;
    init->moment_at_max = save->moment_at_max;
    init->peak_start_rotations = save->peak_start_rotations;
    init->peak_end_rotations = save->peak_end_rotations;
    init->engine_braking = save->engine_braking;
    init->engine_inertia = save->engine_inertia;
    init->clutch_moment = save->clutch_moment;
    init->clutch_disengage_time = save->clutch_disengage_time;
    init->clutch_engage_time = save->clutch_engage_time;
    init->clutch_slip_rotations = save->clutch_slip_rotations;
    init->clutch_bite_rotations = save->clutch_bite_rotations;
    init->clutch_full_rotations = save->clutch_full_rotations;
    init->num_gears = save->num_gears;
    for (i = 11; i--; )
    {
        init->gear_ratios[i] = save->gears[i].gear_ratio;
        init->upshift_rotations_pct[i] = save->gears[i].upshift_rotations_pct;
        init->downshift_rotations_pct[i] = save->gears[i].downshift_rotations_pct;
    }
    init->drag_coef = save->drag_coef;
    init->drag_area = save->drag_area;
    init->downforce_front_coef = save->downforce_front_coef;
    init->downforce_front_area = save->downforce_front_area;
    init->downforce_rear_coef = save->downforce_rear_coef;
    init->downforce_rear_area = save->downforce_rear_area;
    init->steer_max_slow = save->steer_max_slow;
    init->steer_max_fast = save->steer_max_fast;
    init->steer_diff_max = save->steer_diff_max;
    init->steer_speed_slow = save->steer_speed_slow;
    init->steer_speed_fast = save->steer_speed_fast;
    init->steer_back_speed_slow = save->steer_back_speed_slow;
    init->steer_back_speed_fast = save->steer_back_speed_fast;
    init->center_of_mass_frac_x = save->center_of_mass_frac_x;
    init->center_of_mass_frac_y = save->center_of_mass_frac_y;
    init->center_of_mass_frac_z = save->center_of_mass_frac_z;
    init->gravity = save->gravity;
    init->fuel_consumption = save->fuel_consumption;
    init->tank_size = save->tank_size;
    for (i = 10; i--; )
    {
        init->spring_stiffness[i] = save->wheels[i].spring_stiffness;
        init->spring_length[i] = save->wheels[i].spring_length;
        init->damping_extend[i] = save->wheels[i].damping_extend;
        init->damping_compress[i] = save->wheels[i].damping_compress;
        if (tyre_indices)
        {
            if (save->wheels[i].tyre_id < v_tyre.size() && save->wheels[i].tyre_id >= 0)
                init->tyre_id[i] = v_tyre[save->wheels[i].tyre_id].id;
            else
                init->tyre_id[i] = 0;
        }
        else
            init->tyre_id[i] = save->wheels[i].tyre_id;
        init->grip_max[i] = save->wheels[i].grip_max;
        init->slip_angle[i] = save->wheels[i].slip_angle;
        init->skid_factor[i] = save->wheels[i].skid_factor;
        init->spin_speed[i] = save->wheels[i].spin_speed;
        init->grip_long_min[i] = save->wheels[i].grip_long_min;
        init->grip_long_max[i] = save->wheels[i].grip_long_max;
        init->grip_lat_min[i] = save->wheels[i].grip_lat_min;
        init->grip_lat_max[i] = save->wheels[i].grip_lat_max;
        init->rolling_friction[i] = save->wheels[i].rolling_friction;
        init->flat_grip_max[i] = save->wheels[i].flat_grip_max;
        init->flat_slip_angle[i] = save->wheels[i].flat_slip_angle;
        init->flat_skid_factor[i] = save->wheels[i].flat_skid_factor;
        init->flat_spin_speed[i] = save->wheels[i].flat_spin_speed;
        init->flat_grip_long_min[i] = save->wheels[i].flat_grip_long_min;
        init->flat_grip_long_max[i] = save->wheels[i].flat_grip_long_max;
        init->flat_grip_lat_min[i] = save->wheels[i].flat_grip_lat_min;
        init->flat_grip_lat_max[i] = save->wheels[i].flat_grip_lat_max;
        init->flat_rolling_friction[i] = save->wheels[i].flat_rolling_friction;
        init->steer_pct[i] = save->wheels[i].steer_pct;
        init->axle_drive[i] = save->wheels[i].axle_drive;
        init->axle_steered[i] = save->wheels[i].axle_steered;
        init->axle_handbrake[i] = save->wheels[i].axle_handbrake;
        init->brake_pct_left[i] = save->wheels[i].brake_pct_left;
        init->brake_pct_right[i] = save->wheels[i].brake_pct_right;
        init->skid_angle[i] = save->wheels[i].skid_angle;
        init->skid_snd_angle_min[i] = save->wheels[i].skid_snd_angle_min;
        init->skid_snd_angle_max[i] = save->wheels[i].skid_snd_angle_max;
    }
    init->inertia_y = save->inertia_y;
    init->inertia_z = save->inertia_z;
    init->inertia_x = save->inertia_x;
    init->brake_force = save->brake_force;
    init->brake_ramp_time = save->brake_ramp_time;
    init->handbrake_force = save->handbrake_force;
    init->handbrake_ramp_time = save->handbrake_ramp_time;
    init->own_body_material = save->own_body_material;
    init->body_friction = save->body_friction;
    init->body_bounce = save->body_bounce;
    init->traction_control_gear = save->traction_control_gear;
    init->antilock = save->antilock;
    init->stability_control = save->stability_control;
    init->fixed_steering = save->fixed_steering;
    init->strip_speed = save->strip_speed;
    init->has_roof = save->has_roof;
    init->exhaust_particle = save->exhaust_particle;
    init->max_speed = save->max_speed;
    init->exhaust_speed_min = save->exhaust_speed_min;
    init->exhaust_speed_max = save->exhaust_speed_max;
    init->unknown_610 = save->unknown_607;
    init->unknown_614 = save->unknown_60b;
    init->unknown_618 = save->unknown_60f;
    init->unknown_61c = save->unknown_613;
    init->own_bumps = save->own_bumps;
    init->bump_flat_max = save->bump_flat_max;
    init->bump_flat_min = save->bump_flat_min;
    init->bump_len_max = save->bump_len_max;
    init->bump_len_min = save->bump_len_min;
    init->bump_height_max = save->bump_height_max;
    init->motor_full_speed = save->motor_full_speed;
    init->motor_min_speed = save->motor_min_speed;
    init->motor_max_energy = save->motor_max_energy;
    init->motor_absorb_pct = save->motor_absorb_pct;
    init->motor_min_power_factor = save->motor_min_power_factor;
    init->smoke_energy = save->smoke_energy;
    init->heavy_smoke_energy = save->heavy_smoke_energy;
    init->smoke_max_speed = save->smoke_max_speed;
    init->smoke_particle = save->smoke_particle;
    init->heavy_smoke_particle = save->heavy_smoke_particle;
    init->gearbox_full_speed = save->gearbox_full_speed;
    init->gearbox_min_speed = save->gearbox_min_speed;
    init->gearbox_max_energy = save->gearbox_max_energy;
    init->gearbox_absorb_pct = save->gearbox_absorb_pct;
    init->wheel_full_speed = save->wheel_full_speed;
    init->wheel_min_speed = save->wheel_min_speed;
    init->wheel_max_energy = save->wheel_max_energy;
    init->wheel_absorb_pct = save->wheel_absorb_pct;
    init->wheel_bend_angle_max = save->wheel_bend_angle_max;
    init->wheel_bend_energy = save->wheel_bend_energy;
    init->body_full_speed = save->body_full_speed;
    init->body_min_speed = save->body_min_speed;
    init->body_absorb_pct = save->body_absorb_pct;
    init->body_max_deform_x = save->body_max_deform_x;
    init->body_max_deform_y = save->body_max_deform_y;
    init->body_max_deform_z = save->body_max_deform_z;
    init->bumper_full_speed = save->bumper_full_speed;
    init->bumper_min_speed = save->bumper_min_speed;
    init->bumper_max_energy = save->bumper_max_energy;
    init->bumper_absorb_pct = save->bumper_absorb_pct;
    init->bumper_max_deform_x = save->bumper_max_deform_x;
    init->bumper_max_deform_y = save->bumper_max_deform_y;
    init->bumper_max_deform_z = save->bumper_max_deform_z;
    init->glass_full_speed = save->glass_full_speed;
    init->glass_min_speed = save->glass_min_speed;
    init->glass_max_energy = save->glass_max_energy;
    init->glass_absorb_pct = save->glass_absorb_pct;
    init->glass_max_deform_x = save->glass_max_deform_x;
    init->glass_max_deform_y = save->glass_max_deform_y;
    init->glass_max_deform_z = save->glass_max_deform_z;
    init->glass_break_energy = save->glass_break_energy;
    init->light_full_speed = save->light_full_speed;
    init->light_min_speed = save->light_min_speed;
    init->light_max_energy = save->light_max_energy;
    init->light_break_energy = save->light_break_energy;
    init->light_absorb_pct = save->light_absorb_pct;
    init->light_max_deform_x = save->light_max_deform_x;
    init->light_max_deform_y = save->light_max_deform_y;
    init->light_max_deform_z = save->light_max_deform_z;
    init->spz_full_speed = save->spz_full_speed;
    init->spz_min_speed = save->spz_min_speed;
    init->spz_max_energy = save->spz_max_energy;
    init->spz_absorb_pct = save->spz_absorb_pct;
    init->spz_max_deform_x = save->spz_max_deform_x;
    init->spz_max_deform_y = save->spz_max_deform_y;
    init->spz_max_deform_z = save->spz_max_deform_z;
    init->mirror_full_speed = save->mirror_full_speed;
    init->mirror_min_speed = save->mirror_min_speed;
    init->mirror_max_energy = save->mirror_max_energy;
    init->mirror_absorb_pct = save->mirror_absorb_pct;
    init->mirror_max_deform_x = save->mirror_max_deform_x;
    init->mirror_max_deform_y = save->mirror_max_deform_y;
    init->mirror_max_deform_z = save->mirror_max_deform_z;
    init->wing_full_speed = save->wing_full_speed;
    init->wing_min_speed = save->wing_min_speed;
    init->wing_max_energy = save->wing_max_energy;
    init->wing_absorb_pct = save->wing_absorb_pct;
    init->wing_max_deform_x = save->wing_max_deform_x;
    init->wing_max_deform_y = save->wing_max_deform_y;
    init->wing_max_deform_z = save->wing_max_deform_z;
    init->door_full_speed = save->door_full_speed;
    init->door_min_speed = save->door_min_speed;
    init->door_max_energy = save->door_max_energy;
    init->door_absorb_pct = save->door_absorb_pct;
    init->door_max_deform_x = save->door_max_deform_x;
    init->door_max_deform_y = save->door_max_deform_y;
    init->door_max_deform_z = save->door_max_deform_z;
    init->roof_full_speed = save->roof_full_speed;
    init->roof_min_speed = save->roof_min_speed;
    init->roof_max_energy = save->roof_max_energy;
    init->roof_absorb_pct = save->roof_absorb_pct;
    init->roof_max_deform_x = save->roof_max_deform_x;
    init->roof_max_deform_y = save->roof_max_deform_y;
    init->roof_max_deform_z = save->roof_max_deform_z;
    lstrcpy(init->glass_texture, save->glass_texture);
    lstrcpy(init->glass_alpha_texture, save->glass_alpha_texture);
    init->skid_spin_speed = save->skid_spin_speed;
    init->skid_spin_range = save->skid_spin_range;
    init->skid_volume_rate = save->skid_volume_rate;
    init->load_moment_min_pct = save->load_moment_min_pct;
    init->load_moment_max_pct = save->load_moment_max_pct;
    init->load_rise_rate = save->load_rise_rate;
    init->load_fall_rate = save->load_fall_rate;
    lstrcpy(init->engine_switch_names_a[0], save->engine_switch_names_a[0]);
    lstrcpy(init->engine_switch_names_a[1], save->engine_switch_names_a[1]);
    lstrcpy(init->engine_switch_names_a[2], save->engine_switch_names_a[2]);
    lstrcpy(init->idle_name_a, save->snd_a.idle_name);
    lstrcpy(init->environment_name_a, save->snd_a.environment_name);
    lstrcpy(init->sound_names_a[0], save->snd_a.sound_names[0]);
    lstrcpy(init->sound_names_a[1], save->snd_a.sound_names[1]);
    lstrcpy(init->sound_names_a[2], save->snd_a.sound_names[2]);
    lstrcpy(init->sound_names_a[3], save->snd_a.sound_names[3]);
    lstrcpy(init->sound_names_a[4], save->snd_a.sound_names[4]);
    lstrcpy(init->sound_names_a[5], save->snd_a.sound_names[5]);
    lstrcpy(init->sound_names_a[6], save->snd_a.sound_names[6]);
    lstrcpy(init->sound_names_a[7], save->snd_a.sound_names[7]);
    lstrcpy(init->sound_names_a[8], save->snd_a.sound_names[8]);
    lstrcpy(init->sound_names_a[9], save->snd_a.sound_names[9]);
    for (i = 5; i--; )
    {
        lstrcpy(init->curve_names_a[0][i], save->snd_a.set0[i].name);
        init->curves_a[0].pitch_min[i] = save->snd_a.set0[i].pitch_min;
        init->curves_a[0].pitch_max[i] = save->snd_a.set0[i].pitch_max;
        init->curves_a[0].rev_a_min[i] = save->snd_a.set0[i].rev_a_min;
        init->curves_a[0].rev_a_max[i] = save->snd_a.set0[i].rev_a_max;
        init->curves_a[0].rev_b_min[i] = save->snd_a.set0[i].rev_b_min;
        init->curves_a[0].rev_b_max[i] = save->snd_a.set0[i].rev_b_max;
        init->curves_a[0].vol_min[i] = save->snd_a.set0[i].vol_min;
        init->curves_a[0].vol_max[i] = save->snd_a.set0[i].vol_max;
        init->curves_a[0].flag[i] = save->snd_a.set0[i].flag;
    }
    for (i = 5; i--; )
    {
        lstrcpy(init->curve_names_a[1][i], save->snd_a.set1[i].name);
        init->curves_a[1].pitch_min[i] = save->snd_a.set1[i].pitch_min;
        init->curves_a[1].pitch_max[i] = save->snd_a.set1[i].pitch_max;
        init->curves_a[1].rev_a_min[i] = save->snd_a.set1[i].rev_a_min;
        init->curves_a[1].rev_a_max[i] = save->snd_a.set1[i].rev_a_max;
        init->curves_a[1].rev_b_min[i] = save->snd_a.set1[i].rev_b_min;
        init->curves_a[1].rev_b_max[i] = save->snd_a.set1[i].rev_b_max;
        init->curves_a[1].vol_min[i] = save->snd_a.set1[i].vol_min;
        init->curves_a[1].vol_max[i] = save->snd_a.set1[i].vol_max;
        init->curves_a[1].flag[i] = save->snd_a.set1[i].flag;
    }
    for (i = 5; i--; )
    {
        lstrcpy(init->curve_names_a[2][i], save->snd_a.set2[i].name);
        init->curves_a2.pitch_min[i] = save->snd_a.set2[i].pitch_min;
        init->curves_a2.pitch_max[i] = save->snd_a.set2[i].pitch_max;
        init->curves_a2.rev_a_min[i] = save->snd_a.set2[i].rev_a_min;
        init->curves_a2.rev_a_max[i] = save->snd_a.set2[i].rev_a_max;
        init->curves_a2.rev_b_min[i] = save->snd_a.set2[i].rev_b_min;
        init->curves_a2.rev_b_max[i] = save->snd_a.set2[i].rev_b_max;
        init->curves_a2.vol_min[i] = save->snd_a.set2[i].vol_min;
        init->curves_a2.vol_max[i] = save->snd_a.set2[i].vol_max;
    }
    init->idle_rotations_max_pct_a = save->snd_a.idle_rotations_max_pct;
    init->idle_volume_a = save->snd_a.idle_volume;
    init->environment_pitch_min_a = save->snd_a.environment_pitch_min;
    init->environment_pitch_max_a = save->snd_a.environment_pitch_max;
    init->environment_speed_min_pct_a = save->snd_a.environment_speed_min_pct;
    init->environment_speed_full_pct_a = save->snd_a.environment_speed_full_pct;
    init->environment_volume_a = save->snd_a.environment_volume;
    for (i = 4; i--; )
    {
        lstrcpy(init->crash_1_names_a[i], save->snd_a.recs[i].crash_1_names);
        lstrcpy(init->crash_2_names_a[i], save->snd_a.recs[i].crash_2_names);
        init->crash_speeds_a[i] = save->snd_a.recs[i].crash_speeds;
        init->crash_airborne_a[i] = save->snd_a.recs[i].crash_airborne;
    }
    lstrcpy(init->door_names_a[0], save->door_names_a[0]);
    lstrcpy(init->door_names_a[1], save->door_names_a[1]);
    lstrcpy(init->engine_switch_names_b[0], save->engine_switch_names_b[0]);
    lstrcpy(init->engine_switch_names_b[1], save->engine_switch_names_b[1]);
    lstrcpy(init->engine_switch_names_b[2], save->engine_switch_names_b[2]);
    lstrcpy(init->engine_ai_name_b, save->engine_ai_name_b);
    lstrcpy(init->idle_name_b, save->snd_b.idle_name);
    lstrcpy(init->environment_name_b, save->snd_b.environment_name);
    lstrcpy(init->sound_names_b[0], save->snd_b.sound_names[0]);
    lstrcpy(init->sound_names_b[1], save->snd_b.sound_names[1]);
    lstrcpy(init->sound_names_b[2], save->snd_b.sound_names[2]);
    lstrcpy(init->sound_names_b[3], save->snd_b.sound_names[3]);
    lstrcpy(init->sound_names_b[4], save->snd_b.sound_names[4]);
    lstrcpy(init->sound_names_b[5], save->snd_b.sound_names[5]);
    lstrcpy(init->sound_names_b[6], save->snd_b.sound_names[6]);
    lstrcpy(init->sound_names_b[7], save->snd_b.sound_names[7]);
    lstrcpy(init->sound_names_b[8], save->snd_b.sound_names[8]);
    lstrcpy(init->sound_names_b[9], save->snd_b.sound_names[9]);
    init->engine_ai_pitch_min_b = save->engine_ai_pitch_min_b;
    init->engine_ai_pitch_max_b = save->engine_ai_pitch_max_b;
    init->engine_ai_rotations_full_pct_b = save->engine_ai_rotations_full_pct_b;
    init->engine_ai_volume_b = save->engine_ai_volume_b;
    for (i = 5; i--; )
    {
        lstrcpy(init->curve_names_b[0][i], save->snd_b.set0[i].name);
        init->curves_b[0].pitch_min[i] = save->snd_b.set0[i].pitch_min;
        init->curves_b[0].pitch_max[i] = save->snd_b.set0[i].pitch_max;
        init->curves_b[0].rev_a_min[i] = save->snd_b.set0[i].rev_a_min;
        init->curves_b[0].rev_a_max[i] = save->snd_b.set0[i].rev_a_max;
        init->curves_b[0].rev_b_min[i] = save->snd_b.set0[i].rev_b_min;
        init->curves_b[0].rev_b_max[i] = save->snd_b.set0[i].rev_b_max;
        init->curves_b[0].vol_min[i] = save->snd_b.set0[i].vol_min;
        init->curves_b[0].vol_max[i] = save->snd_b.set0[i].vol_max;
        init->curves_b[0].flag[i] = save->snd_b.set0[i].flag;
    }
    for (i = 5; i--; )
    {
        lstrcpy(init->curve_names_b[1][i], save->snd_b.set1[i].name);
        init->curves_b[1].pitch_min[i] = save->snd_b.set1[i].pitch_min;
        init->curves_b[1].pitch_max[i] = save->snd_b.set1[i].pitch_max;
        init->curves_b[1].rev_a_min[i] = save->snd_b.set1[i].rev_a_min;
        init->curves_b[1].rev_a_max[i] = save->snd_b.set1[i].rev_a_max;
        init->curves_b[1].rev_b_min[i] = save->snd_b.set1[i].rev_b_min;
        init->curves_b[1].rev_b_max[i] = save->snd_b.set1[i].rev_b_max;
        init->curves_b[1].vol_min[i] = save->snd_b.set1[i].vol_min;
        init->curves_b[1].vol_max[i] = save->snd_b.set1[i].vol_max;
        init->curves_b[1].flag[i] = save->snd_b.set1[i].flag;
    }
    for (i = 5; i--; )
    {
        lstrcpy(init->curve_names_b[2][i], save->snd_b.set2[i].name);
        init->curves_b2.pitch_min[i] = save->snd_b.set2[i].pitch_min;
        init->curves_b2.pitch_max[i] = save->snd_b.set2[i].pitch_max;
        init->curves_b2.rev_a_min[i] = save->snd_b.set2[i].rev_a_min;
        init->curves_b2.rev_a_max[i] = save->snd_b.set2[i].rev_a_max;
        init->curves_b2.rev_b_min[i] = save->snd_b.set2[i].rev_b_min;
        init->curves_b2.rev_b_max[i] = save->snd_b.set2[i].rev_b_max;
        init->curves_b2.vol_min[i] = save->snd_b.set2[i].vol_min;
        init->curves_b2.vol_max[i] = save->snd_b.set2[i].vol_max;
    }
    init->idle_rotations_max_pct_b = save->snd_b.idle_rotations_max_pct;
    init->idle_volume_b = save->snd_b.idle_volume;
    init->environment_pitch_min_b = save->snd_b.environment_pitch_min;
    init->environment_pitch_max_b = save->snd_b.environment_pitch_max;
    init->environment_speed_min_pct_b = save->snd_b.environment_speed_min_pct;
    init->environment_speed_full_pct_b = save->snd_b.environment_speed_full_pct;
    init->environment_volume_b = save->snd_b.environment_volume;
    for (i = 4; i--; )
    {
        lstrcpy(init->crash_1_names_b[i], save->snd_b.recs[i].crash_1_names);
        lstrcpy(init->crash_2_names_b[i], save->snd_b.recs[i].crash_2_names);
        init->crash_speeds_b[i] = save->snd_b.recs[i].crash_speeds;
        init->crash_airborne_b[i] = save->snd_b.recs[i].crash_airborne;
    }
    lstrcpy(init->door_names_b[0], save->door_names_b[0]);
    lstrcpy(init->door_names_b[1], save->door_names_b[1]);
    car_energy_params.z = save->car_max_energy;
    car_energy_params.x = save->car_full_speed * mass / 3.6f;
    car_energy_params.y = save->car_min_speed * mass / 3.6f;
    car_absorb_pct = save->car_absorb_pct;
}

// PS2's order: the frame's world matrix into the model matrix, that into the inverse, inverted through the
// game's Invert (which copies the temporary from the inverse itself)
// FUNCTION: GAME 0x4293e0
const S_matrix &C_car::GetInvModelMatrix(bool update)
{
    if (update)
    {
        model_matrix = model_frame->GetMatrix();
        inv_model_matrix = model_matrix;
        inv_model_matrix.Invert();
    }
    return inv_model_matrix;
}

// The car's energy from 0 to 1 for the HUD, of the part show_energy picks (0 to 2 by the vehicle's three pairs of
// values, 3 by a body deform zone's; PS2 averages the zones, PS2 name)
// FUNCTION: GAME 0x429450
float C_car::ShowCarEnergy()
{
    if (dead)
        return 0.0f;
    switch (show_energy)
    {
    case 0:
        return gearbox_energy / gearbox_max_energy;
    case 1:
        return motor_energy / motor_max_energy;
    case 2:
        return car_energy / car_energy_params.z;
    case 3:
        for (int i = deform_zones.size(); i--;)
        {
            if (deform_zones[i].type == DEFZONE_BODY)
                return deform_zones[i].energy / deform_zones[i].max_energy;
        }
        break;
    }
    return 1.0f;
}

// One of the two points of the model in the world, which this keeps (PS2 name and parameter)
// FUNCTION: GAME 0x429510
const S_vector &C_car::GetAIPos(bool front)
{
    if (front)
    {
        ai_point_front_world = ai_point_front * model_matrix;
        return ai_point_front_world;
    }
    ai_point_back_world = ai_point_back * model_matrix;
    return ai_point_back_world;
}

// The seats' using objects, which the humans use to get in (the hijack, front seat and back seat actions), out of the
// game or into it, the bits of seat_objects telling which are in (PS2 name and parameter)
// FUNCTION: GAME 0x429580
void C_car::SetEnterProtect(bool protect)
{
    int i;
    if (protect)
    {
        for (i = v_seats.size(); i--;)
        {
            int bit = 1 << i;
            if (seat_objects & bit)
            {
                act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[i].using_object);
                if (i == 1)
                    act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
                seat_objects &= ~bit;
            }
        }
    }
    else
    {
        for (i = v_seats.size(); i--;)
        {
            if (v_seats[i].occupied)
            {
                int bit = 1 << i;
                if (!(seat_objects & bit) && (enter_protect & bit))
                {
                    if (seats[i].mass > 0.0f)
                        v_seats[i].using_object.item.ammo_loaded = USING_ACTION_HIJACK_CAR;
                    else if (i < 2)
                        v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_FRONT;
                    else
                        v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_BACK;
                    act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[i].using_object);
                    if (i == 1 && !(seats[0].mass > 0.0f) && !(seats[1].mass > 0.0f))
                        act_mission->GetGame()->GetUsingObject().AddObject(&v_seats[1].using_object_2);
                    seat_objects |= bit;
                }
            }
        }
    }
    enter_protected = protect;
}

// The same for one seat (PS2 name)
// FUNCTION: GAME 0x429770
void C_car::SetEnterProtect1(int seat, bool on)
{
    uint bit = 1 << seat;
    if (on)
        enter_protect |= bit;
    else
        enter_protect &= ~bit;
    wake_request = true;
    SetActState(ACTSTATE_ACTIVE);
}

// Each wheel's collision flag into colls or out of it, at most num of them (PS2 names)
// FUNCTION: GAME 0x4297b0
void C_car::GetCarWheelColl(bool *colls, int num)
{
    int &count = num < num_wheels ? num : num_wheels;
    for (int i = count; i--;)
        colls[i] = (wheels[i]->flags & WHEELF_COLLISION) != 0;
}

// FUNCTION: GAME 0x429800
void C_car::SetCarWheelColl(bool *colls, int num)
{
    int &count = num < num_wheels ? num : num_wheels;
    int i = count;
    while (i--)
    {
        if (colls[i])
            wheels[i]->flags |= WHEELF_COLLISION;
        else
            wheels[i]->flags &= ~WHEELF_COLLISION;
    }
}

// Whether the car can be driven, by the checks of flags (CARUSABLE_*): the first needs its parts, its fuel, a living
// driver and no wheel gone, the second a car at rest on at least three wheels, the third a wheel of each side
// (PS2 name and parameter)
// FUNCTION: GAME 0x429850
bool C_car::IsCarUsable(uint flags)
{
    int i;
    if (flags & CARUSABLE_ORDER)
    {
        if (motor_energy <= 0.0f)
            return false;
        if (gearbox_energy <= 0.0f)
            return false;
        if (tank_fuel <= 0.0f)
            return false;
        if (dead)
            return false;
        if (driver_killed)
            return false;
        for (i = num_wheels; i--;)
        {
            if (wheels[i]->flags & WHEELF_DROPPED_OUT)
                return false;
        }
    }
    if ((flags & CARUSABLE_WHEELS) && GetSpeed() < 1.0f)
    {
        int count = 0;
        for (i = num_wheels; i--;)
        {
            if (wheels[i]->flags & WHEELF_COLLISION)
                count++;
        }
        if (count < 3)
            return false;
    }
    if (flags & CARUSABLE_SIDES)
    {
        bool odd = false;
        bool even = false;
        for (i = num_wheels; i--;)
        {
            uint f = wheels[i]->flags;
            if ((f & WHEELF_COLLISION) && !(f & WHEELF_DROPPED_OUT))
            {
                if (i % 2)
                    odd = true;
                else
                    even = true;
            }
        }
        if (!odd || !even)
            return false;
    }
    return true;
}

// The four corners of the car's box in its model's space, margin out, all at the height of ai_point_front's (PS2 name;
// the parameter's name is ours)
// FUNCTION: GAME 0x4299c0
void C_car::GetNavigationPoints(float margin, S_vector &p1, S_vector &p2, S_vector &p3, S_vector &p4)
{
    p1.x = -(margin + pivot_pos_2.x);
    p1.y = ai_point_front.y;
    p1.z = vehicle_size_2.z - pivot_pos_2.z + margin;
    p2.x = vehicle_size_2.x - pivot_pos_2.x + margin;
    p2.y = ai_point_front.y;
    p2.z = vehicle_size_2.z - pivot_pos_2.z + margin;
    p3.x = -(margin + pivot_pos_2.x);
    p3.y = ai_point_front.y;
    p3.z = -(margin + pivot_pos_2.z);
    p4.x = vehicle_size_2.x - pivot_pos_2.x + margin;
    p4.y = ai_point_front.y;
    p4.z = -(margin + pivot_pos_2.z);
}

// The actor's state changed (PS2 name): out of the game, the seats' using objects, the shadow and the sounds taken
// away; asleep, the vehicle woken by a callback; awake, the sounds back
// FUNCTION: GAME 0x429a80
void C_car::ChangeState()
{
    if (act_state == ACTSTATE_NONE)
    {
        sounds_on = false;
        EnableSounds(false);
        DeactivateCar(0);
        for (int i = v_seats.size(); i--;)
        {
            if (v_seats[i].occupied)
            {
                act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[i].using_object);
                if (i == 1)
                    act_mission->GetGame()->GetUsingObject().DelObject(&v_seats[1].using_object_2);
            }
        }
        seat_objects = 0;
        ShadowCarOn(false);
    }
    else if (act_state == ACTSTATE_INACTIVE)
    {
        if (act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY))
        {
            wake_request = true;
            SetActState(ACTSTATE_ACTIVE);
        }
        if (explosion_pending)
        {
            wake_request = true;
            SetActState(ACTSTATE_ACTIVE);
        }
        else
            SetCallbackWU(Wake_Up);
    }
    else if (act_state == ACTSTATE_ACTIVE)
    {
        if (sounds_on)
            EnableSounds(true);
        SetCallbackWU(NULL);
    }
}

// The car's shadow on or off: the shadow of the frame, the car's own shadow frame off while it is there (PS2 name and
// parameter)
// FUNCTION: GAME 0x429bb0
void C_car::ShadowCarOn(bool on)
{
    if (on)
    {
        if (!shadow_on)
        {
            if (shadow_frame)
            {
                if (!dead)
                    shadow_frame->SetOn(true);
                act_mission->GetGame()->AddFrameForShadow(frame, (E_shadow_type)1, (E_shadow_type)4, shadow_frame,
                    (char *)mafiaCarDatabase.GetShadowByModel(model_name));
            }
            shadow_on = true;
        }
    }
    else if (shadow_on)
    {
        act_mission->GetGame()->DelFrameForShadow(frame, (E_shadow_type)1);
        if (shadow_frame)
            shadow_frame->SetOn(false);
        shadow_on = false;
    }
}

// FUNCTION: GAME 0x429dd0
void C_car::GetActorSpeed(S_vector &speed)
{
    speed = velocity;
}

// The sounds on for SOUNDS_ON, off for any other (PS2 name and parameter)
// FUNCTION: GAME 0x429df0
void C_car::SoundsChange(int i)
{
    if (i == SOUNDS_ON)
    {
        EnableSounds(true);
        sounds_on = true;
    }
    else
    {
        EnableSounds(false);
        sounds_on = false;
    }
}

// The game's time, which GetTimeParking counts from (PS2 name)
// FUNCTION: GAME 0x429e30
void C_car::SetTimeParking()
{
    parking_time = act_mission->GetGame()->GetGameTime();
}

// FUNCTION: GAME 0x429e50
uint C_car::GetTimeParking()
{
    return act_mission->GetGame()->GetGameTime() - parking_time;
}

// A car's model made ready for the car encyclopedia: the lights go off, the wheels are sorted by side and place (the
// DWHL and DWHR dummies they hang under), the wheels' frames are lowered a little, the model is lifted by its own up
// axis, and the axles (AXIS* frames, found as C_Vehicle::InitAxis does) are put between their wheels: the side axles'
// frame turned to the wheel, the wheel turned to the axle
// The first two squares in the middle axle direction and the two final frame address sums commute.
// FUNCTION: GAME 0x429e70
void C_car::PrepareCarToShow(I3D_model *model)
{
    // The sorted wheel insertion calls the single-element insert at 0x42a274.
    VC6_LIMIT_INLINING(2);
    char *name = new char[strlen(model->GetName()) + 2];
    strcpy(name, model->GetName());

    std::vector<I3D_frame *> lights;
    // STRING: GAME 0x6323ec
    model->EnumFrames(CbEnumObj6, (uint)&lights, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "LIGHT*");
    for (uint l = 0; l < lights.size(); l++)
    {
        lights[l]->SetOn(false);
        lights[l]->Update();
    }
    lights.clear();

    std::vector<I3D_frame *> wheels;
    // STRING: GAME 0x6323e8
    model->EnumFrames(CbEnumObj6, (uint)&wheels, ENUMF_VISUAL | ENUMF_DUMMY | ENUMF_WILDMASK, "WH*");
    char buf[128];
    for (uint w = wheels.size(); w;)
    {
        w--;
        if (isalpha(wheels[w]->GetName()[strlen(name) + 3]))
        {
            I3D_frame *parent = wheels[w]->GetParent();
            strcpy(buf, name);
            // STRING: GAME 0x6323e0
            strcat(buf, ".DWHR");
            int len = strlen(buf);
            if (strncmp(parent->GetName(), buf, len) != 0)
            {
                strcpy(buf, name);
                // STRING: GAME 0x6323d8
                strcat(buf, ".DWHL");
                if (strncmp(parent->GetName(), buf, len) != 0)
                    return;
            }
        }
        else
            return;
    }

    const int n = wheels.size();
    int half = n / 2;
    std::vector<I3D_frame *> sorted;
    bool left = true;
    // The original assumes that every pass finds a wheel on the expected side.
    int idx;
    for (int c = n; c; c--)
    {
#if !defined(_MSC_VER) || _MSC_VER != 1200
        idx = -1;
#endif
        float best = -1000.0f;
        for (uint j = wheels.size(); j;)
        {
            j--;
            I3D_frame *p = wheels[j]->GetParent();
            if (best < p->GetPos().z)
            {
                if (left)
                {
                    if (p->GetPos().x < 0.0f)
                    {
                        best = p->GetPos().z;
                        idx = j;
                    }
                }
                else if (p->GetPos().x > 0.0f)
                {
                    best = p->GetPos().z;
                    idx = j;
                }
            }
        }
#if !defined(_MSC_VER) || _MSC_VER != 1200
        if (idx < 0)
            return;
#endif
        sorted.push_back(wheels[idx]);
        wheels.erase(wheels.begin() + idx);
        left = !left;
    }
    for (uint s = n; s;)
    {
        s--;
        I3D_frame *p = sorted[s]->GetParent();
        p->SetPos(p->GetPos().x, p->GetPos().y - 0.13f, p->GetPos().z);
    }

    {
        S_vector shift = model->GetMatrix()(1);
        shift = shift * 0.13f;
        S_vector pos = shift + model->GetWorldPos();
        model->SetWorldPos(pos);
    }
    model->Update();

    std::vector<I3D_frame *> frames;
    // STRING: GAME 0x6323d0
    model->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "AXIS*");
    std::vector<S_AXLE> middle;
    std::vector<S_AXLE> side;
    int base = strlen(name) + 6;
    int i = frames.size();
    while (i)
    {
        i--;
        const char *fname = frames[i]->GetName();
        if (atoi(fname + base) < half && fname[base - 1] == '0')
        {
            S_AXLE axle;
            axle.pos.Zero();
            const char *prop = frames[i]->GetProperty();
            uint len = strlen(prop);
            if (len > 2)
            {
                uint k = 0;
                while (prop[k] != '[' && k < len)
                    k++;
                if (k < len)
                {
                    // STRING: GAME 0x6323c4
                    sscanf(prop + k + 1, " %f %f %f", &axle.pos.x, &axle.pos.y, &axle.pos.z);
                    axle.pos *= 0.01f;
                }
            }
            axle.frame = frames[i];
            axle.index = atoi(fname + base);
            axle.single = true;
            middle.push_back(axle);
            frames.erase(frames.begin() + i);
        }
    }
    int left_count[20];
    int right_count[20];
    memset(left_count, 0, sizeof(left_count));
    memset(right_count, 0, sizeof(right_count));
    base = strlen(name) + 6;
    for (i = frames.size(); i--; )
    {
        const char *fname = frames[i]->GetName();
        S_AXLE axle;
        axle.single = false;
        axle.pos.Zero();
        const char *prop = frames[i]->GetProperty();
        uint len = strlen(prop);
        if (len > 2)
        {
            uint k = 0;
            while (prop[k] != '[' && k < len)
                k++;
            if (k < len)
            {
                sscanf(prop + k + 1, " %f %f %f", &axle.pos.x, &axle.pos.y, &axle.pos.z);
                axle.pos *= 0.01f;
            }
        }
        if (atoi(fname + base) < half && fname[base - 1] == 'L')
        {
            axle.frame = frames[i];
            axle.index = atoi(fname + base);
            axle.left = true;
            side.push_back(axle);
            frames.erase(frames.begin() + i);
            left_count[axle.index]++;
        }
        else if (atoi(fname + base) < half && fname[base - 1] == 'R')
        {
            axle.frame = frames[i];
            axle.index = atoi(fname + base);
            axle.pos.x = -axle.pos.x;
            axle.left = false;
            side.push_back(axle);
            frames.erase(frames.begin() + i);
            right_count[axle.index]++;
        }
    }
    for (i = side.size(); i--; )
    {
        S_AXLE &a = side[i];
        if (a.left)
        {
            if (left_count[a.index] == 1)
                a.single = true;
        }
        else if (right_count[a.index] == 1)
            a.single = true;
    }

    for (i = side.size(); i--; )
        side[i].frame->SetOn(true);
    for (i = middle.size(); i--; )
        middle[i].frame->SetOn(true);

    for (i = side.size(); i--; )
    {
        const int &k = side[i].left ? side[i].index * 2 : side[i].index * 2 + 1;
        S_vector d = sorted[k]->GetPos() * sorted[k]->GetParent()->GetLocalMatrix() + side[i].pos -
            side[i].frame->GetPos();
        side[i].frame->SetScale(S_vector(1.0f, 1.0f, d.Magnitude()));
        d.Normalize();
        side[i].frame->SetDir(d, 0.0f);
        if (side[i].single)
        {
            if (side[i].left)
            {
                S_vector c = d.Cross(S_vector(0.0f, 0.0f, 1.0f));
                sorted[k]->GetParent()->SetDir1(sorted[k]->GetParent()->GetDirYZX(), c);
            }
            else
            {
                S_vector c = d.Cross(S_vector(0.0f, 0.0f, -1.0f));
                sorted[k]->GetParent()->SetDir1(sorted[k]->GetParent()->GetDirYZX(), c);
            }
        }
    }

    for (i = middle.size(); i--; )
    {
        const int &k = middle[i].index * 2;
        S_vector off = middle[i].pos;
        off.x = -off.x;
        S_vector p1 = off + sorted[k + 1]->GetPos() * sorted[k + 1]->GetParent()->GetLocalMatrix();
        S_vector dv = sorted[k]->GetPos() * sorted[k]->GetParent()->GetLocalMatrix() + middle[i].pos - p1;
        S_vector d = sorted[k]->GetParent()->GetPos() - sorted[k + 1]->GetParent()->GetPos();
        middle[i].frame->SetPos(p1);
        // The middle axle length at 0x42b27d adds the Y and X squares before Z.
        dv.z = dv.MagnitudeStepwise();
        dv.x = 1.0f;
        dv.y = 1.0f;
        middle[i].frame->SetScale(dv);
        d.NormalizeZXY();
        middle[i].frame->SetDir(d, 0.0f);
        if (middle[i].single)
        {
            S_vector c1 = d.Cross(S_vector(0.0f, 0.0f, 1.0f));
            sorted[k]->GetParent()->SetDir1(sorted[k]->GetParent()->GetDir(), c1);
            S_vector c2 = d.Cross(S_vector(0.0f, 0.0f, 1.0f));
            sorted[k + 1]->GetParent()->SetDir1(sorted[k + 1]->GetParent()->GetDir(), c2);
        }
    }

    for (i = side.size(); i--; )
        side[i].frame->Update();
    for (i = middle.size(); i--; )
        middle[i].frame->Update();
}

// Whether the seat is on the car's left: the seats this car hasn't count as left too, and those with x up to 0 (PS2
// name and parameter)
// FUNCTION: GAME 0x42ba10
bool C_car::IsSeatLeft(int seat)
{
    bool left = true;
    if (v_seats.size() > seat && v_seats[seat].pos.x > 0.0f)
        left = false;
    return left;
}

// The roof taken off (off) or put back: the frames CbEnumRoof finds in the model switched off or on; false for a model
// without them (PS2 name and parameters; the roof's frames are the car's "[DEFORM ROOF]" ones)
// FUNCTION: GAME 0x42ba70
bool C_car::OdjebajTuStrechu(I3D_model *model, bool off)
{
    std::vector<I3D_frame *> roofs;
    model->EnumFrames(CbEnumRoof, (uint)&roofs, ENUMF_VISUAL | ENUMF_WILDMASK, "*");
    if (!roofs.empty())
    {
        for (int i = roofs.size(); i--;)
            roofs[i]->SetOn(!off);
        return true;
    }
    return false;
}

// Sets driven_by_player where the player sits in the first seat (PS2 name)
// FUNCTION: GAME 0x42bb30
void C_car::RefreshActivePlayer()
{
    if (!v_seats.empty() && v_seats[0].owner == act_mission->GetGame()->GetPlayer())
        driven_by_player = true;
    else
        driven_by_player = false;
}

// FUNCTION: GAME 0x42bb90
void C_car::SetForceFeedback(float volume, float tire_grip, float collisions, float suspension, float revs)
{
    ff_volume = volume;
    ff_tire_grip = tire_grip;
    ff_collisions = collisions;
    ff_suspension = suspension;
    ff_revs = revs;
}

// A car's saved data after the actor's and the vehicle's state (PS2's size 0x80)
// FUNCTION: GAME 0x42bbd0
int C_car::SaveGameGetSize()
{
    return GetVehicleStateSize() + C_actor::SaveGameGetSize() + sizeof(S_car_savegame);
}

// The actor's data, the vehicle's state, then the car's
// FUNCTION: GAME 0x42bbf0
bool C_car::SaveGameSave(void **buf)
{
    if (!C_actor::SaveGameSave(buf))
        return false;
    SaveVehicleState(*buf);
    *buf = (uchar *)*buf + GetVehicleStateSize();
    S_car_savegame *s = (S_car_savegame *)*buf;
    s->version = CAR_SAVEGAME_VERSION;
    s->reset_at_rest = reset_at_rest;
    s->enter_protected = enter_protected;
    s->police_watched = police_watched;
    s->break_motor = break_motor;
    s->break_motor_period = break_motor_period;
    s->break_motor_timer = break_motor_timer;
    s->break_motor_running = break_motor_running;
    s->cache_flags = cache_flags;
    s->on_road = on_road;
    s->driver_killed = driver_killed;
    s->tank_hits_left = tank_hits_left;
    s->tank_hit_count = tank_hit_count;
    s->illegal_path = illegal_path;
    s->traffic_car = traffic_car;
    s->actual_level = actual_level;
    s->seat_objects = seat_objects;
    s->locks = locks;
    s->destroy_motor = destroy_motor;
    s->destroy_motor_braking = destroy_motor_braking;
    s->temporary = temporary;
    s->death_fade_time = death_fade_time;
    s->hit_front_static = hit_front_static;
    s->hit_rear_static = hit_rear_static;
    s->no_projector_lights = no_projector_lights;
    s->driver_power_coeff = driver_power_coeff;
    s->slope_power_coeff = slope_power_coeff;
    s->quiet_timer = quiet_timer;
    s->explosion_time = explosion_time;
    s->explosion_delay = explosion_delay;
    s->explosion_pending = explosion_pending;
    s->show_damage = show_damage;
    s->mafia_car = mafia_car;
    s->must_steal = must_steal;
    s->axis = axis;
    s->unbreakable = unbreakable;
    s->max_cut_time = max_cut_time;
    s->police_car = police_car;
    s->mafia_driven = mafia_driven;
    s->replaced_by_wreck = replaced_by_wreck;
    s->door_lock_time = door_lock_time;
    s->door_locked = door_locked;
    s->main_lights_manual = main_lights_manual;
    s->invisible = invisible;
    memcpy(s->car_energy_block, &car_energy_params, sizeof(s->car_energy_block));
    *buf = (uchar *)*buf + sizeof(S_car_savegame);
    return true;
}

// The seats emptied first; the data read in SaveGameSave's order, where the level and the enter protection go through
// their setters; a car in ACTSTATE_NONE gets its state changed again
// FUNCTION: GAME 0x42bdc0
bool C_car::SaveGameLoad(void **buf)
{
    for (uint i = 0; i < v_seats.size(); i++)
        SetOwner(NULL, i, 0.0f);
    if (!C_actor::SaveGameLoad(buf))
        return false;
    if (!LoadVehicleState(*buf))
        return false;
    *buf = (uchar *)*buf + ((S_VEHICLE_STATE *)*buf)->size;
    S_car_savegame *s = (S_car_savegame *)*buf;
    if (s->version != CAR_SAVEGAME_VERSION)
        return false;
    reset_at_rest = s->reset_at_rest;
    enter_protected = s->enter_protected;
    SetEnterProtect(enter_protected);
    police_watched = s->police_watched;
    break_motor = s->break_motor;
    break_motor_period = s->break_motor_period;
    break_motor_timer = s->break_motor_timer;
    break_motor_running = s->break_motor_running;
    cache_flags = s->cache_flags;
    on_road = s->on_road;
    driver_killed = s->driver_killed;
    tank_hits_left = s->tank_hits_left;
    tank_hit_count = s->tank_hit_count;
    illegal_path = s->illegal_path;
    traffic_car = s->traffic_car;
    SetActualLevel(s->actual_level);
    seat_objects = s->seat_objects;
    locks = s->locks;
    destroy_motor = s->destroy_motor;
    destroy_motor_braking = s->destroy_motor_braking;
    temporary = s->temporary;
    death_fade_time = s->death_fade_time;
    hit_front_static = s->hit_front_static;
    hit_rear_static = s->hit_rear_static;
    no_projector_lights = s->no_projector_lights;
    driver_power_coeff = s->driver_power_coeff;
    slope_power_coeff = s->slope_power_coeff;
    quiet_timer = s->quiet_timer;
    explosion_time = s->explosion_time;
    explosion_delay = s->explosion_delay;
    explosion_pending = s->explosion_pending;
    show_damage = s->show_damage;
    mafia_car = s->mafia_car;
    must_steal = s->must_steal;
    axis = s->axis;
    unbreakable = s->unbreakable;
    max_cut_time = s->max_cut_time;
    police_car = s->police_car;
    mafia_driven = s->mafia_driven;
    replaced_by_wreck = s->replaced_by_wreck;
    door_lock_time = s->door_lock_time;
    door_locked = s->door_locked;
    main_lights_manual = s->main_lights_manual;
    invisible = s->invisible;
    memcpy(&car_energy_params, s->car_energy_block, sizeof(s->car_energy_block));
    *buf = (uchar *)*buf + sizeof(S_car_savegame);
    if (act_state == ACTSTATE_NONE)
        ChangeState();
    return true;
}

// Records the car's frame and its state at the time (50 ms apart at least), and first a part that fell off (the one
// last in dropouts.items, whose records come first: each one's time is the time plus the count of those left, so they
// stay in order): the record's type, -1 for none
// FUNCTION: GAME 0x42c010
int C_car::RecordKey(int time)
{
    int count = dropouts.items.size();
    C_actor *dropped = NULL;
    uint part;
    if (count > 0)
    {
        dropped = dropouts.items[count - 1].actor;
        part = dropouts.items[count - 1].part;
        dropouts.items.pop_back();
        if (count - 1 > 0)
            RecordKey(time);
    }
    S_car_record *rec;
    if (!dropped)
    {
        if (time - records->GetLastKeyTime() < CAR_REC_MIN_TIME)
            return -1;
        rec = (S_car_record *)AddRecord(records, CAR_REC_TYPE_PLAIN);
        rec->type = CAR_REC_TYPE_PLAIN;
    }
    else
    {
        rec = (S_car_record *)AddRecord(records, CAR_REC_TYPE_PART);
        rec->type = CAR_REC_TYPE_PART;
        strcpy(rec->name, dropped->records->GetName());
        rec->part = part;
    }
    rec->time = count + time;
    rec->pos = frame->GetPos();
    rec->rot = frame->GetRot();
    rec->state = 0;
    int n = num_wheels;
    if (n > CAR_REC_MAX_WHEELS)
        n = CAR_REC_MAX_WHEELS;
    uchar broken = 0;
    for (int i = 0; i < n; i++)
    {
        uint flags = wheels[i]->flags;
        if ((flags & WHEELF_SKIDDING) && (flags & WHEELF_COLLISION))
            broken |= 1 << (uchar)i;
    }
    uchar steering = (uchar)(int)(steer / steer_max_slow * 127.0f);
    int revs = 0;
    if (engine_on)
        revs = (int)(rotations / max_rotations * 65535.0f);
    rec->state = (gear + 1) << CAR_REC_GEAR_SHIFT | steering << CAR_REC_STEER_SHIFT | revs & 0xffff;
    rec->broken_wheels = broken;
    return rec->type;
}

// A part that fell off while recording: a C_DropOut takes the frame of the wheel or the deform zone it came from, which
// the car hides, and is added to the cutscene's actors under the record's name
// FUNCTION: GAME 0x42c220
void C_car::PlayRecord(int time)
{
    S_car_record *rec = (S_car_record *)records->GetCur();
    if (rec->type != CAR_REC_TYPE_PART)
        return;
    C_DropOut *drop = new C_DropOut;
    if (!drop)
        return;
    uint kind = rec->part & CAR_PART_KIND;
    uint index = rec->part >> CAR_PART_INDEX_SHIFT;
    switch (kind)
    {
    case DROPOUT_WHEEL:
        drop->Init(wheels[index]->frame);
        wheels[index]->flags |= WHEELF_DROPPED_OUT;
        wheels[index]->frame->SetOn(false);
        wheels[index]->frame->Update();
        break;
    default:
        ushort id = 0;
        switch (kind)
        {
        case DROPOUT_BUMPER:
            id = DEFZONE_BUMPER;
            break;
        case DROPOUT_LIGHT:
            id = DEFZONE_LIGHT;
            break;
        case DROPOUT_SPZ:
            id = DEFZONE_SPZ;
            break;
        case DROPOUT_MIRROR:
            id = DEFZONE_MIRROR;
            break;
        case DROPOUT_WING:
            id = DEFZONE_WING;
            break;
        case DROPOUT_DOOR:
            id = DEFZONE_DOOR;
            break;
        }
        int zone = FindZoneByPos(0x18, index, id, true);
        if (zone >= 0)
        {
            drop->Init(deform_zones[zone].frame);
            deform_zones[zone].flags |= DEFZONEF_HIDDEN;
            deform_zones[zone].frame->SetOn(false);
            deform_zones[zone].frame->Update();
        }
    }
    act_mission->GetGame()->AddTemporaryActor(drop);
    cutscene.AttachActor(drop, rec->name);
    cutscene.SetActorRecord(drop, false);
}

// Places the frame between the current record and the next by the cutscene's time (a linear step, the rotation
// slerped), and gives the car's own position and the speed the step made; the record's state is kept
// FUNCTION: GAME 0x42c3e0
void C_car::PlayStep(int time)
{
    S_car_record *rec = (S_car_record *)records->GetCur();
    S_car_record *next = (S_car_record *)records->GetNext();
    if (cutscene.scaled_time <= rec->time)
    {
        frame->SetPos(rec->pos);
        frame->SetRot(rec->rot);
    }
    else if (next != rec && cutscene.scaled_time <= next->time)
    {
        float f = (float)(cutscene.scaled_time - rec->time) / (next->time - rec->time);
        S_vector pos = rec->pos * (1.0f - f) + next->pos * f;
        if (time > 0)
            velocity = (pos - record_pos) / (time * .001f);
        else
            velocity.Zero();
        record_pos = pos;
        frame->SetPos(pos);
        S_quat rot = rec->rot;
        rot = rot.Slerp(next->rot, f, true);
        frame->SetRot(rot);
    }
    else
    {
        frame->SetPos(next->pos);
        frame->SetRot(next->rot);
    }
    I3D_frame *frm = frame;
    I3D_scene *scene = C_Vehicle::scene;
    scene->SetFrameSectorPos(frm, frm->GetWorldPos());
    frame->Update();
    const S_vector &world_pos = frame->GetWorldPos();
    model_pos = world_pos;
    pos = world_pos;
    record_state = rec->state;
    record_broken_wheels = rec->broken_wheels;
}

// Adds the car to the cutscene, with the sizes of its two kinds of records (a part's and the third's the same)
// FUNCTION: GAME 0x42c7b0
bool C_car::AddToCutscene()
{
    cutscene.AddActor(this, CAR_REC_SIZE_PLAIN, sizeof(S_car_record), sizeof(S_car_record));
    return true;
}

// Places the car as the records give it for the time (a jump in the cutscene): the frame between the last record up to
// the time and the next, the step's fraction taken from the cutscene's time (as the original does)
// FUNCTION: GAME 0x42c7d0
bool C_car::PlaceAtTime(int time)
{
    if (!records || !records->GetFirstBlock())
        return true;
    S_car_record *rec = (S_car_record *)(records->GetFirstBlock() + RECORDS_BLOCK_HEADER);
    S_car_record *prev = rec;
    while (rec && rec->time <= records->GetLastKeyTime())
    {
        if (rec->time <= time)
            prev = rec;
        if (rec->time >= records->GetLastKeyTime())
            break;
        rec = (S_car_record *)((uchar *)rec + records->GetRecordSize(rec->type));
    }
    S_car_record *next = prev->time < records->GetLastKeyTime() ?
        (S_car_record *)((uchar *)prev + records->GetRecordSize(prev->type)) : prev;
    if (time <= prev->time)
    {
        frame->SetPos(prev->pos);
        frame->SetRot(prev->rot);
    }
    else if (next != prev && time <= next->time)
    {
        float f = (float)(cutscene.scaled_time - prev->time) / (next->time - prev->time);
        S_vector pos = prev->pos * (1.0f - f) + next->pos * f;
        frame->SetPos(pos);
        S_quat rot = prev->rot;
        rot = rot.Slerp(next->rot, f, true);
        frame->SetRot(rot);
    }
    else
    {
        frame->SetPos(next->pos);
        frame->SetRot(next->rot);
    }
    I3D_frame *frm = frame;
    I3D_scene *scene = C_Vehicle::scene;
    scene->SetFrameSectorPos(frm, frm->GetWorldPos());
    frame->Update();
    return true;
}

// The position the records give for the time, as PlaceAtTime places the frame (0 without records)
// FUNCTION: GAME 0x42cad0
S_vector C_car::GetRecordPos(int time)
{
    if (!records->GetFirstBlock())
        return S_vector(0.0f, 0.0f, 0.0f);
    S_car_record *rec = (S_car_record *)(records->GetFirstBlock() + RECORDS_BLOCK_HEADER);
    S_car_record *prev = rec;
    while (rec && rec->time <= records->GetLastKeyTime())
    {
        if (rec->time <= time)
            prev = rec;
        if (rec->time >= records->GetLastKeyTime())
            break;
        rec = (S_car_record *)((uchar *)rec + records->GetRecordSize(rec->type));
    }
    S_car_record *next = prev->time < records->GetLastKeyTime() ?
        (S_car_record *)((uchar *)prev + records->GetRecordSize(prev->type)) : prev;
    if (time <= prev->time)
        return prev->pos;
    if (next != prev && time <= next->time)
    {
        float len = (float)(next->time - prev->time);
        float f = (time - prev->time) / len;
        S_vector pos = prev->pos + (next->pos - prev->pos) * f;
        return pos;
    }
    return next->pos;
}

// OdjebajTuStrechu's callback (PS2 name): the frames whose property has a "[DEFORM ROOF]" in it into the vector (user)
// FUNCTION: GAME 0x42cd80
static I3DENUMRET __stdcall CbEnumRoof(I3D_frame *frm, uint user)
{
    std::vector<I3D_frame *> *roofs = (std::vector<I3D_frame *> *)user;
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
                    // STRING: GAME 0x6323f4
                    if (n >= 11 && !strncmp(p, "DEFORM ROOF", 11))
                        roofs->push_back(frm);
                }
            }
        }
    }
    return I3DENUMRET_OK;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x42e210
// $E71

// SYNTHETIC: GAME 0x42e230
// $E70
