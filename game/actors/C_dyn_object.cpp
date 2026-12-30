// The objects of dynamic parts (PC only, the file's name is ours, after the class; the PC's file is the one at
// 0x413d90-0x41bb4c, docs/game-files.md): a rigid body of three parts (a box or a sphere from the model's dummy frames
// dynA, dynB and dynS) with its own physics, AI's sub-steps and its contacts' ring. The constructor (0x418930) follows
// its first functions, which C_railway::Collide and C_car::Actor_Col_Info call. Only TestOBB is out of the PC order.

// The engine's math first: the original has the vector operators' copies among the file's functions (behind
// CalcForces, BoxesOverlap), where under /YX they come due only with the math header at the stream's front.
#define GAME_DYN_OBJECT_BOX
#include "I3D/I3d_math.h"
#include "actors/C_dyn_object.h"
#include "collision/dot_zyx.h"
#include "vc6_inlining.h"

#include "C_chunk.h"
#include "mission/C_recorder.h"
#include "mission/Mission.h"

// The ground contacts AI takes from TestSphereSlide (the name is ours)
#define DYN_MAX_SLIDE 29

// The weight's acceleration (the name is ours): CalcForces and AI multiply it by the mass
// GLOBAL: GAME 0x63d698
static S_vector gravity(0.0f, -9.81f, 0.0f);

// Wakes the objects it touches (the list's, which AddForce and ExternalImpuls empty after them) and empties the list
// FUNCTION: GAME 0x413dc0
void C_dyn_object::WakeTouching()
{
    for (int i = 0; i < num_touching; i++)
    {
        if (!touching[i]->awake)
        {
            touching[i]->awake = true;
            touching[i]->SetActState(ACTSTATE_ACTIVE);
            touching[i]->woke = true;
        }
    }
    num_touching = 0;
}

// A force at a world point on the current part: the sums of force and torque, and the object wakes up
// FUNCTION: GAME 0x413e30
void C_dyn_object::AddForce(S_vector point, S_vector force)
{
    force_sum += force;
    S_vector rel = point - parts[cur_part].pose.pos;
    torque_sum += rel.Cross(force);
    if (!awake)
    {
        awake = true;
        SetActState(ACTSTATE_ACTIVE);
        woke = true;
        WakeTouching();
    }
    sleep_delay = 5;
    in_contact = false;
}

// The point's place from the centre, its velocity, the weight and the impulse response of a push along axis there, as
// C_PhThing::GetRVelMassJ's (the inverse inertia is taken in the object's axes, the frame's matrix)
// FUNCTION: GAME 0x413f30
void C_dyn_object::GetRVelMassJ(const S_vector &point, const S_vector &axis, S_vector *rel, S_vector *point_vel,
    float *mass, S_vector *rot_response)
{
    S_dyn_part &part = parts[cur_part];
    *rel = point - part.pose.pos;
    *point_vel = part.velocity + part.rot_velocity_local.Cross(*rel);
    *mass = this->mass;
    *rot_response = rel->Cross(axis);
    S_matrix rot_matrix = frame->GetMatrix();
    S_matrix inv_rot_matrix = rot_matrix;
    inv_rot_matrix.Invert();
    rot_matrix(3).Zero();
    inv_rot_matrix(3).Zero();
    *rot_response *= inv_rot_matrix;
    *rot_response *= inv_inertia;
    *rot_response *= rot_matrix;
}

// What C_railway::Collide takes of the object at a point: its place from the centre, its velocity, the weight and the
// part's inverse matrix (GetRVelMassJ's without the response)
// FUNCTION: GAME 0x414150
void C_dyn_object::GetRVelMass(const S_vector &point, S_vector &rel, S_vector &point_vel, float &mass_out,
    S_matrix &inv_matrix_out)
{
    S_dyn_part &part = parts[cur_part];
    rel = point - part.pose.pos;
    point_vel = part.velocity + part.rot_velocity_local.Cross(rel);
    mass_out = mass;
    inv_matrix_out = part.inv_matrix;
}

// The impulses of a contact with another object's part at a point (the velocity is the one given for the other's side
// and the normal the contact's), and the other's Collision with them
// FUNCTION: GAME 0x414240
bool C_dyn_object::ContactDyn(int part, const S_vector *normal, const S_vector *point, const S_vector *vel,
    C_dyn_object *other)
{
    S_dyn_part &mine = parts[part];
    S_dyn_part &theirs = other->parts[other->cur_part];
    S_vector their_rel = *point - theirs.pose.pos;
    S_vector their_vel = theirs.rot_velocity_local.Cross(their_rel) + theirs.velocity;
    S_vector rel = *point - mine.pose.pos;
    float j = normal->ContactDot(*vel - their_vel);
    // VC6 evaluates the other body's term first and reuses the relative velocity's stack slot.
    j = j / (normal->Dot((rel.Cross(*normal) * mine.inv_matrix).Cross(rel) +
                 (their_rel.Cross(*normal) * theirs.inv_matrix).Cross(their_rel)) +
            other->inv_mass + inv_mass);
    S_vector impulse = *normal * j;
    float mag = impulse.Magnitude();   // unused, but the call stays: Magnitude's copy lies after CalcForces
    j = -(restitution + 1.0f);
    S_vector push = impulse * j;
    mine.velocity += push * inv_mass;
    mine.rot_velocity += rel.Cross(push);
    mine.rot_velocity_local = mine.rot_velocity * mine.inv_matrix;
    other->Collision(this, *point, impulse, *normal, mass, NULL);
    return true;
}

// The same against an actor that has no parts of its own: its velocity and inverse matrix are locals nothing sets (the
// original reads them as they are), and the speed's reciprocal takes the place of its mass
// FUNCTION: GAME 0x414620
bool C_dyn_object::ContactActor(int part, const S_vector *normal, const S_vector *point, const S_vector *vel,
    C_actor *other)
{
    char frame_pad[4];
    frame_pad[0] = 0;
    const S_vector &n = *normal;
    S_dyn_part &mine = parts[part];
    S_vector arm = *point - mine.pose.pos;
    S_vector rel;
    S_vector delta = *vel - rel;
    float f = delta.Dot(n);
    S_vector t;
    S_matrix m;
    t = (arm.Cross(n) * mine.inv_matrix).Cross(arm)
        + (arm.Cross(n) * m).Cross(arm);
    float g = f / (t.Dot(n) + 1.0f / f + inv_mass);
    S_vector impulse = n * g;
    impulse.Magnitude();
    S_vector imp = impulse * -(1.0f + restitution);
    mine.velocity += imp * inv_mass;
    mine.rot_velocity += arm.Cross(imp);
    mine.rot_velocity_local = mine.rot_velocity * mine.inv_matrix;
    other->Collision(this, *point, impulse, n, mass, NULL);
    return true;
}

// An impulse at a world point (C_PhThing's name): the velocity and the rotation take it, 1 + restitution times, and the
// object wakes up
// FUNCTION: GAME 0x414950
void C_dyn_object::ExternalImpuls(S_vector point, S_vector impulse)
{
    S_dyn_part &part = parts[cur_part];
    S_vector rel = point - part.pose.pos;
    S_vector push = impulse * -(restitution + 1.0f);
    part.velocity -= push * inv_mass;
    part.rot_velocity -= rel.Cross(push);
    part.rot_velocity_local = part.rot_velocity * part.inv_matrix;
    if (!awake)
    {
        awake = true;
        SetActState(ACTSTATE_ACTIVE);
        woke = true;
        WakeTouching();
    }
    sleep_delay = 5;
    in_contact = false;
}

// Something runs into the object: a human or an entity pushes it along its direction (the force falls with the speed it
// already has along it), a car, a train or another such object gives it the impulse. The PC changes v2 in place.
// FUNCTION: GAME 0x414aa0
bool C_dyn_object::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    switch (act->GetType())
    {
    case ACTOR_PLAYER:
    case ACTOR_HUMAN:
    case ACTOR_ENTITY:
    {
        last_collider_frame = act->GetFrame();
        S_vector &dir = (S_vector &)v2;
        dir.Normalize();
        float speed = dir.Dot(parts[cur_part].velocity);
        if (speed > 5.0f)
            speed = 5.0f;
        S_vector hit = v1;
        S_vector normal;
        if (!is_cylinder)
            LineVsBox(parts[cur_part].pose.pos - dir * 10.0f, parts[cur_part].pose.pos, hit, normal);
        float force = mass * 25.0f;
        if (force < 5.0f)
            force = 5.0f;
        force *= 5.0f - speed;
        if (force > 100.0f)
            force = 100.0f;
        AddForce((hit - v1) * 0.5f + v1, dir * force);
        return false;
    }
    case ACTOR_CAR:
    case ACTOR_RAILWAY:
    case ACTOR_DYN_OBJECT:
        ExternalImpuls(v1, v2);
        break;
    }
    return false;
}

// A shot or an explosion hits the object: an impulse along the direction the hit gives, the weaker for the weight of
// the shot (the PC changes v1 in place)
// FUNCTION: GAME 0x414e00
bool C_dyn_object::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    switch (type)
    {
    case HIT_SHOT:
        ExternalImpuls(v2, v3 * (f * -0.1f));
        break;
    case HIT_EXPLOSION:
        ((S_vector &)v1).Normalize();
        ExternalImpuls(v2, v1 * (f * -0.1f));
        return true;
    }
    return true;
}

