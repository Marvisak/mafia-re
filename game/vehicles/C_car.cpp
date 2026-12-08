// The cars (PS2 C_car.cpp; the PC's file is the one at 0x41bb50-0x42e23c, docs/game-files.md), written whole, in PS2's
// order: the force feedback's statics (PC only; the velocity's initializer is the file's first code), the constructor,
// Init, the seats' places, the tables InitSystem loads (PS2's Load_Particle and Change_Particle after LoadParticles are
// PS2's own), the seats' owners, the saved data and the tuning levels (LoadLevelTables), the force feedback effects (PC
// only), the actor's life (GameInit, AI, Update and the cutscenes' replay of its state), the explosion and the resets,
// the hits and collisions, the vehicle's callbacks (static, as PS2's) and the parts that fall off, the saved structure
// (STCars), the accessors, the car encyclopedia's models, the saved games and the cutscenes' records (PC only);
// CbEnumRoof last. C_actor::GetRecordRot's copy lies between GetRecordPos and CbEnumRoof (C_actor.cpp), the vector
// helpers after them. Open: see the functions' comments (Update, CarExplosion, PrepareCarToShow, IsPossibleColl,
// SetOwner and the callbacks' registers and budgets).

#include "vehicles/C_car.h"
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

static I3DENUMRET __stdcall CbEnumRoof(I3D_frame *frm, uint user);

// The velocity the force feedback's impacts last saw (PC only, the name is ours): the file's first dynamic
// initializer constructs it
// GLOBAL: GAME 0x63d6a4
static S_vector ff_last_velocity(0.0f, 0.0f, 0.0f);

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

// What the force feedback's effects were last set to (PC only, the names are ours); SetOwner clears them for the
// player's car
// GLOBAL: GAME 0x63d6b4
static float ff_last_impact;
// GLOBAL: GAME 0x63d6b8
static float ff_last_tires;
// GLOBAL: GAME 0x63d6bc
static float ff_last_steering_force;
// GLOBAL: GAME 0x63d6c0
static float ff_last_steering_offset;

// GLOBAL: GAME 0x63d6c4
bool record_playing;

