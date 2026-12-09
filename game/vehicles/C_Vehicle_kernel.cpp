// The vehicles' physics (PS2 C_Vehicle_kernel.cpp; the PC's file is most likely the one at 0x4df9a0-0x4eac6c,
// docs/game-files.md, whose functions are PS2's from Tick to BodyCollision, in PS2's order). Nothing written yet.

#include "vehicles/C_Vehicle.h"

#include <math.h>
#include <stdlib.h>

// FUNCTION: GAME 0x4df9a0
void C_Vehicle::Tick(uint time)
{
    float force_f;
    float dt;
    float force_r;
    float value;
    int i;
    bool can_shift;
    int j;

    if (time == 0)
        time = 1;
    if (unknown_1fa8)
    {
        unknown_1fa9 = engine_on;
        engine_on = false;
        power_forward = 0.0f;
        power_reverse = 0.0f;
    }
    if (lock_count > 0)
        vehicle_flags |= VEHF_LOCKED;
    else
        vehicle_flags &= ~VEHF_LOCKED;
    if (velocity_angle > PI / 2 && gear > 0 && power_forward > 0.0f &&
        (unknown_5e8 & (GEARF_UNKNOWN_4 | GEARF_UNKNOWN_20)) && speed > 1.0f)
    {
        brake_value = 1.0f;
        vehicle_flags |= VEHF_UNKNOWN_1000000;
    }
    vehicle_flags &= ~VEHF_UNKNOWN_2;
    if (wake_request)
    {
        vehicle_flags |= VEHF_UNKNOWN_1;
        unknown_1a8 = 0;
        unknown_4 = 0;
    }
    dt = (float)time * 0.001f;
    if (control_mode == 2)
        UpdateSteeringWheels(dt);
    if (engine_on && tank_fuel > 0.0001f)
    {
        float fuel_use = rotations / max_rotations * 0.2f;
        fuel_use += (float)(control_mode == 1 ? (fabs(unknown_544) + fabs(unknown_540)) * 0.5 : fabs(unknown_540)) *
                0.8f;
        tank_fuel -= fuel_use * unknown_498 * dt;
        if (tank_fuel < 0.0001f)
        {
            tank_fuel = 0.0f;
            unknown_5f0 = true;
            power_forward = 0.0f;
            power_reverse = 0.0f;
        }
    }
    else if (engine_on)
    {
        tank_fuel = 0.0f;
        unknown_5f0 = true;
        power_forward = 0.0f;
        power_reverse = 0.0f;
    }
    if (engine_on)
    {
        if (sounds_enabled)
            EngineFreq(dt);
    }
    else if (unknown_1fa8)
        MotorSoundOff();
    else if (unknown_638)
        EngineSnd(true);
    if (detail_flags & VEHDETAIL_PLAYER)
    {
        if (unknown_434 > 0.0f)
        {
            if (sounds_enabled)
                HandBrake();
        }
        else
            unknown_154 = false;
    }
    value = power_forward;
    unknown_540 = value;
    unknown_544 = power_reverse;
    if (analog_clutch)
        unknown_5e4 = clutch_value;
    else if (unknown_5e4 > clutch_value)
    {
        unknown_5e4 -= dt * unknown_5d8;
        if (unknown_5e4 < clutch_value)
            unknown_5e4 = clutch_value;
    }
    else if (unknown_5e4 < clutch_value)
    {
        unknown_5e4 += dt * unknown_5d8;
        if (unknown_5e4 > clutch_value)
            unknown_5e4 = clutch_value;
    }
    float rpm_diff = rotations - speed / unknown_5ac * gear_ratios[gear];
    can_shift = true;
    if (fabs(rpm_diff) > 3.0 && rpm_diff > 0.0f)
        can_shift = false;
    if (gear != 0 && can_shift)
    {
        for (j = 0; j < num_wheels; j++)
        {
            if ((wheels[j]->flags & (WHEELF_DRIVE | WHEELF_UNKNOWN_200)) && (wheels[j]->flags & WHEELF_UNKNOWN_80))
            {
                can_shift = false;
                break;
            }
        }
    }
    i = gear + 1;
    if ((!(detail_flags & VEHDETAIL_DAMAGE) || unknown_1ec > 0.0f) && engine_on && auto_gearing && has_driver &&
        !(vehicle_flags & VEHF_UNKNOWN_1000000) && (unknown_5dc > 0.9f || (unknown_5e8 & GEARF_UNKNOWN_10)) &&
                gear != 0 &&
        (unknown_394 || unknown_99) && !(unknown_5e8 & ~(GEARF_UNKNOWN_10 | GEARF_UNKNOWN_20)))
    {
        if (gear > 0)
        {
            if (velocity_angle > PI / 2 && value < 0.3f && !(vehicle_flags & VEHF_UNKNOWN_4) && (control_mode == 0 ||
                    control_mode == 2) &&
                speed > 1.0f)
            {
                gear = -1;
                wanted_gear = -1;
                i = 0;
            }
            else if (rotations > unknown_4d8[i - 2] && gear < num_gears && can_shift)
            {
                if (unknown_c3c.y > 0.0f)
                {
                    S_vector v = unknown_c3c;
                    v.y = 0.0f;
                    force_r = sin(unknown_c3c.AngleTo(v)) * mass * gravity;
                    _GetMaxMomentByRot(unknown_508[i - 1] * 60.0f, &value, gear + 1, false);
                    value = value / unknown_5b0;
                    if (value > force_r)
                        SetGear(gear + 1);
                }
                else
                    SetGear(i);
            }
            else if (rotations < unknown_508[i - 2] && gear > 1 && brake_value < 0.3f)
            {
                j = 2;
                if (i > 2)
                {
                    value = 1.0f / gear_ratios[i - 1];
                    do
                    {
                        if ((value * gear_ratios[j - 1]) * rotations >= unknown_508[j - 2] &&
                            (value * gear_ratios[j - 1]) * rotations < unknown_4d8[j - 2])
                            break;
                        j++;
                    } while (j < i);
                }
                SetGear(j - 1);
            }
            else if (gear > 1 && unknown_4d8[gear - 2] - (unknown_4d8[gear - 2] - unknown_508[gear - 2]) *
                     0.25f > rotations &&
                     value > 0.3f && unknown_3bc < 0.3f && (control_mode == 0 || control_mode == 2))
                SetGear(gear - 1);
            else if (min_rotations + 0.01f >= rotations && (control_mode == 0 || control_mode == 2) &&
                     brake_value > 0.3f && speed < 1.0f)
            {
                unknown_494 += dt;
                if (unknown_494 > 0.002f)
                    SetGear(-1);
            }
        }
        else if (gear < 0)
        {
            if (velocity_angle < PI / 2 && value < 0.3f && !(vehicle_flags & (VEHF_UNKNOWN_2 | VEHF_UNKNOWN_4)) &&
                speed > 1.0f)
            {
                gear = 1;
                wanted_gear = 1;
                i = 2;
            }
            else if (brake_value > 0.3f && min_rotations + 0.01f >= rotations && speed < 1.0f)
            {
                unknown_494 += dt;
                if (unknown_494 > 0.002f)
                    SetGear(1);
            }
        }
    }
    unknown_3bc = unknown_540;
    vehicle_flags &= ~VEHF_UNKNOWN_1000000;
    unknown_3c0 = unknown_544;
    if (control_mode == 0 || control_mode == 2)
    {
        force_r = MotorForce(dt, unknown_540) * 0.5f;
        force_f = force_r;
        if (auto_gearing && (unknown_5e8 & (GEARF_UNKNOWN_1 | GEARF_UNKNOWN_2)) && !(unknown_5e8 & GEARF_UNKNOWN_4))
        {
            float limit = gear_ratios[gear] * unknown_5dc * unknown_5d0 * unknown_44;
            if ((force_f * 2 > limit && !(unknown_5e8 & GEARF_UNKNOWN_1)) || force_f * 2 * 0.8f > limit)
            {
                float k = limit / (force_f * 2);
                force_f *= k;
                force_r *= k;
            }
        }
    }
    else if (control_mode == 1)
    {
        force_f = MotorForce(dt, fabs(unknown_540)) * 0.5f;
        if (unknown_540 < 0.0f)
            force_f = -force_f;
        force_r = MotorForce(dt, fabs(unknown_544)) * 0.5f;
        if (unknown_544 < 0.0f)
            force_r = -force_r;
    }
    force_f *= unknown_44;
    force_r *= unknown_44;
    if (!(vehicle_flags & VEHF_UNKNOWN_1) || (vehicle_flags & VEHF_LOCKED))
    {
        if (!((power_forward > unknown_24 || power_reverse > unknown_24) && gear != 0 || gear == 0 || unknown_550))
        {
            unknown_54c = rotations;
            MotorRot(dt, force_r + force_f);
            if (rotations <= min_rotations)
            {
                unknown_5e8 &= ~GEARF_UNKNOWN_1;
                unknown_5dc = 0.0f;
                unknown_5e8 |= GEARF_UNKNOWN_10;
                if (engine_on && speed < 0.7f)
                {
                    brake_value = 1.0f;
                    vehicle_flags |= VEHF_UNKNOWN_1000000;
                }
            }
            else
            {
                unknown_5e8 &= ~GEARF_UNKNOWN_10;
                vehicle_flags |= VEHF_UNKNOWN_1;
            }
            if (!has_driver && !(vehicle_flags & VEHF_UNKNOWN_1))
            {
                unknown_1a8 += time;
                if (unknown_1a8 > 1000)
                {
                    vehicle_flags &= ~VEHF_UNKNOWN_1;
                    vehicle_flags |= VEHF_UNKNOWN_2;
                }
            }
            return;
        }
        vehicle_flags |= VEHF_UNKNOWN_1;
    }
    if ((control_mode == 0 || control_mode == 2) && (unknown_5e8 & GEARF_UNKNOWN_20))
    {
        if (gear != 0)
        {
            value = speed / unknown_5ac * gear_ratios[gear];
            unknown_5e8 &= ~GEARF_UNKNOWN_10;
            if (rotations <= min_rotations)
            {
                unknown_5e8 &= ~GEARF_UNKNOWN_1;
                unknown_5dc = 0.0f;
                if (unknown_540 > unknown_24)
                {
                    if (auto_gearing && !(unknown_5e8 & (GEARF_UNKNOWN_1 | GEARF_UNKNOWN_2)) &&
                        value < unknown_508[gear - 1] && gear > 1)
                    {
                        j = gear;
                        do
                        {
                            if (1.0f / gear_ratios[gear] * gear_ratios[j - 1] * value >= unknown_508[j - 2] &&
                                rotations / gear_ratios[i - 1] * gear_ratios[j - 1] < unknown_4d8[j - 2])
                                break;
                            j--;
                        } while (j > 1);
                        SetGear(j);
                    }
                    unknown_5e8 |= GEARF_UNKNOWN_4;
                }
                else
                {
                    unknown_5e8 &= ~GEARF_UNKNOWN_4;
                    if (speed < 0.7f && engine_on)
                    {
                        brake_value = 1.0f;
                        vehicle_flags |= VEHF_UNKNOWN_1000000;
                    }
                }
                unknown_5e8 |= GEARF_UNKNOWN_10;
            }
            else if (unknown_540 <= unknown_24)
            {
                if (!(unknown_5e8 & (GEARF_UNKNOWN_1 | GEARF_UNKNOWN_2)))
                    unknown_5dc = unknown_5e4;
                unknown_5e8 &= ~GEARF_UNKNOWN_4;
            }
            else if (unknown_5c0 + 0.1f > rotations)
                unknown_5e8 |= GEARF_UNKNOWN_4;
            if (unknown_540 > unknown_24 &&
                (gear == -1 || gear == 1 || (gear > 1 && !auto_gearing)))
            {
                if (unknown_5e8 & GEARF_UNKNOWN_4)
                {
                    if (value < unknown_5c8)
                    {
                        unknown_5e8 &= ~GEARF_UNKNOWN_1;
                        if (rotations < unknown_5c8 && unknown_5cc < 0.0f)
                        {
                            unknown_5dc = (force_r + force_f) / (gear_ratios[gear] * unknown_5d0 * unknown_44 * 2);
                        }
                        else
                        {
                            if (rotations > unknown_488)
                            {
                                unknown_5e8 &= ~(GEARF_UNKNOWN_4 | GEARF_UNKNOWN_8);
                                unknown_5dc = 1.0f;
                            }
                            else
                            {
                                if (unknown_5cc < 0.0f)
                                {
                                    unknown_5dc = (force_r + force_f) / (gear_ratios[gear] * unknown_5d0 * unknown_44);
                                    if (unknown_5dc > 1.0f)
                                        unknown_5dc = 1.0f;
                                    unknown_5cc = unknown_5dc;
                                }
                                else if (unknown_5e8 & GEARF_UNKNOWN_8)
                                    unknown_5dc = unknown_5cc;
                                else if (unknown_5a0 > speed)
                                {
                                    unknown_5e8 |= GEARF_UNKNOWN_8;
                                    unknown_5cc = -1.0f;
                                }
                                else if (value > unknown_5c4)
                                    unknown_5dc = (1.0f - (unknown_5c8 - value) / (unknown_5c8 - unknown_5c4)) *
                                                      (1.0f - unknown_5cc) +
                                                  unknown_5cc;
                                else
                                    unknown_5dc = unknown_5cc;
                                if (force_r + force_f < 0.0f)
                                {
                                    unknown_5cc = -1.0f;
                                    unknown_5e8 &= ~(GEARF_UNKNOWN_4 | GEARF_UNKNOWN_8);
                                    unknown_5dc = 1.0f;
                                }
                            }
                        }
                        if (unknown_5e4 < unknown_5dc)
                        {
                            unknown_5cc = -1.0f;
                            unknown_5dc = unknown_5e4;
                            unknown_5e8 &= ~(GEARF_UNKNOWN_4 | GEARF_UNKNOWN_8);
                        }
                    }
                    else
                    {
                        unknown_5e8 &= ~(GEARF_UNKNOWN_4 | GEARF_UNKNOWN_8);
                        unknown_5cc = -1.0f;
                        unknown_5e8 |= GEARF_UNKNOWN_1;
                    }
                }
                else if (rotations < unknown_5c0)
                    unknown_5e8 |= GEARF_UNKNOWN_4;
                else if (!(unknown_5e8 & (GEARF_UNKNOWN_4 | GEARF_UNKNOWN_10)))
                    unknown_5e8 |= GEARF_UNKNOWN_1;
            }
            else
            {
                if (gear > 1)
                    unknown_5e8 &= ~GEARF_UNKNOWN_4;
                unknown_5cc = -1.0f;
                unknown_5e8 &= ~GEARF_UNKNOWN_8;
                if (!(unknown_5e8 & (GEARF_UNKNOWN_4 | GEARF_UNKNOWN_10)))
                    unknown_5e8 |= GEARF_UNKNOWN_1;
            }
        }
        else if (unknown_5e8 & GEARF_UNKNOWN_4)
        {
            unknown_5e8 &= ~(GEARF_UNKNOWN_4 | GEARF_UNKNOWN_8);
            unknown_5cc = -1.0f;
            unknown_5e8 |= GEARF_UNKNOWN_1;
        }
    }
    unknown_5a8 = unknown_5a4;
    unknown_54c = rotations;
    unknown_5a0 = speed;
    if (!(vehicle_flags & VEHF_LOCKED))
        Engine(dt, force_f, force_r);
    if (unknown_5f0)
        EngineSnd(false);
    if (!(vehicle_flags & VEHF_UNSTABLE))
    {
        bool found = false;
        j = num_wheels;
        while (j--)
        {
            if (wheels[j]->flags & WHEELF_COLLISION)
            {
                found = true;
                break;
            }
        }
        if (!found)
            vehicle_flags |= VEHF_UNSTABLE;
    }
    else
    {
        bool found = false;
        j = num_wheels;
        while (j--)
        {
            if (!(wheels[j]->flags & WHEELF_COLLISION))
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            j = num_wheels;
            while (j--)
            {
                if (wheels[j]->flags & WHEELF_UNKNOWN_10)
                {
                    found = true;
                    break;
                }
            }
            if (!found)
                vehicle_flags &= ~VEHF_UNSTABLE;
        }
    }
    S_vector diff = model_pos - unknown_8;
    if (diff.x * diff.x + diff.y * diff.y + diff.z * diff.z < 0.0225f)
        unknown_4 += time;
    else
    {
        unknown_4 = 0;
        unknown_8 = model_pos;
    }
    unknown_1a8 += time;
    if (!(vehicle_flags & VEHF_UNKNOWN_2))
    {
        unknown_1a8 = 0;
        return;
    }
    if (unknown_1a8 > 1000 || unknown_4 > 4000)
        vehicle_flags &= ~VEHF_UNKNOWN_1;
}

