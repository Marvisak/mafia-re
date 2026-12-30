// The physical things (PS2 C_PhThings.cpp; the PC's file is the one at 0x459e90-0x460a1c, docs/game-files.md): boxes
// and wheels the physics moves, which the public physics, C_box_new, C_crash_obj and C_drop_in_weapon derive from.

#define GAME_S_VECTOR_NORMALIZE_TANGENT
#define GAME_S_VECTOR_NORMALIZE_SAVED_XYZ
#define GAME_S_VECTOR_NORMALIZE_XY_FIRST
#define GAME_S_VECTOR_MAGNITUDE_STEPWISE
#define GAME_S_VECTOR_CROSS_SAVED_Y
// Include the math header first so VC6 compiles the vector helpers after their first callers.
// CollisionCount then reuses the same temporary vectors as the original.
#include "I3D/I3d_math.h"
#include "actors/C_PhThings.h"

#include "collision/dot_zyx.h"
#include "mission/Mission.h"
#include "mission/game.h"
#include "g_material.h"
#include "tools.h"
#include "rw_data.h"
#include "vc6_inlining.h"

// The longest tick AI and Update take, in ms (the names are ours)
#define PHTHING_MAX_TICK 83
// A thing that stayed within .2 for longer than this is at rest, in ms
#define PHTHING_REST_STILL_TIME 4000
// How long an actor the thing touched stays in surr_acts, in ms
#define PHTHING_ACTOR_TIME 1000
// A hit sound still playing isn't restarted within this time, in ms
#define PHTHING_HIT_SOUND_TIME 150

// The defaults of a thing before InitBox or InitWheel: no type, the gravity's 10 and AI's step of .028 s
// FUNCTION: GAME 0x459e90
C_PhThing::C_PhThing()
{
    thing_type = 0;
    width = 0.0f;
    radius = 0.0f;
    gravity = 10.0f;
    max_step = .028f;
    velocity.Zero();
    rot_velocity.Zero();
    contact_normal = S_vector(0.0f, 1.0f, 0.0f);
    has_center_offset = false;
    hit_sound = -1;
    material = -1;
    center_offset.Zero();
    hit_sound_restart = true;
}

// FUNCTION: GAME 0x459f90
C_PhThing::~C_PhThing()
{
}

// Takes the frame's world matrix, its inverse, both without the translation, and the axes
// FUNCTION: GAME 0x459fd0
bool C_PhThing::Init(I3D_frame *frm)
{
    if (!C_actor::Init(frm))
        return false;
    pos = frame->GetWorldPos();
    matrix = frame->GetMatrix();
    inv_matrix = matrix;
    inv_matrix.Invert();
    rot_matrix = matrix;
    rot_matrix(3).Zero();
    inv_rot_matrix = inv_matrix;
    inv_rot_matrix(3).Zero();
    dir_x = matrix(0);
    dir_y = matrix(1);
    dir = matrix(2);
    DebustizeFrame(frm);
    return true;
}

// The thing put into the game at rest: its matrices, its collision (a sphere around the frame's box, put into the
// moving objects' grid), the rest counters cleared, the hit sound's frame, then inactive where it doesn't move
// FUNCTION: GAME 0x45a120
void C_PhThing::GameInit()
{
    C_actor::GameInit();
    matrix = frame->GetMatrix();
    inv_matrix = matrix;
    inv_matrix.Invert();
    rot_matrix = matrix;
    rot_matrix(3).Zero();
    inv_rot_matrix = inv_matrix;
    inv_rot_matrix(3).Zero();
    dir_x = matrix(0);
    dir_y = matrix(1);
    dir = matrix(2);
    pos = frame->GetWorldPos();
    I3D_bbox bbox = frame->GetHRBoundVolume().bbox;
    float sq;
    bool near_zero;
    if (bbox.max.Magnitude2() > bbox.min.Magnitude2())
    {
        sq = bbox.max.Magnitude2();
        near_zero = IsMrgZeroLess(sq);
    }
    else
    {
        sq = bbox.min.Magnitude2();
        near_zero = IsMrgZeroLess(sq);
    }
    float sphere_radius;
    if (near_zero)
        sphere_radius = 0.0f;
    else if (fabs(sq - 1.0f) < MRG_ZERO)
        sphere_radius = 1.0f;
    else
        sphere_radius = (float)sqrt(sq);
    memset(&coll, 0, sizeof(coll));
    coll.type = DYNCOLL_OBB;
    ((I3D_bsphere &)coll.bsphere).pos = pos;
    ((I3D_bsphere &)coll.bsphere).radius = sphere_radius;
    coll.bbox.min = bbox.min;
    coll.bbox.max = bbox.max;
    coll.frame = frame;
    coll.matrix = &matrix;
    coll.inv_matrix = &inv_matrix;
    coll.owner = this;
    coll.flags = DYNCOLLF_PHTHING;
    gifCollision.DynInsert(&coll);
    gifCollision.DynUpdate(&coll);
    if (has_center_offset)
        center = center_offset * matrix;
    else
        center = pos;
    spring_force = 0.0f;
    rot_velocity.Zero();
    rest_time = 0.0f;
    contact_pos.Zero();
    rest_limit = .6f;
    still_time = 0;
    rest_pos = pos;
    sound = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
    if (sound)
    {
        sound->LinkTo(act_mission->GetScene()->GetPrimarySector(), 0);
        sound->SetPos(S_vector(0.0f, 0.0f, 0.0f));
    }
    memset(contact_materials, 0, sizeof(contact_materials));
    hit_index = 0;
    hit_impulse = 0.0f;
    hit_sound_time = 0;
    time_scale = 1.0f;
    wake_resets_rest = true;
    if (velocity.Magnitude2() < .01f)
        SetActState(ACTSTATE_INACTIVE);
}