// Defining TestOBB here keeps VC6's stack layout for both CalcForces and IntegrateStep.
// The original file has it just before BoxesOverlap.
// FUNCTION: GAME 0x416e20
int C_dyn_object::TestOBB(const S_matrix &rot, const S_vector &dist, const S_vector &input_half_a, const S_vector &input_half_b)
{
    // The references and the choice of matrix accessor affect VC6's order of additions.
    // Reassociating the projected radii changes the result for nearly touching boxes.
    const S_vector &half_a = input_half_a;
    const S_vector &half_b = input_half_b;
    S_matrix absR;
    absR.Identity();
    absR(0, 0) = fabs(rot.m[0][0]);
    absR(0, 1) = fabs(rot.m[0][1]);
    absR(0, 2) = fabs(rot.m[0][2]);
    absR(1, 0) = fabs(rot.m[1][0]);
    absR(1, 1) = fabs(rot.m[1][1]);
    absR(1, 2) = fabs(rot.m[1][2]);
    absR(2, 0) = fabs(rot.m[2][0]);
    absR(2, 1) = fabs(rot.m[2][1]);
    absR(2, 2) = fabs(rot.m[2][2]);
    int ok = 1;
    const float &bx = half_b.x;
    const float &by = half_b.y;

    // The six face normals.
    ok &= fabs(dist.x) <= absR(0, 1) * by + absR(0, 2) * half_b.z + absR(0, 0) * bx + half_a.x;
    if (!ok)
        return false;
    ok &= fabs(rot.m[0][0] * dist.x + dist.z * rot.m[2][0] + dist.y * rot.m[1][0]) <=
          absR(1, 0) * half_a.y + absR(2, 0) * half_a.z + absR(0, 0) * half_a.x + bx;
    if (!ok)
        return false;
    ok &= fabs(dist.y) <= absR(1, 1) * by + absR(1, 2) * half_b.z + absR(1, 0) * bx + half_a.y;
    if (!ok)
        return false;
    ok &= fabs(dist.z) <= absR(2, 2) * half_b.z + absR(2, 1) * by + absR(2, 0) * bx + half_a.z;
    if (!ok)
        return false;
    ok &= fabs(dist.z * rot.m[2][1] + dist.y * rot.m[1][1] + dist.x * rot.m[0][1]) <=
          absR(1, 1) * half_a.y + absR(2, 1) * half_a.z + absR(0, 1) * half_a.x + by;
    if (!ok)
        return false;
    ok &= fabs(dist.z * rot.m[2][2] + dist.y * rot.m[1][2] + dist.x * rot.m[0][2]) <=
          absR(2, 2) * half_a.z + absR(1, 2) * half_a.y + absR(0, 2) * half_a.x + half_b.z;
    if (!ok)
        return false;

    // The nine cross products, grouped by the first box's X, Y and Z axes.
    ok &= fabs(dist.z * rot.m[1][0] - dist.y * rot.m[2][0]) <=
          absR.m[2][0] * half_a.y + absR.m[0][2] * by + absR.m[0][1] * half_b.z + absR(1, 0) * half_a.z;
    if (!ok)
        return false;
    ok &= fabs(dist.z * rot.m[1][1] - dist.y * rot.m[2][1]) <=
          absR.m[0][2] * bx + absR.m[0][0] * half_b.z + absR.m[2][1] * half_a.y + absR(1, 1) * half_a.z;
    if (!ok)
        return false;
    ok &= fabs(dist.z * rot.m[1][2] - dist.y * rot.m[2][2]) <=
          absR.m[0][1] * bx + absR.m[0][0] * by + absR.m[1][2] * half_a.z + absR(2, 2) * half_a.y;
    if (!ok)
        return false;

    ok &= fabs(dist.x * rot.m[2][0] - dist.z * rot.m[0][0]) <=
          absR(1, 1) * half_b.z + absR(1, 2) * by + absR(0, 0) * half_a.z + absR(2, 0) * half_a.x;
    if (!ok)
        return false;
    ok &= fabs(dist.x * rot.m[2][1] - dist.z * rot.m[0][1]) <=
          absR(1, 0) * half_b.z + absR(0, 1) * half_a.z + absR(2, 1) * half_a.x + absR(1, 2) * bx;
    if (!ok)
        return false;
    ok &= fabs(dist.x * rot.m[2][2] - dist.z * rot.m[0][2]) <=
          absR(1, 0) * by + absR(0, 2) * half_a.z + absR(2, 2) * half_a.x + absR(1, 1) * bx;
    if (!ok)
        return false;

    ok &= fabs(dist.y * rot.m[0][0] - dist.x * rot.m[1][0]) <=
          absR(2, 2) * by + absR(2, 1) * half_b.z + absR(0, 0) * half_a.y + absR(1, 0) * half_a.x;
    if (!ok)
        return false;
    ok &= fabs(dist.y * rot.m[0][1] - dist.x * rot.m[1][1]) <=
          absR(0, 1) * half_a.y + absR(2, 0) * half_b.z + absR(1, 1) * half_a.x + absR(2, 2) * bx;
    if (!ok)
        return false;
    return ok & (fabs(dist.y * rot.m[0][2] - dist.x * rot.m[1][2]) <=
          absR(0, 2) * half_a.y + absR(2, 0) * by + absR(1, 2) * half_a.x + absR(2, 1) * bx);
}

// The forces on a part: the sums AddForce collected, the weight and the damping; for an object in contact (in_contact)
// also the friction against its motion and the torques of the support points
// FUNCTION: GAME 0x414ff0
void C_dyn_object::CalcForces(int part)
{
    S_dyn_part &p = parts[part];
    p.force = force_sum;
    p.torque = torque_sum;
    p.force += gravity * mass;
    p.force += p.velocity * (-linear_drag * mass);
    float torque_drag = -angular_drag;
    p.torque += (p.rot_velocity_local * inertia) * torque_drag;
    if (in_contact) {
        S_vector v = p.velocity;
        S_vector fr;
        if (is_cylinder) {
            S_vector d;
            // The angle test and the friction projection use the same local axis.
            d = frame->GetMatrix()(1);
            if (contact_index == -1 || fabs(d.AngleTo(ring_pos[contact_index]) - PI / 2) <= PI / 10.0) {
                d.Normalize();
                fr = d * v.Dot(d);
                S_vector n;
                memcpy(&n, &fr, sizeof(n));
                n.Normalize();
                float f = -gravity.y;
                f *= mass;
                fr = n * (f * friction);
                S_vector c;
                c = v.Cross(d);
                S_vector e = c.Cross(d);
                S_vector n2 = e;
                n2.Normalize();
                S_vector t = n2 * v.Dot(n2);
                fr += t * (0.01f / half_size.x * side_friction * f);
                goto apply_friction;
            }
        }
        {
            v.Normalize();
            float f = -gravity.y;
            f *= mass;
            fr = v * (f * friction);
        }
    apply_friction:
        p.force -= fr;
        if (num_support_points > 0) {
            int i = 0;
            do {
                p.torque -= (support_points[i] - p.pose.pos).Cross((1.0f / num_support_points) * fr);
            } while (++i < num_support_points);
        }
        float ratio = (p.rot_velocity_local * inertia).Dot(p.rot_velocity_local) * 0.5f /
            (p.velocity.Dot(p.velocity) * mass * 0.5f);
        if (ratio < 0.1)
            ratio = 0.1f;
        else if (ratio > 10.0f)
            ratio = 10.0f;
        ratio *= angular_drag;
        ratio *= friction;
        p.torque += p.rot_velocity_local * inertia * (ratio * -30.0f);
    }
}

// The out-of-line copies of S_vector::operator*(const S_vector &) (0x415ab0) and Magnitude (0x415ae0, LIBRARY in
// ui/g_menu.h) follow CalcForces: header inlines, not written here

// The rows of src turned by the rotation velocity over dt into dst: each row plus (rot x row) * dt
// FUNCTION: GAME 0x415b60
void C_dyn_object::RotateMatrix(S_matrix *dst, const S_matrix *src, const S_vector *rot, float dt)
{
    for (int i = 0; i < 3; i++) {
        dst->m[i][0] = src->m[i][0] + (src->m[i][2] * rot->y - rot->z * src->m[i][1]) * dt;
        dst->m[i][1] = src->m[i][1] + (src->m[i][0] * rot->z - src->m[i][2] * rot->x) * dt;
        dst->m[i][2] = src->m[i][2] + (rot->x * src->m[i][1] - src->m[i][0] * rot->y) * dt;
    }
}

// FUNCTION: GAME 0x415bd0
S_matrix C_dyn_object::TransposeRot(const S_matrix &m)
{
    S_matrix t;
    t._11 = m._11;
    t._12 = m._21;
    t._13 = m._31;
    t._21 = m._12;
    t._22 = m._22;
    t._23 = m._32;
    t._24 = 0.0f;
    t._31 = m._13;
    t._32 = m._23;
    t._33 = m._33;
    t._14 = 0.0f;
    t._43 = 0.0f;
    t._42 = 0.0f;
    t._41 = 0.0f;
    t._44 = 1.0f;
    return t;
}

// The rows of the matrix made orthonormal: the first normalized, the third from the first two, the second from the
// third and the first
// FUNCTION: GAME 0x415c60
void C_dyn_object::Orthonormalize(S_matrix &m)
{
    S_vector x = m(0);
    S_vector y = m(1);
    x.Normalize();
    S_vector z;
    z = x.Cross(y);
    z.Normalize();
    y = z.Cross(x);
    y.Normalize();
    m(0) = x;
    m(1) = y;
    m(2) = z;
}