// The vehicle's update after the physics step: the sounds, the wheels' vibration, the doors, windows, lights and
// moving parts, and the collisions' places. The result is what C_car::Update acts on: 2 makes the car inactive,
// 0 takes it away
// FUNCTION: GAME 0x4e0a70
int C_Vehicle::Update(uint time)
{
    int i;
    if (unknown_1fa8)
        engine_on = unknown_1fa9;
    if (!time)
        time = 1;
    float dt = (float)time * 0.001f;
    if (velocity.y < -85.0f)
        return 0;
    model_frame->Update();
    scene->SetFrameSectorPos(model_frame, world_pos);
    if (sounds_enabled) {
        HornSnd(horn);
        SirenSnd(siren);
        SkidSnd(dt);
        EnvironmentalSnd();
        unknown_14 += time;
        for (i = num_wheels; i--; ) {
            uint flags = wheels[i]->flags;
            if ((flags & WHEELF_PUNCTURED) && (flags & WHEELF_COLLISION) &&
                !(flags & (WHEELF_DROPPED_OUT | WHEELF_UNKNOWN_20))) {
                unknown_14 = 0;
                break;
            }
        }
        if (unknown_14 < 1000)
            CrashTyreSnd(true);
        else {
            CrashTyreSnd(false);
            unknown_14 = 1000;
        }
    }
    unknown_b4 += time;
    if (unknown_b4 > 300 && unknown_2e0) {
        unknown_b4 = 0;
        unknown_b0 = scene->GetLightness(world_pos, NULL, 0, NULL);
    }
    if (num_wheels > 0)
        odometer += velocity_dir.Dot(wheels[0]->unknown_58) * unknown_5b4;
    DoDoors(dt);
    DoWindows(dt);
    if (detail_flags & VEHDETAIL_SLAIF) {
        for (i = num_wheels; i--; ) {
            if (wheels[i]->flags & WHEELF_UNKNOWN_10)
                Slaif(i);
            else
                SlaifEnd(i);
        }
    }
    if (vehicle_flags & VEHF_UNKNOWN_1) {
        if (dynamic_colls_on) {
            if (special_dynamic_colls) {
                i = special_colls.size();
                while (i--) {
                    ((I3D_bsphere &)special_colls[i].bsphere).pos = model_pos;
                    if (special_coll_settings[i].on)
                        gifCollision.DynUpdate(&special_colls[i]);
                }
            }
            else {
                ((I3D_bsphere &)dyn_coll.bsphere).pos = model_pos;
                gifCollision.DynUpdate(&dyn_coll);
            }
        }
        if (unknown_1fac) {
            ((I3D_bsphere &)unknown_274.bsphere).pos = model_pos;
            gifCollision.DynUpdate(&unknown_274);
        }
        for (i = num_wheels; i--; ) {
            S_wheel *w = wheels[i];
            if (!(w->flags & WHEELF_DROPPED_OUT)) {
                if (unknown_2c != 0.0f) {
                    float limit = w->unknown_1b8.y + w->unknown_1b8.x;
                    if (unknown_13d) {
                        if (w->unknown_1c8 > limit) {
                            w->unknown_1b8.z = 0.0f;
                            if (limit > 0.0f) {
                                if ((float)(w->unknown_1c8 - floor(w->unknown_1c8 / limit) * limit) >= w->unknown_1b8.x)
                                    w->unknown_1b8.z = w->unknown_1c4;
                            }
                            w->unknown_1c8 = 0.0f;
                            w->unknown_1b8.x = ((rand() % 100) * 0.01f) * (w->unknown_1a8 - w->unknown_1a4) +
                                    w->unknown_1a4;
                            w->unknown_1b8.y = ((rand() % 100) * 0.01f) * (w->unknown_1b0 - w->unknown_1ac) +
                                    w->unknown_1ac;
                            w->unknown_1c4 = ((rand() % 200 - 100) * 0.01f) * w->unknown_1b4;
                            float half = w->unknown_1b4 * 0.5f;
                            if (fabs(w->unknown_1c4) < half) {
                                if (w->unknown_1c4 > 0.0f)
                                    w->unknown_1c4 = half;
                                else
                                    w->unknown_1c4 = -half;
                            }
                        }
                        else if (w->unknown_1c8 >= w->unknown_1b8.x)
                            w->unknown_1b8.z = w->unknown_1c4;
                    }
                    else {
                        if (w->unknown_1c8 > limit) {
                            w->unknown_1b8.z = 0.0f;
                            if (limit > 0.0f) {
                                if ((float)(w->unknown_1c8 - floor(w->unknown_1c8 / limit) * limit) >= w->unknown_1b8.x)
                                    w->unknown_1b8.z = w->unknown_1c4;
                            }
                            w->unknown_1c8 = 0.0f;
                            int mi = s_material_conv_tbl[w->material];
                            w->unknown_1b8.x = ((rand() % 100) * 0.01f) *
                                    (v_materials[mi].unknown_08 - v_materials[mi].unknown_04) +
                                             v_materials[mi].unknown_04;
                            int mi2 = s_material_conv_tbl[w->material];
                            w->unknown_1b8.y = ((rand() % 100) * 0.01f) *
                                    (v_materials[mi2].unknown_10 - v_materials[mi2].unknown_0c) +
                                             v_materials[mi2].unknown_0c;
                            w->unknown_1c4 = ((rand() % 200 - 100) * 0.01f) *
                                    v_materials[s_material_conv_tbl[w->material]].unknown_14;
                            float half = v_materials[s_material_conv_tbl[w->material]].unknown_14 * 0.5f;
                            if (fabs(w->unknown_1c4) < half) {
                                if (w->unknown_1c4 > 0.0f)
                                    w->unknown_1c4 = half;
                                else
                                    w->unknown_1c4 = -half;
                            }
                        }
                        else if (w->unknown_1c8 >= w->unknown_1b8.x)
                            w->unknown_1b8.z = w->unknown_1c4;
                    }
                }
            }
            else
                detail_flags |= VEHDETAIL_BODY_COLLS;
        }
    }
    if (control_mode == 0)
        UpdateSteeringWheels(dt);
    else if (control_mode == 2) {
        for (i = num_wheels; i--; ) {
            S_wheel *w = wheels[i];
            if (w->flags & WHEELF_UNKNOWN_1) {
                S_quat q;
                q.Make(S_vector(0.0f, 1.0f, 0.0f), 0.0f);
                wheels[i]->parent->SetRot(q);
            }
        }
    }
    DoLights(dt);
    if (detail_flags & VEHDETAIL_ROTATION_WHEELS)
        UpdateRotationWheels(dt);
    if (unknown_2e0) {
        if (steering_wheel && (detail_flags & VEHDETAIL_STEERING_WHEEL))
            steering_wheel->SetDir(steering_wheel_dir, steer / steer_max * 1.57f);
        UpdateWheelParticles(time);
        UpdateExhaustParticles(time);
        UpdateAxis();
        UpdateStrips(dt);
    }
    else if (detail_flags != old_detail_flags)
        UpdateAxis();
    bool idle = UpdateMotorParticles(time);
    force_sum.Zero();
    torque_sum.Zero();
    unknown_140 = 0;
    unknown_550 = false;
    if (unknown_f8 & VEHDAMAGEF_UNKNOWN_2) {
        for (i = deform_zones.size(); i--; )
            deform_zones[i].flags &= ~DEFZONEF_DAMAGED;
        for (i = num_wheels; i--; ) {
            S_wheel *w = wheels[i];
            if (w->flags & WHEELF_UNKNOWN_10000000) {
                if (w->unknown_18c < w->unknown_1a0)
                    w->unknown_188 = (1.0f - w->unknown_18c / w->unknown_1a0) * w->unknown_184;
            }
            wheels[i]->flags &= ~WHEELF_UNKNOWN_10000000;
        }
        unknown_f8 &= ~VEHDAMAGEF_UNKNOWN_2;
    }
    unknown_f8 &= ~(VEHDAMAGEF_UNKNOWN_4 | VEHDAMAGEF_UNKNOWN_8);
    for (i = seats.size(); i--; ) {
        S_DOOR *d = seats[i].door;
        if (d && (d->flags & 2)) {
            idle = false;
            break;
        }
    }
    unknown_ac = model_frame->GetParent();
    if (idle && (lights & (VLIGHT_LIGHT | VLIGHT_INDICATOR_L | VLIGHT_INDICATOR_R)))
        idle = false;
    old_detail_flags = detail_flags;
    if (unknown_28) {
        unknown_1a8 = 0;
        unknown_4 = 0;
        vehicle_flags |= VEHF_UNKNOWN_1 | VEHF_UNKNOWN_2000000;
    }
    else
        vehicle_flags &= ~VEHF_UNKNOWN_2000000;
    if (!(vehicle_flags & VEHF_UNKNOWN_1) && idle && !has_driver && !engine_on) {
        if (!wake_request)
            return 2;
    }
    else if (!wake_request) {
        if (!(brake_value > 0.9f && unknown_540 > 0.0f))
            goto done;
    }
    if (!(detail_flags & VEHDETAIL_DAMAGE) || unknown_1ec > 0.0f) {
        if (engine_on && auto_gearing && gear && (unknown_394 || unknown_99) && wanted_gear > 0) {
            float r = speed / unknown_5ac * gear_ratios[gear];
            if (num_gears > 1 && r < unknown_508[1])
                SetGear(1);
            else if (num_gears > 2 && r < unknown_508[2])
                SetGear(2);
        }
    }
done:
    wake_request = false;
    unknown_28 = false;
    unknown_3c = false;
    return 1;
}

