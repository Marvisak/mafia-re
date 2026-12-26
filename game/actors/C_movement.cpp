// The humans' movement towards a place (PS2 C_movement.cpp; the PC's file is the one at 0x446030-0x446f1c,
// docs/game-files.md), which the AI's entities call: the turn to a place, then the walk to it.

#define GAME_S_VECTOR_NORMALIZE_SAVED_XYZ
#define GAME_I3D_FRAME_WORLD_DIR_XYZ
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
// Adopted from the attempt donor's MovementGoTo (the same original function; attempt 0.8374 against this source's
// 0.6459). MovementTurnTo is HumanLookTo and the donor's walk/turning are this header's snap/straight. Keep the
// world direction's XYZ sum and compare the turn time first at the final approach.
// Original 0x446470-0x446ee7: `sub esp,0x4c`, `ret 0x14`, 826 instructions, 10 HumanLookTo calls,
// 2 AngleTo2, 5 RotateDir, 1 Do_Breath and the twelve Go_* sites; the 6 nops at 0x446eea-0x446eef are outside the body.
// FUNCTION: GAME 0x446470
bool HumanMoveTo(C_human *human, S_vector &pos, uint time, bool run, uint run_limit, bool snap, bool straight)
{
    float angle;
    if (human->car != NULL)
        return true;
    S_vector wpos = human->frame->GetMatrix()(3);
    S_vector wdir = human->frame->GetWorldDirXYZ();
    S_vector dir = wdir;
    S_vector diff = pos - wpos;
    float dist2 = diff.x * diff.x + diff.z * diff.z;
    float close = dist2 + 0.0001f;
    if (run_limit > 20)
        run = false;
    if (close < 0.001f && (float)fabs(diff.y) < 2.0f) {
        if (!snap)
            human->Go_Front(run);
        return false;
    }
    float near_dist = snap ? 4.0f : 0.64f;
    float t = (float)time;
    if (!straight && close < near_dist && (float)fabs(diff.y) < 1.5f) {
        run = false;
        S_vector2 hdir;
        hdir.x = wdir.x;
        hdir.y = wdir.z;
        float hlen = hdir.Magnitude();
        if (hlen > MRG_ZERO) {
            float r = 1.0f / hlen;
            hdir.x = wdir.x * r;
            hdir.y = wdir.z * r;
        }
        float dist = (float)sqrt(dist2);
        S_vector2 tdir(diff.x / dist, diff.z / dist);
        angle = AngleTo2(tdir, hdir);
        float speed = human->properties[HUMAN_PROPERTY_SPEED];
        float limit = (human->properties[HUMAN_PROPERTY_SPEED] * 0.003f + 0.0001f) * t;
        float v = speed * 1.7f;
        if (v * t * 0.001f >= dist) {
            if (snap) {
                pos.y = wpos.y;
                human->pos = pos;
            } else if (angle > -0.087f && angle < 0.087f) {
                human->Go_Front(false);
            }
            human->velocity_ramp = 0.0f;
            human->last_velocity.Zero();
            return false;
        }
        if (angle >= 0.0f) {
            if (limit >= angle)
                goto go_tail;
            {
                if ((float)fabs(angle - PI / 4) < 0.07f) {
                    human->Go_FrontRight(false);
                    return true;
                }
                if ((float)fabs(angle - PI / 2) < 0.07f) {
                    human->Go_Right(false);
                    return true;
                }
                if ((float)fabs(angle - 3 * PI / 4) < 0.07f) {
                    human->Go_BackRight();
                    return true;
                }
                if ((float)fabs(angle - PI) < 0.07f) {
                    human->Go_Back();
                    return true;
                }
                if (angle < PI / 8) {
                    HumanLookTo(human, pos, time * 4, snap, false);
                    return true;
                }
                if (angle < 3 * PI / 8)
                    RotateDir(dir, PI / 4 - angle);
                else if (angle < 5 * PI / 8)
                    RotateDir(dir, PI / 2 - angle);
                else if (angle < 7 * PI / 8)
                    RotateDir(dir, 3 * PI / 4 - angle);
                else
                    RotateDir(dir, PI - angle);
                HumanLookTo(human, wpos + dir, time * 4, snap, false);
                return true;
            }
        } else {
            float na = -angle;
            if (limit >= na)
                goto go_tail;
            {
                if ((float)fabs(angle + PI / 4) < 0.07f) {
                    human->Go_FrontLeft(false);
                    return true;
                }
                if ((float)fabs(angle + PI / 2) < 0.07f) {
                    human->Go_Left(false);
                    return true;
                }
                if ((float)fabs(angle + 3 * PI / 4) < 0.07f) {
                    human->Go_BackLeft();
                    return true;
                }
                if ((float)fabs(angle + PI) < 0.07f) {
                    human->Go_Back();
                    return true;
                }
                if (na < PI / 8) {
                    HumanLookTo(human, pos, time * 4, snap, false);
                    return true;
                }
                if (na < 3 * PI / 8) {
                    RotateDir(dir, -(angle + PI / 4));
                    HumanLookTo(human, wpos + dir, time * 4, snap, false);
                    return true;
                }
                if (na < 5 * PI / 8) {
                    RotateDir(dir, -(angle + PI / 2));
                    HumanLookTo(human, wpos + dir, time * 4, snap, false);
                    return true;
                }
                if (na < 7 * PI / 8) {
                    RotateDir(dir, -(angle + 3 * PI / 4));
                    HumanLookTo(human, wpos + dir, time * 4, snap, false);
                    return true;
                }
                {
                    RotateDir(dir, -(angle + PI));
                    HumanLookTo(human, wpos + dir, time * 4, snap, false);
                    return true;
                }
            }
        }
    }
go_tail: ;
    float inv_close = 1.0f / (close * 1.0f);
    S_vector2 dir2;
    dir2.x = diff.x * inv_close;
    diff.z *= inv_close;
    dir2.y = diff.z;
    angle = (float)fabs(AngleTo2(dir2, S_vector2(dir.x, dir.z)));
    if (angle > 1.3f) {
        human->velocity.Zero();
        if (!HumanLookTo(human, pos, time * 2, true, straight))
            human->Do_Breath();
        return true;
    }
    float d = (float)sqrt(close);
    float turn_time = angle / (human->properties[HUMAN_PROPERTY_SPEED] * 3.0f + 0.0001f);
    if (turn_time > d / ((human->properties[HUMAN_PROPERTY_SPEED] + 0.0001f) * (run ? 5.2f : 1.9f))) {
        human->velocity_ramp = 0.0f;
        human->last_velocity.Zero();
        human->velocity.Zero();
        HumanLookTo(human, pos, time, true, straight);
        return true;
    }
    float seconds = (float)time * 0.001f;
    float speed = (run ? 5.0f : 1.7f) * human->properties[HUMAN_PROPERTY_SPEED];
    if (speed * seconds > d) {
        if (snap) {
            HumanLookTo(human, pos, time, true, straight);
            pos.y = wpos.y;
            human->pos = pos;
            human->velocity_ramp = 0.0f;
            human->last_velocity.Zero();
            human->velocity.Zero();
        } else {
            HumanLookTo(human, pos, time, false, straight);
            human->Go_Front(run);
        }
        return false;
    }
    float sc = run ? 5.0f : 1.7f;
    S_vector vd = human->dir;
    human->velocity = vd * sc * human->properties[HUMAN_PROPERTY_SPEED];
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