// The step of dt: the position, the matrix, the velocities from the forces, then the matrix clamped and made
// orthonormal and the inverse inertia (the columns' products times the inverse inertia) and the rotation velocity in
// the local axes
// FUNCTION: GAME 0x4160e0
void C_dyn_object::IntegrateStep(float dt)
{
    // Keep both position constructors out of line, as at 0x41613a and 0x416165.
    VC6_LIMIT_INLINING(1);
    S_dyn_part &cur = parts[cur_part];
    S_dyn_part &next = parts[next_part];
    next.pose.pos = cur.pose.pos + cur.velocity * dt;
    RotateMatrix(&next.pose.matrix, &cur.pose.matrix, &cur.rot_velocity_local, dt);
    next.velocity = cur.force * (dt * inv_mass) + cur.velocity;
    next.rot_velocity = cur.torque * dt + cur.rot_velocity;
    step_count++;
    if (step_count % 3 == 0)
        ClampMatrix(&next.pose.matrix);
    Orthonormalize(next.pose.matrix);
    ClampMatrix(&next.inv_matrix);
    // With a separate rotation matrix reference VC6 sums the Y products in a different order.
    // The original adds rows 2 and 1 before row 0 at 0x4162e7.
    for (int i = 0; i < 3; i++)
    {
        const float &m00 = next.pose.matrix(0, 0);
        next.inv_matrix(i, 0) =
            (next.pose.matrix(2, 0) * next.pose.matrix(2, i) +
                m00 * next.pose.matrix(0, i) +
                next.pose.matrix(1, 0) * next.pose.matrix(1, i)) * inv_inertia.x;
        next.inv_matrix(i, 1) =
            (next.pose.matrix(2, 1) * next.pose.matrix(2, i) +
                next.pose.matrix(1, 1) * next.pose.matrix(1, i) +
                next.pose.matrix(0, 1) * next.pose.matrix(0, i)) * inv_inertia.y;
        next.inv_matrix(i, 2) =
            (next.pose.matrix(0, 2) * next.pose.matrix(0, i) +
                next.pose.matrix(2, 2) * next.pose.matrix(2, i) +
                next.pose.matrix(1, 2) * next.pose.matrix(1, i)) * inv_inertia.z;
    }
    next.rot_velocity_local = next.rot_velocity * next.inv_matrix;
}

// A contact's impulse on a part: the point's offset from the part, the impulse along the normal that takes the
// velocity at the point (along the normal) to -restitution of it, the rotation's response through the part's inverse
// matrix; false when the impulse is negligible. The two blocks give the original's frame (the matrix product's offset
// and the impulse share a slot); without them the function falls.
// FUNCTION: GAME 0x416360
bool C_dyn_object::ApplyContact(int part, const S_vector *normal, const S_vector *point, const S_vector *vel)
{
    S_dyn_part &p = parts[part];
    S_vector rel = *point - p.pose.pos;
    bool result = true;
    float num = -(vel->Dot(*normal) * (restitution + 1.0f));
    float j;
    {
        S_vector t = rel.Cross(*normal);
        j = (num / ((t * p.inv_matrix).Cross(rel).Dot(*normal) + inv_mass));
    }
    {
        S_vector imp = *normal * j;
        if (imp.Magnitude() < 1e-8)
            result = false;
        p.velocity += imp * inv_mass;
        p.rot_velocity += rel.Cross(imp);
    }
    p.rot_velocity_local = p.rot_velocity * p.inv_matrix;
    return result;
}

// Puts a contact into the ring (its place, the time and the actor it is of), the ring's index: the entry of a place
// within a hundredth and a time within a hundredth, else the last free (zero) one, else the next after the end, the
// oldest dropped beyond thirty
// FUNCTION: GAME 0x416590
int C_dyn_object::AddContact(const S_vector &pos, float time, C_actor *act)
{
    int free_index = -1;
    int index = ring_start;
    for (int n = ring_count; n != 0; n--) {
        S_vector d1, d2;
        d1 = ring_pos[index] - pos;
        d2 = ring_pos[index] - pos;
        if (d1.Dot(d2) < 0.0001 && fabs(ring_time[index] - time) < 0.01)
            return index;
        const S_vector &p = ring_pos[index];
        if (p.x == 0.0f && p.y == 0.0f && p.z == 0.0f)
            free_index = index;
        index = (index + 1) % DYN_NUM_RING;
    }
    if (free_index == -1) {
        free_index = (ring_start + ring_count) % DYN_NUM_RING;
        ring_count++;
    }
    if (ring_count > DYN_NUM_RING) {
        ring_count = DYN_NUM_RING;
        ring_start = (ring_start + 1) % DYN_NUM_RING;
    }
    ring_pos[free_index] = pos;
    ring_time[free_index] = time;
    ring_actor[free_index] = act;
    return free_index;
}

// Frees the ring's entry of the index (its place becomes zero)
// FUNCTION: GAME 0x4166f0
void C_dyn_object::RemoveContact(int index)
{
    int i = ring_start;
    for (int n = ring_count; n != 0; n--) {
        if (i == index)
            ring_pos[i] = S_vector(0.0f, 0.0f, 0.0f);
        i = (i + 1) % DYN_NUM_RING;
    }
}

// Where FindContacts' result 3 says to move the object out of the plane a corner lies deep behind (the plane's
// normal times the corner's distance, which AI subtracts), and the planes' normals AI collects (the names are ours):
// objects with empty constructors, whose two initializers lie between here and LineVsBox
// GLOBAL: GAME 0x63d438
static S_vector push_offset;

// GLOBAL: GAME 0x63d538
static S_vector slide_normal[DYN_MAX_SLIDE];

// The initializers of two file-level objects with empty constructors ($E 0x416760 and 0x416780) lie here; the objects
// aren't known yet

// VC6 considers this call before folding the zero argument. It leaves the vector
// constructors in LineVsBox out of line at the same sites as the original.
static inline void SpendInlineBudget(int n)
{
    if (n)
    {
        dtaSeek(0, 0, 1);
        dtaSeek(0, 0, 1);
    }
}

// A line against the object's box: where the line from `from` to `to` first enters it through one of the four side
// faces (the planes' normals are the matrix's axes over the scale, through the box's corners 0 and 6), the entry
// point and the face's normal; false (hit = to) where it doesn't, or for the cylinder
// FUNCTION: GAME 0x4167a0
bool C_dyn_object::LineVsBox(const S_vector &from, const S_vector &to, S_vector &hit, S_vector &normal)
{
    if (is_cylinder)
        goto fail;

    {
    S_matrix m;
    m = frame->GetMatrix();
    S_vector scale = frame->GetScale();

    VC6_INLINE_BUDGET(8, SpendInlineBudget(0));
    SpendInlineBudget(0);

    S_vector axis[6];
    const S_vector &neg0 = -m(2);
    axis[0] = neg0 / scale.z;
    // This reciprocal stays on the x87 stack for all three products.
    float sx = scale.x;
    sx = 1.0f / sx;
    axis[1] = m(0) * sx;
    axis[2] = -axis[0];
    axis[3] = -axis[1];
    axis[4] = m(1) / scale.y;
    axis[5] = -axis[4];

    S_vector corner_min, corner_max;
    corner_min = corners[0] * m;
    corner_max = corners[6] * m;

    float dist[6];
    dist[0] = -axis[0].Dot(corner_min);
    dist[1] = -axis[1].Dot(corner_max);
    dist[2] = -axis[2].Dot(corner_max);
    // Both 0x416b06 and 0x416b2b add Z and Y before X.
    dist[3] = -PlaneDotZYX(axis[3], corner_min);
    dist[4] = -axis[4].PlaneDot(corner_max);
    dist[5] = -axis[5].Dot(corner_min);

    for (int i = 0; i < 4; i++)
    {
        S_vector nrm = axis[i];
        if (nrm.AngleTo(to - from) > 1.5707964f)
        {
            // The angle and the intersection have separate direction temporaries.
            float t = -(nrm.Dot(from) + dist[i]) / nrm.Dot(to - from);
            if (t > 1.0f)
            {
                const S_vector &delta = to - from;
                float excess = t - 1.0f;
                S_vector over = delta * excess;
                float sq = over.z * over.z;
                sq += over.y * over.y;
                sq += over.x * over.x;
                if (!IsMrgZeroLess(sq) && (fabs(sq - 1.0f) < 1e-8f || (float)sqrt(sq) > 0.001f))
                    continue;
            }

            // VC6 calls both vector operators here (0x416d33 and 0x416d3a).
            S_vector (S_vector::*const scale_by)(const float &) const = &S_vector::operator*;
            S_vector (S_vector::*const offset_by)(const S_vector &) const = &S_vector::operator+;
            S_vector pt = (((to - from).*scale_by)(t).*offset_by)(from);
            int j;
            for (j = 0; j < 4; j++)
            {
                if (j == i)
                    continue;
                if (pt.Dot(axis[j]) + dist[j] >= 0.0f)
                    break;
            }
            if (j == 4)
            {
                hit = pt;
                normal = nrm;
                return true;
            }
        }
    }
    }

fail:
    hit = to;
    return false;
}