// PS2 name: the engine's force, the throttle's step first. Returns the engine's moment while it runs
// FUNCTION: GAME 0x4e15b0
float C_Vehicle::MotorForce(float a, float b)
{
    int g = gear + 1;
    if (b < unknown_24)
        b = unknown_24;
    vehicle_flags &= ~VEHF_UNKNOWN_4;
    if (engine_on) {
        float moment = ComputeMoment(rotations, b * unknown_1b0);
        float t = 0.0f;
        if (moment > unknown_63c) {
            if (moment > unknown_63c)
                t = 1.0f;
            else
                t = (moment - unknown_63c) / (unknown_640 - unknown_63c);
        }
        float step = a * unknown_644;
        if (t > unknown_4a0 + step)
            unknown_4a0 += step;
        else {
            step = a * unknown_648;
            if (t < unknown_4a0 - step)
                unknown_4a0 -= step;
            else
                unknown_4a0 = t;
        }
        if (unknown_4a0 > 1.0f)
            unknown_4a0 = 1.0f;
        else if (unknown_4a0 < 0.0f)
            unknown_4a0 = 0.0f;
        moment *= gear_ratios[g - 1];
        if (speed > speed_limit)
            moment = -1.0f;
        if (rotations > max_rotations)
            moment = -1.0f;
        if (moment <= 0.0f) {
            if (unknown_5dc > 0.9f && gear && speed < 0.5f)
                vehicle_flags |= VEHF_UNKNOWN_4;
        }
        return moment;
    }
    a = 0.0f;
    if (velocity.Magnitude() < 0.5f && gear)
        vehicle_flags |= VEHF_UNKNOWN_4;
    return a;
}

// The moment the engine gives at rpm revolutions and the throttle (PS2 ComputeMoment: a curve through the points
// 0x474 to 0x480 at the revolutions 0x5ec, 0x484, 0x488, 0x48c and the highest, plus a braking part)
// FUNCTION: GAME 0x4e1830
float C_Vehicle::ComputeMoment(float rpm, float throttle)
{
    float r = rpm;
    if (r < min_rotations)
        r = min_rotations;
    float moment;
    if (r <= unknown_484) {
        if (unknown_478 >= unknown_474)
            moment = (unknown_478 - unknown_474) * ((r - min_rotations) / (unknown_484 - min_rotations)) + unknown_474;
        else
            moment = unknown_474 - (unknown_474 - unknown_478) * ((r - min_rotations) / (unknown_484 - min_rotations));
    }
    else if (r > unknown_484 && r <= unknown_488)
        moment = unknown_478;
    else if (r > unknown_488 && r <= unknown_48c) {
        if (unknown_47c >= unknown_478)
            moment = (unknown_47c - unknown_478) * ((r - unknown_488) / (unknown_48c - unknown_488)) + unknown_478;
        else
            moment = unknown_478 - (unknown_478 - unknown_47c) * ((r - unknown_488) / (unknown_48c - unknown_488));
    }
    else {
        if (unknown_480 >= unknown_47c)
            moment = (unknown_480 - unknown_47c) * ((r - unknown_48c) / (max_rotations - unknown_48c)) + unknown_47c;
        else
            moment = unknown_47c - (unknown_47c - unknown_480) * ((r - unknown_48c) / (max_rotations - unknown_48c));
    }
    float braking = rpm / max_rotations * unknown_5bc;
    float result = (moment + braking) * throttle - braking;
    return result;
}

// PS2 name (PS2's takes three floats): the engine's revolutions follow the wheels' through the clutch, and the
// clutch moves to the wanted gear and back
// FUNCTION: GAME 0x4e19d0
void C_Vehicle::MotorRot(float a, float b)
{
    // GLOBAL: GAME 0x634cd4
    static bool rot_above;
    float max_change = unknown_5d0 * unknown_44 * unknown_5dc;
    float inv = 1.0f / gear_ratios[gear];
    float change = inv * unknown_554;
    float target = (gear_ratios[gear] * speed) / unknown_5ac;
    float w = inv * b;
    if (change > max_change)
        change = max_change;
    bool within = false;
    if (change > fabs(w))
        within = true;
    bool changed = false;
    if (control_mode != 0 && control_mode != 2) {
        if (control_mode != 1)
            goto done;
    }
    else {
        if ((velocity_angle > 1.5707964f && gear > 0) || (velocity_angle < 1.5707964f && gear < 0 && speed > 0.0001f)) {
            w -= change;
            goto done;
        }
        if (gear == 0)
            goto done;
    }
    if (rotations > target) {
        w -= change;
        rot_above = true;
        changed = true;
    }
    if (rotations < target) {
        w += change;
        changed = true;
        rot_above = false;
    }
done:
    float new_rotations = rotations + w * a / (unknown_41c * 6.283185f);
    rotations = new_rotations;
    if (changed && (!(unknown_5e8 & 4) || within)) {
        if (rot_above) {
            float low = target - 0.1f;
            if (new_rotations < low)
                rotations = low;
        }
        else {
            float high = target + 0.1f;
            if (new_rotations > high)
                rotations = high;
        }
    }
    if (rotations > max_rotations)
        rotations = max_rotations;
    if (rotations < 0.0f)
        rotations = 0.0f;
    if (unknown_5e8 & 2) {
        unknown_5dc = unknown_5dc - a * unknown_5d8;
        if (unknown_5dc <= 0.0f) {
            unknown_5dc = 0.0f;
            unknown_5e8 = (unknown_5e8 & ~2) | 1;
            if (sounds_enabled)
                GearSnd();
            gear = wanted_gear;
        }
    }
    else if (unknown_5e8 & 1) {
        unknown_5dc = unknown_5dc + a * unknown_5d4;
        if (unknown_5dc > unknown_5e4) {
            unknown_5dc = unknown_5e4;
            unknown_5e8 &= ~3;
        }
        else if (unknown_5dc > 1.0f) {
            unknown_5e8 &= ~3;
            unknown_5dc = 1.0f;
        }
    }
    else if (!(unknown_5e8 & 0x24))
        unknown_5dc = unknown_5e4;
    else if (unknown_5e4 < unknown_5dc)
        unknown_5dc = unknown_5e4;
}