// A bool parameter's bits, the way I3DFloatAsInt gives a float's (I3D.h): the original stores the byte to a slot of its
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
    unknown_217e = false;
    memset(model_name, 0, sizeof(model_name));
    record_state = 0;
    record_broken_wheels = 0;
    police_model = false;
    unknown_212c = 0;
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
        unknown_20b4.z = 100.0f;
        unknown_20b4.x = 27.7f;
        unknown_20b4.y = 3.0f;
        unknown_20c0 = 10.0f;
        unknown_20c4 = 100.0f;
        unknown_20c8 = false;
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
            unknown_2028.Zero();
            unknown_2034.Zero();
            unknown_2010.Zero();
            unknown_201c.Zero();

            I3D_frame *ai1 = NULL;
            I3D_frame *ai0 = NULL;
            // STRING: GAME 0x632340
            model_frame->EnumFrames(CbEnumObj1, (uint)&ai0, ENUMF_DUMMY, "AI00");
            if ((unknown_c70 & 2) || ai0) {
                // STRING: GAME 0x632338
                model_frame->EnumFrames(CbEnumObj1, (uint)&ai1, ENUMF_DUMMY, "AI01");
                if ((unknown_c70 & 2) || ai1) {
                    if (ai0 && ai1) {
                        unknown_2010 = ai0->GetPos() * body_frame->GetLocalMatrix();
                        unknown_201c = ai1->GetPos() * body_frame->GetLocalMatrix();
                        ai0->LinkTo(NULL, 0);
                        ((I3D_model *)model_frame)->DeleteFrame(ai0);
                        ai1->LinkTo(NULL, 0);
                        ((I3D_model *)model_frame)->DeleteFrame(ai1);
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
                            seat.unknown_d = false;
                        } else
                            seat.unknown_d = true;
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
                            bool b1, b2, b3, b4;
                            if (GetSeatProperty(i, b1, b2, b3, b4)) {
                                int id = C_human::GetAnimIDForUseCar(b1, b2, b3, b4, false,
                                    seats.size() && !seats[0].door);
                                GetPlacementFromTCK(i | 0x80000000, id, v_seats[i].place_a, v_seats[i].place_b);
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
                    tank_pos.x = 0.0f;
                    tank_pos.y = 0.0f;
                    tank_pos.z = 0.0f;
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
    if (!v_seats[seat & 0xffff].occupied)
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
    pos += v_seats[seat & 0xffff].pos;
    if (!(seat & 0xffff0000)) {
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
    return i - 1;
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
        m.unknown_18 = .35f;
        m.unknown_1c = 1.0f;
        m.unknown_08 = 100.0f;
        m.unknown_04 = 100.0f;
        m.unknown_10 = 100.0f;
        m.unknown_0c = 100.0f;
        m.unknown_14 = 0.0f;
        m.unknown_20 = 0;
        m.unknown_24 = 0;
        m.unknown_28 = 0;
        materials.push_back(m);
    } else {
        for (int i = 0; i < numOfMaterials; i++) {
            S_VEH_MATERIAL m;
            memset(&m, 0, sizeof(m));
            m.id = i;
            m.unknown_18 = materialList[i].unknown_108;
            m.unknown_1c = materialList[i].unknown_10c;
            m.unknown_08 = materialList[i].unknown_110;
            m.unknown_04 = materialList[i].unknown_114;
            m.unknown_10 = materialList[i].unknown_118;
            m.unknown_0c = materialList[i].unknown_11c;
            m.unknown_14 = materialList[i].unknown_120;
            m.unknown_20 = materialList[i].unknown_124;
            m.unknown_24 = materialList[i].unknown_128;
            m.unknown_28 = materialList[i].unknown_12c;
            if (m.unknown_18 < 0.0f)
                m.unknown_18 = 0.0f;
            else if (m.unknown_18 > 1.0f)
                m.unknown_18 = 1.0f;
            if (m.unknown_1c < 1.0f)
                m.unknown_1c = 1.0f;
            else if (m.unknown_1c > 2.0f)
                m.unknown_1c = 2.0f;
            if (m.unknown_04 > m.unknown_08)
                m.unknown_04 = m.unknown_08;
            if (m.unknown_0c > m.unknown_10)
                m.unknown_0c = m.unknown_10;
            if (m.unknown_14 < 0.0f)
                m.unknown_14 = 0.0f;
            else if (m.unknown_14 > .2f)
                m.unknown_14 = .2f;
            if (i > 0 && i < 5 || i == 9 || i == 10 || i == 38) {
                m.unknown_2c = true;
                m.unknown_2d = true;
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
// temporaries get; ours share one, with every helper spelling tried (by value, by reference, forced, a template, a
// union, casts). The registers differ with it, and the child and no-children failures share their emitter's release
// with the outer one's in the original.
// FUNCTION: GAME 0x41ca80
bool C_car::LoadParticles()
{
    std::vector<S_VEH_PARTICLE> particles;
    if (numOfGameParticles < 1) {
        S_VEH_PARTICLE p;
        memset(&p, 0, sizeof(p));
        particles.push_back(p);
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
                            S_particle_def &def = gameParticleTable[i];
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
            particles.push_back(p);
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
    dst->curve[0].unknown_00 = src->curve[0].unknown_00 * 1000.0f;
    dst->curve[0].angle = src->curve[0].angle * 3.14159f / 180.0f;
    dst->curve[0].unknown_08 = src->curve[0].unknown_08;
    dst->curve[0].unknown_0c = src->curve[0].unknown_0c;
    dst->curve[0].min_1 = src->curve[0].min_1;
    dst->curve[0].max_1 = src->curve[0].max_1;
    dst->curve[0].range_1 = dst->curve[0].max_1 - dst->curve[0].min_1;
    dst->curve[0].min_2 = src->curve[0].min_2;
    dst->curve[0].max_2 = src->curve[0].max_2;
    dst->curve[0].range_2 = dst->curve[0].max_2 - dst->curve[0].min_2;
    dst->curve[0].unknown_28 = src->curve[0].unknown_20;
    dst->curve[1].unknown_00 = src->curve[1].unknown_00 * 1000.0f;
    dst->curve[1].angle = src->curve[1].angle * 3.14159f / 180.0f;
    dst->curve[1].unknown_08 = src->curve[1].unknown_08;
    dst->curve[1].unknown_0c = src->curve[1].unknown_0c;
    dst->curve[1].min_1 = src->curve[1].min_1;
    dst->curve[1].max_1 = src->curve[1].max_1;
    dst->curve[1].range_1 = dst->curve[1].max_1 - dst->curve[1].min_1;
    dst->curve[1].min_2 = src->curve[1].min_2;
    dst->curve[1].max_2 = src->curve[1].max_2;
    dst->curve[1].range_2 = dst->curve[1].max_2 - dst->curve[1].min_2;
    dst->curve[1].unknown_28 = src->curve[1].unknown_20;
}

// The actor into a seat, NULL to empty it (PS2 name and parameters; the names are ours): false for a seat the car
// hasn't, or for a taken one. The driver's seat makes the car a driven one (the player's gets the sounds' priority
// and the force feedback's effects running), a front seat the pedestrians' get-in action, the first two seats
// the using objects the player can reach the car through
// FUNCTION: GAME 0x41d810
bool C_car::SetOwner(C_actor *act, int seat, float mass)
{
    if (seat < 0 || seat >= v_seats.size() || !v_seats[seat].occupied)
        return false;
    int i;
    if (act) {
        if (v_seats[seat].owner)
            return false;
        SetSeatMass(seat, mass);
        if (seat == 0) {
            has_driver = true;
            if (act == act_mission->game->player) {
                ff_last_impact = 0;
                ff_last_tires = 0;
                ff_last_steering_force = 0;
                ff_last_steering_offset = 0;
                driven_by_player = true;
                for (i = 0; i < 5; i++) {
                    if (engine_snd_1_a[i])
                        engine_snd_1_a[i]->priority = CAR_SOUND_PRIORITY_PLAYER;
                }
                for (i = 0; i < 5; i++) {
                    if (engine_snd_2_a[i])
                        engine_snd_2_a[i]->priority = CAR_SOUND_PRIORITY_PLAYER;
                }
                for (i = 0; i < 5; i++) {
                    if (engine_snd_reverse_a[i])
                        engine_snd_reverse_a[i]->priority = CAR_SOUND_PRIORITY_PLAYER;
                }
                if (idle_snd_a)
                    idle_snd_a->priority = CAR_SOUND_PRIORITY_PLAYER;
            } else {
                for (i = 0; i < 5; i++) {
                    if (engine_snd_1_a[i])
                        engine_snd_1_a[i]->priority = 0;
                }
                for (i = 0; i < 5; i++) {
                    if (engine_snd_2_a[i])
                        engine_snd_2_a[i]->priority = 0;
                }
                for (i = 0; i < 5; i++) {
                    if (engine_snd_reverse_a[i])
                        engine_snd_reverse_a[i]->priority = 0;
                }
                if (idle_snd_a)
                    idle_snd_a->priority = 0;
                driven_by_player = false;
            }
        }
        v_seats[seat].using_object.item.ammo_loaded = USING_ACTION_HIJACK_CAR;
        if (seat < 2 && v_seats.size() > 1 && v_seats[1].occupied)
            act_mission->game->using_object.DelObject(&v_seats[1].using_object_2);
    } else {
        SetSeatMass(seat, 0.0f);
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
            for (i = 0; i < 5; i++) {
                if (engine_snd_1_a[i])
                    engine_snd_1_a[i]->priority = 0;
            }
            for (i = 0; i < 5; i++) {
                if (engine_snd_2_a[i])
                    engine_snd_2_a[i]->priority = 0;
            }
            for (i = 0; i < 5; i++) {
                if (engine_snd_reverse_a[i])
                    engine_snd_reverse_a[i]->priority = 0;
            }
            if (idle_snd_a)
                idle_snd_a->priority = 0;
        } else {
            if (seat > 1)
                v_seats[seat].using_object.item.ammo_loaded = USING_ACTION_GET_IN_BACK;
            else
                v_seats[seat].using_object.item.ammo_loaded = USING_ACTION_GET_IN_FRONT;
        }
        if (seat < 2 && v_seats.size() > 1 && v_seats[1].occupied && seats[0].mass <= 0.0f && seats[1].mass <= 0.0f &&
            !enter_protected && (enter_protect & 2)) {
            act_mission->game->using_object.AddObject(&v_seats[1].using_object_2);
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
    b3 = !v_seats[seat].unknown_d;
    b2 = true;
    b4 = false;
    S_DOOR *door = seats[seat].door;
    if (door) {
        S_vector dir = door->frame->GetDir();
        if (dir.z < 0.0f || (door->flags & 4))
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

// A car's the vehicle's init copied over: the actor's data first, then the other car's init through GetInit
// FUNCTION: GAME 0x41df30
void C_car::DuplicateFrom(C_actor *act)
{
    S_CARINIT init;
    if (act->type == ACTOR_CAR)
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
// The levels of the car whose name is the model's are read, the other cars skipped. buffer is never set, as in
// LoadTyres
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
    int version;
    dtaRead(h, &version, 4);
    if (version != 1)
    {
        dtaClose(h);
        delete[] buffer;
        return false;
    }
    int num_cars;
    dtaRead(h, &num_cars, 4);
    while (num_cars--)
    {
        int car_size;
        dtaRead(h, &car_size, 4);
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
                    dtaClose(h);
                    delete[] buffer;
                    return false;
                }
                memcpy(data, buffer, 0);
                dtaRead(h, data, size);
                S_CARINIT car_init;
                ReadSaveStruct((STCars *)data, &car_init, false);
                S_CARINIT_CAR level;
                level.init = car_init;
                memcpy(&level.tuning, &unknown_20b4, sizeof(level.tuning));
                v_levels.push_back(level);
                delete[] data;
            }
            break;
        }
        dtaSeek(h, car_size - sizeof(name), SEEK_CUR);
    }
    dtaClose(h);
    delete[] buffer;
    return true;
}

// The car set upright on the ground below it, then reset (PS2 name; the scripts' CAR_REPAIR passes true). A line from
// a metre above the car down 200, else from 1000 down 2000, finds the ground and its normal; the direction is made
// perpendicular to it
// FUNCTION: GAME 0x41e690
void C_car::_RepairPosition(bool unknown)
{
    S_vector normal(0.0f, 1.0f, 0.0f);
    S_vector hit = pos;
    S_vector from = world_pos;
    from.y += 1.0f;
    S_vector line(0.0f, -200.0f, 0.0f);
    if (!gifCollision.TestLineV(from, line, &hit, &normal, COLF_ALL, 0))
    {
        line.x = 0.0f;
        line.z = 0.0f;
        from.y = 1000.0f;
        line.y = -2000.0f;
        gifCollision.TestLineV(from, line, &hit, &normal, COLF_ALL, 0);
    }
    dir = normal.Cross(dir);
    dir.Normalize();
    model_frame->SetDir1(dir, normal);
    model_frame->SetPos(S_vector(hit.x, hit.y + 0.3f, hit.z));
    model_frame->Update();
    C_Vehicle::Deactivate(0);
    Reset(0.0f, unknown);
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
    if (level >= v_levels.size())
        return false;
    DeleteSoundsFromSectors();
    v_levels[level].init.unknown_1c = unknown_478 - 1.0f;
    if (!InitCar(&v_levels[level].init, 2))
    {
        AddSoundsToSectors();
        return false;
    }
    AddSoundsToSectors();
    float keep = unknown_20c4;
    memcpy(&unknown_20b4, &v_levels[level].tuning, sizeof(v_levels[level].tuning));
    unknown_20c4 = keep;
    unknown_20e0 = gear_ratios[1] * unknown_478 / (mass * unknown_5b0);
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
    condition[0].pos_coeff = 0.0f;
    condition[0].neg_coeff = 0.0f;
    ff_manager.SetCondition(ff_tires, &condition[0], &condition[1]);
    ff_steering = ff_manager.CreateEffect(FF_SPRING, 0.0f, 0, 1.0f, 300, false);
    memset(condition, 0, sizeof(condition));
    condition[0].pos_coeff = 0.0f;
    condition[0].neg_coeff = 0.0f;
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
    unknown_2134 = (rand() % 200 - 100) * 0.01f;
    seat_objects = 0;
    for (i = 0; i < v_seats.size(); i++)
    {
        memset(&v_seats[i].using_object, 0, sizeof(C_using_object::S_using_object));
        v_seats[i].using_object.radius_2 = 0.6f;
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
            act_mission->game->using_object.AddObject(&v_seats[i].using_object);
            v_seats[i].using_object_2 = v_seats[i].using_object;
            v_seats[i].using_object_2.item.ammo_loaded = USING_ACTION_GET_IN_AS_DRIVER;
            v_seats[i].using_object_2.item.using_object = &v_seats[i].using_object_2;
            if (i == 1)
                act_mission->game->using_object.AddObject(&v_seats[1].using_object_2);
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
    unknown_20d8 = unknown_20dc = 1.0f;
    unknown_20e0 = gear_ratios[1] * unknown_478 / (mass * unknown_5b0);
    model_pos = pos;
    unknown_c3c = dir;
    C_Vehicle *veh = this;
    veh->analog_steer = false;
    veh->analog_power = false;
    veh->analog_brake = false;
    veh->analog_clutch = false;
    C_Vehicle::GameInit();
    SetFuel(1000.0f);
    SetIndicatorAuto(true);
    SetLightUnknown800(true);
    SetLightUnknown8000(true);
    SetLight(false);
    SetLightUnknown10(false);
    SetLightUnknown20(false);
    SetIndicatorL(false);
    SetIndicatorR(false);
    SetProjectorSize(-1, S_vector(15.0f, 15.0f, 15.0f));
    if (act_mission->game->night_mission)
        SetProjectors(VLIGHT_PROJECTORS);
    else
        SetProjectors(0);
    i = v_seats.size();
    while (i)
    {
        i--;
        v_seats[i].owner = NULL;
        v_seats[i].damage = 0;
    }
    shadow_frame = NULL;
    I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    if (model)
    {
        // STRING: GAME 0x632388
        if (!model_cache.Open(model, "cars low shadow.I3D", 0, NULL, NULL, NULL))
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
    unknown_2214 = false;
    unknown_2215 = false;
    unknown_2216 = false;
    unknown_2217 = false;
    destroy_motor = false;
    unknown_220b = false;
    dead = false;
    explosion_pending = false;
    explosion_time = 0;
    locks = 0;
    tank_hits_left = tank_hit_count;
    unknown_2218 = true;
    police_watched = false;
    enter_protected = false;
    illegal_path = false;
    break_motor = false;
    ShadowCarOn(true);
    dropouts.items.clear();
    dropouts.recording = (uint)act_flags >> 1 & 1;
    SetShadowsToMe(false);
    DebustizeFrame(model_frame);
    model_frame->Update();
    scene->SetFrameSectorPos(model_frame, model_frame->GetWorldPos() + S_vector(0.0f, 1.0f, 0.0f));
    unknown_20c4 = unknown_20b4.z;
    unknown_2120 = pos;
    must_steal = false;
    police_car = false;
    unknown_2105 = false;
    show_damage = false;
    record_state = 0;
    record_broken_wheels = 0;
    invisible = false;
    door_lock_time = 0;
    door_locked = false;
    unknown_2208 = false;
    axis = 0;
    unbreakable = 0;
    unknown_217c = false;
    unknown_20cc = NULL;
    unknown_2100 = 1000.0f;
    unknown_2174 = 1.0f;
    show_energy = 3;
    i = seats.size();
    while (i)
    {
        i--;
        OpenDoor(i, 0.0f, true);
        SetSpeedDoorOpen(i, 2.0f);
    }
    unknown_2160 = S_vector(0.0f, -900000.0f, 0.0f);
    unknown_20b0 = false;
    unknown_2106 = false;
    parking_time = 0;
    explosion_delay = 0;
    unknown_20f2 = false;
    unknown_212c = 0;
    unknown_2110 = 0;
    unknown_2114 = 0;
    unknown_2118 = false;
    unknown_216c = 1000;
    unknown_217e = false;
    record_playing = false;
    unknown_20b3 = false;
    death_fade_time = 0;
    unknown_20d4 = false;
    odometer = (uint)(rand() * 150 + 251000);
    mafia_car = false;
    driven_by_player = false;
    unknown_20e4 = 0;
    hidden_by_camera = false;
    unknown_221b = false;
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
    while (i)
    {
        i--;
        if (v_seats[i].occupied)
        {
            act_mission->GetGame()->using_object.DelObject(&v_seats[i].using_object);
            if (i == 1)
                act_mission->GetGame()->using_object.DelObject(&v_seats[1].using_object_2);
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
    while (i)
    {
        i--;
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
    if (traffic_car && unknown_2208)
    {
        if (speed > 0.2f)
        {
            float x = unknown_148 * 0.7f;
            if (x > GetForwardForceMax())
                x = GetForwardForceMax() * 0.7f;
            SetBrake(x / GetForwardForceMax() * 0.4f);
        }
        if (unknown_2209)
            SetSteer(0.2f);
        else
            SetSteer(-0.2f);
    }
    if (break_motor)
    {
        unknown_2114 += time;
        if (unknown_2114 > unknown_2110)
        {
            unknown_2114 = 0;
            if (unknown_2118)
                unknown_2110 = rand() % 300 + 100;
            else
                unknown_2110 = rand() % 200 + 100;
            unknown_2118 = !unknown_2118;
        }
        if (!unknown_2118)
        {
            unknown_1fa8 = true;
            SetBrake(0.3f);
            if (speed < 1.0f)
                SetEngineOn(false, false);
        }
        else
            unknown_1fa8 = false;
    }
    else
        unknown_1fa8 = false;
    unknown_2214 = false;
    unknown_2215 = false;
    unknown_2216 = false;
    unknown_2217 = false;
    unknown_2174 = 1.0f;
    if (time > 83)
    {
        unknown_2174 = 83.0f / time;
        time = 83;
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
        if ((!unknown_220b && speed > 4.0f) || (unknown_220b && speed < 1.0f))
            unknown_220b = !unknown_220b;
        if (unknown_220b)
            SetBrake(1.0f);
    }
    if (driver_killed)
    {
        SetSteer(unknown_2134);
        SetPower(0.0f, true);
        SetBrake(0.0f);
    }
    if (dead)
        SetEngineOn(false, true);
    C_Vehicle::Tick(time);
    if (police_watched && act_mission->GetGame()->shvestky.active)
    {
        illegal_path = false;
        for (i = num_wheels; i--;)
        {
            if (wheels[i]->material == 3)
                break;
        }
        if (i >= 0)
        {
            act_mission->GetGame()->shvestky.CarIllegalPath(this);
            illegal_path = true;
        }
    }
    dropouts.recording = (uint)act_flags >> 1 & 1;
    car_dropouts = &dropouts;
}

// FUNCTION: GAME 0x41fac0
void C_car::Update(uint time)
{
    // section 1: the car stands still while its first seat has no weight
    if (unknown_2218 && v_seats.size() && !(seats[0].mass > 0.0f)) {
        speed = 0.0f;
        velocity.x = 0.0f;
        velocity.y = 0.0f;
        velocity.z = 0.0f;
        angular_velocity.x = 0.0f;
        angular_velocity.y = 0.0f;
        angular_velocity.z = 0.0f;
    }
    if (time > 83)
        time = 83;
    detail_flags &= ~(VEHDETAIL_AXLES | VEHDETAIL_STEERING_WHEEL | VEHDETAIL_ROTATION_WHEELS | VEHDETAIL_UNKNOWN_8 |
                      VEHDETAIL_SLAIF | VEHDETAIL_LIGHTS | VEHDETAIL_PROJECTORS | VEHDETAIL_PARTICLES |
                      VEHDETAIL_UNKNOWN_800 | VEHDETAIL_PROJECTOR_LIGHTS | VEHDETAIL_DAMAGE | VEHDETAIL_DEFORM);
    // what is near the camera is what is worth working on
    S_vector camera_pos = C_Vehicle::scene->GetActiveCamera()->GetWorldPos();
    float dist = (pos - camera_pos).Square();
    detail_flags |= VEHDETAIL_UNKNOWN_8;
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
        if (v_seats.size() && driven_by_player && !unknown_20b3)
            detail_flags |= VEHDETAIL_PROJECTOR_LIGHTS;
    }
    if (dist < 22500.0f)
        detail_flags |= VEHDETAIL_LIGHTS;
    if (rendered && dist < 400.0f)
        detail_flags |= VEHDETAIL_UNKNOWN_800;
    if (unknown_216c < 1000 || unknown_2208)
        detail_flags |= VEHDETAIL_UNKNOWN_400;
    unknown_216c += time;
    if (v_seats.size() && driven_by_player)
        detail_flags |= VEHDETAIL_PLAYER;
    detail_flags |= axis;
    detail_flags &= ~unbreakable;
    if (v_seats.size() && v_seats[0].owner && driven_by_player) {
        C_Vehicle *veh = this;
        veh->wheel_coll_flags2 = 0;
        veh->body_coll_flags2 = 0;
        cut_time = 0.028f;
    } else {
        C_Vehicle *veh = this;
        veh->wheel_coll_flags2 = COLF2_UNKNOWN_80000;
        veh->body_coll_flags2 = COLF2_UNKNOWN_80000;
        cut_time = 0.042f;
    }
    if (cut_time > unknown_2100)
        cut_time = unknown_2100;
    float range = 3600.0f;
    if (siren)
        range = 12100.0f;
    if (dist < range && sounds_on &&
        ((model_frame->m_FrmFlags & FRMFLAGS_ON) || hidden_by_camera))
        EnableSounds(true);
    else
        EnableSounds(false);
    if (!act_mission->options.game_effects)
        detail_flags &= ~VEHDETAIL_SLAIF;
    if (!act_mission->options.particles)
        detail_flags &= ~VEHDETAIL_PARTICLES;
    if (act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY))
        detail_flags = ~VEHDETAIL_PROJECTOR_LIGHTS;
    ShadowCarOn((model_frame->m_FrmFlags & FRMFLAGS_ON) && !dead);
    unknown_2e0 = rendered;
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
                        act_mission->GetGame()->using_object.AddObject(&v_seats[i].using_object);
                        seat_objects |= mask;
                        if (i < 2 && v_seats.size() > 1 && v_seats[1].occupied) {
                            if (!(seats[0].mass > 0.0f) && !(seats[1].mass > 0.0f))
                                act_mission->GetGame()->using_object.AddObject(&v_seats[1].using_object_2);
                            else
                                act_mission->GetGame()->using_object.DelObject(&v_seats[1].using_object_2);
                        }
                    } else if ((seat_objects & mask) && !(enter_protect & mask)) {
                        act_mission->GetGame()->using_object.DelObject(&v_seats[i].using_object);
                        seat_objects &= ~mask;
                        if (i == 1)
                            act_mission->GetGame()->using_object.DelObject(&v_seats[1].using_object_2);
                    }
                }
            }
        } else {
            int i = v_seats.size();
            while (i--) {
                uint mask = 1 << i;
                if (seat_objects & mask) {
                    act_mission->GetGame()->using_object.DelObject(&v_seats[i].using_object);
                    if (i == 1)
                        act_mission->GetGame()->using_object.DelObject(&v_seats[1].using_object_2);
                    seat_objects &= ~mask;
                }
            }
        }
    }
    unknown_2208 = false;
    // section 3: the force feedback (PC only)
    if (ff_steering != -1 && v_seats.size() && v_seats[0].owner && driven_by_player) {
        if (analog_steer) {
            ff_road_time += time;
            ff_engine_time += time;
            ff_steering_time += time;
            ff_tires_time += time;
            // the impact: the change of the velocity
            S_vector vel = velocity;
            S_vector accel = vel - ff_last_velocity;
            ff_last_velocity = vel;
            float strength = accel.Magnitude() * 0.2f;
            if (strength > 1.0f)
                strength = 1.0f;
            if (strength > 0.4f) {
                if (!ff_manager.GetEffect(ff_impact)->IsPlaying())
                    ff_last_impact = 0.0f;
                strength = ff_collisions * ff_volume * strength;
                if (strength - ff_last_impact > 0.1f) {
                    ff_manager.SetGain(ff_impact, strength);
                    if (!ff_manager.IsWheel(ff_impact)) {
                        accel *= unknown_da8;
                        float angle = AngleTo2(S_vector2(accel.x, accel.z), S_vector2(0.0f, 1.0f)) + PI;
                        if (angle > PI * 2.0f)
                            angle -= PI * 2.0f;
                        if (fabs(ff_manager.GetEffect(ff_impact)->direction - angle) > 0.5)
                            ff_manager.SetDirection(ff_impact, angle);
                    } else {
                        if (fabs(ff_manager.GetEffect(ff_impact)->direction - PI / 2.0f) > 0.1)
                            ff_manager.SetDirection(ff_impact, PI / 2.0f);
                    }
                    ff_manager.Stop(ff_impact);
                    ff_last_impact = strength;
                    if (!ff_manager.GetEffect(ff_impact)->IsPlaying())
                        ff_manager.Start(ff_impact);
                }
            }
            // how much the wheels carry, and what they roll on
            float surface = 0.0f;
            float load = 0.0f;
            int num = num_wheels;
            if (num) {
                int i = num;
                do {
                    S_wheel *w = wheels[i - 1];
                    load += w->unknown_dc * w->unknown_90;
                    switch (w->material) {
                    case 2:
                    case 8:
                        surface += 0.3f;
                        break;
                    case 5:
                        surface += 0.7f;
                        break;
                    case 6:
                        surface += 0.4f;
                        break;
                    case 7:
                    case 13:
                    case 14:
                    case 15:
                        surface += 1.0f;
                        break;
                    case 10:
                        surface += 0.2f;
                        break;
                    case 37:
                        surface += 0.15f;
                        break;
                    }
                } while (--i);
            }
            float roughness = surface / (float)num;
            if (load < 0.0f)
                load = 0.0f;
            load = load / (mass * gravity * 1.1f);
            if (load > 1.0f)
                load = 1.0f;
            S_condition cond[2];
            memset(cond, 0, sizeof(cond));
            // the tires
            if (ff_tires_time > 230) {
                ff_tires_time = 0;
                float grip = 1.0f - speed * (1.0f / 6.0f);
                if (grip < 0.034f)
                    grip = 0.034f;
                grip = (ff_tire_grip * ff_volume * load) * grip;
                if (fabs(ff_last_tires - grip) > 0.05 || (grip == 0.0f && ff_last_tires > 0.0f)) {
                    ff_last_tires = grip;
                    cond[0].offset = 0.0f;
                    cond[0].pos_coeff = grip;
                    cond[0].neg_coeff = grip;
                    cond[0].pos_sat = 1.0f;
                    cond[0].neg_sat = 1.0f;
                    cond[1].offset = 0.0f;
                    cond[1].pos_coeff = 0.0f;
                    cond[1].neg_coeff = 0.0f;
                    cond[1].pos_sat = 1.0f;
                    cond[1].neg_sat = 1.0f;
                    ff_manager.SetCondition(ff_tires, &cond[0], &cond[1]);
                }
                if (!ff_manager.GetEffect(ff_tires)->IsPlaying())
                    ff_manager.Start(ff_tires);
            }
            // the steering
            float steer_angle = unknown_c3c.AngleTo(velocity);
            if (dir.Dot(velocity) < 0.0f)
                steer_angle = PI - steer_angle;
            if (ff_steering_time > 80) {
                ff_steering_time = 0;
                float f = speed * 0.5f;
                if (f > 1.0f)
                    f = 1.0f;
                float force = ff_tire_grip * ff_volume * load * f;
                float offset = steer_angle / steer_max;
                if (offset > 1.0f)
                    offset = 1.0f;
                if (unknown_c48.Dot(velocity) < 0.0f)
                    offset = -offset;
                if (fabs(ff_last_steering_force - force) > 0.05 || (force == 0.0f && ff_last_steering_force > 0.0f) ||
                    fabs(ff_last_steering_offset - offset) > 0.05) {
                    if (force > 0.1f || ff_last_steering_force > 0.1f) {
                        memset(cond, 0, sizeof(cond));
                        cond[0].offset = offset;
                        cond[0].pos_coeff = force;
                        cond[0].neg_coeff = force;
                        cond[0].pos_sat = 1.0f;
                        cond[0].neg_sat = 1.0f;
                        cond[1].offset = 0.0f;
                        cond[1].pos_coeff = force;
                        cond[1].neg_coeff = force;
                        cond[1].pos_sat = 1.0f;
                        cond[1].neg_sat = 1.0f;
                        ff_manager.SetCondition(ff_steering, &cond[0], &cond[1]);
                    }
                    ff_last_steering_force = force;
                    ff_last_steering_offset = offset;
                }
                if (!ff_manager.GetEffect(ff_steering)->IsPlaying())
                    ff_manager.Start(ff_steering);
            }
            // the engine
            if (engine_on) {
                if (ff_engine_time > 120) {
                    ff_engine_time = 0;
                    float gain = ff_revs * ff_volume * 0.4f;
                    if (fabs(ff_manager.GetEffect(ff_engine)->gain - gain) > 0.04 ||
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
                float bump = (speed - 3.0f) * (1.0f / 21.0f);
                if (bump < 0.0f)
                    bump = 0.0f;
                else if (bump > 1.0f)
                    bump = 1.0f;
                float period = 200000.0f - bump * 140000.0f;
                if (fabs((float)((C_ff_manager::S_periodic_effect *)ff_manager.GetEffect(ff_road))->period - period) >
                    20000.0)
                    ff_manager.SetPeriodicForce(ff_road, 1.0f, 0.0f, 0.0f, (uint)period);
                bump = ff_suspension * ff_volume * load * roughness * bump;
                if (fabs(ff_manager.GetEffect(ff_road)->gain - bump) > 0.05 ||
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
    unknown_212c = 0;
    if (net_direct)
        UpdateImportantVariables();
    if (!explosion_pending) {
        if (unknown_1b4 < 0.0001f) {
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
    unknown_20dc = 0.0f;
    if (unknown_c3c.y > 0.17f && unknown_20e0 < 3.4f) {
        float y = unknown_c3c.y;
        if (y > 0.29f)
            y = 0.29f;
        unknown_20dc = ((y - 0.17f) * 8.333334f) * (3.4f / unknown_20e0 - 1.0f) + 1.0f;
    }
    if (unknown_20d8 > unknown_20dc)
        unknown_20dc = unknown_20d8;
    unknown_44 = unknown_20dc;
    I3D_frame *sector = unknown_ac;
    if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)) && !unknown_217c && !unknown_20d4) {
        if (engine_on && ((model_frame->m_FrmFlags & FRMFLAGS_ON) || hidden_by_camera))
            SetMainLights(act_mission->game->night_mission);
        else
            SetMainLights(false);
    }
    if (!engine_on) {
        SetBrake(0.0f);
        SetPower(0.0f, true);
    }
    int result = C_Vehicle::Update(time);
    if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY))) {
        if (sector != unknown_ac) {
            // STRING: GAME 0x63239c
            if (strcmp(unknown_ac->GetName(), "sector tunelmnh") == 0) {
                if (engine_on)
                    unknown_20d4 = true;
            } else {
                if (!act_mission->game->night_mission)
                    SetProjectors(0);
                unknown_20d4 = false;
                unknown_217c = false;
            }
        }
        if (unknown_20d4 && !unknown_217c && ((model_frame->m_FrmFlags & FRMFLAGS_ON) || hidden_by_camera)) {
            SetMainLights(true);
            SetProjectors(VLIGHT_PROJECTORS);
        }
    }
    if (tank_hits_left < tank_hit_count) {
        float fuel = tank_fuel;
        if (fuel > 2.0f)
            SetFuel(fuel - (float)((tank_hit_count - tank_hits_left) * time) * 0.0005f);
    }
    unknown_20c8 = false;
    unknown_20f2 = false;
    seats_damage = 0.0f;
    // the damage the seats took
    if (v_seats.size()) {
        int i = v_seats.size();
        while (i--) {
            if (v_seats[i].damage > 0.0f) {
                if (v_seats[i].owner) {
                    v_seats[i].owner->Hit(5, S_vector(0.0f, 0.0f, 0.0f), S_vector(0.0f, 0.0f, 0.0f),
                        S_vector(0.0f, 0.0f, 0.0f), v_seats[i].damage, this, 0, NULL);
                    seats_damage += v_seats[i].damage;
                }
                v_seats[i].damage = 0.0f;
            }
        }
    }
    if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)) && !explosion_pending) {
        if (result == 2)
            SetActState(ACTSTATE_INACTIVE);
        else if (result == 0 && !traffic_car)
            SetActState(ACTSTATE_NONE);
    }
    // section 5: the frame under the car
    if (shadow_frame) {
        if (!(shadow_frame->m_FrmFlags & FRMFLAGS_ON) && !unknown_2218) {
            shadow_frame->SetPos(0.0f, -1000.0f, 0.0f);
            shadow_frame->Update();
        } else {
            S_vector hit_pos;
            S_vector normal;
            S_vector down(0.0f, -10.0f, 0.0f);
            if (gifCollision.TestLineV(world_pos, down, &hit_pos, &normal,
                DYNCOLLF_UPPER | DYNCOLLF_UNKNOWN_100 | DYNCOLLF_UNKNOWN_200 | DYNCOLLF_UNKNOWN_400 |
                DYNCOLLF_UNKNOWN_800, 0)) {
                S_vector u = normal.Cross(unknown_c3c.Cross(normal));
                u.Normalize();
                shadow_frame->SetPos(hit_pos - (u * pivot_pos.z + u * empty_center_of_mass.z) + normal * 0.05f);
                shadow_frame->SetDir1(u, normal);
                shadow_frame->Update();
                C_Vehicle::scene->SetFrameSector(shadow_frame);
            } else
                shadow_frame->SetPos(0.0f, -1000.0f, 0.0f);
            shadow_frame->Update();
        }
    }
    if (!net_direct) {
        dir = unknown_c3c;
        pos = model_pos;
    }
    // section 6: the driver is hurt by what the wheels roll on
    if (v_seats.size() && v_seats[0].owner && !net_direct && num_wheels) {
        bool found = false;
        int i = num_wheels;
        while (i--) {
            if (wheels[i]->material == 40 || wheels[i]->material == 31) {
                found = true;
                break;
            }
        }
        if (found && v_seats.size()) {
            int j = v_seats.size();
            while (j--) {
                C_human *owner = v_seats[j].owner;
                if (owner && (int)owner > 100 && (owner->type == ACTOR_PLAYER || owner->type == ACTOR_ENTITY))
                    owner->Hit(5, dir, dir, dir, owner->properties[HUMAN_PROPERTY_ENERGY] + 1.0f, NULL, 5, NULL);
            }
        }
    }
    if (unknown_2218) {
        if (v_seats.size() && !(seats[0].mass > 0.0f)) {
            if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)))
                SetActState(ACTSTATE_INACTIVE);
            speed = 0.0f;
        }
        unknown_2218 = false;
    }
    // section 7: the traffic's cars that are in the car's way
    if (!traffic_car) {
        unknown_20e4 += time;
        if (horn || siren)
            unknown_20e4 = 0;
        if (unknown_20e4 < 3000 && (!driven_by_player || speed > 18.0f) && horn_snd_b) {
            std::vector<C_traffic_car::S_ELEMENT *> elems = C_traffic_car::v_elems;
            int k = elems.size();
            while (k--) {
                C_car *tcar = elems[k]->car;
                if (!tcar->police_car && !tcar->unknown_2105) {
                    S_vector tpos = elems[k]->car->pos;
                    S_vector d = tpos - model_pos;
                    float range = speed * (1.0f / 28.0f);
                    if (range > 1.0f)
                        range = 1.0f;
                    range = range * 2500.0f;
                    if (d.Square() < range && d.AngleTo(velocity) < 0.5f) {
                        bool behind = true;
                        if (d.Dot(unknown_c48) < 0.0f)
                            behind = false;
                        S_vector tdir = elems[k]->car->dir;
                        if (tdir.Dot(dir) < 0.0f)
                            behind = !behind;
                        elems[k]->car->unknown_2208 = true;
                        elems[k]->car->unknown_2209 = behind;
                    }
                }
            }
        }
    }
    unknown_2120 = pos;
    if (unknown_2106)
        SetActState(ACTSTATE_NONE);
    unknown_221b = false;
}

// PC only, Update's (the name is a placeholder). A car a cutscene or a record plays: its speed from the move since the
// last tick, its engine, steering, gear and brake lights from the packed state PlayStep leaves in record_state and
// record_broken_wheels, then the wheels settled on the ground
// FUNCTION: GAME 0x421b00
void C_car::UpdateFromRecord(uint time)
{
    float dt = (float)time * 0.001f;
    if (!(act_flags & (ACTF_CUTSCENE_PLAYED | ACTF_CUTSCENE_PLAY)))
        velocity = (pos - unknown_2120) / dt;
    unknown_5b4 = velocity.Magnitude() * dt;
    UpdateImportantVariables();
    rotations = (ushort)record_state * (1.0f / 65535.0f) * max_rotations;
    if (rotations < 1.0f)
        engine_on = false;
    else
        engine_on = true;
    record_state >>= 16;
    SetSteer((char)record_state * (1.0f / 127.0f) * unknown_608);
    record_state >>= 8;
    SetGear((record_state & 0xff) - 1);
    uchar bits = record_broken_wheels;
    int i = num_wheels;
    if (i > 8)
        i = 8;
    while (i)
    {
        i--;
        uint f = wheels[i]->flags;
        if (bits & (1 << i))
            f |= WHEELF_UNKNOWN_1000000 | WHEELF_UNKNOWN_10;
        else
            f &= ~(WHEELF_UNKNOWN_1000000 | WHEELF_UNKNOWN_10);
        wheels[i]->flags = f;
        wheels[i]->unknown_108 = 0.0f;
    }
    S_vector g = -up;
    DoWheelsCollision(dt, g, false);
}

// A car blown up: the lights off, the explosion and its debris, a wreck (the car database's model of the car) put in
// its place with the car's speed, the wheels and deform zones thrown off it, and the car itself taken out of the game.
// A car of a cutscene (net_direct) throws nothing off and takes no impulse; the humans in the seats are thrown into the
// air from the wreck, or from the car where the wreck failed
// FUNCTION: GAME 0x421d60
bool C_car::CarExplosion(uint unknown)
{
    S_vector pos = world_pos;
    SetIndicatorAuto(false);
    SetLightUnknown800(false);
    SetLightUnknown8000(false);
    SetLight(false);
    SetLightUnknown10(false);
    SetLightUnknown20(false);
    SetIndicatorL(false);
    SetIndicatorR(false);
    SetMainLights(false);
    SetLightUnknown100(false);
    SetLightUnknown1000(false);
    S_vector explosion_pos = pos;
    act_mission->GetGame()->NewExplosion(this, explosion_pos, CAR_EXPLOSION_RANGE, CAR_EXPLOSION_POWER, !net_direct,
        true, true, CAR_EXPLOSION_SOUND);
    if (act_mission->GetGame()->score_on)
        act_mission->GetGame()->ScoreSet(act_mission->GetGame()->score + 100);
    if (!net_direct)
        ExternalImpuls(S_vector(0.0f, mass, 0.0f), pos, 0, S_vector(1.0f, 1.0f, 1.0f));
    act_mission->GetGame()->debris.GenerateDebris(pos, 30, 0.1f, 0.5f, 10.0f, NULL);
    C_car *wreck = new C_car;
    C_car *car = wreck;
    if (wreck)
    {
        I3D_model *model = (I3D_model *)driver->CreateFrame(FRAME_MODEL);
        if (model)
        {
            const char *wreck_name = mafiaCarDatabase.GetWreckageByModel(model_name);
            if (wreck_name && model_cache.Open(model, wreck_name, 0, NULL, NULL, NULL) == I3D_OK)
            {
                // STRING: GAME 0x6323ac
                model->SetName("aaaaa");
                model->LinkTo(act_mission->scene->primary_sector, 0);
                model->SetPos(model_frame->GetWorldPos());
                model->SetRot(model_frame->GetWorldRot());
                wreck->unknown_c70 = 3;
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
                    wreck->unknown_1b4 = 0.0f;
                    wreck->unknown_1ec = 0.0f;
                    wreck->unknown_20c4 = 0.0f;
                    unknown_20c4 = 0.0f;
                    unknown_1b4 = 0.0f;
                    unknown_1ec = 0.0f;
                    wreck->SetVelocity(velocity);
                    wreck->SetAngularVelocity(angular_velocity);
                    wreck->unknown_2218 = false;
                    wreck->SetUnknown65(true);
                    if (!net_direct)
                    {
                        int i = num_wheels;
                        while (i)
                        {
                            i--;
                            if (!(wheels[i]->flags & WHEELF_DROPPED_OUT))
                            {
                                S_vector dir = wheels[i]->world_pos - world_pos;
                                dir.Normalize();
                                dir *= 90.0f;
                                dir.y = fabs(dir.y);
                                Prepare_DropOut_Wheel(this, i, S_vector(0.0f, 0.0f, 0.0f), &dir);
                            }
                        }
                        i = deform_zones.size();
                        while (i)
                        {
                            i--;
                            if (!(deform_zones[i].flags & 1))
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
                                deform_zones[i].unknown_20 = 0.0f;
                            }
                        }
                    }
                    SetIndicatorAuto(false);
                    SetLightUnknown800(false);
                    SetLightUnknown8000(false);
                    SetLight(false);
                    SetLightUnknown10(false);
                    SetLightUnknown20(false);
                    SetIndicatorL(false);
                    SetIndicatorR(false);
                    SetMainLights(false);
                    SetLightUnknown100(false);
                    SetLightUnknown1000(false);
                    sounds_on = false;
                    EnableSounds(false);
                    DeactivateCar(0);
                    ShadowCarOn(false);
                    if (act_mission->GetGame()->camera.GetCar() == this)
                        act_mission->GetGame()->camera.SetCar(wreck);
                    model_frame->SetOn(false);
                    model_frame->Update();
                    model->Release();
                    if (!traffic_car)
                        unknown_2106 = true;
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
    int i = v_seats.size();
    while (i)
    {
        i--;
        C_human *human = v_seats[i].owner;
        if (human && (human->type == ACTOR_PLAYER || human->type == ACTOR_ENTITY))
            human->EineMeineKleineAutoInLuft(car);
    }
    unknown_1b4 = 0.0f;
    dead = true;
    SetEngineOn(false, true);
    explosion_pending = false;
    return true;
}

// The car taken out of the game: the sounds off, the seats' using objects taken from the game's, the shadow off and the
// vehicle deactivated; a car of the traffic loses its projector lights (by day)
// FUNCTION: GAME 0x422ad0
void C_car::DeactivateCar(uint unknown)
{
    EnableSounds(false);
    seat_objects = 0;
    int i = v_seats.size();
    while (i)
    {
        i--;
        if (v_seats[i].occupied)
        {
            act_mission->GetGame()->using_object.DelObject(&v_seats[i].using_object);
            if (i == 1)
                act_mission->GetGame()->using_object.DelObject(&v_seats[1].using_object_2);
        }
    }
    ShadowCarOn(false);
    Deactivate(unknown);
    locks = 0;
    if (traffic_car && !act_mission->GetGame()->night_mission)
    {
        SetProjectors(0);
    }
}

// PS2 name and parameters, which C_mission::FrmActBuff_IsActiveActor calls with 0 and true: ResetCar's, but only the
// seats not yet usable are offered again, then the doors closed and, with the second parameter, the car repaired in
// the game's data (alive, its tank and motor whole)
// FUNCTION: GAME 0x422be0
void C_car::Reset(float unknown, bool unknown2)
{
    if (unknown == 0.0f)
        unknown_2218 = true;
    else
        unknown_2218 = false;
    C_Vehicle::Reset(unknown, unknown2);
    enter_protect = 0xffffffff;
    enter_protected = false;
    if (speed < 0.3f)
    {
        int i = v_seats.size();
        while (i)
        {
            i--;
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
                            act_mission->GetGame()->using_object.AddObject(&v_seats[1].using_object_2);
                        else
                            act_mission->GetGame()->using_object.DelObject(&v_seats[1].using_object_2);
                    }
                    act_mission->GetGame()->using_object.AddObject(&v_seats[i].using_object);
                    seat_objects |= mask;
                }
            }
        }
    }
    EnableSounds(false);
    int door = seats.size();
    while (door)
    {
        door--;
        OpenDoor(door, 0.0f, true);
    }
    if (unknown2)
    {
        unknown_20c4 = unknown_20b4.z;
        dead = false;
        explosion_pending = false;
        explosion_time = 0;
        driver_killed = false;
        unknown_220b = false;
        tank_hits_left = tank_hit_count;
        break_motor = false;
    }
    if (!dead)
        ShadowCarOn(true);
    if (traffic_car && !act_mission->GetGame()->night_mission)
        unknown_ac = act_mission->scene->GetPrimarySector();
    mafia_car = false;
    SetActState(ACTSTATE_ACTIVE);
    unknown_20e4 = 0;
    death_fade_time = 0;
    in_water = false;
    door_lock_time = 0;
    door_locked = false;
    lock_count = 1;
    LockVehicle(false);
    unknown_20cc = NULL;
    dir = unknown_c3c;
    unknown_20d4 = false;
    unknown_2106 = false;
    unknown_221b = false;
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
    unknown_2218 = true;
    Reset1();
    enter_protect = 0xffffffff;
    enter_protected = false;
    if (speed < 0.3f)
    {
        int i = v_seats.size();
        while (i)
        {
            i--;
            if (v_seats[i].occupied)
            {
                if (seats[i].mass > 0.0f)
                    v_seats[i].using_object.item.ammo_loaded = USING_ACTION_HIJACK_CAR;
                else if (i < 2)
                    v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_FRONT;
                else
                    v_seats[i].using_object.item.ammo_loaded = USING_ACTION_GET_IN_BACK;
                act_mission->GetGame()->using_object.AddObject(&v_seats[i].using_object);
                if (i == 1)
                {
                    if (!(seats[0].mass > 0.0f) && !(seats[1].mass > 0.0f))
                        act_mission->GetGame()->using_object.AddObject(&v_seats[1].using_object_2);
                    else
                        act_mission->GetGame()->using_object.DelObject(&v_seats[1].using_object_2);
                }
                seat_objects |= 1 << i;
            }
        }
    }
    if (!dead)
        ShadowCarOn(true);
    if (traffic_car && !act_mission->GetGame()->night_mission)
        unknown_ac = act_mission->scene->GetPrimarySector();
    SetActState(ACTSTATE_ACTIVE);
    death_fade_time = 0;
    unknown_20cc = NULL;
    dir = unknown_c3c;
    unknown_20d4 = false;
    unknown_221b = false;
    sounds_on = true;
    EnableSounds(true);
}