// Whether the object's box and another's overlap: both world matrices without the translations and scales, the second
// in the first's frame, the separating-axis test. The second matrix is divided by this object's scale too, as the
// original does (it reads the scale from frame both times). The half sizes are built from their components: the
// original copies them through the FPU, as an inlined constructor's parameters are.
// The other is taken for a dyn object (its half_size is read at 0x70), though FindContacts passes cars too, whose
// C_Vehicle part starts there: the binary doesn't show the parameter's type, the cast is at the calls for that reason.
// FUNCTION: GAME 0x417350
int C_dyn_object::BoxesOverlap(C_dyn_object *other)
{
    S_matrix m1 = frame->GetMatrix();
    S_matrix m2 = other->frame->GetMatrix();
    S_vector pos2 = m2(3);
    S_vector pos1 = m1(3);
    m1(3) = S_vector(0.0f, 0.0f, 0.0f);
    m2(3) = S_vector(0.0f, 0.0f, 0.0f);
    S_vector scale1 = frame->GetScale();
    if (scale1 != S_vector(1.0f, 1.0f, 1.0f)) {
        m1(0) = m1(0) / scale1.x;
        m1(1) = m1(1) / scale1.y;
        m1(2) = m1(2) / scale1.z;
    }
    S_vector scale2 = frame->GetScale();
    if (scale2 != S_vector(1.0f, 1.0f, 1.0f)) {
        m2(0) = m2(0) / scale2.x;
        m2(1) = m2(1) / scale2.y;
        m2(2) = m2(2) / scale2.z;
    }
    S_matrix rel = m1;
    rel(0, 1) = m1(1, 0);
    rel(0, 2) = m1(2, 0);
    rel(1, 0) = m1(0, 1);
    rel(1, 2) = m1(2, 1);
    rel(2, 0) = m1(0, 2);
    rel(2, 1) = m1(1, 2);
    rel = rel * m2;
    S_vector dist = (pos2 - pos1) * m1;
    S_vector half_a(half_size.x, half_size.y, half_size.z);
    S_vector half_b(other->half_size.x, other->half_size.y, other->half_size.z);
    frame->GetHRBoundVolume();   // unused, but the call stays: the function differs without it
    return TestOBB(rel, dist, half_a, half_b);
}

// The out-of-line copy of S_vector's operator== (0x417820) follows BoxesOverlap: a header inline (I3d_math.h), which
// the inlined operator!= calls

// The most crossings FindContacts keeps for ResolveContacts (the name is ours)
#define DYN_MAX_HIT_LIST 40

// FindContacts' list of the corners that crossed a plane, which ResolveContacts walks: how many, the ring's index of
// each plane and the corner's (the names are ours)
// GLOBAL: GAME 0x63d2f0
static int hits_n;
// GLOBAL: GAME 0x63d2f8
static int hits_ring_indices[DYN_MAX_HIT_LIST];
// GLOBAL: GAME 0x63d398
static int hits_corner_idx[DYN_MAX_HIT_LIST];

// Which of the part's corners are behind the contacts' planes in the ring, or about to be. A corner that was in front
// of a plane at the last step (prev_world_corners) and is behind it now has crossed it (hit_state 0): its plane and
// corner go into the lists above, and hit_time takes the earliest fraction of the step. One lying against a plane
// and moving into it is a contact (hit_state 1): hit_contact and hit_pos get the ring's index and the point, one per
// box corner. One that was behind the plane already (an object's plane, by BoxesOverlap) and not far (.4) gives hit_state
// 3 and its way out in push_offset; hit_state is 2 for none. A cylinder (is_cylinder) takes the point of its surface
// nearest the plane at each end of its axis. Each end can contribute several contacts, one per plane, up to
// DYN_MAX_HITS in total. Returns hit_state.
// FUNCTION: GAME 0x417860
int C_dyn_object::FindContacts(int part)
{
    hit_state = 2;
    if (ring_count == 0)
        return hit_state;
    hit_time = -1.0f;
    num_hits = 0;
    hits_n = 0;
    int i;
    int n;
    int last_corner = -1;
    S_dyn_part *p = &parts[part];
    // The box and cylinder paths share this stack slot in VC6.
    union {
        float box_dist_prev;
        int cylinder_idx;
    };
    if (!is_cylinder) {
        for (i = 0; i < DYN_NUM_CORNERS; i++) {
            int idx = ring_start;
            for (n = ring_count; n != 0; idx = (idx + 1) % DYN_NUM_RING, n--) {
                if (ring_pos[idx] == S_vector(0.0f, 0.0f, 0.0f))
                    continue;
                const float &dist = world_corners[i].Dot(ring_pos[idx]) + ring_time[idx];
                if (dist < -0.001f) {
                    box_dist_prev = ring_pos[idx].Dot(prev_world_corners[i]) + ring_time[idx];
                    if (box_dist_prev < -0.001f) {
                        C_actor *other = ring_actor[idx];
                        if (other && (other->GetType() == ACTOR_DYN_OBJECT || other->GetType() == ACTOR_CAR)) {
                            if (!BoxesOverlap((C_dyn_object *)other))
                                continue;
                        }
                        if (box_dist_prev < -0.4)
                            continue;
                        push_offset = ring_pos[idx] * box_dist_prev;
                        hit_state = 3;
                        return hit_state;
                    }
                    hit_state = 0;
                    if (hits_n < DYN_MAX_HIT_LIST) {
                        hits_corner_idx[hits_n] = i;
                        hits_ring_indices[hits_n] = idx;
                        hits_n++;
                    }
                    float t;
                    if (box_dist_prev >= 0.001f)
                        t = box_dist_prev / (box_dist_prev - dist);
                    else
                        t = 0.00001f;
                    if (t < hit_time || hit_time == -1.0f)
                        hit_time = t;
                } else if (dist < 0.001f) {
                    if (hit_state != 0) {
                        S_vector rel = world_corners[i] - p->pose.pos;
                        S_vector v = p->rot_velocity_local.Cross(rel) + p->velocity;
                        if (v.Dot(ring_pos[idx]) < 0.0f) {
                            hit_state = 1;
                            if (last_corner != i && num_hits < DYN_MAX_HITS) {
                                hit_contact[num_hits] = idx;
                                hit_pos[num_hits] = world_corners[i];
                                last_corner = i;
                                num_hits++;
                            }
                        }
                    }
                }
            }
        }
    } else {
        bool transposed = false;
        S_matrix rot;
        for (i = 0; i < 2; i++) {
            cylinder_idx = ring_start;
            for (n = ring_count; n != 0; cylinder_idx = (cylinder_idx + 1) % DYN_NUM_RING, n--) {
                const int idx = cylinder_idx;
                if (ring_pos[idx] == S_vector(0.0f, 0.0f, 0.0f))
                    continue;
                const float &radius = half_size.x;
                S_vector point = world_corners[i] - ring_pos[idx] * radius;
                S_vector rel = world_corners[i] - p->pose.pos;
                S_vector off = point - world_corners[i];
                S_vector perp = off + rel * -(off.Dot(rel) / rel.Dot(rel));
                float len = perp.Magnitude();
                if (len != 0.0f)
                    point = perp * (half_size.x / len) + world_corners[i];
                else
                    point = world_corners[i];
                float dist = point.Dot(ring_pos[idx]) + ring_time[idx];
                if (dist < -0.001f) {
                    const float &previous_radius = half_size.x;
                    S_vector point_prev = prev_world_corners[i] - ring_pos[idx] * previous_radius;
                    S_vector rel_prev = prev_world_corners[i] - parts[cur_part].pose.pos;
                    S_vector off_prev = point_prev - prev_world_corners[i];
                    S_vector perp_prev = off_prev + rel_prev * -(off_prev.Dot(rel_prev) / rel_prev.Dot(rel_prev));
                    float len_prev = perp_prev.Magnitude();
                    if (len_prev != 0.0f)
                        point_prev = perp_prev * (half_size.x / len_prev) + prev_world_corners[i];
                    else
                        point_prev = prev_world_corners[i];
                    float dist_prev = point_prev.Dot(ring_pos[idx]) + ring_time[idx];
                    if (dist_prev < -0.001f) {
                        C_actor *const &other = ring_actor[idx];
                        if (other && (other->GetType() == ACTOR_DYN_OBJECT || other->GetType() == ACTOR_CAR)) {
                            if (!BoxesOverlap((C_dyn_object *)other))
                                continue;
                        }
                        if (dist_prev < -0.4)
                            continue;
                        push_offset = ring_pos[idx] * dist_prev;
                        hit_state = 3;
                        return hit_state;
                    }
                    hit_state = 0;
                    if (hits_n < DYN_MAX_HIT_LIST) {
                        hits_ring_indices[hits_n] = idx;
                        hits_corner_idx[hits_n] = i;
                        hits_n++;
                    }
                    float t;
                    if (dist_prev >= 0.001f)
                        t = dist_prev / (dist_prev - dist);
                    else
                        t = 0.05f;
                    if (t < hit_time || hit_time == -1.0f)
                        hit_time = t;
                } else if (dist < 0.001f) {
                    if (hit_state != 0) {
                        const S_vector &plane = ring_pos[idx];
                        S_vector rel_hit = point - p->pose.pos;
                        S_vector v = p->rot_velocity_local;
                        if (!transposed) {
                            transposed = true;
                            rot = TransposeRot(p->pose.matrix);
                        }
                        v = v.RotateByMatrix(rot);
                        v.y = 0.0f;
                        v = v.RotateByMatrix(p->pose.matrix);
                        v = v.Cross(rel_hit) + p->velocity;
                        if (v.Dot(plane) < 0.0f) {
                            hit_state = 1;
                            if (num_hits < DYN_MAX_HITS) {
                                hit_contact[num_hits] = idx;
                                hit_pos[num_hits] = point;
                                num_hits++;
                            }
                        }
                    }
                }
            }
        }
    }
    return hit_state;
}

