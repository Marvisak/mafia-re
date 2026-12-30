// The cars with dynamic collisions (PS2 C_car_ex.cpp; the PC's file is the one at 0x42e240-0x4307cc,
// docs/game-files.md): the trucks one can stand on. PS2's functions in PS2's order: the constructor, GameInit and its
// walk of the model's frames for the flaps, the exhaust parts and the collisions, GameDone, the people on the back
// and Update; the vectors' out-of-line templates last (annotated by name in C_car_ex.h).

#define GAME_S_VECTOR_LENGTH_XZY
#include "vehicles/C_car_ex.h"

#include "actors/C_human.h"
#include "collision/g_colls.h"
#include "mission/Mission.h"

#include <math.h>
#include "vc6_inlining.h"

// FUNCTION: GAME 0x42e240
C_car_ex::C_car_ex()
{
    subtype = ACTORSUB_CAR_EX;
}

// FUNCTION: GAME 0x42e300
C_car_ex::~C_car_ex()
{
}

// FUNCTION: GAME 0x42e3a0
bool C_car_ex::Init(I3D_frame *frm)
{
    return C_car::Init(frm) ? true : false;
}

// The frames of the model, walked for the parts GameInit makes
void cbEnumProp(I3D_frame *frm, C_car_ex *car);

// FUNCTION: GAME 0x42e3c0
void C_car_ex::GameInit()
{
    C_car::GameInit();
    claps.clear();
    exh_tops.clear();
    has_truck_pos = false;
    dyn_colls = NULL;
    dcs.clear();
    persons.clear();
    if (frame)
        cbEnumProp(frame, this);
}

// The frames of the model, walked for the parts GameInit makes (PS2 C_car_ex::S_hlp::cbEnumProp): the frames' properties
// name them: ~E an exhaust top, ~C a flap (an axis letter or R and an axis, then its angle), ~DCS where a human stands
// on the truck, ~DCC a dummy's collision box
// FUNCTION: GAME 0x42e4b0
void cbEnumProp(I3D_frame *frm, C_car_ex *car)
{
    const char *prop = frm->GetProperty();
    if (prop && strlen(prop))
    {
        char *str = new char[strlen(prop) + 1];     // a copy nothing reads; PS2 makes it too
        strcpy(str, prop);
        // STRING: GAME 0x632414
        if (strstr(prop, "~E"))
        {
            S_exh_top exh;
            exh.frm = frm;
            exh.phase = rnd() * 6.283185f;
            exh.rot = frm->GetRot();
            car->GetExhTops().push_back(exh);
        }
        // STRING: GAME 0x632410
        char *p = strstr(prop, "~C");
        if (p)
        {
            S_clap clap;
            p += 2;
            switch (*p)
            {
            case 'X':
            case 'x':
                clap.rotate = false;
                clap.axis = S_vector(1.0f, rnd() * .4f, rnd() * .4f);
                break;
            case 'Y':
            case 'y':
                clap.rotate = false;
                clap.axis = S_vector(rnd() * .4f, 1.0f, rnd() * .4f);
                break;
            case 'Z':
            case 'z':
                clap.rotate = false;
                clap.axis = S_vector(rnd() * .4f, rnd() * .4f, 1.0f);
                break;
            case 'R':
            case 'r':
                p++;
                clap.rotate = true;
                switch (*p)
                {
                case 'X':
                case 'x':
                    clap.axis = S_vector(1.0f, 0.0f, 0.0f);
                    break;
                case 'Y':
                case 'y':
                    clap.axis = S_vector(0.0f, 1.0f, 0.0f);
                    break;
                case 'Z':
                case 'z':
                    clap.axis = S_vector(0.0f, 0.0f, 1.0f);
                    break;
                }
                break;
            default:
                clap.rotate = false;
                clap.axis = S_vector(1.0f, 1.0f, 1.0f);
                break;
            }
            clap.phase = rnd() * 6.283185f;
            p++;
            clap.frm = frm;
            char *end = strchr(p, '~');
            if (end)
                *end = 0;
            switch (clap.rotate)
            {
            case false:
                clap.amplitude = (float)atof(p) * .001f;
                break;
            case true:
                clap.amplitude = (float)atof(p) * .01745f;
                break;
            }
            clap.pos = frm->GetPos();
            clap.rot = frm->GetRot();
            car->GetClaps().push_back(clap);
        }
        // STRING: GAME 0x632408
        if (strstr(prop, "~DCS"))
        {
            car->SetHasTruckPos(true);
            car->SetTruckPos(frm->GetPos());
            car->SetTruckDir(frm->GetDir());
        }
        // STRING: GAME 0x632400
        if (strstr(prop, "~DCC") && frm->GetType() == FRAME_DUMMY)
        {
            if (!car->GetDynColls())
            {
                car->SetDynColls(new std::vector<tDynamicCollObject *>);
                memset(car->dyn_colls, 0, sizeof(car->dyn_colls));  // the original's slip: the pointer's size
            }
            S_dyn_coll dc;
            dc.frm = frm;
            dc.coll = new tDynamicCollObject;
            memset(dc.coll, 0, sizeof(dc.coll));    // the same slip
            dc.coll->type = DYNCOLL_OBB;
            dc.coll->frame = frm;
            dc.coll->owner = car;
            I3D_bbox bb = ((I3D_dummy *)frm)->bbox;
            S_vector scale = frm->GetScale();
            dc.coll->bbox.min = S_vector(bb.min.x * scale.x, scale.y * bb.min.y, scale.z * bb.min.z);
            dc.coll->bbox.max = S_vector(bb.max.x * scale.x, bb.max.y * scale.y, bb.max.z * scale.z);
            bb.min *= scale;
            bb.max *= scale;
            const float &r = bb.min.Magnitude2XZY() > bb.max.Magnitude2XZY() ?
                bb.min.MagnitudeXZY() : bb.max.MagnitudeXZY();
            ((I3D_bsphere &)dc.coll->bsphere).pos = frm->GetPos();
            ((I3D_bsphere &)dc.coll->bsphere).radius = r;
            dc.coll->flags = 0;
            dc.matrix = new S_matrix;
            S_quat rot = frm->GetRot();
            *dc.matrix = rot.RotationMatrix();
            (*dc.matrix)(3) = frm->GetPos();
            dc.inv_matrix = new S_matrix;
            *dc.inv_matrix = *dc.matrix;
            dc.inv_matrix->Invert();
            dc.coll->matrix = dc.matrix;
            dc.coll->inv_matrix = dc.inv_matrix;
            car->dcs.push_back(dc);
            gifCollision.DynGetIn(dc.coll, car->dyn_colls);
        }
        delete[] str;
    }
    if (frm->NumChildren())     // the loop as written gives the original's code (a for loop doesn't)
    {
        int i = frm->NumChildren();
        do
        {
            cbEnumProp(frm->GetChild(--i), car);
        } while (i);
    }
}