// PS2 name: one step of the engine and the movement, split into steps of at most cut_time (the PC's takes the
// forces' scale for Move's last two parameters)
// FUNCTION: GAME 0x4e1ce0
bool C_Vehicle::Engine(float dt, float a, float b)
{
    float drag_x, drag_y, drag_z;
    if (speed > 0.0f) {
        float sq = speed * speed;
        drag_x = unknown_53c * unknown_538 * sq * 0.65f;
        drag_y = unknown_3d4 * unknown_3d0 * sq * 0.65f;
        drag_z = unknown_3dc * unknown_3d8 * sq * 0.65f;
    }
    else {
        drag_x = 0.0f;
        drag_y = 0.0f;
        drag_z = 0.0f;
    }
    if (brake_value == 0.0f)
        unknown_3cc = 0.0f;
    S_vector dir = unknown_c3c;
    unknown_5b4 = 0.0f;
    unknown_de8 = model_matrix;
    unknown_e28 = inv_model_matrix;
    unknown_68 = model_pos;
    unknown_74 = unknown_c3c;
    unknown_80 = up;
    unknown_8c = unknown_c48;
    if (dt > cut_time) {
        unknown_64 = (int)(dt / cut_time) + 1;
        unknown_66 = 0;
        float step = dt / unknown_64;
        for (int i = 0; i < unknown_64; i++)
            Move(step, drag_x, drag_y, drag_z, a, b);
    }
    else {
        unknown_64 = 1;
        unknown_66 = 0;
        Move(dt, drag_x, drag_y, drag_z, a, b);
    }
    for (int n = num_wheels; n--; ) {
        S_wheel *w = wheels[n];
        w->unknown_1c8 = w->unknown_1c8 + unknown_5b4;
    }
    dir = up.Cross(dir).Cross(up);
    float angle = dir.AngleTo(unknown_c3c);
    unknown_350 = angle;
    if (angle > 0.0f)
        unknown_350 = unknown_5b4 / angle;
    if (unknown_350 > 0.0f && unknown_350 < unknown_354) {
        int i;
        for (i = num_wheels; i--; ) {
            if ((wheels[i]->flags & WHEELF_UNKNOWN_10) || (wheels[i]->flags & WHEELF_UNKNOWN_80))
                goto skip;
        }
        unknown_354 = unknown_350;
    }
skip:
    if (steer != 0.0f && speed < 2.0f && fabs(unknown_350) < 0.001f)
        unknown_350 = unknown_354;
    if (steer < 0.0f)
        unknown_350 = -unknown_350;
    time_step = dt;
    return true;
}