// TAIL BOUNDARY (attempt/mafia-re de7efb780, game/actors/C_dyn_object.cpp:2780-2785 CYCLE 840 (c)): the original
// unnamed 0x417860 (upstream C_dyn_object::FindContacts, 0x417860) ends at 0x4183e2; the 14 bytes 0x4183e2-0x4183ef
// are 0x90 alignment fill before the next row 0x4183f0, and no branch in the body targets at or past 0x4183e2. Our
// compiled body is 0xbc0 = 3008 bytes (recomp 0x4176f0, next symbol ResolveContacts 0x4182b0) against the 0xb82 =
// 2946-byte distance to the marker, so the window had been carrying the nops. Annotation only; no body, call or
// codegen change.
// GLOBAL: GAME 0x4183e2
// C_dyn_object_unknown_417860_unknown_4183e2

// The hits of the global list, one by one: the corner against the contact's plane, and its velocity there into it:
// hit_contact and hit_pos for the impulses, hit_state 1 for one at least
// FUNCTION: GAME 0x4183f0
int C_dyn_object::ResolveContacts(int part)
{
    hit_state = 2;
    int last_corner = -1;
    num_hits = 0;
    S_dyn_part *p = &parts[part];
    S_matrix rot;
    if (is_cylinder)
        rot = TransposeRot(p->pose.matrix);
    for (int k = 0; k < hits_n; k++) {
        int idx = hits_ring_indices[k];
        int c = hits_corner_idx[k];
        if (!is_cylinder) {
            float dist = world_corners[c].Dot(ring_pos[idx]) + ring_time[idx];
            if (dist < 0.001f) {
                // At 0x418892 the cylinder path still calls S_vector::operator+ out of line.
                VC6_LIMIT_INLINING(1);
                S_vector rel = world_corners[c] - p->pose.pos;
                S_vector v = p->rot_velocity_local.Cross(rel) + p->velocity;
                if (v.Dot(ring_pos[idx]) < 0.0f) {
                    hit_state = 1;
                    if (last_corner != c && num_hits < DYN_MAX_HITS) {
                        hit_contact[num_hits] = idx;
                        last_corner = c;
                        hit_pos[num_hits] = world_corners[c];
                        num_hits++;
                    }
                }
            }
        } else {
            S_vector point = world_corners[c] - ring_pos[idx] * half_size.x;
            S_vector rel = world_corners[c] - p->pose.pos;
            S_vector off = point - world_corners[c];
            S_vector perp = off + rel * -(off.Dot(rel) / rel.Dot(rel));
            float len = perp.Magnitude();
            if (len != 0.0f)
                point = perp * (half_size.x / len) + world_corners[c];
            else
                point = world_corners[c];
            float dist = point.Dot(ring_pos[idx]) + ring_time[idx];
            if (dist < 0.001f) {
                S_vector rel_hit = point - p->pose.pos;
                S_vector v = p->rot_velocity_local;
                v = v.RotateByMatrix(rot);
                v.y = 0.0f;
                v = v.RotateByMatrix(p->pose.matrix);
                S_vector vel = p->velocity + v.Cross(rel_hit);
                const S_vector &plane = ring_pos[idx];
                if (vel.x * plane.x + vel.y * plane.y + vel.z * plane.z < 0.0f) {
                    hit_state = 1;
                    // A cylinder end can touch multiple planes. Only box corners are deduplicated.
                    if (num_hits < DYN_MAX_HITS) {
                        hit_contact[num_hits] = idx;
                        hit_pos[num_hits] = point;
                        num_hits++;
                    }
                }
            }
        }
    }
    return hit_state;
}

// VC6 inlines the part and pose constructors but leaves one empty vector constructor
// call per part in the loop, folded with S_vector2::S_vector2 at 0x401c60.
#pragma inline_depth(3)
// FUNCTION: GAME 0x418930
C_dyn_object::C_dyn_object()
{
    last_collider_frame = NULL;
    type = ACTOR_DYN_OBJECT;
}

#pragma inline_depth()

// FUNCTION: GAME 0x4189d0
bool C_dyn_object::Init(I3D_frame *frm)
{
    if (!C_actor::Init(frm))
        return false;
    if (!frm)
        return false;
    if (frm->GetType() != FRAME_MODEL)
        return false;
    frame = frm;
    frm->m_RefCount++;
    is_cylinder = false;
    cur_part = 0;
    next_part = 1;
    memset(corners, 0, sizeof(corners));
    linear_drag = .32f;
    angular_drag = .5f;
    memset(&inv_mass, 0, (char *)&linear_drag - (char *)&inv_mass);
    density = 50.0f;
    restitution = .6f;
    friction = .4f;
    side_friction = 2.5f;
    in_contact = false;
    num_hits = 0;
    tick = 0;
    contact_index = -1;
    InitMass();
    return true;
}

// The inverse inertia and the inertia of a box about an axis, from its half extents across it
static inline float BoxInvInertia(float a, float b, float mass)
{
    return 3.0f / ((a * a + b * b) * mass);
}

static inline float BoxInertia(float a, float b, float mass)
{
    return (a * a + b * b) * mass / 3.0f;
}

// The mass and the inertia from the density and the frame's box, a box's or a cylinder's (is_cylinder, which nothing
// sets), the weight at least a tenth
// FUNCTION: GAME 0x418ab0
int C_dyn_object::InitMass()
{
    if (density <= 0.0f)
        density = 1.0f;
    if (friction <= 0.0f)
        friction = .1f;
    if (restitution <= 0.0f)
        restitution = .1f;
    if (side_friction <= 0.0f)
        side_friction = .1f;
    I3D_bvolume bv;
    frame->GetHRBoundVolume(bv);
    S_vector scale = frame->GetScale();
    // VC6 keeps X on the x87 stack for mass and radius, while Y and Z are rounded to floats.
    float extent_x = (bv.bbox.max.x - bv.bbox.min.x) * scale.x * .5f;
    half_size.x = extent_x;
    half_size.y = (bv.bbox.max.y - bv.bbox.min.y) * scale.y * .5f;
    half_size.z = (bv.bbox.max.z - bv.bbox.min.z) * scale.z * .5f;
    float m;
    if (is_cylinder)
    {
        float radius = (float)(extent_x + (half_size.z - extent_x) * .5f);
        half_size.z = half_size.x = radius;
        m = half_size.y * half_size.x * half_size.x * density * (2.0f * PI);
        if (m < .1f)
            m = .1f;
        inv_mass = 1.0f / m;
        mass = m;
        // The original stores the radial term as a float at 0x418c39 before adding it to the height term.
        volatile float t = 3.0f * (half_size.x * half_size.x);
        inv_inertia.x = 12.0f / ((half_size.y * half_size.y * 4.0f + t) * m);
        inv_inertia.y = 4.0f / ((half_size.x * half_size.x + 1.0f / 3.0f) * m);
        // Reload the stored half height for each axis, as at 0x418c73, 0x418c94 and 0x418cc1.
        const volatile float &height = half_size.y;
        float y = height;
        inv_inertia.z = 12.0f / ((y * y * 4.0f + t) * m);
        y = height;
        inertia.x = (y * y * 4.0f + t) * m * (1.0f / 12.0f);
        inertia.y = (half_size.x * half_size.x + 1.0f / 3.0f) * m * .25f;
        y = height;
        inertia.z = (y * y * 4.0f + t) * m * (1.0f / 12.0f);
    }
    else
    {
        m = (float)(half_size.z * half_size.y * extent_x * density * 8.0f);
        if (m < .1f)
            m = .1f;
        inv_mass = 1.0f / m;
        mass = m;
        inv_inertia.x = 3.0f / ((half_size.z * half_size.z + half_size.y * half_size.y) * m);
        // The remaining axes use the stored dimensions. Load Y before X for both Z moments.
        const volatile S_vector &dims = half_size;
        inv_inertia.y = BoxInvInertia(dims.x, dims.z, m);
        float y0 = dims.y;
        float x0 = dims.x;
        float xy = y0 * y0;
        xy += x0 * x0;
        inv_inertia.z = 3.0f / (xy * m);
        inertia.x = BoxInertia(dims.y, dims.z, m);
        inertia.y = BoxInertia(dims.x, dims.z, m);
        float y1 = dims.y;
        float x1 = dims.x;
        float sq = y1 * y1;
        sq += x1 * x1;
        inertia.z = (1.0f / 3.0f) * (sq * m);
    }
    return 1;
}

// FUNCTION: GAME 0x418e00
C_dyn_object::~C_dyn_object()
{
    if (frame)
        frame->Release();
}

