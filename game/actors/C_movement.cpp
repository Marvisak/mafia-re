// The humans' movement towards a place (PS2 C_movement.cpp; the PC's file is the one at 0x446030-0x446f1c,
// docs/game-files.md), which the AI's entities call: the turn to a place, then the walk to it.

#include "actors/C_movement.h"

#include "vehicles/C_car.h"

// Turns the human towards pos in the horizontal plane by its speed times the time, true while it still turns: with
// step it steps round (left1.i3d, right1.i3d), without it turns half as fast again; without no_turn a turn over 2.09
// radians is left to the turn on the spot (turn1.i3d), which stops the walk. Not at all in a car.
// FUNCTION: GAME 0x446030
bool HumanLookTo(C_human *human, const S_vector &pos, uint time, bool step, bool no_turn)
{
    if (human->GetCar() && human->GetCar()->GetType() == ACTOR_CAR)
        return true;
    I3D_frame *frm = human->GetFrame();
    S_vector to = pos - frm->GetPos();
    to.y = 0.0f;
    to.Normalize();
    S_vector dir = frm->GetDir();
    float angle = AngleTo2(S_vector2(to.x, to.z), S_vector2(dir.x, dir.z));
    float speed = human->GetProperty(HUMAN_PROPERTY_SPEED) * 0.003f;
    if (!step)
        speed *= 1.5f;
    // A product, not a negation: the original multiplies by -1.0f
    if (angle > 0.0f)
        speed *= -1.0f;
    float rot = speed * time;
    if (fabs(rot) > fabs(angle))
    {
        human->SetDir(to);
        return false;
    }
    if (!no_turn)
    {
        if (angle > 2.09f || angle < -2.09f)
        {
            human->SetNextAnimId(ANIM_TURN1);
            human->SetVelocityRamp(0.0f);
            human->GetLastVelocity().Zero();
            human->velocity.Zero();
            return true;
        }
    }
    if (step)
    {
        if (angle > 0.087f)
            human->SetNextAnimId(ANIM_RIGHT1);
        if (angle < -0.087f)
            human->SetNextAnimId(ANIM_LEFT1);
        human->SetVelocityRamp(0.0f);
        human->GetLastVelocity().Zero();
    }
    RotateDir(dir, rot);
    human->SetDir(dir);
    return true;
}