// A thing at rest runs a step to find the actors it touches: with any it stays awake, else it goes inactive
// FUNCTION: GAME 0x45a560
void C_PhThing::FindActors()
{
    if (velocity.Magnitude2() < .01f)
    {
        if (!net_direct)
        {
            rest_time = 0.0f;
            still_time = 0;
            AI(1);
            Update(1);
        }
        if (surr_acts.size())
        {
            rest_time = rest_limit + 1.0f;
            still_time = PHTHING_REST_STILL_TIME + 1;
            wake_resets_rest = false;
            SetActState(ACTSTATE_ACTIVE);
        }
        else
            SetActState(ACTSTATE_INACTIVE);
    }
}

// Releases the sound, takes the collision out and forgets the actors
// FUNCTION: GAME 0x45a630
void C_PhThing::GameDone()
{
    C_actor::GameDone();
    if (sound)
        sound->Release();
    gifCollision.DynErase(&coll);
    surr_acts.clear();
}

// Steps the physics by the tick (at most 83 ms, time_scale the rest) in steps of at most max_step, unless the
// thing has rested long enough
// FUNCTION: GAME 0x45a690
void C_PhThing::AI(uint time)
{
    if (rest_time > rest_limit)
        return;
    if (still_time > PHTHING_REST_STILL_TIME)
        return;
    time_scale = 1.0f;
    if (time > PHTHING_MAX_TICK)
    {
        time_scale = (float)PHTHING_MAX_TICK / time;
        time = PHTHING_MAX_TICK;
    }
    else if (time < 1)
        return;
    float t = time * .001f;
    if (t > max_step)
    {
        int n = (int)(t / max_step) + 1;
        t /= n;
        for (int i = 0; i < n; i++)
        {
            switch (thing_type)
            {
            case PHTHING_WHEEL:
                MoveWheel(t);
                break;
            default:
                MoveBox(t);
            }
        }
    }
    else
    {
        switch (thing_type)
        {
        case PHTHING_WHEEL:
            MoveWheel(t);
            break;
        default:
            MoveBox(t);
        }
    }
}

// The frame's update after the physics: the rest counters and the actors touched (their times run out, or they have
// moved and the rest starts again), the frame placed in its sector, the collision updated, then the hit sound
// FUNCTION: GAME 0x45a7a0
void C_PhThing::Update(uint time)
{
    if (time > PHTHING_MAX_TICK)
        time = PHTHING_MAX_TICK;
    else if (time < 1)
        return;
    float dt = time * .001f;
    if (!net_direct)
    {
        if (velocity.Magnitude() < .3f && rot_velocity.Magnitude() < .1f)
            rest_time += dt;
        else
            rest_time = 0.0f;
        // The original squares y, then z, then x from the FPU stack (fld st(1)/fmul st(2) twice at 0x45a8fd); the
        // inlined S_vector::Square canonicalises the order, so the differences are named and summed in that order.
        float dx = pos.x - rest_pos.x;
        float dy = pos.y - rest_pos.y;
        float dz = pos.z - rest_pos.z;
        float d2 = dy * dy;
        d2 += dz * dz;
        d2 += dx * dx;
        if (d2 < .04f)
            still_time += time;
        else
        {
            still_time = 0;
            rest_pos = pos;
        }
        if (!(rest_time > rest_limit) && still_time <= PHTHING_REST_STILL_TIME)
        {
            if (surr_acts.size())
            {
                for (int i = surr_acts.size(); i--;)
                {
                    surr_acts[i].time -= time;
                    if (surr_acts[i].time < 0)
                        surr_acts.erase(surr_acts.begin() + i);
                }
            }
        }
        else if (surr_acts.size())
        {
            for (int i = surr_acts.size(); i--;)
            {
                S_vector d = surr_acts[i].pos - surr_acts[i].act->GetWorldPos();
                if (d.Magnitude2() > 1.6e-5f)
                {
                    surr_acts[i].pos = surr_acts[i].act->GetWorldPos();
                    rest_time = 0.0f;
                    still_time = 0;
                    break;
                }
            }
        }
        else
            SetActState(ACTSTATE_INACTIVE);
        if (velocity.y < -85.0f)
            SetActState(ACTSTATE_NONE);
    }
    frame->Update();
    act_mission->GetScene()->SetFrameSector(frame);
    UpdateImportantVariables();
    ((I3D_bsphere &)coll.bsphere).pos = pos;
    gifCollision.DynUpdate(&coll);
    if (sound && hit_sound >= 0)
    {
        hit_sound_time += time;
        bool playing = sound->IsPlaying(false);
        float lo = weight * .4f;
        float hi = weight * 5.6f;
        if (!(playing && hit_sound_time <= PHTHING_HIT_SOUND_TIME) && hit_impulse > lo && contact_materials[hit_index] > 0 &&
            contact_materials[hit_index] < numOfMaterials && (hit_sound_restart || !sound->IsPlaying(false)))
        {
            sound->SetOn(false);
            if (sound_table.ConstructSound(sound,
                (&materialList[contact_materials[hit_index]].grenade_sound)[hit_sound]))
            {
                sound->SetOn(true);
                float volume;
                if (hit_impulse > hi)
                    volume = 1.0f;
                else
                    volume = (hit_impulse - lo) / (hi - lo) * .8f + .19f;
                sound->SetVolume(volume);
                sound->SetPos(hit_point);
            }
            hit_sound_time = 0;
        }
    }
    hit_impulse = 0.0f;
    hit_index = 0;
}