// One step of the vehicle's motion (PS2 name; a the time step, b the drag, c and d the down forces, e and f the drive's
// two halves, Engine's): the wheels' grip limits and drive, the down forces, the drag and the speed limiter's brake,
// then each wheel's forces within its friction ellipse summed into the force and torque, the hold at a standstill, the
// integration of the velocities and of the model's place, the body's collisions (BodyCollision, the step taken back
// on a hit), the matrices, the steering towards a target, the wheels' collisions and the engine's revolutions
// FUNCTION: GAME 0x4e2090
bool C_Vehicle::Move(float a, float b, float c, float d, float e, float f)
{
    float zero_2c = 0.0f;
    S_vector zero_104(0.0f, 0.0f, 0.0f);
    S_vector down = -up;
    unknown_66++;
    S_vector force(0.0f, 0.0f, 0.0f);
    S_vector torque(0.0f, 0.0f, 0.0f);
    bool odd = false;
    float drive_speed = rotations / gear_ratios[gear] * unknown_5ac;
    float sum_a = 0.0f;
    float sum_b = 0.0f;
    int i = num_wheels;
    if (i != 0)
    {
        do
        {
            S_wheel *w = wheels[--i];
            if ((w->flags & WHEELF_COLLISION) && !(w->flags & WHEELF_DROPPED_OUT))
            {
                if (w->tyre == 0)
                {
                    if (w->flags & WHEELF_PUNCTURED)
                    {
                        if (w->flags & WHEELF_UNKNOWN_80)
                        {
                            float t;
                            if (speed + w->unknown_c4 < drive_speed)
                                t = 1.0f;
                            else
                            {
                                t = (drive_speed - speed) / w->unknown_c4;
                                if (t < 0.0f)
                                    t = 0.0f;
                            }
                            if (t > w->unknown_c8)
                                w->unknown_c8 += a * w->unknown_cc;
                            if (t < w->unknown_c8)
                                w->unknown_c8 = t;
                            w->unknown_a0 = (w->unknown_f8 - w->unknown_f4 * w->unknown_c8) * w->unknown_90;
                            w->unknown_a4 = (w->unknown_100 - w->unknown_fc * w->unknown_c8) * w->unknown_90;
                        }
                        else
                        {
                            w->unknown_a0 = w->unknown_f8 * w->unknown_90;
                            w->unknown_a4 = w->unknown_100 * w->unknown_90;
                        }
                        if ((w->flags & 0x100) || (w->flags & WHEELF_UNKNOWN_20))
                        {
                            w->unknown_a0 *= w->unknown_ec;
                            w->unknown_a4 *= w->unknown_ec;
                        }
                    }
                    else
                    {
                        if (w->flags & WHEELF_UNKNOWN_80)
                        {
                            float t;
                            if (speed + w->unknown_c4 < drive_speed)
                                t = 1.0f;
                            else
                            {
                                t = (drive_speed - speed) / w->unknown_c4;
                                if (t < 0.0f)
                                    t = 0.0f;
                            }
                            if (t > w->unknown_c8)
                                w->unknown_c8 += a * w->unknown_cc;
                            if (t < w->unknown_c8)
                                w->unknown_c8 = t;
                            w->unknown_a0 = (w->unknown_d4 - w->unknown_d0 * w->unknown_c8) * w->unknown_90;
                            w->unknown_a4 = (w->unknown_dc - w->unknown_d8 * w->unknown_c8) * w->unknown_90;
                        }
                        else
                        {
                            w->unknown_a0 = w->unknown_d4 * w->unknown_90;
                            w->unknown_a4 = w->unknown_dc * w->unknown_90;
                        }
                        if ((w->flags & 0x100) || (w->flags & WHEELF_UNKNOWN_20))
                        {
                            w->unknown_a0 *= w->unknown_c0;
                            w->unknown_a4 *= w->unknown_c0;
                        }
                    }
                }
                else
                {
                    if (w->flags & WHEELF_PUNCTURED)
                    {
                        if (w->flags & WHEELF_UNKNOWN_80)
                        {
                            float t;
                            if (speed + w->unknown_c4 < drive_speed)
                                t = 1.0f;
                            else
                            {
                                t = (drive_speed - speed) / w->unknown_c4;
                                if (t < 0.0f)
                                    t = 0.0f;
                            }
                            if (t > w->unknown_c8)
                                w->unknown_c8 += a * w->unknown_cc;
                            if (t < w->unknown_c8)
                                w->unknown_c8 = t;
                            w->unknown_a0 = ((*v_tyre[w->tyre].surfaces)[w->surface].curve[1].max_1 -
                                             (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].range_1 * w->unknown_c8) *
                                            w->unknown_90;
                            w->unknown_a4 = ((*v_tyre[w->tyre].surfaces)[w->surface].curve[1].max_2 -
                                             (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].range_2 * w->unknown_c8) *
                                            w->unknown_90;
                        }
                        else
                        {
                            w->unknown_a0 = (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].max_1 * w->unknown_90;
                            w->unknown_a4 = (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].max_2 * w->unknown_90;
                        }
                        if ((w->flags & 0x100) || (w->flags & WHEELF_UNKNOWN_20))
                        {
                            w->unknown_a0 *= (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].unknown_08;
                            w->unknown_a4 *= (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].unknown_08;
                        }
                    }
                    else
                    {
                        if (w->flags & WHEELF_UNKNOWN_80)
                        {
                            float t;
                            if (speed + w->unknown_c4 < drive_speed)
                                t = 1.0f;
                            else
                            {
                                t = (drive_speed - speed) / w->unknown_c4;
                                if (t < 0.0f)
                                    t = 0.0f;
                            }
                            if (t > w->unknown_c8)
                                w->unknown_c8 += a * w->unknown_cc;
                            if (t < w->unknown_c8)
                                w->unknown_c8 = t;
                            w->unknown_a0 = ((*v_tyre[w->tyre].surfaces)[w->surface].curve[0].max_1 -
                                             (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].range_1 * w->unknown_c8) *
                                            w->unknown_90;
                            w->unknown_a4 = ((*v_tyre[w->tyre].surfaces)[w->surface].curve[0].max_2 -
                                             (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].range_2 * w->unknown_c8) *
                                            w->unknown_90;
                        }
                        else
                        {
                            w->unknown_a0 = (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].max_1 * w->unknown_90;
                            w->unknown_a4 = (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].max_2 * w->unknown_90;
                        }
                        if ((w->flags & 0x100) || (w->flags & WHEELF_UNKNOWN_20))
                        {
                            w->unknown_a0 *= (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].unknown_08;
                            w->unknown_a4 *= (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].unknown_08;
                        }
                    }
                }
                w->unknown_a0 += unknown_40;
                w->unknown_a4 += unknown_40;
                w->unknown_34 = w->unknown_40 * w->unknown_90;
                float dot = up.Dot(w->unknown_40);
                if (dot < 0.5f)
                    dot = 0.5f;
                w->unknown_34 *= 1.0f / dot;
                if (w->tyre == 0)
                {
                    if (w->flags & WHEELF_PUNCTURED)
                    {
                        w->unknown_a0 = Min(w->unknown_a0, w->unknown_e4);
                        w->unknown_a4 = Min(w->unknown_a4, w->unknown_e4);
                    }
                    else
                    {
                        w->unknown_a0 = Min(w->unknown_a0, w->unknown_b8);
                        w->unknown_a4 = Min(w->unknown_a4, w->unknown_b8);
                    }
                }
                else
                {
                    if (w->flags & WHEELF_PUNCTURED)
                    {
                        w->unknown_a0 = Min(w->unknown_a0, (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].unknown_00);
                        w->unknown_a4 = Min(w->unknown_a4, (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].unknown_00);
                    }
                    else
                    {
                        w->unknown_a0 = Min(w->unknown_a0, (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].unknown_00);
                        w->unknown_a4 = Min(w->unknown_a4, (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].unknown_00);
                    }
                }
                if (w->flags & (WHEELF_DRIVE | WHEELF_UNKNOWN_200))
                {
                    if (odd)
                        sum_b += w->unknown_a0;
                    else
                        sum_a += w->unknown_a0;
                }
            }
            else
            {
                w->unknown_a0 = 0.0f;
                w->unknown_a4 = 0.0f;
                w->unknown_34.x = 0.0f;
                w->unknown_34.y = 0.0f;
                w->unknown_34.z = 0.0f;
                w->unknown_108 = 0.0f;
            }
            odd = !odd;
        } while (i != 0);
    }
    if (detail_flags & VEHDETAIL_UNKNOWN_8)
    {
        S_vector pos_1;
        pos_1 = unknown_3e0 * model_matrix;
        force = down * c;
        torque = force.Cross(pos_1 - world_pos);
        S_vector pos_2;
        pos_2 = unknown_3ec * model_matrix;
        S_vector push_2 = down * d;
        force += push_2;
        torque += push_2.Cross(pos_2 - world_pos);
    }
    float neg_b = -b;
    S_vector zero_50(0.0f, 0.0f, 0.0f);
    S_vector drag(velocity_dir.x * neg_b, velocity_dir.y * neg_b, velocity_dir.z * neg_b);
    float e2 = e;
    force += drag;
    float max_drive = gear_ratios[gear] * unknown_5dc * unknown_5d0 * unknown_44 * 0.5f;
    if (fabs(e) > max_drive)
    {
        if (e < 0.0f)
            e2 = -max_drive;
        else
            e2 = max_drive;
    }
    if (control_mode != 0 && control_mode != 2)
    {
        if (drive_speed < speed)
        {
            if (velocity_angle < 1.5707964f)
                e2 = -max_drive;
            else
                e2 = max_drive;
        }
    }
    else
    {
        if (fabs(drive_speed - speed) > 2.0)
        {
            if (drive_speed > speed)
                e2 = max_drive;
            else
                e2 = -max_drive;
        }
        if ((velocity_angle < 1.5707964f && gear < 0) || (velocity_angle > 1.5707964f && gear > 0))
            e2 = max_drive;
    }
    if (control_mode == 0 && !unknown_99 && unknown_42c != 0.0f)
        e2 = e2 / (unknown_42c * 0.5f);
    float f2 = f;
    if (fabs(f) > max_drive)
    {
        if (f < 0.0f)
            f2 = -max_drive;
        else
            f2 = max_drive;
    }
    if (control_mode != 0 && control_mode != 2)
    {
        if (drive_speed < speed)
        {
            if (velocity_angle < 1.5707964f)
                f2 = -max_drive;
            else
                f2 = max_drive;
        }
    }
    else
    {
        if (fabs(drive_speed - speed) > 2.0)
        {
            if (drive_speed > speed)
                f2 = max_drive;
            else
                f2 = -max_drive;
        }
        if ((velocity_angle < 1.5707964f && gear < 0) || (velocity_angle > 1.5707964f && gear > 0))
            f2 = max_drive;
    }
    if (control_mode == 0 && !unknown_99 && unknown_42c != 0.0f)
        f2 = f2 / (unknown_42c * 0.5f);
    bool saved_228 = unknown_228;
    float saved_brake = brake_value;
    unknown_554 = 0.0f;
    if (speed > speed_limit && speed_limit + 2.8f > speed)
    {
        unknown_228 = true;
        brake_value = 1.0f;
    }
    S_matrix inv = inv_model_matrix;
    unknown_148 = 0.0f;
    unknown_144 = 0.0f;
    S_vector zero_194(0.0f, 0.0f, 0.0f);
    S_vector local_angvel = angular_velocity * inv;
    S_vector dir;
    float len;
    S_vector v88;
    S_vector step;
    int j;
    float sum_up = 0.0f;
    unknown_394 = false;
    bool moved = false;
    odd = false;
    i = num_wheels;
    if (i != 0) {
        do {
        S_wheel *w = wheels[--i];
        w->flags &= ~(WHEELF_UNKNOWN_100 | WHEELF_UNKNOWN_80 | WHEELF_UNKNOWN_20 | WHEELF_UNKNOWN_10);
        if ((w->flags & WHEELF_COLLISION) && !(w->flags & WHEELF_DROPPED_OUT)) {
            moved = true;
            float d = w->unknown_4c.Dot(w->unknown_58);
            dir = w->unknown_58 * d - w->unknown_4c;
            if (unknown_434 < 0.001f || !(w->flags & WHEELF_UNKNOWN_4)) {
                w->unknown_108 = (float)sin(w->unknown_58.AngleTo(w->unknown_4c));
                if (dir.Magnitude() > 1.0f) {
                    if (w->unknown_108 > w->unknown_170 && w->unknown_4c.Square() > 0.0001f)
                        w->flags |= WHEELF_UNKNOWN_10;
                    if (w->unknown_108 > 0.6f && w->unknown_4c.Square() > 225.0f)
                        w->flags |= WHEELF_UNKNOWN_100;
                    dir.Normalize();
                }
                if (w->tyre == 0) {
                    if (w->flags & WHEELF_PUNCTURED) {
                        if (w->unknown_108 < w->unknown_e8)
                            dir *= w->unknown_108 / w->unknown_e8;
                    } else {
                        if (w->unknown_108 < w->unknown_bc)
                            dir *= w->unknown_108 / w->unknown_bc;
                    }
                } else {
                    float *p;
                    if (w->flags & WHEELF_PUNCTURED)
                        p = &(*v_tyre[w->tyre].surfaces)[w->surface].curve[1].angle;
                    else
                        p = &(*v_tyre[w->tyre].surfaces)[w->surface].curve[0].angle;
                    if (w->unknown_108 < *p)
                        dir *= w->unknown_108 / *p;
                }
            }
            dir *= w->unknown_a4;
            len = dir.Magnitude();
            S_vector t = w->unknown_58;
            float f;
            if (w->tyre == 0)
                f = (w->flags & WHEELF_PUNCTURED) ? w->unknown_104 : w->unknown_e0;
            else if (w->flags & WHEELF_PUNCTURED)
                f = (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].unknown_28;
            else
                f = (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].unknown_28;
            f = f / w->radius * w->unknown_90;
            if (w->flags & WHEELF_UNKNOWN_10000)
                f = -f;
            dir += t * f;
            if (unknown_434 > 0.0f && (w->flags & WHEELF_UNKNOWN_4)) {
                if (unknown_bc) {
                    dir = w->unknown_4c * -w->unknown_a0;
                    w->flags |= WHEELF_UNKNOWN_20;
                } else {
                    if (unknown_434 > w->unknown_a0)
                        w->flags |= WHEELF_UNKNOWN_20;
                    if (w->flags & WHEELF_UNKNOWN_10000)
                        dir += w->unknown_58 * -unknown_434;
                    else
                        dir += w->unknown_58 * unknown_434;
                }
                if (w->unknown_4c.Square() > 1.0f && (w->flags & WHEELF_UNKNOWN_20))
                    w->flags |= WHEELF_UNKNOWN_10;
            }
            float brake_tmp = brake_value;
            bool released = false;
            if (unknown_229) {
                if (local_angvel.y > 0.0f) {
                    if (i == 1) {
                        S_wheel *o = wheels[num_wheels - 2];
                        if (o->unknown_bc + 0.017453279f < o->unknown_108) {
                            dir.Zero();
                            brake_value = 1.0f;
                            released = true;
                        }
                    }
                } else if (i == 0) {
                    S_wheel *o = wheels[num_wheels - 1];
                    if (o->unknown_bc + 0.017453279f < o->unknown_108) {
                        dir.Zero();
                        brake_value = 1.0f;
                        released = true;
                    }
                }
            }
            if (released || brake_value > 0.0f) {
                float scale = w->unknown_118 * brake_value;
                if (unknown_228 || released) {
                    float v = w->unknown_a0 - dir.Magnitude() * 0.7f;
                    if (v < 0.0f)
                        v = 0.0f;
                    if (scale > v)
                        scale = v;
                }
                if (scale > w->unknown_a0 || ((unknown_5e8 & 0x30) && speed < 0.7f)) {
                    w->flags |= WHEELF_UNKNOWN_20;
                    if (w->unknown_4c.Square() > 1.0f)
                        w->flags |= WHEELF_UNKNOWN_10;
                    dir = w->unknown_4c * -w->unknown_a0;
                } else {
                    if (w->flags & WHEELF_UNKNOWN_10000)
                        dir += w->unknown_58 * -scale;
                    else
                        dir += w->unknown_58 * scale;
                }
            }
            brake_value = brake_tmp;
            if ((w->flags & (WHEELF_DRIVE | WHEELF_UNKNOWN_200)) && gear != 0) {
                if (((vehicle_flags & VEHF_UNKNOWN_4) && power_forward == 0.0f && power_reverse == 0.0f) ||
                    !engine_on) {
                    dir = w->unknown_4c * -w->unknown_a0;
                } else {
                    float f;
                    if (!unknown_99) {
                        if (odd)
                            f = e2 / w->radius;
                        else
                            f = f2 / w->radius;
                    } else {
                        if (odd)
                            f = e2 * w->unknown_a0 / (sum_b * w->radius);
                        else
                            f = f2 * w->unknown_a0 / (sum_a * w->radius);
                    }
                    if (gear >= unknown_224) {
                        float a = w->unknown_a4 * w->unknown_a4;
                        float b = w->unknown_a0 * w->unknown_a0;
                        float g = (float)sqrt((b * a - b * len * len) / a);
                        if (f > g)
                            f = g;
                    }
                    if (fabs(drive_speed - speed) > 2.0) {
                        if (fabs(f) > w->unknown_a0) {
                            if (w->unknown_4c.Square() > 0.1f)
                                w->flags |= WHEELF_UNKNOWN_10;
                            w->flags |= WHEELF_UNKNOWN_80;
                            unknown_550 = true;
                        }
                    }
                    if (control_mode == 0 || control_mode == 2) {
                        if (gear > 0) {
                            if (velocity_angle < PI / 2.0f)
                                dir += w->unknown_58 * f;
                            else
                                dir += w->unknown_58 * (float)fabs(f);
                        } else if (gear < 0) {
                            if (velocity_angle > PI / 2.0f)
                                dir += w->unknown_58 * -f;
                            else
                                dir += w->unknown_58 * -(float)fabs(f);
                        }
                    } else {
                        dir += w->unknown_58 * f;
                    }
                    sum_up += (float)fabs(f);
                }
            }
            w->unknown_17c = 0.0f;
            w->unknown_180 = 0.0f;
            float tn = (float)tan(dir.AngleTo(w->unknown_58) - PI / 2.0f);
            float px = w->unknown_a0 * w->unknown_a4 / (float)sqrt(w->unknown_a0 * w->unknown_a0 + w->unknown_a4 *
                                                                   w->unknown_a4 * tn * tn);
            float py = px * tn;
            float limit = (float)sqrt(py * py + px * px);
            float mag = dir.Magnitude();
            if (mag > limit) {
                dir.Normalize();
                dir *= limit;
            } else {
                float r = mag / limit;
                px *= r;
                float ang = (float)acos(px / w->unknown_a4);
                w->unknown_17c = (float)sin(ang) * (r * py);
                w->unknown_180 = (float)cos(ang) * px;
            }
            unknown_148 += w->unknown_a0 < w->unknown_118 ? w->unknown_a0 : w->unknown_118;
            unknown_144 += w->unknown_a4;
            w->unknown_7c = dir;
            if (w->flags & (WHEELF_DRIVE | WHEELF_UNKNOWN_200)) {
                unknown_394 = true;
                if (control_mode == 0 || control_mode == 2)
                    unknown_554 += w->unknown_a0 * w->radius;
                else if (control_mode == 1)
                    unknown_554 += (float)fabs(odd ? unknown_540 : unknown_544) * (w->unknown_a0 * w->radius);
            }
            force += w->unknown_34;
            torque += w->unknown_34.Cross(w->unknown_28 - world_pos);
            force += w->unknown_7c;
            torque += w->unknown_7c.Cross(w->world_pos - world_pos);
            zero_50 += w->unknown_40;
        }
        odd = !odd;
        } while (i != 0);
    }
    unknown_228 = saved_228;
    brake_value = saved_brake;
    force += force_sum;
    torque += torque_sum;
    if (speed < 3.0f && moved) {
        len = 0.0f;
        S_matrix im = inv_model_matrix;
        S_vector va(0.0f, 0.0f, 0.0f);
        S_vector vb(0.0f, 0.0f, 0.0f);
        float sum_a0 = 0.0f;
        for (j = num_wheels; j != 0;) {
            S_wheel *w = wheels[--j];
            if ((w->flags & WHEELF_COLLISION) && !(w->flags & WHEELF_DROPPED_OUT)) {
                vb += w->unknown_34;
                sum_a0 += wheels[j]->unknown_a0;
                len += wheels[j]->unknown_a4;
            }
        }
        sum_up = sum_a0 - sum_up;
        vb = vb * im;
        step = weight_force * im;
        step.x += vb.x;
        step.z += vb.z;
        v88.y = 0.0f;
        v88.z = 0.0f;
        if (fabs(step.x) > len)
            step.x = step.x > 0.0f ? len : -len;
        v88.x = -((1.0f - speed * 0.33333334f) * step.x);
        if (gear != 0 && speed < 2.0f && power_forward < 0.3f && power_reverse < 0.3f) {
            for (j = num_wheels; j--;) {
                uint f = wheels[j]->flags;
                if ((f & (WHEELF_DRIVE | WHEELF_UNKNOWN_200)) && (f & WHEELF_COLLISION) && (f & WHEELF_UNKNOWN_10))
                    break;
            }
            if (j < 0) {
                if (fabs(step.z) > sum_up) {
                    if (step.z > 0.0f)
                        step.z = sum_up;
                    else
                        step.z = -sum_up;
                }
                v88.z = -((1.0f - speed * 0.5f) * step.z);
            }
        }
    }
    S_matrix rot = model_matrix;
    rot(3).x = rot(3).y = rot(3).z = 0.0f;
    v88 *= rot;
    force += v88;
    force += weight_force;
    velocity += force * (a / mass);
    velocity_dir = velocity;
    velocity_dir.Normalize();
    if ((vehicle_flags & 4) && unknown_394 && !wake_request) {
        if (f2 + e2 < 0.0f) {
            zero_50.Normalize();
            if (zero_50.Dot(up) > 0.98f) {
                velocity.Zero();
                velocity_dir.Zero();
            }
        }
    }
    S_vector tq = torque;
    tq *= unknown_da8;
    tq.x *= inv_inertia.x;
    tq.y *= inv_inertia.y;
    tq.z *= inv_inertia.z;
    tq *= unknown_d68;
    angular_velocity += tq * a;
    step = S_vector(a * velocity.x, a * velocity.y, a * velocity.z);
    unknown_5b4 += step.Magnitude();
    S_vector old_pos, old_dir, old_up, old_right;
    old_pos = model_pos;
    old_dir = unknown_c3c;
    old_up = up;
    old_right = unknown_c48;
    S_vector w(a * angular_velocity.x, a * angular_velocity.y, a * angular_velocity.z);
    S_vector spin = w * inv;
    S_quat q, t;
    q.Make(unknown_c48, spin.x);
    t.Make(up, spin.y);
    q *= t;
    t.Make(unknown_c3c, spin.z);
    q *= t;
    inv = q.RotationMatrix();
    unknown_c3c *= inv;
    up *= inv;
    S_matrix t_to, t_from;
    t_to.Identity();
    t_from.Identity();
    t_to(3) = world_pos;
    t_from(3) = -world_pos;
    inv = t_from * inv;
    inv = inv * t_to;
    unknown_c48 = up.Cross(unknown_c3c);
    up = unknown_c3c.Cross(unknown_c48);
    unknown_c48.Normalize();
    up.Normalize();
    unknown_c3c.Normalize();
    model_pos *= inv;
    model_pos += step;
    model_frame->SetPos(model_pos);
    model_frame->SetDir1(unknown_c3c, up);
    bool old_48 = unknown_48;
    unknown_48 = false;
    if (detail_flags & VEHDETAIL_BODY_COLLS) {
        bool posed = true;
        S_vector vd4;
        if (detail_flags & VEHDETAIL_UNKNOWN_400) {
            unknown_de8 = model_matrix;
            unknown_e28 = inv_model_matrix;
        } else if (unknown_66 == unknown_64) {
            old_pos = unknown_68;
            old_dir = unknown_74;
            old_up = unknown_80;
            old_right = unknown_8c;
        } else
            posed = false;
        if (posed && (velocity.Magnitude() > 0.1f || angular_velocity.Magnitude() > 0.05f || wake_request || old_48)) {
            zero_50.Zero();
            vd4.Zero();
            unknown_48 = BodyCollision(&body_colls, zero_50, vd4, zero_2c, zero_104, old_up, (int)(a * 1000.0f));
        }
        if (posed && unknown_48) {
            model_pos = old_pos;
            unknown_c3c = old_dir;
            up = old_up;
            unknown_c48 = old_right;
            model_frame->SetPos(model_pos);
            model_frame->SetDir1(unknown_c3c, up);
            S_vector disp2(a * velocity.x, a * velocity.y, a * velocity.z);
            S_vector w2(a * angular_velocity.x, a * angular_velocity.y, a * angular_velocity.z);
            S_matrix rm = unknown_e28;
            S_vector spin2 = w2 * rm;
            S_quat q2, t2;
            q2.Make(unknown_c48, spin2.x);
            t2.Make(up, spin2.y);
            q2 *= t2;
            t2.Make(unknown_c3c, spin2.z);
            q2 *= t2;
            rm = q2.RotationMatrix();
            unknown_c3c *= rm;
            up *= rm;
            S_matrix t_to2, t_from2;
            t_to2.Identity();
            t_from2.Identity();
            t_to2(3) = world_pos;
            t_from2(3) = -world_pos;
            rm = t_from2 * rm;
            rm = rm * t_to2;
            unknown_c48 = up.Cross(unknown_c3c);
            up = unknown_c3c.Cross(unknown_c48);
            unknown_c48.Normalize();
            up.Normalize();
            unknown_c3c.Normalize();
            model_pos *= rm;
            model_pos += disp2;
            bool moved = false;
            if (old_48) {
                if (zero_50.Square() > 0.0025f) {
                    model_pos += zero_50;
                    moved = true;
                }
                if (vd4.Square() > 0.0025f && !moved)
                    model_pos += vd4;
            }
            model_frame->SetPos(model_pos);
            model_frame->SetDir1(unknown_c3c, up);
            if (velocity.Magnitude() < 0.2f && angular_velocity.Magnitude() < 0.08f) {
                velocity.Zero();
                angular_velocity.Zero();
                vehicle_flags |= 2;
            }
        }
    }
    model_matrix = model_frame->GetMatrix();
    inv_model_matrix = model_matrix;
    inv_model_matrix.Inverse(S_matrix(inv_model_matrix));
    unknown_d68 = model_matrix;
    unknown_da8 = inv_model_matrix;
    unknown_d68(3).Zero();
    unknown_da8(3).Zero();
    down = -up;
    world_pos = center_of_mass * model_matrix;
    if (unknown_3c) {
        S_vector to(unknown_30.x - model_pos.x, unknown_30.y - model_pos.y, unknown_30.z - model_pos.z);
        float steer = to.AngleTo(unknown_c3c) / steer_max;
        if (to.Dot(unknown_c48) > 0.0f) {
            if (steer > 1.0f)
                steer = 1.0f;
        } else {
            steer = -steer;
            if (steer < -1.0f)
                steer = -1.0f;
        }
        SetSteer(steer);
        UpdateSteeringWheels(a * 1000.0f);
    }
    unknown_5a4 = 0;
    if (!(velocity.Magnitude() > 0.01f) && !(angular_velocity.Magnitude() > 0.015f) && unknown_394 && !wake_request) {
        velocity_dir = velocity;
        velocity_dir.Normalize();
        speed = velocity.Magnitude();
        S_vector roll_dir = DoWheelsCollision(a, down, true);
        if (roll_dir.Square() > 0.5f) {
            roll_dir.Normalize();
            unknown_5a4 = fabs(roll_dir.Dot(velocity_dir)) * speed;
        } else
            unknown_5a4 = speed;
        if (power_forward < 0.3f) {
            velocity.Zero();
            velocity_dir.Zero();
            speed = 0.0f;
            angular_velocity.Zero();
        }
        vehicle_flags |= 2;
    } else {
        velocity_dir = velocity;
        velocity_dir.Normalize();
        speed = velocity.Magnitude();
        S_vector roll_dir = DoWheelsCollision(a, down, true);
        if (roll_dir.Square() > 0.5f) {
            roll_dir.Normalize();
            unknown_5a4 = fabs(roll_dir.Dot(velocity_dir)) * speed;
        } else
            unknown_5a4 = speed;
    }
    if (control_mode == 0 || control_mode == 2)
        MotorRot(a, e + f);
    else if (control_mode == 1) {
        float x = e;
        if (unknown_540 <= 0.0f)
            x = -x;
        MotorRot(a, x + x);
    }
    velocity_angle = unknown_c3c.AngleTo(velocity);
    return true;
}