// Walks the human to pos in the AI's tick of time ms, true while it is on its way, false once it is there. Near the
// place it steps sideways or back towards it, or turns to it first; farther away it turns to the place and walks or
// runs. A run_limit above 20 stops the run; snap takes the place loosely (within 2) and puts the human on it where it
// arrives; straight skips the steps near the place (the names are guesses, PS2's are lost)
// FUNCTION: GAME 0x446470
bool HumanMoveTo(C_human *human, S_vector &pos, uint time, bool run, uint run_limit, bool snap, bool straight)
{
    if (human->GetCar())
        return true;
    S_vector cur = human->GetFrame()->GetWorldPos();
    S_vector v = human->GetFrame()->GetWorldDir();
    S_vector d(pos.x - cur.x, pos.y - cur.y, pos.z - cur.z);
    float dist2 = d.x * d.x + d.z * d.z;
    float d2e = dist2 + 0.0001f;
    if (run_limit > 20)
        run = false;
    if (d2e < 0.001f && (float)fabs(d.y) < 2.0f)
    {
        if (!snap)
            human->Go_Front(run);
        return false;
    }
    float thr = snap ? 4.0f : 0.64f;
    if (!straight && d2e < thr && (float)fabs(d.y) < 1.5f)
    {
        run = false;
        S_vector2 dir2;
        dir2.x = v.x;
        dir2.y = v.z;
        float len = (float)sqrt(dir2.x * dir2.x + dir2.y * dir2.y);
        if (len > MRG_ZERO)
        {
            dir2.x = v.x * (1.0f / len);
            dir2.y = v.z * (1.0f / len);
        }
        float dist = (float)sqrt(dist2);
        S_vector2 to;
        to.x = d.x;
        to.y = d.z;
        to *= 1.0f / dist;
        float angle = AngleTo2(to, dir2);
        float t = (float)time;
        float step = (human->GetProperty(HUMAN_PROPERTY_SPEED) * 0.003f + 0.0001f) * t;
        if (((human->GetProperty(HUMAN_PROPERTY_SPEED) * 1.7f) * t) * 0.001f >= dist)
        {
            if (snap)
            {
                pos.y = cur.y;
                human->pos = pos;
            }
            else if (angle > -0.087f && angle < 0.087f)
                human->Go_Front(false);
            human->SetVelocityRamp(0.0f);
            human->GetLastVelocity().Zero();
            return false;
        }
        if (angle >= 0.0f)
        {
            if (!(step >= angle))
            {
                if ((float)fabs(angle - PI / 4.0f) < 0.07f)
                {
                    human->Go_FrontRight(false);
                    return true;
                }
                if ((float)fabs(angle - PI / 2.0f) < 0.07f)
                {
                    human->Go_Right(false);
                    return true;
                }
                if ((float)fabs(angle - PI * 3.0f / 4.0f) < 0.07f)
                {
                    human->Go_BackRight();
                    return true;
                }
                if ((float)fabs(angle - PI) < 0.07f)
                {
                    human->Go_Back();
                    return true;
                }
                if (angle < PI / 8.0f)
                {
                    HumanLookTo(human, pos, time * 4, snap, false);
                    return true;
                }
                if (angle < PI * 3.0f / 8.0f)
                {
                    RotateDir(v, PI / 4.0f - angle);
                    HumanLookTo(human, cur + v, time * 4, snap, false);
                    return true;
                }
                if (angle < PI * 5.0f / 8.0f)
                {
                    // Negated twice: the original has both fchs
                    RotateDir(v, -(-(PI / 2.0f - angle)));
                    HumanLookTo(human, cur + v, time * 4, snap, false);
                    return true;
                }
                if (angle < PI * 7.0f / 8.0f)
                {
                    RotateDir(v, PI * 3.0f / 4.0f - angle);
                    HumanLookTo(human, cur + v, time * 4, snap, false);
                    return true;
                }
                RotateDir(v, PI - angle);
                HumanLookTo(human, cur + v, time * 4, snap, false);
                return true;
            }
        }
        else
        {
            if (!(step >= -angle))
            {
                if ((float)fabs(angle + PI / 4.0f) < 0.07f)
                {
                    human->Go_FrontLeft(false);
                    return true;
                }
                if ((float)fabs(angle + PI / 2.0f) < 0.07f)
                {
                    human->Go_Left(false);
                    return true;
                }
                if ((float)fabs(angle + PI * 3.0f / 4.0f) < 0.07f)
                {
                    human->Go_BackLeft();
                    return true;
                }
                if ((float)fabs(angle + PI) < 0.07f)
                {
                    human->Go_Back();
                    return true;
                }
                if (-angle < PI / 8.0f)
                {
                    HumanLookTo(human, pos, time * 4, snap, false);
                    return true;
                }
                if (-angle < PI * 3.0f / 8.0f)
                {
                    RotateDir(v, -(angle + PI / 4.0f));
                    HumanLookTo(human, cur + v, time * 4, snap, false);
                    return true;
                }
                if (-angle < PI * 5.0f / 8.0f)
                {
                    RotateDir(v, -(angle + PI / 2.0f));
                    HumanLookTo(human, cur + v, time * 4, snap, false);
                    return true;
                }
                if (-angle < PI * 7.0f / 8.0f)
                {
                    RotateDir(v, -(angle + PI * 3.0f / 4.0f));
                    HumanLookTo(human, cur + v, time * 4, snap, false);
                    return true;
                }
                RotateDir(v, -(angle + PI));
                HumanLookTo(human, cur + v, time * 4, snap, false);
                return true;
            }
        }
    }
    S_vector2 to = S_vector2(d.x, d.z) / d2e;
    S_vector2 dir2(v.x, v.z);
    float angle = (float)fabs(AngleTo2(to, dir2));
    if (angle > 1.3f)
    {
        human->velocity.Zero();
        if (!HumanLookTo(human, pos, time * 2, true, straight))
            human->Do_Breath();
        return true;
    }
    float dist = (float)sqrt(d2e);
    float turn_time = angle / (human->GetProperty(HUMAN_PROPERTY_SPEED) * 3.0f + 0.0001f);
    float walk_time = dist / ((human->GetProperty(HUMAN_PROPERTY_SPEED) + 0.0001f) * (run ? 5.2f : 1.9f));
    if (turn_time > walk_time)
    {
        human->SetVelocityRamp(0.0f);
        human->GetLastVelocity().Zero();
        human->velocity.Zero();
        HumanLookTo(human, pos, time, true, straight);
        return true;
    }
    if ((float)time * 0.001f * (run ? 5.0f : 1.7f) * human->GetProperty(HUMAN_PROPERTY_SPEED) > dist)
    {
        if (snap)
        {
            HumanLookTo(human, pos, time, true, straight);
            pos.y = cur.y;
            human->SetPos(pos);
            human->SetVelocityRamp(0.0f);
            human->GetLastVelocity().Zero();
            human->velocity.Zero();
            return false;
        }
        HumanLookTo(human, pos, time, false, straight);
        human->Go_Front(run);
        return false;
    }
    float speed = run ? 5.0f : 1.7f;
    S_vector dirc = human->GetDir();
    human->SetVelocity(dirc * speed * human->GetProperty(HUMAN_PROPERTY_SPEED));
    HumanLookTo(human, pos, time, false, straight);
    human->Go_Front(run);
    return true;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x446ef0
// $E41

// SYNTHETIC: GAME 0x446f10
// $E40