// An active thing's rest starts again where it was woken up before
// FUNCTION: GAME 0x45adc0
void C_PhThing::ChangeState()
{
    if (act_state == ACTSTATE_ACTIVE)
    {
        if (wake_resets_rest)
        {
            rest_time = 0.0f;
            still_time = 0;
        }
        wake_resets_rest = true;
    }
}

// Scale the contact arm inline in MoveWheel. VC6 leaves the X component on
// the x87 stack for the cross product at 0x45b4cf.
static __forceinline S_vector WheelArm(const S_vector &normal, float scale)
{
    S_vector arm;
    arm.x = normal.x * scale;
    arm.y = normal.y * scale;
    arm.z = normal.z * scale;
    return arm;
}

// A step of a wheel's physics: the weight, the tyre's spring and friction on the ground it found last step move
// the velocities, then MoveCount moves the wheel and the ground under it is tested again (a line down, one along the
// ground's normal where that is steep, one along the move), which sets the spring for the next step or, where the
// wheel touches the ground moving into it, calls CollisionCount.
// FUNCTION: GAME 0x45ade0
void C_PhThing::MoveWheel(float time)
{
    VC6_LIMIT_INLINING(1);

    struct S_wheel_planes
    {
        S_plane wheel, ground;
    };
    struct S_contact_line
    {
        S_vector point, direction, rim;
    };

    S_vector torque, force, friction_force;
    torque.Zero();
    force.Zero();
    float speed = velocity.Magnitude();
    if (spring_force > 0.0f)
    {
        // The rolling friction, along the velocity's opposite
        friction_force = -velocity;
        friction_force.Normalize();
        if (speed < 1.0f)
            friction_force *= speed;
        friction_force *= rolling_friction / radius * (weight * gravity);
        force += friction_force;
        torque += friction_force.Cross((pos + WheelArm(contact_normal, -radius)) - pos);
        // The sliding friction of the tyre's contact point
        S_vector v = velocity - rot_velocity.Cross(WheelArm(contact_normal, -radius));
        friction_force = v;
        friction_force.Normalize();
        friction_force *= -friction * weight * gravity;
        float s = (float)sin(v.AngleTo(S_vector(0.0f, 1.0f, 0.0f)));
        if (s < 1.0f)
            friction_force *= s;
        if (v.Magnitude() < 1.0f)
            friction_force *= v.Magnitude();
        force += friction_force;
        torque += friction_force.Cross(WheelArm(contact_normal, -radius));
        // The spring
        S_vector spring = contact_normal * spring_force;
        force += spring;
        torque += spring.Cross(contact_pos - pos);
    }

    // VC6 stores time / weight once at 0x45b681 before multiplying the three components.
    force += gravity_force;
    velocity += force * (time / weight);
    S_vector step = velocity * time;
    S_vector w;
    w = torque;
    w *= inv_rot_matrix;
    w *= inv_inertia;
    w *= rot_matrix;
    w *= time;
    rot_velocity += w;

    S_vector old_pos = pos;
    S_vector old_dir = dir;
    S_vector old_dir_y = dir_y;
    S_vector old_dir_x = dir_x;
    MoveCount(time, step);
    S_matrix wm = frame->GetMatrix();
    S_matrix inv = wm;
    inv.Inverse(S_matrix(wm));

    spring_force = 0.0f;
    contact_dist = contact_reach;
    float len = step.Magnitude();
    len = (float)cos(step.AngleTo(S_vector(0.0f, -1.0f, 0.0f))) * len;
    float reach = radius + radius + contact_reach + len;
    S_vector ray = S_vector(0.0f, -1.0f, 0.0f) * reach;
    S_vector hitpos;
    bool car;
    // The rays start at the pre-step position, including the one cast along the move.
    S_vector from = old_pos;
    gifCollision.DynSetNextCollOwner(&coll, NULL);
    int hit = gifCollision.TestLineV(from, ray, &hitpos, &contact_normal, DYNCOLLF_UPPER, 0);
    gifCollision.DynSetNextCollOwner(NULL, NULL);
    if (hit)
    {
        g_collision_header *col = CollisionFilter((uint *)hit, hitpos, contact_normal, car);
        if (col)
        {
            contact_materials[0] = col->material;
            if (contact_normal.AngleTo(S_vector(0.0f, 1.0f, 0.0f)) > 0.35f)
            {
                S_vector back;
                back = -contact_normal;
                len = step.Magnitude();
                len = (float)cos(step.AngleTo(back)) * len;
                // Round the projected length to float before adding it to the reach (0x45bb56).
                const float &projected = len;
                reach = radius + contact_reach + projected;
                S_vector down2 = back * reach;
                gifCollision.DynSetNextCollOwner(&coll, NULL);
                hit = gifCollision.TestLineV(from, down2, &hitpos, &contact_normal, DYNCOLLF_UPPER, 0);
                gifCollision.DynSetNextCollOwner(NULL, NULL);
                if (hit)
                {
                    if (CollisionFilter((uint *)hit, hitpos, contact_normal, car))
                        contact_dist = (hitpos - old_pos).Magnitude() - (len + radius);
                }
            }
            else
            {
                contact_dist = (hitpos - old_pos).Magnitude() - (len + radius);
            }
        }
    }

    // Both casts keep the rim coordinates in floats. Once the radial direction is known, the
    // intersection point becomes the edge of the tyre, then the point displaced by the spring.
    // The signed half width also goes through a float before the three products at 0x45c1de.
    if (contact_dist < contact_reach)
    {
        S_wheel_planes planes;
        planes.wheel = S_plane(S_vector(1.0f, 0.0f, 0.0f), 0.0f);
        planes.wheel = planes.wheel * wm;
        planes.ground = S_plane(contact_normal, -hitpos.Dot(contact_normal));
        S_contact_line line;
        if (planes.wheel.IntersectionLine(planes.ground, line.point, line.direction))
        {
            S_vector rel = pos - line.point;
            S_vector binormal = line.direction.Cross(rel);
            S_vector radial = binormal.Cross(line.direction);
            line.rim = -radial;
            line.rim.Normalize();
            line.rim *= radius;
            line.rim += pos;
            line.point = dir_x;
            volatile float half_width = dir_x.Dot(contact_normal) > 0.0f ? -(width * 0.5f) : width * 0.5f;
            line.point *= (float)half_width;
            line.point += line.rim;
            contact_pos = line.point;
            S_vector off = contact_normal * -contact_reach;
            line.point += off;
            contact_dist = line.point.DistanceToPlane(planes.ground);
        }
        else
        {
            line.point = dir_x;
            volatile float half_width = dir_x.Dot(contact_normal) > 0.0f ? -(width * 0.5f) : width * 0.5f;
            line.point *= (float)half_width;
            line.point += pos;
            contact_pos = line.point;
            S_vector off = contact_normal * -contact_reach;
            line.point += off;
            contact_dist = line.point.DistanceToPlane(planes.ground);
        }
        if (contact_dist <= 0.0f)
            contact_dist = 0.0f;
        spring_force = (contact_reach - contact_dist) * stiffness;
    }

    if (contact_dist < 0.0001f && velocity.Dot(contact_normal) < 0.0f)
    {
        contact_pos *= inv;
        contact_pos *= matrix;
        dir = old_dir;
        dir_y = old_dir_y;
        dir_x = old_dir_x;
        pos = old_pos;
        frame->SetPos(pos);
        frame->SetDir1(dir, dir_y);
        CollisionCount(velocity, rot_velocity, contact_normal, contact_pos, time, 0, NULL);
        MoveCount(time, velocity * time);
    }
    else
    {
        S_vector travel_contact;
        float l2 = step.Magnitude();
        ray = step;
        ray.Normalize();
        ray *= l2 + radius;
        from = old_pos;
        gifCollision.DynSetNextCollOwner(&coll, NULL);
        hit = gifCollision.TestLineV(from, ray, &hitpos, &contact_normal, DYNCOLLF_UPPER, 0);
        gifCollision.DynSetNextCollOwner(NULL, NULL);
        if (hit)
        {
            g_collision_header *col = CollisionFilter((uint *)hit, hitpos, contact_normal, car);
            if (col)
            {
                contact_materials[0] = col->material;
                S_wheel_planes planes;
                planes.wheel = S_plane(S_vector(1.0f, 0.0f, 0.0f), 0.0f);
                planes.wheel = planes.wheel * wm;
                planes.ground = S_plane(contact_normal, -hitpos.Dot(contact_normal));
                S_contact_line line;
                if (planes.wheel.IntersectionLine(planes.ground, line.point, line.direction))
                {
                    S_vector rel = pos - line.point;
                    S_vector binormal = line.direction.Cross(rel);
                    S_vector radial = binormal.Cross(line.direction);
                    line.rim = -radial;
                    line.rim.NormalizeTangent();
                    line.rim *= radius;
                    line.rim += pos;
                    line.point = dir_x;
                    volatile float half_width = contact_normal.Dot(dir_x) > 0.0f ? -(width * 0.5f) : width * 0.5f;
                    line.point *= (float)half_width;
                    line.point += line.rim;
                    travel_contact = line.point;
                    S_vector off = contact_normal * -contact_reach;
                    line.point += off;
                    contact_dist = line.point.DistanceToPlane(planes.ground);
                }
                else
                {
                    line.point = dir_x;
                    volatile float half_width = dir_x.Dot(contact_normal) > 0.0f ? -(width * 0.5f) : width * 0.5f;
                    line.point *= (float)half_width;
                    line.point += pos;
                    travel_contact = line.point;
                    S_vector off = contact_normal * -contact_reach;
                    line.point += off;
                    contact_dist = line.point.DistanceToPlane(planes.ground);
                }
            }
        }
        // The second frame update calls SetPos and SetDir1 out of line.
        VC6_LIMIT_INLINING(1);
        if (contact_dist < 0.0001f && velocity.Dot(contact_normal) < 0.0f)
        {
            contact_pos *= inv;
            contact_pos *= matrix;
            travel_contact *= inv;
            travel_contact *= matrix;
            dir = old_dir;
            dir_y = old_dir_y;
            dir_x = old_dir_x;
            pos = old_pos;
            frame->SetPos(pos);
            frame->SetDir1(dir, dir_y);
            CollisionCount(velocity, rot_velocity, contact_normal, travel_contact, time, 0, NULL);
            MoveCount(time, velocity * time);
        }
    }

    matrix = frame->GetMatrix();
    inv_matrix = matrix;
    inv_matrix.Invert();
    rot_matrix = matrix;
    rot_matrix(3).Zero();
    inv_rot_matrix = inv_matrix;
    inv_rot_matrix(3).Zero();
    center = pos;
}