// A dummy frame named dynA, dynB or dynS (a case of the fourth letter doesn't matter) makes the object's collision:
// the box's matrix and its inverse and the bounding box scaled, and a sphere for the sphere's, put into the moving
// objects' grid. The last one found stays.
// FUNCTION: GAME 0x418e60
I3DENUMRET __stdcall C_dyn_object::cbEnumColl(I3D_frame *frm, uint user)
{
    if (frm->GetType() == FRAME_DUMMY)
    {
        const char *name = frm->m_pProperty;
        if (!name)
            name = "";
        // STRING: GAME 0x6322b4
        if (!_strnicmp(name, "dyn", 3) && frm->GetParent())
        {
            switch (name[3])
            {
            case 'B':
            case 'b':
            {
                C_dyn_object *obj = (C_dyn_object *)user;
                memset(&obj->coll, 0, sizeof(obj->coll));
                obj->coll_frame = frm;
                obj->coll.type = DYNCOLL_OBB;
                obj->coll.flags = DYNCOLLF_PHTHING;
                ((I3D_bsphere &)obj->coll.bsphere).pos = frm->GetWorldPos();
                ((I3D_bsphere &)obj->coll.bsphere).radius = 1.0f;
                S_vector scale = frm->GetWorldScale();
                I3D_bbox bbox = ((I3D_dummy *)frm)->bbox;
                obj->coll.bbox.min = bbox.min * scale;
                obj->coll.bbox.max = bbox.max * scale;
                obj->matrix = frm->GetMatrix();
                if (scale.x != 0.0f)
                    obj->matrix(0) /= scale.x;
                if (scale.y != 0.0f)
                    obj->matrix(1) /= scale.y;
                if (scale.z != 0.0f)
                    obj->matrix(2) /= scale.z;
                obj->inv_matrix = obj->matrix;
                obj->inv_matrix.Invert();
                obj->coll.matrix = &obj->matrix;
                obj->coll.frame = obj->frame;
                obj->coll.inv_matrix = &obj->inv_matrix;
                obj->coll.owner = obj;
                gifCollision.DynInsert(&obj->coll);
                break;
            }
            case 'A':
            case 'a':
            {
                C_dyn_object *obj = (C_dyn_object *)user;
                memset(&obj->coll, 0, sizeof(obj->coll));
                obj->coll_frame = frm;
                obj->coll.type = DYNCOLL_DYNA;
                obj->coll.flags = DYNCOLLF_PHTHING;
                ((I3D_bsphere &)obj->coll.bsphere).pos = frm->GetWorldPos();
                ((I3D_bsphere &)obj->coll.bsphere).radius = 1.0f;
                S_vector scale = frm->GetWorldScale();
                I3D_bbox bbox = ((I3D_dummy *)frm)->bbox;
                obj->coll.bbox.min = bbox.min * scale;
                obj->coll.bbox.max = bbox.max * scale;
                obj->matrix = frm->GetMatrix();
                if (scale.x != 0.0f)
                    obj->matrix(0) /= scale.x;
                if (scale.y != 0.0f)
                    obj->matrix(1) /= scale.y;
                if (scale.z != 0.0f)
                    obj->matrix(2) /= scale.z;
                obj->inv_matrix = obj->matrix;
                obj->inv_matrix.Invert();
                obj->coll.matrix = &obj->matrix;
                obj->coll.frame = obj->frame;
                obj->coll.inv_matrix = &obj->inv_matrix;
                obj->coll.owner = obj;
                gifCollision.DynInsert(&obj->coll);
                break;
            }
            case 'S':
            case 's':
            {
                C_dyn_object *obj = (C_dyn_object *)user;
                memset(&obj->coll, 0, sizeof(obj->coll));
                obj->coll_frame = frm;
                obj->coll.type = DYNCOLL_DYNS;
                obj->coll.flags = DYNCOLLF_PHTHING;
                ((I3D_bsphere &)obj->coll.bsphere).pos = frm->GetWorldPos();
                obj->coll.bbox = ((I3D_dummy *)frm)->bbox;
                // Each component comes from a fresh scaled extent. VC6 then compares
                // the stored diameter with the next product still on the x87 stack.
                const I3D_bbox &bounds = obj->coll.bbox;
                float size = ((bounds.max - bounds.min) * frm->GetWorldScale()).x;
                size = Max(size, ((bounds.max - bounds.min) * frm->GetWorldScale()).y);
                ((I3D_bsphere &)obj->coll.bsphere).radius =
                    Max(size, ((bounds.max - bounds.min) * frm->GetWorldScale()).z) * .5;
                obj->matrix = frm->GetMatrix();
                obj->inv_matrix = obj->matrix;
                obj->inv_matrix.Invert();
                obj->coll.matrix = &obj->matrix;
                obj->coll.frame = obj->frame;
                obj->coll.inv_matrix = &obj->inv_matrix;
                obj->coll.owner = obj;
                gifCollision.DynInsert(&obj->coll);
                break;
            }
            }
        }
    }
    return I3DENUMRET_OK;
}

// The object put into the game at rest: its mass, the frame's rotation orthonormalized into the two current parts,
// the inverse matrices cleared, the corners of the box (the ends of the axis for a cylinder), the sums and velocities
// zeroed, and the collisions of its dummy frames made
// FUNCTION: GAME 0x4195f0
void C_dyn_object::GameInit()
{
    C_actor::GameInit();
    InitMass();
    DebustizeFrame(frame);
    radius = (float)sqrt(half_size.x * half_size.x + half_size.y * half_size.y + half_size.z * half_size.z);
    {
        S_matrix m = frame->GetMatrix();
        m(3) = S_vector(0.0f, 0.0f, 0.0f);
        Orthonormalize(m);
        parts[cur_part].pose.matrix = m;
        parts[cur_part].pose.pos = frame->GetPos();
        parts[next_part].pose.matrix = m;
        parts[next_part].pose.pos = frame->GetPos();
    }
    for (int i = 0; i < DYN_NUM_PARTS; i++)
        parts[i].inv_matrix.Identity();
    I3D_bvolume bv;
    frame->GetHRBoundVolume(bv);
    I3D_bbox bb = bv.bbox;
    float cx = bb.min.x + (bb.max.x - bb.min.x) * .5f;
    float cz = bb.min.z + (bb.max.z - bb.min.z) * .5f;
    if (is_cylinder)
    {
        corners[0] = S_vector(cx, bb.min.y, cz);
        corners[1] = S_vector(cx, bb.max.y, cz);
    }
    else
    {
        corners[0] = S_vector(bb.min.x, bb.min.y, bb.min.z);
        corners[1] = S_vector(bb.max.x, bb.min.y, bb.min.z);
        corners[2] = S_vector(bb.max.x, bb.max.y, bb.min.z);
        corners[3] = S_vector(bb.min.x, bb.max.y, bb.min.z);
        corners[4] = S_vector(bb.min.x, bb.min.y, bb.max.z);
        corners[5] = S_vector(bb.max.x, bb.min.y, bb.max.z);
        corners[6] = S_vector(bb.max.x, bb.max.y, bb.max.z);
        corners[7] = S_vector(bb.min.x, bb.max.y, bb.max.z);
    }
    step_count = 0;
    woke = false;
    awake = false;
    num_touching = 0;
    unknown_100 = true;
    parts[cur_part].rot_velocity = S_vector(0.0f, 0.0f, 0.0f);
    parts[cur_part].velocity = S_vector(0.0f, 0.0f, 0.0f);
    parts[cur_part].rot_velocity_local = S_vector(0.0f, 0.0f, 0.0f);
    force_sum = S_vector(0.0f, 0.0f, 0.0f);
    torque_sum = S_vector(0.0f, 0.0f, 0.0f);
    sleep_delay = 0;
    memset(&coll, 0, sizeof(coll));
    frame->EnumFrames(cbEnumColl, (uint)this, ENUMF_DUMMY, NULL);
    ring_start = 0;
    ring_count = 0;
}

// FUNCTION: GAME 0x419b00
void C_dyn_object::GameDone()
{
    gifCollision.DynErase(&coll);
    C_actor::GameDone();
}

// FUNCTION: GAME 0x419b20
bool C_dyn_object::SaveData(C_chunk *chunk)
{
    int version = DYN_OBJECT_DATA_VERSION;
    chunk->Write(&version, sizeof(version));
    chunk->Write(&density, (char *)&radius - (char *)&density);
    return true;
}

// FUNCTION: GAME 0x419b80
bool C_dyn_object::LoadData(C_chunk *chunk)
{
    int version;
    chunk->Read(&version, sizeof(version));
    if (version != DYN_OBJECT_DATA_VERSION)
        return false;
    chunk->Read(&density, (char *)&radius - (char *)&density);
    return true;
}

// The ground contacts TestSphereSlide found, which AI puts into the ring (the names are ours: PC only)
// GLOBAL: GAME 0x63d448
static g_collision_header *slide_coll[DYN_MAX_SLIDE];
// GLOBAL: GAME 0x63d4c0
static float slide_dist[DYN_MAX_SLIDE];
// GLOBAL: GAME 0x63d694
static int slide_count;

