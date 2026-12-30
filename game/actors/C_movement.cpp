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
// Based on the donor's MovementGoTo. MovementTurnTo is HumanLookTo and walk/turning are snap/straight.
// The near and far paths convert time separately (0x44677f and 0x446d76).
// FUNCTION: GAME 0x446470
bool HumanMoveTo(C_human *human, S_vector &pos, uint time, bool run, uint run_limit, bool snap, bool straight)
{
    S_vector2 hdir, tdir;
    float angle;
    if (human->car != NULL)
        return true;
    S_vector wpos = human->GetFrame()->GetMatrix()(3);
    S_vector wdir = human->GetFrame()->GetWorldDir();
    S_vector dir = wdir;
    S_vector diff = pos - wpos;
    float dist2 = diff.x * diff.x + diff.z * diff.z;
    float close = dist2 + 0.0001f;
    if (run_limit > 20)
        run = false;
    if (close < 0.001f && (float)fabs(diff.y) < 2.0f) {
        if (!snap) {
            human->Go_Front(run);
            return false;
        }
        return false;
    }
    float near_dist = snap ? 4.0f : 0.64f;
    if (!straight && close < near_dist && (float)fabs(diff.y) < 1.5f) {
        run = false;
        hdir.x = wdir.x;
        hdir.y = wdir.z;
        hdir.Normalize();
        float dist = (float)sqrt(dist2);
        tdir.x = diff.x / dist;
        tdir.y = diff.z / dist;
        angle = AngleTo2(tdir, hdir);
        float t = (float)time;
        float speed = human->GetProperty(HUMAN_PROPERTY_SPEED);
        float limit = (human->GetProperty(HUMAN_PROPERTY_SPEED) * 0.003f + 0.0001f) * t;
        float v = speed * 1.7f;
        if (v * t * 0.001f >= dist) {
            if (snap) {
                pos.y = wpos.y;
                human->SetPos(pos);
            } else if (angle > -0.087f && angle < 0.087f) {
                human->Go_Front(false);
            }
            human->SetVelocityRamp(0.0f);
            human->GetLastVelocity().Zero();
        } else if (angle >= 0.0f) {
            if (limit >= angle)
                goto approach;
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
            if (angle < 3 * PI / 8) {
                RotateDir(dir, PI / 4 - angle);
                HumanLookTo(human, wpos + dir, time * 4, snap, false);
                return true;
            }
            if (angle < 5 * PI / 8) {
                // The right turn keeps both sign changes (0x44697b, 0x44697d).
                RotateDir(dir, -(-(PI / 2 - angle)));
                HumanLookTo(human, wpos + dir, time * 4, snap, false);
                return true;
            }
            if (angle < 7 * PI / 8) {
                RotateDir(dir, 3 * PI / 4 - angle);
                HumanLookTo(human, wpos + dir, time * 4, snap, false);
                return true;
            }
            RotateDir(dir, PI - angle);
            HumanLookTo(human, wpos + dir, time * 4, snap, false);
            return true;
        } else {
            float na = -angle;
            if (limit >= na)
                goto approach;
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
            RotateDir(dir, -(angle + PI));
            HumanLookTo(human, wpos + dir, time * 4, snap, false);
            return true;
        }
    } else {
approach:
        // Keep the distance first in the x87 division (0x446c38).
        float inv_close = 1.0f / (close * 1.0f);
        diff.x *= inv_close;
        diff.z *= inv_close;
        angle = (float)fabs(AngleTo2(S_vector2(diff.x, diff.z), S_vector2(dir.x, dir.z)));
        if (angle > 1.3f) {
            human->velocity.Zero();
            if (!HumanLookTo(human, pos, time * 2, true, straight))
                human->Do_Breath();
            return true;
        }
        float d = (float)sqrt(close);
        float turn_time = angle / (human->GetProperty(HUMAN_PROPERTY_SPEED) * 3.0f + 0.0001f);
        if (turn_time > d / ((human->GetProperty(HUMAN_PROPERTY_SPEED) + 0.0001f) * (run ? 5.2f : 1.9f))) {
            human->SetVelocityRamp(0.0f);
            human->GetLastVelocity().Zero();
            human->velocity.Zero();
            HumanLookTo(human, pos, time, true, straight);
            return true;
        }
        float seconds = (float)time * 0.001f;
        float speed = (run ? 5.0f : 1.7f) * human->GetProperty(HUMAN_PROPERTY_SPEED);
        if (speed * seconds > d) {
            if (snap) {
                HumanLookTo(human, pos, time, true, straight);
                pos.y = wpos.y;
                human->SetPos(pos);
                human->SetVelocityRamp(0.0f);
                human->GetLastVelocity().Zero();
                human->velocity.Zero();
            } else {
                HumanLookTo(human, pos, time, false, straight);
                human->Go_Front(run);
            }
            return false;
        }
        float sc = run ? 5.0f : 1.7f;
        S_vector vd = human->dir;
        human->velocity = vd * sc * human->GetProperty(HUMAN_PROPERTY_SPEED);
        HumanLookTo(human, pos, time, false, straight);
        human->Go_Front(run);
        return true;
    }
    return false;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x446ef0
// $E41

// SYNTHETIC: GAME 0x446f10
// $E40