// Where the line from a wheel's hub along dir meets the plane of normal n and distance d: false for a line parallel to
// it (the name is ours). A helper the original inlines at each wheel loop's three planes, its nested calls starved
static inline bool RayPlane(const S_vector &from, const S_vector &dir, const S_vector &n, float d, S_vector &p)
{
    float t = dir.Dot(n);
    if (fabs(t) < MRG_ZERO)
        return false;
    t = -((n.Dot(from) + d) / t);
    p = from + dir * t;
    return true;
}

// The wheels on the ground: the vehicle's two rays (from its front and back points, down along gravity) find the
// planes below it, then each wheel finds its contact with its own ray, or at rest with the plane it stood on. The
// contact moves the wheel (its frame follows the suspension) and sets the spring's force; a wheel pressed to its
// suspension's end (settle: Move's, not C_car::UpdateFromRecord's) bumps the vehicle's velocity and angular velocity
// by dvel_sum and dang_sum, and the damage and the sound of a hard stop follow. Returns the sum of the touching
// wheels' rolling directions
// FUNCTION: GAME 0x4e6af0
S_vector C_Vehicle::DoWheelsCollision(float time, const S_vector &gravity, bool settle)
{
    int front_hit = 0;
    int back_hit = 0;
    S_vector result(0.0f, 0.0f, 0.0f);
    bool resting = false;
    S_vector dir, from, p, lp, impuls, nrm, front_normal, back_normal, dvel_sum, dang_sum, r;
    float front_d, back_d;
    int i, count;
    if (num_wheels && !(vehicle_flags & VEHF_UNKNOWN_2000000))
    {
        bool moving = true;
        if (speed < 1.5626f)
        {
            for (i = num_wheels; i--;)
            {
                S_wheel *w = wheels[i];
                if (!(w->flags & WHEELF_DROPPED_OUT) &&
                    (w->unknown_4c.Square() > 1.5625f || w->unknown_70.Square() > 0.0025f))
                    break;
            }
            if (i < 0)
                moving = false;
        }
        if (!moving)
        {
            resting = true;
            for (i = num_wheels; i--;)
            {
                S_wheel *w = wheels[i];
                if (w->flags & WHEELF_DROPPED_OUT)
                    continue;
                if (!(w->flags & WHEELF_COLLISION))
                    continue;
                S_vector n = w->unknown_40;
                float d = -n.Dot(w->unknown_28);
                from = (S_vector(1.0f, 0.0f, 0.0f) * w->cam_offset + w->pos) * model_matrix;
                if ((int)w->flags < 0)
                    dir = gravity * (w->radius_2 + w->unknown_8c + w->unknown_1b8.z);
                else
                    dir = gravity * (w->radius + w->unknown_8c + w->unknown_1b8.z);
                if (!RayPlane(from, dir, n, d, p))
                    continue;
                S_vector diff = p - from;
                if (diff.Square() > dir.Square())
                    continue;
                w->flags |= WHEELF_UNKNOWN_20000000;
                w->unknown_28 = p;
                r = p - from;
                if (w->flags & WHEELF_PUNCTURED)
                    r = up * (w->radius_2 + w->unknown_1b8.z) + r;
                else
                    r = up * (w->radius + w->unknown_1b8.z) + r;
                r = from + r;
                w->unknown_64 += r - w->world_pos;
                w->unknown_70 += r - w->world_pos;
                w->world_pos = r;
            }
        }
        else if (!(detail_flags & VEHDETAIL_UNKNOWN_800))
        {
            dir = gravity * 3.0f;
            from = unknown_4c * model_matrix;
            front_hit = gifCollision.TestLineV(from, dir, &p, &front_normal, wheel_coll_flags, wheel_coll_flags2);
            if (front_hit)
                front_d = -(p.Dot(front_normal));
            from = unknown_58 * model_matrix;
            back_hit = gifCollision.TestLineV(from, dir, &p, &back_normal, wheel_coll_flags, wheel_coll_flags2);
            if (back_hit)
                back_d = -(p.Dot(back_normal));
        }
    }

    for (i = num_wheels; i--;)
    {
        S_wheel *w = wheels[i];
        if (w->flags & WHEELF_DROPPED_OUT)
            continue;
        if (w->flags & WHEELF_UNKNOWN_20000000 && !(vehicle_flags & VEHF_UNKNOWN_2000000))
            continue;
        if ((int)w->flags < 0)
            dir = gravity * (w->radius_2 + w->unknown_8c + w->unknown_1b8.z);
        else
            dir = gravity * (w->radius + w->unknown_8c + w->unknown_1b8.z);
        from = (S_vector(1.0f, 0.0f, 0.0f) * w->cam_offset + w->pos) * model_matrix;
        int hit;
        if (!(detail_flags & VEHDETAIL_UNKNOWN_800) && !resting)
        {
            if (w->pos.z > empty_center_of_mass.z)
            {
                hit = front_hit;
                if (hit)
                {
                    if (!RayPlane(from, dir, front_normal, front_d, p))
                        hit = 0;
                    else
                    {
                        S_vector diff = p - from;
                        if (diff.Square() > dir.Square())
                            hit = 0;
                        else
                            nrm = front_normal;
                    }
                }
            }
            else
            {
                hit = back_hit;
                if (hit)
                {
                    if (!RayPlane(from, dir, back_normal, back_d, p))
                        hit = 0;
                    else
                    {
                        S_vector diff = p - from;
                        if (diff.Square() > dir.Square())
                            hit = 0;
                        else
                            nrm = back_normal;
                    }
                }
            }
        }
        else
            hit = gifCollision.TestLineV(from, dir, &p, &nrm, wheel_coll_flags, wheel_coll_flags2);
        w->unknown_124 = (g_collision_header *)hit;
        if (callback_CFW && hit)
            hit = (int)callback_CFW(callback_context, (const void *)hit, i);
        if (hit && w->unknown_a8 >= 0)
        {
            w->unknown_40 = nrm;
            w->unknown_28 = p;
            r = p - from;
            if ((int)w->flags < 0)
                r = up * (w->radius_2 + w->unknown_1b8.z) + r;
            else
                r = up * (w->radius + w->unknown_1b8.z) + r;
            uint flags = w->flags | WHEELF_COLLISION;
            w->flags = flags;
            int material = ((g_collision_header *)hit)->material;
            if (w->material != material)
            {
                if (w->tyre > 0)
                {
                    int j;
                    for (j = v_tyre[w->tyre].surfaces->size(); j--;)
                    {
                        if ((*v_tyre[w->tyre].surfaces)[j].material == material)
                            break;
                    }
                    w->surface = j;
                }
                w->unknown_1c8 = w->unknown_1b8.y + w->unknown_1b8.x + 1.0f;
            }
            if (w->tyre > 0 && w->surface < 0)
            {
                w->unknown_28 = from + dir + up * w->unknown_1b8.z;
                if ((int)flags < 0)
                    r = up * (w->radius_2 + w->unknown_1b8.z) + dir;
                else
                    r = up * (w->radius + w->unknown_1b8.z) + dir;
                w->flags = flags & ~WHEELF_COLLISION;
            }
            w->material = material;
        }
        else
        {
            uint flags = w->flags;
            w->unknown_28 = from + dir + up * w->unknown_1b8.z;
            if ((int)flags < 0)
                r = up * (w->radius_2 + w->unknown_1b8.z) + dir;
            else
                r = up * (w->radius + w->unknown_1b8.z) + dir;
            w->flags = flags & ~WHEELF_COLLISION;
        }
        r = from + r;
        w->unknown_64 += S_vector(r.x - w->world_pos.x, r.y - w->world_pos.y, r.z - w->world_pos.z);
        w->world_pos = r;
        w->unknown_70.x = w->unknown_70.y = w->unknown_70.z = 0.0f;
    }

    count = 0;
    dvel_sum.Zero();
    dang_sum.Zero();
    for (i = num_wheels; i--;)
    {
        S_wheel *w = wheels[i];
        if (!(w->flags & WHEELF_DROPPED_OUT))
        {
        lp = w->world_pos * inv_model_matrix;
        lp.x = w->pos.x;
        lp.z = w->pos.z;
        if (lp.y > w->pos.y)
            lp.y = w->pos.y;
        w->parent->SetPos(lp);
        float comp = w->pos.y - lp.y;
        float vel = (w->unknown_94 - comp) / time;
        if (comp <= 0.0f && settle)
        {
            comp = 0.0f;
            if (!(w->flags & WHEELF_UNKNOWN_40))
            {
                w->flags |= WHEELF_UNKNOWN_40;
                S_vector vp = velocity;
                S_vector rel = w->unknown_28 - world_pos;
                vp -= angular_velocity.Cross(rel);
                if (vp.Dot(w->unknown_40) < 0.0f)
                {
                    float closing = fabs(vp.Dot(w->unknown_40) * -1.0f);
                    S_vector cr = rel.Cross(w->unknown_40);
                    cr *= unknown_da8;
                    cr *= inv_inertia;
                    cr *= unknown_d68;
                    float inv_mass = 1.0f / mass;
                    float den = cr.Cross(rel).Dot(w->unknown_40) + inv_mass;
                    if (fabs(den) < 1e-6f)
                        den = 1e-6f;
                    float j = closing / den;
                    impuls = S_vector(j * w->unknown_40.x, j * w->unknown_40.y, j * w->unknown_40.z);
                    dvel_sum += impuls * inv_mass;
                    S_vector d;
                    d = rel.Cross(impuls);
                    d *= unknown_da8;
                    d *= inv_inertia;
                    d *= unknown_d68;
                    dang_sum -= d;
                    count++;
                    float force = impuls.Magnitude();
                    if (detail_flags & VEHDETAIL_DEFORM)
                        Deform(w->world_pos, up, 0.2f, force, 0, NULL);
                    if (detail_flags & VEHDETAIL_DAMAGE)
                    {
                        DamageVehicle(force);
                        if (callback_WC)
                            callback_WC(callback_context, impuls, impuls, w->world_pos, 0.2f, vp, NULL, NULL, false);
                    }
                    if (detail_flags & VEHDETAIL_PLAYER && sounds_enabled)
                    {
                        if (impuls.Magnitude() * (1.0f / mass) > 1.4f)
                            WheelSnd();
                    }
                }
            }
        }
        else
            w->flags &= ~WHEELF_UNKNOWN_40;

        if (vel >= 0.0f)
        {
            w->unknown_90 = (w->unknown_8c - comp) * w->unknown_88;
            if (!(w->flags & WHEELF_UNKNOWN_40))
                w->unknown_90 = vel * w->unknown_98 + (w->unknown_8c - comp) * w->unknown_88;
        }
        else
            w->unknown_90 = (w->unknown_8c - comp) * w->unknown_88 + vel * w->unknown_9c;
        if (w->unknown_90 < 0.0f)
            w->flags &= ~WHEELF_COLLISION;
        w->unknown_94 = comp;
        if (w->flags & WHEELF_COLLISION)
        {
            if (w->unknown_124 && w->unknown_124->flags & COLLHF_UNKNOWN_10000)
                unknown_28 = true;
            S_vector rel = w->world_pos - world_pos;
            S_vector vw = velocity - angular_velocity.Cross(rel);
            w->unknown_4c = vw.Cross(w->unknown_40).Cross(w->unknown_40);
            if (w->flags & WHEELF_UNKNOWN_1)
            {
                S_vector axis = w->parent->GetMatrix()(2);
                axis.Normalize();
                w->unknown_58 = up.Cross(axis).Cross(w->unknown_40);
            }
            else
                w->unknown_58 = unknown_c48.Cross(w->unknown_40);
        }
        else
        {
            S_vector rel = w->world_pos - world_pos;
            w->unknown_4c = up.Cross((velocity - angular_velocity.Cross(rel)).Cross(up));
            if (w->flags & WHEELF_UNKNOWN_1)
                w->unknown_58 = w->parent->GetWorldDir();
            else
                w->unknown_58 = unknown_c3c;
        }
        if (w->unknown_188 > 0.0f)
        {
            S_quat q;
            q.Make(up, cosf(w->unknown_114) * w->unknown_188);
            w->unknown_58 *= q.RotationMatrix();
        }
        w->unknown_58.Normalize();
        if (w->unknown_58.Dot(w->unknown_4c) < 0.0f)
            w->flags &= ~WHEELF_UNKNOWN_10000;
        else
            w->flags |= WHEELF_UNKNOWN_10000;
        if (w->flags & WHEELF_COLLISION)
            result += w->unknown_58;
        }
        w->flags &= ~WHEELF_UNKNOWN_20000000;
    }
    if (count)
    {
        velocity += dvel_sum;
        angular_velocity += dang_sum;
    }
    return result;
}