// FUNCTION: GAME 0x42ee30
void C_car_ex::GameDone()
{
    int i;
    for (i = claps.size(); i--;)
    {
        claps[i].frm->SetPos(claps[i].pos);
        claps[i].frm->SetRot(claps[i].rot);
        claps[i].frm->Update();
    }
    claps.clear();
    for (i = exh_tops.size(); i--;)
    {
        exh_tops[i].frm->SetRot(exh_tops[i].rot);
        exh_tops[i].frm->Update();
    }
    exh_tops.clear();
    if (dyn_colls)
    {
        for (i = dcs.size(); i--;)
        {
            gifCollision.DynGetOut(dcs[i].coll, dyn_colls);
            gifCollision.DynErase(dcs[i].coll);
            delete dcs[i].coll;
            delete dcs[i].matrix;
            delete dcs[i].inv_matrix;
        }
        dcs.clear();
        delete dyn_colls;
        dyn_colls = NULL;
    }
    C_car::GameDone();
}

// FUNCTION: GAME 0x42f110
bool C_car_ex::LoadData(C_chunk *chunk)
{
    return C_car::LoadData(chunk) ? true : false;
}

// FUNCTION: GAME 0x42f130
bool C_car_ex::SaveData(C_chunk *chunk)
{
    return C_car::SaveData(chunk) ? true : false;
}

// The base's: the original's jumps there
// FUNCTION: GAME 0x42f150
void C_car_ex::DuplicateFrom(C_actor *act)
{
    C_car::DuplicateFrom(act);
}

// FUNCTION: GAME 0x42f160
void C_car_ex::DCAddPerson(C_human *human)
{
    if (!human)
        return;
    for (int i = persons.size(); i--;)
    {
        if (persons[i] == human)
            return;
    }
    persons.push_back(human);
}

// FUNCTION: GAME 0x42f320
void C_car_ex::DCDelPerson(C_human *human)
{
    for (int i = persons.size(); i--;)
    {
        if (persons[i] == human)
        {
            persons[i] = persons.back();
            persons.pop_back();
            break;
        }
    }
}

// Keep the X offset separate so VC6 adds it directly to the flap position at 0x42fdc9.
static inline void SlideFlap(S_vector &p, const S_vector &v)
{
    const float dx = v.x;
    p.x += dx;
    p.y += v.y;
    p.z += v.z;
}