// The facing test at 0x45d4cf adds the X and Z products before Y.
// Keep references to the components so VC6 reads the ray first in each product.
static inline float BoxMotionDot(const S_vector &ray, const S_vector &speed)
{
    const float &sx = speed.x;
    const float &rz = ray.z;
    const float &ry = ray.y;
    return ray.x * sx + rz * speed.z + ry * speed.y;
}

// A step of a box's physics: the weight's force into the velocity, the move, then the box's points against the level and
// the actors, where they went in the thing is moved out and each point's impulse is counted
// FUNCTION: GAME 0x45d210
void C_PhThing::MoveBox(float time)
{
    test_all_points = !test_all_points;
    velocity += gravity_force * (time / weight);

    const S_vector &motion = velocity * time;
    S_vector old_pos;
    memcpy(&old_pos, &pos, sizeof(old_pos));
    S_vector old_dir;
    old_dir = dir;
    S_vector old_dir_y = dir_y;
    S_vector old_dir_x = dir_x;
    S_vector origin;
    S_vector old_center = center;
    MoveCount(time, motion);

    S_matrix wm = frame->GetMatrix();
    if (has_center_offset)
        center = center_offset * wm;
    else
        center = pos;

    S_vector push(0.0f, 0.0f, 0.0f);
    C_actor *hit_acts[PHTHING_BOX_POINTS];
    memset(hit_acts, 0, sizeof(hit_acts));
    S_vector world[PHTHING_BOX_POINTS];
    S_vector normals[PHTHING_BOX_POINTS];
    S_vector hit_pos[PHTHING_BOX_POINTS];
    if (velocity.Magnitude2() < 1.0f)
        test_all_points = true;

    contact_mask = 0;
    S_vector v;
    bool found = false;
    int i;
    for (i = PHTHING_BOX_POINTS; i--;)
    {
        world[i] = box_points[i] * wm;
        v = world[i] - old_center;
        if (!(BoxMotionDot(v, velocity) > 0.0f || test_all_points))
            continue;
        S_vector n = v;
        n.Normalize();
        n *= 0.3f;
        v += n;
        origin = old_center;
        gifCollision.DynSetNextCollOwner(&coll, 0);
        int hit = gifCollision.TestLineV(origin, v, &hit_pos[i], &contact_normal, DYNCOLLF_UPPER, 0);
        gifCollision.DynSetNextCollOwner(0, 0);
        if (!hit)
            continue;
        bool car;
        g_collision_header *col = CollisionFilter((uint *)hit, hit_pos[i], contact_normal, car);
        if (!col)
            continue;
        if (col->flags & COLLHF_DYNAMIC)
            hit_acts[i] = col->owner;
        if (car)
            hit_acts[i] = NULL;
        contact_materials[i] = col->material;
        // Save the projected world point as a float at 0x45d715. Dot returns
        // the hit projection in ST(0), so only the first value rounds here.
        float world_dist = PlaneDotZYX(contact_normal, world[i]);
        #pragma inline_depth(0)
        contact_dist = world_dist - hit_pos[i].Dot(contact_normal);
        #pragma inline_depth()
        if (contact_dist <= 0.0f)
        {
            normals[i] = contact_normal;
            found = true;
            contact_mask |= 1 << i;
        }
    }

    if (found)
    {
        if (velocity.Magnitude2() > 0.6f)
            found = false;
        float count = 0.0f;
        for (i = PHTHING_BOX_POINTS; i--;)
        {
            if (!(contact_mask & (1 << i)))
                continue;
            S_vector r = world[i] - center;
            S_vector rel = velocity - rot_velocity.Cross(r);
            if (rel.Dot(normals[i]) < 0.0f)
            {
                if (!found)
                {
                    pos = old_pos;
                    dir_y = old_dir_y;
                    dir = old_dir;
                    dir_x = old_dir_x;
                    found = true;
                }
                CollisionCount(velocity, rot_velocity, normals[i], world[i], time, i, hit_acts[i]);
                count += 1.0f;
            }
            C_actor *a = hit_acts[i];
            if (a)
            {
                int j = surr_acts.size();
                while (j--)
                {
                    if (surr_acts[j].act == a)
                    {
                        surr_acts[j].time = PHTHING_ACTOR_TIME;
                        break;
                    }
                }
                if (j < 0)
                {
                    S_SURR_ACT s;
                    s.act = a;
                    s.pos = a->GetWorldPos();
                    s.time = PHTHING_ACTOR_TIME;
                    surr_acts.push_back(s);
                }
            }
        }
        if (count > 0.5f)
            MoveCount(time, velocity * time);
        wm = frame->GetMatrix();
        for (i = PHTHING_BOX_POINTS; i--;)
        {
            if (!(contact_mask & (1 << i)))
                continue;
            world[i] = box_points[i] * wm;
            contact_dist = world[i].Dot(normals[i]) - normals[i].Dot(hit_pos[i]);
            if (contact_dist <= 0.0f)
            {
                float d = -contact_dist;
                S_vector p = normals[i] * d;
                if (!hit_acts[i] && p.Magnitude2() > push.Magnitude2())
                    push = p;
            }
        }
    }
    pos += push;
    frame->SetPos(pos);
    frame->Update();
    matrix = frame->GetMatrix();
    inv_matrix = matrix;
    inv_matrix.Invert();
    rot_matrix = matrix;
    rot_matrix(3).Zero();
    inv_rot_matrix = inv_matrix;
    inv_rot_matrix(3).Zero();
    if (has_center_offset)
        center = center_offset * matrix;
    else
        center = S_vector(pos);
}