// The physics: the time (up to two halves of at most .06 s) goes in sub-steps, each of which moves the object by its
// forces from one part to the other, tests the ground below it the first time, and puts the box's corners against
// the ring's contacts (a hit shortens the step, a hit of another dynamic object or of a car gives it an impulse);
// then it sleeps where it has rested on the ground, or fallen out of the world
// FUNCTION: GAME 0x419c70
void C_dyn_object::AI(uint time)
{
    if (act_flags & ACTF_CUTSCENE_PLAYED)
        return;
    if (!awake)
    {
        SetActState(ACTSTATE_INACTIVE);
        if (!awake)
            return;
    }
    bool tested = false;
    int passes = 1;
    const float duration = time * .001;
    float dt = duration;
    if (duration > .06f)
    {
        dt *= .5f;
        passes = 2;
    }
    for (;;)
    {
        bool ground_ok = true;
        float t_cur = 0.0f;
        float t_end = dt;
        bool need_forces = true;
        C_dyn_object *support = NULL;
        int steps = 0;
        bool hit_any = false;
        bool need_prev = true;
        float step;
        while (t_cur < t_end)
        {
            steps++;
            bool stuck = false;
            if (!is_cylinder ? steps >= 50 : steps >= 100)
            {
                woke = true;
                awake = false;
                SetActState(ACTSTATE_INACTIVE);
                parts[cur_part].rot_velocity = S_vector(0.0f, 0.0f, 0.0f);
                parts[cur_part].velocity = S_vector(0.0f, 0.0f, 0.0f);
                parts[cur_part].rot_velocity_local = S_vector(0.0f, 0.0f, 0.0f);
                force_sum = S_vector(0.0f, 0.0f, 0.0f);
                torque_sum = S_vector(0.0f, 0.0f, 0.0f);
                break;
            }
            if (need_forces)
                CalcForces(cur_part);
            ClampMatrix(&parts[0].pose.matrix);
            ClampMatrix(&parts[1].pose.matrix);
            ClampMatrix(&parts[2].pose.matrix);
            step = t_end - t_cur;
            IntegrateStep(step);
            in_contact = false;
            if (!tested)
            {
                S_vector diff = parts[next_part].pose.pos - parts[cur_part].pose.pos;
                slide_count = 0;
                if (tick == 0 || (tick + 1) % 2 == 0)
                {
                    ring_count = 0;
                    S_slide_contact *contacts = NULL;
                    uint num = 0;
                    gifCollision.DynSetNextCollOwner(&coll, NULL);
                    gifCollision.TestSphereSlide(parts[cur_part].pose.pos, diff, radius, &contacts, &num);
                    gifCollision.DynSetNextCollOwner(NULL, NULL);
                    for (uint i = 0; i < num; i++)
                    {
                        if (slide_count < DYN_MAX_SLIDE)
                        {
                            S_plane &plane = *(S_plane *)contacts[i].plane;
                            slide_normal[slide_count] = plane.normal;
                            slide_dist[slide_count] = plane.d;
                            slide_coll[slide_count] = contacts[i].coll;
                            slide_count++;
                        }
                    }
                }
                if (tick % 2 && !(tick % 4 == 0 && contact_index != -1 && ring_actor[contact_index]))
                {
                    if (contact_index != -1 && ring_count == 0)
                        contact_index = AddContact(ring_pos[contact_index], ring_time[contact_index],
                            ring_actor[contact_index]);
                }
                else
                {
                    if (contact_index != -1)
                    {
                        RemoveContact(contact_index);
                        contact_index = -1;
                    }
                    if (parts[cur_part].velocity.y <= .5)
                    {
                        S_vector fall(0.0f, gravity.y * .1f, 0.0f);
                        gifCollision.DynSetNextCollOwner(&coll, NULL);
                        S_vector pos, normal;
                        g_collision_header *hit = (g_collision_header *)gifCollision.TestLineV(
                            parts[cur_part].pose.pos, fall * (radius + 1.0f), &pos, &normal, 0, 0);
                        if (hit)
                        {
                            if (!(hit->flags & COLLHF_DYNAMIC))
                                hit = NULL;
                            C_actor *act = NULL;
                            float d = -pos.Dot(normal);
                            S_vector &p0 = parts[cur_part].pose.pos;
                            S_vector &p1 = parts[next_part].pose.pos;
                            if (!(p0.Dot(normal) + d <= radius + .2) && !(p1.Dot(normal) + d <= radius + .2))
                                ground_ok = false;
                            else
                            {
                                if (hit && hit->owner)
                                    act = hit->owner;
                                contact_index = AddContact(normal, d, act);
                            }
                        }
                        gifCollision.DynSetNextCollOwner(NULL, NULL);
                    }
                }
                for (int i = 0; i < slide_count; i++)
                {
                    C_actor *act = NULL;
                    C_actor *owner = slide_coll[i] ? slide_coll[i]->owner : NULL;
                    if (owner != this)
                    {
                        S_vector &p0 = parts[cur_part].pose.pos;
                        S_vector &p1 = parts[next_part].pose.pos;
                        if (p0.Dot(slide_normal[i]) + slide_dist[i] <= .01 || p1.Dot(slide_normal[i]) + slide_dist[i] <= .01)
                        {
                            if (owner)
                                act = owner;
                            AddContact(slide_normal[i], radius + slide_dist[i], act);
                        }
                    }
                }
                tick++;
            }
            tested = true;
            if (ring_count > 0 && need_forces && need_prev)
            {
                S_matrix m = frame->GetMatrix();
                for (int i = 0; i < (is_cylinder ? 2 : 8); i++)
                    prev_world_corners[i] = corners[i] * m;
            }
            PlaceFrame(parts[next_part].pose);
            if (ring_count > 0)
            {
                S_matrix m = frame->GetMatrix();
                for (int i = 0; i < (is_cylinder ? 2 : 8); i++)
                    world_corners[i] = corners[i] * m;
            }
            need_forces = false;
            PlaceFrame(parts[cur_part].pose);
            FindContacts(next_part);
            PlaceFrame(parts[next_part].pose);
            if (hit_state == 3)
                goto push_out;
            do
            {
                if (hit_state == 0)
                {
                    // An unordered step retries the contact, just like a nonzero step above the threshold.
                    if (fabs(step) <= 1e-5)
                    {
#if defined(_MSC_VER) && _MSC_VER == 1200
                        // VC6 copies both horizontal coordinates with integer moves, even for a vertical lift.
                        S_vector &pos = parts[cur_part].pose.pos;
                        const S_vector *const &previous = &parts[cur_part].pose.pos;
                        const S_vector &lift = S_vector(0.0f, .001f, 0.0f);
                        float z;
                        memcpy(&z, &previous->z, sizeof(z));
                        pos.y = previous->y + lift.y;
                        memcpy(&pos.z, &z, sizeof(z));
                        pos.x += lift.x;
#else
                        parts[cur_part].pose.pos.y += .001f;
#endif
                        woke = true;
                        awake = false;
                        SetActState(ACTSTATE_INACTIVE);
                        parts[cur_part].rot_velocity = S_vector(0.0f, 0.0f, 0.0f);
                        parts[cur_part].velocity = S_vector(0.0f, 0.0f, 0.0f);
                        parts[cur_part].rot_velocity_local = S_vector(0.0f, 0.0f, 0.0f);
                        stuck = true;
                        force_sum = S_vector(0.0f, 0.0f, 0.0f);
                        torque_sum = S_vector(0.0f, 0.0f, 0.0f);
                        goto place_back;
                    }
                    t_end = step * hit_time + t_cur;
                    step = t_end - t_cur;
                    IntegrateStep(step);
                    PlaceFrame(parts[next_part].pose);
                    S_matrix m = frame->GetMatrix();
                    for (int i = 0; i < (is_cylinder ? 2 : 8); i++)
                        world_corners[i] = corners[i] * m;
                    ResolveContacts(next_part);
                }
                else
                    goto handle_contacts;
            } while (hit_state != 3);

        push_out:
            need_prev = true;
            need_forces = true;
            parts[cur_part].pose.pos -= push_offset;
        place_back:
            PlaceFrame(parts[cur_part].pose);
            if (stuck)
                break;
            continue;

        handle_contacts:
            if (hit_state == 1)
            {
                S_vector *vel = new S_vector[num_hits];
                S_dyn_part &part = parts[next_part];
                int hit_index;
                for (hit_index = 0; hit_index < num_hits; hit_index++)
                {
                    S_vector rel;
                    rel = hit_pos[hit_index] - part.pose.pos;
                    vel[hit_index] = part.rot_velocity_local.Cross(rel) + part.velocity;
                }
                for (hit_index = 0; hit_index < num_hits; hit_index++)
                {
                    hit_any = true;
                    num_support_points = 0;
                    int idx = hit_contact[hit_index];
                    C_actor *act = ring_actor[idx];
                    if (act && (act->GetType() == ACTOR_CAR || (act->GetType() == ACTOR_DYN_OBJECT && idx != contact_index)))
                    {
                        if (act->GetType() == ACTOR_DYN_OBJECT)
                        {
                            if (ContactDyn(next_part, &ring_pos[idx], &hit_pos[hit_index], &vel[hit_index], (C_dyn_object *)act))
                            {
                                RemoveContact(hit_contact[hit_index]);
                                tick = 0;
                            }
                        }
                        else if (ContactActor(next_part, &ring_pos[idx], &hit_pos[hit_index], &vel[hit_index], act))
                        {
                            if (hit_contact[hit_index] == contact_index)
                                contact_index = -1;
                            RemoveContact(hit_contact[hit_index]);
                            tick = 0;
                        }
                    }
                    else
                    {
                        if (act && act->GetType() == ACTOR_DYN_OBJECT)
                            support = (C_dyn_object *)act;
                        ApplyContact(next_part, &ring_pos[idx], &hit_pos[hit_index], &vel[hit_index]);
                        if (num_support_points < DYN_NUM_RING)
                        {
                            support_points[num_support_points] = hit_pos[hit_index];
                            num_support_points++;
                        }
                        if (act && act->GetType() != ACTOR_DYN_OBJECT && act->GetType() != ACTOR_CAR)
                            act->Collision(this, hit_pos[hit_index], vel[hit_index], ring_pos[hit_contact[hit_index]], mass, NULL);
                    }
                }
                delete[] vel;
            }
            t_cur = t_end;
            t_end = dt;
            if (ring_count > 0)
            {
                need_prev = false;
                memcpy(prev_world_corners, world_corners, (is_cylinder ? 2 : 8) * sizeof(S_vector));
            }
            if (passes >= 2)
            {
                S_vector d = parts[next_part].pose.pos - parts[cur_part].pose.pos;
                if (d.Magnitude() > .05f)
                {
                    force_sum = S_vector(0.0f, 0.0f, 0.0f);
                    torque_sum = S_vector(0.0f, 0.0f, 0.0f);
                }
            }
            else
            {
                force_sum = S_vector(0.0f, 0.0f, 0.0f);
                torque_sum = S_vector(0.0f, 0.0f, 0.0f);
            }
            cur_part = cur_part == 0;
            next_part = next_part == 0;
            need_forces = true;
            if (hit_any)
                in_contact = true;
        }
        if (!awake)
            return;
        if (sleep_delay)
            sleep_delay--;
        bool dead = false;
        if (ring_count != 0 && sleep_delay == 0 && ground_ok)
        {
            const S_vector axis = is_cylinder ? frame->GetMatrix()(1) : frame->GetDir();
            float angle = ring_pos[contact_index].AngleTo(axis);
            if (angle <= PI * .04f || angle >= PI * .96f || fabs(angle - PI / 2) <= PI * .04)
            {
                float speed = parts[cur_part].velocity.Magnitude();
                float rot_speed = parts[cur_part].rot_velocity_local.Magnitude();
                if (parts[cur_part].velocity.Dot(ring_pos[ring_start]) < .09 && rot_speed < 1.2 && speed < .7)
                {
                    float d = -ring_pos[contact_index].Dot(parts[cur_part].pose.pos);
                    if (is_cylinder)
                    {
                        if (fabs(angle - PI / 2) <= PI * .04)
                        {
                            if (S_vector(0.0f, 1.0f, 0.0f).AngleTo(ring_pos[contact_index]) <= PI / 10)
                            {
                                if (fabs(ring_time[contact_index] - d) < half_size.x + .1)
                                    goto sleep;
                            }
                        }
                        else if (fabs(ring_time[contact_index] - d) < half_size.y + .1)
                            goto sleep;
                    }
                    else if (fabs(ring_time[contact_index] - d) < radius + .1)
                        goto sleep;
                }
            }
        }
        if (!(parts[cur_part].velocity.y < -25.0f))
        {
            if (--passes == 0)
                break;
            continue;
        }
        dead = true;
    sleep:
        woke = true;
        SetActState(dead ? ACTSTATE_NONE : ACTSTATE_INACTIVE);
        awake = false;
        parts[cur_part].rot_velocity = S_vector(0.0f, 0.0f, 0.0f);
        parts[cur_part].velocity = S_vector(0.0f, 0.0f, 0.0f);
        parts[cur_part].rot_velocity_local = S_vector(0.0f, 0.0f, 0.0f);
        force_sum = S_vector(0.0f, 0.0f, 0.0f);
        torque_sum = S_vector(0.0f, 0.0f, 0.0f);
        if (support && support->num_touching < DYN_MAX_TOUCHING)
            support->touching[support->num_touching++] = this;
        break;
    }
    frame->Update();
    if (coll_frame)
    {
        ((I3D_bsphere &)coll.bsphere).pos = coll_frame->GetWorldPos();
        matrix = coll_frame->GetMatrix();
        S_vector sc = coll_frame->GetWorldScale();
        if (sc.x != 0.0f)
            matrix(0) /= sc.x;
        if (sc.y != 0.0f)
            matrix(1) /= sc.y;
        if (sc.z != 0.0f)
            matrix(2) /= sc.z;
        inv_matrix = matrix;
        inv_matrix.Invert();
        gifCollision.DynUpdate(&coll);
    }
}