// The car pos is close enough behind (the answer is the car, NULL if it isn't); with range 0 or less the range is the
// car's speed times 1.8 and the wheels' materials (unknown_2130) must all be on the road
// FUNCTION: GAME 0x4230e0
C_car *C_car::ChcesMeSejmout(const S_vector &pos, float range)
{
    if (range <= 0.0f)
    {
        if (!(unknown_212c & CAR_UNKNOWN_212C_1))
        {
            unknown_2130 = true;
            unknown_212c |= CAR_UNKNOWN_212C_1;
            int i = num_wheels;
            while (i)
            {
                i--;
                S_wheel *wheel = wheels[i];
                if ((wheel->flags & WHEELF_COLLISION) && !(wheel->flags & WHEELF_DROPPED_OUT) &&
                    wheel->material != MAT_ASPHALT && wheel->material != MAT_RAILS)
                {
                    unknown_2130 = false;
                    break;
                }
            }
        }
        if (unknown_2130)
            return NULL;
    }
    S_vector d1 = pos - GetAIPos(true);
    S_vector d2 = pos - GetAIPos(false);
    if (d1.Square() > d2.Square())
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
        angle = d1.AngleTo(unknown_c3c);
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
    while (i)
    {
        i--;
        ((I3D_visual *)frames[i])->SetShadowMode(SHADOW_MODE_0);
    }
}