// Turns the thing by its rotation velocity over the time, about its own axes one after the other, and moves it by move:
// its position is turned about the centre too where it has one, and the frame follows
// FUNCTION: GAME 0x45ddb0
void C_PhThing::MoveCount(float input_time, const S_vector &input_move)
{
    const S_vector &move = input_move;
    float time = input_time;
    S_vector w = rot_velocity * time;
    S_matrix m = inv_matrix;
    m(3).Zero();
    w *= m;
    S_quat q;
    q.Make(dir_x, w.x);
    S_quat acc = q;
    q.Make(dir_y, w.y);
    S_quat &rotation = (acc *= q);
    q.Make(dir, w.z);
    rotation *= q;
    S_matrix rm = rotation.RotationMatrix();
    dir *= rm;
    dir_y *= rm;
    const uchar &use_offset = has_center_offset;
    if (use_offset)
    {
        S_matrix m1, m2;
        m1.Identity();
        m2.Identity();
        m1(3, 0) = -center.x;
        m1(3, 1) = -center.y;
        m1(3, 2) = -center.z;
        m2(3) = center;
        rm = m1 * rm;
        rm = rm * m2;
        pos *= rm;
    }
    S_vector t, u;
    t = dir_y.CrossSavedY(dir);
    dir_x = t;
    u = dir.Cross(dir_x);
    dir_y = u;
    dir_x.Normalize();
    dir_y.NormalizeSavedXYZ();
    dir.Normalize();
    pos += move;
    frame->SetPos(pos);
    frame->SetDir1(dir, dir_y);
}