// A truck's tick (PS2 name): a truck about to blow up throws its passengers off (as does a tilt of more than 0.785
// rad off the world's up), the damage the car takes is passed to them as a hit, and with high effects the flaps (the
// frames "~C": a slide along the axis or a swing about it) and the hanging exhaust parts (the frames "~E") shake with
// the revolutions, and swing back flat when the engine is off
// FUNCTION: GAME 0x42f390
void C_car_ex::Update(uint time)
{
    VC6_LIMIT_INLINING(6);
    // A truck that is about to blow up throws everyone off its back
    if (persons.size() && !dead && explosion_pending && !record_playing && !temporary &&
        explosion_time + time > (uint)explosion_delay)
    {
        while (persons.size())
        {
            S_vector v = frame->GetWorldDir();
            float nx = -v.x;
            v.x = v.z;
            v.z = nx;
            if (rnd(2) == 0)
                v *= -1.0f;
            persons[0]->_intern_ChangeModel("ohorelec01.i3d", false);
            persons[0]->ThrowFromCarTruck(v, persons[0]->GetProperty(HUMAN_PROPERTY_ENERGY));
        }
    }

    C_car::Update(time);

    // The truck is moving: whoever is on the back is hit
    if (seats_damage > .1f)
    {
        for (int i = persons.size(); i--;)
        {
            S_vector hp = persons[i]->GetPos();
            persons[i]->Hit(HIT_SHOT, dir, hp, dir, seats_damage, NULL, HIT_PART_BODY, NULL);
        }
    }

    // Tilted too much: they fall off
    if (dyn_colls && model_up.AngleTo(S_vector(0.0f, 1.0f, 0.0f)) > .785f)
    {
        while (persons.size())
        {
            float spd = speed;
            S_vector v = velocity;
            if (spd < .1f)
            {
                S_vector dir = frame->GetWorldDir();
                v = dir;
            }
            float nx = -v.x;
            v.x = v.z;
            v.z = nx;
            if (rnd(2) == 0)
                v *= -1.0f;
            float damage = 0.0f;
            if (spd > 3.0f)
                damage = (spd - 3.0f) * 3.6f;
            persons[0]->ThrowFromCarTruck(v, damage);
        }
    }

    if (rendered && act_mission->GetOptions().game_effects >= OPTION_HIGH)
    {
        if (!engine_on)
        {
            for (int j = exh_tops.size(); j--;)
            {
                S_quat r = exh_tops[j].rot;
                S_quat tilt;
                tilt.Make(S_vector(0.0f, 0.0f, 1.0f), -PI / 2);
                r *= tilt;
                exh_tops[j].frm->SetRot(r);
                exh_tops[j].frm->Update();
            }
        }
        else
        {
            float rev = rotations - min_rotations;
            float max_rev = max_rotations - min_rotations;
            if (rev < 0.0f)
                rev = 0.0f;
            if (rev > max_rev)
                rev = max_rev;
            float ratio = rev / max_rev;
            float dt = (float)time;
            float step = (ratio * .02f + .04f) * dt;
            for (int k = claps.size(); k--;)
            {
                claps[k].phase = claps[k].phase + step;
                if (claps[k].phase > 6.283185f)
                    claps[k].phase -= 6.283185f;
                switch (claps[k].rotate)
                {
                case false:
                {
                    S_vector p = claps[k].pos;
                    float s = ((float)sin(claps[k].phase) * claps[k].amplitude) * (1.0f - ratio * .5f);
                    S_vector dl(claps[k].axis.x * s, claps[k].axis.y * s, claps[k].axis.z * s);
                    SlideFlap(p, dl);
                    claps[k].frm->SetPos(p);
                    claps[k].frm->Update();
                    break;
                }
                case true:
                {
                    S_quat base(claps[k].rot);
                    S_quat t;
                    float angle = ((float)sin(claps[k].phase) * claps[k].amplitude) * (1.0f - ratio * .5f);
                    t.Make(claps[k].axis, angle);
                    base *= t;
                    claps[k].frm->SetRot(base);
                    claps[k].frm->Update();
                    break;
                }
                }
            }
            step = dt * .006f;
            for (int m = exh_tops.size(); m--;)
            {
                exh_tops[m].phase += step;
                if (exh_tops[m].phase > 6.283185f)
                    exh_tops[m].phase -= 6.283185f;
                S_quat base = exh_tops[m].rot;
                S_quat t;
                t.Make(S_vector(0.0f, 0.0f, 1.0f), -((1.0f - ratio) * (PI / 2) - (float)fabs(sin(exh_tops[m].phase)) * (1.0f - ratio)));
                base *= t;
                exh_tops[m].frm->SetRot(base);
                exh_tops[m].frm->Update();
            }
        }
    }
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4307a0
// $E42

// SYNTHETIC: GAME 0x4307c0
// $E41