// FUNCTION: GAME 0x4233e0
void C_car::SetTransparency(float alpha)
{
    std::vector<I3D_frame *> frames;
    model_frame->EnumFrames(CbEnumObj6, (uint)&frames, ENUMF_VISUAL | ENUMF_WILDMASK, "*");
    uint i = frames.size();
    while (i)
    {
        i--;
        uint j = deform_zones.size();
        while (j)
        {
            j--;
            S_DEFORM_ZONE &zone = deform_zones[j];
            if (zone.frame == frames[i] && (zone.flags & 1))
                goto next;
        }
        j = num_wheels;
        while (j)
        {
            j--;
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
    if (!unknown_20b0)
    {
        int i = deform_zones.size();
        while (i)
        {
            i--;
            S_DEFORM_ZONE &zone = deform_zones[i];
            if (!(zone.flags & 1) && zone.frame == frm)
            {
                if (zone.type == DEFZONE_GLASS)
                    return MAT_GLASS;
                if (zone.type == 9)
                    return 0x12;
            }
        }
        i = num_wheels;
        while (i)
        {
            i--;
            if (wheels[i]->frame == frm)
                return MAT_METAL_STRUCTURE;
        }
        return 0x14;
    }
    return -1;
}

// A hit on the car (PS2 name and parameters; the names are ours). A shot on one of the car's frames goes to the
// actor of the frame, a shot on the car's body hits its deform zones, wheels and tank; a stroke deforms the car, an
// explosion pushes it and a fire burns it. A hit on a traffic car's frame tells the traffic.
// FUNCTION: GAME 0x423600
bool C_car::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act, uint u,
    I3D_frame *frm)
{
    switch (type)
    {
    case HIT_SHOT:
    {
        I3D_frame *fr = frm;
        if (!fr)
        {
            S_vector d = v2 - v1;
            I3D_COLLISION col;
            memset(&col, 0, sizeof(col));
            fr = C_Vehicle::scene->TestColHierarchy(d, v1, model_frame, col, 0, NULL, 0, NULL);
            if (!fr)
                break;
        }
        unknown_20b0 = false;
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
            unknown_20b0 = true;
            if (p)
                (*p)->Hit(HIT_SHOT, v1, v2, v3, f, act, u, fr);
            if (!unknown_2105)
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
                deform_zones[i].unknown_20 -= f - (deform_zones[i].unknown_24 * 0.01f) * f;
                unknown_f8 |= VEHDAMAGEF_UNKNOWN_2;
                deform_zones[i].flags |= DEFZONEF_DAMAGED;
                if (deform_zones[i].unknown_20 < 0.0f)
                    deform_zones[i].unknown_20 = 0.0f;
                if (deform_zones[i].type == DEFZONE_GLASS)
                    DeformGlass(i, v1);
                else if (deform_zones[i].unknown_20 <= 0.0f)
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
                    wheels[i]->unknown_18c -= f - (wheels[i]->unknown_194 * 0.01f) * f;
                    unknown_f8 |= VEHDAMAGEF_UNKNOWN_2;
                    wheels[i]->flags |= WHEELF_UNKNOWN_10000000;
                    if (wheels[i]->unknown_18c < 0.0f)
                    {
                        wheels[i]->unknown_18c = 0.0f;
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
        S_vector d = world_pos - v2;
        d.Normalize();
        d *= f * 18.0f;
        S_vector p = world_pos;
        if (d.Dot(up) > 0.0f)
            p += up * 0.25f;
        else
            p -= up * 0.25f;
        if (d.Dot(unknown_c3c) > 0.0f)
            p -= unknown_c3c * 0.6f;
        else
            p += unknown_c3c * 0.6f;
        if (d.Dot(unknown_c48) > 0.0f)
            p -= unknown_c48 * 0.4f;
        else
            p += unknown_c48 * 0.4f;
        ExternalImpuls(d, p, 0, S_vector(1.0f, 1.0f, 1.0f));
        for (int i = deform_zones.size(); i--;)
        {
            if (!(deform_zones[i].flags & DEFZONEF_HIDDEN) && deform_zones[i].type == DEFZONE_GLASS)
            {
                deform_zones[i].unknown_20 -= f - (deform_zones[i].unknown_24 * 0.01f) * f;
                unknown_f8 |= VEHDAMAGEF_UNKNOWN_2;
                deform_zones[i].flags |= DEFZONEF_DAMAGED;
                if (deform_zones[i].unknown_20 < 0.0f)
                    deform_zones[i].unknown_20 = 0.0f;
                S_vector n = v1;
                n.Normalize();
                DeformGlass(i, v1 * (f * 0.05f));
            }
        }
        if (detail_flags & VEHDETAIL_DAMAGE)
        {
            unknown_1b4 -= f - (unknown_1bc * 0.01f) * f;
            if (unknown_1b4 < 0.0f)
                unknown_1b4 = 0.0f;
            unknown_1b0 = unknown_1b4 / unknown_1b8 * (1.0f - unknown_1ac) + unknown_1ac;
            unknown_f8 |= VEHDAMAGEF_UNKNOWN_4;
            if (unknown_1b4 <= 0.0f)
                unknown_5f0 = true;
            unknown_1ec -= f - (unknown_1f4 * 0.01f) * f;
            if (unknown_1ec < 0.0f)
                unknown_1ec = 0.0f;
            unknown_f8 |= VEHDAMAGEF_UNKNOWN_8;
        }
        float len = d.Magnitude() * 10.0f;
        unknown_20c4 -= (len - (unknown_20c0 * 0.01f) * len) / unknown_20b4.x * unknown_20b4.z;
        unknown_20c8 = true;
        wake_request = true;
        if (unknown_20c4 < 0.0f)
            unknown_20c4 = 0.0f;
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
        S_vector pos = v2;
        ExternalImpuls(m, pos, 1, S_vector(1.0f, 0.0f, 1.0f));
        if ((detail_flags & VEHDETAIL_DAMAGE) && !unknown_20c8)
        {
            float e = mass * 4.0f;
            unknown_20c4 -= (e - (unknown_20c0 * 0.01f) * e) / unknown_20b4.x * unknown_20b4.z;
            if (unknown_20c4 < 0.0f)
                unknown_20c4 = 0.0f;
            unknown_20c8 = true;
        }
        wake_request = true;
        SetActState(ACTSTATE_ACTIVE);
        break;
    }
    case HIT_FIRE:
        if (!(detail_flags & VEHDETAIL_DAMAGE))
            break;
        unknown_1b4 -= f - (unknown_1bc * 0.01f) * f;
        if (unknown_1b4 < 0.1f)
            unknown_1b4 = 0.0f;
        unknown_20c4 -= f - (unknown_20c0 * 0.01f) * f;
        if (unknown_20c4 < 0.1f)
            unknown_20c4 = 0.0f;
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

// The part of the move after which a sphere of radius r around d (relative to pos) moving by move - dir is first met,
// 0 where it is met already, negative where it isn't: as C_actor.cpp's PossibleCollSphere, with its center given
// relative to pos (the name is ours)
static inline float CarCollSphere(const S_vector &d, const S_vector &move, const S_vector &dir, float r)
{
    S_vector v = move - dir;
    float rr = r * r;
    float t;
    if (d.Dot(d) <= rr)
        t = 0.0f;
    else
    {
        float a = v.Dot(v);
        if (a <= 0.0f)
            t = -1.0f;
        else
        {
            float b = v.Dot(d) * 2.0f;
            float disc = b * b - (d.Dot(d) - rr) * a * 4.0f;
            if (disc < 0.0f)
                t = disc;
            else
            {
                float s = (float)sqrt(disc);
                float inv = 1.0f / (a * 2.0f);
                float t1 = (s - b) * inv;
                t = (-b - s) * inv;
                if (t1 < t)
                    t = t1;
            }
        }
    }
    return t;
}

// Whether the car, moved by its velocity, may run into the actor moving by dir: the part of the move after which the
// car's spheres (its two points, two places it remembers) meet the sphere of the radius around pos, the nearest into
// dist (2 where none does); the vectors by value, PS2's by reference. The parameters' names are ours
// FUNCTION: GAME 0x4248e0
bool C_car::IsPossibleColl(C_actor *act, S_vector pos, S_vector dir, float radius, float &dist, C_actor **coll)
{
    if (coll)
        *coll = this;
    S_vector vel = velocity;
    if (forward_force_max < 0.0001f)
        return false;
    float margin = speed * 6.0f + 0.1f;
    dist = 2.0f;
    if (unknown_217e)
    {
        S_vector move(0.0f, 0.0f, 0.0f);
        S_vector d(unknown_2180.x - pos.x, unknown_2180.y - pos.y, unknown_2180.z - pos.z);
        float t = CarCollSphere(d, move, dir, radius + 0.9f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
    }
    float len = dir.Magnitude() + margin + 4.0f;
    float dx = world_pos.x - pos.x;
    float dy = world_pos.y - pos.y;
    float dz = world_pos.z - pos.z;
    if (len * len < dx * dx + dy * dy + dz * dz)
        goto done;
    vel.Normalize();
    vel *= margin;
    if (unknown_2160.y > -100000.0f)
    {
        S_vector d(unknown_2160.x - pos.x, unknown_2160.y - pos.y, unknown_2160.z - pos.z);
        float t = CarCollSphere(d, vel, dir, radius + 1.2f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
    }
    {
        S_vector p0 = unknown_2010 * model_matrix;
        S_vector d = p0 - pos;
        float t = CarCollSphere(d, vel, dir, radius + 0.9f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
        t = gifCollision.TestSphereSphere(pos, dir, radius, world_pos, vel, 0.9f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
        t = gifCollision.TestSphereSphere(pos, dir, radius, unknown_201c * model_matrix, vel, 0.9f);
        if (t >= 0.0f && t <= 1.0f && t < dist)
            dist = t;
    }
done:
    if (dist >= 0.0f)
        return true;
    return false;
}

// FUNCTION: GAME 0x425040
bool C_car::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, I3D_frame *frm)
{
    SetActState(0);
    unknown_221b = true;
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
        S_vector pos;
        pos.x = world_pos.x;
        pos.y = v1.y - world_pos.y + world_pos.y;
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
bool C_car::Actor_Col_Info(const void *context, const S_vector &v1, const S_vector &v2, S_vector *p1, S_vector *p2,
    float *f1, S_vector *p3, float *f2, bool &b)
{
    const g_collision_header *coll = (const g_collision_header *)context;
    const g_collision_header *owned = NULL;
    if (coll->flags & COLLHF_UNKNOWN_40)
        owned = coll;
    C_actor *act = owned->owner;
    b = false;
    if (act)
    {
        switch (act->type)
        {
        case ACTOR_DYN_OBJECT:
            ((C_dyn_object *)act)->GetRVelMassJ(v1, v2, p1, p2, f1, p3);
            *f2 = -1.3f;
            return true;
        case ACTOR_CRASH_OBJ:
        case ACTOR_BOX_NEW:
            ((C_PhThing *)act)->GetRVelMassJ(v1, v2, p1, p2, f1, p3);
            *f2 = -1.3f;
            return true;
        case ACTOR_CAR:
            ((C_car *)act)->GetRVelMassJ(v1, v2, p1, p2, f1, p3);
            *f2 = -1.2f;
            b = true;
            return true;
        case ACTOR_DROP_OUT:
            ((C_PhThing *)act)->GetRVelMassJ(v1, v2, p1, p2, f1, p3);
            *f2 = -1.1f;
            return true;
        case ACTOR_PLAYER:
        case ACTOR_DON_OCAS:
        case ACTOR_PUMPER:
        case ACTOR_ENTITY:
            *p1 = S_vector(0.0f, 0.0f, 0.0f);
            *p2 = S_vector(0.0f, 0.0f, 0.0f);
            *f1 = 80.0f;
            goto common;
        case ACTOR_DOG:
            *p1 = S_vector(0.0f, 0.0f, 0.0f);
            *p2 = S_vector(0.0f, 0.0f, 0.0f);
            *f1 = 30.0f;
        common:
            p3->Zero();
            *f2 = -1.0f;
            return true;
        case ACTOR_DOOR:
        case ACTOR_RAILWAY:
        case ACTOR_AIRPLANE:
        case ACTOR_WAGON:
            goto fixed;
        }
        return false;
    }
fixed:
    *p1 = S_vector(0.0f, 0.0f, 0.0f);
    *p2 = S_vector(0.0f, 0.0f, 0.0f);
    *f1 = 800000.0f;
    p3->x = p3->y = p3->z = 0.0f;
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
    if (coll->flags & COLLHF_UNKNOWN_40)
        owned = coll;
    C_actor *act = owned->owner;
    if (!act)
        return;
    float dot = 0.0f;
    switch (act->type)
    {
    case ACTOR_PLAYER:
    case ACTOR_DON_OCAS:
    case ACTOR_PUMPER:
    case ACTOR_ENTITY:
        act->Collision(car, v1, car->velocity, v3, f, owned->frame);
        break;
    case ACTOR_CAR:
        if (car->police_watched && act_mission->game->shvestky.active || car->driven_by_player)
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
    if (car->police_watched && act_mission->game->shvestky.active)
    {
        if (dot < 0.0001f)
            dot = car->speed;
        act_mission->game->shvestky.CarCollision(car, (uint *)other, dot);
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
    if (coll->flags & COLLHF_UNKNOWN_40)
        owned = coll;
    C_actor *act = owned->owner;
    if (!act)
        return;
    S_vector vel;
    switch (act->type)
    {
    case ACTOR_PLAYER:
    case ACTOR_DON_OCAS:
    case ACTOR_ENTITY:
    {
        S_vector n = -v2;
        n.Normalize();
        if (car->speed < 2.0f)
        {
            if (!(fabs(car->unknown_c3c.x * v3.x + car->unknown_c3c.y * v3.y + car->unknown_c3c.z * v3.z) > 0.7f))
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

// PS2 name: whether the actor whose collision it is may be run into (a door, a railway's, an aeroplane, a locked car,
// someone on foot where the car is slow)
// FUNCTION: GAME 0x425970
bool C_car::Actor_Filter(const void *context, const void *other, bool &b)
{
    const g_collision_header *coll = (const g_collision_header *)other;
    const g_collision_header *owned = NULL;
    if (coll->flags & COLLHF_UNKNOWN_40)
        owned = coll;
    C_actor *act = owned->owner;
    if (act)
    {
        int type = act->type;
        if (type == ACTOR_DOOR || type == ACTOR_RAILWAY || type == ACTOR_WAGON || type == ACTOR_AIRPLANE)
            return true;
        if (type == ACTOR_CAR)
        {
            if ((uchar)(((C_car *)act)->vehicle_flags >> 28) & 1)
                return true;
        }
        else if (type == ACTOR_PLAYER || type == ACTOR_ENTITY || type == ACTOR_DON_OCAS)
        {
            if (((C_car *)context)->speed < 4.0f)
                return true;
        }
    }
    return false;
}

// PS2 name: the car was hit (or hit something): debris and flashes where it was hard, the front and the back that took
// it, damage to the people in it, the police told, the car's damage
// FUNCTION: GAME 0x4259e0
void C_car::Was_Collision(const void *context, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    const S_vector &v4, const void *p1, const void *p2, bool b)
{
    C_car *car = (C_car *)context;
    float power = v1.Magnitude() / car->GetMass();
    const g_collision_header *coll = (const g_collision_header *)p2;
    int material = 0;
    if (coll)
        material = coll->material;
    if (p1 || C_Vehicle::v_materials[C_Vehicle::s_material_conv_tbl[material]].unknown_28 < 0)
    {
    {
        int count = 0;
        if (power > 6.0f)
        {
            count = (int)power;
            if (count > 10)
                count = 10;
        }
        act_mission->game->debris.GenerateDebris(v3, count, 0.05f, 0.9f, 6.0f, NULL);
    }
    {
        float len = v4.Magnitude();
        S_FLASH_INIT fi;
        memset(&fi, 0, sizeof(fi));
        fi.pos = &v3;
        fi.pos_spread = 0.2f;
        if (power > 5.0f)
        {
            fi.count = (int)power;
            if (fi.count > 15)
                fi.count = 15;
            S_vector w;
            w = S_vector(0.0f, 1.0f, 0.0f);
            fi.dir = &w;
            fi.dir_spread = 1.0f;
            fi.speed_max = 10.0f;
            fi.speed_min = 6.0f;
            fi.time_max = 0.2f;
            fi.time_min = 0.085f;
            act_mission->game->debris.GenerateFlash(&fi);
        }
        else if (!p1 && len > 2.0f)
        {
            float t = len * 0.06666667f;
            if (t > 1.0f)
                t = 1.0f;
            fi.count = (int)(7.0f * t);
            if (fi.count > 7)
                fi.count = 7;
            S_vector w;
            w = -v4;
            w.Normalize();
            w = w + S_vector(0.0f, 0.5f, 0.0f);
            w.Normalize();
            fi.dir = &w;
            fi.dir_spread = 1.0f;
            fi.drift = &v4;
            fi.speed_max = (fi.speed_min = 4.0f * t + 2.0f) + 3.0f;
            fi.time_min = (1.0f - t) * 0.1f + 0.085f;
            fi.time_max = fi.time_min + 0.075f;
            act_mission->game->debris.GenerateFlash(&fi);
        }
    }
    }
    float angle = v1.AngleTo(S_vector(0.0f, 1.0f, 0.0f));
    if (angle > 0.78f && angle < 2.355f)
    {
        angle = v1.AngleTo(car->unknown_c3c);
        if (angle < 0.78f)
        {
            if (!p1)
                car->unknown_2215 = true;
            car->unknown_2217 = true;
        }
        else if (angle > 2.355f)
        {
            if (!p1)
                car->unknown_2214 = true;
            car->unknown_2216 = true;
        }
    }
    float dmg = (p1 ? power - 4.0f : power - 8.3f) * 3.71f;
    float k = 1.0f;
    if (v1.AngleTo(car->up) > 2.7f && !p1)
    {
        k = 2.0f;
        if (!car->unknown_98)
            dmg = fabs(dmg);
    }
    if (dmg > 0.0f)
    {
        int i = car->seats.size();
        if (i)
        {
            do
            {
                i--;
                if (car->GetOwner(i))
                {
                    if (car->unknown_98)
                        car->v_seats[i].damage += dmg;
                    else
                    {
                        if (k > 1.0f)
                            dmg = car->GetOwner(i)->properties[1] + 1.0f;
                        car->v_seats[i].damage += dmg;
                    }
                }
            } while (i);
        }
    }
    if (car->police_watched && act_mission->game->shvestky.active)
    {
        float m = v4.Magnitude();
        m = fabs(m * cos(v4.AngleTo(v1)));
        act_mission->game->shvestky.CarCollision(car, (uint *)p2, m);
    }
    float impact = car->GetMass() * power;
    car->unknown_216c = 0;
    if (impact > car->unknown_20b4.y)
    {
        car->unknown_20c4 = car->unknown_20c4 -
            (impact - (car->unknown_20c0 * 0.01f) * impact) / car->unknown_20b4.x * car->unknown_20b4.z;
        if (car->unknown_20c4 < 0.0f)
            car->unknown_20c4 = 0.0f;
        car->unknown_20c8 = true;
    }
    if (p1)
        car->unknown_20cc = (C_actor *)p1;
    car->unknown_f8 &= ~1;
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
    act_mission->GetGame()->ClearFrameFromFireHole(car->frame);
}

// PS2 name: the sound is the default when none is given
// FUNCTION: GAME 0x4262f0
void C_car::Break_Glass(const void *context, int i, const S_vector &pos, const char *name)
{
    C_car *car = (C_car *)context;
    if (!name)
        act_mission->GetGame()->glass.BreakGlass(car->deform_zones[i].frame, &pos, "lustr1.wav", true);
    else
        act_mission->GetGame()->glass.BreakGlass(car->deform_zones[i].frame, &pos, name, true);
}

// PS2 name
// FUNCTION: GAME 0x426330
void C_car::Wake_Up(const void *context)
{
    ((C_car *)context)->SetActState(ACTSTATE_ACTIVE);
}

// The body's line test: what the car does with the surface it touched, and whether the touch counts (the actor of the
// surface or NULL). A crash object breaks into pieces, the death material fails the player, the water drowns the car's
// sound, the Maslovka makes a bounce, and a tyre rolling over an irenka's spikes bursts
// FUNCTION: GAME 0x426340
const void *C_car::Collision_Filter_Body(const void *context, const void *other, const S_vector &v1, const S_vector &v2)
{
    C_car *car = (C_car *)context;
    int material = ((g_collision_header *)other)->material;
    if (material == MAT_CRASH)
    {
        if (car->GetSpeed() > 0.1f && (((g_collision_header *)other)->flags & (COLLHF_UNKNOWN_40 | COLLHF_UNKNOWN_80)))
        {
            S_vector dir = -car->velocity;
            dir.Normalize();
            S_vector pos = v1 + dir * 3.0f;
            S_vector vel = car->velocity;
            CreateCrashModel(((g_collision_header *)other)->frame, pos, vel, 2.0f);
            return NULL;
        }
        return other;
    }
    if (material == MAT_DEATH)
    {
        car->in_water = true;
        if ((uint)car->GetOwner(0) > 100 && car->GetOwner(0)->type == ACTOR_PLAYER && !car->net_direct)
        {
            C_game *game = act_mission->game;
            game->game_failed = true;
            game->WFall_Player();
        }
        return other;
    }
    if (material == MAT_WATER_DEATH)
    {
        if (!car->in_water)
        {
            car->in_water = true;
            if (act_mission->options.particles >= OPTION_MEDIUM)
                act_mission->GetEffects()->CreateParticle(0x25, car->GetWorldPos(), S_vector(0.0f, 0.0f, 1.0f), 0,
                    NULL);
            if ((uint)car->GetOwner(0) > 100 && car->GetOwner(0)->type == ACTOR_PLAYER && !car->net_direct)
            {
                C_game *game = act_mission->game;
                game->game_failed = true;
                game->WFall_Player();
            }
            if (act_mission->options.game_sounds >= OPTION_MEDIUM)
            {
                S_vector d = act_mission->scene->GetActiveCamera()->GetWorldPos() - v1;
                if (d.Square() < 900.0f)
                {
                    I3D_sound *sound = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
                    if (sound)
                    {
                        sound->SetPos(v1);
                        sound_table.ConstructSound(sound, 0xec);
                        sound->SetOn(true);
                        act_mission->game->Play3DSound(sound);
                    }
                }
            }
            for (int i = car->seats.size(); i; )
            {
                i--;
                if (!car->traffic_car && car->GetOwner(i))
                    car->v_seats[i].damage = car->GetOwner(i)->properties[HUMAN_PROPERTY_ENERGY] + 1.0f;
            }
        }
        return NULL;
    }
    if (material == MAT_MASLOVKA)
    {
        if (!car->unknown_20f2)
        {
            float depth = car->world_pos.Dot(v2) - v1.Dot(v2);
            S_vector dir = v2;
            dir.y = 0.0f;
            dir.Normalize();
            float f = (-cos(dir.AngleTo(car->velocity))) * car->speed;
            if (depth > 0.0f)
            {
                f -= depth * 6.0f;
                if (f > 0.0f)
                {
                    dir *= f * car->mass;
                    car->ExternalImpuls(dir, car->world_pos, 0, S_vector(1.0f, 1.0f, 1.0f));
                    car->unknown_20f2 = true;
                    return NULL;
                }
            }
            else
            {
                dir *= car->mass * (f + 0.5f);
                car->ExternalImpuls(dir, car->world_pos, 0, S_vector(1.0f, 1.0f, 1.0f));
                if (car->unknown_221b)
                {
                    S_vector p = v2 * -depth;
                    car->frame->SetPos(car->frame->GetPos() + p);
                    car->frame->Update();
                    car->UpdateImportantVariables();
                    car->unknown_20f2 = true;
                    return NULL;
                }
            }
        }
        car->unknown_20f2 = true;
        return NULL;
    }
    if ((((g_collision_header *)other)->flags & COLLHF_UNKNOWN_40) && ((g_collision_header *)other)->owner)
    {
        if (car->invisible)
            return NULL;
        if (((g_collision_header *)other)->owner->type == ACTOR_IRENKA && car->num_wheels)
        {
            for (int i = car->num_wheels; i; )
            {
                i--;
                if (!(car->wheels[i]->flags & WHEELF_PUNCTURED) &&
                    ((C_irenka *)((g_collision_header *)other)->owner)->ZapichameSi(car->wheels[i]->unknown_28,
                        car->wheels[i]->unknown_28 - car->wheels[i]->unknown_4c))
                {
                    car->wheels[i]->flags |= WHEELF_PUNCTURED;
                    car->TyreBreakSnd(i);
                    return NULL;
                }
            }
        }
        return other;
    }
    if ((((g_collision_header *)other)->flags & COLLHF_CONTROL_SIGNAL) && !car->seats.empty() && car->speed > 6.0f)
    {
        S_vector dir = -car->velocity;
        dir.Normalize();
        S_vector from = v1 + dir * 3.0f;
        S_vector pos = v1;
        S_vector vel = car->velocity;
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
        part.velocity += *p * (1.0f / part.weight);
    part.rolling_friction = w->unknown_e0;
    part.friction = w->unknown_d4;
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
        zone->flags |= 1;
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
            drop->hit_sound = DROPOUT_SOUND_LIGHT;
        else
            drop->hit_sound = DROPOUT_SOUND_HEAVY;
        drop->material = MAT_UNKNOWN_14;
        break;
    }
    act_mission->game->AddTemporaryActor(drop);
    if (car_dropouts && car_dropouts->recording)
    {
        drop->AddToCutscene();
        cutscene.SetActorRecord(drop, true);
        S_car_dropped_part item;
        item.actor = drop;
        int number = i != DROPOUT_WHEEL ? car->unknown_4ccd20(0x18, j) : j;
        item.part = (i & 0xff) | (number << 8);
        car_dropouts->items.push_back(item);
    }
    return true;
}

// The car's init into the save's struct: the settings by member, the tyres as their index in v_tyre where b is set,
// the speed in km/h by the mass (PS2 name; returns nothing: the original leaves eax as the this pointer)
// FUNCTION: GAME 0x4272f0
void C_car::WriteSaveStruct(STCars *save, S_CARINIT *init, bool b)
{
    int i;

    save->unknown_7c8 = !(((uint)detail_flags >> 5) & 1);
    save->unknown_0[0] = init->unknown_0[0];
    save->unknown_0[1] = init->unknown_0[1];
    save->unknown_0[2] = init->unknown_0[2];
    save->unknown_c = init->unknown_c;
    save->unknown_10 = init->unknown_10;
    save->unknown_14 = init->unknown_14;
    save->unknown_18 = init->unknown_18;
    save->unknown_1c = init->unknown_1c;
    save->unknown_20 = init->unknown_20;
    save->unknown_24 = init->unknown_24;
    save->unknown_28 = init->unknown_28;
    save->unknown_2c = init->unknown_2c;
    save->unknown_30 = init->unknown_30;
    save->unknown_34 = init->unknown_34;
    save->unknown_38 = init->unknown_38;
    save->unknown_3c = init->unknown_3c;
    save->unknown_40 = init->unknown_40;
    save->unknown_44 = init->unknown_44;
    save->unknown_48 = init->unknown_48;
    save->unknown_4c = init->unknown_4c;
    for (i = 11; i--; )
    {
        save->gears[i].unknown_50 = (&init->unknown_50)[i];
        save->gears[i].unknown_7c = (&init->unknown_7c)[i];
        save->gears[i].unknown_a8 = (&init->unknown_a8)[i];
    }
    save->unknown_d4 = init->unknown_d4;
    save->unknown_d8 = init->unknown_d8;
    save->unknown_dc = init->unknown_dc;
    save->unknown_e0 = init->unknown_e0;
    save->unknown_e4 = init->unknown_e4;
    save->unknown_e8 = init->unknown_e8;
    save->unknown_ec = init->unknown_ec;
    save->unknown_f0 = init->unknown_f0;
    save->unknown_f4 = init->unknown_f4;
    save->unknown_f8 = init->unknown_f8;
    save->unknown_fc = init->unknown_fc;
    save->unknown_100 = init->unknown_100;
    save->unknown_104 = init->unknown_104;
    save->unknown_108 = init->unknown_108;
    save->unknown_10c = init->unknown_10c;
    save->unknown_110 = init->unknown_110;
    save->unknown_114 = init->unknown_114;
    save->unknown_11c = init->unknown_11c;
    save->unknown_118 = init->unknown_118;
    for (i = 10; i--; )
    {
        save->wheels[i].unknown_120 = init->unknown_120[i];
        save->wheels[i].unknown_148 = init->unknown_148[i];
        save->wheels[i].unknown_170 = init->unknown_170[i];
        save->wheels[i].unknown_198 = init->unknown_198[i];
        if (b)
        {
            int k;
            for (k = v_tyre.size(); k--;)
                if (init->unknown_1c0[i] == v_tyre[k].id)
                    break;
            if (k < 0)
                k = 0;
            save->wheels[i].unknown_1c0 = k;
        }
        else
            save->wheels[i].unknown_1c0 = init->unknown_1c0[i];
        save->wheels[i].unknown_1e8 = init->unknown_1e8[i];
        save->wheels[i].unknown_210 = init->unknown_210[i];
        save->wheels[i].unknown_238 = init->unknown_238[i];
        save->wheels[i].unknown_260 = init->unknown_260[i];
        save->wheels[i].unknown_288 = init->unknown_288[i];
        save->wheels[i].unknown_2b0 = init->unknown_2b0[i];
        save->wheels[i].unknown_2d8 = init->unknown_2d8[i];
        save->wheels[i].unknown_300 = init->unknown_300[i];
        save->wheels[i].unknown_328 = init->unknown_328[i];
        save->wheels[i].unknown_350 = init->unknown_350[i];
        save->wheels[i].unknown_378 = init->unknown_378[i];
        save->wheels[i].unknown_3a0 = init->unknown_3a0[i];
        save->wheels[i].unknown_3c8 = init->unknown_3c8[i];
        save->wheels[i].unknown_3f0 = init->unknown_3f0[i];
        save->wheels[i].unknown_418 = init->unknown_418[i];
        save->wheels[i].unknown_440 = init->unknown_440[i];
        save->wheels[i].unknown_468 = init->unknown_468[i];
        save->wheels[i].unknown_490 = init->unknown_490[i];
        save->wheels[i].unknown_4b8 = init->unknown_4b8[i];
        save->wheels[i].unknown_4e0 = init->unknown_4e0[i];
        save->wheels[i].unknown_4ea = init->unknown_4ea[i];
        save->wheels[i].unknown_4f4 = init->unknown_4f4[i];
        save->wheels[i].unknown_500 = init->unknown_500[i];
        save->wheels[i].unknown_528 = init->unknown_528[i];
        save->wheels[i].unknown_550 = init->unknown_550[i];
        save->wheels[i].unknown_578 = init->unknown_578[i];
        save->wheels[i].unknown_5a0 = init->unknown_5a0[i];
    }
    save->unknown_5c6 = init->unknown_5c8;
    save->unknown_5ca = init->unknown_5cc;
    save->unknown_5ce = init->unknown_5d0;
    save->unknown_5d2 = init->unknown_5d4;
    save->unknown_5d6 = init->unknown_5d8;
    save->unknown_5da = init->unknown_5dc;
    save->unknown_5de = init->unknown_5e0;
    save->unknown_5e2 = init->unknown_5e4;
    save->unknown_5e3 = init->unknown_5e8;
    save->unknown_5e7 = init->unknown_5ec;
    save->unknown_5eb = init->unknown_5f0;
    save->unknown_5ef = init->unknown_5f4;
    save->unknown_5f0 = init->unknown_5f5;
    save->unknown_5f1 = init->unknown_5f6;
    save->unknown_5f2 = init->unknown_5f8;
    save->unknown_5f6 = init->unknown_5fc;
    save->unknown_5f7 = init->unknown_600;
    save->unknown_5fb = init->unknown_604;
    save->unknown_5ff = init->unknown_608;
    save->unknown_603 = init->unknown_60c;
    save->unknown_607 = init->unknown_610;
    save->unknown_60b = init->unknown_614;
    save->unknown_60f = init->unknown_618;
    save->unknown_613 = init->unknown_61c;
    save->unknown_617 = init->unknown_620;
    save->unknown_618 = init->unknown_624;
    save->unknown_61c = init->unknown_628;
    save->unknown_620 = init->unknown_62c;
    save->unknown_624 = init->unknown_630;
    save->unknown_628 = init->unknown_634;
    save->unknown_62c = init->unknown_638;
    save->unknown_630 = init->unknown_63c;
    save->unknown_634 = init->unknown_640;
    save->unknown_638 = init->unknown_644;
    save->unknown_63c = init->unknown_648;
    save->unknown_640 = init->unknown_64c;
    save->unknown_644 = init->unknown_650;
    save->unknown_648 = init->unknown_654;
    save->unknown_64c = init->unknown_658;
    save->unknown_650 = init->unknown_65c;
    save->unknown_654 = init->unknown_660;
    save->unknown_658 = init->unknown_664;
    save->unknown_65c = init->unknown_668;
    save->unknown_660 = init->unknown_66c;
    save->unknown_664 = init->unknown_670;
    save->unknown_668 = init->unknown_674;
    save->unknown_66c = init->unknown_678;
    save->unknown_670 = init->unknown_67c;
    save->unknown_674 = init->unknown_680;
    save->unknown_678 = init->unknown_684;
    save->unknown_68c = init->unknown_688;
    save->unknown_690 = init->unknown_68c;
    save->unknown_694 = init->unknown_690;
    save->unknown_698 = init->unknown_694;
    save->unknown_69c = init->unknown_698;
    save->unknown_6a0 = init->unknown_69c;
    save->unknown_6a4 = init->unknown_6a0;
    save->unknown_6a8 = init->unknown_6a4;
    save->unknown_6ac = init->unknown_6a8;
    save->unknown_6b0 = init->unknown_6ac;
    save->unknown_6b4 = init->unknown_6b0;
    save->unknown_6b8 = init->unknown_6b4;
    save->unknown_6bc = init->unknown_6b8;
    save->unknown_6c0 = init->unknown_6bc;
    save->unknown_6c4 = init->unknown_6c0;
    save->unknown_6c8 = init->unknown_6c4;
    save->unknown_6cc = init->unknown_6c8;
    save->unknown_6d0 = init->unknown_6cc;
    save->unknown_6d4 = init->unknown_6d0;
    save->unknown_6d8 = init->unknown_6d4;
    save->unknown_6dc = init->unknown_6d8;
    lstrcpy(save->unknown_6e0, init->unknown_6dc);
    lstrcpy(save->unknown_6f0, init->unknown_6ec);
    save->unknown_700 = init->unknown_6fc;
    save->unknown_704 = init->unknown_700;
    save->unknown_708 = init->unknown_704;
    save->unknown_70c = init->unknown_708;
    save->unknown_710 = init->unknown_70c;
    save->unknown_714 = init->unknown_710;
    save->unknown_718 = init->unknown_714;
    save->unknown_71c = init->unknown_718;
    save->unknown_720 = init->unknown_71c;
    save->unknown_724 = init->unknown_720;
    save->unknown_728 = init->unknown_724;
    save->unknown_72c = init->unknown_728;
    save->unknown_730 = init->unknown_72c;
    save->unknown_734 = init->unknown_730;
    save->unknown_738 = init->unknown_734;
    save->unknown_73c = init->unknown_738;
    save->unknown_740 = init->unknown_73c;
    save->unknown_744 = init->unknown_740;
    save->unknown_748 = init->unknown_744;
    save->unknown_74c = init->unknown_748;
    save->unknown_750 = init->unknown_74c;
    save->unknown_754 = init->unknown_750;
    save->unknown_758 = init->unknown_754;
    save->unknown_75c = init->unknown_758;
    save->unknown_760 = init->unknown_75c;
    save->unknown_764 = init->unknown_760;
    save->unknown_768 = init->unknown_764;
    save->unknown_76c = init->unknown_768;
    save->unknown_770 = init->unknown_76c;
    save->unknown_774 = init->unknown_770;
    save->unknown_778 = init->unknown_774;
    save->unknown_77c = init->unknown_778;
    save->unknown_780 = init->unknown_77c;
    save->unknown_784 = init->unknown_780;
    save->unknown_788 = init->unknown_784;
    save->unknown_78c = init->unknown_788;
    save->unknown_790 = init->unknown_78c;
    save->unknown_794 = init->unknown_790;
    save->unknown_798 = init->unknown_794;
    save->unknown_79c = init->unknown_798;
    save->unknown_7a0 = init->unknown_79c;
    save->unknown_7a4 = init->unknown_7a0;
    save->unknown_7a8 = init->unknown_7a4;
    save->unknown_7ac = init->unknown_7a8;
    save->unknown_7b0 = init->unknown_7ac;
    save->unknown_7b4 = init->unknown_7b0;
    save->unknown_7b8 = init->unknown_7b4;
    save->unknown_7bc = init->unknown_7b8;
    save->unknown_7c0 = init->unknown_7bc;
    save->unknown_7c4 = init->unknown_7c0;
    lstrcpy(save->names_a[0], init->unknown_7c4[0]);
    lstrcpy(save->names_a[1], init->unknown_7c4[1]);
    lstrcpy(save->names_a[2], init->unknown_7c4[2]);
    lstrcpy(save->snd_a.name_0, init->unknown_8e4);
    lstrcpy(save->snd_a.name_1, init->unknown_8f4);
    lstrcpy(save->snd_a.names[0], init->unknown_904[0]);
    lstrcpy(save->snd_a.names[1], init->unknown_904[1]);
    lstrcpy(save->snd_a.names[2], init->unknown_904[2]);
    lstrcpy(save->snd_a.names[3], init->unknown_904[3]);
    lstrcpy(save->snd_a.names[4], init->unknown_904[4]);
    lstrcpy(save->snd_a.names[5], init->unknown_904[5]);
    lstrcpy(save->snd_a.names[6], init->unknown_904[6]);
    lstrcpy(save->snd_a.names[7], init->unknown_904[7]);
    lstrcpy(save->snd_a.names[8], init->unknown_904[8]);
    lstrcpy(save->snd_a.names[9], init->unknown_904[9]);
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
    save->snd_a.f_0[0] = init->unknown_c34;
    save->snd_a.f_0[1] = init->unknown_c38;
    save->snd_a.f_1[0] = init->unknown_c3c;
    save->snd_a.f_1[1] = init->unknown_c40;
    save->snd_a.f_1[2] = init->unknown_c44;
    save->snd_a.f_1[3] = init->unknown_c48;
    save->snd_a.f_1[4] = init->unknown_c4c;
    for (i = 4; i--; )
    {
        lstrcpy(save->snd_a.recs[i].name_1, init->unknown_9a4[i]);
        lstrcpy(save->snd_a.recs[i].name_2, init->unknown_9e4[i]);
        save->snd_a.recs[i].f = init->unknown_c50[i];
        save->snd_a.recs[i].flag = init->unknown_c60[i];
    }
    lstrcpy(save->names_a2[0], init->unknown_a24[0]);
    lstrcpy(save->names_a2[1], init->unknown_a24[1]);
    lstrcpy(save->names_a2[2], init->unknown_c64[0]);
    lstrcpy(save->names_a2[3], init->unknown_c64[1]);
    lstrcpy(save->names_a2[4], init->unknown_c64[2]);
    lstrcpy(save->names_a2[5], init->unknown_c94);
    lstrcpy(save->snd_b.name_0, init->unknown_d94);
    lstrcpy(save->snd_b.name_1, init->unknown_da4);
    lstrcpy(save->snd_b.names[0], init->unknown_db4[0]);
    lstrcpy(save->snd_b.names[1], init->unknown_db4[1]);
    lstrcpy(save->snd_b.names[2], init->unknown_db4[2]);
    lstrcpy(save->snd_b.names[3], init->unknown_db4[3]);
    lstrcpy(save->snd_b.names[4], init->unknown_db4[4]);
    lstrcpy(save->snd_b.names[5], init->unknown_db4[5]);
    lstrcpy(save->snd_b.names[6], init->unknown_db4[6]);
    lstrcpy(save->snd_b.names[7], init->unknown_db4[7]);
    lstrcpy(save->snd_b.names[8], init->unknown_db4[8]);
    lstrcpy(save->snd_b.names[9], init->unknown_db4[9]);
    save->unknown_ca3 = init->unknown_ef4;
    save->unknown_ca7 = init->unknown_ef8;
    save->unknown_cab = init->unknown_efc;
    save->unknown_caf = init->unknown_f00;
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
    save->snd_b.f_0[0] = init->unknown_10f4;
    save->snd_b.f_0[1] = init->unknown_10f8;
    save->snd_b.f_1[0] = init->unknown_10fc;
    save->snd_b.f_1[1] = init->unknown_1100;
    save->snd_b.f_1[2] = init->unknown_1104;
    save->snd_b.f_1[3] = init->unknown_1108;
    save->snd_b.f_1[4] = init->unknown_110c;
    for (i = 4; i--; )
    {
        lstrcpy(save->snd_b.recs[i].name_1, init->unknown_e54[i]);
        lstrcpy(save->snd_b.recs[i].name_2, init->unknown_e94[i]);
        save->snd_b.recs[i].f = init->unknown_1110[i];
        save->snd_b.recs[i].flag = init->unknown_1120[i];
    }
    lstrcpy(save->names_b[0], init->unknown_ed4[0]);
    lstrcpy(save->names_b[1], init->unknown_ed4[1]);
    save->unknown_684 = unknown_20b4.z;
    save->unknown_67c = 3.6f / mass * unknown_20b4.x;
    save->unknown_680 = 3.6f / mass * unknown_20b4.y;
    save->unknown_688 = unknown_20c0;
}

// The save's struct into the car's init, the reverse (tyres by their id in v_tyre, 0 for an index out of range)
// FUNCTION: GAME 0x428380
void C_car::ReadSaveStruct(STCars *save, S_CARINIT *init, bool b)
{
    int i;

    init->unknown_0[0] = save->unknown_0[0];
    init->unknown_0[1] = save->unknown_0[1];
    init->unknown_0[2] = save->unknown_0[2];
    init->unknown_c = save->unknown_c;
    init->unknown_10 = save->unknown_10;
    init->unknown_14 = save->unknown_14;
    init->unknown_18 = save->unknown_18;
    init->unknown_1c = save->unknown_1c;
    init->unknown_20 = save->unknown_20;
    init->unknown_24 = save->unknown_24;
    init->unknown_28 = save->unknown_28;
    init->unknown_2c = save->unknown_2c;
    init->unknown_30 = save->unknown_30;
    init->unknown_34 = save->unknown_34;
    init->unknown_38 = save->unknown_38;
    init->unknown_3c = save->unknown_3c;
    init->unknown_40 = save->unknown_40;
    init->unknown_44 = save->unknown_44;
    init->unknown_48 = save->unknown_48;
    init->unknown_4c = save->unknown_4c;
    for (i = 11; i--; )
    {
        (&init->unknown_50)[i] = save->gears[i].unknown_50;
        (&init->unknown_7c)[i] = save->gears[i].unknown_7c;
        (&init->unknown_a8)[i] = save->gears[i].unknown_a8;
    }
    init->unknown_d4 = save->unknown_d4;
    init->unknown_d8 = save->unknown_d8;
    init->unknown_dc = save->unknown_dc;
    init->unknown_e0 = save->unknown_e0;
    init->unknown_e4 = save->unknown_e4;
    init->unknown_e8 = save->unknown_e8;
    init->unknown_ec = save->unknown_ec;
    init->unknown_f0 = save->unknown_f0;
    init->unknown_f4 = save->unknown_f4;
    init->unknown_f8 = save->unknown_f8;
    init->unknown_100 = save->unknown_100;
    init->unknown_fc = save->unknown_fc;
    init->unknown_104 = save->unknown_104;
    init->unknown_108 = save->unknown_108;
    init->unknown_10c = save->unknown_10c;
    init->unknown_110 = save->unknown_110;
    init->unknown_114 = save->unknown_114;
    init->unknown_11c = save->unknown_11c;
    init->unknown_118 = save->unknown_118;
    for (i = 10; i--; )
    {
        init->unknown_120[i] = save->wheels[i].unknown_120;
        init->unknown_148[i] = save->wheels[i].unknown_148;
        init->unknown_170[i] = save->wheels[i].unknown_170;
        init->unknown_198[i] = save->wheels[i].unknown_198;
        if (b)
        {
            if (save->wheels[i].unknown_1c0 < v_tyre.size() && save->wheels[i].unknown_1c0 >= 0)
                init->unknown_1c0[i] = v_tyre[save->wheels[i].unknown_1c0].id;
            else
                init->unknown_1c0[i] = 0;
        }
        else
            init->unknown_1c0[i] = save->wheels[i].unknown_1c0;
        init->unknown_1e8[i] = save->wheels[i].unknown_1e8;
        init->unknown_210[i] = save->wheels[i].unknown_210;
        init->unknown_238[i] = save->wheels[i].unknown_238;
        init->unknown_260[i] = save->wheels[i].unknown_260;
        init->unknown_288[i] = save->wheels[i].unknown_288;
        init->unknown_2b0[i] = save->wheels[i].unknown_2b0;
        init->unknown_2d8[i] = save->wheels[i].unknown_2d8;
        init->unknown_300[i] = save->wheels[i].unknown_300;
        init->unknown_328[i] = save->wheels[i].unknown_328;
        init->unknown_350[i] = save->wheels[i].unknown_350;
        init->unknown_378[i] = save->wheels[i].unknown_378;
        init->unknown_3a0[i] = save->wheels[i].unknown_3a0;
        init->unknown_3c8[i] = save->wheels[i].unknown_3c8;
        init->unknown_3f0[i] = save->wheels[i].unknown_3f0;
        init->unknown_418[i] = save->wheels[i].unknown_418;
        init->unknown_440[i] = save->wheels[i].unknown_440;
        init->unknown_468[i] = save->wheels[i].unknown_468;
        init->unknown_490[i] = save->wheels[i].unknown_490;
        init->unknown_4b8[i] = save->wheels[i].unknown_4b8;
        init->unknown_4e0[i] = save->wheels[i].unknown_4e0;
        init->unknown_4ea[i] = save->wheels[i].unknown_4ea;
        init->unknown_4f4[i] = save->wheels[i].unknown_4f4;
        init->unknown_500[i] = save->wheels[i].unknown_500;
        init->unknown_528[i] = save->wheels[i].unknown_528;
        init->unknown_550[i] = save->wheels[i].unknown_550;
        init->unknown_578[i] = save->wheels[i].unknown_578;
        init->unknown_5a0[i] = save->wheels[i].unknown_5a0;
    }
    init->unknown_5c8 = save->unknown_5c6;
    init->unknown_5cc = save->unknown_5ca;
    init->unknown_5d0 = save->unknown_5ce;
    init->unknown_5d4 = save->unknown_5d2;
    init->unknown_5d8 = save->unknown_5d6;
    init->unknown_5dc = save->unknown_5da;
    init->unknown_5e0 = save->unknown_5de;
    init->unknown_5e4 = save->unknown_5e2;
    init->unknown_5e8 = save->unknown_5e3;
    init->unknown_5ec = save->unknown_5e7;
    init->unknown_5f0 = save->unknown_5eb;
    init->unknown_5f4 = save->unknown_5ef;
    init->unknown_5f5 = save->unknown_5f0;
    init->unknown_5f6 = save->unknown_5f1;
    init->unknown_5f8 = save->unknown_5f2;
    init->unknown_5fc = save->unknown_5f6;
    init->unknown_600 = save->unknown_5f7;
    init->unknown_604 = save->unknown_5fb;
    init->unknown_608 = save->unknown_5ff;
    init->unknown_60c = save->unknown_603;
    init->unknown_610 = save->unknown_607;
    init->unknown_614 = save->unknown_60b;
    init->unknown_618 = save->unknown_60f;
    init->unknown_61c = save->unknown_613;
    init->unknown_620 = save->unknown_617;
    init->unknown_624 = save->unknown_618;
    init->unknown_628 = save->unknown_61c;
    init->unknown_62c = save->unknown_620;
    init->unknown_630 = save->unknown_624;
    init->unknown_634 = save->unknown_628;
    init->unknown_638 = save->unknown_62c;
    init->unknown_63c = save->unknown_630;
    init->unknown_640 = save->unknown_634;
    init->unknown_644 = save->unknown_638;
    init->unknown_648 = save->unknown_63c;
    init->unknown_64c = save->unknown_640;
    init->unknown_650 = save->unknown_644;
    init->unknown_654 = save->unknown_648;
    init->unknown_658 = save->unknown_64c;
    init->unknown_65c = save->unknown_650;
    init->unknown_660 = save->unknown_654;
    init->unknown_664 = save->unknown_658;
    init->unknown_668 = save->unknown_65c;
    init->unknown_66c = save->unknown_660;
    init->unknown_670 = save->unknown_664;
    init->unknown_674 = save->unknown_668;
    init->unknown_678 = save->unknown_66c;
    init->unknown_67c = save->unknown_670;
    init->unknown_680 = save->unknown_674;
    init->unknown_684 = save->unknown_678;
    init->unknown_688 = save->unknown_68c;
    init->unknown_68c = save->unknown_690;
    init->unknown_690 = save->unknown_694;
    init->unknown_694 = save->unknown_698;
    init->unknown_698 = save->unknown_69c;
    init->unknown_69c = save->unknown_6a0;
    init->unknown_6a0 = save->unknown_6a4;
    init->unknown_6a4 = save->unknown_6a8;
    init->unknown_6a8 = save->unknown_6ac;
    init->unknown_6ac = save->unknown_6b0;
    init->unknown_6b0 = save->unknown_6b4;
    init->unknown_6b4 = save->unknown_6b8;
    init->unknown_6b8 = save->unknown_6bc;
    init->unknown_6bc = save->unknown_6c0;
    init->unknown_6c0 = save->unknown_6c4;
    init->unknown_6c4 = save->unknown_6c8;
    init->unknown_6c8 = save->unknown_6cc;
    init->unknown_6cc = save->unknown_6d0;
    init->unknown_6d0 = save->unknown_6d4;
    init->unknown_6d4 = save->unknown_6d8;
    init->unknown_6d8 = save->unknown_6dc;
    init->unknown_6fc = save->unknown_700;
    init->unknown_700 = save->unknown_704;
    init->unknown_704 = save->unknown_708;
    init->unknown_708 = save->unknown_70c;
    init->unknown_70c = save->unknown_710;
    init->unknown_710 = save->unknown_714;
    init->unknown_714 = save->unknown_718;
    init->unknown_718 = save->unknown_71c;
    init->unknown_71c = save->unknown_720;
    init->unknown_720 = save->unknown_724;
    init->unknown_724 = save->unknown_728;
    init->unknown_728 = save->unknown_72c;
    init->unknown_72c = save->unknown_730;
    init->unknown_730 = save->unknown_734;
    init->unknown_734 = save->unknown_738;
    init->unknown_738 = save->unknown_73c;
    init->unknown_73c = save->unknown_740;
    init->unknown_740 = save->unknown_744;
    init->unknown_744 = save->unknown_748;
    init->unknown_748 = save->unknown_74c;
    init->unknown_74c = save->unknown_750;
    init->unknown_750 = save->unknown_754;
    init->unknown_754 = save->unknown_758;
    init->unknown_758 = save->unknown_75c;
    init->unknown_75c = save->unknown_760;
    init->unknown_760 = save->unknown_764;
    init->unknown_764 = save->unknown_768;
    init->unknown_768 = save->unknown_76c;
    init->unknown_76c = save->unknown_770;
    init->unknown_770 = save->unknown_774;
    init->unknown_774 = save->unknown_778;
    init->unknown_778 = save->unknown_77c;
    init->unknown_77c = save->unknown_780;
    init->unknown_780 = save->unknown_784;
    init->unknown_784 = save->unknown_788;
    init->unknown_788 = save->unknown_78c;
    init->unknown_78c = save->unknown_790;
    init->unknown_790 = save->unknown_794;
    init->unknown_794 = save->unknown_798;
    init->unknown_798 = save->unknown_79c;
    init->unknown_79c = save->unknown_7a0;
    init->unknown_7a0 = save->unknown_7a4;
    init->unknown_7a4 = save->unknown_7a8;
    lstrcpy(init->unknown_6dc, save->unknown_6e0);
    lstrcpy(init->unknown_6ec, save->unknown_6f0);
    init->unknown_7a8 = save->unknown_7ac;
    init->unknown_7ac = save->unknown_7b0;
    init->unknown_7b0 = save->unknown_7b4;
    init->unknown_7b4 = save->unknown_7b8;
    init->unknown_7b8 = save->unknown_7bc;
    init->unknown_7bc = save->unknown_7c0;
    init->unknown_7c0 = save->unknown_7c4;
    lstrcpy(init->unknown_7c4[0], save->names_a[0]);
    lstrcpy(init->unknown_7c4[1], save->names_a[1]);
    lstrcpy(init->unknown_7c4[2], save->names_a[2]);
    lstrcpy(init->unknown_8e4, save->snd_a.name_0);
    lstrcpy(init->unknown_8f4, save->snd_a.name_1);
    lstrcpy(init->unknown_904[0], save->snd_a.names[0]);
    lstrcpy(init->unknown_904[1], save->snd_a.names[1]);
    lstrcpy(init->unknown_904[2], save->snd_a.names[2]);
    lstrcpy(init->unknown_904[3], save->snd_a.names[3]);
    lstrcpy(init->unknown_904[4], save->snd_a.names[4]);
    lstrcpy(init->unknown_904[5], save->snd_a.names[5]);
    lstrcpy(init->unknown_904[6], save->snd_a.names[6]);
    lstrcpy(init->unknown_904[7], save->snd_a.names[7]);
    lstrcpy(init->unknown_904[8], save->snd_a.names[8]);
    lstrcpy(init->unknown_904[9], save->snd_a.names[9]);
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
    init->unknown_c34 = save->snd_a.f_0[0];
    init->unknown_c38 = save->snd_a.f_0[1];
    init->unknown_c3c = save->snd_a.f_1[0];
    init->unknown_c40 = save->snd_a.f_1[1];
    init->unknown_c44 = save->snd_a.f_1[2];
    init->unknown_c48 = save->snd_a.f_1[3];
    init->unknown_c4c = save->snd_a.f_1[4];
    for (i = 4; i--; )
    {
        lstrcpy(init->unknown_9a4[i], save->snd_a.recs[i].name_1);
        lstrcpy(init->unknown_9e4[i], save->snd_a.recs[i].name_2);
        init->unknown_c50[i] = save->snd_a.recs[i].f;
        init->unknown_c60[i] = save->snd_a.recs[i].flag;
    }
    lstrcpy(init->unknown_a24[0], save->names_a2[0]);
    lstrcpy(init->unknown_a24[1], save->names_a2[1]);
    lstrcpy(init->unknown_c64[0], save->names_a2[2]);
    lstrcpy(init->unknown_c64[1], save->names_a2[3]);
    lstrcpy(init->unknown_c64[2], save->names_a2[4]);
    lstrcpy(init->unknown_c94, save->names_a2[5]);
    lstrcpy(init->unknown_d94, save->snd_b.name_0);
    lstrcpy(init->unknown_da4, save->snd_b.name_1);
    lstrcpy(init->unknown_db4[0], save->snd_b.names[0]);
    lstrcpy(init->unknown_db4[1], save->snd_b.names[1]);
    lstrcpy(init->unknown_db4[2], save->snd_b.names[2]);
    lstrcpy(init->unknown_db4[3], save->snd_b.names[3]);
    lstrcpy(init->unknown_db4[4], save->snd_b.names[4]);
    lstrcpy(init->unknown_db4[5], save->snd_b.names[5]);
    lstrcpy(init->unknown_db4[6], save->snd_b.names[6]);
    lstrcpy(init->unknown_db4[7], save->snd_b.names[7]);
    lstrcpy(init->unknown_db4[8], save->snd_b.names[8]);
    lstrcpy(init->unknown_db4[9], save->snd_b.names[9]);
    init->unknown_ef4 = save->unknown_ca3;
    init->unknown_ef8 = save->unknown_ca7;
    init->unknown_efc = save->unknown_cab;
    init->unknown_f00 = save->unknown_caf;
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
    init->unknown_10f4 = save->snd_b.f_0[0];
    init->unknown_10f8 = save->snd_b.f_0[1];
    init->unknown_10fc = save->snd_b.f_1[0];
    init->unknown_1100 = save->snd_b.f_1[1];
    init->unknown_1104 = save->snd_b.f_1[2];
    init->unknown_1108 = save->snd_b.f_1[3];
    init->unknown_110c = save->snd_b.f_1[4];
    for (i = 4; i--; )
    {
        lstrcpy(init->unknown_e54[i], save->snd_b.recs[i].name_1);
        lstrcpy(init->unknown_e94[i], save->snd_b.recs[i].name_2);
        init->unknown_1110[i] = save->snd_b.recs[i].f;
        init->unknown_1120[i] = save->snd_b.recs[i].flag;
    }
    lstrcpy(init->unknown_ed4[0], save->names_b[0]);
    lstrcpy(init->unknown_ed4[1], save->names_b[1]);
    unknown_20b4.z = save->unknown_684;
    unknown_20b4.x = save->unknown_67c * mass * (1.0f / 3.6f);
    unknown_20b4.y = save->unknown_680 * mass * (1.0f / 3.6f);
    unknown_20c0 = save->unknown_688;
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
        return unknown_1ec / unknown_1f0;
    case 1:
        return unknown_1b4 / unknown_1b8;
    case 2:
        return unknown_20c4 / unknown_20b4.z;
    case 3:
        for (int i = deform_zones.size(); i--;)
        {
            if (deform_zones[i].type == DEFZONE_BODY)
                return deform_zones[i].unknown_20 / deform_zones[i].unknown_18;
        }
        break;
    }
    return 1.0f;
}

// One of the two points of the model in the world, which this keeps (PS2 name and parameter)
// FUNCTION: GAME 0x429510
const S_vector &C_car::GetAIPos(bool b)
{
    if (b)
    {
        unknown_2028 = unknown_2010 * model_matrix;
        return unknown_2028;
    }
    unknown_2034 = unknown_201c * model_matrix;
    return unknown_2034;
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
                act_mission->game->using_object.DelObject(&v_seats[i].using_object);
                if (i == 1)
                    act_mission->game->using_object.DelObject(&v_seats[1].using_object_2);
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
                    act_mission->game->using_object.AddObject(&v_seats[i].using_object);
                    if (i == 1 && !(seats[0].mass > 0.0f) && !(seats[1].mass > 0.0f))
                        act_mission->game->using_object.AddObject(&v_seats[1].using_object_2);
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
        if (unknown_1b4 <= 0.0f)
            return false;
        if (unknown_1ec <= 0.0f)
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
    if ((flags & CARUSABLE_WHEELS) && speed < 1.0f)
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

// The four corners of the car's box in its model's space, margin out, all at the height of unknown_2010's (PS2 name;
// the parameter's name is ours)
// FUNCTION: GAME 0x4299c0
void C_car::GetNavigationPoints(float margin, S_vector &p1, S_vector &p2, S_vector &p3, S_vector &p4)
{
    p1.x = -(margin + pivot_pos_2.x);
    p1.y = unknown_2010.y;
    p1.z = vehicle_size_2.z - pivot_pos_2.z + margin;
    p2.x = vehicle_size_2.x - pivot_pos_2.x + margin;
    p2.y = unknown_2010.y;
    p2.z = vehicle_size_2.z - pivot_pos_2.z + margin;
    p3.x = -(margin + pivot_pos_2.x);
    p3.y = unknown_2010.y;
    p3.z = -(margin + pivot_pos_2.z);
    p4.x = vehicle_size_2.x - pivot_pos_2.x + margin;
    p4.y = unknown_2010.y;
    p4.z = -(margin + pivot_pos_2.z);
}

// The actor's state changed (PS2 name): out of the game, the seats' using objects, the shadow and the sounds taken
// away; asleep, the vehicle woken by a callback; awake, the sounds back
// FUNCTION: GAME 0x429a80
void C_car::ChangeState()
{
    int i;
    if (act_state == ACTSTATE_NONE)
    {
        sounds_on = false;
        EnableSounds(false);
        DeactivateCar(0);
        for (i = v_seats.size(); i--;)
        {
            if (v_seats[i].occupied)
            {
                act_mission->game->using_object.DelObject(&v_seats[i].using_object);
                if (i == 1)
                    act_mission->game->using_object.DelObject(&v_seats[1].using_object_2);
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

// g_collision's, which g_c_sph.cpp's TestCurveCurve calls
// When two spheres of radius r0 and r1, at p0 and p1 and moving by d0 and d1, first touch: 0 where they already do, -1
// where they never come closer, the discriminant (below 0) where they miss, else the earlier root of the quadratic
// (PS2 name; the parameters' names are ours), which g_c_sph.cpp's TestCurveCurve calls
// FUNCTION: GAME 0x429c60
float g_collision::TestSphereSphere(const S_vector &p0, const S_vector &d0, float r0, const S_vector &p1,
    const S_vector &d1, float r1)
{
    S_vector dp = p1 - p0;
    S_vector dv = d1 - d0;
    float R = r0 + r1;
    if (dp.Square() <= R * R)
        return 0.0f;
    float a = dv.Square();
    if (a <= 0.0f)
        return -1.0f;
    float b = 2.0f * dv.Dot(dp);
    float c = dp.Square() - R * R;
    float disc = b * b - 4.0f * a * c;
    if (disc < 0.0f)
        return disc;
    float s = (float)sqrt(disc);
    float inv = 1.0f / (2.0f * a);
    float t1 = (-b + s) * inv;
    float t2 = (-b - s) * inv;
    if (t1 < t2)
        return t1;
    return t2;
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
// FUNCTION: GAME 0x429e70
void C_car::PrepareCarToShow(I3D_model *model)
{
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
        if (!isalpha(wheels[w]->GetName()[strlen(name) + 3]))
            return;
        I3D_frame *parent = wheels[w]->m_pParent;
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

    int n = wheels.size();
    int half = n / 2;
    std::vector<I3D_frame *> sorted;
    bool left = true;
    int idx = n;
    for (int c = n; c; c--)
    {
        double best = -1000.0f;
        for (uint j = wheels.size(); j;)
        {
            j--;
            I3D_frame *p = wheels[j]->GetParent();
            if (best < p->GetPos().z)
            {
                if (left ? p->GetPos().x < 0.0f : p->GetPos().x > 0.0f)
                {
                    best = p->GetPos().z;
                    idx = j;
                }
            }
        }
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

    S_vector shift = model->GetMatrix()(1) * 0.13f;
    S_vector pos = shift + model->GetWorldPos();
    model->SetWorldPos(pos);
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
    i = frames.size();
    while (i)
    {
        i--;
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
    i = side.size();
    while (i)
    {
        S_AXLE &a = side[--i];
        if (a.left)
        {
            if (left_count[a.index] == 1)
                a.single = true;
        }
        else if (right_count[a.index] == 1)
            a.single = true;
    }

    i = side.size();
    while (i)
        side[--i].frame->SetOn(true);
    i = middle.size();
    while (i)
        middle[--i].frame->SetOn(true);

    i = side.size();
    while (i)
    {
        i--;
        int k = side[i].left ? side[i].index * 2 : side[i].index * 2 + 1;
        S_vector d = side[i].pos + sorted[k]->GetPos() * sorted[k]->GetParent()->GetLocalMatrix() -
            side[i].frame->GetPos();
        side[i].frame->SetScale(S_vector(1.0f, 1.0f, d.Magnitude()));
        d.Normalize();
        side[i].frame->SetDir(d, 0.0f);
        if (side[i].single)
        {
            if (side[i].left)
            {
                S_vector c = d.Cross(S_vector(0.0f, 0.0f, 1.0f));
                I3D_frame *wf = sorted[k]->GetParent();
                wf->SetDir1(wf->GetDir(), c);
            }
            else
            {
                S_vector c = d.Cross(S_vector(0.0f, 0.0f, -1.0f));
                I3D_frame *wf = sorted[k]->GetParent();
                wf->SetDir1(wf->GetDir(), c);
            }
        }
    }

    i = middle.size();
    while (i)
    {
        i--;
        int k = middle[i].index * 2;
        S_vector off = middle[i].pos;
        off.x = -off.x;
        S_vector p1 = off + sorted[k + 1]->GetPos() * sorted[k + 1]->GetParent()->GetLocalMatrix();
        S_vector dv = middle[i].pos + sorted[k]->GetPos() * sorted[k]->GetParent()->GetLocalMatrix() - p1;
        middle[i].frame->SetPos(p1);
        S_vector d = sorted[k]->GetParent()->GetPos() - sorted[k + 1]->GetParent()->GetPos();
        middle[i].frame->SetScale(S_vector(1.0f, 1.0f, dv.Magnitude()));
        d.Normalize();
        middle[i].frame->SetDir(d, 0.0f);
        if (middle[i].single)
        {
            S_vector c1 = d.Cross(S_vector(0.0f, 0.0f, 1.0f));
            I3D_frame *wf1 = sorted[k]->GetParent();
            wf1->SetDir1(wf1->GetDir(), c1);
            S_vector c2 = d.Cross(S_vector(0.0f, 0.0f, 1.0f));
            I3D_frame *wf2 = sorted[k + 1]->GetParent();
            wf2->SetDir1(wf2->GetDir(), c2);
        }
    }

    i = side.size();
    while (i)
        side[--i].frame->Update();
    i = middle.size();
    while (i)
        middle[--i].frame->Update();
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

// Whether the player sits in the first seat (PS2 name)
// FUNCTION: GAME 0x42bb30
void C_car::RefreshActivePlayer()
{
    if (!v_seats.empty() && v_seats[0].owner == act_mission->GetGame()->player)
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
    s->unknown_2218 = unknown_2218;
    s->enter_protected = enter_protected;
    s->police_watched = police_watched;
    s->break_motor = break_motor;
    s->unknown_2110 = unknown_2110;
    s->unknown_2114 = unknown_2114;
    s->unknown_2118 = unknown_2118;
    s->unknown_212c = unknown_212c;
    s->unknown_2130 = unknown_2130;
    s->driver_killed = driver_killed;
    s->tank_hits_left = tank_hits_left;
    s->tank_hit_count = tank_hit_count;
    s->illegal_path = illegal_path;
    s->traffic_car = traffic_car;
    s->actual_level = actual_level;
    s->seat_objects = seat_objects;
    s->locks = locks;
    s->destroy_motor = destroy_motor;
    s->unknown_220b = unknown_220b;
    s->temporary = temporary;
    s->death_fade_time = death_fade_time;
    s->unknown_2214 = unknown_2214;
    s->unknown_2215 = unknown_2215;
    s->unknown_20b3 = unknown_20b3;
    s->unknown_20d8 = unknown_20d8;
    s->unknown_20dc = unknown_20dc;
    s->unknown_20e4 = unknown_20e4;
    s->explosion_time = explosion_time;
    s->explosion_delay = explosion_delay;
    s->explosion_pending = explosion_pending;
    s->show_damage = show_damage;
    s->mafia_car = mafia_car;
    s->must_steal = must_steal;
    s->axis = axis;
    s->unbreakable = unbreakable;
    s->unknown_2100 = unknown_2100;
    s->police_car = police_car;
    s->unknown_2105 = unknown_2105;
    s->unknown_2106 = unknown_2106;
    s->door_lock_time = door_lock_time;
    s->door_locked = door_locked;
    s->unknown_217c = unknown_217c;
    s->invisible = invisible;
    memcpy(s->unknown_20b4, &unknown_20b4, sizeof(s->unknown_20b4));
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
    unknown_2218 = s->unknown_2218;
    enter_protected = s->enter_protected;
    SetEnterProtect(enter_protected);
    police_watched = s->police_watched;
    break_motor = s->break_motor;
    unknown_2110 = s->unknown_2110;
    unknown_2114 = s->unknown_2114;
    unknown_2118 = s->unknown_2118;
    unknown_212c = s->unknown_212c;
    unknown_2130 = s->unknown_2130;
    driver_killed = s->driver_killed;
    tank_hits_left = s->tank_hits_left;
    tank_hit_count = s->tank_hit_count;
    illegal_path = s->illegal_path;
    traffic_car = s->traffic_car;
    SetActualLevel(s->actual_level);
    seat_objects = s->seat_objects;
    locks = s->locks;
    destroy_motor = s->destroy_motor;
    unknown_220b = s->unknown_220b;
    temporary = s->temporary;
    death_fade_time = s->death_fade_time;
    unknown_2214 = s->unknown_2214;
    unknown_2215 = s->unknown_2215;
    unknown_20b3 = s->unknown_20b3;
    unknown_20d8 = s->unknown_20d8;
    unknown_20dc = s->unknown_20dc;
    unknown_20e4 = s->unknown_20e4;
    explosion_time = s->explosion_time;
    explosion_delay = s->explosion_delay;
    explosion_pending = s->explosion_pending;
    show_damage = s->show_damage;
    mafia_car = s->mafia_car;
    must_steal = s->must_steal;
    axis = s->axis;
    unbreakable = s->unbreakable;
    unknown_2100 = s->unknown_2100;
    police_car = s->police_car;
    unknown_2105 = s->unknown_2105;
    unknown_2106 = s->unknown_2106;
    door_lock_time = s->door_lock_time;
    door_locked = s->door_locked;
    unknown_217c = s->unknown_217c;
    invisible = s->invisible;
    memcpy(&unknown_20b4, s->unknown_20b4, sizeof(s->unknown_20b4));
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
        if (time - records->last_key_time < CAR_REC_MIN_TIME)
            return -1;
        rec = (S_car_record *)AddRecord(records, CAR_REC_TYPE_PLAIN);
        rec->type = CAR_REC_TYPE_PLAIN;
    }
    else
    {
        rec = (S_car_record *)AddRecord(records, CAR_REC_TYPE_PART);
        rec->type = CAR_REC_TYPE_PART;
        const char *src = dropped->records->name;
        char *dst = rec->name;
        char c;
        do
        {
            c = *src++;
            *dst++ = c;
        }
        while (c);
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
        if ((flags & WHEELF_UNKNOWN_10) && (flags & WHEELF_COLLISION))
            broken |= 1 << i;
    }
    uchar steering = (uchar)(int)(steer / unknown_608 * 127.0f);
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
    S_car_record *rec = (S_car_record *)records->cur;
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
        int zone = unknown_4ccf20(0x18, index, id, true);
        if (zone >= 0)
        {
            drop->Init(deform_zones[zone].frame);
            deform_zones[zone].flags |= 1;
            deform_zones[zone].frame->SetOn(false);
            deform_zones[zone].frame->Update();
        }
    }
    act_mission->game->AddTemporaryActor(drop);
    cutscene.AttachActor(drop, rec->name);
    cutscene.SetActorRecord(drop, false);
}

// Places the frame between the current record and the next by the cutscene's time (a linear step, the rotation
// slerped), and gives the car's own position and the speed the step made; the record's state is kept
// FUNCTION: GAME 0x42c3e0
void C_car::PlayStep(int time)
{
    S_car_record *rec = (S_car_record *)records->cur;
    S_car_record *next = (S_car_record *)records->next;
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
    if (!records || !records->first_block)
        return true;
    S_car_record *rec = (S_car_record *)(records->first_block + 8);
    S_car_record *prev = rec;
    while (rec && rec->time <= records->last_key_time)
    {
        if (rec->time <= time)
            prev = rec;
        if (rec->time >= records->last_key_time)
            break;
        rec = (S_car_record *)((uchar *)rec + records->record_sizes[rec->type]);
    }
    S_car_record *next = prev->time < records->last_key_time ?
        (S_car_record *)((uchar *)prev + records->record_sizes[prev->type]) : prev;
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
    if (!records->first_block)
        return S_vector(0.0f, 0.0f, 0.0f);
    S_car_record *rec = (S_car_record *)(records->first_block + 8);
    S_car_record *prev = rec;
    while (rec && rec->time <= records->last_key_time)
    {
        if (rec->time <= time)
            prev = rec;
        if (rec->time >= records->last_key_time)
            break;
        rec = (S_car_record *)((uchar *)rec + records->record_sizes[rec->type]);
    }
    S_car_record *next = prev->time < records->last_key_time ?
        (S_car_record *)((uchar *)prev + records->record_sizes[prev->type]) : prev;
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

// OdjebajTuStrechu's callback (PS2 name)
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
// $E64

// SYNTHETIC: GAME 0x42e230
// $E63