// VC6 considers these calls for inlining before discarding the dead branch.
static inline void SpendInlineBudget(int n)
{
    if (n)
    {
        dtaSeek(0, 0, SEEK_CUR);
        dtaSeek(0, 0, SEEK_CUR);
    }
}

// The response to a contact at point with the normal: where the contact point moves against the normal, the impulse
// along it (into vel the linear and into rot_vel the rotational velocity change it makes) and the friction impulse
// against the sliding part of the contact's velocity, limited by the weight; the strongest impulse (its size, its
// point and index) is remembered for the hit sound
// FUNCTION: GAME 0x45e510
void C_PhThing::CollisionCount(S_vector &vel, S_vector &rot_vel, S_vector &normal, S_vector &point, float time,
    ushort index, C_actor *act)
{
    S_vector a, cr;
    S_vector r(point.x - center.x, point.y - center.y, point.z - center.z);
    // VC6 inlines the subtraction above, then calls the vector constructor seven times.
    VC6_INLINE_BUDGET(19, SpendInlineBudget(0));
    S_vector rel = velocity - rot_velocity.Cross(r);
    S_vector moment = r.Cross(normal);
    a = moment;
    a *= inv_rot_matrix;
    a *= inv_inertia;
    a *= rot_matrix;
    // Both dot products accumulate Y, Z, X (0x45e685 and 0x45e71b).
    float vn = (rel.y * normal.y + rel.z * normal.z) + rel.x * normal.x;
    if (vn < 0.0f)
    {
        float e = (-bounce) * vn;   // the parentheses keep the negation: -bounce * vn gives other code
        cr = a.Cross(r);
        float invweight = 1.0f / weight;
        float d = (cr.y * normal.y + cr.z * normal.z) + cr.x * normal.x;
        d += invweight;
        if (fabs(d) < 1e-6f)
            d = 1e-6f;
        float j = e / d;
        float mag;
        {
            S_vector impulse = normal * j;
            // Keep the untransformed impulse for the hit test before applying friction.
            moment = impulse;
            // VC6 loads the stored reciprocal once at 0x45e778 for all three products.
            double scale = invweight;
            vel += scale * impulse;
            a = r.Cross(moment);
            a *= inv_rot_matrix;
            a *= inv_inertia;
            a *= rot_matrix;
            rot_vel -= a;
            // The hit test at 0x45e8a4 adds X and Y before Z.
            mag = moment.MagnitudeXYZ();
            if (mag > hit_impulse)
            {
                hit_impulse = mag;
                hit_index = index;
                hit_point = point;
            }
        }
        S_vector slide = rel;
        slide.NormalizeXYFirst();
        slide = slide.Cross(normal).Cross(normal);
        slide.NormalizeSavedXYZ();
        float fr = mag * friction * sin(rel.AngleTo(normal));
        float cap = gravity * friction;
        cap *= weight;
        cap *= 3.0f;
        if (fr > cap)
            fr = cap;
        slide *= fr;
        vel += slide * (1.0f / weight);
        a = slide.Cross(r);
        a *= inv_rot_matrix;
        a *= inv_inertia;
        a *= rot_matrix;
        rot_vel += a;
    }
}
// CollisionCount's body ends at its `ret 0x1c` 0x45ecf6; the row's window ran on through the next function's
// folded epilogue at 0x45ecf9 before InitWheel's prologue at 0x45ed30. The marker bounds the row at the body's end
// (donor cycle-791 measured boundary; no code change).
// GLOBAL: GAME 0x45ecf9
// C_PhThing_unknown_45ecf9

// A wheel: a disc's inertia, the weight's force, inactive where it doesn't move
// FUNCTION: GAME 0x45ed30
void C_PhThing::InitWheel(S_THING_WHEEL *wheel)
{
    weight = wheel->weight;
    radius = wheel->radius;
    width = wheel->width;
    inv_inertia.z = inv_inertia.y = inv_inertia.x = 1.0f / ((radius * radius) * weight * .5f);
    velocity = wheel->velocity;
    if (velocity.Magnitude2() < 1e-5f)
        SetActState(ACTSTATE_INACTIVE);
    friction = wheel->friction;
    gravity_force = S_vector(0.0f, -1.0f, 0.0f) * weight * gravity;
    rolling_friction = wheel->rolling_friction;
    contact_reach = .03f;
    bounce = 1.05f;
    thing_type = PHTHING_WHEEL;
    stiffness = gravity * weight * 37.03704f;
}

// Each pair of face centres uses half the edge length measured from the lower bound.
static inline float BoxMidpoint(float lo, float hi)
{
    float half = (hi - lo) * .5f;
    return half + lo;
}