// The frame put where the part is: its position and, from the pose's matrix (kept within a thousand), its directions
// FUNCTION: GAME 0x41b620
void C_dyn_object::PlaceFrame(S_dyn_pose &pose)
{
    frame->SetPos(pose.pos);
    ClampMatrix(&pose.matrix);
    frame->SetDir1(pose.matrix(2), pose.matrix(1));
}

// FUNCTION: GAME 0x41b6b0
bool C_dyn_object::AddToCutscene()
{
    cutscene.AddActor(this, sizeof(S_dyn_object_record), sizeof(S_dyn_object_record), 0x30);
    return true;
}

// Records the frame at the time: the position and rotation, when it moved or turned enough since the last record or
// woke up or went to sleep; the record's type, -1 for none. The gotos are the original's shape: a return at `none`
// and the record written out at each test change the code.
// FUNCTION: GAME 0x41b6d0
int C_dyn_object::RecordKey(int time)
{
    bool add = false;
    S_dyn_object_record *rec;
    S_dyn_object_record *last = (S_dyn_object_record *)records->GetCur();
    S_vector pos = frame->GetPos();
    S_quat rot = frame->GetRot();
    if (last)
    {
        if (woke)
        {
            if (!awake || time - records->GetLastKeyTime() >= 100)
                add = true;
            woke = false;
            if (awake)
            {
                pos = last->pos;
                rot = last->rot;
            }
        }
        else
        {
            float dist = (last->pos - pos).Magnitude();
            if (dist >= .7)
                goto record;
            if (time - records->GetLastKeyTime() < 200)
                goto none;
            if (dist >= .3)
                add = true;
            S_matrix m = frame->GetMatrix();
            S_vector scale = frame->GetScale();
            if (scale.x != 1.0f || scale.y != 1.0f || scale.z != 1.0f)
            {
                if (scale.x != 0.0f)
                    m(0) /= scale.x;
                if (scale.y != 0.0f)
                    m(1) /= scale.y;
                if (scale.z != 0.0f)
                    m(2) /= scale.z;
            }
            S_matrix rm = rot.RotationMatrix();
            if (m(0).AngleTo(rm(0)) >= PI / 4)
                goto record;
            if (m(1).AngleTo(rm(1)) >= PI / 4)
                goto record;
            if (m(2).AngleTo(rm(2)) >= PI / 4)
                goto record;
        }
    }
    else
        add = true;
    if (add)
    {
    record:
        rec = (S_dyn_object_record *)AddRecord(records, 1);
        rec->time = time;
        rec->type = 1;
        rec->pos = pos;
        rec->rot = rot;
        return 1;
    }
none:
    return -1;
}

// FUNCTION: GAME 0x41ba90
void C_dyn_object::ClampMatrix(S_matrix *m)
{
    for (int i = 0; i < 4; i++)
    {
        for (int j = 0; j < 4; j++)
        {
            if (m->m[i][j] > 1000.0f)
                m->m[i][j] = 1000.0f;
            else if (m->m[i][j] < -1000.0f)
                m->m[i][j] = -1000.0f;
        }
    }
}

// The linker folded it with C_actor_shot's
// FUNCTION: GAME 0x41bae0 FOLDED
S_vector C_dyn_object::GetRecordPos(int time)
{
    return S_vector(0.0f, 0.0f, 0.0f);
}

// The linker folded it with C_actor_shot's
// FUNCTION: GAME 0x41bb00 FOLDED
S_quat C_dyn_object::GetRecordRot(int time)
{
    return S_quat(0.0f, 0.0f, 0.0f, 0.0f);
}

// Plays the records for a step of the time: the frame between the current record and the next by the cutscene's
// time, moved along the line and slerped, in its sector. The linker folded it with C_DropOut's, the same code.
// FUNCTION: GAME 0x443ff0 FOLDED
void C_dyn_object::PlayStep(int time)
{
    S_dyn_object_record *rec = (S_dyn_object_record *)records->GetCur();
    S_dyn_object_record *next = (S_dyn_object_record *)records->GetNext();
    if (cutscene.scaled_time <= rec->time)
    {
        frame->SetPos(rec->pos);
        frame->SetRot(rec->rot);
    }
    else if (next != rec && cutscene.scaled_time <= next->time)
    {
        double f = (double)(cutscene.scaled_time - rec->time) / (next->time - rec->time);
        frame->SetPos(rec->pos * (1.0 - f) + next->pos * f);
        S_quat rot = rec->rot;
        rot = rot.Slerp(next->rot, f, true);
        frame->SetRot(rot);
    }
    else
    {
        frame->SetPos(next->pos);
        frame->SetRot(next->rot);
    }
    frame->Update();
    act_mission->GetScene()->SetFrameSector(frame);
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_dyn_object::PlayRecord(int time)
{
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x00448f60
// $E22

// SYNTHETIC: GAME 0x004f85a0
// $E22

// SYNTHETIC: GAME 0x416760
// $E22

// SYNTHETIC: GAME 0x004f85b0
// $E21

// SYNTHETIC: GAME 0x0055d0b0
// $E21

// SYNTHETIC: GAME 0x0058eda0
// $E21

// SYNTHETIC: GAME 0x416770
// $E21

// SYNTHETIC: GAME 0x416780
// $E25

// SYNTHETIC: GAME 0x416790
// $E24

// SYNTHETIC: GAME 0x41bb20
// $E40

// SYNTHETIC: GAME 0x00405c30
// $E33

// SYNTHETIC: GAME 0x41bb40
// $E39

// C_dyn_object::ContactDyn's original tail: its `ret 0x14` at 0x414619 ends at 0x41461b, then 0x41461c-0x41461f
// are four aligner 0x90 fill bytes with no branch target (next original row 0x414620). Our compiled body ends at its
// own ret, so reccmp's min(orig_max, recomp) had been charging the row's window for those nops. The donor de7efb780
// GLOBAL 0x41461c bounds the scored window at the function's own ret. Annotation only; no body, call or codegen
// change.
// GLOBAL: GAME 0x41461c
// C_dyn_object_unknown_414240_unknown_41461c