// PS2 S_SORT: a body collision's or an emitor's place in BodyCollision's lists, nearest last
struct S_SORT
{
    int index;                          // 0x0
    float dist;                         // 0x4, the distance from the point ahead less the sphere's radius
};

// BodyCollision's depth of a sphere's centre p below the plane through w with the normal n (the name is ours): the
// original's Dot of w is out of line, a call nested in an inlined helper
static inline float PlaneDistance(const S_vector &n, const S_vector &p, const S_vector &w)
{
    return n.Dot(p) - w.Dot(n);
}

// The vehicle's body collisions (PS2 name and parameters; the PC's first is the list of the body collisions' frames,
// PS2's one frame): each frame's sphere or box is tested against the level and the moving objects, nearest first to the
// point ahead along the velocity, then its emitors' spheres, and each contact that moves against its surface pushes
// the vehicle (an impulse along the normal, the surface's friction, the deformation, the damage, the sounds), and the
// frames under it follow. level_push and actor_push get the longest push out of the level and of the actors, max_force
// the hardest impact and max_dir its impulse; box_pos is the box test's (the names are ours). True where any
// frame was hit.
// FUNCTION: GAME 0x4e8af0
bool C_Vehicle::BodyCollision(std::vector<S_COLBODY_HEAD> *heads, S_vector &level_push, S_vector &actor_push,
                              float &max_force, S_vector &max_dir, S_vector &box_pos, uint time)
{
    bool result = false;
    S_SORT s;
    // Compiler-generated destructor guard for static vectors in this file (tests and sets a bit each,
    // as our PDB names it).
    // GLOBAL: GAME 0x63da0c
    // $S23
    // GLOBAL: GAME 0x63d9fc
    static std::vector<S_SORT> sorted_heads;
    // GLOBAL: GAME 0x63d9ec
    static std::vector<S_SORT> sorted_emitors;
    S_matrix tm = model_frame->GetMatrix();
    for (uint i = heads->size(); i--;)
    {
        S_COLBODY_HEAD &h = (*heads)[i];
        h.unknown_48 = h.pos * unknown_de8;
        h.unknown_30 = h.pos * tm;
        h.unknown_30 -= h.unknown_48;
    }
    S_vector v = velocity;
    v.Normalize();
    v *= 1000.0f;
    v += world_pos;
    v *= inv_model_matrix;
    sorted_heads.clear();
    for (uint hn = heads->size(); hn--;)
    {
        s.index = hn;
        s.dist = (v - (*heads)[hn].pos).Magnitude() - (*heads)[hn].radius;
        int n = sorted_heads.size();
        int k = n;
        while (k--)
        {
            if (s.dist < sorted_heads[k].dist)
                break;
        }
        k++;
        if (k >= n)
            sorted_heads.insert(sorted_heads.end(), s);
        else
            sorted_heads.insert(sorted_heads.begin() + k, s);
    }
    for (uint hi = sorted_heads.size(); hi--;)
    {
        bool deform = false;
        S_COLBODY_HEAD *h = &(*heads)[sorted_heads[hi].index];
        int hit = 0;
        S_vector pos = h->unknown_48;
        if (special_dynamic_colls)
            gifCollision.DynSetNextCollOwnerMult(&special_coll_ptrs[0], special_coll_ptrs.size(), NULL);
        else
            gifCollision.DynSetNextCollOwner(&dyn_coll, NULL);
        if (h->unknown_58)
            deform = gifCollision.TestDBox(h->bbox, unknown_de8, tm, h->unknown_30, box_pos, up, body_coll_flags,
                                           body_coll_flags2);
        else
            hit = gifCollision.TestSphereB(h->unknown_48, h->unknown_30, h->radius, &pos, &col_resp.normal, body_coll_flags,
                                           body_coll_flags2);
        gifCollision.DynSetNextCollOwner(NULL, NULL);
        if (!hit && !deform)
            continue;
        sorted_emitors.clear();
        for (uint en = h->emitors.size(); en--;)
        {
            s.index = en;
            s.dist = (v - h->emitors[en].pos).Magnitude() - h->emitors[en].radius;
            int n = sorted_emitors.size();
            int k = n;
            while (k--)
            {
                if (s.dist < sorted_emitors[k].dist)
                    break;
            }
            k++;
            if (k >= n)
                sorted_emitors.insert(sorted_emitors.end(), s);
            else
                sorted_emitors.insert(sorted_emitors.begin() + k, s);
        }
        for (uint ei = h->emitors.size(); ei--;)
        {
            S_COLBODY_EMITOR *em = &h->emitors[sorted_emitors[ei].index];
            em->unknown_28 = em->pos * unknown_de8;
            em->unknown_10 = em->pos * tm;
            em->unknown_10 -= em->unknown_28;
            if (special_dynamic_colls)
                gifCollision.DynSetNextCollOwnerMult(&special_coll_ptrs[0], special_coll_ptrs.size(), NULL);
            else
                gifCollision.DynSetNextCollOwner(&dyn_coll, NULL);
            g_collision_header *obj = (g_collision_header *)gifCollision.TestSphereB(
                em->unknown_28, em->unknown_10, em->radius, &pos, &col_resp.normal, body_coll_flags, body_coll_flags2);
            gifCollision.DynSetNextCollOwner(NULL, NULL);
            if (callback_CFB)
            {
                if (!obj)
                    continue;
                obj = (g_collision_header *)callback_CFB(callback_context, obj, pos, col_resp.normal);
            }
            if (!obj)
                continue;
            if (obj->flags & COLLHF_UNKNOWN_10000)
                unknown_28 = true;
            uint material = obj->material;
            if (obj->flags & COLLHF_UNKNOWN_40)
                col_resp.owner = obj->owner;
            else
                col_resp.owner = NULL;
            S_vector stop = pos;
            pos = em->unknown_28 + col_resp.normal * -em->radius;
            S_vector r = pos - world_pos;
            S_vector pvel = velocity - angular_velocity.Cross(r);
            if (pvel.Dot(col_resp.normal) < 0.0f)
            {
                deform = true;
                bool af = false;
                S_vector w = stop - col_resp.normal * em->radius;
                S_vector push(0.0f, 0.0f, 0.0f);
                S_vector cc;
                float depth = em->radius - PlaneDistance(col_resp.normal, em->unknown_28, w);
                if (depth > 0.05f)
                    push = col_resp.normal * depth;
                if (col_resp.owner)
                    af = callback_AF(callback_context, obj, deform);
                if (col_resp.owner && !af)
                {
                    stop += col_resp.normal * -em->radius;
                    S_vector rv1, rv2, ov1;
                    float m1, f2;
                    bool ok;
                    if (!callback_ACI(obj, pos, col_resp.normal, &rv1, &rv2, &m1, &ov1, &f2, ok))
                        continue;
                    S_vector rel = pvel - rv2;
                    float vn = rel.Dot(col_resp.normal);
                    cc = r.Cross(col_resp.normal);
                    cc *= unknown_da8;
                    cc *= inv_inertia;
                    cc *= unknown_d68;
                    S_vector t1 = cc.Cross(r);
                    S_vector t2 = ov1.Cross(rv1);
                    float den = (1.0f / m1 + col_resp.normal.Dot(t2)) + (1.0f / mass + col_resp.normal.Dot(t1));
                    if (fabs(den) < 1e-6f)
                        den = 1e-6f;
                    S_vector imp;
                    imp = col_resp.normal * (vn / den);
                    callback_CC(callback_context, obj, stop, imp, col_resp.normal, mass);
                    imp.x *= f2;
                    imp.y *= f2;
                    imp.z *= f2;
                    velocity += imp * (1.0f / mass);
                    cc = r.Cross(imp);
                    cc *= unknown_da8;
                    cc *= inv_inertia;
                    cc *= unknown_d68;
                    angular_velocity -= cc;
                    float mag = imp.Magnitude();
                    if (mag > max_force)
                    {
                        max_force = mag;
                        max_dir = imp;
                    }
                    if (deform)
                    {
                        if (detail_flags & VEHDETAIL_DEFORM)
                            Deform(pos, col_resp.normal, em->radius, max_force, 0, NULL);
                        if (detail_flags & VEHDETAIL_DAMAGE)
                            DamageVehicle(max_force);
                    }
                    if (callback_WC)
                        callback_WC(callback_context, imp, max_dir, pos, em->radius, pvel, col_resp.owner, NULL, false);
                    if (sounds_enabled)
                        CrashSnd(mag, unknown_394);
                    if (ok)
                    {
                        if (push.Dot(push) > actor_push.Dot(actor_push))
                            actor_push = push;
                    }
                }
                else
                {
                    float vn = pvel.Dot(col_resp.normal);
                    vn = vn * -(unknown_13c ? unknown_390 : v_materials[s_material_conv_tbl[material]].unknown_1c);
                    cc = r.Cross(col_resp.normal);
                    cc *= unknown_da8;
                    cc *= inv_inertia;
                    cc *= unknown_d68;
                    S_vector t1 = cc.Cross(r);
                    float den = 1.0f / mass + col_resp.normal.Dot(t1);
                    if (fabs(den) < 1e-6f)
                        den = 1e-6f;
                    S_vector imp;
                    imp = col_resp.normal * (vn / den);
                    velocity += imp * (1.0f / mass);
                    cc = r.Cross(imp);
                    cc *= unknown_da8;
                    cc *= inv_inertia;
                    cc *= unknown_d68;
                    angular_velocity -= cc;
                    float mag = imp.Magnitude();
                    if (mag > max_force)
                    {
                        max_force = mag;
                        max_dir = imp;
                    }
                    if (deform)
                    {
                        if (detail_flags & VEHDETAIL_DEFORM)
                            Deform(pos, col_resp.normal, em->radius, max_force, 0, NULL);
                        if (detail_flags & VEHDETAIL_DAMAGE)
                            DamageVehicle(max_force);
                    }
                    if (callback_WC)
                        callback_WC(callback_context, imp, max_dir, pos, em->radius, pvel, NULL, obj, false);
                    if (sounds_enabled)
                        CrashSnd(mag, unknown_394);
                    if (mag / mass > 5.0f || speed > 2.0f)
                    {
                        em->unknown_38 += time;
                        if (UpdateBodyParticles(em->unknown_38, &pos, material))
                            em->unknown_38 = 0;
                    }
                    if (push.Dot(push) > level_push.Dot(level_push))
                    {
                        bool ok;
                        if (col_resp.owner)
                        {
                            S_vector s1, s2, s3;
                            float f1, f3;
                            callback_ACI(obj, pos, col_resp.normal, &s1, &s2, &f1, &s3, &f3, ok);
                            if (ok)
                                level_push = push;
                        }
                        else
                            level_push = push;
                    }
                    if (af && callback_CC1)
                        callback_CC1(callback_context, obj, pos, velocity, col_resp.normal);
                    S_vector tang = pvel;
                    tang.Normalize();
                    tang = tang.Cross(col_resp.normal).Cross(col_resp.normal);
                    tang.Normalize();
                    float fr;
                    if (unknown_13c)
                        fr = imp.Magnitude() * unknown_38c;
                    else
                        fr = imp.Magnitude() * v_materials[s_material_conv_tbl[material]].unknown_18;
                    tang *= fr;
                    float sn = (float)sin(pvel.AngleTo(col_resp.normal));
                    S_vector g = tang * sn;
                    velocity += g * (1.0f / mass);
                    cc = g.Cross(r);
                    cc *= unknown_da8;
                    cc *= inv_inertia;
                    cc *= unknown_d68;
                    angular_velocity += cc;
                }
                result = true;
            }
        }
        if (h->children.size())
            result |= BodyCollision(&h->children, level_push, actor_push, max_force, max_dir, box_pos, time);
    }
    return result;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4eac40
// $E32

// SYNTHETIC: GAME 0x4eac60
// $E31