// The thing set up as a box from the struct and the frame's bound box: the box's centre, its inertia (one value
// for a roughly cubic box, else from its longest edge), its eight corners and six face centres, the gravity's
// force and the constants of the collision response. A thing without velocity starts inactive.
// FUNCTION: GAME 0x45ee90
void C_PhThing::InitBox(S_THING_BOX *box)
{
    weight = box->weight;
    friction = box->friction;
    velocity = box->velocity;
    if (velocity.Magnitude2() < .00001f)
        SetActState(ACTSTATE_INACTIVE);
    I3D_bbox bb = frame->GetHRBoundVolume().bbox;
    float sx = bb.max.x - bb.min.x;
    float sy = bb.max.y - bb.min.y;
    float sz = bb.max.z - bb.min.z;
    has_center_offset = true;
    center_offset = S_vector(sx * .5f + bb.min.x, sy * .5f + bb.min.y, sz * .5f + bb.min.z);
    float a = sx + .05f;
    float b = sy + .05f;
    float c = sz + .05f;
    if (!(a / b > 2.0f || a / b < .5f || a / c > 2.0f || a / c < .5f || c / b > 2.0f || c / b < .5f))
    {
        float avg = (c + b + a) / 3.0f;
        inv_inertia.z = inv_inertia.y = inv_inertia.x = 1.0f / (avg * avg * weight / 3.0f);
    }
    else if (a > b)
    {
        if (a > c)
        {
            float aa = a * a;
            float k = 1.0f / (aa * weight / 3.0f);
            inv_inertia.z = inv_inertia.y = k;
            inv_inertia.x = k * (aa / (b > c ? b * b : c * c));
        }
        else
            goto longest_c;   // the b <= c arm's block: written out twice it changes the code
    }
    else if (b > c)
    {
        float bb2 = b * b;
        float k = 1.0f / (bb2 * weight / 3.0f);
        inv_inertia.z = inv_inertia.x = k;
        inv_inertia.y = k * (bb2 / (a > c ? a * a : c * c));
    }
    else
    {
    longest_c:
        float cc = c * c;
        float k = 1.0f / (cc * weight / 3.0f);
        inv_inertia.x = inv_inertia.y = k;
        inv_inertia.z = k * (cc / (b > a ? b * b : a * a));
    }
    box_points[0] = bb.min;
    box_points[1] = S_vector(bb.min.x, bb.min.y, bb.max.z);
    box_points[2] = S_vector(bb.max.x, bb.min.y, bb.max.z);
    box_points[3] = S_vector(bb.max.x, bb.min.y, bb.min.z);
    box_points[4] = bb.max;
    box_points[5] = S_vector(bb.min.x, bb.max.y, bb.min.z);
    box_points[6] = S_vector(bb.min.x, bb.max.y, bb.max.z);
    box_points[7] = S_vector(bb.max.x, bb.max.y, bb.min.z);
    box_points[8] = S_vector(BoxMidpoint(bb.min.x, bb.max.x), BoxMidpoint(bb.min.y, bb.max.y), bb.min.z);
    box_points[9] = S_vector(BoxMidpoint(bb.min.x, bb.max.x), BoxMidpoint(bb.min.y, bb.max.y), bb.max.z);
    box_points[10] = S_vector(BoxMidpoint(bb.min.x, bb.max.x), bb.min.y, BoxMidpoint(bb.min.z, bb.max.z));
    box_points[11] = S_vector(BoxMidpoint(bb.min.x, bb.max.x), bb.max.y, BoxMidpoint(bb.min.z, bb.max.z));
    box_points[12] = S_vector(bb.min.x, BoxMidpoint(bb.min.y, bb.max.y), BoxMidpoint(bb.min.z, bb.max.z));
    box_points[13] = S_vector(bb.max.x, BoxMidpoint(bb.min.y, bb.max.y), BoxMidpoint(bb.min.z, bb.max.z));
    gravity_force = S_vector(0.0f, -1.0f, 0.0f) * weight * gravity;
    bounce = 1.01f;
    contact_reach = .04f;
    thing_type = PHTHING_BOX;
    stiffness = gravity * weight * 12.5f;
    unknown_258 = weight * 4.0f;
}

// Another actor ran into the thing at pos with the velocity: wakes it up, pushes it (a tenth over the velocity) and
// remembers the hardest such hit's material and position, for the hit's sound
// FUNCTION: GAME 0x45f520
bool C_PhThing::Collision(C_actor *act, const S_vector &point, const S_vector &vel, const S_vector &v3, float f,
    I3D_frame *frm)
{
    SetActState(ACTSTATE_ACTIVE);
    still_time = 0;
    rest_time = 0.0f;
    S_vector rel = point - center;
    S_vector impuls = vel * 1.1f;
    float inv_weight = 1.0f / weight;
    velocity += impuls * inv_weight;
    S_vector torque = rel.Cross(impuls);
    torque *= inv_rot_matrix;
    const float local_x = torque.x;
    const float local_y = torque.y;
    const float local_z = torque.z;
    torque.x = local_x * inv_inertia.x;
    torque.y = local_y * inv_inertia.y;
    torque.z = local_z * inv_inertia.z;
    torque *= rot_matrix;
    rot_velocity -= torque;
    float speed = vel.Magnitude();
    if (material >= 0 && speed > hit_impulse)
    {
        hit_index = 0;
        hit_impulse = speed;
        contact_materials[0] = material;
        hit_point = point;
    }
    return true;
}

// The relative position of the point, its velocity, the weight and the point's impulse response (the inverse
// inertia applied to the point's position crossed with the direction, in the world's space).
// FUNCTION: GAME 0x45fe90
void C_PhThing::GetRVelMassJ(const S_vector &point, const S_vector &axis, S_vector *rel, S_vector *point_vel,
    float *mass, S_vector *rot_response)
{
    *rel = point - center;
    *point_vel = velocity - rot_velocity.Cross(*rel);
    *mass = weight;
    *rot_response = rel->Cross(axis);
    *rot_response *= inv_rot_matrix;
    *rot_response *= inv_inertia;
    *rot_response *= rot_matrix;
}

// An impulse at a world position: the velocity and the rotation take it, and the thing wakes up.
// FUNCTION: GAME 0x460000
void C_PhThing::ExternalImpuls(const S_vector &impuls, const S_vector &point)
{
    SetActState(ACTSTATE_ACTIVE);
    still_time = 0;
    rest_time = 0.0f;
    S_vector r = point - center;
    velocity += impuls * (1.0f / weight);
    S_vector t = r.Cross(impuls);
    t *= inv_rot_matrix;
    t *= inv_inertia;
    t *= rot_matrix;
    rot_velocity -= t;
}

// FUNCTION: GAME 0x460140
void C_PhThing::InvalidateActor(C_actor *act)
{
    for (int i = surr_acts.size(); i--;)
    {
        if (surr_acts[i].act == act)
        {
            surr_acts[i] = surr_acts.back();
            surr_acts.pop_back();
        }
    }
}

// FUNCTION: GAME 0x4601f0
g_collision_header *C_PhThing::CollisionFilter(uint *obj, S_vector &point, S_vector &normal, bool &car)
{
    g_collision_header *coll = (g_collision_header *)obj;
    if (coll->flags & COLLHF_DYNAMIC && coll->owner)
        car = coll->owner->GetType() == ACTOR_CAR;
    return coll->material == MAT_WATER_DEATH ? NULL : coll;
}

// The matrices, the centre and the directions taken again from the frame's world matrix
// FUNCTION: GAME 0x460220
void C_PhThing::UpdateImportantVariables()
{
    matrix = frame->GetMatrix();
    inv_matrix = matrix;
    inv_matrix.Invert();
    rot_matrix = matrix;
    rot_matrix(3).Zero();
    inv_rot_matrix = inv_matrix;
    inv_rot_matrix(3).Zero();
    if (has_center_offset)
        center = center_offset * matrix;
    else
        center = frame->GetWorldPos();
    pos = frame->GetWorldPos();
    dir_x = matrix(0);
    dir_y = matrix(1);
    dir = matrix(2);
}

// FUNCTION: GAME 0x4603b0
int C_PhThing::SaveGameGetSize()
{
    return C_actor::SaveGameGetSize() + sizeof(S_phthing_savegame);
}

// Saves the actor, then the thing's frame, box or wheel and velocities (S_phthing_savegame)
// FUNCTION: GAME 0x4603c0
bool C_PhThing::SaveGameSave(void **buf)
{
    if (!C_actor::SaveGameSave(buf))
        return false;
    S_phthing_savegame *s = (S_phthing_savegame *)*buf;
    S_matrix uninitialized;   // the original saves a local it never sets
    s->version = PHTHING_SAVEGAME_VERSION;
    s->pos = frame->GetPos();
    s->rot = frame->GetRot();
    s->center_offset = center_offset;
    s->thing_type = thing_type;
    s->unknown_2e = true;
    s->max_step = max_step;
    s->weight = weight;
    s->inv_inertia = inv_inertia;
    s->uninitialized_matrix = uninitialized;
    s->velocity = velocity;
    s->rot_velocity = rot_velocity;
    s->friction = friction;
    s->bounce = bounce;
    s->contact_reach = contact_reach;
    s->stiffness = stiffness;
    s->unknown_258 = unknown_258;
    s->width = width;
    s->radius = radius;
    s->rolling_friction = rolling_friction;
    s->spring_force = spring_force;
    s->contact_pos = contact_pos;
    s->contact_reach_copy = contact_reach;
    s->rest_time = rest_time;
    *buf = (uchar *)*buf + sizeof(S_phthing_savegame);
    return true;
}

// Reads what SaveGameSave wrote back, places the frame and makes the matrices and the collision again
// FUNCTION: GAME 0x4605a0
bool C_PhThing::SaveGameLoad(void **buf)
{
    if (!C_actor::SaveGameLoad(buf))
        return false;
    S_phthing_savegame *s = (S_phthing_savegame *)*buf;
    if (s->version != PHTHING_SAVEGAME_VERSION)
        return false;
    frame->SetPos(s->pos);
    frame->SetRot(s->rot);
    frame->Update();
    pos = frame->GetPos();
    center_offset = s->center_offset;
    thing_type = s->thing_type;
    max_step = s->max_step;
    weight = s->weight;
    inv_inertia = s->inv_inertia;
    velocity = s->velocity;
    rot_velocity = s->rot_velocity;
    friction = s->friction;
    bounce = s->bounce;
    contact_reach = s->contact_reach;
    stiffness = s->stiffness;
    unknown_258 = s->unknown_258;
    width = s->width;
    radius = s->radius;
    rolling_friction = s->rolling_friction;
    spring_force = s->spring_force;
    contact_pos = s->contact_pos;
    contact_dist = s->contact_reach;
    rest_time = s->rest_time;
    *buf = (uchar *)*buf + sizeof(S_phthing_savegame);
    matrix = frame->GetMatrix();
    inv_matrix = matrix;
    inv_matrix.Invert();
    rot_matrix = matrix;
    rot_matrix(3).Zero();
    inv_rot_matrix = inv_matrix;
    inv_rot_matrix(3).Zero();
    dir_x = matrix(0);
    dir_y = matrix(1);
    dir = matrix(2);
    gravity_force = S_vector(0.0f, -1.0f, 0.0f) * weight * gravity;
    if (has_center_offset)
        center = center_offset * matrix;
    else
        center = pos;
    ((I3D_bsphere &)coll.bsphere).pos = pos;
    gifCollision.DynUpdate(&coll);
    return true;
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_PhThing::NetDirect(uint time)
{
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4609f0
// $E27

// SYNTHETIC: GAME 0x460a10
// $E26
